#include "Misc/AutomationTest.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimFaith.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 11A : les noms, les ecoles, la foi, le clerge, l'asile. Noms prefixes "FthTest".
namespace
{
	TSharedPtr<const FCountryBook> FthTestBook(int32 Learning, int32 Tolerance, int32 Tithe)
	{
		TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
		FCountryDef A;
		A.Id = TEXT("Un"); A.Name = TEXT("Un"); A.Learning = Learning; A.Tolerance = Tolerance; A.Tithe = Tithe;
		Book->List.Add(A);
		return Book;
	}

	void FthTestWorld(FSimWorld& World, uint64 Seed, int32 Households = 60, const TCHAR* School = nullptr, int32 Learning = 45, int32 Tolerance = 45, int32 Tithe = 50, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 11; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Countries = FthTestBook(Learning, Tolerance, Tithe);
		if (School) { Config.Faith.ForcedSchool = School; }
		if (Tune) { Tune(Config); }
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	bool FthTestOk(FAutomationTestBase& T, const FSimWorld& World)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
		return bOk;
	}

	int32 FthTestLiving(const FSimWorld& World, int32 MinAge = 16)
	{
		int32 N = 0;
		for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= MinAge ? 1 : 0; }
		return N;
	}

	struct FFthTestStorm : public ISimWeather
	{
		virtual FSimWeatherDay DayAt(int64) const override { FSimWeatherDay D; D.RainMm = 40; D.Cause = EWeatherCause::Conjured; return D; }
	};
}

// Les noms proteges vivent dans les deux tables, et nulle part ailleurs : les renommer prend une minute.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestNames, "VoxelSim.Faith.NamesLiveInOneFile", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestNames::RunTest(const FString&)
{
	TArray<FString> Words;                                     // lus dans les tables : l'essai lui-meme ne les ecrit pas
	for (const TCHAR* Language : { TEXT("fr"), TEXT("en") })
	{
		for (const ENameForm Form : { ENameForm::One, ENameForm::Many })
		{
			const FString Word = SimNameTextIn(Language, PowerKey(EPowerSource::Fruit) ? FString::Printf(TEXT("Power.Fruit.%s"), NameFormKey(Form)) : FString());
			if (TestTrue(TEXT("le nom existe"), Word.Len() > 6)) { Words.AddUnique(Word); Words.AddUnique(Word.Replace(TEXT(" "), TEXT(""))); }
		}
	}
	TArray<FString> Files;
	for (const TCHAR* Dir : { TEXT("Source"), TEXT("Config"), TEXT("Content/SimCatalog") })
	{
		for (const TCHAR* Ext : { TEXT("*.cpp"), TEXT("*.h"), TEXT("*.cs"), TEXT("*.ini"), TEXT("*.json"), TEXT("*.csv") })
		{
			TArray<FString> Found;
			IFileManager::Get().FindFilesRecursive(Found, *FPaths::Combine(FPaths::ProjectDir(), Dir), Ext, true, false);
			Files.Append(Found);
		}
	}
	TestTrue(TEXT("des fichiers a lire"), Files.Num() > 100);
	for (const FString& File : Files)
	{
		if (FPaths::GetCleanFilename(File).StartsWith(TEXT("Names_"))) { continue; }
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *File)) { continue; }
		for (const FString& W : Words) { if (Text.Contains(W, ESearchCase::IgnoreCase)) { AddError(FString::Printf(TEXT("%s contient « %s »"), *File, *W)); } }
	}
	// Chaque ecole a ses quatre formes, dans les deux langues.
	const TSharedPtr<const FSchoolBook> Book = LoadDefaultSchools();
	TestEqual(TEXT("dix ecoles"), Book->List.Num(), 10);
	for (const FSchoolDef& S : Book->List)
	{
		TestEqual(FString::Printf(TEXT("%s : trois interdits"), *S.Id.ToString()), S.Taboos.Num(), 3);
		for (const TCHAR* Language : { TEXT("fr"), TEXT("en") })
		{
			for (const ENameForm Form : { ENameForm::One, ENameForm::Many, ENameForm::The, ENameForm::Of })
			{
				const FString Key = FString::Printf(TEXT("School.%s.%s"), *S.Id.ToString(), NameFormKey(Form));
				const FString Name = SimNameTextIn(Language, Key);
				TestTrue(FString::Printf(TEXT("%s en %s"), *Key, Language), !Name.IsEmpty() && Name != Key);
			}
		}
	}
	FSchoolBook Bad;
	TArray<FString> Errors;
	TestFalse(TEXT("un interdit inconnu est refuse"), ParseSchools(TEXT("[{\"Id\":\"X\",\"Power\":\"Ki\",\"Taboos\":[{\"Act\":\"Inconnu\",\"Weight\":100}]}]"), Bad, Errors));
	TestTrue(TEXT("et le message le nomme"), Errors.Num() > 0 && Errors[0].Contains(TEXT("Inconnu")));
	return true;
}

