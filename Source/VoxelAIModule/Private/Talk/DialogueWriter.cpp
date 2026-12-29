#include "Talk/DialogueWriter.h"
#include "VoxelAIModule.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformTime.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

void FSimpleWriter::RequestLines(const FTalkScene& Scene, ETalkLanguage Language, FOnTalkLines OnLines)
{
	TArray<FString> Lines;
	for (int32 i = 0; i < Scene.Lines.Num(); ++i) { Lines.Add(TalkText::SimpleLine(Scene, i, Language)); }
	OnLines(Lines, FString());
}

void FModelWriter::RequestLines(const FTalkScene& Scene, ETalkLanguage Language, FOnTalkLines OnLines)
{
	FState& S = *State;
	++S.Stats.Asked;
	if (!Transport->IsReady() || S.Queue.Num() >= MaxQueue)
	{
		++S.Stats.Refused;
		S.Stats.LastWhy = Transport->IsReady() ? TEXT("file pleine") : TEXT("modele pas pret");
		OnLines({}, S.Stats.LastWhy);
		return;
	}
	S.Queue.Add({ Scene, Language, MoveTemp(OnLines), FPlatformTime::Seconds() });
}

void FModelWriter::Cancel(uint32 Serial)
{
	FState& S = *State;
	S.Stats.Cancelled += S.Queue.RemoveAll([Serial](const FJob& J) { return J.Scene.Serial == Serial; });
	// Celle en cours finit chez le serveur, mais plus personne n'attend son texte.
	if (S.bBusy && S.Current.Scene.Serial == Serial && !S.bCurrentCancelled) { S.bCurrentCancelled = true; ++S.Stats.Cancelled; }
}

void FModelWriter::Tick(double NowSeconds)
{
	Transport->Tick(NowSeconds);
	const TSharedRef<FState> Keep = State;                 // OnLines pourrait detruire cet objet
	FState& S = *Keep;
	// Le filet : meme si le transport n'a jamais repondu, la file repart.
	if (S.bBusy && NowSeconds - S.Current.Since > TimeoutSeconds + 5.0) { Finish(S, S.Ticket, false, TEXT("delai depasse")); }
	if (S.bBusy || S.Queue.Num() == 0) { return; }
	if (!Transport->IsReady())
	{
		// Le serveur est mort avec des demandes en attente : chacune garde ses phrases simples.
		TArray<FJob> Dropped = MoveTemp(S.Queue);
		S.Queue.Reset();
		S.Stats.Lost += Dropped.Num();
		S.Stats.LastWhy = TEXT("modele arrete");
		for (FJob& J : Dropped) { J.OnLines({}, S.Stats.LastWhy); }
		return;
	}
	S.Current = MoveTemp(S.Queue[0]);
	S.Queue.RemoveAt(0);
	S.Current.Since = NowSeconds;
	S.bBusy = true;
	S.bCurrentCancelled = false;
	const uint32 Ticket = ++S.Ticket;
	const TWeakPtr<FState> Weak = State;
	Transport->Send(TalkText::BuildRequest(S.Current.Scene, S.Current.Language, Transport->ModelName(), Transport->WantsFreeStyle()), TimeoutSeconds, [Weak, Ticket](bool bOk, const FString& Answer)
	{
		if (const TSharedPtr<FState> Alive = Weak.Pin()) { Finish(*Alive, Ticket, bOk, Answer); }
	});
}

void FModelWriter::Finish(FState& S, uint32 Ticket, bool bOk, const FString& Answer)
{
	if (!S.bBusy || Ticket != S.Ticket) { return; }        // trop tard : on ne l'attend plus
	S.bBusy = false;
	const FJob Job = MoveTemp(S.Current);
	S.Current = FJob();
	if (S.bCurrentCancelled) { return; }
	const double Seconds = FPlatformTime::Seconds() - Job.Since;
	TArray<FString> Lines;
	FString Why, Content;
	if (!bOk) { Why = Answer.Left(120); ++S.Stats.Lost; }
	else if (!ReadContent(Answer, Content)) { Why = TEXT("reponse illisible"); ++S.Stats.Lost; }
	else
	{
		TalkText::CheckAnswer(Job.Scene, Job.Language, Content, Lines, Why);
		S.Stats.LastContent = Content;
		S.Stats.LinesAsked += Job.Scene.Lines.Num();
		for (const FString& L : Lines) { S.Stats.LinesKept += L.IsEmpty() ? 0 : 1; }
		if (Lines.Num() == 0) { ++S.Stats.Rejected; }
	}
	if (Lines.Num() > 0)
	{
		++S.Stats.Written;
		S.Stats.SecondsTotal += Seconds;
		S.Stats.SecondsWorst = FMath::Max(S.Stats.SecondsWorst, Seconds);
	}
	if (!Why.IsEmpty())
	{
		// La raison reste dans le journal de cette machine ; elle ne part jamais sur le reseau.
		S.Stats.LastWhy = Why;
		UE_LOG(LogVoxelAI, Log, TEXT("DIALOGUE | conversation %u : %s (%s)"), Job.Scene.Serial, Lines.Num() > 0 ? TEXT("une partie en phrases simples") : TEXT("phrases simples"), *Why);
	}
	Job.OnLines(Lines, Why);
}

bool FModelWriter::ReadContent(const FString& Answer, FString& OutContent)
{
	TSharedPtr<FJsonObject> Root;
	const TArray<TSharedPtr<FJsonValue>>* Choices = nullptr;
	const TSharedPtr<FJsonObject>* First = nullptr;
	const TSharedPtr<FJsonObject>* Message = nullptr;
	return FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Answer), Root) && Root.IsValid()
		&& Root->TryGetArrayField(TEXT("choices"), Choices) && Choices->Num() > 0 && (*Choices)[0].IsValid() && (*Choices)[0]->TryGetObject(First)
		&& (*First)->TryGetObjectField(TEXT("message"), Message) && (*Message)->TryGetStringField(TEXT("content"), OutContent);
}

FString FModelWriter::Describe() const
{
	const FTalkWriterStats& T = State->Stats;
	return FString::Printf(TEXT("%s\ndemandes %d : ecrites %d, refusees par le controle %d, perdues %d, sans place %d, annulees %d ; en attente %d\nrepliques gardees %d sur %d ; temps moyen %.1f s, pire %.1f s ; echecs %.0f %%%s"),
		*Transport->Describe(), T.Asked, T.Written, T.Rejected, T.Lost, T.Refused, T.Cancelled, NumWaiting(),
		T.LinesKept, T.LinesAsked, T.Written > 0 ? T.SecondsTotal / T.Written : 0.0, T.SecondsWorst,
		T.Written + T.Rejected + T.Lost > 0 ? 100.0 * (T.Rejected + T.Lost) / (T.Written + T.Rejected + T.Lost) : 0.0,
		T.LastWhy.IsEmpty() ? TEXT("") : *(TEXT(" ; dernier echec : ") + T.LastWhy));
}
