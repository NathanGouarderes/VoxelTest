#include "Misc/AutomationTest.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimFieldView.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimLand.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la vue des champs (roadmap PNJ, phase 5) : ce que les joueurs voient avance avec le travail et ne recule pas.
// =====================================================================
namespace
{
	// Noms prefixes "ViewTest" : uniques dans le build unity.
	void ViewTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 5;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	// Ce que la vue montre de chaque sole, a l'instant T.
	struct FViewTestShown
	{
		uint32 Place = 0;
		int32 Sole = 0;
		EFarmStep Step = EFarmStep::Rest;
		double Done = 0.0;
	};

	void ViewTestShow(const FSimFieldView& View, double T, TArray<FViewTestShown>& Out)
	{
		Out.Reset();
		for (int32 p = 0; p < View.Parcels.Num(); ++p)
		{
			for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
			{
				Out.Add({ View.Parcels[p].Place, s, View.Parcels[p].Soles[s].Step, FieldView::DoneAt(View, p, s, T) });
			}
		}
	}
}

// ---------------------------------------------------------------------
//  Une annee de travail, regardee toutes les dix minutes comme le fait le jeu : le travail montre d'une sole ne recule
//  jamais pendant une etape, n'est jamais en dessous du vrai, et ne le devance pas de beaucoup.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFieldViewNeverBackTest, "VoxelSim.FieldView.NeverBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFieldViewNeverBackTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	ViewTestMakeWorld(World, 77, 20);
	TestTrue(TEXT("des parcelles"), World.Parcels.Num() > 0);
	FSimFieldView View;
	UpdateFieldView(World, View);

	TArray<FViewTestShown> Before, After;
	int32 Backs = 0, Below = 0, Steps = 0, Versions = 0, WorkersSeen = 0, RowsDone = 0;
	int64 MaxLead = 0, MaxIdleLead = 0, MaxLeft = 0;
	TMap<TPair<uint32, uint8>, TPair<uint8, int32>> Sessions;      // (champ, sole) -> (etape, seances finies depuis qu'elle a commence)
	int32 Read = 0;
	World.bRecordActionLog = true;
	int32 IdleLeads = 0;
	const FSimTime Slice = 10 * 60;
	const FSimTime Stop = World.Now + 330 * SimTime::Day;
	while (World.Now < Stop)
	{
		// Ce qu'un client montre juste avant la mise a jour suivante...
		const FSimTime Next = World.Now + Slice;
		ViewTestShow(View, (double)Next, Before);
		AdvanceSimTo(World, Next);
		Versions += UpdateFieldView(World, View) ? 1 : 0;
		// ... et juste apres : la meme etape ne doit pas reculer.
		ViewTestShow(View, (double)Next, After);
		for (const FViewTestShown& A : After)
		{
			const FViewTestShown* B = Before.FindByPredicate([&A](const FViewTestShown& X) { return X.Place == A.Place && X.Sole == A.Sole; });
			if (B && B->Step == A.Step && A.Done + 1e-9 < B->Done)
			{
				if (Backs++ < 5) { AddError(FString::Printf(TEXT("%s : champ %u sole %d recule de %.4f a %.4f"), *SimCalendar::FormatDate(World.Now), A.Place, A.Sole, B->Done, A.Done)); }
			}
		}
		// Les seances finies pendant ce pas : chacune arrondit son travail au pour mille du dessous.
		for (; Read < World.ActionLog.Num(); ++Read)
		{
			const FSimActionLogEntry& E = World.ActionLog[Read];
			if (E.Kind != ESimLogKind::End || E.Activity != ENpcActivity::Work) { continue; }
			for (int32 s = 0; s < FFarmRules::NumSoles; ++s) { ++Sessions.FindOrAdd({ E.Location.Value, (uint8)s }).Value; }
		}
		// Jamais en dessous de la vraie sole ; de combien la vue la devance.
		for (int32 p = 0; p < View.Parcels.Num(); ++p)
		{
			const FSimParcel* P = FindParcel(World, FLocationId{ View.Parcels[p].Place });
			for (int32 s = 0; P && s < FFarmRules::NumSoles; ++s)
			{
				if (View.Parcels[p].Soles[s].Step == EFarmStep::Clear) { continue; }
				const int64 Real = (int64)P->Soles[s].Done * 1000;
				const int64 Shown = FieldView::WorkAt(View, p, s, World.Now);
				if (Shown < Real) { ++Below; }
				// L'avance pendant une seance est normale : la sole ne change qu'a sa fin. Sans seance sur la sole, elle doit
				// etre presque nulle : ce qui reste est ce que des seances prevues n'ont pas fait.
				const bool bBusy = View.Workers.ContainsByPredicate([&](const FSimFieldWorkerView& W) { return W.Place == View.Parcels[p].Place && W.Sole == s; });
				(bBusy ? MaxLead : MaxIdleLead) = FMath::Max(bBusy ? MaxLead : MaxIdleLead, Shown - Real);
				TPair<uint8, int32>& Since = Sessions.FindOrAdd({ View.Parcels[p].Place, (uint8)s });
				if (Since.Key != (uint8)View.Parcels[p].Soles[s].Step) { Since = { (uint8)View.Parcels[p].Soles[s].Step, 0 }; }
				if (!bBusy) { MaxLeft = FMath::Max(MaxLeft, Shown - Real - (int64)Since.Value * 1000); }
				if (!bBusy && Shown - Real > 20000 && IdleLeads++ < 3)
				{
					AddInfo(FString::Printf(TEXT("%s : champ %u sole %d (%s), la vue devance la sole de %.1f pour mille sans personne dessus"), *SimCalendar::FormatDate(World.Now),
						View.Parcels[p].Place, s, *World.Farm.Steps[(int32)View.Parcels[p].Soles[s].Step].Recipe.ToString(), (Shown - Real) / 1000.0));
				}
				RowsDone += FieldView::WorksRows(View.Parcels[p].Soles[s].Step) && Shown > 0 ? 1 : 0;
			}
		}
		for (const FSimFieldWorkerView& W : View.Workers) { WorkersSeen += W.Rate > 0 && (FSimTime)W.Arrive <= World.Now ? 1 : 0; }
		++Steps;
	}
	AddInfo(FString::Printf(TEXT("%d pas de dix minutes, %d versions de la vue (%.1f %%), %d paysans au travail vus, avance maximale %.1f pour mille pendant une seance, %.1f sans personne"),
		Steps, Versions, 100.0 * Versions / FMath::Max(Steps, 1), WorkersSeen, MaxLead / 1000.0, MaxIdleLead / 1000.0));
	TestEqual(TEXT("aucune sole ne recule"), Backs, 0);
	TestEqual(TEXT("la vue n'est jamais en dessous de la sole"), Below, 0);
	TestTrue(TEXT("des paysans au travail"), WorkersSeen > 0);
	TestTrue(TEXT("des sillons faits"), RowsDone > 0);
	// Une seance prevue et finie fait le meme travail, aux arrondis pres : la vue ne devance la sole que des seances en cours.
	// Une fois l'arrondi de chaque seance retire, il ne reste presque rien. Un journalier que l'on croyait muni de sa charrue laissait 40 pour mille.
	AddInfo(FString::Printf(TEXT("une fois retire un pour mille par seance finie, il reste %.1f pour mille au pire"), MaxLeft / 1000.0));
	TestTrue(TEXT("sans personne, la vue est la sole, a un arrondi par seance pres"), MaxLeft <= 5000 && MaxIdleLead <= 20000);
	TestTrue(TEXT("la vue ne change pas a chaque pas"), Versions < Steps);
	return true;
}

