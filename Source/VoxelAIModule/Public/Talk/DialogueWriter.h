#pragma once

#include "CoreMinimal.h"
#include "Talk/TalkScene.h"

// =====================================================================
//  PNJ, phase 8D : qui ecrit les phrases.
//
//  FSimpleWriter      les phrases simples. Toujours la, repond tout de suite.
//  FModelWriter       un modele de langage : une file de 8 demandes, une a la fois, un controle, un delai. Il ne parle a personne
//                     directement : ITalkTransport envoie. FLlamaServer (Talk/LlamaServer.h) est le vrai ; les tests en ont un faux,
//                     lent, casse ou mort, et passent donc par le meme chemin que le jeu.
//
//  Regle : le joueur voit TOUJOURS une phrase. Un modele lent, absent ou faux ne change que la beaute du texte.
//  Thread principal seulement ; rien n'attend.
// =====================================================================

/** Lines vide : pas de texte du modele (Why dit pourquoi), on garde les phrases simples. Une ligne vide : celle-la seulement. */
using FOnTalkLines = TFunction<void(const TArray<FString>& Lines, const FString& Why)>;

class VOXELAIMODULE_API IDialogueWriter
{
public:
	virtual ~IDialogueWriter() = default;
	virtual void RequestLines(const FTalkScene& Scene, ETalkLanguage Language, FOnTalkLines OnLines) = 0;
	/** Plus personne n'ecoute : la demande sort de la file. OnLines n'est pas appele. */
	virtual void Cancel(uint32 Serial) {}
	virtual void Tick(double NowSeconds) {}
	/** Peut-on lui demander quelque chose en ce moment ? */
	virtual bool IsReady() const = 0;
	virtual FString Describe() const = 0;
};

class VOXELAIMODULE_API FSimpleWriter final : public IDialogueWriter
{
public:
	virtual void RequestLines(const FTalkScene& Scene, ETalkLanguage Language, FOnTalkLines OnLines) override;
	virtual bool IsReady() const override { return true; }
	virtual FString Describe() const override { return TEXT("phrases simples"); }
};

/** Envoie une requete et rend la reponse (le corps JSON complet). OnDone peut etre appele des fractions de seconde ou des minutes apres. */
class VOXELAIMODULE_API ITalkTransport
{
public:
	virtual ~ITalkTransport() = default;
	virtual bool IsReady() const = 0;
	virtual void Send(const FString& Body, double TimeoutSeconds, TFunction<void(bool bOk, const FString& Answer)> OnDone) = 0;
	virtual void Tick(double NowSeconds) {}
	virtual FString Describe() const = 0;
	/** Le nom du modele dans la requete. Vide : le serveur n'en a qu'un. */
	virtual FString ModelName() const { return FString(); }
	virtual bool WantsFreeStyle() const { return false; }
};

struct FTalkWriterStats
{
	int32  Asked = 0;
	int32  Written = 0;          // au moins une replique gardee
	int32  LinesAsked = 0;
	int32  LinesKept = 0;
	FString LastContent;         // la derniere reponse brute, pour le banc
	int32  Refused = 0;          // file pleine, ou pas pret
	int32  Rejected = 0;         // le controle a dit non
	int32  Lost = 0;             // delai depasse, serveur mort, reponse illisible
	int32  Cancelled = 0;
	double SecondsTotal = 0.0;   // des demandes ecrites
	double SecondsWorst = 0.0;
	FString LastWhy;
};

class VOXELAIMODULE_API FModelWriter final : public IDialogueWriter
{
public:
	static constexpr int32 MaxQueue = 8;           // [D]
	explicit FModelWriter(TSharedRef<ITalkTransport> InTransport, double InTimeoutSeconds = 60.0) : Transport(InTransport), TimeoutSeconds(InTimeoutSeconds) {}

	virtual void RequestLines(const FTalkScene& Scene, ETalkLanguage Language, FOnTalkLines OnLines) override;
	virtual void Cancel(uint32 Serial) override;
	virtual void Tick(double NowSeconds) override;
	virtual bool IsReady() const override { return Transport->IsReady(); }
	virtual FString Describe() const override;
	const FTalkWriterStats& Stats() const { return State->Stats; }
	int32 NumWaiting() const { return State->Queue.Num() + (State->bBusy ? 1 : 0); }
	/** Ce que le serveur a rendu -> le texte du modele. Public pour les tests et le banc. */
	static bool ReadContent(const FString& Answer, FString& OutContent);

private:
	struct FJob { FTalkScene Scene; ETalkLanguage Language = ETalkLanguage::French; FOnTalkLines OnLines; double Since = 0.0; };
	// Partage : une reponse peut arriver apres la mort de cet objet ; elle ne trouve alors plus rien, et c'est tout.
	struct FState
	{
		TArray<FJob> Queue;
		FJob   Current;
		bool   bBusy = false;
		bool   bCurrentCancelled = false;
		uint32 Ticket = 0;            // la demande en cours : une reponse d'un vieux ticket est ignoree
		FTalkWriterStats Stats;
	};
	TSharedRef<ITalkTransport> Transport;
	TSharedRef<FState> State = MakeShared<FState>();
	double TimeoutSeconds;

	static void Finish(FState& S, uint32 Ticket, bool bOk, const FString& Answer);
};