// Coupee : ni foi, ni lieu sacre, ni clerge, et la valeur de la phase 7 intacte. Allumee : la meme valeur, au depart.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestOff, "VoxelSim.Faith.OffIsPhase10", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestOff::RunTest(const FString&)
{
	FSimWorld Off, On;
	FthTestWorld(Off, 4101, 60, nullptr, 45, 45, 50, [](FSimWorldConfig& C) { C.Faith.bEnabled = false; });
	FthTestWorld(On, 4101);
	TestEqual(TEXT("aucune foi"), Off.Faiths.Num(), 0);
	TestFalse(TEXT("aucun lieu sacre"), Off.Cult.Place.IsValid() || Off.Locations.ContainsByPredicate([](const FSimLocation& L) { return L.PlaceType == FName(TEXT("Church")); }));
	TestFalse(TEXT("aucun clerge"), FindClergy(Off).IsValid());
	TestEqual(TEXT("aucune dime"), TitheRate(Off), 0);
	TestTrue(TEXT("un lieu sacre"), On.Cult.Place.IsValid());
	TestTrue(TEXT("un clerge"), FindClergy(On).IsValid());
	TestEqual(TEXT("autant de fois que d'habitants"), On.Faiths.Num(), On.Population.Num());
	int32 Same = 0, Lower = 0, Other = 0;
	for (int32 i = 0; i < FMath::Min(Off.Population.Num(), On.Population.Num()); ++i)
	{
		const FNpcRecord& A = Off.Population[i];
		const FNpcRecord& B = On.Population[i];
		if (A.Identity.Seed != B.Identity.Seed || B.Identity.Id == FindClergy(On)) { continue; }
		const int32 Was = ValueAt(Off, A, ESimValue::Faith), Now = ValueAt(On, B, ESimValue::Faith);
		if (Was == Now) { ++Same; }
		else if (On.Faiths[i].School == FaithSchool::None && Now < Was) { ++Lower; }
		else { ++Other; }
	}
	AddInfo(FString::Printf(TEXT("meme foi %d, baissee car sans ecole %d, autre %d"), Same, Lower, Other));
	TestTrue(TEXT("presque tous gardent leur foi"), Same > On.Population.Num() * 8 / 10);
	TestEqual(TEXT("aucun ecart inexplique"), Other, 0);
	AdvanceSimTo(Off, Off.Now + 40 * SimTime::Day);
	TestEqual(TEXT("toujours aucune foi"), Off.Faiths.Num(), 0);
	return FthTestOk(*this, Off);
}