// ---------------------------------------------------------------------
//  Ce qu'une seance fait a la sole, prevu a son debut (FarmWorkRatePerMinute), est ce que ApplyFarmWork fait a sa fin.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFieldViewRateTest, "VoxelSim.FieldView.Rate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFieldViewRateTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	ViewTestMakeWorld(World, 78, 12);
	FSimFieldView View;
	UpdateFieldView(World, View);
	int32 Checked = 0, Off = 0;
	const FSimTime Stop = World.Now + 300 * SimTime::Day;
	while (World.Now < Stop && Checked < 200)
	{
		// Les seances seules sur leur sole, qui finissent dans les dix minutes : on note la sole avant, puis apres.
		const FSimTime Next = World.Now + 10 * 60;
		struct FOne { uint32 Place; int32 Sole; EFarmStep Step; int64 Expected; int32 DoneBefore; };
		TArray<FOne> Ending;
		for (const FSimFieldWorkerView& W : View.Workers)
		{
			if (W.Rate <= 0 || W.End > Next || W.End <= World.Now) { continue; }
			int32 Alone = 0;
			for (const FSimFieldWorkerView& X : View.Workers) { Alone += X.Place == W.Place && X.Sole == W.Sole && X.End > World.Now - SimTime::Day ? 1 : 0; }
			const FSimParcel* P = FindParcel(World, FLocationId{ W.Place });
			if (Alone != 1 || !P) { continue; }
			Ending.Add({ W.Place, W.Sole, W.Step, (int64)W.Rate * ((W.End - W.Arrive) / 60) / 1000, P->Soles[W.Sole].Done });
		}
		AdvanceSimTo(World, Next);
		UpdateFieldView(World, View);
		for (const FOne& E : Ending)
		{
			const FSimParcel* P = FindParcel(World, FLocationId{ E.Place });
			const FSimSole& S = P->Soles[E.Sole];
			// Etape finie : la part est bornee. Semis : il s'arrete quand le sac est vide.
			if (World.Farm.Year[S.Stage].Step != E.Step || E.Expected >= 1000 - E.DoneBefore || E.Step == EFarmStep::Sow) { continue; }
			const int64 Got = (int64)S.Done - E.DoneBefore;
			if (FMath::Abs(Got - E.Expected) > 2 + E.Expected / 50) { if (Off++ < 5) { AddError(FString::Printf(TEXT("champ %u sole %d : %lld pour mille prevus, %lld faits"), E.Place, E.Sole, E.Expected, Got)); } }
			++Checked;
		}
	}
	AddInfo(FString::Printf(TEXT("%d seances verifiees"), Checked));
	TestTrue(TEXT("des seances verifiees"), Checked > 10);
	TestEqual(TEXT("prevision juste"), Off, 0);
	return true;
}

