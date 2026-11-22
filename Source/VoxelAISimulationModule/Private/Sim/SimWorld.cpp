#include "Sim/SimWorld.h"
#include "Random/SimSeed.h"
#include "Serialization/CustomVersion.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimWorld, Log, All);

namespace
{
	// Noms propres a ce fichier : en unity build, deux "Years" en namespace anonyme entreraient en collision.
	constexpr FSimTime SimYears(int64 N) { return N * SimTime::Year; }
	constexpr FSimTime SimDays(int64 N) { return N * SimTime::Day; }

	// --- Format de sauvegarde du MONDE (distinct de celui de la population) ---
	const FGuid SimWorldSaveGuid(0x7C41A2E9, 0x15F84D63, 0xB2C09E57, 0x4A6D18F3);   // genere le tien
	enum ESimWorldSaveVersion : int32
	{
		SimWorldInitial = 0,
		SimWorldLatestPlusOne,
		SimWorldLatest = SimWorldLatestPlusOne - 1
	};
	FCustomVersionRegistration GRegisterSimWorldSaveVersion(SimWorldSaveGuid, SimWorldLatest, TEXT("SimWorldSaveVersion"));
	constexpr uint32 SimWorldMagic = 0x53494D57;                   // "SIMW"

	// --- Outils ---
	FSimRandom EventStream(const FSimWorld& W, uint64 Seq)        // tout le hasard d'un evenement vient d'ICI
	{
		return FSimRandom(SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::Event), Seq));
	}

	FSimRandom InitStream(const FSimWorld& W, FNpcId Id)          // programmation initiale d'un habitant genere
	{
		return FSimRandom(SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::InitSchedule), Id.Value));
	}

	int32 AgeYearsAt(const FNpcRecord& R, FSimTime Now)           // pour un VIVANT
	{
		return (int32)((Now - R.Identity.BirthTime) / SimTime::Year);
	}

	bool HasLivingSpouse(const FSimWorld& W, const FNpcRecord& R)
	{
		if (!R.State.Spouse.IsValid())
		{
			return false;
		}
		const FNpcRecord* Spouse = W.FindNpc(R.State.Spouse);
		return Spouse && Spouse->State.bAlive;                    // veuf = celibataire de fait
	}

	bool AreCloseKin(const FNpcRecord& A, const FNpcRecord& B)
	{
		const FNpcId IdA = A.Identity.Id;
		const FNpcId IdB = B.Identity.Id;
		if (IdA == IdB) return true;                                                     // soi-meme
		if (A.Identity.Father == IdB || A.Identity.Mother == IdB) return true;           // B est parent de A
		if (B.Identity.Father == IdA || B.Identity.Mother == IdA) return true;           // A est parent de B
		const bool bSameFather = A.Identity.Father.IsValid() && A.Identity.Father == B.Identity.Father;
		const bool bSameMother = A.Identity.Mother.IsValid() && A.Identity.Mother == B.Identity.Mother;
		return bSameFather || bSameMother;                                                // freres et soeurs
	}

	void AddChronicle(FSimWorld& W, EChronicleType Type, FNpcId A, FNpcId B = FNpcId())
	{
		FChronicleEntry Entry;
		Entry.Time = W.Now;
		Entry.Type = Type;
		Entry.A = A;
		Entry.B = B;
		W.Chronicle.Add(Entry);
	}

	// --- Programmation ---
	void ScheduleDeath(FSimWorld& W, const FNpcRecord& R)
	{
		const FSimTime When = DrawFutureDeath(W.Params, R.Identity.Seed, R.Identity.BirthTime, W.Now);
		ScheduleEvent(W, When, ESimEventType::Death, R.Identity.Id);
	}

	void ScheduleFirstMarriageAttempt(FSimWorld& W, const FNpcRecord& R, FSimRandom& Rng)
	{
		const FSimTime Adult = R.Identity.BirthTime + SimYears(W.Rules.MinMarriageAgeYears);
		const FSimTime When = (Adult >= W.Now)
			? Adult + Rng.RangeInt(0, SimYears(W.Rules.FirstAttemptSpreadYears))   // un enfant : a sa majorite, etale
			: W.Now + Rng.RangeInt(0, SimYears(1));                                // un adulte : dans l'annee, etale
		if (When - R.Identity.BirthTime > SimYears(W.Rules.MaxMarriageAgeYears))
		{
			return;                                                // trop age pour chercher : rien a programmer
		}
		ScheduleEvent(W, When, ESimEventType::MarriageAttempt, R.Identity.Id);
	}

	void ScheduleCoupleBirths(FSimWorld& W, const FNpcRecord& Father, const FNpcRecord& Mother,
		FSimTime From, int32 AlreadyBorn, FSimRandom& Rng)
	{
		const FPopulationGenParams& P = W.Params;
		const FSimTime Start = FMath::Max3(From,
			Mother.Identity.BirthTime + SimYears(P.MotherMinAgeAtBirthYears),
			Father.Identity.BirthTime + SimYears(P.FatherMinAgeAtBirthYears));
		const FSimTime End = Mother.Identity.BirthTime + SimYears(P.MotherMaxAgeAtBirthYears);
		// Pas de morts futures ici : elles sont dans la file. Une naissance posterieure s'annulera a l'execution.
		const int32 Wanted = FMath::Max(0, (int32)Rng.RangeInt(0, W.Rules.MaxChildrenPerCouple) - AlreadyBorn);

		TArray<FSimTime> Births;
		const int32 Count = PlaceBirths(Rng, Start, End, SimYears(P.MinBirthGapYears), Wanted, Births);
		for (int32 i = 0; i < Count; ++i)
		{
			ScheduleEvent(W, Births[i], ESimEventType::Birth, Mother.Identity.Id, Father.Identity.Id);
		}
	}

	// --- Les trois executeurs : chacun verifie d'abord que l'evenement a encore un sens ---
	void ExecuteDeath(FSimWorld& W, const FSimEvent& E)
	{
		FNpcRecord* R = W.FindNpc(E.Primary);
		if (!R || !R->State.bAlive)
		{
			return;                                                // annulation paresseuse
		}
		R->State.bAlive = false;
		R->State.DeathTime = W.Now;
		// Spouse INCHANGE : c'est l'historique. Ses evenements futurs s'annuleront tout seuls.
		AddChronicle(W, EChronicleType::Death, E.Primary);
	}

	void ExecuteMarriageAttempt(FSimWorld& W, const FSimEvent& E, FSimRandom& Rng)
	{
		FNpcRecord* Seeker = W.FindNpc(E.Primary);
		if (!Seeker || !Seeker->State.bAlive || HasLivingSpouse(W, *Seeker))
		{
			return;                                                // mort ou deja marie : caduc
		}
		const int32 SeekerAge = AgeYearsAt(*Seeker, W.Now);
		if (SeekerAge < W.Rules.MinMarriageAgeYears || SeekerAge > W.Rules.MaxMarriageAgeYears)
		{
			return;
		}

		const ENpcSex WantedSex = (Seeker->Identity.Sex == ENpcSex::Male) ? ENpcSex::Female : ENpcSex::Male;
		TArray<int32> Candidates;
		for (int32 i = 0; i < W.Population.Num(); ++i)            // ordre du TABLEAU : deterministe
		{
			const FNpcRecord& C = W.Population[i];
			if (!C.State.bAlive || C.Identity.Sex != WantedSex) continue;
			const int32 Age = AgeYearsAt(C, W.Now);
			if (Age < W.Rules.MinMarriageAgeYears || Age > W.Rules.MaxMarriageAgeYears) continue;
			if (HasLivingSpouse(W, C)) continue;
			if (FMath::Abs(C.Identity.BirthTime - Seeker->Identity.BirthTime) > SimYears(W.Rules.MaxSpouseAgeGapYears)) continue;
			if (AreCloseKin(*Seeker, C)) continue;
			Candidates.Add(i);
		}

		if (Candidates.Num() == 0)
		{
			const FSimTime Retry = W.Now + SimDays(Rng.RangeInt(W.Rules.RetryMinDays, W.Rules.RetryMaxDays));
			ScheduleEvent(W, Retry, ESimEventType::MarriageAttempt, E.Primary);
			return;
		}

		FNpcRecord& Partner = W.Population[Candidates[(int32)Rng.RangeInt(0, Candidates.Num() - 1)]];
		Seeker->State.Spouse = Partner.Identity.Id;               // dans les deux sens
		Partner.State.Spouse = Seeker->Identity.Id;
		AddChronicle(W, EChronicleType::Marriage, Seeker->Identity.Id, Partner.Identity.Id);

		const FNpcRecord& Husband = (Seeker->Identity.Sex == ENpcSex::Male) ? *Seeker : Partner;
		const FNpcRecord& Wife = (Seeker->Identity.Sex == ENpcSex::Male) ? Partner : *Seeker;
		ScheduleCoupleBirths(W, Husband, Wife, W.Now + SimDays(W.Rules.FirstBirthDelayDays), 0, Rng);
		// La recherche deja programmee du partenaire s'annulera seule : il est marie.
	}

	void ExecuteBirth(FSimWorld& W, const FSimEvent& E, FSimRandom& Rng)
	{
		const FNpcRecord* Mother = W.FindNpc(E.Primary);
		const FNpcRecord* Father = W.FindNpc(E.Secondary);
		if (!Mother || !Father || !Mother->State.bAlive || !Father->State.bAlive)
		{
			return;                                                // un parent est mort : la naissance n'a pas lieu
		}

		// Allocation de l'Id : foyers "virtuels" au-dela des foyers generes, 32 membres chacun.
		if (W.NextBirthMember >= NpcIdLayout::MaxMembers)
		{
			++W.NextBirthHousehold;
			W.NextBirthMember = 0;
		}
		if (W.NextBirthHousehold >= NpcIdLayout::MaxHouseholds)
		{
			UE_LOG(LogSimWorld, Error, TEXT("Ville %u : espace d'identifiants plein, naissance annulee"), W.Params.TownId);
			return;
		}
		const FNpcId Id = MakeNpcId(W.Params.TownId, W.NextBirthHousehold, W.NextBirthMember);
		++W.NextBirthMember;

		const uint64 Seed = SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::Newborn), Id.Value);
		const FNpcId MotherId = Mother->Identity.Id;

		// Construire l'enfant PENDANT que Mother et Father pointent encore dans le tableau.
		FNpcRecord Child = BuildNewborn(W.Params, Id, Seed, W.Now, *Father, *Mother);

		// A partir de cet Add, le tableau peut etre realloue : Mother et Father ne sont plus valides.
		const int32 Index = W.Population.Add(MoveTemp(Child));
		Mother = nullptr;
		Father = nullptr;
		W.IndexById.Add(Id.Value, Index);

		const FNpcRecord& Born = W.Population[Index];              // reference valide : plus aucun Add jusqu'a la fin
		ScheduleDeath(W, Born);
		ScheduleFirstMarriageAttempt(W, Born, Rng);
		AddChronicle(W, EChronicleType::Birth, Id, MotherId);
	}
}

