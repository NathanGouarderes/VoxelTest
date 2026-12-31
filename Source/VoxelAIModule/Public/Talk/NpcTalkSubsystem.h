#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sim/SimTalk.h"
#include "Sim/SimTalkView.h"
#include "Talk/TalkScene.h"
#include "NpcTalkSubsystem.generated.h"

class ANpcEarActor;
class APlayerController;
class FLlamaServer;
class FModelWriter;
class SNpcSpeech;
class UNpcLandSubsystem;

// Ce que ce joueur entend en ce moment, sur sa machine.
struct FSpokenLine
{
	uint32  Serial = 0;
	uint8   Line = 0;
	uint32  Npc = 0;
	FString Speaker;
	FString Text;
	double  Until = 0.0;
	bool    bLow = false;
};

namespace TalkHearing
{
	constexpr double NormalCm = 800.0;       // [D] voix normale
	constexpr double LowCm = 300.0;          // [D] voix basse

	enum class EVoice : uint8 { Normal, Low, Changed };   // Changed : il parle d'autre chose

	/** Ce joueur entend-il ? Distance puis obstacle. bWall n'est demande que s'il est assez pres. */
	VOXELAIMODULE_API bool CanHear(const FVector& Mouth, const FVector& Ear, EVoice Voice, TFunctionRef<bool()> Wall);
	/** Les deux qui parlent ont-ils remarque cet homme ? Devant l'un d'eux, ou tout pres. */
	VOXELAIMODULE_API bool IsNoticed(const FVector2D& A, const FVector2D& B, const FVector2D& Player);
}

/**
 * Les conversations que l'on voit et que l'on entend. PNJ, phase 8D.
 *
 * Serveur : prend les scenes que la simulation vient de decider (FSimWorld::Scenes), en choisit quelques-unes pres des
 * joueurs, prevoit ou les deux se retrouvent dans la rue, demande un texte au modele pendant qu'ils marchent, puis dit
 * chaque replique aux SEULS joueurs qui l'entendent.
 * Chaque machine : affiche ce que son joueur entend, au-dessus des tetes.
 *
 *   VoxelAI.TalkHere [a b]   deux habitants viennent se parler pres du joueur
 *   VoxelAI.Talks            les conversations en cours
 *   VoxelAI.Llm              etat du modele, temps moyen, echecs
 *   VoxelAI.Llm.Off          phrases simples jusqu'au prochain demarrage
 */
UCLASS()
class VOXELAIMODULE_API UNpcTalkSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UNpcTalkSubsystem* Get(const UWorld* World);
	static ETalkLanguage LocalLanguage();

	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ---- Chez le joueur ----
	void Hear(uint32 Serial, uint8 Line, uint32 Npc, const FString& Speaker, const FString& Text, float Seconds, bool bLow, bool bFinal);
	void WriteHere(const FTalkScene& Scene);
	const TArray<FSpokenLine>& GetSpoken() const { return Spoken; }

	// ---- Serveur ----
	bool TalkHere(FNpcId A, FNpcId B, FString& OutWhy);
	FString Describe() const;
	FString DescribeModel() const;
	void TurnModelOff();
	/** Ceux que l'on dessine en train de se parler : pour savoir qui est a cet endroit. */
	void ForEachView(TFunctionRef<void(const FSimTalkView&)> Do) const { for (const FLive& L : Live) { Do(L.View); } }
	// Phase 11E : les discours passent par le meme modele, la meme oreille et les memes murs.
	bool ListenerOf(const APlayerController& PC, ETalkLanguage& OutLanguage, FNpcId& OutNpc) const;
	FString PlayerNameOf(uint32 Npc) const { const FString* N = PlayerNames.Find(Npc); return N ? *N : FString(); }
	/** OnLines n'est pas appele si le modele est coupe, absent ou deborde : les phrases simples suffisent. */
	void WriteSpeech(const FTalkScene& Scene, ETalkLanguage Language, TFunction<void(const TArray<FString>& Lines, const FString& Why)> OnLines);
	bool IsWallBetween(const FVector& A, const FVector& B, const APlayerController* PC) const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FListener
	{
		TWeakObjectPtr<APlayerController> PC;
		TWeakObjectPtr<ANpcEarActor> Ear;
		FNpcId  Npc;                         // son dossier dans la simulation, s'il en a un
		FVector HeadCm = FVector::ZeroVector;
	};
	struct FLive
	{
		FSimTalkView View;
		FTalkScene   Scene;
		TArray<FSimSceneLine> Facts;         // les faits d'origine : « le dirait-il devant ce joueur ? »
		int32  Line = INDEX_NONE;            // la replique en cours
		TArray<TalkHearing::EVoice> Voices;  // decide une fois par replique, quand elle commence
		TSet<TWeakObjectPtr<ANpcEarActor>> Served;    // qui a deja recu la replique en cours
		TSet<TWeakObjectPtr<ANpcEarActor>> Given;     // qui a recu la scene, pour ecrire chez lui
		TMap<ETalkLanguage, TArray<FString>> Written;
		TSet<ETalkLanguage> Asked;
		bool   bForced = false;
		int32  MouthLine = INDEX_NONE;       // la replique pour laquelle MouthZ est calcule
		double MouthZ = 0.0;
		double FloorZ = -1.0e9;              // a l'interieur : le plancher (phase 9D)
	};

	// Une conversation dont le texte s'ecrit : les deux ne se mettent en route qu'une fois le texte pret.
	struct FWaiting { FSimScene Source; FLive Talk; double Since = 0.0; bool bDone = false; };

	TArray<FListener> Listeners;
	TArray<FWaiting> Waiting;
	TArray<FLive> Live;
	TArray<FSpokenLine> Spoken;
	TMap<uint32, TArray<FString>> WrittenHere;       // textes ecrits par le modele de CE joueur
	TSharedPtr<FLlamaServer> Server;
	TSharedPtr<FModelWriter> Writer;
	TSharedPtr<SNpcSpeech> Speech;
	TMap<uint32, FString> PlayerNames;
	double NextSlowTick = 0.0;
	uint32 ForcedSerial = 0;
	int32  Shown = 0, Skipped = 0, Sent = 0;
	double WorstMs = 0.0;

	void TickServer(UNpcLandSubsystem& Land, double GameSeconds, double Scale);
	void TickScreen(double NowReal);
	void RefreshListeners(UNpcLandSubsystem& Land);
	void TakeScenes(UNpcLandSubsystem& Land, double GameSeconds, double Scale);
	bool PlanTalk(UNpcLandSubsystem& Land, const FSimScene& Source, double GameSeconds, double Scale, bool bForced, FString& OutWhy, const FLive* Ready = nullptr);
	bool WriteFirst(UNpcLandSubsystem& Land, const FSimScene& Source, bool bForced);
	void PlanWaiting(UNpcLandSubsystem& Land, double GameSeconds, double Scale);
	void SpeakLine(UNpcLandSubsystem& Land, FLive& Talk, int32 Line, double GameSeconds, double Scale);
	void AskModel(FLive& Talk, const FVector2D& Spot);
	void PublishViews(UNpcLandSubsystem& Land);
	void EnsureModel();
	double NearestListenerCm(const FVector2D& Cm) const;
};