// « Le ki ne prend jamais l'initiative. »
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestKi, "VoxelSim.Faith.KiNeverStarts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestKi::RunTest(const FString&)
{
	FSimWorld World;
	FthTestWorld(World, 4102, 60, TEXT("KiStrongest"), 45, 10, 50, [](FSimWorldConfig& C) { C.Faith.ZealFrom = -500; });   // le pire clerge, le pire pays
	int32 Ki = 0;
	for (int32 s = 1; s <= World.Schools->List.Num(); ++s)
	{
		const bool bKi = World.Schools->List[s - 1].Power == EPowerSource::Ki;
		Ki += bKi ? 1 : 0;
		TestEqual(*World.Schools->List[s - 1].Id.ToString(), MayStartReligiousHostility(World, (uint8)s), !bKi);
	}
	TestEqual(TEXT("quatre ecoles du ki"), Ki, 4);
	TestFalse(TEXT("sans foi, rien a imposer"), MayStartReligiousHostility(World, FaithSchool::None));
	AdvanceSimTo(World, World.Now + 400 * SimTime::Day);
	AddInfo(DescribeFaith(World));
	TestTrue(TEXT("il y a eu des sermons"), World.FaithStats.Ceremonies > 40);
	TestEqual(TEXT("aucune hostilite commencee par le ki"), World.FaithStats.KiHostile, 0);

	FSimWorld Mana;                                            // le meme reglage, une autre religion : la, cela arrive
	FthTestWorld(Mana, 4102, 60, TEXT("ManaChosen"), 45, 10, 50, [](FSimWorldConfig& C) { C.Faith.ZealFrom = -500; });
	AdvanceSimTo(Mana, Mana.Now + 400 * SimTime::Day);
	AddInfo(FString::Printf(TEXT("contre une autre religion : ki %d (s'est tu %d fois), mana %d"), World.FaithStats.KiHostile, World.FaithStats.KiPassedOver, Mana.FaithStats.OtherHostile));
	TestTrue(TEXT("l'occasion s'est presentee au ki"), World.FaithStats.KiPassedOver > 0);
	TestTrue(TEXT("ailleurs, un clerge zele le fait"), Mana.FaithStats.OtherHostile > 0);
	return FthTestOk(*this, World);
}

// Une religion qui ne change qu'un dialogue ne sert a rien.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestLife, "VoxelSim.Faith.SchoolChangesLife", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestLife::RunTest(const FString&)
{
	int32 Tavern[2] = {}, Field[2] = {};
	const TCHAR* const Schools[2] = { TEXT("KiMastery"), TEXT("FruitPact") };
	for (int32 k = 0; k < 2; ++k)
	{
		FSimWorld World;
		FthTestWorld(World, 4103, 60, Schools[k]);
		const FSimTime End = World.Now + 60 * SimTime::Day;
		while (World.Now < End)
		{
			AdvanceSimTo(World, World.Now + SimTime::Hour);
			for (const FNpcRecord& R : World.Population)
			{
				if (!IsSimulatedNpc(R)) { continue; }
				Tavern[k] += R.State.Activity.Type == ENpcActivity::Relax ? 1 : 0;
				Field[k] += R.State.Activity.Type == ENpcActivity::Work ? 1 : 0;
			}
		}
		FthTestOk(*this, World);
	}
	AddInfo(FString::Printf(TEXT("heures de taverne : %s %d, %s %d ; de travail : %d et %d"), Schools[0], Tavern[0], Schools[1], Tavern[1], Field[0], Field[1]));
	TestTrue(TEXT("ou s'enivrer est interdit, on boit au moins un dixieme de moins"), Tavern[0] * 10 < Tavern[1] * 9);
	TestTrue(TEXT("mais personne n'y renonce tout a fait"), Tavern[0] > 0);
	return true;
}

// Dans chaque village, les trois religions vivent encore apres cinq ans.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestThree, "VoxelSim.Faith.ThreeReligionsLive", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestThree::RunTest(const FString&)
{
	for (const TCHAR* School : { TEXT("KiHarmony"), TEXT("ManaStudy"), TEXT("FruitGift") })
	{
		FSimWorld World;
		FthTestWorld(World, 4104, 80, School);
		const int32 Before = MinorityPerMille(World);
		AdvanceSimTo(World, World.Now + 5 * SimTime::Year);
		const int32 After = MinorityPerMille(World);
		int32 By[(int32)EPowerSource::Count] = {};
		for (int32 i = 0; i < World.Faiths.Num(); ++i) { if (IsSimulatedNpc(World.Population[i])) { ++By[(int32)PowerOfSchool(World, World.Faiths[i].School)]; } }
		AddInfo(FString::Printf(TEXT("%s : minorites %d puis %d pour mille ; ki %d, mana %d, fruit %d, aucune %d\n%s"), School, Before, After, By[1], By[2], By[3], By[0], *DescribeFaith(World)));
		TestTrue(TEXT("les trois religions vivent"), By[1] > 0 && By[2] > 0 && By[3] > 0);
		TestTrue(TEXT("la minorite ne disparait pas"), After * 2 > Before);
		TestTrue(TEXT("et ne prend pas le village en cinq ans"), After < 500);
		FthTestOk(*this, World);
	}
	return true;
}

