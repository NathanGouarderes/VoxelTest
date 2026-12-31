#include "Talk/TalkScene.h"
#include "Sim/SimWorld.h"
#include "Sim/SimTalk.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimSocial.h"
#include "Sim/SimCalendar.h"

namespace
{
	// Noms prefixes "TalkScene" : uniques dans le build unity.
	bool TalkSceneObjectIsNpc(EFactType Type)
	{
		switch (Type)
		{
		case EFactType::Helped: case EFactType::RefusedHelp: case EFactType::FledFamily: case EFactType::TookLand:
		case EFactType::HeirQuarrel: case EFactType::DefiedFamily: case EFactType::Affair: case EFactType::UnrecognisedCouple:
		case EFactType::UnrecognisedChild: case EFactType::Birth: case EFactType::Marriage: case EFactType::Killed:
		case EFactType::Stole: case EFactType::Threatened: case EFactType::Sabotaged: case EFactType::Struck: case EFactType::SetFire:
		case EFactType::FalseWitness: case EFactType::PaidJudge: case EFactType::HelpsOutlaw:
		case EFactType::Owes: case EFactType::DoesNotPay: case EFactType::Usury: case EFactType::Cheated: case EFactType::DearSeller: return true;
		default: return false;      // une maison, une maladie, une cellule, ou rien
		}
	}

	bool TalkSceneName(const FSimWorld& World, uint32 Id, TFunctionRef<FString(uint32)> PlayerName, FTalkName& Out)
	{
		const FNpcRecord* R = World.FindNpc(FNpcId(Id));
		if (!R) { return false; }
		Out.Id = Id;
		Out.First = R->Identity.FirstNameIndex;
		Out.Family = R->Identity.FamilyNameIndex;
		Out.bFemale = R->Identity.Sex == ENpcSex::Female;
		Out.bPlayer = R->Identity.Kind != ENpcKind::Npc;
		if (Out.bPlayer) { Out.PlayerName = PlayerName(Id); }
		return true;
	}

	// L'ordre de TalkTextJobs (TalkText.cpp).
	uint8 TalkSceneJob(const FSimWorld& World, const FNpcRecord& R, int32 Age)
	{
		if (Age < 14) { return 8; }
		const int32 i = (int32)R.State.Job.Value - 1;
		if (!World.Jobs.IsValidIndex(i)) { return 0; }
		static const TCHAR* Names[] = { TEXT("Farmer"), TEXT("Smith"), TEXT("Innkeeper"), TEXT("Guard"), TEXT("Merchant"), TEXT("Miner"), TEXT("Woodcutter") };
		for (int32 n = 0; n < UE_ARRAY_COUNT(Names); ++n)
		{
			if (World.Jobs[i].Name == Names[n] || World.Jobs[i].CatalogJob == FName(Names[n])) { return (uint8)(n + 1); }
		}
		return 0;
	}

	bool TalkScenePerson(const FSimWorld& World, FNpcId Id, FNpcId Other, TFunctionRef<FString(uint32)> PlayerName, FTalkPerson& Out)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		if (!R || !TalkSceneName(World, Id.Value, PlayerName, Out.Name)) { return false; }
		const int32 Age = R->GetAgeYears(World.Now);
		Out.Age = (uint8)FMath::Clamp(Age, 0, 120);
		Out.Job = TalkSceneJob(World, *R, Age);
		const FSimMood Mood = GetMood(World, Id);
		if (Mood.Emotion != EEmotion::Count && Mood.Intensity > 0)
		{
			Out.Mood = (uint8)Mood.Emotion;
			Out.MoodCause = (uint8)Mood.Cause;
		}
		int32 Best = 39;            // en dessous de 40, rien de marque
		for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a)
		{
			const int32 V = PersonalityAt(World, *R, (EPersonalityAxis)a);
			if (FMath::Abs(V) > Best) { Best = FMath::Abs(V); Out.Trait = (int8)(V > 0 ? a + 1 : -(a + 1)); }
		}
		Out.Likes = (int8)FMath::Clamp(GetOpinion(World, Id, Other, World.Now), -100, 100);
		return true;
	}
}

bool FTalkScene::IsImportant() const
{
	for (const FTalkFact& F : Facts)
	{
		if (F.Subject.bPlayer || F.Object.bPlayer) { return true; }
		switch ((EFactType)F.Type)
		{
		case EFactType::Death: case EFactType::Marriage: case EFactType::Affair: case EFactType::HeirQuarrel:
		case EFactType::Sick: case EFactType::BroughtSickness: case EFactType::Killed:
		case EFactType::SetFire: case EFactType::JudgedGuilty: case EFactType::Outlaw: return true;
		default: break;
		}
	}
	return false;
}

bool TalkScene::NameOf(const FSimWorld& World, uint32 Id, TFunctionRef<FString(uint32)> PlayerName, FTalkName& Out) { return TalkSceneName(World, Id, PlayerName, Out); }

