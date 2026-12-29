#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"
#include "Talk/DialogueWriter.h"

// =====================================================================
//  PNJ, phase 8D : le programme llama-server livre avec le jeu (dossier LLM/), dans son propre processus.
//
//    LLM/bin/llama-server.exe     le programme. Le SEUL que ce code sait lancer.
//    LLM/models/*.gguf            les modeles. Rien d'autre n'est accepte.
//    LLM/llm.ini                  lequel, combien de fils, active ou non. Lu sur CETTE machine : un serveur de jeu n'y peut rien.
//
//  Il n'ecoute que sur 127.0.0.1, sur un port libre, avec une cle tiree au hasard a chaque lancement. S'il plante, le jeu
//  continue ; si le jeu plante, Windows l'arrete (Job Object). Deux arrets en dix minutes : on n'insiste plus.
// =====================================================================
struct VOXELAIMODULE_API FLlmConfig
{
	bool    bEnabled = false;
	FString Exe;                 // chemins complets, verifies
	FString Model;
	int32   Threads = 0;         // 0 dans le fichier : 2 au processeur, 4 avec la carte graphique
	int32   GpuLayers = 0;       // 0 : processeur seul, la carte reste au jeu ; -1 : la place libre de la carte (serveur)
	int32   GpuKeepMb = 2560;    // memoire de la carte laissee au jeu quand GpuLayers = -1
	int32   Context = 2048;
	bool    bFree = false;       // consigne libre : gros modele (Style=auto), ou Style=libre
	FString Why;                 // pourquoi c'est desactive

	/** Lit Root/llm.ini. Root : le dossier LLM. */
	static FLlmConfig Load(const FString& Root);
	static FString DefaultRoot();
	/** Un simple nom de fichier .gguf, sans chemin. */
	static bool IsSafeModelName(const FString& Name);
	/** auto : libre a partir de 4 Go. */
	static bool IsFreeStyle(const FString& Style, int64 ModelBytes);
	FString Arguments(int32 Port) const;
};

class VOXELAIMODULE_API FLlamaServer final : public ITalkTransport, public TSharedFromThis<FLlamaServer>
{
public:
	/** Un seul par processus, partage par tous ceux qui le demandent ; s'arrete avec le dernier. */
	static TSharedRef<FLlamaServer> Shared();
	explicit FLlamaServer(const FLlmConfig& InConfig);
	virtual ~FLlamaServer() override;

	virtual bool IsReady() const override { return Phase == EPhase::Ready; }
	virtual bool WantsFreeStyle() const override { return Config.bFree; }
	virtual void Send(const FString& Body, double TimeoutSeconds, TFunction<void(bool bOk, const FString& Answer)> OnDone) override;
	virtual void Tick(double NowSeconds) override;
	virtual FString Describe() const override;

	bool CanBecomeReady() const { return Phase != EPhase::Off; }
	/** VoxelAI.Llm.Off : jusqu'au prochain demarrage du jeu. */
	void TurnOff(const FString& Why);
	uint32 GetProcessId() const { return ProcessId; }
	const FLlmConfig& GetConfig() const { return Config; }
	uint64 GetUsedMemory() const;
	double GetStartSeconds() const { return ReadySeconds; }

private:
	enum class EPhase : uint8 { Off, Idle, Launching, Loading, Ready };
	struct FLaunch { FCriticalSection Lock; TAtomic<bool> bDone{ false }; bool bAbandoned = false; FProcHandle Handle; uint32 ProcessId = 0; void* Job = nullptr; int32 Port = 0; FString Key; };

	FLlmConfig Config;
	EPhase  Phase = EPhase::Off;
	FString Why;
	TSharedPtr<FLaunch, ESPMode::ThreadSafe> Launch;
	FProcHandle Handle;
	uint32  ProcessId = 0;
	void*   Job = nullptr;
	int32   Port = 0;
	FString Key;
	double  PhaseSince = 0.0;
	double  NextCheck = 0.0;
	double  ReadySeconds = 0.0;
	TArray<double> Stops;
	uint32  Generation = 0;               // une reponse d'un ancien processus ne compte pas
	bool    bHealthAsked = false;

	void Start(double Now);
	void Stop();
	void NoteStopped(double Now, const TCHAR* Reason);
	void AskHealth();
	static void CloseProcess(FProcHandle& Handle, void*& Job);
};