// Jamais plus de cinq pour cent du monde ; ni le culte ni la loi n'entrent dans l'attirance.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestShare, "VoxelSim.Faith.WorldShareUnderFive", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestShare::RunTest(const FString&)
{
	FCoupleRules Rules;
	Rules.bUnderFive = true;
	int64 Sum = 0;
	int32 Low = 1000, High = 0, Drawn = 0;
	constexpr int32 Regions = 400, People = 63000;
	for (int32 k = 0; k < Regions; ++k)
	{
		const int32 Rate = SameSexRatePerMille(Rules, 9000 + k);
		Sum += Rate; Low = FMath::Min(Low, Rate); High = FMath::Max(High, Rate);
	}
	for (int32 i = 0; i < People; ++i)
	{
		FNpcRecord R;
		R.Identity.Seed = SimSeed::Combine(77, (uint64)i);
		Drawn += IsDrawnToSameSex(Rules, 9000 + i % Regions, R) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("taux : de %d a %d, moyenne %lld ; dans un monde de %d : %d, soit %.1f pour mille"), Low, High, (long long)(Sum / Regions), People, Drawn, Drawn * 1000.0 / People));
	TestTrue(TEXT("entre trente et cinquante"), Low >= 30 && High <= 50);
	TestTrue(TEXT("quarante en moyenne"), Sum / Regions >= 38 && Sum / Regions <= 42);
	TestTrue(TEXT("sous cinq pour cent du monde"), Drawn * 20 < People);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestLaw, "VoxelSim.Faith.MarriageLawByCountry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestLaw::RunTest(const FString&)
{
	struct FCase { int32 Learning, Tolerance; bool bAllowed; };
	for (const FCase& C : { FCase{ 20, 20, false }, FCase{ 80, 10, true }, FCase{ 10, 80, true }, FCase{ 70, 70, true } })
	{
		for (const TCHAR* School : { TEXT("KiMastery"), TEXT("ManaChosen"), TEXT("FruitCurse") })
		{
			FSimWorld World;
			FthTestWorld(World, 4105, 20, School, C.Learning, C.Tolerance);
			TestEqual(FString::Printf(TEXT("savoir %d, tolerance %d, %s"), C.Learning, C.Tolerance, School), SameSexMarriageAllowed(World.Couple, World.WorldSeed), C.bAllowed);
		}
	}
	return true;
}

