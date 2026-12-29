#include "Talk/LlamaServer.h"
#include "VoxelAIModule.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "IPAddress.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "Tasks/Task.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include <psapi.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	// Noms prefixes "Llama" : uniques dans le build unity.
	constexpr double LlamaLoadLimitSeconds = 180.0;      // un disque lent peut mettre du temps a lire 3 Go
	constexpr double LlamaStopWindowSeconds = 600.0;     // [D] deux arrets en dix minutes : on n'insiste plus

	int32 LlamaFreePort()
	{
		ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		if (!Sockets) { return 0; }
		FSocket* Socket = Sockets->CreateSocket(NAME_Stream, TEXT("LlmPort"), FName(TEXT("IPv4")));
		if (!Socket) { return 0; }
		const TSharedRef<FInternetAddr> Address = Sockets->CreateInternetAddr(FName(TEXT("IPv4")));
		bool bValid = false;
		Address->SetIp(TEXT("127.0.0.1"), bValid);
		Address->SetPort(0);
		const int32 Port = bValid && Socket->Bind(*Address) ? Socket->GetPortNo() : 0;
		Socket->Close();
		Sockets->DestroySocket(Socket);
		return Port;
	}
}

// =====================================================================
//  llm.ini
// =====================================================================
FString FLlmConfig::DefaultRoot() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("LLM")); }

bool FLlmConfig::IsSafeModelName(const FString& Name)
{
	if (Name.IsEmpty() || Name.Len() > 128 || !Name.EndsWith(TEXT(".gguf")) || Name.StartsWith(TEXT(".")) || Name.StartsWith(TEXT("-"))) { return false; }
	for (const TCHAR C : Name)
	{
		if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) || (C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('.') || C == TEXT('-') || C == TEXT('_'))) { return false; }
	}
	return !Name.Contains(TEXT(".."));
}

FLlmConfig FLlmConfig::Load(const FString& Root)
{
	FLlmConfig C;
	FConfigFile File;
	File.Read(Root / TEXT("llm.ini"));
	FString Model;
	bool bWanted = true;
	int32 Threads = 0;
	File.GetBool(TEXT("LLM"), TEXT("Enabled"), bWanted);
	File.GetString(TEXT("LLM"), TEXT("Model"), Model);
	File.GetInt(TEXT("LLM"), TEXT("Threads"), Threads);
	File.GetInt(TEXT("LLM"), TEXT("GpuLayers"), C.GpuLayers);
	File.GetInt(TEXT("LLM"), TEXT("GpuKeepMb"), C.GpuKeepMb);
	C.GpuKeepMb = FMath::Clamp(C.GpuKeepMb, 512, 65536);
	File.GetInt(TEXT("LLM"), TEXT("Context"), C.Context);
	Model.TrimStartAndEndInline();
	C.GpuLayers = FMath::Clamp(C.GpuLayers, -1, 999);
	C.Threads = FMath::Clamp(Threads > 0 ? Threads : C.GpuLayers == 0 ? 2 : 4, 1, 64);
	C.Context = FMath::Clamp(C.Context, 1024, 16384);
	C.Exe = Root / TEXT("bin") / (PLATFORM_WINDOWS ? TEXT("llama-server.exe") : TEXT("llama-server"));
	C.Model = Root / TEXT("models") / Model;
	if (!bWanted) { C.Why = TEXT("desactive dans LLM/llm.ini"); }
	else if (!IsSafeModelName(Model)) { C.Why = TEXT("LLM/llm.ini : Model doit etre le nom d'un fichier .gguf du dossier LLM/models, sans chemin"); }
	else if (!FPaths::FileExists(C.Exe)) { C.Why = TEXT("LLM/bin/llama-server absent"); }
	else if (!FPaths::FileExists(C.Model)) { C.Why = FString::Printf(TEXT("LLM/models/%s absent"), *Model); }
	FString Style;
	File.GetString(TEXT("LLM"), TEXT("Style"), Style);
	C.bFree = IsFreeStyle(Style, IFileManager::Get().FileSize(*C.Model));
	C.bEnabled = C.Why.IsEmpty();
	return C;
}

