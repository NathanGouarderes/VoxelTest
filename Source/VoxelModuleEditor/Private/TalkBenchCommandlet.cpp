#include "TalkBenchCommandlet.h"
#include "Talk/DialogueWriter.h"
#include "Talk/LlamaServer.h"
#include "Talk/TalkSamples.h"
#include "Async/TaskGraphInterfaces.h"
#include "Containers/Ticker.h"
#include "HttpManager.h"
#include "HttpModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Policies/PrettyJsonPrintPolicy.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogTalkBench, Log, All);

int32 UTalkBenchCommandlet::Main(const FString& Params)
{
	FLlmConfig Config = FLlmConfig::Load(FLlmConfig::DefaultRoot());
	FString Model, Out;
	if (FParse::Value(*Params, TEXT("model="), Model))
	{
		Config.Model = FLlmConfig::DefaultRoot() / TEXT("models") / Model;
		Config.bFree = FLlmConfig::IsFreeStyle(FString(), IFileManager::Get().FileSize(*Config.Model));
		Config.bEnabled = FLlmConfig::IsSafeModelName(Model) && FPaths::FileExists(Config.Model) && FPaths::FileExists(Config.Exe);
		if (Config.bEnabled) { Config.Why.Reset(); }
	}
	FParse::Value(*Params, TEXT("threads="), Config.Threads);
	FParse::Value(*Params, TEXT("gpu="), Config.GpuLayers);
	if (!Config.bEnabled) { UE_LOG(LogTalkBench, Error, TEXT("BANC DIALOGUE | %s"), *Config.Why); return 1; }

	const TSharedRef<FLlamaServer> Server = MakeShared<FLlamaServer>(Config);
	FModelWriter Writer(Server, 120.0);
	// Un commandlet n'a pas de boucle de jeu : on fait avancer a la main ce que le moteur ferait.
	auto Pump = [&]()
	{
		FHttpModule::Get().GetHttpManager().Tick(0.01f);
		FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
		FTSTicker::GetCoreTicker().Tick(0.01f);
		Writer.Tick(FPlatformTime::Seconds());
		FPlatformProcess::Sleep(0.005f);
	};
	const double T0 = FPlatformTime::Seconds();
	while (!Server->IsReady() && Server->CanBecomeReady() && FPlatformTime::Seconds() - T0 < 200.0) { Pump(); }
	if (!Server->IsReady()) { UE_LOG(LogTalkBench, Error, TEXT("BANC DIALOGUE | %s"), *Server->Describe()); return 1; }

	FString Json;
	const TSharedRef<TJsonWriter<>> W = TJsonWriterFactory<>::Create(&Json);
	W->WriteObjectStart();
	W->WriteValue(TEXT("model"), FPaths::GetCleanFilename(Config.Model));
	W->WriteArrayStart(TEXT("scenes"));
	TArray<double> Times;
	int32 Good[2] = { 0, 0 };
	uint64 Memory = 0;
	for (int32 l = 0; l < 2; ++l) for (int32 i = 0; i < TalkSamples::Num; ++i)
	{
		const ETalkLanguage Language = l == 0 ? ETalkLanguage::French : ETalkLanguage::English;
		const FTalkScene Scene = TalkSamples::Make(i);
		bool bDone = false;
		TArray<FString> Lines;
		FString Why;
		const double Start = FPlatformTime::Seconds();
		Writer.RequestLines(Scene, Language, [&](const TArray<FString>& InLines, const FString& InWhy) { bDone = true; Lines = InLines; Why = InWhy; });
		while (!bDone) { Pump(); }
		const double Seconds = FPlatformTime::Seconds() - Start;
		Times.Add(Seconds);
		Good[l] += Lines.Num() > 0 ? 1 : 0;
		Memory = FMath::Max(Memory, Server->GetUsedMemory());
		UE_LOG(LogTalkBench, Display, TEXT("BANC DIALOGUE | %s %2d | %.1f s | %s"), l == 0 ? TEXT("fr") : TEXT("en"), i, Seconds, Why.IsEmpty() ? TEXT("ecrit") : *(FString(Lines.Num() > 0 ? TEXT("en partie : ") : TEXT("RIEN : ")) + Why));
		W->WriteObjectStart();
		W->WriteValue(TEXT("langue"), l == 0 ? TEXT("fr") : TEXT("en"));
		W->WriteValue(TEXT("scene"), i);
		W->WriteValue(TEXT("secondes"), Seconds);
		W->WriteValue(TEXT("echec"), Why);
		W->WriteArrayStart(TEXT("simple"));
		for (int32 k = 0; k < Scene.Lines.Num(); ++k) { W->WriteValue(TalkText::FirstName(Scene.Who[Scene.Lines[k].Who].Name) + TEXT(" : ") + TalkText::SimpleLine(Scene, k, Language)); }
		W->WriteArrayEnd();
		W->WriteValue(TEXT("brut"), Writer.Stats().LastContent);
		W->WriteArrayStart(TEXT("modele"));
		for (int32 k = 0; k < Lines.Num(); ++k) { W->WriteValue(TalkText::FirstName(Scene.Who[Scene.Lines[k].Who].Name) + TEXT(" : ") + (Lines[k].IsEmpty() ? TEXT("[phrase simple] ") + TalkText::SimpleLine(Scene, k, Language) : Lines[k])); }
		W->WriteArrayEnd();
		W->WriteObjectEnd();
	}
	W->WriteArrayEnd();
	Times.Sort();
	double Total = 0.0;
	for (const double T : Times) { Total += T; }
	W->WriteValue(TEXT("moyenne"), Total / Times.Num());
	W->WriteValue(TEXT("memoire_mo"), Memory / 1048576.0);
	W->WriteObjectEnd();
	W->Close();
	if (FParse::Value(*Params, TEXT("out="), Out)) { FFileHelper::SaveStringToFile(Json, *Out, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); }
	UE_LOG(LogTalkBench, Display, TEXT("BANC DIALOGUE | %s | charge en %.1f s, %.0f Mo | ecrits fr %d/20, en %d/20 | repliques gardees %d sur %d | moyenne %.1f s, mediane %.1f s, pire %.1f s"),
		*FPaths::GetCleanFilename(Config.Model), Server->GetStartSeconds(), Memory / 1048576.0, Good[0], Good[1], Writer.Stats().LinesKept, Writer.Stats().LinesAsked, Total / Times.Num(), Times[Times.Num() / 2], Times.Last());
	return 0;
}
