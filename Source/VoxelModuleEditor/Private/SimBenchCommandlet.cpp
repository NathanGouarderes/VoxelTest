#include "SimBenchCommandlet.h"

#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimNpcSheet.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimBond.h"
#include "Sim/SimCalendar.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Serialization/MemoryWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimBench, Log, All);

USimBenchCommandlet::USimBenchCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;           // les plugins editeur (StateTree...) exigent GEditor ; on ne charge aucune map de toute facon
	LogToConsole = true;
}

namespace
{
	bool SimBenchWrite(const FString& Path, const FString& Text)
	{
		if (!FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			UE_LOG(LogSimBench, Error, TEXT("Ecriture impossible : %s"), *Path);
			return false;
		}
		return true;
	}

	FString SimBenchJournalLine(const FSimWorld& World, const FSimActionLogEntry& E)
	{
		const FString Recipe = (E.Recipe.IsValid() && World.Catalog.IsValid()) ? World.Catalog->Recipe(E.Recipe).Id.ToString() : FString();
		// Des DONNEES, une ligne par evenement : minute;type;activite;pnj;lieu;recette;detail
		return FString::Printf(TEXT("%lld;%s;%s;%u;%u;%s;%d\n"), E.Time, E.Kind == ESimLogKind::Start ? TEXT("debut") : TEXT("fin"),
			ActivityName(E.Activity), E.Npc.Value, E.Location.Value, *Recipe, E.Detail);
	}

	// Phase 10 : un releve du village par mois. Prix en pour mille du cout, au niveau d'argent du moment.
	FString SimBenchMarketRow(const FSimWorld& World, int32 Day, FSimTime Start)
	{
		auto Ratio = [&World](FGoodIndex G) { return (double)GoingPrice(World, G) * 1000000.0 / FMath::Max(1.0, (double)World.Eco.BasePrice[G.Value] * World.MarketLevel); };
		double All = 0.0;
		int32 Goods = 0;
		for (int32 g = 0; g < World.Going.Num(); ++g) { if (World.Eco.BasePrice[g] > 0) { All += FMath::Loge(Ratio(FGoodIndex::Make(g))); ++Goods; } }
		TArray<int64> Purses;
		int64 Sum = 0, Top = 0, Hall = 0;
		int32 Owing = 0, Jobs[3] = {}, Hunger = 0, Alive = 0;
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Id == World.Eco.Hall) { Hall = L.Money; }
			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
			Purses.Add(L.Money);
			Sum += L.Money;
			Owing += DebtOfHome(World, L.Id, false) > 0 ? 1 : 0;
		}
		Purses.Sort();
		for (int32 i = Purses.Num() - FMath::Max(1, Purses.Num() / 10); i >= 0 && i < Purses.Num(); ++i) { Top += Purses[i]; }
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R)) { continue; }
			++Alive;
			const FSimJobDef* J = FindJob(World, R.State.Job);
			if (J) { Jobs[0] += J->Name == TEXT("Miller") ? 1 : 0; Jobs[1] += J->Name == TEXT("Smith") ? 1 : 0; Jobs[2] += J->bWorksLand ? 1 : 0; }
		}
		for (const FChronicleEntry& E : World.Chronicle) { Hunger += E.Time > Start && E.Type == EChronicleType::Famine ? 1 : 0; }
		const int64 Village = FMath::Max<int64>(1, TotalMoney(World) - World.MoneyAway);
		return FString::Printf(TEXT("%d;%d;%.0f;%.0f;%d;%d;%lld;%lld;%lld;%d;%d;%d;%d\n"), Day, Alive, Ratio(World.Eco.Crop[(int32)ECrop::Wheat]), Goods > 0 ? FMath::Exp(All / Goods) : 0.0, World.MarketLevel,
			Purses.Num() > 0 ? Owing * 1000 / Purses.Num() : 0, (long long)(Top * 1000 / FMath::Max<int64>(1, Sum)), (long long)(Purses.Num() > 0 ? Purses.Last() * 1000 / Village : 0), (long long)(Hall * 1000 / Village), Jobs[0], Jobs[1], Jobs[2], Hunger);
	}
}

