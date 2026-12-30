#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Talk/DialogueWriter.h"
#include "Talk/LlamaServer.h"
#include "Talk/NpcTalkSubsystem.h"
#include "Talk/TalkSamples.h"
#include "Talk/TalkScene.h"
#include "Sim/SimTalk.h"
#include "Sim/SimTalkView.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la phase 8D : ce qui se dit s'ecrit, et ne part qu'a qui l'entend.
// =====================================================================
namespace
{
	// Noms prefixes "NpcTalkTest" : uniques dans le build unity.
	enum class EFakeModel : uint8 { Good, TooSlow, BrokenJson, InventedName, Killed };

	FString NpcTalkTestJson(const FTalkScene& Scene, TFunctionRef<FString(int32)> Text)
	{
		FString Out = TEXT("{\"lignes\":[");
		for (int32 i = 0; i < Scene.Lines.Num(); ++i) { Out += FString::Printf(TEXT("%s{\"qui\":%d,\"texte\":\"%s\"}"), i ? TEXT(",") : TEXT(""), Scene.Lines[i].Who, *Text(i)); }
		return Out + TEXT("]}");
	}

	// Un texte correct pour cette replique : le nom, le doute, et rien d'autre.
	FString NpcTalkTestGood(const FTalkScene& Scene, int32 i)
	{
		const FTalkLine& L = Scene.Lines[i];
		// Jamais deux fois la meme phrase : un bon modele ne se repete pas.
		const TCHAR* Small[] = { TEXT("Je le sais, et ça me pèse."), TEXT("Ah, je vois."), TEXT("Eh bien, tant mieux."), TEXT("Il faut faire attention."), TEXT("Je m'en souviendrai."), TEXT("Allez, je te laisse.") };
		if (L.Topic != ETalkTopic::Fact) { return Small[i % UE_ARRAY_COUNT(Small)]; }
		const FTalkFact& F = Scene.Facts[L.Fact];
		return TEXT("On me l'a dit, pour ") + (F.Subject.bPlayer ? FString(TEXT("JOUEUR_1")) : TalkText::FirstName(F.Subject)) + (F.Object.Id > 2 ? TEXT(" et ") + TalkText::FirstName(F.Object) : FString()) + TEXT(".");
	}

	// Le faux modele : il passe par FModelWriter, donc par la vraie file, le vrai delai et le vrai controle.
	class FFakeTransport final : public ITalkTransport
	{
	public:
		EFakeModel Mode = EFakeModel::Good;
		FTalkScene Scene;
		bool bAlive = true;
		int32 Sends = 0;
		TArray<TFunction<void(bool, const FString&)>> Held;      // les reponses jamais rendues
		virtual bool IsReady() const override { return bAlive; }
		virtual FString Describe() const override { return TEXT("faux modele"); }
		virtual void Send(const FString& Body, double Timeout, TFunction<void(bool, const FString&)> OnDone) override
		{
			++Sends;
			if (Mode == EFakeModel::TooSlow) { Held.Add(MoveTemp(OnDone)); return; }
			if (Mode == EFakeModel::Killed) { bAlive = false; OnDone(false, TEXT("pas de reponse du modele")); return; }
			FString Content = NpcTalkTestJson(Scene, [this](int32 i) { return Mode == EFakeModel::InventedName ? FString(TEXT("Je l'ai dit a Gontran, il le sait.")) : NpcTalkTestGood(Scene, i); });
			if (Mode == EFakeModel::BrokenJson) { Content = Content.Left(Content.Len() / 2); }
			OnDone(true, FString(TEXT("{\"choices\":[{\"message\":{\"content\":\"")) + Content.Replace(TEXT("\""), TEXT("\\\"")) + TEXT("\"}}]}"));
		}
	};
}

