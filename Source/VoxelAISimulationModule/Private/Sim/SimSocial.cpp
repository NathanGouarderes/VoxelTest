#include "Sim/SimSocial.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimSocial, Log, All);

// =====================================================================
//  Decroissance (opinions et souvenirs) : lineaire, en int64, a la demande.
// =====================================================================
int32 FOpinionModifier::ValueAt(FSimTime Now) const
{
	if (Duration == 0)
	{
		return BaseValue;                                       // permanent
	}
	const FSimTime Elapsed = Now - Start;
	if (Elapsed < 0 || Elapsed >= Duration)
	{
		return 0;                                               // pas encore cree, ou expire
	}
	// Multiplication AVANT division, en int64. Le resultat tient dans un int32 (|x| <= |BaseValue|).
	return (int32)((int64)BaseValue * (Duration - Elapsed) / Duration);
}

bool FOpinionModifier::IsExpired(FSimTime Now) const
{
	if (Duration == 0)
	{
		return false;                                           // un permanent n'expire jamais
	}
	return Now - Start >= Duration;
}

int32 FMemoryEntry::ImportanceAt(FSimTime Now) const
{
	if (bForgotten)
	{
		return 0;
	}
	if (FadeDuration == 0)
	{
		return BaseImportance;                                  // inoubliable
	}
	const FSimTime Elapsed = Now - Start;
	if (Elapsed < 0 || Elapsed >= FadeDuration)
	{
		return 0;
	}
	return (int32)((int64)BaseImportance * (FadeDuration - Elapsed) / FadeDuration);
}

// =====================================================================
//  Outils internes. Noms uniques : build unity.
// =====================================================================
namespace
{
	const TCHAR* OpinionReasonName(EOpinionReason Reason)
	{
		switch (Reason)
		{
		case EOpinionReason::Parent:        return TEXT("Parent");
		case EOpinionReason::Child:         return TEXT("Child");
		case EOpinionReason::Sibling:       return TEXT("Sibling");
		case EOpinionReason::Spouse:        return TEXT("Spouse");
		case EOpinionReason::FormerSpouse:  return TEXT("FormerSpouse");
		case EOpinionReason::Compatibility: return TEXT("Compatibility");
		case EOpinionReason::Married:       return TEXT("Married");
		case EOpinionReason::LandDispute:   return TEXT("LandDispute");
		case EOpinionReason::Quarrel:       return TEXT("Quarrel");
		case EOpinionReason::Hosting:       return TEXT("Hosting");
		case EOpinionReason::SharedTime:    return TEXT("SharedTime");
		case EOpinionReason::Helped:        return TEXT("Helped");
		case EOpinionReason::RefusedHelp:   return TEXT("RefusedHelp");
		case EOpinionReason::Defiance:      return TEXT("Defiance");
		case EOpinionReason::Inheritance:   return TEXT("Inheritance");
		case EOpinionReason::Reputation:    return TEXT("Reputation");
		case EOpinionReason::Separation:    return TEXT("Separation");
		case EOpinionReason::FamilyAlliance: return TEXT("FamilyAlliance");
		case EOpinionReason::Envy:          return TEXT("Envy");
		case EOpinionReason::Slander:       return TEXT("Slander");
		case EOpinionReason::Blows:         return TEXT("Blows");
		case EOpinionReason::GoodDeal:      return TEXT("GoodDeal");
		case EOpinionReason::CheatedMe:     return TEXT("CheatedMe");
		case EOpinionReason::UnpaidDebt:    return TEXT("UnpaidDebt");
		case EOpinionReason::DebtPaid:      return TEXT("DebtPaid");
		case EOpinionReason::GoodBoss:      return TEXT("GoodBoss");
		case EOpinionReason::BadBoss:       return TEXT("BadBoss");
		case EOpinionReason::WorkedHoliday: return TEXT("WorkedHoliday");
		case EOpinionReason::OrderLate:     return TEXT("OrderLate");
		case EOpinionReason::FaithGap:      return TEXT("FaithGap");
		case EOpinionReason::Blamed:        return TEXT("Blamed");
		case EOpinionReason::Sermon:        return TEXT("Sermon");
		case EOpinionReason::Feast:         return TEXT("Feast");
		case EOpinionReason::Count:         break;
		}
		return TEXT("?");
	}

	template <typename TAlloc>
	void AddComputedLine(TArray<FOpinionLine, TAlloc>& Out, EOpinionReason Reason, int32 Value)
	{
		FOpinionLine Line;
		Line.Reason = Reason;
		Line.Value = Value;                                     // Since = 0, bComputed = true par defaut
		Out.Add(Line);
	}