bool TalkScene::BuildSpeech(const FSimWorld& World, FNpcId Who, const FSimFact* Said, const TArray<FSimHeard>& Lines, int32 Audience, TFunctionRef<FString(uint32)> PlayerName, uint32 Serial, FTalkScene& Out)
{
	Out = FTalkScene();
	Out.Serial = Serial;
	const FSimDate Date = SimCalendar::ToDate(World.Now);
	Out.Season = (uint8)Date.Season;
	Out.Hour = (uint8)Date.Hour;
	Out.Audience = (uint16)FMath::Clamp(Audience, 0, 65535);
	if (Lines.Num() == 0 || Lines.Num() > MaxLines || !TalkScenePerson(World, Who, Who, PlayerName, Out.Who[0])) { return false; }
	Out.Who[0].Likes = 0;
	Out.Who[1] = Out.Who[0];
	Out.Who[1].Name = FTalkName();                               // il ne parle a personne en particulier
	Out.School = Lines[0].School.IsNone() ? FString() : Lines[0].School.ToString();
	for (const FSimHeard& L : Lines)
	{
		FTalkLine& T = Out.Lines.AddDefaulted_GetRef();
		Out.Speech.Add(Heard::SpeechKey(L));
		if (L.Kind != (uint8)EHeard::Fact) { continue; }
		FTalkFact F;
		if (!Said || !TalkSceneName(World, Said->Subject.Value, PlayerName, F.Subject)) { return false; }
		if (TalkSceneObjectIsNpc(Said->Type) && !TalkSceneName(World, Said->Object, PlayerName, F.Object)) { return false; }
		F.Type = (uint8)Said->Type;
		F.Degree = L.Degree;
		if (const FNpcRecord* Teller = World.FindNpc(Who)) { F.DaysAgo = (uint16)FMath::Clamp((int32)(World.Now / SimTime::Day) - FactDay(*Teller, *Said), 0, FTalkFact::NoDate - 1); }
		if (Said->Type == EFactType::Sick || Said->Type == EFactType::BroughtSickness) { F.Disease = (uint8)FMath::Clamp((int32)Said->Object - 1, 0, 255); }
		T.Topic = ETalkTopic::Fact;
		T.Fact = (int8)Out.Facts.Add(F);
	}
	return true;
}

void TalkScene::PlanLines(FTalkScene& Scene, bool bLand)
{
	Scene.Lines.Reset();
	auto Add = [&Scene](int32 Who, ETalkTopic Topic, int32 Fact = -1)
	{
		if (Scene.Lines.Num() >= MaxLines) { return; }
		FTalkLine& L = Scene.Lines.AddDefaulted_GetRef();
		L.Who = (uint8)Who;
		L.Topic = Topic;
		L.Fact = (int8)Fact;
	};
	const int32 NumFacts = FMath::Min(Scene.Facts.Num(), MaxLines - 1);
	if (NumFacts == 0)
	{
		Add(0, ETalkTopic::Greet);
		Add(1, ETalkTopic::Greet);
		Add(0, bLand ? ETalkTopic::Land : Scene.Who[0].Mood != 255 ? ETalkTopic::Mood : ETalkTopic::Small);
		if (Scene.Who[1].Mood != 255) { Add(1, ETalkTopic::Mood); }
		return;
	}
	// Celui qui va ecouter salue ; puis chaque nouvelle, et une reaction tant qu'il reste de la place.
	Add(1 - Scene.Facts[0].Speaker, ETalkTopic::Greet);
	int32 Reactions = MaxLines - 1 - NumFacts;
	for (int32 f = 0; f < NumFacts; ++f)
	{
		Add(Scene.Facts[f].Speaker, ETalkTopic::Fact, f);
		if (Reactions-- > 0) { Add(1 - Scene.Facts[f].Speaker, ETalkTopic::React, f); }
	}
	if (bLand) { Add(1 - Scene.Lines.Last().Who, ETalkTopic::Land); }
}

bool TalkScene::Build(const FSimWorld& World, const FSimScene& Source, TFunctionRef<FString(uint32)> PlayerName, FTalkScene& Out)
{
	Out = FTalkScene();
	Out.Serial = Source.Serial;
	const FSimDate Date = SimCalendar::ToDate(Source.Time);
	Out.Season = (uint8)Date.Season;
	Out.Hour = (uint8)Date.Hour;
	Out.bField = Source.Where.IsValid();
	if (!TalkScenePerson(World, Source.A, Source.B, PlayerName, Out.Who[0]) || !TalkScenePerson(World, Source.B, Source.A, PlayerName, Out.Who[1])) { return false; }
	const int32 Today = (int32)(Source.Time / SimTime::Day);
	for (const FSimSceneLine& L : Source.Lines)
	{
		if (Out.Facts.Num() >= MaxLines - 1) { break; }
		const EFactType Type = L.Fact.Type;
		const FNpcId Speaker = L.bFromA ? Source.A : Source.B;
		FTalkFact F;
		F.Type = (uint8)Type;
		F.Speaker = L.bFromA ? 0 : 1;
		F.bDenied = L.bDenied;
		F.DaysAgo = (uint16)FMath::Clamp(Today - L.Day, 0, FTalkFact::NoDate - 1);
		const bool bSeen = L.Fact.Source == Speaker || !L.Fact.Source.IsValid() || L.Fact.Subject == Speaker;
		F.Degree = bSeen ? 0 : L.Fact.Certainty() >= 600 ? 1 : 2;
		if (Type == EFactType::Sick || Type == EFactType::BroughtSickness) { F.Disease = (uint8)FMath::Clamp((int32)L.Fact.Object - 1, 0, 255); }
		// Quelqu'un dont le dossier n'existe plus : on n'en parle pas, plutot que d'inventer un nom.
		if (!TalkSceneName(World, L.Fact.Subject.Value, PlayerName, F.Subject)) { continue; }
		if (TalkSceneObjectIsNpc(Type) && !TalkSceneName(World, L.Fact.Object, PlayerName, F.Object)) { continue; }
		if (!bSeen) { TalkSceneName(World, L.Fact.Source.Value, PlayerName, F.Source); }
		Out.Facts.Add(MoveTemp(F));
	}
	PlanLines(Out, Source.bLand);
	return true;
}