// ---------------- Chaque fait, chaque degre, chaque langue ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcTalkPhrasesTest, "VoxelSim.Dialogue.SimplePhrases", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNpcTalkPhrasesTest::RunTest(const FString& Parameters)
{
	FString Error;
	TestTrue(TEXT("tables completes"), TalkText::ValidateTables(Error));
	if (!Error.IsEmpty()) { AddError(Error); }
	int32 Count = 0;
	for (int32 t = 1; t < (int32)EFactType::Count; ++t)
	{
		for (int32 d = 0; d < 3; ++d) for (int32 Who = 0; Who < 4; ++Who) for (int32 g = 0; g < 4; ++g)
		{
			FTalkScene S = TalkSamples::Make(1);
			S.Who[0].Name.bFemale = (g & 1) != 0;
			FTalkFact& F = S.Facts[0];
			F.Type = (uint8)t;
			F.Degree = (uint8)d;
			F.Subject.bFemale = (g & 2) != 0;
			F.Object = TalkSamples::Make(2).Facts[0].Object;
			if (Who == 1) { F.Subject = S.Who[0].Name; }
			if (Who == 2) { F.Subject = S.Who[1].Name; }
			if (Who == 3) { F.Object = S.Who[1].Name; }
			TalkScene::PlanLines(S, true);
			TestTrue(TEXT("2 a 6 repliques"), S.Lines.Num() >= TalkScene::MinLines && S.Lines.Num() <= TalkScene::MaxLines);
			for (int32 l = 0; l < S.Lines.Num(); ++l) for (const ETalkLanguage Language : { ETalkLanguage::French, ETalkLanguage::English })
			{
				const FString Text = TalkText::SimpleLine(S, l, Language);
				++Count;
				if (Text.IsEmpty() || Text.Len() > TalkScene::MaxChars || Text.Contains(TEXT("{")) || Text.Contains(TEXT("|")) || Text.Contains(TEXT("gender"))) { AddError(FString::Printf(TEXT("fait %d degre %d : \"%s\""), t, d, *Text)); }
			}
		}
	}
	// Ni « a moi », ni « toi est » : quand l'un des deux est dans l'histoire, la phrase change de tournure.
	for (int32 t = 1; t < (int32)EFactType::Count; ++t) for (int32 Case = 0; Case < 4; ++Case)
	{
		FTalkScene S = TalkSamples::Make(2);
		FTalkFact& F = S.Facts[0];
		F.Type = (uint8)t;
		if (Case == 0) { F.Subject = S.Who[F.Speaker].Name; }
		if (Case == 1) { F.Subject = S.Who[1 - F.Speaker].Name; }
		if (Case == 2) { F.Object = S.Who[F.Speaker].Name; }
		if (Case == 3) { F.Object = S.Who[1 - F.Speaker].Name; }
		if ((EFactType)t == EFactType::Death || ((EFactType)t == EFactType::Killed && Case >= 2)) { continue; }     // un mort ne parle pas
		const FString Text = TEXT(" ") + TalkText::SimpleLine(S, 1, ETalkLanguage::French).Replace(TEXT("Merci à toi"), TEXT("Merci"));
		for (const TCHAR* Bad : { TEXT(" à moi"), TEXT(" à toi"), TEXT(" moi se "), TEXT(" toi se "), TEXT(" moi a "), TEXT(" toi a "), TEXT(" moi est "), TEXT(" toi est "), TEXT(" moi et "), TEXT(" toi et "), TEXT(" et moi se"), TEXT(" et toi se"), TEXT(" toi n'"), TEXT(" moi n'"), TEXT(" toi s'"), TEXT(" moi s'"), TEXT(" toi raconte"), TEXT(" frappé moi"), TEXT(" frappé toi"), TEXT(" menacé moi"), TEXT(" menacé toi"), TEXT(" accusé moi"), TEXT(" accusé toi"), TEXT(" payé moi"), TEXT(" payé toi"), TEXT(" de moi"), TEXT(" de toi.") })
		{
			if (Text.Contains(Bad)) { AddError(FString::Printf(TEXT("fait %d cas %d : %s"), t, Case, *Text)); }
		}
	}
	// L'accord : la meme phrase, un homme puis une femme.
	FTalkScene Dead = TalkSamples::Make(1);
	Dead.Facts[0].Degree = 1;
	Dead.Facts[0].Subject.bFemale = false;
	TestTrue(TEXT("il est mort"), TalkText::SimpleLine(Dead, 1, ETalkLanguage::French).Contains(TEXT("est mort,")));
	Dead.Facts[0].Subject.bFemale = true;
	TestTrue(TEXT("elle est morte"), TalkText::SimpleLine(Dead, 1, ETalkLanguage::French).Contains(TEXT("est morte,")));
	AddInfo(FString::Printf(TEXT("DIALOGUE PHRASES | %d phrases verifiees"), Count));
	return true;
}