	// Les raisons CALCULEES de l'opinion de A sur B, dans un ordre FIXE.
	// La somme seule, sans ecrire de lignes : GetOpinion est appelee des dizaines de millions de fois en vingt ans.
	struct FSocialSum { int32 Total = 0; EOpinionReason Skip = EOpinionReason::Count; };
	void AddComputedLine(FSocialSum& Out, EOpinionReason Reason, int32 Value) { Out.Total += Reason != Out.Skip ? Value : 0; }

	template <typename TOut>
	void ComputeOpinionLines(const FSimWorld& World, FNpcId A, FNpcId B, FSimTime Now, TOut& Out)
	{
		const FNpcRecord* RecordA = World.FindNpc(A);
		const FNpcRecord* RecordB = World.FindNpc(B);
		if (RecordA == nullptr || RecordB == nullptr || A == B)
		{
			return;
		}

		// ---------- Famille ----------
		const FNpcIdentity& IdentityA = RecordA->Identity;
		const FNpcIdentity& IdentityB = RecordB->Identity;
		if (IdentityA.Father == B || IdentityA.Mother == B)
		{
			AddComputedLine(Out, EOpinionReason::Parent, World.Social.ParentValue);
		}
		if (IdentityB.Father == A || IdentityB.Mother == A)
		{
			AddComputedLine(Out, EOpinionReason::Child, World.Social.ChildValue);
		}
		const bool bSameFather = IdentityA.Father.IsValid() && IdentityA.Father == IdentityB.Father;
		const bool bSameMother = IdentityA.Mother.IsValid() && IdentityA.Mother == IdentityB.Mother;
		if (bSameFather || bSameMother)
		{
			AddComputedLine(Out, EOpinionReason::Sibling, World.Social.SiblingValue);
		}

		// ---------- Conjoint ----------
		const FNpcState& StateA = RecordA->State;
		const FNpcState& StateB = RecordB->State;
		const bool bAPointsToB = StateA.Spouse == B;
		const bool bBPointsToA = StateB.Spouse == A;
		const bool bAreBothAlive = StateA.bAlive && StateB.bAlive;
		if (bAPointsToB && bBPointsToA && bAreBothAlive)
		{
			AddComputedLine(Out, EOpinionReason::Spouse, World.Social.SpouseValue);
		}
		else if (bAPointsToB || bBPointsToA)
		{
			AddComputedLine(Out, EOpinionReason::FormerSpouse, World.Social.FormerSpouseValue);
		}

		// ---------- Services recus (phase 8) ----------
		if (const int32 Helped = HelpedValue(World, A, B, Now)) { AddComputedLine(Out, EOpinionReason::Helped, Helped); }
		if (const int32 Reputation = ReputationValue(World, *RecordA, B, Now)) { AddComputedLine(Out, EOpinionReason::Reputation, Reputation); }

		// ---------- Compatibilite ----------
		// Le caractere de NAISSANCE (phase 7, choix ecrit) : l'opinion est recalculee a la lecture, et un ecart de quelques points
		// ne doit pas changer d'un coup ce que deux voisins pensent l'un de l'autre depuis vingt ans.
		int32 WeightedSum = 0;
		int32 WeightTotal = 0;
		for (int32 Axis = 0; Axis < (int32)EPersonalityAxis::Count; ++Axis)
		{
			const int32 Gap = FMath::Abs((int32)IdentityA.Personality[Axis] - (int32)IdentityB.Personality[Axis]);
			const int32 Similarity = 100 - Gap;
			const int32 Weight = World.Social.CompatibilityWeights[Axis];
			WeightedSum += Weight * Similarity;
			WeightTotal += Weight;
		}
		if (WeightTotal <= 0)
		{
			UE_LOG(LogSimSocial, Error, TEXT("ComputeOpinionLines : somme des CompatibilityWeights <= 0"));
			return;
		}
		const int32 Average = WeightedSum / WeightTotal;
		const int32 Value = Average * World.Social.CompatibilityScale / 100;
		if (Value != 0)
		{
			AddComputedLine(Out, EOpinionReason::Compatibility, Value);
		}
	}

	// Vrai si le souvenir A doit etre oublie AVANT le souvenir B.
	// Ordre TOTAL : importance actuelle, puis le plus ancien, puis le plus petit index de chronique,
	// puis la plus petite position (toujours unique). Deux executions oublient donc le meme souvenir.
	bool SocialMemoryIsWeaker(const FMemoryEntry& A, int32 ImportanceA, int32 PositionA,
		const FMemoryEntry& B, int32 ImportanceB, int32 PositionB)
	{
		if (ImportanceA != ImportanceB) return ImportanceA < ImportanceB;
		if (A.Start != B.Start)         return A.Start < B.Start;
		if (A.ChronicleIndex != B.ChronicleIndex) return A.ChronicleIndex < B.ChronicleIndex;
		return PositionA < PositionB;
	}

