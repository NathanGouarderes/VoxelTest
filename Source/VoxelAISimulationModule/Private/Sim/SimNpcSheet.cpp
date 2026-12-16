#include "Sim/SimNpcSheet.h"
#include "Sim/SimWorld.h"
#include "Sim/SimUtility.h"
#include "Sim/SimCalendar.h"

namespace
{
	// Noms prefixes "Sheet" : uniques dans le build unity.
	const TCHAR* const SheetNeedNames[(int32)ENeed::Count] = { TEXT("faim"), TEXT("soif"), TEXT("fatigue"), TEXT("stress") };
	const TCHAR* const SheetAxisNames[(int32)EPersonalityAxis::Count] = { TEXT("courage"), TEXT("ambition"), TEXT("sociabilite"),
		TEXT("agressivite"), TEXT("honnetete"), TEXT("curiosite"), TEXT("discipline"), TEXT("loyaute") };

	FString SheetPlace(const FSimWorld& World, FLocationId Id)
	{
		const FSimLocation* L = FindLocation(World, Id);
		if (!L) { return TEXT("nulle part"); }
		return FString::Printf(TEXT("%s %u (%d m, %d m)"), L->PlaceType.IsNone() ? TEXT("lieu") : *L->PlaceType.ToString(),
			Id.Value, L->PositionMeters.X, L->PositionMeters.Y);
	}

	FString SheetStock(const FSimWorld& World, FLocationId Id)
	{
		const FSimLocation* L = FindLocation(World, Id);
		if (!L || L->Stock.Num() == 0) { return TEXT("vide"); }
		// Un outil occupe une ligne par unite : on les regroupe pour l'affichage, dans l'ordre d'apparition.
		TArray<TPair<FName, int32>> Totals;
		for (const FSimStockLine& Line : L->Stock)
		{
			TPair<FName, int32>* Found = Totals.FindByPredicate([&Line](const TPair<FName, int32>& T) { return T.Key == Line.Good; });
			if (Found) { Found->Value += Line.Quantity; }
			else { Totals.Emplace(Line.Good, Line.Quantity); }
		}
		FString Text;
		for (const TPair<FName, int32>& T : Totals)
		{
			Text += FString::Printf(TEXT("%s%s %d"), Text.IsEmpty() ? TEXT("") : TEXT(", "), *T.Key.ToString(), T.Value);
		}
		return Text;
	}

	void SheetAppendLand(const FSimWorld& World, const FNpcRecord& R, FString& Text)
	{
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		const FSimParcel* P = FindParcel(World, R.State.Home);
		if (!P)
		{
			if (Job && Job->bWorksLand) { Text += TEXT("  Terre : AUCUNE. Un paysan sans champ ne recolte rien.\n"); }
			return;
		}
		const FLandRules& Rules = World.LandRules;
		const int32 Season = SeasonPerMilleAt(Rules, World.Now);
		const int32 Daily = ParcelDailyMinutes(Rules, *P);
		const int32 Today = (int32)(World.Now / SimTime::Day);
		const int32 Done = P->WorkedDay == Today ? P->WorkedMinutes : 0;
		const FIntPoint Center = P->CenterMeters();
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		const double Distance = Home ? FVector2D::Distance(FVector2D(Center.X, Center.Y), FVector2D(Home->PositionMeters.X, Home->PositionMeters.Y)) : 0.0;

		Text += FString::Printf(TEXT("  Terre du foyer : %.2f ha en (%d m, %d m), a %.0f m de la maison\n"), P->AreaM2() / 10000.0, Center.X, Center.Y, Distance);
		Text += FString::Printf(TEXT("    qualite %d pour mille (1000 = terre parfaite)\n"), P->QualityPerMille);
		if (World.Land.IsValid())
		{
			Text += FString::Printf(TEXT("    au milieu : %s\n"), *FormatLandCell(Rules, *World.Land, SimLand::CellOfMeters(Center.X, Center.Y)));
		}
		Text += FString::Printf(TEXT("    aujourd'hui : %d minutes de travail utile faites sur %d ; saison %d pour mille\n"), Done, Daily, Season);
		Text += FString::Printf(TEXT("    une journee pleine rapporte %.1f de ble en cette saison, une annee pleine %.0f ; recolte cette annee : %d\n"),
			HarvestMicro(Rules, *P, Season, Daily) / 1.0e6, HarvestMicro(Rules, *P, 1000, Daily) * 365 / 1.0e6, (int32)P->YearHarvest);
		Text += FString::Printf(TEXT("    au champ : %s\n"), *SheetStock(World, P->Place));
	}