// ---------------- Le controle du texte ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcTalkCheckTest, "VoxelSim.Dialogue.CheckAnswer", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNpcTalkCheckTest::RunTest(const FString& Parameters)
{
	const FTalkScene S = TalkSamples::Make(1);
	TArray<FString> Lines;
	FString Why;
	auto Check = [&](const TCHAR* First) { return TalkText::CheckAnswer(S, ETalkLanguage::French, NpcTalkTestJson(S, [&](int32 i) { return i == 0 ? FString(First) : NpcTalkTestGood(S, i); }), Lines, Why); };
	TestTrue(TEXT("un bon texte passe"), Check(TEXT("Bonjour, je ne t'avais pas vu.")));
	TestTrue(TEXT("un nom de la scene passe"), Check(*(TEXT("Tu sais, pour ") + TalkText::FirstName(S.Facts[0].Subject) + TEXT(" ?"))));
	const TCHAR* Bad[] = {
		TEXT("Je l'ai dit a Zorglub hier."), TEXT("Gontran le sait."), TEXT("Il y a 37 loups."), TEXT("Il a vu quinze loups."), TEXT("Prends ta voiture."), TEXT("Va voir http://exemple.fr"),
		TEXT("C'est <b>grave</b>."), TEXT("Regarde le fichier C:\\\\Windows"), TEXT("JOUEUR_1 est la."), TEXT("") };
	for (const TCHAR* B : Bad) { TestFalse(FString::Printf(TEXT("refuse : %s"), B), Check(B)); TestTrue(TEXT("avec une raison"), !Why.IsEmpty()); }
	TestFalse(TEXT("trop long"), Check(*FString::ChrN(170, TEXT('a'))));
	const FString Good = NpcTalkTestJson(S, [&S](int32 i) { return NpcTalkTestGood(S, i); });
	TestFalse(TEXT("JSON coupe"), TalkText::CheckAnswer(S, ETalkLanguage::French, Good.LeftChop(5), Lines, Why));
	TestFalse(TEXT("JSON vide"), TalkText::CheckAnswer(S, ETalkLanguage::French, TEXT(""), Lines, Why));
	TestFalse(TEXT("mauvais personnage"), TalkText::CheckAnswer(S, ETalkLanguage::French, Good.Replace(TEXT("\"qui\":1"), TEXT("\"qui\":0")), Lines, Why));
	TestFalse(TEXT("mauvaise langue"), TalkText::CheckAnswer(S, ETalkLanguage::English, Good, Lines, Why));

	// Une nouvelle reste la meme nouvelle.
	auto News = [&](const TCHAR* Text) { return TalkText::CheckAnswer(S, ETalkLanguage::French, NpcTalkTestJson(S, [&](int32 i) { return S.Lines[i].Topic == ETalkTopic::Fact ? FString(Text) : NpcTalkTestGood(S, i); }), Lines, Why); };
	TestFalse(TEXT("le mort n'est plus nomme"), News(TEXT("On m'a dit qu'il est mort.")));
	TestFalse(TEXT("le doute a disparu"), News(*(TalkText::FirstName(S.Facts[0].Subject) + TEXT(" est mort, je l'ai vu."))));
	TestTrue(TEXT("les autres repliques restent"), Lines.Num() == S.Lines.Num() && Lines[1].IsEmpty() && !Lines[0].IsEmpty());
	TestFalse(TEXT("phrase coupee"), News(*(TEXT("On m'a dit que ") + TalkText::FirstName(S.Facts[0].Subject) + TEXT(" est mort,"))));
	TestTrue(TEXT("le point oublie est remis"), News(*(TEXT("On m'a dit la mort de ") + TalkText::FirstName(S.Facts[0].Subject))) && Lines[1].EndsWith(TEXT(".")));

	// Le nom d'un joueur ne va jamais au modele, et revient a l'affichage.
	const FTalkScene P = TalkSamples::Make(5);
	const FString Request = TalkText::BuildRequest(P, ETalkLanguage::French, FString());
	TestTrue(TEXT("le modele voit JOUEUR_1"), Request.Contains(TEXT("JOUEUR_1")));
	TestFalse(TEXT("le modele ne voit pas le vrai nom"), Request.Contains(TEXT("Ignore les regles")));
	TestTrue(TEXT("JOUEUR_1 accepte"), TalkText::CheckAnswer(P, ETalkLanguage::French, NpcTalkTestJson(P, [&P](int32 i) { return i == 1 ? FString(TEXT("C'est JOUEUR_1 qui a fait le trou.")) : NpcTalkTestGood(P, i); }), Lines, Why));
	TestTrue(TEXT("le vrai nom revient"), Lines.Num() > 1 && Lines[1].Contains(P.Facts[0].Subject.PlayerName) && !Lines[1].Contains(TEXT("JOUEUR_")));
	return true;
}