// =====================================================================
//  API
// =====================================================================
FNpcRecord* FSimWorld::FindNpc(FNpcId Id)
{
	const int32* Index = IndexById.Find(Id.Value);
	return Index ? &Population[*Index] : nullptr;                  // pointeur DANS le tableau : invalide apres un Add
}

const FNpcRecord* FSimWorld::FindNpc(FNpcId Id) const
{
	const int32* Index = IndexById.Find(Id.Value);
	return Index ? &Population[*Index] : nullptr;
}

void RebuildIndex(FSimWorld& World)
{
	World.IndexById.Reset();
	World.IndexById.Reserve(World.Population.Num());
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		World.IndexById.Add(World.Population[i].Identity.Id.Value, i);
	}
}

void ScheduleEvent(FSimWorld& World, FSimTime Time, ESimEventType Type, FNpcId Primary, FNpcId Secondary)
{
	check(Time >= World.Now);                                      // jamais dans le passe
	FSimEvent Event;
	Event.Time = Time;
	Event.Seq = World.NextEventSeq++;
	Event.Type = Type;
	Event.Primary = Primary;
	Event.Secondary = Secondary;
	World.EventHeap.HeapPush(Event, FSimEventEarlier());
}

void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params, const FSimRules& Rules, uint32 NumHouseholds)
{
	World = FSimWorld();                                           // repart d'un monde vide
	World.Params = Params;
	World.Rules = Rules;
	World.WorldSeed = Params.WorldSeed;
	World.Now = Params.Now;

	GenerateTown(Params, NumHouseholds, World.Population);
	World.NextBirthHousehold = NumHouseholds;                      // les naissances commencent apres les foyers generes
	World.NextBirthMember = 0;
	RebuildIndex(World);

	// Nombre d'enfants par mere, en UN seul parcours. Le TMap ne sert qu'a des recherches,
	// jamais a un parcours : son ordre n'influence donc aucune decision.
	TMap<uint32, int32> ChildrenOfMother;
	for (const FNpcRecord& R : World.Population)
	{
		if (R.Identity.Mother.IsValid())
		{
			++ChildrenOfMother.FindOrAdd(R.Identity.Mother.Value);
		}
	}

	for (int32 i = 0; i < World.Population.Num(); ++i)            // ordre du TABLEAU
	{
		const FNpcRecord& R = World.Population[i];                 // aucun Add dans cette boucle : reference sure
		if (!R.State.bAlive)
		{
			continue;
		}
		FSimRandom Rng = InitStream(World, R.Identity.Id);
		ScheduleDeath(World, R);

		if (!HasLivingSpouse(World, R))
		{
			ScheduleFirstMarriageAttempt(World, R, Rng);
		}
		else if (R.Identity.Sex == ENpcSex::Female)               // couple programme UNE fois, cote mere
		{
			const FNpcRecord* Husband = World.FindNpc(R.State.Spouse);
			ScheduleCoupleBirths(World, *Husband, R, World.Now, ChildrenOfMother.FindRef(R.Identity.Id.Value), Rng);
		}
	}
}

