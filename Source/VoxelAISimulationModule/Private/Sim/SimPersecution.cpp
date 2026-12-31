#include "Sim/SimRealm.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Random/SimSeed.h"

// Phase 11B : une loi vise une religion. Ce fichier calcule ce qu'elle fait aux gens, et rien d'autre : ce qu'on en voit,
// ce sont des metiers perdus, des voisins qui parlent, des familles qui partent. Aucun texte ne lui donne raison.
// Bornes : jamais un moins de 16 ans, jamais une torture de plus que la phase 9, jamais a l'initiative du ki. Noms prefixes "Hun".
namespace
{
	constexpr int32 HunOne = 1000;
	int32 HunToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 HunDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Realm), 200 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	FSimFaith* HunFaith(FSimWorld& World, const FNpcRecord& R)
	{
		const int32 At = (int32)(&R - World.Population.GetData());
		return World.Faiths.IsValidIndex(At) ? &World.Faiths[At] : nullptr;
	}

	bool HunHides(const FSimWorld& World, const FNpcRecord& R) { const FSimFaith* F = FaithOf(World, R); return F && F->Has(FaithFlag::Hides); }

	/** Un adulte de chaque maison voisine : le plus vieux. */
	void HunNeighbours(const FSimWorld& World, FLocationId Home, TArray<FNpcId>& Out)
	{
		const int32 At = (int32)Home.Value - 1;
		if (!World.NeighboursOfLocation.IsValidIndex(At)) { return; }
		for (const int32 N : World.NeighboursOfLocation[At])
		{
			const FNpcRecord* Best = nullptr;
			for (const FNpcRecord& R : World.Population)
			{
				if (!IsSimulatedNpc(R) || R.State.Home != World.Locations[N].Id || R.GetAgeYears(World.Now) < 18) { continue; }
				if (!Best || R.Identity.BirthTime < Best->Identity.BirthTime) { Best = &R; }
			}
			if (Best) { Out.Add(Best->Identity.Id); }
		}
	}

	bool HunLeave(FSimWorld& World, FNpcId Who, const TCHAR* How)
	{
		const FNpcRecord* R = World.FindNpc(Who);
		if (!R || IsNoble(World, *R)) { return false; }
		const FLocationId Home = R->State.Home;
		const int32 Age = R->GetAgeYears(World.Now);
		if (!FamilyLeaves(World, Home)) { return false; }          // toute la maison ensemble : aucun enfant n'est separe des siens
		World.RealmStats.Hunt = FString::Printf(TEXT("jour %d : la famille de %u (%d ans) quitte le village a cause de sa foi, %s."), HunToday(World), Who.Value, Age, How);
		return true;
	}
}

bool IsHunted(const FSimWorld& World, const FNpcRecord& R)
{
	if (!RealmOn(World) || World.Realm.Here.Hunted <= 0 || !IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { return false; }
	const FSimFaith* F = FaithOf(World, R);
	return F && SchoolDef(World, F->School) && (uint8)PowerOfSchool(World, F->School) == World.Realm.Here.Target;
}

bool IsTradeClosedTo(const FSimWorld& World, const FNpcRecord& R, const FSimJobDef& Job)
{
	// Les metiers payes par la halle. Pas ceux dont le village ne peut pas se passer.
	return RealmOn(World) && World.Realm.Here.Hunted >= Persecute::ClosedTrades && Job.bTownPaid && !Job.bEssential && IsHunted(World, R) && !HunHides(World, R);
}

void PersecutionLaw(FSimWorld& World, int32 From, int32 To)
{
	const FSimRealm& M = World.Realm;
	if (To > From && !MayStartReligiousHostility(World, SchoolByName(World, M.States[M.Mine].School))) { ++World.RealmStats.KiHunts; }
	if (To <= 0)
	{
		for (FSimFaith& F : World.Faiths) { F.Flags = (uint8)(F.Flags & ~(FaithFlag::Hides | FaithFlag::Stood)); }   // on n'a plus a se cacher
		return;
	}
	if (To <= From) { return; }
	TArray<FNpcId> Fired;
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		FSimFaith* F = IsHunted(World, R) ? HunFaith(World, R) : nullptr;
		if (!F) { continue; }
		const FNpcId Id = R.Identity.Id;
		AddFeeling(World, Id, EEmotion::Fear, 120 + 60 * To, EFeelingCause::Danger, 0);
		// Certains en sortent plus croyants : +5 a +15, selon le courage. Une fois par persecution.
		const int32 Courage = PersonalityAt(World, R, EPersonalityAxis::Courage);
		if (!F->Has(FaithFlag::Stood) && HunDraw(World, 1, Id.Value, (uint64)HunToday(World), 199) < 100 + Courage)
		{
			F->Flags |= FaithFlag::Stood;
			DriftFaith(World, Id, 5 + (Courage + 100) / 20);
		}
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		if (Job && IsTradeClosedTo(World, R, *Job)) { Fired.Add(Id); }
	}
	for (const FNpcId Id : Fired)
	{
		FNpcRecord* R = World.FindNpc(Id);                         // il finit sa journee ; demain, on ne veut plus de lui
		R->State.Job = FJobId();
		World.Offices.RemoveAll([Id](const FSimOffice& O) { return O.Npc == Id; });
		AddFeeling(World, Id, EEmotion::Anger, 400, EFeelingCause::Wronged, 0);
		++World.RealmStats.LostJobs;
	}
}