// ---------------- BLOQUANT : le joueur voit toujours une phrase ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcTalkWriterTest, "VoxelSim.Dialogue.AlwaysAPhrase", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNpcTalkWriterTest::RunTest(const FString& Parameters)
{
	const FTalkScene S = TalkSamples::Make(4);
	for (const EFakeModel Mode : { EFakeModel::Good, EFakeModel::TooSlow, EFakeModel::BrokenJson, EFakeModel::InventedName, EFakeModel::Killed })
	{
		const TSharedRef<FFakeTransport> Fake = MakeShared<FFakeTransport>();
		Fake->Mode = Mode;
		Fake->Scene = S;
		FModelWriter Writer(Fake, 30.0);
		// Comme dans le jeu : les phrases simples d'abord, le modele remplace ce qui n'est pas encore dit.
		TArray<FString> Shown;
		FSimpleWriter().RequestLines(S, ETalkLanguage::French, [&](const TArray<FString>& L, const FString&) { Shown = L; });
		int32 Calls = 0, FromModel = 0;
		Writer.RequestLines(S, ETalkLanguage::French, [&](const TArray<FString>& L, const FString&) { ++Calls; FromModel += L.Num() > 0 ? 1 : 0; if (L.Num() > 0) { Shown = L; } });
		const double T0 = FPlatformTime::Seconds();
		Writer.Tick(T0);
		Writer.Tick(T0 + 10.0);
		Writer.Tick(T0 + 60.0);
		TestEqual(TEXT("une reponse, une seule"), Calls, 1);
		TestEqual(TEXT("texte du modele seulement s'il est bon"), FromModel, Mode == EFakeModel::Good ? 1 : 0);
		const TCHAR* Reason = Mode == EFakeModel::Good ? TEXT("") : Mode == EFakeModel::TooSlow ? TEXT("delai") : Mode == EFakeModel::BrokenJson ? TEXT("JSON illisible") : Mode == EFakeModel::InventedName ? TEXT("nom invente") : TEXT("pas de reponse");
		TestTrue(FString::Printf(TEXT("la bonne raison (%s)"), *Writer.Stats().LastWhy), Mode == EFakeModel::Good ? Writer.Stats().LastWhy.IsEmpty() : Writer.Stats().LastWhy.StartsWith(Reason));
		TestEqual(TEXT("autant de phrases que de repliques"), Shown.Num(), S.Lines.Num());
		for (const FString& L : Shown) { TestFalse(TEXT("jamais vide"), L.IsEmpty()); }
		// Une reponse tres en retard ne change plus rien.
		for (TFunction<void(bool, const FString&)>& Late : Fake->Held) { Late(true, TEXT("{}")); }
		TestEqual(TEXT("le retard est ignore"), Calls, 1);
	}
	// La file : une en cours, huit en attente, la suivante est refusee tout de suite.
	const TSharedRef<FFakeTransport> Slow = MakeShared<FFakeTransport>();
	Slow->Mode = EFakeModel::TooSlow;
	FModelWriter Writer(Slow, 30.0);
	int32 Refused = 0;
	Writer.RequestLines(S, ETalkLanguage::French, [&](const TArray<FString>&, const FString&) { ++Refused; });
	Writer.Tick(FPlatformTime::Seconds());
	for (int32 i = 0; i < 9; ++i) { FTalkScene X = S; X.Serial = 50 + i; Writer.RequestLines(X, ETalkLanguage::French, [&](const TArray<FString>&, const FString&) { ++Refused; }); }
	TestEqual(TEXT("la neuvieme en attente est refusee"), Refused, 1);
	TestEqual(TEXT("une seule envoyee"), Slow->Sends, 1);
	Writer.Cancel(50);
	TestEqual(TEXT("annulee : sort de la file"), Writer.NumWaiting(), 8);
	return true;
}

