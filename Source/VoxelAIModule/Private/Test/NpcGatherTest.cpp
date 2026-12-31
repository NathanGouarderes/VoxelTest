#include "Misc/AutomationTest.h"
#include "NpcGather.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimLegend.h"
#include "Sim/SimNames.h"
#include "Sim/SimTalk.h"
#include "Sim/SimWorld.h"
#include "Talk/TalkScene.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 11E, cote jeu. Noms prefixes "NpcGatTest".
namespace
{
	FTalkScene NpcGatTestSpeech()
	{
		FTalkScene S;
		S.Serial = 77;
		S.Audience = 120;
		S.School = TEXT("KiHarmony");
		S.Who[0].Name.Id = 5; S.Who[0].Name.First = 3; S.Who[0].Name.Family = 4;
		S.Who[0].Age = 52;
		for (const TCHAR* Key : { TEXT("Speech.Open.KiHarmony.1"), TEXT("Speech.Sermon.2.2"), TEXT("Speech.Pray.KiHarmony.3") }) { S.Lines.AddDefaulted(); S.Speech.Add(Key); }
		return S;
	}
	FString NpcGatTestJson(TConstArrayView<FString> Texts)
	{
		FString Out = TEXT("{\"lignes\":[");
		for (int32 i = 0; i < Texts.Num(); ++i) { Out += FString::Printf(TEXT("%s{\"qui\":0,\"texte\":\"%s\"}"), i ? TEXT(",") : TEXT(""), *Texts[i]); }
		return Out + TEXT("]}");
	}
}

#define NPCGAT_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelAI.Gather." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

NPCGAT_TEST(FNpcGatTestSpeech, "SpeechIsChecked")
bool FNpcGatTestSpeech::RunTest(const FString&)
{
	const FTalkScene S = NpcGatTestSpeech();
	TArray<FString> Lines;
	FString Why;
	for (const ETalkLanguage Language : { ETalkLanguage::French, ETalkLanguage::English })
	{
		TArray<FString> Plain;
		for (int32 i = 0; i < 3; ++i) { Plain.Add(TalkText::SimpleLine(S, i, Language)); TestTrue(TEXT("le texte de la table"), Plain[i].Len() > 20 && !Plain[i].StartsWith(TEXT("Speech."))); }
		TestTrue(FString::Printf(TEXT("les textes simples passent le controle : %s"), *Why), TalkText::CheckAnswer(S, Language, NpcGatTestJson(Plain), Lines, Why));
		// La demande donne l'ecole, le public et le caractere. Ni force, ni nom de legende ou de maitre.
		FString System, User;
		TalkText::BuildPrompt(S, Language, System, User);
		TestTrue(TEXT("le public"), User.Contains(TEXT("120")));
		TestTrue(TEXT("l'ecole"), User.Contains(SimNameTextIn(Language == ETalkLanguage::French ? TEXT("fr") : TEXT("en"), TEXT("School.KiHarmony.The"))));
		for (const FMasterDef& M : LoadDefaultLegends()->Masters) { if (!M.Name.IsEmpty()) { TestFalse(TEXT("aucun maitre dans la demande"), (System + User).Contains(M.Name)); } }
	}
	auto Refused = [&](const FString& First, const TCHAR* What)
	{
		TArray<FString> T = { First, TalkText::SimpleLine(S, 1, ETalkLanguage::French), TalkText::SimpleLine(S, 2, ETalkLanguage::French) };
		TestFalse(What, TalkText::CheckAnswer(S, ETalkLanguage::French, NpcGatTestJson(T), Lines, Why));
		TestTrue(TEXT("les autres phrases restent"), Lines.Num() == 3 && Lines[0].IsEmpty() && !Lines[1].IsEmpty());
		AddInfo(FString::Printf(TEXT("%s -> %s"), *First, *Why));
	};
	Refused(TEXT("Sa force vaut 8000, sachez-le."), TEXT("une force chiffree"));
	Refused(TEXT("Il est fort comme mille hommes."), TEXT("une force en lettres"));
	for (const FMasterDef& M : LoadDefaultLegends()->Masters)
	{
		// En tete de phrase la majuscule ne prouve rien : c'est la liste des legendes qui l'arrete.
		if (!M.Name.IsEmpty()) { Refused(M.Name + TEXT(" vous regarde, tenez vos promesses."), TEXT("un nom de legende absent de la demande")); }
	}
	// Une seule phrase : celle d'un orateur a l'assemblee.
	FTalkScene One = S;
	One.Speech = { TEXT("Speech.Assembly.4.For.2") };
	One.Lines.SetNum(1);
	const TArray<FString> Said = { TalkText::SimpleLine(One, 0, ETalkLanguage::French) };
	TestTrue(TEXT("une phrase suffit pour un discours"), TalkText::CheckAnswer(One, ETalkLanguage::French, NpcGatTestJson(Said), Lines, Why));
	return true;
}