	bool SocialIsAlive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* Record = World.FindNpc(Id);
		return Record != nullptr && Record->State.bAlive;
	}
}

// =====================================================================
//  Opinions
// =====================================================================
void AddOpinion(FSimWorld& World, FNpcId Holder, FNpcId Target, EOpinionReason Reason, int32 BaseValue, FSimTime Duration)
{
	if (!Holder.IsValid() || !Target.IsValid())
	{
		UE_LOG(LogSimSocial, Error, TEXT("AddOpinion : Id invalide (%u -> %u)"), Holder.Value, Target.Value);
		return;
	}
	if (Holder == Target)
	{
		UE_LOG(LogSimSocial, Error, TEXT("AddOpinion : Holder == Target (%u)"), Holder.Value);
		return;
	}

	checkf(!IsComputedReason(Reason), TEXT("AddOpinion : la raison %d se calcule, elle ne se stocke pas"), (int32)Reason);
	FOpinionModifier Opinion;
	Opinion.Holder = Holder;
	Opinion.Target = Target;
	Opinion.Reason = Reason;
	Opinion.BaseValue = (int16)FMath::Clamp(BaseValue, -100, 100);
	Opinion.Start = World.Now;
	Opinion.Duration = FMath::Max<FSimTime>(0, Duration);
	const int32 Position = World.Opinions.Add(Opinion);
	World.OpinionsByPair.FindOrAdd(MakeOpinionPairKey(Holder, Target)).Add(Position);
}

TArray<FOpinionLine> ExplainOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now)
{
	TArray<FOpinionLine> Lines;
	ComputeOpinionLines(World, Holder, Target, Now, Lines);

	const TArray<int32>* Positions = World.OpinionsByPair.Find(MakeOpinionPairKey(Holder, Target));
	if (Positions == nullptr)
	{
		return Lines;
	}
	for (const int32 Position : *Positions)
	{
		if (!World.Opinions.IsValidIndex(Position))
		{
			UE_LOG(LogSimSocial, Error, TEXT("ExplainOpinion : index d'opinion invalide %d"), Position);
			continue;
		}
		const FOpinionModifier& Modifier = World.Opinions[Position];
		if (Modifier.IsExpired(Now))
		{
			continue;
		}
		const int32 Value = Modifier.ValueAt(Now);
		if (Value == 0)
		{
			continue;
		}
		FOpinionLine Line;
		Line.Reason = Modifier.Reason;
		Line.Value = Value;
		Line.Since = Modifier.Start;
		Line.bComputed = false;
		Lines.Add(Line);
	}
	return Lines;
}

int32 GetOpinionExcept(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now, EOpinionReason Skip)
{
	// Les memes lignes qu'ExplainOpinion, sans allocation (appele des millions de fois) ; Skip = Count : toutes.
	FSocialSum Sum;
	Sum.Skip = Skip;
	ComputeOpinionLines(World, Holder, Target, Now, Sum);
	int32 Total = Sum.Total;
	if (const TArray<int32>* Positions = World.OpinionsByPair.Find(MakeOpinionPairKey(Holder, Target)))
	{
		for (const int32 Position : *Positions)
		{
			if (!World.Opinions.IsValidIndex(Position)) { continue; }
			const FOpinionModifier& Modifier = World.Opinions[Position];
			if (Modifier.Reason == Skip || Modifier.IsExpired(Now)) { continue; }
			Total += Modifier.ValueAt(Now);
		}
	}
	return FMath::Clamp(Total, -100, 100);
}

int32 GetOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now)
{
	return GetOpinionExcept(World, Holder, Target, Now, EOpinionReason::Count);   // meme somme qu'ExplainOpinion, bornee
}

