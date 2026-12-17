#include "Sim/SimBelief.h"
#include "Sim/SimWorld.h"
#include "Sim/SimSocial.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// =====================================================================
//  Outils prives. Noms prefixes "Belief" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 BeliefOne = 1000;

	uint8 BeliefSat(int32 V) { return (uint8)FMath::Clamp(V, 0, 255); }

	int32 BeliefFind(const FSimWorld& World, FLocationId Home)
	{
		FSimHouseBelief Key;
		Key.Home = Home;
		const int32 At = Algo::LowerBound(World.HouseBeliefs, Key, [](const FSimHouseBelief& A, const FSimHouseBelief& B) { return A.Home.Value < B.Home.Value; });
		return World.HouseBeliefs.IsValidIndex(At) && World.HouseBeliefs[At].Home == Home ? At : INDEX_NONE;
	}

	// Un foyer qui n'a rien vecu : ce que racontent les anciens, different d'une maison a l'autre. Tire de la graine, jamais stocke.
	FSimHouseBelief BeliefDefault(const FSimWorld& World, FLocationId Home)
	{
		const FBeliefRules& R = World.Belief;
		const uint64 Seed = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Belief), Home.Value);
		FSimRandom Rng(Seed);
		FSimHouseBelief B;
		B.Home = Home;
		B.Lineage = (uint32)(Seed >> 32) ^ (uint32)Seed;
		B.YearsKnown = BeliefSat(R.InitialYearsKnown);
		B.BadHeard = BeliefSat((int32)Rng.RangeInt(0, FMath::Max(0, R.InitialBadHeardMax)));
		const int32 Spread = FMath::Clamp(R.InitialFloodSpreadPerMille, 0, BeliefOne);
		B.FloodLineDm = BeliefSat(R.InitialFloodLineDm * (BeliefOne + (int32)Rng.RangeInt(-Spread, Spread)) / BeliefOne);
		B.SkillYears = BeliefSat((int32)Rng.RangeInt(FMath::Max(0, R.InitialSkillMinYears), FMath::Max(R.InitialSkillMinYears, R.InitialSkillMaxYears)));
		return B;
	}

	// Sa case dans le tableau, creee si besoin. Renvoie une POSITION : un pointeur ne survivrait pas a l'insertion suivante.
	int32 BeliefFindOrAdd(FSimWorld& World, FLocationId Home)
	{
		const int32 Found = BeliefFind(World, Home);
		if (Found != INDEX_NONE) { return Found; }
		const FSimHouseBelief B = BeliefDefault(World, Home);
		const int32 At = Algo::LowerBound(World.HouseBeliefs, B, [](const FSimHouseBelief& X, const FSimHouseBelief& Y) { return X.Home.Value < Y.Home.Value; });
		World.HouseBeliefs.Insert(B, At);
		return At;
	}

	FIntPoint BeliefBlockOfParcel(const FSimWorld& World, const FSimParcel& P)
	{
		return FIntPoint(SimLand::FloorDiv(P.CellX, FMath::Max(1, World.LandRules.ParcelCellsX)), SimLand::FloorDiv(P.CellY, FMath::Max(1, World.LandRules.ParcelCellsY)));
	}

	// Retenir le champ d'un voisin : une case vide, sinon celle qu'il a le moins vue (a egalite, la premiere).
	// Le meme champ retenu une fois de plus : au-dela de SeenMax fois, l'entendre encore n'apprend plus rien.
	void BeliefRemember(FSimHouseBelief& B, const FIntPoint& Block, int32 SeenMax)
	{
		const int16 X = (int16)FMath::Clamp(Block.X, MIN_int16, MAX_int16);
		const int16 Y = (int16)FMath::Clamp(Block.Y, MIN_int16, MAX_int16);
		int32 Slot = 0;
		for (int32 k = 0; k < 3; ++k)
		{
			if (B.KnownSeen[k] > 0 && B.KnownX[k] == X && B.KnownY[k] == Y) { B.KnownSeen[k] = (uint8)FMath::Clamp(B.KnownSeen[k] + 1, 1, FMath::Max(1, SeenMax)); return; }
			if (B.KnownSeen[k] < B.KnownSeen[Slot]) { Slot = k; }
		}
		B.KnownX[Slot] = X;
		B.KnownY[Slot] = Y;
		B.KnownSeen[Slot] = 1;
	}

	// Ce qu'un temoin raconte s'ajoute a ce qu'on savait. Les sinistres : on ne compte pas deux fois ceux qu'on a vecus soi-meme.
	void BeliefMergeTold(FSimHouseBelief& L, const FSimHouseBelief& T)
	{
		L.FloodHeard = BeliefSat(FMath::Max<int32>(L.FloodHeard, (int32)T.FloodLived + T.FloodHeard - L.FloodLived));
		L.BadHeard = BeliefSat(FMath::Max<int32>(L.BadHeard, (int32)T.BadLived + T.BadHeard - L.BadLived));
	}

	int32 BeliefTrust(const FSimWorld& World, FNpcId Listener, FNpcId Teller)
	{
		const FBeliefRules& R = World.Belief;
		const int32 Opinion = GetOpinion(World, Listener, Teller, World.Now);
		return FMath::Clamp(R.TrustBasePerMille + Opinion * R.TrustPerOpinionPoint, 0, BeliefOne);
	}

	// Le recit d'un voisin. Teller : copie prise avant toute ecriture. Listener : la personne qui ecoute (sa curiosite) ;
	// invalide si c'est la maison qui ecoute sans qu'on sache qui. Trust : sa confiance dans celui qui parle.
	void BeliefHear(FSimWorld& World, int32 ListenerIndex, FNpcId Listener, const FSimHouseBelief& Teller, int32 Trust)
	{
		const FBeliefRules& R = World.Belief;
		if (Trust < R.TrustMinPerMille) { return; }               // on n'ecoute pas quelqu'un qu'on deteste
		FSimHouseBelief& L = World.HouseBeliefs[ListenerIndex];
		BeliefMergeTold(L, Teller);
		// « L'eau est montee jusque-la » : il le croit a moitie (temoignage), et selon sa confiance.
		if (Teller.FloodLineDm > L.FloodLineDm)
		{
			const int64 Shift = (int64)(Teller.FloodLineDm - L.FloodLineDm) * Trust / BeliefOne * R.TestimonyPerMille / BeliefOne;
			L.FloodLineDm = BeliefSat(L.FloodLineDm + (int32)Shift);
		}

		// Le voisin recolte nettement plus a l'hectare : son champ se remarque. Le curieux le retient plus souvent.
		const FSimParcel* TP = FindParcel(World, Teller.Home);
		if (!TP || TP->LastHarvest == 0 || TP->AreaM2() <= 0) { return; }
		const FSimParcel* LP = FindParcel(World, L.Home);
		const int64 TellerPerHa = (int64)TP->LastHarvest * 10000 / TP->AreaM2();
		const int64 MinePerHa = LP && LP->AreaM2() > 0 ? (int64)LP->LastHarvest * 10000 / LP->AreaM2() : 0;
		if (TellerPerHa * BeliefOne <= MinePerHa * (BeliefOne + R.ImitateMarginPerMille)) { return; }
		const FNpcRecord* Me = World.FindNpc(Listener);
		const int32 Curiosity = Me ? (int32)Me->Identity.Personality[(int32)EPersonalityAxis::Curiosity] : 0;
		const int32 Chance = FMath::Clamp(R.ImitateBasePerMille + Curiosity * 4, 0, BeliefOne);
		const uint64 Who = ((uint64)L.Home.Value << 32) | Listener.Value;
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Rumor), Who), (uint64)World.Now));
		if ((int32)Rng.RangeInt(0, BeliefOne - 1) < Chance) { BeliefRemember(World.HouseBeliefs[ListenerIndex], BeliefBlockOfParcel(World, *TP), R.KnownSeenMax); }
	}
}

