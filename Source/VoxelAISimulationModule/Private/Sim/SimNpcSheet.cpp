#include "Sim/SimNpcSheet.h"
#include "Sim/SimWorld.h"
#include "Sim/SimMind.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimUtility.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimJustice.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimPlot.h"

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
		const FSimLandChoice* Choice = FindLandChoice(World, R.State.Home);
		if (!P)
		{
			if (Job && Job->bWorksLand) { Text += TEXT("  Terre : AUCUNE. Un paysan sans champ ne recolte rien.\n"); }
			if (Choice) { Text += TEXT("    ") + FormatLandChoice(World, *Choice) + TEXT("\n"); }
			return;
		}
		const FLandRules& Rules = World.LandRules;
		const FIntPoint Center = P->CenterMeters();
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		const double Distance = Home ? FVector2D::Distance(FVector2D(Center.X, Center.Y), FVector2D(Home->PositionMeters.X, Home->PositionMeters.Y)) : 0.0;

		Text += FString::Printf(TEXT("  Terre du foyer : %.2f ha en (%d m, %d m), a %.0f m de la maison\n"), P->AreaM2() / 10000.0, Center.X, Center.Y, Distance);
		Text += FString::Printf(TEXT("    qualite %d pour mille (1000 = terre parfaite)\n"), P->QualityPerMille);
		// La tenure : la terre est au seigneur, le foyer la tient contre le champart.
		const int32 Held = (int32)(World.Now / SimTime::Day) - P->HeldSinceDay;
		Text += FString::Printf(TEXT("    tenue depuis %d ans et %d jours, champart %d pour mille de la moisson ; bandes %s%s"),
			Held / SimCalendar::DaysPerYear, Held % SimCalendar::DaysPerYear, World.Tenure.RentPerMille,
			P->HasFlag(ParcelFlag::RowSoles) ? TEXT("est-ouest (le long de la pente)") : TEXT("nord-sud"),
			P->HasFlag(ParcelFlag::Terraces) ? (P->IsTerraced() ? TEXT(", en terrasses") : TEXT(", terrasses a batir")) : TEXT(""));
		if (P->PrepMinutesLeft > 0)
		{
			Text += FString::Printf(TEXT(" ; encore %d h de %s avant le premier labour"), P->PrepMinutesLeft / 60,
				P->HasFlag(ParcelFlag::Clearing) ? TEXT("defrichement") : TEXT("preparation"));
		}
		Text += TEXT("\n");
		if (Choice) { Text += TEXT("    ") + FormatLandChoice(World, *Choice) + TEXT("\n"); }
		// Chez le chef de foyer seulement : la liste coute un passage sur la population.
		if (HouseholdHead(World, R.State.Home) == R.Identity.Id)
		{
			TArray<FLandOption> Options;
			EvaluateLandOptions(World, R.State.Home, Options);
			Text += FString::Printf(TEXT("    prudence %d pour mille ; ce qu'il verrait aujourd'hui :\n"), HouseholdPrudence(World, R.State.Home));
			for (int32 o = 0; o < Options.Num() && o < 5; ++o) { Text += TEXT("      ") + FormatLandOption(Options[o]) + TEXT("\n"); }
		}
		if (World.Land.IsValid())
		{
			Text += FString::Printf(TEXT("    au milieu : %s\n"), *FormatLandCell(Rules, *World.Land, SimLand::CellOfMeters(Center.X, Center.Y)));
		}
		Text += FString::Printf(TEXT("    moissonne cette annee : %d kg ; l'an dernier : %d kg ; a semer : %s a l'automne, %s au printemps\n"),
			(int32)P->YearHarvest, (int32)P->LastHarvest, CropName(P->WinterCrop), CropName(P->SpringCrop));
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s) { Text += TEXT("    ") + FormatSole(World, *P, s) + TEXT("\n"); }
		Text += FString::Printf(TEXT("    au champ : %s\n"), *SheetStock(World, P->Place));
	}

	// Le foyer : ce qu'il a, combien de temps il tient, ce qu'il doit garder.
	void SheetAppendHousehold(const FSimWorld& World, const FNpcRecord& R, FString& Text)
	{
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		if (!World.Eco.IsReady() || !Home) { return; }
		const FHomeFood F = CountHomeFood(World, *Home);
		Text += FString::Printf(TEXT("  Grenier : %d repas prets, %d kg de grain libre, de quoi tenir %d jours ; %d kg gardes pour semer et nourrir les betes\n"),
			F.Portions, F.TotalFreeKg, F.DaysLeft, F.ReservedKg);
		Text += FString::Printf(TEXT("  Bourse du foyer : %lld deniers%s ; reveils le ventre vide : %d (mort a %d)\n"),
			Home->Money, Home->Money < 0 ? TEXT(" (une dette envers la halle)") : TEXT(""), (int32)R.State.HungryDays, World.Economy.HungerDeathDays);
		if (IsRationing(World, F)) { Text += FString::Printf(TEXT("  Disette : la halle n'a que %d pour mille de ce qu'il faudrait d'ici la moisson, on ne mange que le soir\n"), GrainPlenty(World)); }
		const FSimErrand E = FindErrand(World, R, F);
		if (E.Via.IsValid()) { Text += FString::Printf(TEXT("  Course a faire : %s (urgence %d)\n"), E.Why, E.Urgency); }
		// Ce que le foyer croit de la terre : c'est avec cela, et non avec la verite, qu'il choisit ses champs.
		Text += TEXT("  Croyances du foyer : ") + FormatBelief(World, BeliefOf(World, R.State.Home)) + TEXT("\n");
	}

	// Les options pesees par l'utilite, en ce moment, avec les termes de chaque score (phase 6). Rien n'est tire au sort :
	// la fleche montre la meilleure, celle qu'il prendrait s'il reconsiderait maintenant.
	void SheetAppendOptions(FSimWorld& World, const FNpcRecord& R, FString& Text)
	{
		if (!World.DailyLife.bUseUtility)
		{
			const FSimActivityChoice Choice = ChooseActivityDumb(World, R);
			Text += FString::Printf(TEXT("  S'il devait choisir maintenant (regle simple, sans score) : %s\n"), ActivityName(Choice.Type));
			return;
		}
		FActivityOptions Options;
		ScoreActivityOptions(World, R, Options);
		int32 Best = 0;
		for (int32 i = 1; i < Options.Num(); ++i) { if (Options[i].Score > Options[Best].Score) { Best = i; } }
		const int32 Current = FindCurrentOption(R, Options);
		Text += FString::Printf(TEXT("  Options (score 0 = impossible ; poids 1000 = neutre ; la fleche = la meilleure ; il ne change que si elle bat %s de %d %%) :\n    "),
			Current == INDEX_NONE ? TEXT("rien (son activite n'est plus une option)") : ActivityOptionName(Options[Current].Option), World.Mind.SwitchMargin / 10);
		Text += FormatActivityOptions(Options, Best);
		Text += TEXT("\n  Esprit : ") + FormatMind(World, R.Identity.Id) + TEXT("\n");
		if (const FSimPausedWork* Paused = FindPausedWork(World, R.Identity.Id))
		{
			Text += FString::Printf(TEXT("  Travail laisse en plan : %s, encore %d minutes (depuis le jour %d)\n"), *Paused->Recipe.ToString(), Paused->MinutesLeft, Paused->Day);
		}
	}
}