NPCGAT_TEST(FNpcGatTestSlots, "PlacesAreKept")
bool FNpcGatTestSlots::RunTest(const FString&)
{
	TArray<FTownGatherPerson> P;
	for (uint32 k = 1; k <= 60; ++k) { FTownGatherPerson& X = P.AddDefaulted_GetRef(); X.Npc = k; X.Pose = (uint8)(k == 1 ? EGatherPose::Lead : EGatherPose::Listen); }
	TMap<uint32, uint32> Slots;
	UNpcGatherSubsystem::GiveSlots(Slots, P);
	TMap<uint32, uint16> First;
	for (const FTownGatherPerson& X : P) { First.Add(X.Npc, X.Slot); }
	P.RemoveAt(10);                                                // quelqu'un part, trois autres arrivent, et on lit la liste a l'envers
	for (uint32 k = 90; k < 93; ++k) { FTownGatherPerson& X = P.AddDefaulted_GetRef(); X.Npc = k; X.Pose = (uint8)EGatherPose::HandUp; }
	Algo::Reverse(P);
	UNpcGatherSubsystem::GiveSlots(Slots, P);
	TSet<uint32> Used;
	int32 Moved = 0;
	for (const FTownGatherPerson& X : P)
	{
		bool bTwice = false;
		Used.Add((uint32)TownGather::SeatOf((EGatherPose)X.Pose) << 16 | X.Slot, &bTwice);
		TestFalse(TEXT("deux personnes a la meme place"), bTwice);
		if (const uint16* Was = First.Find(X.Npc)) { Moved += *Was != X.Slot ? 1 : 0; }
	}
	TestEqual(TEXT("personne n'a bouge"), Moved, 0);
	TestEqual(TEXT("la table suit les presents"), Slots.Num(), P.Num());
	return true;
}

NPCGAT_TEST(FNpcGatTestRow, "PageLineReads")
bool FNpcGatTestRow::RunTest(const FString&)
{
	FNpcHeardRow R;
	R.Who.Id = 5; R.Who.First = 3; R.About.Id = 9; R.About.First = 7; R.Side = 1;
	int32 Read = 0;
	for (int32 t = 1; t < (int32)EFactType::Count; ++t)
	{
		if (!Heard::IsAboutFaith((uint8)t)) { continue; }
		R.Kind = (uint8)EHeard::Fact; R.Subject = (uint8)t; R.Degree = 1;
		for (const ETalkLanguage Language : { ETalkLanguage::French, ETalkLanguage::English })
		{
			const FString Text = R.Text(Language);
			TestTrue(FString::Printf(TEXT("fait %d : %s"), t, *Text), Text.Contains(TalkText::FirstName(R.About)) && !Text.Contains(TEXT("{")));
			// La page dit quand il l'a ENTENDU. « C'etait aujourd'hui », relu un mois plus tard, serait faux.
			TestFalse(TEXT("la phrase ne dit pas quand"), Text.Contains(TEXT("aujourd'hui")) || Text.Contains(TEXT("today")));
		}
		++Read;
	}
	TestTrue(TEXT("au moins dix faits"), Read >= 10);
	R.Kind = (uint8)EHeard::Prayer; R.School = TEXT("ManaNature"); R.Variant = 2;
	TestTrue(TEXT("une priere"), R.Text(ETalkLanguage::French).Len() > 20 && !R.Text(ETalkLanguage::French).StartsWith(TEXT("Speech")));
	AddInfo(R.Text(ETalkLanguage::French));
	return true;
}

// Un sermon disait « c'etait aujourd'hui » d'un concours gagne quatre jours plus tot.
NPCGAT_TEST(FNpcGatTestWhen, "SermonKnowsItsDate")
bool FNpcGatTestWhen::RunTest(const FString&)
{
	FPopulationGenParams P;
	P.WorldSeed = 6611; P.TownId = 9; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
	FSimWorldConfig Config;
	Config.Catalog = LoadDefaultSimCatalog();
	Config.DailyLife.bUseUtility = true;
	FSimWorld World;
	CreateSimWorld(World, P, FSimRules(), 20, Config);
	EnableDailyLife(World);
	TArray<FNpcId> Adults;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 25) { Adults.Add(R.Identity.Id); } }
	if (!TestTrue(TEXT("deux adultes"), Adults.Num() >= 2)) { return false; }
	const FNpcId Who = Adults[0], Winner = Adults[1];
	WitnessFact(World, Who, EFactType::WonContest, Winner, 1);
	const FSimFact* Said = nullptr;
	for (const FSimFact& F : FactsOf(World, Who)) { if (F.Type == EFactType::WonContest && F.Subject == Winner) { Said = &F; } }
	if (!TestNotNull(TEXT("il l'a vu"), Said)) { return false; }
	FSimHeard H;
	H.Who = Who; H.About = Winner; H.Kind = (uint8)EHeard::Fact; H.Subject = (uint8)EFactType::WonContest;
	const TPair<int32, const TCHAR*> Cases[] = { { 0, TEXT("aujourd'hui") }, { 1, TEXT("hier") }, { 4, TEXT("quelques jours") }, { 60, TEXT("mois") }, { 800, TEXT("années") } };
	const FSimTime Start = World.Now;
	for (const TPair<int32, const TCHAR*>& C : Cases)
	{
		World.Now = Start + (FSimTime)C.Key * SimTime::Day;        // seule la date de la phrase est essayee ici
		FTalkScene S;
		if (!TestTrue(TEXT("un discours"), TalkScene::BuildSpeech(World, Who, Said, { H }, 100, [](uint32) { return FString(); }, 7, S))) { return false; }
		TestEqual(TEXT("les jours"), (int32)S.Facts[0].DaysAgo, C.Key);
		const FString Text = TalkText::SimpleLine(S, 0, ETalkLanguage::French);
		TestTrue(FString::Printf(TEXT("%d jours : %s"), C.Key, *Text), Text.Contains(C.Value));
	}
	return true;
}

#endif