int32 AdvanceSimTo(FSimWorld& World, FSimTime Target)
{
	check(Target >= World.Now);                                    // on ne remonte jamais le temps
	int32 Executed = 0;
	while (World.EventHeap.Num() > 0 && World.EventHeap[0].Time <= Target)
	{
		FSimEvent Event;
		World.EventHeap.HeapPop(Event, FSimEventEarlier(), EAllowShrinking::No);   // pas de reallocation a chaque sortie
		check(Event.Time >= World.Now);
		World.Now = Event.Time;                                    // l'horloge saute a l'evenement

		FSimRandom Rng = EventStream(World, Event.Seq);
		switch (Event.Type)
		{
		case ESimEventType::Death:           ExecuteDeath(World, Event);                break;
		case ESimEventType::MarriageAttempt: ExecuteMarriageAttempt(World, Event, Rng); break;
		case ESimEventType::Birth:           ExecuteBirth(World, Event, Rng);           break;
		default:                             checkNoEntry();                            break;
		}
		++Executed;
	}
	World.Now = Target;                                            // le temps a passe, meme sans evenement
	return Executed;
}

bool SerializeSimWorld(FArchive& Ar, FSimWorld& World)
{
	uint32 Magic = SimWorldMagic;
	Ar << Magic;
	if (Ar.IsLoading() && Magic != SimWorldMagic)
	{
		Ar.SetError();
		return false;
	}

	int32 Version = 0;
	if (Ar.IsSaving())
	{
		Ar.UsingCustomVersion(SimWorldSaveGuid);
		Version = Ar.CustomVer(SimWorldSaveGuid);
	}
	Ar << Version;
	if (Ar.IsLoading())
	{
		if (Version < 0 || Version > SimWorldLatest)
		{
			Ar.SetError();
			return false;
		}
		Ar.SetCustomVersion(SimWorldSaveGuid, Version, TEXT("SimWorldSaveVersion"));
	}

	Ar << World.WorldSeed;
	Ar << World.Now;
	Ar << World.NextEventSeq;
	Ar << World.NextBirthHousehold;
	Ar << World.NextBirthMember;
	if (!SerializeNpcPopulation(Ar, World.Population))            // garde son propre en-tete de version
	{
		return false;
	}
	Ar << World.EventHeap;                                         // tel quel : un tas recharge a l'identique ressort pareil
	Ar << World.Chronicle;

	if (Ar.IsLoading())
	{
		RebuildIndex(World);                                       // donnee derivee : recalculee, jamais sauvegardee
	}
	return !Ar.IsError();
}