bool FLlmConfig::IsFreeStyle(const FString& Style, int64 ModelBytes)
{
	if (Style.Equals(TEXT("libre"), ESearchCase::IgnoreCase)) { return true; }
	if (Style.Equals(TEXT("sobre"), ESearchCase::IgnoreCase)) { return false; }
	return ModelBytes >= 4000000000ll;       // mesure : a 1,3 Go, la consigne libre fait delirer ; a 7,4 Go, elle donne les meilleurs textes
}

FString FLlmConfig::Arguments(int32 Port) const
{
	// --load-mode none et --cache-ram 0 : sans eux, le programme garde le fichier ET sa copie rangee, le double de memoire.
	// Ni page web, ni telechargement, ni journal ; une seule conversation a la fois ; priorite basse : le jeu passe d'abord.
	// -1 : le programme regarde la memoire LIBRE de la carte (le jeu a deja pris la sienne), y laisse GpuKeepMb, et ne prend que des couches
	// qui tiennent dans le reste. Pas de carte, ou carte pleine : processeur.
	const FString Gpu = GpuLayers < 0 ? FString::Printf(TEXT("auto --fit on --fit-target %d --fit-ctx %d"), GpuKeepMb, Context) : FString::Printf(TEXT("%d%s"), GpuLayers, GpuLayers > 0 ? TEXT("") : TEXT(" --device none"));
	// Au processeur, il ecrit a cote du jeu : deux fils enfermes sur le dernier coeur, et qui dorment entre deux calculs. Mesure en jeu, images de
	// 29 ms : quatre fils libres 55 ms, deux fils libres 38, deux fils sur un seul coeur 35.
	FString Extra;
	const int32 Logical = FPlatformMisc::NumberOfCoresIncludingHyperthreads();
	if (GpuLayers == 0 && Threads <= 2 && Logical >= 8 && Logical <= 64)
	{
		Extra = FString::Printf(TEXT(" --poll 0 --cpu-strict 1 -C 0x%llX -Cb 0x%llX"), 3ull << (Logical - 2), 3ull << (Logical - 2));
	}
	return FString::Printf(TEXT("-m \"%s\" --host 127.0.0.1 --port %d -t %d -np 1 -c %d -ngl %s --load-mode none --cache-ram 0 --offline --no-ui --no-slots --reasoning off --prio -1 --log-disable%s"),
		*Model, Port, Threads, Context, *Gpu, *Extra);
}

// =====================================================================
//  Le processus
// =====================================================================
TSharedRef<FLlamaServer> FLlamaServer::Shared()
{
	static TWeakPtr<FLlamaServer> Weak;
	if (const TSharedPtr<FLlamaServer> Alive = Weak.Pin()) { return Alive.ToSharedRef(); }
	const TSharedRef<FLlamaServer> Server = MakeShared<FLlamaServer>(FLlmConfig::Load(FLlmConfig::DefaultRoot()));
	Weak = Server;
	return Server;
}

FLlamaServer::FLlamaServer(const FLlmConfig& InConfig) : Config(InConfig), Phase(InConfig.bEnabled ? EPhase::Idle : EPhase::Off), Why(InConfig.Why)
{
	UE_LOG(LogVoxelAI, Display, TEXT("DIALOGUE | %s"), *Describe());
}

FLlamaServer::~FLlamaServer() { Stop(); }