int32 USimBenchCommandlet::Main(const FString& Params)
{
	// --- Arguments ---
	uint64 Seed = 1;
	int32 Days = 365;
	int32 Households = 20;     // environ 100 habitants
	FString OutDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SimBench"));
	FParse::Value(*Params, TEXT("seed="), Seed);
	FParse::Value(*Params, TEXT("days="), Days);
	FParse::Value(*Params, TEXT("households="), Households);
	FParse::Value(*Params, TEXT("out="), OutDir);
	const bool bUtility = FParse::Param(*Params, TEXT("utility"));
	const bool bJournal = !FParse::Param(*Params, TEXT("nojournal"));
	int32 EconomyMonths = 0;   // -econ=12 : un releve des echanges chaque mois, pendant les 12 premiers
	FParse::Value(*Params, TEXT("econ="), EconomyMonths);
	// Terrain invente : -land=none (aucune grille, comme avant), plain (plaine) ou slope (30 % de pente).
	FString LandKind = TEXT("plain");
	FParse::Value(*Params, TEXT("land="), LandKind);

	// --- 0.3 : compiler le catalogue, loguer effectifs et duree ---
	FSimCatalogSource Source;
	TArray<FString> Errors, Warnings;
	const double CatalogStart = FPlatformTime::Seconds();
	if (!LoadSimCatalogSource(GetDefaultSimCatalogDirectory(), Source, Errors))
	{
		for (const FString& E : Errors) { UE_LOG(LogSimBench, Error, TEXT("%s"), *E); }
		return 1;
	}
	TSharedPtr<FSimCatalog> Catalog = MakeShared<FSimCatalog>();
	const bool bCatalogOk = CompileSimCatalog(Source, *Catalog, Errors, Warnings);
	for (const FString& W : Warnings) { UE_LOG(LogSimBench, Warning, TEXT("%s"), *W); }
	if (!bCatalogOk)
	{
		for (const FString& E : Errors) { UE_LOG(LogSimBench, Error, TEXT("%s"), *E); }
		return 1;                                              // le .bat le detecte
	}
	UE_LOG(LogSimBench, Display, TEXT("Catalogue : %s, compile en %.2f ms"), *Catalog->Describe(), (FPlatformTime::Seconds() - CatalogStart) * 1000.0);

	// --- Le village ---
	FPopulationGenParams P;
	P.WorldSeed = Seed;
	P.TownId = 1;
	P.Culture.Value = 1;
	P.Now = 1000 * SimTime::Year;
	FSimWorldConfig Config;
	Config.Catalog = Catalog;
	Config.DailyLife.bUseUtility = bUtility;
	FParse::Value(*Params, TEXT("reach="), Config.LandRules.MaxParcelDistanceM);   // mille foyers ne tiennent pas dans 2 km
	FParse::Value(*Params, TEXT("rent="), Config.Tenure.RentPerMille);             // champart, en pour mille de la moisson
	FParse::Value(*Params, TEXT("habit="), Config.Tenure.HabitPerMille);           // ce qu'il faut de mieux pour quitter sa terre
	int32 Learn = 1;
	FParse::Value(*Params, TEXT("learn="), Learn);                                   // 0 : personne n'apprend rien (mesurer ce que coute l'apprentissage)
	Config.Belief.bLearn = Learn != 0;
	Config.Emotion.bEnabled = !FParse::Param(*Params, TEXT("noemotion"));          // -noemotion : la phase 7 coupee (doit refaire la phase 6)
	Config.Bond.bEnabled = !FParse::Param(*Params, TEXT("nobond"));                // -nobond : la phase 8A coupee (doit refaire la phase 7)
	Config.Bond.bCrossings = !FParse::Param(*Params, TEXT("nocrossing"));
	Config.Bond.bMeals = !FParse::Param(*Params, TEXT("nomeal"));
	Config.Bond.bServices = !FParse::Param(*Params, TEXT("noservice"));
	Config.Couple.bEnabled = !FParse::Param(*Params, TEXT("nocouple"));
	Config.Health.bEnabled = !FParse::Param(*Params, TEXT("nohealth"));
	Config.Health.bPlagueArrives = !FParse::Param(*Params, TEXT("noplague"));       // -noplague : les bancs de comparaison
	Config.Family.bEnabled = !FParse::Param(*Params, TEXT("nofamily"));
	Config.Family.bCare = !FParse::Param(*Params, TEXT("nocare"));                  // la garde des petits, seule
	Config.Family.bInheritance = !FParse::Param(*Params, TEXT("noinherit"));
	if (!Config.Bond.bEnabled) { Config.Health.bEnabled = Config.Family.bEnabled = false; }   // -nobond : toute la phase 8 coupee
	Config.Talk.bEnabled = !FParse::Param(*Params, TEXT("notalk"));                // -notalk : la phase 8C coupee (doit refaire la 8B)
	Config.Conflict.bEnabled = !FParse::Param(*Params, TEXT("noconflict"));        // -noconflict : la phase 9A coupee (doit refaire la 8D)
	Config.Justice.bEnabled = !FParse::Param(*Params, TEXT("nojustice"));          // -nojustice : la phase 9B coupee (doit refaire la 9A)
	Config.Craft.bEnabled = !FParse::Param(*Params, TEXT("nocraft"));              // -nocraft : la phase 10A coupee (doit refaire la 9)
	Config.Market.bEnabled = !FParse::Param(*Params, TEXT("nomarket"));            // -nomarket : la phase 10B coupee (doit refaire la 10A)
	Config.Faith.bEnabled = !FParse::Param(*Params, TEXT("nofaith")) && !FParse::Param(*Params, TEXT("notown")) && !FParse::Param(*Params, TEXT("nolord"));   // -nofaith : la phase 11A coupee (doit refaire la 10E)
	FString Wanted;
	if (FParse::Value(*Params, TEXT("country="), Wanted)) { Config.Country = FName(*Wanted); }   // -country=Valbrune : a l'origine, la carte donne toujours le meme pays
	if (FParse::Value(*Params, TEXT("school="), Wanted)) { Config.Faith.ForcedSchool = FName(*Wanted); }
	Config.Faith.bProofs = !FParse::Param(*Params, TEXT("noproof"));
	Config.Realm.bEnabled = !FParse::Param(*Params, TEXT("norealm"));              // -norealm : la phase 11B coupee (doit refaire la 11A)
	Config.Society.bEnabled = !FParse::Param(*Params, TEXT("nosociety"));          // -nosociety : la phase 11C coupee (doit refaire la 11B)
	Config.Legend.bEnabled = !FParse::Param(*Params, TEXT("nolegend"));            // -nolegend : la phase 11D coupee (doit refaire la 11C)
	Config.Feast.bEnabled = !FParse::Param(*Params, TEXT("nofeast"));
	Config.Disaster.bEnabled = !FParse::Param(*Params, TEXT("nodisaster"));        // -nodisaster : la phase 12A coupee
	int32 Fake = 0;
	if (FParse::Value(*Params, TEXT("legends="), Fake) && Fake > 0)                // -legends=3 : autant de fiches d'ESSAI remplies ; les vraies restent a l'utilisateur
	{
		const TSharedPtr<FLegendBook> Book = MakeShared<FLegendBook>(*LoadDefaultLegends());
		for (int32 k = 0; k < Fake && k < Book->Legends.Num(); ++k) { Book->Legends[k].Name = FString::Printf(TEXT("Essai %d"), k + 1); Book->Legends[k].Power = (EPowerSource)(1 + k % ((int32)EPowerSource::Count - 1)); }
		Config.Legends = Book;
	}
	Config.Realm.bCourts = !FParse::Param(*Params, TEXT("nocourt"));
	Config.Realm.bPersecution = !FParse::Param(*Params, TEXT("nohunt"));
	FParse::Value(*Params, TEXT("courtthreads="), Config.Realm.Threads);
	Config.Lord.bEnabled = !FParse::Param(*Params, TEXT("nolord"));                // -nolord : la phase 10C coupee (doit refaire la 10B)
	Config.Market.bStalls = !FParse::Param(*Params, TEXT("nostall"));
	Config.Market.Fraud.bEnabled = !FParse::Param(*Params, TEXT("nofraud"));
	Config.Market.Order.bEnabled = !FParse::Param(*Params, TEXT("noorder"));
	Config.Market.bHire = !FParse::Param(*Params, TEXT("nohire"));
	Config.Market.bBarter = !FParse::Param(*Params, TEXT("nobarter"));
	Config.Outlaw.bEnabled = !FParse::Param(*Params, TEXT("nooutlaw"));            // -nooutlaw : la phase 9C coupee (doit refaire la 9B)
	Config.Talk.bAffairs = !FParse::Param(*Params, TEXT("noaffair"));
	Config.Talk.bLies = !FParse::Param(*Params, TEXT("nolie"));
	Config.Talk.bRecordTalks = FParse::Param(*Params, TEXT("talklog"));
	FParse::Value(*Params, TEXT("desire="), Config.Talk.DesireMin);
	FParse::Value(*Params, TEXT("affairspouse="), Config.Talk.AffairSpouseOpinion);
	FParse::Value(*Params, TEXT("affairscore="), Config.Talk.AffairScore);
	FParse::Value(*Params, TEXT("affairopinion="), Config.Talk.AffairOpinion);
	int32 Without = INDEX_NONE;                                                    // -without=2 : la variole n'arrive pas
	if (FParse::Value(*Params, TEXT("without="), Without) && Config.Health.Diseases.IsValidIndex(Without)) { Config.Health.Diseases[Without].ArrivalEveryDays = 0; }
	FParse::Value(*Params, TEXT("custom="), Config.Family.Custom);
	FParse::Value(*Params, TEXT("taste="), Config.Family.TasteThreshold);
	FParse::Value(*Params, TEXT("plaguemeet="), Config.Health.Diseases.Last().MeetPerMille);
	if (LandKind != TEXT("none"))
	{
		FSimUniformLand Terrain;
		Terrain.BaseAltitudeCm = 100000;
		Terrain.RiseEastPerMille = LandKind == TEXT("slope") ? 300 : 0;
		Config.Land = MakeShared<FSimLandMap>();
		const double LandStart = FPlatformTime::Seconds();
		const int32 Tiles = BuildLandAround(*Config.Land, Terrain, Config.LandRules, FIntPoint(160, 100), Config.LandRules.MaxParcelDistanceM + SimLand::TileMeters);
		UE_LOG(LogSimBench, Display, TEXT("Grille de terres (%s) : %d tuiles en %.2f ms"), *LandKind, Tiles, (FPlatformTime::Seconds() - LandStart) * 1000.0);
	}

	FSimWorld World;
	const double CreateStart = FPlatformTime::Seconds();
	Config.OtherTowns.bEnabled = !FParse::Param(*Params, TEXT("notown"));          // -notown : la phase 10D coupee (doit refaire la 10C)
	Config.Adventure.bEnabled = !FParse::Param(*Params, TEXT("noadventure"));
	Config.Journey.bEnabled = !FParse::Param(*Params, TEXT("nojourney"));          // -nojourney : des villes, mais personne ne voyage
	int32 NumTowns = 8;
	FParse::Value(*Params, TEXT("towns="), NumTowns);
	Config.TownSeeds = MakeTestTowns(P.WorldSeed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), NumTowns);
	CreateSimWorld(World, P, FSimRules(), (uint32)FMath::Max(1, Households), Config);
	EnableDailyLife(World);
	const FSimTime PresentStart = World.Now;
	World.bRecordActionLog = bJournal;
	const double CreateSeconds = FPlatformTime::Seconds() - CreateStart;

	int32 Alive = 0;
	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
	// 0.4, etape 8 : le cout d'un personnage, reserves comprises.
	const SIZE_T PopulationBytes = World.Population.GetAllocatedSize();
	UE_LOG(LogSimBench, Display, TEXT("Graine %llu : %d habitants vivants, sizeof(FNpcRecord) = %d octets, tableau %llu octets (%.0f par personnage)"),
		Seed, Alive, (int32)sizeof(FNpcRecord), (uint64)PopulationBytes, Alive > 0 ? double(PopulationBytes) / Alive : 0.0);
	UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeLand(World));
	UE_LOG(LogSimBench, Display, TEXT("sizeof : parcelle %d, lieu %d, cellule %d octets ; lieux %d"), (int32)sizeof(FSimParcel), (int32)sizeof(FSimLocation), (int32)sizeof(FSimLandCell), World.Locations.Num());

	const FString SeedDir = FPaths::Combine(OutDir, FString::Printf(TEXT("seed_%llu"), Seed));
	IFileManager::Get().MakeDirectory(*FPaths::Combine(SeedDir, TEXT("journal")), /*Tree*/ true);

	FString Summary = DailySummaryCsvHeader(World) + TEXT("\n");
	FString MarketRows = TEXT("Jour;Vivants;Ble;Tous;Niveau;Endettes;Dixieme;PlusRiche;Domaine;Meuniers;Forgerons;Paysans;MortsDeFaim\n");   // phase 10 : un releve par mois
	FString Fingerprints;
	FString Journal;
	int64 JournalBytes = 0;
	int32 JournalMonth = 0;
	double SimSeconds = 0.0;
	ResetDailyStats(World);

	for (int32 Day = 1; Day <= Days; ++Day)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(SimBench_Day);
		const double DayStart = FPlatformTime::Seconds();
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(SimBench_Advance);
			AdvanceSimTo(World, World.Now + SimTime::Day);
		}
		SimSeconds += FPlatformTime::Seconds() - DayStart;

		// 0.7, etape 3 : les invariants, chaque jour. Arret au premier manquement.
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(SimBench_Invariants);
			FString Error;
			if (!CheckSimInvariants(World, Error))
			{
				UE_LOG(LogSimBench, Error, TEXT("Graine %llu, jour %d : invariant viole : %s"), Seed, Day, *Error);
				SimBenchWrite(FPaths::Combine(SeedDir, TEXT("summary.csv")), Summary);
				SimBenchWrite(FPaths::Combine(SeedDir, TEXT("fingerprints.txt")), Fingerprints);
				return 2;
			}
		}
		// 0.6 : empreinte quotidienne et resume CSV.
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(SimBench_Fingerprint);
			Fingerprints += FString::Printf(TEXT("%d;%016llx\n"), Day, ComputeSimWorldFingerprint(World));
		}
		Summary += DailySummaryCsvRow(World, Day) + TEXT("\n");
		if (Day % 30 == 0 && MarketOn(World)) { MarketRows += SimBenchMarketRow(World, Day, PresentStart); }
		if (Day % 30 == 0 && Day / 30 <= EconomyMonths)
		{
			UE_LOG(LogSimBench, Display, TEXT("MOIS %d (%s) : %d bouches\n%s"), Day / 30, *SimCalendar::FormatDate(World.Now), World.MouthsTotal, *DescribeEconomy(World));
		}
		ResetDailyStats(World);

		// Journal integral : un fichier par mois de jeu (30 jours).
		if (bJournal)
		{
			for (const FSimActionLogEntry& E : World.ActionLog) { Journal += SimBenchJournalLine(World, E); }
			World.ActionLog.Reset();
			if (Day % 30 == 0 || Day == Days)
			{
				const FTCHARToUTF8 Utf8(*Journal);
				JournalBytes += Utf8.Length();
				SimBenchWrite(FPaths::Combine(SeedDir, TEXT("journal"), FString::Printf(TEXT("mois_%02d.csv"), JournalMonth++)), Journal);
				Journal.Reset();
			}
		}
	}

	{
		TArray<uint8> SaveBytes;
		FMemoryWriter Writer(SaveBytes, /*bIsPersistent*/ true);
		SerializeSimWorld(Writer, World);
		UE_LOG(LogSimBench, Display, TEXT("Sauvegarde : %d octets. %s"), SaveBytes.Num(), *DescribeLand(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeEconomy(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribePlaces(World));
		UE_LOG(LogSimBench, Display, TEXT("Bilans :\n%s"), *DescribeFarmYears(World, 100));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeLandChoices(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeBeliefs(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeMoods(World));
		// Phase 7 : trois vies lues dans les donnees (la derniere rupture, la premiere phobie, un deuil en cours).
		if (World.BreakdownLog.Num() > 0) { UE_LOG(LogSimBench, Display, TEXT("Une rupture :\n%s"), *FormatEmotionSheet(World, World.BreakdownLog.Last().Npc)); }
		if (World.Phobias.Num() > 0) { UE_LOG(LogSimBench, Display, TEXT("Une phobie :\n%s"), *FormatEmotionSheet(World, World.Phobias[0].Npc)); }
		for (const FSimMoodRecord& M : World.Moods)
		{
			const FNpcRecord* R = World.FindNpc(M.Npc);
			if (R && EmotionLevel(World, *R, EEmotion::Grief) > 0) { UE_LOG(LogSimBench, Display, TEXT("Un deuil :\n%s"), *FormatEmotionSheet(World, M.Npc)); break; }
		}
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeBonds(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeCouples(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeHealth(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFamily(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeTalk(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeConflicts(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeInjuries(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeTheft(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFires(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribePlots(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeJustice(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeOutlaws(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeCraft(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeAnimals(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeTrades(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeDebts(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeMarket(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeLord(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeCrisis(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeMint(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeSchool(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeTowns(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeJourneys(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeAdventure(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeHires(World));
		UE_LOG(LogSimBench, Display, TEXT("Pays : %s"), *World.Country.ToString());
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFaith(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeRealm(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeSociety(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeLegends(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFeasts(World));
		if (World.DisasterStats.Attacks > 0) { UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeDisasters(World)); }
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFraud(World));
		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeOrders(World));
		UE_LOG(LogSimBench, Display, TEXT("Verdicts : %lld justes, %lld innocents condamnes (dont tromperies %lld) ; tavernes %lld, morts de plaies nommees %lld"), (long long)World.PlotStats.RightVerdicts, (long long)World.PlotStats.WrongVerdicts, (long long)World.PlotStats.WrongCheats, (long long)World.PlotStats.Tavern, (long long)World.PlotStats.WoundDeaths);
		if (Config.Talk.bRecordTalks) { UE_LOG(LogSimBench, Display, TEXT("%s"), *ListRumours(World, 30)); }
		int32 Counts[(int32)EChronicleType::Count] = {};                              // depuis le present : naissances, morts, mariages, morts de faim
		for (const FChronicleEntry& E : World.Chronicle) { if (E.Time > PresentStart && (int32)E.Type < (int32)EChronicleType::Count) { ++Counts[(int32)E.Type]; } }
		UE_LOG(LogSimBench, Display, TEXT("Etat civil : %d naissances, %d morts, %d mariages, %d morts de faim, %d de maladie, %d en couches"), Counts[0], Counts[1], Counts[2], Counts[3],
			Counts[(int32)EChronicleType::Illness], Counts[(int32)EChronicleType::Childbirth]);
		if (World.CoupleChoices.Num() > 0) { UE_LOG(LogSimBench, Display, TEXT("Un refus de famille (%u) :\n%s"), World.CoupleChoices.Last().Npc.Value, *FormatCoupleSheet(World, World.CoupleChoices.Last().Npc)); }
		// Phase 8 : un adulte qui a des amis, et ses liens.
		for (const FNpcRecord& R : World.Population)
		{
			TArray<FNpcId> Friends;
			if (!IsSimulatedNpc(R)) { continue; }
			FriendsOf(World, R.Identity.Id, Friends);
			if (Friends.Num() >= 2) { UE_LOG(LogSimBench, Display, TEXT("Un ami de %d personnes (%u) :\n%s"), Friends.Num(), R.Identity.Id.Value, *FormatBondSheet(World, R.Identity.Id)); break; }
		}
		UE_LOG(LogSimBench, Display, TEXT("Fiche d'un PNJ :\n%s"), *BuildNpcSheet(World, FindSheetSubject(World)));
	}

	const double DaysPerSecond = SimSeconds > 0.0 ? Days / SimSeconds : 0.0;
	const FString Timings = FString::Printf(
		TEXT("graine;%llu\njours;%d\nhabitants_depart;%d\ncreation_s;%.3f\nsimulation_s;%.3f\njours_par_seconde;%.1f\njournal_octets_par_jour;%.0f\nutilite;%d\n"),
		Seed, Days, Alive, CreateSeconds, SimSeconds, DaysPerSecond, Days > 0 ? double(JournalBytes) / Days : 0.0, bUtility ? 1 : 0);

	bool bWritten = true;
	bWritten &= SimBenchWrite(FPaths::Combine(SeedDir, TEXT("summary.csv")), Summary);
	bWritten &= SimBenchWrite(FPaths::Combine(SeedDir, TEXT("fingerprints.txt")), Fingerprints);
	bWritten &= SimBenchWrite(FPaths::Combine(SeedDir, TEXT("timings.txt")), Timings);
	bWritten &= SimBenchWrite(FPaths::Combine(SeedDir, TEXT("market.csv")), MarketRows);

	UE_LOG(LogSimBench, Display, TEXT("Graine %llu : %d jours en %.2f s (%.1f jours de jeu par seconde), resultats dans %s"),
		Seed, Days, SimSeconds, DaysPerSecond, *SeedDir);
	return bWritten ? 0 : 3;
}