// =====================================================================
//  Lire
// =====================================================================
const FSimHouseBelief* FindBelief(const FSimWorld& World, FLocationId Home)
{
	const int32 At = BeliefFind(World, Home);
	return At != INDEX_NONE ? &World.HouseBeliefs[At] : nullptr;
}

FSimHouseBelief BeliefOf(const FSimWorld& World, FLocationId Home)
{
	const FSimHouseBelief* Stored = FindBelief(World, Home);
	return Stored ? *Stored : BeliefDefault(World, Home);
}

int32 BeliefErrorPerMille(const FSimWorld& World, const FSimHouseBelief& Belief)
{
	const FBeliefRules& R = World.Belief;
	const int32 Half = FMath::Max(1, R.SkillHalfYears);
	return R.QualityErrorPerMille * Half / (Half + Belief.SkillYears);
}

int32 BeliefQualityPerMille(const FSimWorld& World, const FSimHouseBelief& Belief, const FIntPoint& Block, int32 TrueQualityPerMille, int32 OwnYears)
{
	const FBeliefRules& R = World.Belief;
	// Plus il connait cette terre, plus l'erreur se divise : la sienne, annee apres annee ; celle d'un voisin, a chaque visite.
	int32 Divisor = 1 + FMath::Max(0, OwnYears) * FMath::Max(0, R.OwnYearDivisor);
	for (int32 k = 0; k < 3; ++k)
	{
		const bool bNear = Belief.KnownSeen[k] > 0 && FMath::Abs(Block.X - Belief.KnownX[k]) <= 1 && FMath::Abs(Block.Y - Belief.KnownY[k]) <= 1;
		if (bNear) { Divisor = FMath::Max(Divisor, 1 + Belief.KnownSeen[k] * FMath::Max(0, R.SeenDivisor)); }
	}
	// Le prejuge sur CE bloc : toujours le meme pour une lignee, ici trop optimiste, la trop sombre. Recalcule, jamais stocke.
	const uint64 BlockKey = ((uint64)(uint16)Block.X << 16) | (uint64)(uint16)Block.Y;
	FSimRandom Rng(SimSeed::Combine(SimSeed::Combine((uint64)Belief.Lineage, (uint64)ESeedDomain::Belief), BlockKey));
	const int64 Noise = Rng.RangeInt(-BeliefOne, BeliefOne);
	const int64 Error = Noise * BeliefErrorPerMille(World, Belief) / BeliefOne / Divisor;
	return (int32)FMath::Clamp<int64>((int64)TrueQualityPerMille * (BeliefOne + Error) / BeliefOne, 0, 2 * BeliefOne);
}