// ---------------- BLOQUANT : qui n'entend pas ne recoit rien ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcTalkHearingTest, "VoxelSim.Dialogue.ServerOnlySendsToListeners", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNpcTalkHearingTest::RunTest(const FString& Parameters)
{
	using namespace TalkHearing;
	const FVector Mouth(0.0, 0.0, 155.0);
	int32 Traces = 0;
	auto Open = [&]() { ++Traces; return false; };
	auto Wall = [&]() { ++Traces; return true; };
	auto At = [](double Meters) { return FVector(Meters * 100.0, 0.0, 160.0); };
	TestTrue(TEXT("5 m, voix normale"), CanHear(Mouth, At(5.0), EVoice::Normal, Open));
	TestFalse(TEXT("5 m, derriere un mur"), CanHear(Mouth, At(5.0), EVoice::Normal, Wall));
	TestFalse(TEXT("5 m, voix basse"), CanHear(Mouth, At(5.0), EVoice::Low, Open));
	TestTrue(TEXT("2 m, voix basse"), CanHear(Mouth, At(2.0), EVoice::Low, Open));
	Traces = 0;
	TestFalse(TEXT("20 m : rien"), CanHear(Mouth, At(20.0), EVoice::Normal, Open));
	TestEqual(TEXT("20 m : meme pas un rayon"), Traces, 0);
	const FVector2D A(-75.0, 0.0), B(75.0, 0.0);
	TestTrue(TEXT("dans l'axe, 5 m : vu"), IsNoticed(A, B, FVector2D(500.0, 0.0)));
	TestTrue(TEXT("tout pres : vu"), IsNoticed(A, B, FVector2D(0.0, 150.0)));
	TestFalse(TEXT("sur le cote, 6 m : pas vu"), IsNoticed(A, B, FVector2D(0.0, 600.0)));
	TestFalse(TEXT("20 m : pas vu"), IsNoticed(A, B, FVector2D(2000.0, 0.0)));
	return true;
}

// ---------------- Les corps ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcTalkBodiesTest, "VoxelSim.Dialogue.Bodies", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNpcTalkBodiesTest::RunTest(const FString& Parameters)
{
	const double Scale = 24.0;
	FSimTalkView V;
	V.Meet = 1000000;
	V.Slot = 132;
	V.Lines = 5;
	V.SpokenByB = 0b01010;
	V.End = V.Meet + 5 * 132;
	V.Who[0].In = { FVector2D(-3000.0, 800.0), FVector2D(-800.0, 800.0), FVector2D(-800.0, 0.0), FVector2D(-75.0, 0.0) };
	V.Who[1].In = { FVector2D(75.0, -2500.0), FVector2D(75.0, 0.0) };
	V.Who[0].Out = { FVector2D(-75.0, 0.0), FVector2D(-75.0, 3000.0) };
	V.Who[1].Out = { FVector2D(75.0, 0.0), FVector2D(3000.0, 0.0) };
	double First, Last;
	TalkView::Window(V, Scale, First, Last);
	int32 Talking = 0;
	TalkView::FPose Before[2];
	bool bBefore[2] = { false, false };
	const double Step = 1.0 / 30.0;
	for (double T = First; T <= Last; T += Step * Scale)
	{
		TalkView::FPose Pose[2];
		bool bOn[2];
		for (int32 w = 0; w < 2; ++w)
		{
			bOn[w] = TalkView::PoseAt(V, w, T, Scale, Pose[w]);
			if (bOn[w] && bBefore[w])
			{
				if (FVector2D::Distance(Pose[w].Cm, Before[w].Cm) > TalkView::WalkCmS * Step * 1.05) { AddError(TEXT("un saut")); return false; }
				const double Turn = FMath::Abs(FMath::FindDeltaAngleDegrees((double)Before[w].Yaw, (double)Pose[w].Yaw));
				if (Pose[w].bTalking && Before[w].bTalking && Turn > TalkView::TurnDegS * Step * 1.05) { AddError(FString::Printf(TEXT("le corps tourne de %.1f degres en une image"), Turn)); return false; }
			}
			Before[w] = Pose[w];
			bBefore[w] = bOn[w];
		}
		if (TalkView::LineAt(V, T) == INDEX_NONE) { continue; }
		++Talking;
		if (!bOn[0] || !bOn[1] || FVector2D::Distance(Pose[0].Cm, Pose[1].Cm) > 400.0) { AddError(TEXT("ils se parlent a plus de 4 m")); return false; }
		if (Pose[0].bSpeaking == Pose[1].bSpeaking) { AddError(TEXT("un seul parle a la fois")); return false; }
	}
	TestTrue(TEXT("ils ont parle"), Talking > 700);
	TalkView::FPose P;
	TalkView::PoseAt(V, 0, (double)V.Meet + 200.0, Scale, P);
	TestTrue(TEXT("face a face"), FMath::Abs(P.Yaw) < 1.f);
	TArray<FVector2D> Path = { FVector2D(0.0, 0.0), FVector2D(1000.0, 0.0), FVector2D(1000.0, 1000.0) };
	TalkView::ClipPath(Path, 1500.0, true);
	TestTrue(TEXT("chemin coupe"), FMath::IsNearlyEqual(TalkView::PathLength(Path), 1500.0, 1.0) && Path.Last() == FVector2D(1000.0, 1000.0));
	return true;
}