// ---------------------------------------------------------------------
//  Les sillons : un serpentin, sans trou ni recul, et le sillon en cours au bon endroit.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFieldViewRowsTest, "VoxelSim.FieldView.Rows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFieldViewRowsTest::RunTest(const FString& Parameters)
{
	FSimFieldParcelView P;
	P.CellX = -7;
	P.CellY = 12;
	P.SizeX = 9;
	P.SizeY = 9;                                               // des soles de 60 sillons : un compte rond de passages
	for (const EFarmStep Step : { EFarmStep::Plough, EFarmStep::Sow })
	for (const uint8 Flags : { (uint8)0, FieldViewFlag::RowSoles })
	{
		P.Flags = Flags;
		for (FSimFieldSoleView& S : P.Soles) { S.Step = Step; }
		double Area = 0.0;
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
		{
			const FieldView::FRows R = FieldView::SoleRows(P, s);
			Area += R.Rows * (double)FieldView::RowCm * R.LengthCm;
			TestTrue(TEXT("des sillons"), R.Rows > 0 && R.LengthCm > 0.0);
			// Le premier et le dernier sillon sont dans la parcelle.
			const double CellCm = SimLand::CellMeters * 100.0;
			const FBox2D Box(FVector2D(P.CellX, P.CellY) * CellCm, FVector2D(P.CellX + P.SizeX, P.CellY + P.SizeY) * CellCm);
			TestTrue(TEXT("premier sillon dedans"), Box.IsInside(FieldView::RowPoint(R, 0.0, 1.0)));
			TestTrue(TEXT("dernier sillon dedans"), Box.IsInside(FieldView::RowPoint(R, R.Rows - 1.0, R.LengthCm - 1.0)));
			// Plus de travail : jamais moins de terre faite, et la longueur faite suit le travail.
			int32 Last = -1;
			for (int32 k = 0; k <= 40; ++k)
			{
				const double Done = k / 40.0;
				int32 Count = 0;
				for (int32 r = 0; r < R.Rows; ++r)
				{
					for (int32 a = 0; a < 40; ++a) { Count += FieldView::IsDone(R, Done, r, (a + 0.5) * R.LengthCm / 40.0) ? 1 : 0; }
				}
				TestTrue(TEXT("jamais moins"), Count >= Last);
				TestTrue(TEXT("la part faite suit le travail"), FMath::Abs(Count - Done * R.Rows * 40) <= 1.0);
				Last = Count;
			}
			// Le passage en cours : aller sur un passage pair, retour sur un impair.
			TestEqual(TEXT("largeur du passage"), R.Pass, FieldView::PassRows(Step));
			int32 Pass = 0;
			double DoneCm = 0.0;
			const double Done = 1.5 / R.Passes();
			FieldView::Frontier(R, Done, Pass, DoneCm);
			TestEqual(TEXT("deuxieme passage"), Pass, 1);
			TestTrue(TEXT("a mi-chemin"), FMath::IsNearlyEqual(DoneCm, R.LengthCm * 0.5, 1.0));
			TestTrue(TEXT("le retour part de l'autre bout"), FieldView::IsDone(R, Done, R.Pass, R.LengthCm * 0.9) && !FieldView::IsDone(R, Done, R.Pass, R.LengthCm * 0.1));
			TestTrue(TEXT("tout le passage ensemble"), FieldView::IsDone(R, Done, 2 * R.Pass - 1, R.LengthCm * 0.9));
		}
		TestTrue(TEXT("les trois soles couvrent la parcelle"), FMath::Abs(Area - P.SizeX * P.SizeY * FMath::Square(SimLand::CellMeters * 100.0)) < 0.01 * Area);
	}

	// Les rangs : le premier arrive mene, les autres suivent ; un absent ne compte pas.
	FSimFieldView View;
	View.Parcels.Add(P);
	for (int32 i = 0; i < 3; ++i)
	{
		FSimFieldWorkerView& W = View.Workers.AddDefaulted_GetRef();
		W.Arrive = 100 + i * 10;
		W.End = 1000;
		W.Npc = 10 + i;
		W.Step = EFarmStep::Plough;
		W.Rate = 100;
	}
	int32 Count = 0;
	TestEqual(TEXT("le premier mene"), FieldView::RankAt(View, 0, 500.0, Count), 0);
	TestEqual(TEXT("trois au travail"), Count, 3);
	TestEqual(TEXT("le troisieme suit"), FieldView::RankAt(View, 2, 500.0, Count), 2);
	TestEqual(TEXT("avant l'arrivee du troisieme"), (FieldView::RankAt(View, 1, 115.0, Count), Count), 2);
	return true;
}

#endif