// Le casier TEL QUE CONNU : les affaires jugees. La verite n'est pas ici, elle est dans VoxelAI.Truth.
static FString SheetRecord(const FSimWorld& World, FNpcId Id)
{
	FString Text;
	if (const FSimPlot* P = FindPlot(World, Id)) { Text += FString::Printf(TEXT("  Projet : contre %u, etape %d, %d essais, depuis le jour %d\n"), P->Target.Value, (int32)P->Stage, P->Tries, P->StartDay); }
	int32 Guilty = 0, Freed = 0, Open = 0;
	for (const FSimCase& C : World.Cases)
	{
		if (C.Verdict == (uint8)EVerdict::Open) { Open += C.Suspects.ContainsByPredicate([Id](const FSimSuspect& S) { return S.Npc == Id; }) ? 1 : 0; }
		else if (C.Accused == Id) { (C.Verdict == (uint8)EVerdict::Guilty ? Guilty : Freed) += 1; }
	}
	if (Guilty + Freed + Open > 0) { Text += FString::Printf(TEXT("  Casier connu : %d condamnations, %d relaxes, suspect dans %d affaires ouvertes\n"), Guilty, Freed, Open); }
	if (const FSimSentence* S = FindHeld(World, Id)) { Text += FString::Printf(TEXT("  Peine en cours : %s, jusqu'au jour %d\n"), S->Kind == (uint8)ESentence::Pillory ? TEXT("pilori") : TEXT("cachot"), S->UntilDay); }
	Text += FormatFaithSheet(World, Id);                       // phase 11A
	Text += FormatRankSheet(World, Id);                        // phase 11C, dans la fiche depuis la 11E
	if (const FSimOutlaw* O = FindOutlaw(World, Id)) { Text += FString::Printf(TEXT("  Hors-la-loi depuis le jour %d%s\n"), O->SinceDay, O->bKilled ? TEXT(", pour un meurtre") : TEXT("")); }
	return Text;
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
	Text += FormatDisasterSheet(World, Id);                        // phase 12A

	Text += TEXT("  Caractere (-100 a +100, naissance + vie) :");
	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { Text += FString::Printf(TEXT(" %s %+d"), SheetAxisNames[a], PersonalityAt(World, *R, (EPersonalityAxis)a)); }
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
	Text += FormatEmotionSheet(World, Id);                     // phase 7 : emotions, valeurs, ecarts de caractere, phobies, ruptures
	if (World.Bond.bEnabled) { Text += FormatBondSheet(World, Id) + TEXT("\n") + FormatCoupleSheet(World, Id) + TEXT("\n"); }   // phase 8
	if (FamilyOn(World)) { Text += FormatFamilySheet(World, Id) + TEXT("\n"); }
	Text += FormatTradeSheet(World, Id);                       // phase 10A ; vide si elle est coupee
	Text += FormatDebtSheet(World, Id);                        // phase 10B
	if (HealthOn(World)) { Text += FormatHealthSheet(World, Id) + TEXT("\n"); }
	if (TalkOn(World)) { Text += FormatTalkSheet(World, Id) + TEXT("\n"); }
	if (ConflictOn(World)) { Text += FormatConflictSheet(World, Id) + TEXT("\n") + FormatInjurySheet(World, Id) + SheetRecord(World, Id); }   // phase 9
	SheetAppendHousehold(World, *R, Text);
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
		Text += FString::Printf(TEXT("parcelle %d en (%d m, %d m) : qualite %d, moisson %d kg cette annee, %d l'an dernier, maison %u, tenue depuis le jour %d%s%s\n"),
			Order[i], C.X, C.Y, (int32)P.QualityPerMille, (int32)P.YearHarvest, (int32)P.LastHarvest, P.Home.Value, P.HeldSinceDay,
			P.HasFlag(ParcelFlag::Terraces) ? TEXT(", terrasses") : TEXT(""), P.PrepMinutesLeft > 0 ? TEXT(", en preparation") : TEXT(""));
	}
	return Text;
}