void FLlamaServer::Start(double Now)
{
	Phase = EPhase::Launching;
	PhaseSince = Now;
	++Generation;
	bHealthAsked = false;
	Launch = MakeShared<FLaunch, ESPMode::ThreadSafe>();
	const TSharedPtr<FLaunch, ESPMode::ThreadSafe> L = Launch;
	const FLlmConfig C = Config;
	// Creer un processus peut prendre des dizaines de millisecondes (antivirus) : jamais sur le thread principal.
	UE::Tasks::Launch(UE_SOURCE_LOCATION, [L, C]()
	{
		L->Port = LlamaFreePort();
		// Deux GUID aleatoires. La cle passe par l'environnement : une ligne de commande se lit depuis n'importe quel programme.
		L->Key = FGuid::NewGuid().ToString(EGuidFormats::Digits) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
		if (L->Port > 0)
		{
			static FCriticalSection EnvironmentLock;
			FScopeLock Lock(&EnvironmentLock);
			FPlatformMisc::SetEnvironmentVar(TEXT("LLAMA_API_KEY"), *L->Key);
			L->Handle = FPlatformProcess::CreateProc(*C.Exe, *C.Arguments(L->Port), false, true, true, &L->ProcessId, -1, *FPaths::GetPath(C.Exe), nullptr);
			FPlatformMisc::SetEnvironmentVar(TEXT("LLAMA_API_KEY"), TEXT(""));
		}
#if PLATFORM_WINDOWS
		if (L->Handle.IsValid())
		{
			// Le jeu garde la seule poignee de ce groupe : quand il disparait, meme tue d'un coup, Windows arrete le modele.
			if (HANDLE Group = ::CreateJobObjectW(nullptr, nullptr))
			{
				JOBOBJECT_EXTENDED_LIMIT_INFORMATION Info = {};
				Info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
				if (::SetInformationJobObject(Group, JobObjectExtendedLimitInformation, &Info, sizeof(Info)) && ::AssignProcessToJobObject(Group, (HANDLE)L->Handle.Get())) { L->Job = Group; }
				else { ::CloseHandle(Group); }
			}
		}
#endif
		// Plus personne n'attend (le jeu se ferme) : on ne laisse rien derriere soi.
		FScopeLock Lock(&L->Lock);
		if (L->bAbandoned) { CloseProcess(L->Handle, L->Job); }
		L->bDone = true;
	});
}

void FLlamaServer::CloseProcess(FProcHandle& InHandle, void*& InJob)
{
	if (InHandle.IsValid())
	{
		if (FPlatformProcess::IsProcRunning(InHandle)) { FPlatformProcess::TerminateProc(InHandle, false); }
		FPlatformProcess::CloseProc(InHandle);
	}
	InHandle.Reset();
#if PLATFORM_WINDOWS
	if (InJob) { ::CloseHandle((HANDLE)InJob); }
#endif
	InJob = nullptr;
}

void FLlamaServer::Stop()
{
	++Generation;
	if (Launch.IsValid())
	{
		// Sous le verrou, un seul des deux ferme : la tache si elle n'a pas fini, nous sinon.
		FScopeLock Lock(&Launch->Lock);
		Launch->bAbandoned = true;
		if (Launch->bDone) { CloseProcess(Launch->Handle, Launch->Job); }
	}
	Launch.Reset();
	CloseProcess(Handle, Job);
	ProcessId = 0;
	Key.Reset();
}

void FLlamaServer::TurnOff(const FString& InWhy)
{
	Stop();
	Phase = EPhase::Off;
	Why = InWhy;
}

void FLlamaServer::NoteStopped(double Now, const TCHAR* Reason)
{
	Stop();
	Stops.RemoveAll([Now](double T) { return Now - T > LlamaStopWindowSeconds; });
	Stops.Add(Now);
	if (Stops.Num() >= 2) { Phase = EPhase::Off; Why = FString::Printf(TEXT("%s ; deux arrets en dix minutes, desactive jusqu'au prochain demarrage"), Reason); }
	else { Phase = EPhase::Idle; Why = Reason; }
	UE_LOG(LogVoxelAI, Warning, TEXT("DIALOGUE | %s : phrases simples en attendant"), *Why);
}

void FLlamaServer::Tick(double Now)
{
	switch (Phase)
	{
	case EPhase::Off: return;
	case EPhase::Idle: Start(Now); return;
	case EPhase::Launching:
		if (!Launch->bDone) { return; }
		Handle = Launch->Handle;
		Job = Launch->Job;
		ProcessId = Launch->ProcessId;
		Port = Launch->Port;
		Key = Launch->Key;
		Launch.Reset();
		if (!Handle.IsValid()) { NoteStopped(Now, TEXT("llama-server ne demarre pas")); return; }
		Phase = EPhase::Loading;
		NextCheck = Now + 0.5;
		return;
	default: break;
	}
	if (Now < NextCheck) { return; }
	NextCheck = Now + (Phase == EPhase::Loading ? 0.5 : 2.0);
	if (!FPlatformProcess::IsProcRunning(Handle)) { NoteStopped(Now, TEXT("llama-server s'est arrete")); return; }
	if (Phase == EPhase::Loading)
	{
		if (Now - PhaseSince > LlamaLoadLimitSeconds) { NoteStopped(Now, TEXT("le modele ne se charge pas")); return; }
		AskHealth();
	}
}