FString FormatOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now)
{
	const TArray<FOpinionLine> Lines = ExplainOpinion(World, Holder, Target, Now);
	const int32 Total = GetOpinion(World, Holder, Target, Now);

	int32 RawSum = 0;
	for (const FOpinionLine& Line : Lines)
	{
		RawSum += Line.Value;
	}

	FString Result = FString::Printf(TEXT("Opinion de %u sur %u a l'an %lld : %+d"),
		Holder.Value, Target.Value, (long long)(Now / SimTime::Year), Total);
	if (RawSum != Total)
	{
		Result += FString::Printf(TEXT("  (somme brute %+d, bornee a [-100, +100])"), RawSum);
	}
	Result += TEXT("\n");

	if (Lines.Num() == 0)
	{
		Result += TEXT("  (aucune raison)\n");
		return Result;
	}
	for (const FOpinionLine& Line : Lines)
	{
		if (Line.bComputed)
		{
			Result += FString::Printf(TEXT("  %-14s %+4d  (calculee)\n"), OpinionReasonName(Line.Reason), Line.Value);
		}
		else
		{
			Result += FString::Printf(TEXT("  %-14s %+4d  (depuis l'an %lld)\n"),
				OpinionReasonName(Line.Reason), Line.Value, (long long)(Line.Since / SimTime::Year));
		}
	}
	return Result;
}

// =====================================================================
//  Memoire
// =====================================================================
void AddMemory(FSimWorld& World, FNpcId Owner, int32 ChronicleIndex, EMemoryRelation Relation,
	int32 BaseImportance, FSimTime FadeDuration)
{
	// 1) Refuser ce qui n'a pas de sens.
	if (!Owner.IsValid() || World.FindNpc(Owner) == nullptr)
	{
		UE_LOG(LogSimSocial, Error, TEXT("AddMemory : proprietaire inconnu (%u)"), Owner.Value);
		return;
	}
	if (!World.Chronicle.IsValidIndex(ChronicleIndex))
	{
		UE_LOG(LogSimSocial, Error, TEXT("AddMemory : ChronicleIndex invalide (%d)"), ChronicleIndex);
		return;
	}
	// Phase 8 : trente places, communes aux souvenirs et aux services. L'histoire, elle, garde ses seize souvenirs.
	const int32 Capacity = ServicesOn(World) ? World.Service.MemoryCapacity : World.Social.MemoryCapacity;
	if (Capacity <= 0)
	{
		return;                                                 // reglage valide : "pas de memoire"
	}

	// 2) Construire le souvenir.
	FMemoryEntry Memory;
	Memory.Owner = Owner;
	Memory.ChronicleIndex = ChronicleIndex;
	Memory.Relation = Relation;
	Memory.BaseImportance = (int16)FMath::Clamp(BaseImportance, 0, 1000);
	Memory.Start = World.Now;
	Memory.FadeDuration = FMath::Max<FSimTime>(0, FadeDuration);
	Memory.bForgotten = false;

	// 3) Inventaire : souvenirs NON oublies, et le plus faible d'entre eux.
	//    On garde des POSITIONS, jamais de reference : l'etape 4 fait un Add dans Memories.
	int32 LivingCount = 0;
	int32 WeakestPosition = INDEX_NONE;
	int32 WeakestImportance = 0;
	if (const TArray<int32>* Positions = World.MemoriesByOwner.Find(Owner.Value))
	{
		for (const int32 Position : *Positions)
		{
			if (!World.Memories.IsValidIndex(Position))
			{
				UE_LOG(LogSimSocial, Error, TEXT("AddMemory : index de souvenir invalide %d"), Position);
				continue;
			}
			const FMemoryEntry& Existing = World.Memories[Position];
			if (Existing.bForgotten)
			{
				continue;                                       // occupe une case, plus une place dans la tete
			}
			++LivingCount;
			const int32 Importance = Existing.ImportanceAt(World.Now);
			if (WeakestPosition == INDEX_NONE
				|| SocialMemoryIsWeaker(Existing, Importance, Position,
					World.Memories[WeakestPosition], WeakestImportance, WeakestPosition))
			{
				WeakestPosition = Position;
				WeakestImportance = Importance;
			}
		}
	}

	int32 WeakService = INDEX_NONE, ServiceI = 0;
	if (ServicesOn(World)) { LivingCount += CountServices(World, Owner, WeakService, ServiceI); }

	// 4) Decider.
	if (LivingCount >= Capacity && WeakService != INDEX_NONE && (WeakestPosition == INDEX_NONE || ServiceI <= WeakestImportance))
	{
		if (Memory.BaseImportance < ServiceI) { return; }
		ForgetService(World, WeakService);                       // un service banal s'oublie avant un deuil
		--LivingCount;
	}
	if (LivingCount >= Capacity && WeakestPosition != INDEX_NONE)
	{
		if (Memory.BaseImportance < WeakestImportance)
		{
			return;                                             // moins important que tout : oublie aussitot
		}
		World.Memories[WeakestPosition].bForgotten = true;      // marquer AVANT l'Add (pas de reference perimee)
	}
	const int32 NewPosition = World.Memories.Add(Memory);
	World.MemoriesByOwner.FindOrAdd(Owner.Value).Add(NewPosition);
}