FString FormatChronicle(const FSimWorld& World, int32 MaxLines)
{
	FString Text;
	const int32 First = FMath::Max(0, World.Chronicle.Num() - MaxLines);
	for (int32 i = First; i < World.Chronicle.Num(); ++i)
	{
		const FChronicleEntry& E = World.Chronicle[i];
		const int64 Year = E.Time / SimTime::Year;
		const int64 Day = (E.Time % SimTime::Year) / SimTime::Day;
		switch (E.Type)
		{
		case EChronicleType::Birth:
			Text += FString::Printf(TEXT("An %lld, jour %lld : naissance de %u (mere %u)\n"), Year, Day, E.A.Value, E.B.Value);
			break;
		case EChronicleType::Death:
		{
			const FNpcRecord* Dead = World.FindNpc(E.A);
			const int32 Age = Dead ? Dead->GetAgeYears(E.Time) : -1;
			Text += FString::Printf(TEXT("An %lld, jour %lld : mort de %u, %d ans\n"), Year, Day, E.A.Value, Age);
			break;
		}
		case EChronicleType::Marriage:
			Text += FString::Printf(TEXT("An %lld, jour %lld : mariage de %u et %u\n"), Year, Day, E.A.Value, E.B.Value);
			break;
		default:
			break;
		}
	}
	return Text;
}