int32 BeliefBadYearPerMille(const FSimWorld& World, const FSimHouseBelief& Belief)
{
	const int64 Count = BeliefOne + (int64)Belief.BadLived * BeliefOne + (int64)Belief.BadHeard * World.Belief.TestimonyPerMille;
	return (int32)FMath::Min<int64>(BeliefOne, Count / (5 + Belief.YearsKnown));
}

int32 BeliefFloodYearPerMille(const FSimWorld& World, const FSimHouseBelief& Belief, int32 Courage)
{
	const FBeliefRules& R = World.Belief;
	// Une crue vecue de pres fait peur : elle compte plus les premieres annees, puis comme un simple souvenir.
	// Le timide (courage -100) a deux fois plus peur que la moyenne ; le hardi (courage +100) n'a pas peur, il se souvient seulement.
	const int64 Fade = Belief.FloodAgo < R.FearYears ? (int64)R.FearPerMille * (R.FearYears - Belief.FloodAgo) / FMath::Max(1, R.FearYears) : 0;
	const int64 Fear = Fade * (100 - FMath::Clamp(Courage, -100, 100)) / 100;
	const int64 Count = BeliefOne + (int64)Belief.FloodLived * BeliefOne + Fear + (int64)Belief.FloodHeard * R.TestimonyPerMille;
	return (int32)FMath::Min<int64>(BeliefOne, Count / (5 + Belief.YearsKnown));
}

// =====================================================================
//  Apprendre
// =====================================================================
void BeliefFloodSeen(FSimWorld& World, FLocationId Home, int32 FloodDm)
{
	if (!World.Belief.bLearn || !Home.IsValid()) { return; }
	FSimHouseBelief& B = World.HouseBeliefs[BeliefFindOrAdd(World, Home)];
	if ((B.YearFlags & BeliefYear::Flood) == 0)
	{
		B.FloodLived = BeliefSat(B.FloodLived + 1);
		B.YearFlags |= BeliefYear::Flood;
	}
	B.FloodAgo = 0;
	// Il a vu l'eau dans son champ : elle monte au moins jusque-la, et sans doute un peu plus.
	B.FloodLineDm = BeliefSat(FMath::Max<int32>(B.FloodLineDm, FMath::Min(254, FloodDm + World.Belief.FloodMarginDm)));
}