	// Les options pesees par l'utilite, en ce moment. Le tirage au sort est refait avec un flux A PART : il ne consomme
	// aucun tirage de la simulation. Le journal des decisions est rendu tel qu'il etait.
	void SheetAppendOptions(FSimWorld& World, const FNpcRecord& R, FString& Text)
	{
		if (!World.DailyLife.bUseUtility)
		{
			const FSimActivityChoice Choice = ChooseActivityDumb(World, R);
			Text += FString::Printf(TEXT("  S'il devait choisir maintenant (regle simple, sans score) : %s\n"), ActivityName(Choice.Type));
			return;
		}
		const bool bRecorded = World.bRecordDecisions;
		World.bRecordDecisions = true;
		FSimRandom Rng(SimSeed::Combine(R.Identity.Seed, (uint64)World.Now));
		ChooseActivityByUtility(World, R, Rng);
		World.bRecordDecisions = bRecorded;
		const FString Line = World.DecisionLog.Num() > 0 ? World.DecisionLog.Pop() : FString();
		int32 Scores = INDEX_NONE;
		Text += TEXT("  S'il devait choisir maintenant (score 0 = impossible, la fleche = son choix) :\n    ");
		Text += Line.FindChar(TEXT(']'), Scores) ? Line.Mid(Scores + 2) : Line;
		Text += TEXT("\n");
	}
}

FString BuildNpcSheet(FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return FString::Printf(TEXT("PNJ %u : inconnu"), Id.Value); }
	const FSimTime Now = World.Now;

	FString Text = FString::Printf(TEXT("PNJ %u : %s, %d ans, %d cm  |  %s\n"), Id.Value,
		R->Identity.Sex == ENpcSex::Male ? TEXT("homme") : TEXT("femme"), R->GetAgeYears(R->State.bAlive ? Now : R->State.DeathTime),
		R->GetHeightCm(R->State.bAlive ? Now : R->State.DeathTime), *SimCalendar::FormatDate(Now));
	if (!R->State.bAlive)
	{
		return Text + FString::Printf(TEXT("  Mort : %s\n"), *SimCalendar::FormatDate(R->State.DeathTime));
	}

	Text += TEXT("  Caractere (-100 a +100) :");
	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { Text += FString::Printf(TEXT(" %s %+d"), SheetAxisNames[a], (int32)R->Identity.Personality[a]); }
	Text += TEXT("\n  Besoins (0 = satisfait, 1000 = critique) :");
	for (int32 n = 0; n < (int32)ENeed::Count; ++n)
	{
		Text += FString::Printf(TEXT(" %s %d (%+d par heure)"), SheetNeedNames[n], R->Needs[n].ValueAt(Now), R->Needs[n].RatePerHour);
	}

	int32 Household = 0;
	for (const FNpcRecord& O : World.Population) { Household += O.State.bAlive && O.State.Home == R->State.Home ? 1 : 0; }   // debug : un parcours complet suffit
	const FSimJobDef* Job = FindJob(World, R->State.Job);
	Text += FString::Printf(TEXT("\n  Foyer : %d personne(s), %s, a la maison : %s\n"), Household, *SheetPlace(World, R->State.Home), *SheetStock(World, R->State.Home));
	Text += FString::Printf(TEXT("  Metier : %s%s%s  |  argent %lld\n"), Job ? *Job->Name : TEXT("aucun"),
		Job ? TEXT(", travaille a ") : TEXT(""), Job ? *SheetPlace(World, FindWorkplaceOf(World, *R)) : TEXT(""), R->State.Money);
	Text += FString::Printf(TEXT("  En ce moment : %s%s\n"), *FormatActivity(World, Id), R->State.Activity.Arrive > Now ? TEXT(", en chemin") : TEXT(""));
	SheetAppendLand(World, *R, Text);
	SheetAppendOptions(World, *R, Text);
	return Text;
}

FNpcId FindSheetSubject(const FSimWorld& World)
{
	FNpcId First;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R)) { continue; }
		if (!First.IsValid()) { First = R.Identity.Id; }
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		if (Job && Job->bWorksLand && FindParcel(World, R.State.Home)) { return R.Identity.Id; }
	}
	return First;
}

FString DescribeParcels(const FSimWorld& World, int32 MaxLines)
{
	TArray<int32> Order;
	for (int32 p = 0; p < World.Parcels.Num(); ++p) { Order.Add(p); }
	Order.StableSort([&World](int32 A, int32 B) { return World.Parcels[A].QualityPerMille > World.Parcels[B].QualityPerMille; });
	FString Text;
	for (int32 i = 0; i < Order.Num() && i < MaxLines; ++i)
	{
		const FSimParcel& P = World.Parcels[Order[i]];
		const FIntPoint C = P.CenterMeters();
		Text += FString::Printf(TEXT("parcelle %d en (%d m, %d m) : qualite %d, recolte %d cette annee, maison %u\n"),
			Order[i], C.X, C.Y, (int32)P.QualityPerMille, (int32)P.YearHarvest, P.Home.Value);
	}
	return Text;
}