// Expliquer : le savoir du pays change la reponse, et le meme deuil peut separer un couple.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestExplain, "VoxelSim.Faith.ExplainByCountry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestExplain::RunTest(const FString&)
{
	int32 Natural[2] = {}, All[2] = {};
	for (int32 k = 0; k < 2; ++k)
	{
		FSimWorld World;
		FthTestWorld(World, 4106, 80, TEXT("ManaChosen"), k == 0 ? 80 : 20, 40);
		TArray<TPair<FNpcId, FNpcId>> Couples;
		for (const FNpcRecord& R : World.Population)
		{
			if (IsSimulatedNpc(R) && R.State.Spouse.IsValid() && R.Identity.Id.Value < R.State.Spouse.Value && World.FindNpc(R.State.Spouse) && IsSimulatedNpc(*World.FindNpc(R.State.Spouse))) { Couples.Emplace(R.Identity.Id, R.State.Spouse); }
		}
		uint32 Fake = 1;                                       // un enfant perdu, le meme pour les deux
		for (const auto& C : Couples)
		{
			FaithOnEvent(World, C.Key, EFaithEvent::DeathOfChild, Fake);
			FaithOnEvent(World, C.Value, EFaithEvent::DeathOfChild, Fake);
			++Fake;
		}
		for (int32 e = 0; e < (int32)EExplain::Count; ++e) { All[k] += World.FaithStats.Explained[e]; }
		Natural[k] = World.FaithStats.Explained[(int32)EExplain::Natural];
		AddInfo(FString::Printf(TEXT("savoir %d : %d couples\n%s"), k == 0 ? 80 : 20, Couples.Num(), *DescribeFaith(World)));
		if (k == 1) { TestTrue(TEXT("au moins un couple se separe sur la foi"), World.FaithStats.Split > 0); }
		FthTestOk(*this, World);
	}
	TestTrue(TEXT("pays savant : la nature d'abord"), Natural[0] * 2 > All[0]);
	TestTrue(TEXT("pays sans savoir : rarement la nature"), Natural[1] * 5 < All[1]);

	// Une pluie faite par magie : on la reconnait selon le savoir et l'instruction.
	TestEqual(TEXT("borne"), SeesConjuredPerMille(100, 100), 950);
	TestEqual(TEXT("cinq pour mille par point"), SeesConjuredPerMille(40, 20), 300);
	FSimWorld Storm;
	FthTestWorld(Storm, 4106, 80, TEXT("ManaStudy"), 90, 40, 0, [](FSimWorldConfig& C) { C.Weather = MakeShared<FFthTestStorm>(); });
	for (const FNpcRecord& R : Storm.Population) { if (IsSimulatedNpc(R)) { FaithOnEvent(Storm, R.Identity.Id, EFaithEvent::Flood); } }
	int32 Total = 0;
	for (const int32 N : Storm.FaithStats.Explained) { Total += N; }
	const int32 Magic = Storm.FaithStats.Explained[(int32)EExplain::Magic];
	AddInfo(FString::Printf(TEXT("tempete magique : %d la reconnaissent sur %d"), Magic, Total));
	TestTrue(TEXT("un pays savant reconnait la magie, sans etre infaillible"), Magic * 10 > Total * 3 && Magic < Total);
	return true;
}

// Celui qui ne croit plus : il le cache la ou l'on juge, jamais en pays savant et tolerant.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestHide, "VoxelSim.Faith.PretendOnlyWhereJudged", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestHide::RunTest(const FString&)
{
	int32 Hide[2] = {}, Lost[2] = {};
	for (int32 k = 0; k < 2; ++k)
	{
		FSimWorld World;
		FthTestWorld(World, 4107, 80, TEXT("ManaChosen"), k == 0 ? 80 : 40, k == 0 ? 80 : 20);
		const FNpcId Priest = FindClergy(World);
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 20 || R.Identity.Id == Priest || !SchoolDef(World, World.Faiths[i].School)) { continue; }
			World.Faiths[i].Faith = 16;                        // au bord : un malheur de plus
			for (uint32 e = 1; e <= 12 && SchoolDef(World, World.Faiths[i].School); ++e) { FaithOnEvent(World, R.Identity.Id, EFaithEvent::DeathOfChild, e); }
			Lost[k] += World.Faiths[i].School == FaithSchool::None ? 1 : 0;
			Hide[k] += World.Faiths[i].Has(FaithFlag::Pretends) ? 1 : 0;
		}
		AddInfo(DescribeFaith(World));
		FthTestOk(*this, World);
	}
	AddInfo(FString::Printf(TEXT("savant et tolerant : %d ne croient plus, %d le cachent ; ailleurs : %d et %d"), Lost[0], Hide[0], Lost[1], Hide[1]));
	TestEqual(TEXT("la ou personne ne juge, personne ne fait semblant"), Hide[0], 0);
	TestTrue(TEXT("ailleurs, certains le cachent"), Hide[1] > 0);
	TestTrue(TEXT("et d'autres le disent"), Hide[1] < Lost[1]);
	return true;
}