void FLlamaServer::AskHealth()
{
	if (bHealthAsked) { return; }
	bHealthAsked = true;
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(FString::Printf(TEXT("http://127.0.0.1:%d/health"), Port));
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(5.f);
	const TWeakPtr<FLlamaServer> Weak = AsShared();
	const uint32 Mine = Generation;
	Request->OnProcessRequestComplete().BindLambda([Weak, Mine](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
	{
		const TSharedPtr<FLlamaServer> Me = Weak.Pin();
		if (!Me || Me->Generation != Mine) { return; }
		Me->bHealthAsked = false;
		// 503 : il charge encore le modele. 200 : pret.
		if (bOk && Response.IsValid() && Response->GetResponseCode() == 200 && Me->Phase == EPhase::Loading)
		{
			Me->Phase = EPhase::Ready;
			Me->ReadySeconds = FPlatformTime::Seconds() - Me->PhaseSince;
			Me->Why.Reset();
			UE_LOG(LogVoxelAI, Display, TEXT("DIALOGUE | %s"), *Me->Describe());
		}
	});
	Request->ProcessRequest();
}

void FLlamaServer::Send(const FString& Body, double TimeoutSeconds, TFunction<void(bool bOk, const FString& Answer)> OnDone)
{
	if (!IsReady()) { OnDone(false, TEXT("modele pas pret")); return; }
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(FString::Printf(TEXT("http://127.0.0.1:%d/v1/chat/completions"), Port));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json; charset=utf-8"));
	Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Key);
	Request->SetContentAsString(Body);
	Request->SetTimeout((float)TimeoutSeconds);
	Request->SetActivityTimeout((float)TimeoutSeconds);     // sans cela, le moteur coupe au bout de 30 s sans octet
	Request->OnProcessRequestComplete().BindLambda([OnDone = MoveTemp(OnDone)](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
	{
		if (!bOk || !Response.IsValid()) { OnDone(false, TEXT("pas de reponse du modele")); return; }
		if (Response->GetResponseCode() != 200) { OnDone(false, FString::Printf(TEXT("le modele repond %d"), Response->GetResponseCode())); return; }
		OnDone(true, Response->GetContentAsString());
	});
	Request->ProcessRequest();
}

uint64 FLlamaServer::GetUsedMemory() const
{
#if PLATFORM_WINDOWS
	PROCESS_MEMORY_COUNTERS_EX Counters = {};
	FProcHandle H = Handle;
	if (H.IsValid() && ::GetProcessMemoryInfo((HANDLE)H.Get(), (PROCESS_MEMORY_COUNTERS*)&Counters, sizeof(Counters))) { return Counters.WorkingSetSize; }
#endif
	return 0;
}

FString FLlamaServer::Describe() const
{
	const TCHAR* Name = Phase == EPhase::Off ? TEXT("arrete") : Phase == EPhase::Idle ? TEXT("en attente") : Phase == EPhase::Launching ? TEXT("se lance") : Phase == EPhase::Loading ? TEXT("charge le modele") : TEXT("pret");
	return FString::Printf(TEXT("modele : %s (%s, %d fils, %s)%s%s"), Name, *FPaths::GetCleanFilename(Config.Model), Config.Threads, *(Config.GpuLayers < 0 ? FString(TEXT("carte graphique si elle a la place")) : FString::Printf(TEXT("%d couches sur la carte graphique"), Config.GpuLayers)),
		Phase == EPhase::Ready ? *FString::Printf(TEXT(", charge en %.1f s, %.0f Mo"), ReadySeconds, GetUsedMemory() / 1048576.0) : TEXT(""),
		Why.IsEmpty() ? TEXT("") : *(TEXT(" ; ") + Why));
}