void GetMemories(const FSimWorld& World, FNpcId Owner, FSimTime Now, TArray<FMemoryEntry>& Out)
{
	Out.Reset();
	const TArray<int32>* Positions = World.MemoriesByOwner.Find(Owner.Value);
	if (Positions == nullptr)
	{
		return;
	}

	TArray<int32> Living;
	Living.Reserve(Positions->Num());
	for (const int32 Position : *Positions)
	{
		if (World.Memories.IsValidIndex(Position) && !World.Memories[Position].bForgotten)
		{
			Living.Add(Position);
		}
	}

	// Du plus important au moins important : L passe avant R si R est "plus faible" que L.
	// Ordre total (positions uniques) : le tri, meme instable, donne toujours le meme resultat.
	Living.Sort([&World, Now](int32 Left, int32 Right)
		{
			const FMemoryEntry& A = World.Memories[Left];
			const FMemoryEntry& B = World.Memories[Right];
			return SocialMemoryIsWeaker(B, B.ImportanceAt(Now), Right, A, A.ImportanceAt(Now), Left);
		});

	Out.Reserve(Living.Num());
	for (const int32 Position : Living)
	{
		Out.Add(World.Memories[Position]);
	}
}

// =====================================================================
//  Index et menage
// =====================================================================
void RebuildSocialIndex(FSimWorld& World)
{
	World.OpinionsByPair.Reset();
	World.MemoriesByOwner.Reset();
	World.ChildrenByParent.Reset();

	for (int32 Position = 0; Position < World.Opinions.Num(); ++Position)
	{
		const FOpinionModifier& Modifier = World.Opinions[Position];
		World.OpinionsByPair.FindOrAdd(MakeOpinionPairKey(Modifier.Holder, Modifier.Target)).Add(Position);
	}
	for (int32 Position = 0; Position < World.Memories.Num(); ++Position)
	{
		const FMemoryEntry& Memory = World.Memories[Position];
		if (!Memory.bForgotten)
		{
			World.MemoriesByOwner.FindOrAdd(Memory.Owner.Value).Add(Position);
		}
	}
	// Dans l'ordre du TABLEAU : identique a l'ordre des ajouts incrementaux (on ne fait qu'Add a la fin).
	for (const FNpcRecord& Record : World.Population)
	{
		if (Record.Identity.Father.IsValid())
		{
			World.ChildrenByParent.FindOrAdd(Record.Identity.Father.Value).Add(Record.Identity.Id.Value);
		}
		if (Record.Identity.Mother.IsValid())
		{
			World.ChildrenByParent.FindOrAdd(Record.Identity.Mother.Value).Add(Record.Identity.Id.Value);
		}
	}
}

void CompactSocial(FSimWorld& World)
{
	const FSimTime Now = World.Now;

	// RemoveAll (stable), JAMAIS RemoveAllSwap : l'ordre des restants pilote les departages.
	// Les opinions d'un MORT ne servent plus (on ne lui demande rien). Celles SUR un mort restent : le deuil.
	World.Opinions.RemoveAll([&World, Now](const FOpinionModifier& Modifier)
		{
			return Modifier.IsExpired(Now) || !SocialIsAlive(World, Modifier.Holder);
		});
	// Souvenirs oublies, estompes, ou dont le proprietaire est mort.
	World.Memories.RemoveAll([&World, Now](const FMemoryEntry& Memory)
		{
			return Memory.bForgotten || Memory.ImportanceAt(Now) <= 0 || !SocialIsAlive(World, Memory.Owner);
		});

	RebuildSocialIndex(World);                                  // les positions ont change : index a refaire
	CompactServices(World);                                     // phase 8 : services oublies ou de proprietaire mort
	RebuildBondLinks(World);                                    // phase 8 : les liens pointent aussi dans Opinions
}

// =====================================================================
//  Sauvegarde
// =====================================================================
FArchive& operator<<(FArchive& Ar, FOpinionModifier& Modifier)
{
	Ar << Modifier.Holder;
	Ar << Modifier.Target;
	SimArchive::SerializeEnum(Ar, Modifier.Reason);
	Ar << Modifier.BaseValue;
	Ar << Modifier.Start;
	Ar << Modifier.Duration;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FMemoryEntry& Memory)
{
	Ar << Memory.Owner;
	Ar << Memory.ChronicleIndex;
	SimArchive::SerializeEnum(Ar, Memory.Relation);
	Ar << Memory.BaseImportance;
	Ar << Memory.Start;
	Ar << Memory.FadeDuration;
	Ar << Memory.bForgotten;
	return Ar;
}