// Le clerge meurt : un eleve prend la suite, ou l'ecole envoie quelqu'un. Jamais plus d'un an sans personne.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestHeir, "VoxelSim.Faith.ClergySuccession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestHeir::RunTest(const FString&)
{
	FSimWorld World;
	FthTestWorld(World, 4108, 60);
	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
	int32 Longest = 0;
	for (int32 k = 0; k < 4; ++k)
	{
		const FNpcId Was = FindClergy(World);
		if (!TestTrue(TEXT("un clerge"), Was.IsValid())) { return false; }
		if (k == 2) { World.Cult.Pupil = FNpcId(); }           // sans eleve : l'ecole envoie
		KillNpc(World, Was);
		int32 Days = 0;
		while (!FindClergy(World).IsValid() && Days < 400) { AdvanceSimTo(World, World.Now + SimTime::Day); ++Days; }
		Longest = FMath::Max(Longest, Days);
		AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
	}
	AddInfo(FString::Printf(TEXT("la plus longue attente : %d jours\n%s"), Longest, *DescribeFaith(World)));
	TestTrue(TEXT("les deux chemins ont servi"), World.FaithStats.Successions > 0 && World.FaithStats.Envoys > 0);
	TestTrue(TEXT("jamais plus de trois cents jours"), Longest <= 301);
	return FthTestOk(*this, World);
}

// Huit jours au lieu sacre, puis il se rend ou il part.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestAsylum, "VoxelSim.Faith.AsylumEightDays", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestAsylum::RunTest(const FString&)
{
	FSimWorld World;
	FthTestWorld(World, 4109, 60);
	AdvanceSimTo(World, World.Now + 10 * SimTime::Day);
	const FNpcId Judge = FindOffice(World, EOffice::Judge), Victim = FindOffice(World, EOffice::Provost);
	if (!TestTrue(TEXT("un juge et un prevot"), Judge.IsValid() && Victim.IsValid())) { return false; }
	TArray<FNpcId> Ids;
	for (const FNpcRecord& R : World.Population) { const int32 Age = R.GetAgeYears(World.Now); if (IsSimulatedNpc(R) && Age >= 20 && Age < 60 && R.Identity.Id != Judge && R.Identity.Id != Victim && R.Identity.Id != FindClergy(World)) { Ids.Add(R.Identity.Id); } }
	int32 In = 0, Refused = 0;
	TArray<TPair<FNpcId, uint32>> Safe;
	for (int32 k = 0; k < Ids.Num() && In < 6; ++k)
	{
		const uint32 Case = OpenCase(World, EFactType::Struck, Victim, Victim, World.Eco.Hall, FIntPoint(0, 0), (int32)(World.Now / SimTime::Day) - 3 * k, 100, true);
		FSimCase* C = World.Cases.FindByPredicate([Case](const FSimCase& X) { return X.Id == Case; });
		if (!C) { continue; }
		C->Accused = Ids[k]; C->Verdict = (uint8)EVerdict::Guilty; C->Stage = (uint8)ECaseStage::Closed; C->CloseDay = (int32)(World.Now / SimTime::Day); C->Sentence = (uint8)ESentence::Jail;
		if (SeekAsylum(World, Ids[k], Case)) { ++In; Safe.Emplace(Ids[k], Case); } else { ++Refused; World.Cases.RemoveAll([Case](const FSimCase& X) { return X.Id == Case; }); }
	}
	TestTrue(TEXT("certains entrent, d'autres non"), In >= 4 && Refused > 0);
	for (const auto& S : Safe)
	{
		const FSimSentence* H = FindHeld(World, S.Key);
		TestTrue(TEXT("il est sous asile"), H && H->Kind == (uint8)ESentence::Asylum);
		const FNpcRecord* R = World.FindNpc(S.Key);
		TestTrue(TEXT("au lieu sacre"), HeldActivity(World, *R).Location == World.Cult.Place);
	}
	AdvanceSimTo(World, World.Now + 10 * SimTime::Day);
	int32 Jail = 0, Gone = 0;
	for (const auto& S : Safe)
	{
		const FSimSentence* H = FindHeld(World, S.Key);
		TestFalse(TEXT("l'asile a une fin"), H && H->Kind == (uint8)ESentence::Asylum);
		Jail += H && H->Kind == (uint8)ESentence::Jail ? 1 : 0;
		Gone += FindOutlaw(World, S.Key) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("%d entrent, %d refuses ; apres huit jours : %d au cachot, %d partis\n%s"), In, Refused, Jail, Gone, *DescribeFaith(World)));
	TestEqual(TEXT("chacun a fait son choix"), Jail + Gone, Safe.Num());
	return FthTestOk(*this, World);
}