void BeliefBadYearSeen(FSimWorld& World, FLocationId Home)
{
	if (!World.Belief.bLearn || !Home.IsValid()) { return; }
	FSimHouseBelief& B = World.HouseBeliefs[BeliefFindOrAdd(World, Home)];
	if ((B.YearFlags & BeliefYear::Bad) != 0) { return; }
	B.BadLived = BeliefSat(B.BadLived + 1);
	B.YearFlags |= BeliefYear::Bad;
}

void BeliefNewYear(FSimWorld& World)
{
	if (!World.Belief.bLearn) { return; }
	// Une maison vide n'a plus personne pour se souvenir. Le prochain foyer qui s'y installe apportera ses propres croyances.
	World.HouseBeliefs.RemoveAll([&World](const FSimHouseBelief& B)
	{
		const FSimLocation* L = FindLocation(World, B.Home);
		return !L || L->Mouths <= 0;
	});
	for (FSimHouseBelief& B : World.HouseBeliefs)
	{
		B.YearsKnown = BeliefSat(B.YearsKnown + 1);
		B.SkillYears = BeliefSat(B.SkillYears + (FindParcel(World, B.Home) ? 1 : 0));
		B.YearFlags = 0;
		B.FloodAgo = B.FloodAgo == 255 ? 255 : (uint8)FMath::Min(254, B.FloodAgo + 1);
	}
}

void BeliefTalk(FSimWorld& World, FNpcId A, FNpcId B)
{
	if (!World.Belief.bLearn) { return; }
	const FNpcRecord* RA = World.FindNpc(A);
	const FNpcRecord* RB = World.FindNpc(B);
	if (!RA || !RB || !IsSimulatedNpc(*RA) || !IsSimulatedNpc(*RB)) { return; }
	const FLocationId HomeA = RA->State.Home;
	const FLocationId HomeB = RB->State.Home;
	if (!HomeA.IsValid() || !HomeB.IsValid() || HomeA == HomeB) { return; }
	BeliefFindOrAdd(World, HomeA);
	BeliefFindOrAdd(World, HomeB);                             // les deux existent : les positions ne bougeront plus
	const int32 IA = BeliefFind(World, HomeA);
	const int32 IB = BeliefFind(World, HomeB);
	// Chacun raconte ce qu'il savait AVANT la conversation : copies prises avant toute ecriture.
	const FSimHouseBelief TellA = World.HouseBeliefs[IA];
	const FSimHouseBelief TellB = World.HouseBeliefs[IB];
	BeliefHear(World, IA, A, TellB, BeliefTrust(World, A, B));
	BeliefHear(World, IB, B, TellA, BeliefTrust(World, B, A));
}

void BeliefHelpAtHarvest(FSimWorld& World, FNpcId Helper, FLocationId HostHome)
{
	if (!World.Belief.bLearn) { return; }
	const FNpcRecord* R = World.FindNpc(Helper);
	if (!R || !IsSimulatedNpc(*R) || !HostHome.IsValid() || R->State.Home == HostHome) { return; }
	const FLocationId HelperHome = R->State.Home;
	BeliefFindOrAdd(World, HelperHome);
	BeliefFindOrAdd(World, HostHome);
	const int32 IHelper = BeliefFind(World, HelperHome);
	const int32 IHost = BeliefFind(World, HostHome);
	const FSimHouseBelief TellHelper = World.HouseBeliefs[IHelper];
	const FSimHouseBelief TellHost = World.HouseBeliefs[IHost];
	// On travaille cote a cote toute la journee : la confiance d'un voisin qu'on aide. Il voit le champ de pres.
	BeliefHear(World, IHelper, Helper, TellHost, World.Belief.TrustBasePerMille);
	BeliefHear(World, IHost, FNpcId(), TellHelper, World.Belief.TrustBasePerMille);
}