bool Denounce(FSimWorld& World, FNpcId By, FNpcId Whom)
{
	const FNpcRecord* B = World.FindNpc(By);
	const FNpcRecord* W = World.FindNpc(Whom);
	if (!RealmOn(World) || World.Realm.Here.Hunted <= 0 || !B || !W || By == Whom || !IsSimulatedNpc(*B) || !IsSimulatedNpc(*W) || W->GetAgeYears(World.Now) < 16 || B->GetAgeYears(World.Now) < 16) { return false; }
	const FSimFaith* F = FaithOf(World, *B);
	if (!F || !MayStartReligiousHostility(World, F->School)) { return false; }   // la meme regle, au meme endroit
	++World.RealmStats.Denounced;
	AddGrievance(World, Whom, By, EGrievanceCause::Threat, 350);
	const int32 Level = World.Realm.Here.Hunted;
	if (Level == Persecute::Exile && IsHunted(World, *W))
	{
		if (HunLeave(World, Whom, TEXT("chassee apres une denonciation"))) { ++World.RealmStats.Exiled; return true; }
	}
	if (Level < Persecute::Heresy) { return true; }
	// Une affaire comme une autre : un plaignant, des temoins qui ont vu ou non, un juge. Jamais « grave » : pas de torture.
	const FNpcId Priest = FindClergy(World);
	const FNpcId Offended = Priest.IsValid() && Priest != Whom ? Priest : By;
	const FLocationId Home = W->State.Home;
	const int32 Today = HunToday(World);
	WitnessFact(World, By, EFactType::Heresy, Whom, Offended.Value);
	TArray<FNpcId> Around;
	HunNeighbours(World, Home, Around);
	if (IsHunted(World, *W)) { for (const FNpcId N : Around) { if (N != By && HunDraw(World, 2, N.Value, Whom.Value) < World.RealmRules.SeenPerMille) { WitnessFact(World, N, EFactType::Heresy, Whom, Offended.Value); } } }
	const FSimLocation* L = FindLocation(World, Home);
	if (OpenCase(World, EFactType::Heresy, Offended, By, Home, L ? FIntPoint(L->PositionMeters.X, L->PositionMeters.Y) : FIntPoint::ZeroValue, Today, 0, false) != 0) { ++World.RealmStats.Heresy; }
	return true;
}