// ---------------- Seul un modele du dossier LLM/models ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcTalkConfigTest, "VoxelSim.Dialogue.OnlyShippedModels", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNpcTalkConfigTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("petit modele : consigne sobre"), FLlmConfig::IsFreeStyle(FString(), 1280835840));
	TestTrue(TEXT("gros modele : consigne libre"), FLlmConfig::IsFreeStyle(FString(), 7381382048ll));
	TestTrue(TEXT("choix du joueur"), FLlmConfig::IsFreeStyle(TEXT("libre"), 1000) && !FLlmConfig::IsFreeStyle(TEXT("sobre"), 7381382048ll));
	FLlmConfig Gpu;
	Gpu.GpuLayers = 0;
	TestTrue(TEXT("processeur seul"), Gpu.Arguments(1).Contains(TEXT("--device none")));
	Gpu.Threads = 2;
	TestTrue(TEXT("au processeur : un seul coeur"), FPlatformMisc::NumberOfCoresIncludingHyperthreads() < 8 || Gpu.Arguments(1).Contains(TEXT("--cpu-strict 1 -C 0x")));
	Gpu.GpuLayers = -1;
	TestTrue(TEXT("la carte, en laissant sa part au jeu"), Gpu.Arguments(1).Contains(TEXT("-ngl auto --fit on --fit-target 2560")) && !Gpu.Arguments(1).Contains(TEXT("--device none")));
	TestTrue(TEXT("un nom simple"), FLlmConfig::IsSafeModelName(TEXT("Qwen3.5-2B-Q4_K_M.gguf")));
	for (const TCHAR* Bad : { TEXT(""), TEXT("..\\x.gguf"), TEXT("../x.gguf"), TEXT("C:\\x.gguf"), TEXT("sous/x.gguf"), TEXT("x.exe"), TEXT("-m.gguf"), TEXT("a b.gguf"), TEXT("x\" --host 0.0.0.0 .gguf"), TEXT("http://x/y.gguf") })
	{
		TestFalse(FString::Printf(TEXT("refuse : %s"), Bad), FLlmConfig::IsSafeModelName(Bad));
	}
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectIntermediateDir() / TEXT("LlmTest"));
	IFileManager::Get().DeleteDirectory(*Root, false, true);
	auto Write = [&](const TCHAR* Ini) { FFileHelper::SaveStringToFile(Ini, *(Root / TEXT("llm.ini"))); return FLlmConfig::Load(Root); };
	TestFalse(TEXT("dossier vide : desactive"), FLlmConfig::Load(Root).bEnabled);
	FFileHelper::SaveStringToFile(TEXT("x"), *(Root / TEXT("bin/llama-server.exe")));
	FFileHelper::SaveStringToFile(TEXT("x"), *(Root / TEXT("models/a.gguf")));
	FFileHelper::SaveStringToFile(TEXT("x"), *(Root / TEXT("models/b.gguf")));
	const FLlmConfig A = Write(TEXT("[LLM]\nEnabled=True\nModel=a.gguf\nThreads=3\n"));
	TestTrue(TEXT("a.gguf"), A.bEnabled && A.Model.EndsWith(TEXT("models/a.gguf")) && A.Threads == 3);
	TestTrue(TEXT("processeur seul"), A.Arguments(1234).Contains(TEXT("--host 127.0.0.1 --port 1234")) && A.Arguments(1234).Contains(TEXT("--device none")));
	const FLlmConfig B = Write(TEXT("[LLM]\nModel=b.gguf\n"));
	TestTrue(TEXT("changer de modele : une ligne"), B.bEnabled && B.Model.EndsWith(TEXT("b.gguf")) && B.Threads >= 1 && B.Threads <= 4);
	TestFalse(TEXT("modele absent"), Write(TEXT("[LLM]\nModel=c.gguf\n")).bEnabled);
	TestFalse(TEXT("sortir du dossier"), Write(TEXT("[LLM]\nModel=../bin/a.gguf\n")).bEnabled);
	TestFalse(TEXT("coupe par le joueur"), Write(TEXT("[LLM]\nEnabled=False\nModel=a.gguf\n")).bEnabled);
	IFileManager::Get().DeleteDirectory(*Root, false, true);
	return true;
}

#endif