void BeliefTavernVisit(FSimWorld& World, FNpcId Visitor)
{
	const FBeliefRules& R = World.Belief;
	if (!R.bLearn || R.TavernTalkers <= 0) { return; }
	const FNpcRecord* Me = World.FindNpc(Visitor);
	if (!Me || !IsSimulatedNpc(*Me)) { return; }

	// Il parle avec un des derniers clients, tire au sort parmi ceux qui ne sont pas de sa maison.
	TArray<FNpcId, TInlineAllocator<16>> Others;
	for (const FNpcId Id : World.TavernTalkers)
	{
		const FNpcRecord* Other = World.FindNpc(Id);
		if (Other && IsSimulatedNpc(*Other) && Other->State.Home != Me->State.Home) { Others.Add(Id); }
	}
	if (Others.Num() > 0)
	{
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Rumor), Visitor.Value), (uint64)World.Now + 1));
		BeliefTalk(World, Visitor, Others[(int32)Rng.RangeInt(0, Others.Num() - 1)]);
	}

	// Puis il reste dans la memoire du lieu : le prochain client pourra lui avoir parle.
	if (World.TavernTalkers.Contains(Visitor)) { return; }
	if (World.TavernTalkers.Num() < R.TavernTalkers) { World.TavernTalkers.Add(Visitor); return; }
	World.TavernNext = FMath::Clamp(World.TavernNext, 0, World.TavernTalkers.Num() - 1);
	World.TavernTalkers[World.TavernNext] = Visitor;
	World.TavernNext = (World.TavernNext + 1) % World.TavernTalkers.Num();
}

void BeliefFoundHousehold(FSimWorld& World, FLocationId House, FLocationId FatherHome, FLocationId MotherHome)
{
	if (!World.Belief.bLearn || !House.IsValid()) { return; }
	const FSimHouseBelief F = BeliefOf(World, FatherHome);
	const FSimHouseBelief M = BeliefOf(World, MotherHome);
	FSimHouseBelief B;
	B.Home = House;
	B.Lineage = F.Lineage;                                     // les prejuges du pere sur chaque terre
	B.YearsKnown = FMath::Max(F.YearsKnown, M.YearsKnown);
	// Ce qu'ils ont vecu enfants dans la maison natale, ils l'ont vecu : la crue qui a noye le champ du pere, ils l'ont vue.
	B.BadLived = FMath::Max(F.BadLived, M.BadLived);
	B.BadHeard = FMath::Max(F.BadHeard, M.BadHeard);
	B.FloodLived = FMath::Max(F.FloodLived, M.FloodLived);
	B.FloodHeard = FMath::Max(F.FloodHeard, M.FloodHeard);
	B.FloodLineDm = FMath::Max(F.FloodLineDm, M.FloodLineDm);   // les mises en garde des deux familles
	B.FloodAgo = FMath::Min(F.FloodAgo, M.FloodAgo);             // et la peur de la derniere crue, s'ils l'ont vue enfants
	B.SkillYears = BeliefSat((int32)FMath::Max(F.SkillYears, M.SkillYears) * World.Belief.InheritSkillPerMille / BeliefOne);
	for (int32 k = 0; k < 3; ++k)
	{
		B.KnownX[k] = F.KnownX[k];
		B.KnownY[k] = F.KnownY[k];
		B.KnownSeen[k] = F.KnownSeen[k];
	}
	World.HouseBeliefs[BeliefFindOrAdd(World, House)] = B;
}

void BeliefJoinHousehold(FSimWorld& World, FLocationId House, FLocationId From)
{
	if (!World.Belief.bLearn || !House.IsValid() || !From.IsValid() || House == From) { return; }
	const FSimHouseBelief F = BeliefOf(World, From);
	FSimHouseBelief& B = World.HouseBeliefs[BeliefFindOrAdd(World, House)];
	BeliefMergeTold(B, F);
	B.FloodLineDm = FMath::Max(B.FloodLineDm, F.FloodLineDm);
	for (int32 k = 0; k < 3; ++k)
	{
		if (F.KnownSeen[k] > 0) { BeliefRemember(B, FIntPoint(F.KnownX[k], F.KnownY[k]), World.Belief.KnownSeenMax); }
	}
}