void PersecutionMonth(FSimWorld& World)
{
	if (!RealmOn(World) || World.Realm.Here.Hunted <= 0) { return; }
	const FRealmRules& X = World.RealmRules;
	const int32 Level = World.Realm.Here.Hunted, Today = HunToday(World), Month = SimCalendar::ToDate(World.Now).Month;
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	const uint8 Official = SchoolByName(World, World.Realm.States[World.Realm.Mine].School);
	TArray<bool> Taxed;
	Taxed.SetNumZeroed(World.Locations.Num());
	for (int32 i = 0; i < World.Population.Num(); ++i)             // personne n'est ajoute dans cette boucle
	{
		if (!IsHunted(World, World.Population[i])) { continue; }
		const FNpcId Id = World.Population[i].Identity.Id;
		const FLocationId Home = World.Population[i].State.Home;
		const int32 At = (int32)Home.Value - 1;
		const bool bHides = HunHides(World, World.Population[i]);
		if (!bHides && Taxed.IsValidIndex(At) && !Taxed[At] && Hall)
		{
			Taxed[At] = true;
			FSimLocation& L = World.Locations[At];
			const int64 Part = FMath::Max<int64>(0, L.Money - (int64)World.Economy.StartPursePerMouth * L.Mouths / 4) * X.HuntTax / HunOne;   // jamais ce qui sert a manger
			PayMoney(L, *Hall, Part);
			World.RealmStats.HuntTax += Part;
		}
		if ((int32)(Id.Value % 12) != Month) { continue; }           // une fois par an, chacun y repense

		const FNpcRecord& R = World.Population[i];
		const FSimFaith* F = FaithOf(World, R);
		const int32 Courage = PersonalityAt(World, R, EPersonalityAxis::Courage), Fear = EmotionLevel(World, R, EEmotion::Fear);
		TArray<FNpcId> Around;
		HunNeighbours(World, Home, Around);
		int32 Score[4];                                             // tenir, se cacher, se convertir, fuir
		Score[0] = 3 * F->Faith + 2 * Courage + ValueAt(World, R, ESimValue::Honour) + (bHides ? -100 : 0);
		Score[1] = 260 - 2 * Courage + Fear / 4 + 40 * Level;
		Score[2] = Level >= Persecute::Convert ? 260 - 3 * F->Faith + 40 * Level - Courage : MIN_int32 / 2;
		Score[3] = Level >= Persecute::Convert ? 60 * Level + Fear / 4 + (FindParcel(World, Home) ? -250 : 60) : MIN_int32 / 2;
		int32 Best = 0;
		for (int32 k = 0; k < 4; ++k) { Score[k] += HunDraw(World, 10 + (uint64)k, Id.Value, (uint64)Today, 200); if (Score[k] > Score[Best]) { Best = k; } }
		if (Best == 3)
		{
			FNpcId Friend;                                          // quelqu'un prete une charrette, et se tait
			for (const FNpcId N : Around) { const FNpcRecord* O = World.FindNpc(N); if (GetOpinion(World, N, Id, World.Now) >= 35 && ValueAt(World, *O, ESimValue::Honour) >= 45) { Friend = N; break; } }
			if ((Friend.IsValid() || HunDraw(World, 3, Id.Value, (uint64)Today) < 300) && HunLeave(World, Id, Friend.IsValid() ? TEXT("de nuit, avec l'aide d'un voisin") : TEXT("seule")))
			{
				World.RealmStats.HelpedFlee += Friend.IsValid() ? 1 : 0;
				continue;
			}
			Best = 1;
		}
		FSimFaith* Mine = HunFaith(World, R);
		if (Best == 2)
		{
			if (ConsiderSchool(World, Id, Official, 100000)) { ++World.RealmStats.Converted; continue; }
			Best = 1;                                               // le pretre ne se convertit pas
		}
		if (Best == 1 && !bHides) { Mine->Flags |= FaithFlag::Hides; ++World.RealmStats.Hid; }
		if (Best == 0) { Mine->Flags = (uint8)(Mine->Flags & ~FaithFlag::Hides); ++World.RealmStats.Stood; }

		// Les voisins. Celui qui se cache n'est vu que parfois.
		for (const FNpcId N : Around)
		{
			const FNpcRecord* O = World.FindNpc(N);
			const FSimFaith* OF = FaithOf(World, *O);
			if (!OF || (uint8)PowerOfSchool(World, OF->School) == World.Realm.Here.Target) { continue; }
			if (Mine->Has(FaithFlag::Hides) && HunDraw(World, 4, N.Value, Id.Value * 400ull + (uint64)(Today / 365)) >= X.SeenPerMille) { continue; }
			const int32 Likes = GetOpinion(World, N, Id, World.Now), Honour = ValueAt(World, *O, ESimValue::Honour);
			if (Mine->Has(FaithFlag::Hides) && ValueAt(World, *O, ESimValue::Money) >= 65 && Honour <= 40 && Likes < 30
				&& !World.Blackmails.ContainsByPredicate([&](const FSimBlackmail& B) { return B.By == N && B.Payer == Id; }))
			{
				World.Blackmails.Add({ N, Id, Today + 1, Today + 1 + 365 });   // il vend son silence
				++World.RealmStats.Profited;
				break;
			}
			const int32 Zeal = -3 * Likes + 3 * (OF->Faith - 50) + 2 * (50 - Honour) + PersonalityAt(World, *O, EPersonalityAxis::Aggressiveness) + HunDraw(World, 5, N.Value, (uint64)Today, 150);
			if (Zeal > World.RealmRules.DenounceFrom && Denounce(World, N, Id)) { break; }
		}
	}
}