// Au milieu d'une ceremonie : sauver, recharger, et la suite est la meme.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestSave, "VoxelSim.Faith.SaveMidCeremony", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestSave::RunTest(const FString&)
{
	FSimWorld A;
	FthTestWorld(A, 4110, 50);
	AdvanceSimTo(A, A.Now + 35 * SimTime::Day);
	while (!IsRestDay(A, A.Now / SimTime::Day)) { AdvanceSimTo(A, (A.Now / SimTime::Day + 1) * SimTime::Day); }
	AdvanceSimTo(A, (A.Now / SimTime::Day) * SimTime::Day + 10 * SimTime::Hour);
	int32 Praying = 0;
	for (const FNpcRecord& R : A.Population) { Praying += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Ceremony ? 1 : 0; }
	AddInfo(FString::Printf(TEXT("%d a la ceremonie, sur %d adultes"), Praying, FthTestLiving(A)));
	TestTrue(TEXT("on est au milieu d'une ceremonie"), Praying > 10);
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	if (!TestTrue(TEXT("sauver"), SerializeSimWorld(Writer, A))) { return false; }
	FSimWorld B;
	FthTestWorld(B, 4110, 50);
	FMemoryReader Reader(Bytes, true);
	if (!TestTrue(TEXT("charger"), SerializeSimWorld(Reader, B))) { return false; }
	TestEqual(TEXT("les fois"), B.Faiths.Num(), A.Faiths.Num());
	TestTrue(TEXT("au meme octet"), A.Faiths.Num() == B.Faiths.Num() && FMemory::Memcmp(A.Faiths.GetData(), B.Faiths.GetData(), A.Faiths.Num() * sizeof(FSimFaith)) == 0);
	const FSimTime End = A.Now + 9 * SimTime::Day;
	AdvanceSimTo(A, End);
	AdvanceSimTo(B, End);
	TArray<uint8> Left, Right;
	FMemoryWriter L(Left, true), M(Right, true);
	SerializeSimWorld(L, A);
	SerializeSimWorld(M, B);
	TestTrue(TEXT("neuf jours plus tard, les deux mondes sont identiques"), Left == Right);
	return FthTestOk(*this, B);
}

// Dime, dons, salaires, aides : pas un denier ni un kilo ne nait ou ne se perd.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestMoney, "VoxelSim.Faith.NothingLost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFthTestMoney::RunTest(const FString&)
{
	FSimWorld World;
	FthTestWorld(World, 4111, 70);
	const int64 Before = MoneyWithoutMint(World);
	AdvanceSimTo(World, World.Now + 500 * SimTime::Day);
	AddInfo(DescribeFaith(World));
	TestEqual(TEXT("les deniers"), MoneyWithoutMint(World), Before);
	TestTrue(TEXT("la dime est entree"), World.FaithStats.TitheKg > 0);
	TestTrue(TEXT("le clerge est paye"), World.FaithStats.Wages > 0);
	TestTrue(TEXT("les pauvres sont aides"), World.FaithStats.Aided > 0);
	const FSimLocation* Place = FindLocation(World, World.Cult.Place);
	TestTrue(TEXT("la caisse n'est jamais vide au point de devoir"), Place && Place->Money >= 0);
	return FthTestOk(*this, World);
}

#endif