// =====================================================================
//  Debug
// =====================================================================
bool ValidateBeliefs(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.HouseBeliefs.Num(); ++i)
	{
		const FSimHouseBelief& B = World.HouseBeliefs[i];
		if (!FindLocation(World, B.Home)) { OutError = FString::Printf(TEXT("croyances d'une maison inconnue %u"), B.Home.Value); return false; }
		if (i > 0 && World.HouseBeliefs[i - 1].Home.Value >= B.Home.Value)
		{
			OutError = FString::Printf(TEXT("croyances mal triees ou en double a la maison %u"), B.Home.Value);
			return false;
		}
	}
	return true;
}

FString FormatBelief(const FSimWorld& World, const FSimHouseBelief& B)
{
	FString Known;
	for (int32 k = 0; k < 3; ++k)
	{
		if (B.KnownSeen[k] > 0) { Known += FString::Printf(TEXT(" bloc (%d, %d) vu %d fois ;"), B.KnownX[k], B.KnownY[k], B.KnownSeen[k]); }
	}
	const FString Fear = B.FloodAgo < World.Belief.FearYears ? FString::Printf(TEXT(" (la derniere il y a %d an(s), elle fait encore peur)"), B.FloodAgo) : FString();
	return FString::Printf(TEXT("croit que l'eau monte a %d,%d m ; crues : %d vecue(s)%s, %d racontee(s), risque %d pour mille par an ; ")
		TEXT("mauvaises annees : %d vecue(s), %d racontee(s), risque %d pour mille ; %d ans de culture, erreur +-%d pour mille sur une terre inconnue ; ")
		TEXT("se souvient de %d ans ; champs de voisins retenus :%s"),
		B.FloodLineDm / 10, B.FloodLineDm % 10, B.FloodLived, *Fear, B.FloodHeard, BeliefFloodYearPerMille(World, B),
		B.BadLived, B.BadHeard, BeliefBadYearPerMille(World, B), B.SkillYears, BeliefErrorPerMille(World, B),
		B.YearsKnown, Known.IsEmpty() ? TEXT(" aucun") : *Known);
}

FString DescribeBeliefs(const FSimWorld& World)
{
	const int32 N = World.HouseBeliefs.Num();
	if (N == 0) { return TEXT("Croyances : aucun foyer n'a encore rien appris"); }
	TArray<int32> Lines;
	int32 FloodLived = 0, FloodHeard = 0, BadLived = 0, Imitating = 0;
	int64 Error = 0;
	for (const FSimHouseBelief& B : World.HouseBeliefs)
	{
		Lines.Add(B.FloodLineDm);
		FloodLived += B.FloodLived > 0 ? 1 : 0;
		FloodHeard += B.FloodLived == 0 && B.FloodHeard > 0 ? 1 : 0;
		BadLived += B.BadLived > 0 ? 1 : 0;
		Imitating += B.KnownSeen[0] + B.KnownSeen[1] + B.KnownSeen[2] > 0 ? 1 : 0;
		Error += BeliefErrorPerMille(World, B);
	}
	Lines.Sort();
	return FString::Printf(TEXT("Croyances : %d foyers ; hauteur crue de l'eau (dm) : min %d, mediane %d, max %d ; ")
		TEXT("crue vecue par %d foyers, seulement entendue par %d ; mauvaise annee vecue par %d ; %d retiennent le champ d'un voisin ; erreur moyenne +-%lld pour mille"),
		N, Lines[0], Lines[N / 2], Lines[N - 1], FloodLived, FloodHeard, BadLived, Imitating, Error / N);
}

// =====================================================================
//  Sauvegarde
// =====================================================================
FArchive& operator<<(FArchive& Ar, FSimHouseBelief& B)
{
	Ar << B.Home << B.Lineage << B.YearsKnown << B.BadLived << B.BadHeard << B.FloodLived << B.FloodHeard;
	Ar << B.FloodLineDm << B.SkillYears << B.YearFlags;
	for (int32 k = 0; k < 3; ++k) { Ar << B.KnownX[k] << B.KnownY[k] << B.KnownSeen[k]; }
	Ar << B.FloodAgo;
	return Ar;
}
