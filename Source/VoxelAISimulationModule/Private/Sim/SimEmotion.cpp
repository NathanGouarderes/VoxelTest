#include "Sim/SimEmotion.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Sim/SimUtility.h"
#include "Sim/SimCalendar.h"
#include "Algo/BinarySearch.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimEmotion, Log, All);

// =====================================================================
//  Outils prives. Noms prefixes "Emo" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 EmoOne = 1000;
	constexpr int32 EmoDayMinutes = 24 * 60;
	constexpr int32 EmoSeasonDays = 91;

	int32 EmoNowMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }
	int32 EmoToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	bool  EmoOn(const FSimWorld& World) { return World.Emotion.bEnabled && World.bDailyLifeEnabled; }
	int32 EmoWeight(int32 Axis) { return SimUtility::PersonalityWeight((int8)FMath::Clamp(Axis, -100, 100)); }

	FIntPoint EmoLocationMeters(const FSimWorld& World, FLocationId Id)
	{
		const FSimLocation* L = FindLocation(World, Id);
		return L ? FIntPoint(L->PositionMeters.X, L->PositionMeters.Y) : FIntPoint::ZeroValue;
	}

	int64 EmoDistSq(FIntPoint A, FIntPoint B)
	{
		const int64 DX = (int64)A.X - B.X, DY = (int64)A.Y - B.Y;
		return DX * DX + DY * DY;
	}

	int32 EmoISqrt(int64 N)
	{
		if (N <= 0) { return 0; }
		int64 X = (int64)FMath::Sqrt((double)N);                 // approche, puis corrige en entier : meme resultat partout
		while (X * X > N) { --X; }
		while ((X + 1) * (X + 1) <= N) { ++X; }
		return (int32)FMath::Min<int64>(X, MAX_int32);
	}

	FNpcId EmoId(uint32 Value) { FNpcId Id; Id.Value = Value; return Id; }

	// ---------- Les dossiers ----------
	int32 EmoMoodIndex(const FSimWorld& World, FNpcId Id)
	{
		const int32* Index = World.MoodByNpc.Find(Id.Value);
		return Index && World.Moods.IsValidIndex(*Index) && World.Moods[*Index].Npc == Id ? *Index : INDEX_NONE;
	}

	// La position d'un habitant dans Population quand on tient sa fiche (une decision la lit en place). INDEX_NONE : une copie.
	int32 EmoPopIndex(const FSimWorld& World, const FNpcRecord& R)
	{
		const UPTRINT Base = (UPTRINT)World.Population.GetData();
		const UPTRINT At = (UPTRINT)&R;
		if (At < Base || At >= Base + (UPTRINT)World.Population.Num() * sizeof(FNpcRecord)) { return INDEX_NONE; }
		const int32 i = (int32)((At - Base) / sizeof(FNpcRecord));
		return World.Population[i].Identity.Id == R.Identity.Id ? i : INDEX_NONE;
	}

	// Les index paralleles : couvrent le debut de Population au moment du calcul. Au-dela (un ne apres), la recherche normale.
	void EmoRebuildMoodIndex(FSimWorld& World)
	{
		World.MoodOfIndex.Init(INDEX_NONE, World.Population.Num());
		for (int32 i = 0; i < World.Moods.Num(); ++i)
		{
			if (const int32* P = World.IndexById.Find(World.Moods[i].Npc.Value)) { if (World.MoodOfIndex.IsValidIndex(*P)) { World.MoodOfIndex[*P] = i; } }
		}
	}

	void EmoRebuildMarksIndex(FSimWorld& World)
	{
		World.MarksOfIndex.Init(INDEX_NONE, World.Population.Num());
		for (int32 i = 0; i < World.LifeMarks.Num(); ++i)
		{
			if (const int32* P = World.IndexById.Find(World.LifeMarks[i].Npc.Value)) { if (World.MarksOfIndex.IsValidIndex(*P)) { World.MarksOfIndex[*P] = i; } }
		}
	}

	int32 EmoMoodIndexOf(const FSimWorld& World, const FNpcRecord& R)
	{
		const int32 p = EmoPopIndex(World, R);
		return p != INDEX_NONE && World.MoodOfIndex.IsValidIndex(p) ? World.MoodOfIndex[p] : EmoMoodIndex(World, R.Identity.Id);
	}

	bool EmoMarksLess(const FSimLifeMarks& A, const FSimLifeMarks& B) { return A.Npc.Value < B.Npc.Value; }

	int32 EmoMarksSearch(const FSimWorld& World, FNpcId Id)
	{
		FSimLifeMarks Key;
		Key.Npc = Id;
		const int32 i = Algo::LowerBound(World.LifeMarks, Key, &EmoMarksLess);
		return World.LifeMarks.IsValidIndex(i) && World.LifeMarks[i].Npc == Id ? i : INDEX_NONE;
	}

	int32 EmoMarksIndex(const FSimWorld& World, FNpcId Id)
	{
		if (World.LifeMarks.Num() == 0) { return INDEX_NONE; }
		const int32* P = World.IndexById.Find(Id.Value);
		return P && World.MarksOfIndex.IsValidIndex(*P) ? World.MarksOfIndex[*P] : EmoMarksSearch(World, Id);
	}

	int32 EmoMarksIndexOf(const FSimWorld& World, const FNpcRecord& R)
	{
		if (World.LifeMarks.Num() == 0) { return INDEX_NONE; }
		const int32 p = EmoPopIndex(World, R);
		return p != INDEX_NONE && World.MarksOfIndex.IsValidIndex(p) ? World.MarksOfIndex[p] : EmoMarksSearch(World, R.Identity.Id);
	}

	FSimLifeMarks& EmoMarksOf(FSimWorld& World, FNpcId Id)
	{
		FSimLifeMarks Key;
		Key.Npc = Id;
		const int32 i = Algo::LowerBound(World.LifeMarks, Key, &EmoMarksLess);
		if (World.LifeMarks.IsValidIndex(i) && World.LifeMarks[i].Npc == Id) { return World.LifeMarks[i]; }
		World.LifeMarks.Insert(Key, i);
		EmoRebuildMarksIndex(World);                           // les suivantes ont glisse d'une place (rare : une premiere marque)
		return World.LifeMarks[i];
	}

	bool EmoPhobiaLess(const FSimPhobia& A, const FSimPhobia& B)
	{
		return A.Npc.Value != B.Npc.Value ? A.Npc.Value < B.Npc.Value : A.Kind < B.Kind;
	}

	// Les phobies d'une personne : [First, Last[ dans World.Phobias (triees).
	void EmoPhobiaRange(const FSimWorld& World, FNpcId Id, int32& First, int32& Last)
	{
		FSimPhobia Key;
		Key.Npc = Id;
		Key.Kind = 0;
		First = Algo::LowerBound(World.Phobias, Key, &EmoPhobiaLess);
		Last = First;
		while (World.Phobias.IsValidIndex(Last) && World.Phobias[Last].Npc == Id) { ++Last; }
	}

	// ---------- La famille ----------
	// Parents, conjoint, enfants, freres et soeurs, beaux-parents, gendres et brus. Quelques Find dans les index, jamais de parcours.
	void EmoKin(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<32>>& Out)
	{
		auto AddChildrenOf = [&World, &Out](FNpcId Parent)
		{
			if (!Parent.IsValid()) { return; }
			if (const TArray<uint32>* Children = World.ChildrenByParent.Find(Parent.Value))
			{
				for (const uint32 C : *Children) { Out.AddUnique(EmoId(C)); }
			}
		};
		if (R.Identity.Father.IsValid()) { Out.AddUnique(R.Identity.Father); }
		if (R.Identity.Mother.IsValid()) { Out.AddUnique(R.Identity.Mother); }
		AddChildrenOf(R.Identity.Father);                     // freres et soeurs (et lui-meme, retire plus bas)
		AddChildrenOf(R.Identity.Mother);
		const int32 Direct = Out.Num();
		AddChildrenOf(R.Identity.Id);
		if (R.State.Spouse.IsValid())
		{
			Out.AddUnique(R.State.Spouse);
			if (const FNpcRecord* S = World.FindNpc(R.State.Spouse))
			{
				if (S->Identity.Father.IsValid()) { Out.AddUnique(S->Identity.Father); }
				if (S->Identity.Mother.IsValid()) { Out.AddUnique(S->Identity.Mother); }
			}
		}
		// Les conjoints de ses enfants (gendres, brus), qui vivent souvent sous le meme toit.
		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value))
		{
			for (const uint32 C : *Children)
			{
				const FNpcRecord* Child = World.FindNpc(EmoId(C));
				if (Child && Child->State.Spouse.IsValid()) { Out.AddUnique(Child->State.Spouse); }
			}
		}
		(void)Direct;
		Out.Remove(R.Identity.Id);
	}

	// Ceux de sa famille qui vivent sous le meme toit, vivants et simules, par Id croissant (ordre fixe).
	void EmoHousemates(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<32>>& Out)
	{
		TArray<FNpcId, TInlineAllocator<32>> Kin;
		EmoKin(World, R, Kin);
		for (const FNpcId K : Kin)
		{
			const FNpcRecord* O = World.FindNpc(K);
			if (O && IsSimulatedNpc(*O) && O->State.Home.IsValid() && O->State.Home == R.State.Home) { Out.AddUnique(K); }
		}
		Out.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
	}

	// Une maison de sa famille ailleurs que chez lui : celui qu'il aime le plus, puis le plus petit Id.
	FLocationId EmoKinHomeElsewhere(const FSimWorld& World, const FNpcRecord& R)
	{
		TArray<FNpcId, TInlineAllocator<32>> Kin;
		EmoKin(World, R, Kin);
		FLocationId Best;
		int32 BestOpinion = MIN_int32;
		uint32 BestId = MAX_uint32;
		for (const FNpcId K : Kin)
		{
			const FNpcRecord* O = World.FindNpc(K);
			if (!O || !IsBelievedNpc(World, *O) || !O->State.Home.IsValid() || O->State.Home == R.State.Home) { continue; }
			const FSimLocation* L = FindLocation(World, O->State.Home);
			if (!L || L->Kind != ELocationKind::House || L->Id.Value > MAX_uint16) { continue; }
			const int32 Opinion = GetOpinion(World, R.Identity.Id, K, World.Now);
			if (Opinion > BestOpinion || (Opinion == BestOpinion && K.Value < BestId))
			{
				Best = O->State.Home;
				BestOpinion = Opinion;
				BestId = K.Value;
			}
		}
		return Best;
	}

	bool EmoIsDeathCause(EFeelingCause C)
	{
		return C == EFeelingCause::DeathOfChild || C == EFeelingCause::DeathOfSpouse || C == EFeelingCause::DeathOfParent
			|| C == EFeelingCause::DeathOfSibling || C == EFeelingCause::DeathOfHousemate;
	}

	// ---------- Les durees ----------
	int32 EmoDurationDays(const FSimWorld& World, const FNpcRecord& R, EEmotion Type, EFeelingCause Cause, int32 Peak)
	{
		const FEmotionRules& E = World.Emotion;
		switch (Cause)
		{
		case EFeelingCause::DeathOfChild:
		case EFeelingCause::DeathOfSpouse:    return GriefDays(World, R);
		case EFeelingCause::DeathOfParent:    return GriefDays(World, R) * E.GriefParentPerMille / EmoOne;
		case EFeelingCause::DeathOfSibling:   return GriefDays(World, R) * E.GriefSiblingPerMille / EmoOne;
		case EFeelingCause::DeathOfHousemate: return GriefDays(World, R) * E.GriefHousematePerMille / EmoOne;
		case EFeelingCause::StarvedAtHome:    return E.StarvedFearDays;
		case EFeelingCause::Danger:           return E.DangerMinDays + (E.DangerMaxDays - E.DangerMinDays) * FMath::Clamp(Peak, 0, EmoOne) / EmoOne;
		case EFeelingCause::DangerPassed:     return E.ReliefDays;
		case EFeelingCause::Birth:            return Type == EEmotion::Affection ? E.BirthAffectionDays : E.BirthJoyDays;
		case EFeelingCause::Marriage:         return Type == EEmotion::Affection ? E.MarriageAffectionDays : E.MarriageJoyDays;
		case EFeelingCause::GoodHarvest:      return Type == EEmotion::Pride ? E.GoodHarvestPrideDays : Type == EEmotion::Hope ? E.HarvestHopeDays : E.GoodHarvestJoyDays;
		case EFeelingCause::BadHarvest:       return E.BadHarvestGriefDays;
		case EFeelingCause::LandGained:       return E.LandHopeDays;
		case EFeelingCause::LandRefused:      return E.LandAngerDays;
		case EFeelingCause::Cleared:          return E.ClearedPrideDays;
		case EFeelingCause::HungryWake:       return E.HungryAngerDays;
		case EFeelingCause::Alms:             return E.AlmsShameDays;
		case EFeelingCause::HelpReceived:     return E.GratitudeDays;
		case EFeelingCause::Lonely:           return E.LonelyDays;
		case EFeelingCause::Widowed:          return E.WidowDays;
		case EFeelingCause::SeedsEaten:
		case EFeelingCause::FledFamily:
		case EFeelingCause::RefusedHelp:      return E.GuiltDays;
		case EFeelingCause::Quarrel:          return E.QuarrelAngerDays;
		case EFeelingCause::LoveLost:         return World.Couple.LoveLostDays;
		case EFeelingCause::Separated:        return World.Couple.SeparationGriefDays;
		case EFeelingCause::Play:             return 1;
		case EFeelingCause::DreamRefused:     return World.Family.PassionGriefDays;
		case EFeelingCause::Talk:             return World.Talk.PassEmotionDays;
		case EFeelingCause::Betrayed:         return World.Talk.JealousyDays;
		case EFeelingCause::Despised:         return World.Talk.ContemptDays;
		case EFeelingCause::Envied:           return World.Conflict.EnvyDays;
		case EFeelingCause::Threatened:       return World.Conflict.ThreatFearDays;
		case EFeelingCause::Wronged:          return World.Conflict.ThreatFearDays;
		case EFeelingCause::HouseBurnt:       return World.Conflict.Fire.MinDays;
		case EFeelingCause::TookLife:         return World.Conflict.Plot.GuiltDays;
		case EFeelingCause::Lacking:          return 30;
		case EFeelingCause::Sin:              return 15;
		case EFeelingCause::Prayed:           return 4;
		case EFeelingCause::Feast:            return 6;
		case EFeelingCause::Emptied:          return 40;
		case EFeelingCause::MasterFell:       return 60;
		case EFeelingCause::Buried:           return 60;
		case EFeelingCause::HomeLost:         return 60;
		case EFeelingCause::Contagion:
			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
			switch (Type)
			{
			case EEmotion::Grief: return GriefDays(World, R) * E.GriefHousematePerMille / EmoOne;
			case EEmotion::Fear:  return E.DangerMinDays + (E.DangerMaxDays - E.DangerMinDays) / 3;
			case EEmotion::Anger: return E.QuarrelAngerDays;
			default:              return E.GoodHarvestJoyDays;
			}
		default:                              return E.CommandDays;
		}
	}

	int32 EmoIntensity(const FSimWorld& World, const FNpcRecord& R, const FSimFeeling& F, int32 NowMinute)
	{
		if (F.Peak == 0) { return 0; }
		const int64 D = FMath::Max<int64>(1, (int64)EmoDurationDays(World, R, F.Type, F.Cause, F.Peak) * EmoDayMinutes);
		const int64 T = FMath::Max<int64>(0, (int64)NowMinute - F.StampMinute);
		if (T >= D) { return 0; }
		return (int32)((int64)F.Peak * (D - T) * (D - T) / (D * D));      // 1000 x 172 800^2 = 3e13 : tient dans un int64
	}

	// Les intensites actuelles de ses quinze emotions (la plus forte case de chaque type).
	void EmoLevels(const FSimWorld& World, const FNpcRecord& R, int32 (&Out)[(int32)EEmotion::Count])
	{
		for (int32& V : Out) { V = 0; }
		const int32 i = EmoMoodIndexOf(World, R);
		if (i == INDEX_NONE) { return; }
		const int32 Now = EmoNowMinute(World);
		for (const FSimFeeling& F : World.Moods[i].Slots)
		{
			if (F.Peak == 0 || (int32)F.Type >= (int32)EEmotion::Count) { continue; }
			Out[(int32)F.Type] = FMath::Max(Out[(int32)F.Type], EmoIntensity(World, R, F, Now));
		}
	}

	// ---------- Les effets sur les options (section 6.1), en pour mille a pleine intensite ----------
	enum class EEmoColumn : uint8 { Work, Help, Tavern, Visit, Mourn, Home, Sleep, None, Count };
	constexpr int16 EmoEffect[(int32)EEmotion::Count][(int32)EEmoColumn::Sleep + 1] =
	{
		//             atelier  aider  taverne visite cimet. chez soi sommeil
		/* Joy */        {   50,   100,   200,   100,     0,     0,     0 },
		/* Pride */      {  150,     0,    50,     0,     0,     0,     0 },
		/* Gratitude */  {    0,   350,     0,   100,     0,     0,     0 },
		/* Affection */  {    0,     0,  -150,   300,     0,     0,     0 },
		/* Relief */     {    0,     0,   100,     0,     0,     0,   100 },
		/* Hope */       {  100,     0,     0,     0,     0,     0,     0 },
		/* Grief */      { -500,  -400,  -300,   300,   300,   300,     0 },
		/* Fear */       { -150,  -250,  -300,  -200,     0,   400,     0 },
		/* Anger */      { -100,  -400,   350,  -200,     0,     0,     0 },
		/* Shame */      {  100,  -200,  -500,  -400,     0,   200,     0 },
		/* Guilt */      {  100,   400,  -200,     0,     0,     0,     0 },
		/* Loneliness */ {    0,   100,   250,   500,     0,     0,     0 },
		/* Envy */       {    0,     0,     0,     0,     0,     0,     0 },
		/* Jealousy */   { -200,  -200,   200,  -200,     0,   200,     0 },
		/* Contempt */   {    0,     0,     0,     0,     0,     0,     0 },   // ne touche que la personne meprisee : ContemptPerMille
	};

	EEmoColumn EmoColumnOf(EActivityOption O)
	{
		switch (O)
		{
		case EActivityOption::Craft:
		case EActivityOption::Field: return EEmoColumn::Work;
		case EActivityOption::Help:  return EEmoColumn::Help;
		case EActivityOption::Relax: return EEmoColumn::Tavern;
		case EActivityOption::Visit: return EEmoColumn::Visit;
		case EActivityOption::Mourn: return EEmoColumn::Mourn;
		case EActivityOption::Idle:  return EEmoColumn::Home;
		case EActivityOption::Sleep: return EEmoColumn::Sleep;
		default:                     return EEmoColumn::None;     // manger, cuisiner, porter, fuir, rupture : jamais freines
		}
	}

	// ---------- Les ruptures ----------
	struct FEmoForm
	{
		EBreakdownKind Kind = EBreakdownKind::None;
		int32 Score = 0;
		EPersonalityAxis Trait = EPersonalityAxis::Courage;
		int32 TraitWeight = EmoOne;
		EEmotion Emotion = EEmotion::Count;
		int32 EmotionPart = 0;
		FNpcId Partner;                       // la dispute : avec qui
	};

	// Un adulte de sa famille au meme endroit que lui, arrive : avec qui se disputer.
	FNpcId EmoQuarrelPartner(const FSimWorld& World, const FNpcRecord& R)
	{
		TArray<FNpcId, TInlineAllocator<32>> Kin;
		EmoKin(World, R, Kin);
		Kin.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
		for (const FNpcId K : Kin)
		{
			const FNpcRecord* O = World.FindNpc(K);
			if (!O || !IsSimulatedNpc(*O) || O->GetAgeYears(World.Now) < 16) { continue; }
			if (O->State.CurrentLocation == R.State.CurrentLocation && World.Now >= O->State.Activity.Arrive) { return K; }
		}
		return FNpcId();
	}

	bool EmoCanBinge(const FSimWorld& World, const FNpcRecord& R)
	{
		if (!World.RelaxLocation.IsValid() || !World.DrinkGood.IsValid()) { return false; }
		const FSimLocation* Tavern = FindLocation(World, World.RelaxLocation);
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		if (!Tavern || !Home || SimStock::Count(*Tavern, World.DrinkGood) <= 0) { return false; }
		const int64 Price = World.Eco.IsReady() ? HallPrice(World, World.DrinkGood, SimStock::Count(*Tavern, World.DrinkGood)) : 0;
		return Home->Money >= Price;
	}

	// Les quatre formes, notees (section 8.2). Seules les possibles sont gardees, de la meilleure a la pire ; a egalite, l'ordre de l'enum.
	void EmoScoreForms(const FSimWorld& World, const FNpcRecord& R, TArray<FEmoForm, TInlineAllocator<4>>& Out)
	{
		int32 L[(int32)EEmotion::Count];
		EmoLevels(World, R, L);
		const int32 Anger = L[(int32)EEmotion::Anger], Grief = L[(int32)EEmotion::Grief], Fear = L[(int32)EEmotion::Fear], Shame = L[(int32)EEmotion::Shame];
		auto Add = [&Out](EBreakdownKind Kind, EPersonalityAxis Trait, int32 W, int32 Base, EEmotion E1, int32 P1, EEmotion E2, int32 P2)
		{
			FEmoForm F;
			F.Kind = Kind;
			F.Trait = Trait;
			F.TraitWeight = W;
			F.Score = (int32)((int64)W * (Base + P1 + P2) / EmoOne);
			F.Emotion = P2 > P1 ? E2 : E1;
			F.EmotionPart = FMath::Max(P1, P2);
			if (F.EmotionPart == 0) { F.Emotion = EEmotion::Count; }
			Out.Add(F);
		};
		const FNpcId Partner = EmoQuarrelPartner(World, R);
		if (Partner.IsValid())
		{
			Add(EBreakdownKind::Quarrel, EPersonalityAxis::Aggressiveness, EmoWeight(PersonalityAt(World, R, EPersonalityAxis::Aggressiveness)), 300, EEmotion::Anger, Anger, EEmotion::Count, 0);
			Out.Last().Partner = Partner;
		}
		if (EmoCanBinge(World, R))
		{
			Add(EBreakdownKind::Binge, EPersonalityAxis::Discipline, EmoWeight(-PersonalityAt(World, R, EPersonalityAxis::Discipline)), 300, EEmotion::Grief, Grief / 2, EEmotion::Anger, Anger / 2);
		}
		if (R.GetAgeYears(World.Now) >= World.Emotion.RunAwayMinAge)
		{
			Add(EBreakdownKind::RunAway, EPersonalityAxis::Courage, EmoWeight(-PersonalityAt(World, R, EPersonalityAxis::Courage)), 300, EEmotion::Fear, Fear / 2, EEmotion::Shame, Shame / 2);
		}
		Add(EBreakdownKind::Collapse, EPersonalityAxis::Ambition, EmoWeight(-PersonalityAt(World, R, EPersonalityAxis::Ambition)), 400, EEmotion::Grief, Grief / 2, EEmotion::Count, 0);
		Out.StableSort([](const FEmoForm& A, const FEmoForm& B) { return A.Score > B.Score; });   // stable : l'ordre de l'enum departage
	}

	// Demarre l'activite d'une rupture. bInterrupt : il faisait autre chose (sinon son activite vient de finir).
	void EmoBegin(FSimWorld& World, FNpcId Id, const FSimActivityChoice& Choice, bool bInterrupt)
	{
		if (bInterrupt) { InterruptActivity(World, Id); }
		BeginChosenActivity(World, Id, Choice);
	}

	bool EmoStartForm(FSimWorld& World, FNpcId Id, const FEmoForm& Form, const FEmoForm* Second, bool bInterrupt)
	{
		const FEmotionRules& E = World.Emotion;
		FNpcRecord* R = World.FindNpc(Id);
		if (!R || !IsSimulatedNpc(*R)) { return false; }
		const int32 Now = EmoNowMinute(World);
		const int32 Today = EmoToday(World);

		{
			FSimLifeMarks& M = EmoMarksOf(World, Id);
			M.Breakdowns = (uint8)FMath::Min(255, M.Breakdowns + 1);
			M.LastBreakdownDay = Today;
			M.BreakdownKind = (uint8)Form.Kind;
			M.HostLocation = 0;
			M.BreakdownUntilMinute = Now + 1;              // provisoire : chaque forme pose sa vraie fin plus bas
		}
		FSimBreakdownReason& Why = World.BreakdownLog.AddDefaulted_GetRef();
		Why.Npc = Id;
		Why.Day = Today;
		Why.Kind = (uint8)Form.Kind;
		Why.Second = Second ? (uint8)Second->Kind : 0;
		Why.Trait = (uint8)Form.Trait;
		Why.Emotion = (uint8)Form.Emotion;
		Why.Score = (int16)FMath::Clamp(Form.Score, -32000, 32000);
		Why.SecondScore = (int16)(Second ? FMath::Clamp(Second->Score, -32000, 32000) : 0);
		Why.TraitWeight = (int16)Form.TraitWeight;
		Why.EmotionPart = (int16)FMath::Clamp(Form.EmotionPart, -32000, 32000);

		FSimActivityChoice Choice;
		int32 Until = Now;
		switch (Form.Kind)
		{
		case EBreakdownKind::Quarrel:
		{
			// Une heure de cris ; parfois des coups (phase 9), jamais entre conjoints.
			const FNpcId Other = Form.Partner;
			AddOpinion(World, Id, Other, EOpinionReason::Quarrel, E.QuarrelOpinion, (FSimTime)E.QuarrelOpinionDays * SimTime::Day);
			AddOpinion(World, Other, Id, EOpinionReason::Quarrel, E.QuarrelOpinion, (FSimTime)E.QuarrelOpinionDays * SimTime::Day);
			Choice.Type = ENpcActivity::Quarrel;
			Choice.Location = R->State.CurrentLocation;
			Choice.DurationMinutes = E.QuarrelMinutes;
			EmoBegin(World, Id, Choice, bInterrupt);
			Until = Now + E.QuarrelMinutes;
			QuarrelMayTurnToBlows(World, Id, Other);
			AddFeeling(World, Other, EEmotion::Anger, E.QuarrelAnger, EFeelingCause::Quarrel, Id.Value);   // peut faire craquer l'autre : le delai borne la chaine
			break;
		}
		case EBreakdownKind::Binge:
		{
			Choice.Type = ENpcActivity::Binge;
			Choice.Location = World.RelaxLocation;
			Choice.DurationMinutes = E.BingeMinutes;
			EmoBegin(World, Id, Choice, bInterrupt);
			const FNpcRecord* Rb = World.FindNpc(Id);
			Until = (int32)(Rb->State.Activity.End / 60) + E.BingeAfterMinutes;   // la beuverie, puis une demi-journee a mi-rendement
			break;
		}
		case EBreakdownKind::RunAway:
		{
			const FSimLifeMarks* M = FindLifeMarks(World, Id);
			const bool bSecond = M && M->Breakdowns > 1 && World.BreakdownLog.ContainsByPredicate([Id, &World](const FSimBreakdownReason& B)
				{ return B.Npc == Id && B.Kind == (uint8)EBreakdownKind::RunAway && &B != &World.BreakdownLog.Last(); });
			const FLocationId Host = EmoKinHomeElsewhere(World, *R);
			if (bSecond && E.bAllowPermanentLeave && Host.IsValid() && LeaveVillage(World, Id, Host))
			{
				// Depart definitif : il vit desormais chez les siens. La rupture est finie, il recommence ailleurs.
				Until = Now;
				Choice.Type = ENpcActivity::Idle;
				Choice.Location = Host;
				Choice.DurationMinutes = World.DailyLife.IdleMinutes;
				EmoBegin(World, Id, Choice, bInterrupt);
				break;
			}
			const int32 Fear = EmotionLevel(World, *World.FindNpc(Id), EEmotion::Fear);
			const int32 Days = E.RunAwayMinDays + (E.RunAwayMaxDays - E.RunAwayMinDays) * FMath::Clamp(Fear, 0, EmoOne) / EmoOne;
			Until = Now + Days * EmoDayMinutes;
			EmoMarksOf(World, Id).HostLocation = (uint16)Host.Value;
			Choice.Type = ENpcActivity::RunAway;
			Choice.Location = Host.IsValid() ? Host : (World.Cemetery.IsValid() ? World.Cemetery : World.FindNpc(Id)->State.Home);
			Choice.DurationMinutes = 2 * 60;
			EmoBegin(World, Id, Choice, bInterrupt);
			break;
		}
		case EBreakdownKind::Collapse:
		default:
		{
			Choice.Type = ENpcActivity::Collapse;
			Choice.Location = R->State.Home;
			Choice.DurationMinutes = 2 * 60;
			EmoBegin(World, Id, Choice, bInterrupt);
			Until = Now + E.CollapseMinutes;
			break;
		}
		}
		EmoMarksOf(World, Id).BreakdownUntilMinute = FMath::Max(Until, Now + 1);
		return true;
	}

	// La rupture est finie : le stress retombe, la discipline s'use un peu, l'hote compte ce qu'il a donne.
	void EmoCloseBreakdown(FSimWorld& World, FNpcId Id)
	{
		const int32 i = EmoMarksIndex(World, Id);
		if (i == INDEX_NONE || World.LifeMarks[i].BreakdownUntilMinute == 0 || EmoNowMinute(World) < World.LifeMarks[i].BreakdownUntilMinute) { return; }
		const FEmotionRules& E = World.Emotion;
		FSimLifeMarks M = World.LifeMarks[i];
		World.LifeMarks[i].BreakdownUntilMinute = 0;
		World.LifeMarks[i].HostLocation = 0;
		if (FNpcRecord* R = World.FindNpc(Id))
		{
			R->Needs[(int32)ENeed::Stress].SetValue(E.BreakdownAfterStress, World.Now);
		}
		DriftPersonality(World, Id, EPersonalityAxis::Discipline, E.BreakdownDiscipline);
		if (M.BreakdownKind == (uint8)EBreakdownKind::RunAway && M.HostLocation != 0)
		{
			FLocationId Host;
			Host.Value = M.HostLocation;
			// Ce n'est pas souvent : un passage sur la population pour trouver le chef de la maison hote suffit.
			const FNpcId HostHead = HouseholdHead(World, Host);
			const int32 Days = FMath::Max(0, (EmoNowMinute(World) - (M.LastBreakdownDay * EmoDayMinutes)) / EmoDayMinutes);
			AddFeeling(World, Id, EEmotion::Gratitude, E.GratitudeForce, EFeelingCause::HelpReceived, HostHead.Value);
			AddService(World, Id, HostHead, EServiceKind::Hosting, 10 + 10 * Days);   // phase 8 : il s'en souviendra
			if (HostHead.IsValid() && Days > 2)
			{
				AddOpinion(World, HostHead, Id, EOpinionReason::Hosting, E.RunAwayHostOpinionPerDay * (Days - 2), SimTime::Year);
			}
		}
	}

	bool EmoCheckBreakdown(FSimWorld& World, FNpcId Id, bool bInterrupt)
	{
		const FEmotionRules& E = World.Emotion;
		if (!EmoOn(World)) { return false; }
		const FNpcRecord* R = World.FindNpc(Id);
		if (!R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) < E.BreakdownMinAge) { return false; }
		if (R->State.Activity.Type == ENpcActivity::Flee) { return false; }     // le danger d'abord
		if (R->Needs[(int32)ENeed::Stress].ValueAt(World.Now) < E.BreakdownStress) { return false; }
		if (DarkEmotionSum(World, *R) < E.BreakdownDarkSum) { return false; }
		if (const FSimLifeMarks* M = FindLifeMarks(World, Id))
		{
			if (M->BreakdownUntilMinute != 0) { return false; }
			if (M->Breakdowns > 0 && EmoToday(World) - M->LastBreakdownDay < E.BreakdownGapDays) { return false; }
		}
		TArray<FEmoForm, TInlineAllocator<4>> Forms;
		EmoScoreForms(World, *R, Forms);
		if (Forms.Num() == 0) { return false; }
		return EmoStartForm(World, Id, Forms[0], Forms.Num() > 1 ? &Forms[1] : nullptr, bInterrupt);
	}

	// Les adultes d'une maison, en un passage sur la population (evenements rares : crue, recolte, foyer aide).
	void EmoAdultsOf(const FSimWorld& World, FLocationId Home, TArray<FNpcId, TInlineAllocator<16>>& Out)
	{
		for (const FNpcRecord& R : World.Population)
		{
			if (IsSimulatedNpc(R) && R.State.Home == Home && R.GetAgeYears(World.Now) >= 14) { Out.Add(R.Identity.Id); }
		}
	}

	// Les valeurs de naissance : tirage autour de 50, puis 70 % la moyenne des parents.
	uint32 EmoPackValues(const int32 (&V)[(int32)ESimValue::Count])
	{
		uint32 P = 0;
		for (int32 v = 0; v < (int32)ESimValue::Count; ++v) { P |= (uint32)FMath::Clamp(V[v], 0, 100) << (8 * v); }
		return P;
	}
	int32 EmoUnpack(uint32 P, ESimValue V) { return (int32)((P >> (8 * (int32)V)) & 0xFF); }

	uint32 EmoComputeValues(const FSimWorld& World, const FNpcRecord& R, TFunctionRef<bool(FNpcId, uint32&)> ParentValues)
	{
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Values), R.Identity.Id.Value));
		int32 Draw[(int32)ESimValue::Count];
		for (int32& D : Draw) { D = (int32)((Rng.RangeInt(0, 100) + Rng.RangeInt(0, 100)) / 2); }   // en cloche autour de 50
		uint32 PF = 0, PM = 0;
		const bool bF = R.Identity.Father.IsValid() && ParentValues(R.Identity.Father, PF);
		const bool bM = R.Identity.Mother.IsValid() && ParentValues(R.Identity.Mother, PM);
		int32 Out[(int32)ESimValue::Count];
		for (int32 v = 0; v < (int32)ESimValue::Count; ++v)
		{
			if (!bF && !bM) { Out[v] = Draw[v]; continue; }
			const int32 Avg = bF && bM ? (EmoUnpack(PF, (ESimValue)v) + EmoUnpack(PM, (ESimValue)v)) / 2 : EmoUnpack(bF ? PF : PM, (ESimValue)v);
			Out[v] = Avg * World.Emotion.InheritPerMille / EmoOne + Draw[v] * (EmoOne - World.Emotion.InheritPerMille) / EmoOne;
		}
		return EmoPackValues(Out);
	}


	uint32 EmoBirthValues(const FSimWorld& World, const FNpcRecord& R)
	{
		// Population ne fait que grandir : le cache couvre toujours un debut du tableau, et un parent est plus ancien que son enfant.
		const int32* Index = World.IndexById.Find(R.Identity.Id.Value);
		if (Index && World.BirthValues.IsValidIndex(*Index)) { return World.BirthValues[*Index]; }
		return EmoComputeValues(World, R, [&World](FNpcId P, uint32& Out)
		{
			const FNpcRecord* PR = World.FindNpc(P);
			if (!PR) { return false; }
			Out = EmoBirthValues(World, *PR);
			return true;
		});
	}

	void EmoMarkCemeteryCell(FSimWorld& World)
	{
		const FSimLocation* C = FindLocation(World, World.Cemetery);
		if (!C) { return; }
		const FIntPoint Cell = SimLand::CellOfMeters(C->PositionMeters.X, C->PositionMeters.Y);
		MarkLandCells(World, Cell.X, Cell.Y, 1, 1, ELandUse::Building);    // plus jamais une parcelle ici
	}
}

// =====================================================================
//  Lire
// =====================================================================
int32 FeelingIntensity(const FSimWorld& World, const FNpcRecord& Record, const FSimFeeling& Feeling, FSimTime Now)
{
	return EmoIntensity(World, Record, Feeling, (int32)(Now / 60));
}

int32 FeelingDurationMinutes(const FSimWorld& World, const FNpcRecord& Record, EEmotion Emotion, EFeelingCause Cause)
{
	return FMath::Max(1, EmoDurationDays(World, Record, Emotion, Cause, EmoOne) * EmoDayMinutes);
}

int32 EmotionLevel(const FSimWorld& World, const FNpcRecord& Record, EEmotion Emotion)
{
	if ((int32)Emotion >= (int32)EEmotion::Count) { return 0; }
	int32 L[(int32)EEmotion::Count];
	EmoLevels(World, Record, L);
	return L[(int32)Emotion];
}

bool IsDarkEmotion(EEmotion E)
{
	return (int32)E >= (int32)EEmotion::Grief && (int32)E < (int32)EEmotion::Count;
}

int32 DarkEmotionSum(const FSimWorld& World, const FNpcRecord& Record)
{
	int32 L[(int32)EEmotion::Count];
	EmoLevels(World, Record, L);
	int32 Sum = 0;
	for (int32 e = 0; e < (int32)EEmotion::Count; ++e) { Sum += IsDarkEmotion((EEmotion)e) ? L[e] : 0; }
	return Sum;
}

const FSimMoodRecord* FindMood(const FSimWorld& World, FNpcId Id)
{
	const int32 i = EmoMoodIndex(World, Id);
	return i == INDEX_NONE ? nullptr : &World.Moods[i];
}

int32 GriefDays(const FSimWorld& World, const FNpcRecord& Record)
{
	const FEmotionRules& E = World.Emotion;
	const int32 Fragility = FMath::Clamp(500 + (PersonalityAt(World, Record, EPersonalityAxis::Sociability) - PersonalityAt(World, Record, EPersonalityAxis::Discipline)) * 5 / 2, 0, EmoOne);
	const int32 Days = E.GriefMinDays + E.GriefExtraDays * Fragility / EmoOne;
	const FSimFaith* F = World.Faiths.Num() > 0 && FaithOn(World) ? FaithOf(World, Record) : nullptr;   // phase 11A : celui qui croit se console
	return !F ? Days : F->Faith >= 70 ? Days * 8 / 10 : F->Faith < 15 ? Days * 12 / 10 : Days;
}

int32 PersonalityAt(const FSimWorld& World, const FNpcRecord& Record, EPersonalityAxis Axis)
{
	const int32 Birth = Record.Identity.Personality[(int32)Axis];
	if (World.LifeMarks.Num() == 0) { return Birth; }
	const int32 i = EmoMarksIndexOf(World, Record);
	return i == INDEX_NONE ? Birth : FMath::Clamp(Birth + World.LifeMarks[i].AxisDrift[(int32)Axis], -100, 100);
}

int32 BirthValue(const FSimWorld& World, const FNpcRecord& Record, ESimValue Value)
{
	return EmoUnpack(EmoBirthValues(World, Record), Value);
}

int32 ValueAt(const FSimWorld& World, const FNpcRecord& Record, ESimValue Value)
{
	const FSimFaith* F = FaithOf(World, Record);                // phase 11A : la foi vit dans Faiths ; l'ecole pese sur le reste
	if (F && Value == ESimValue::Faith) { return F->Faith; }
	const int32 Birth = BirthValue(World, Record, Value) + (F ? FaithValueBonus(World, *F, (int32)Value) : 0);
	const int32 i = EmoMarksIndexOf(World, Record);
	return i == INDEX_NONE ? FMath::Clamp(Birth, 0, 100) : FMath::Clamp(Birth + World.LifeMarks[i].ValueDrift[(int32)Value], 0, 100);
}

const FSimLifeMarks* FindLifeMarks(const FSimWorld& World, FNpcId Id)
{
	const int32 i = EmoMarksIndex(World, Id);
	return i == INDEX_NONE ? nullptr : &World.LifeMarks[i];
}

bool IsInBreakdown(const FSimWorld& World, const FNpcRecord& Record, EBreakdownKind* OutKind)
{
	const int32 i = EmoMarksIndexOf(World, Record);
	const FSimLifeMarks* M = i == INDEX_NONE ? nullptr : &World.LifeMarks[i];
	if (!M || M->BreakdownUntilMinute == 0 || EmoNowMinute(World) >= M->BreakdownUntilMinute) { return false; }
	if (OutKind) { *OutKind = (EBreakdownKind)M->BreakdownKind; }
	return true;
}

FLocationId EffectiveHome(const FSimWorld& World, const FNpcRecord& Record)
{
	EBreakdownKind Kind;
	if (IsInBreakdown(World, Record, &Kind) && Kind == EBreakdownKind::RunAway)
	{
		const FSimLifeMarks* M = FindLifeMarks(World, Record.Identity.Id);
		FLocationId Host;
		Host.Value = M->HostLocation;
		if (FindLocation(World, Host)) { return Host; }
	}
	if (const FSimBurntHouse* Burnt = FindBurntHouse(World, Record.State.Home); Burnt && Burnt->Host.IsValid()) { return Burnt->Host; }   // phase 9
	return Record.State.Home;
}

FSimMood GetMood(const FSimWorld& World, FNpcId Id)
{
	FSimMood Mood;
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R || !World.Emotion.bEnabled) { return Mood; }
	Mood.bBreakdown = IsInBreakdown(World, *R, &Mood.Breakdown);
	const int32 i = EmoMoodIndex(World, Id);
	if (i == INDEX_NONE) { return Mood; }
	const int32 Now = EmoNowMinute(World);
	for (const FSimFeeling& F : World.Moods[i].Slots)
	{
		const int32 I = EmoIntensity(World, *R, F, Now);
		if (I < World.Emotion.DominantMin) { continue; }
		// La plus forte ; a egalite, la plus petite valeur d'enum.
		if (I > Mood.Intensity || (I == Mood.Intensity && (int32)F.Type < (int32)Mood.Emotion))
		{
			Mood.Emotion = F.Type;
			Mood.Intensity = I;
			Mood.Cause = F.Cause;
			Mood.CauseId = F.CauseId;
		}
	}
	return Mood;
}

uint8 MoodByte(const FSimWorld& World, const FNpcRecord& Record)
{
	const FSimMood M = GetMood(World, Record.Identity.Id);
	const uint8 E = M.Emotion == EEmotion::Count ? 15 : (uint8)M.Emotion;
	const uint8 F = (uint8)FMath::Clamp(M.Intensity * 7 / EmoOne, 0, 7);
	return (uint8)(E | (F << 4) | (M.bBreakdown ? 0x80 : 0));
}

FString MoodVoiceHint(const FSimWorld& World, FNpcId Id)
{
	const FSimMood M = GetMood(World, Id);
	FString Text = M.Emotion == EEmotion::Count ? FString(TEXT("calme")) : FString::Printf(TEXT("%s (force %d) a cause de : %s"), EmotionName(M.Emotion), M.Intensity, FeelingCauseName(M.Cause));
	if (M.CauseId != 0 && M.Emotion != EEmotion::Count) { Text += FString::Printf(TEXT(" [%u]"), M.CauseId); }
	if (M.bBreakdown) { Text += FString::Printf(TEXT(" ; en rupture : %s"), BreakdownName(M.Breakdown)); }
	return Text;
}

int32 MoodWalkPerMille(const FSimWorld& World, const FNpcRecord& Record)
{
	if (!World.Emotion.bEnabled || (World.Moods.Num() == 0 && World.LifeMarks.Num() == 0)) { return EmoOne; }
	EBreakdownKind Kind = EBreakdownKind::None;
	if (IsInBreakdown(World, Record, &Kind) && Kind == EBreakdownKind::Binge) { return 600; }   // l'alcool : on titube
	if (World.Moods.Num() == 0 || EmoMoodIndexOf(World, Record) == INDEX_NONE) { return EmoOne; }   // sans dossier : calme
	const FSimMood M = GetMood(World, Record.Identity.Id);
	int32 Full = EmoOne;
	switch (M.Emotion)
	{
	case EEmotion::Grief:      Full = 750; break;
	case EEmotion::Fear:       Full = 1250; break;
	case EEmotion::Anger:      Full = 1150; break;
	case EEmotion::Shame:
	case EEmotion::Guilt:      Full = 900; break;
	case EEmotion::Joy:
	case EEmotion::Pride:      Full = 1050; break;
	case EEmotion::Loneliness: Full = 900; break;
	default:                   return EmoOne;
	}
	const int32 Force = FMath::Clamp(M.Intensity * 7 / EmoOne, 0, 7);   // la force de l'octet d'humeur : ce que voit le client
	return EmoOne + (Full - EmoOne) * Force / 7;
}

// =====================================================================
//  Ecrire
// =====================================================================
void AddFeeling(FSimWorld& World, FNpcId Id, EEmotion Emotion, int32 Amount, EFeelingCause Cause, uint32 CauseId)
{
	if (!EmoOn(World) || (int32)Emotion >= (int32)EEmotion::Count) { return; }
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R || !IsSimulatedNpc(*R)) { return; }
	Amount = FMath::Clamp(Amount, 0, EmoOne);
	if (Amount == 0) { return; }
	const int32 Now = EmoNowMinute(World);

	int32 Index = EmoMoodIndex(World, Id);
	if (Index == INDEX_NONE)
	{
		Index = World.Moods.AddDefaulted();
		World.Moods[Index].Npc = Id;
		World.MoodByNpc.Add(Id.Value, Index);
		if (const int32* P = World.IndexById.Find(Id.Value)) { if (World.MoodOfIndex.IsValidIndex(*P)) { World.MoodOfIndex[*P] = Index; } }
	}
	FSimMoodRecord& M = World.Moods[Index];

	// Le soulagement fait baisser la peur ; la forme de sa courbe d'oubli ne change pas.
	if (Emotion == EEmotion::Relief)
	{
		for (FSimFeeling& F : M.Slots)
		{
			if (F.Peak > 0 && F.Type == EEmotion::Fear) { F.Peak = (uint16)((int32)F.Peak * (EmoOne - Amount) / EmoOne); }
		}
	}

	int32 Intensity[4];
	for (int32 s = 0; s < 4; ++s) { Intensity[s] = EmoIntensity(World, *R, M.Slots[s], Now); }
	int32 Slot = INDEX_NONE;
	int32 NewPeak = Amount;
	for (int32 s = 0; s < 4 && Slot == INDEX_NONE; ++s)
	{
		if (M.Slots[s].Peak > 0 && Intensity[s] > 0 && M.Slots[s].Type == Emotion && M.Slots[s].Cause == Cause)
		{
			Slot = s;                                          // meme emotion, meme cause : elle se renforce sans jamais depasser 1000
			NewPeak = Intensity[s] + Amount * (EmoOne - Intensity[s]) / EmoOne;
		}
	}
	if (Slot == INDEX_NONE)
	{
		for (int32 s = 0; s < 4 && Slot == INDEX_NONE; ++s) { if (Intensity[s] == 0) { Slot = s; } }   // une case vide ou oubliee
	}
	if (Slot == INDEX_NONE)
	{
		// Quatre emotions vivantes : la plus faible A CET INSTANT sort, si la nouvelle est plus forte. A egalite, la plus petite valeur d'enum reste.
		int32 Weakest = 0;
		for (int32 s = 1; s < 4; ++s)
		{
			if (Intensity[s] < Intensity[Weakest] || (Intensity[s] == Intensity[Weakest] && (int32)M.Slots[s].Type > (int32)M.Slots[Weakest].Type)) { Weakest = s; }
		}
		if (Amount <= Intensity[Weakest]) { return; }
		Slot = Weakest;
	}
	FSimFeeling& F = M.Slots[Slot];
	F.Type = Emotion;
	F.Cause = Cause;
	F.Peak = (uint16)FMath::Clamp(NewPeak, 1, EmoOne);
	F.CauseId = CauseId;
	F.StampMinute = Now;

	// Une emotion sombre pese sur les nerfs.
	if (IsDarkEmotion(Emotion))
	{
		if (FNpcRecord* Rw = World.FindNpc(Id))
		{
			FNpcNeed& Stress = Rw->Needs[(int32)ENeed::Stress];
			Stress.SetValue(Stress.ValueAt(World.Now) + Amount * World.Emotion.DarkStressPerMille / EmoOne, World.Now);
		}
	}
	// La rupture n'est PAS verifiee ici : elle l'est a la fin de son activite (EmotionOnActivityEnd), quelques heures au plus.
	// Ainsi aucune emotion ecrite au milieu d'une decision (terre, recolte, mort d'un autre) ne change l'activite de quelqu'un.
}

void AddFeelingAndSpread(FSimWorld& World, FNpcId Id, EEmotion Emotion, int32 Amount, EFeelingCause Cause, uint32 CauseId, TConstArrayView<FNpcId> Exclude)
{
	if (!EmoOn(World)) { return; }
	AddFeeling(World, Id, Emotion, Amount, Cause, CauseId);
	const bool bContagious = Emotion == EEmotion::Fear || Emotion == EEmotion::Grief || Emotion == EEmotion::Anger || Emotion == EEmotion::Joy;
	if (!bContagious || Cause == EFeelingCause::Contagion || Cause == EFeelingCause::Talk) { return; }   // une emotion recue d'un proche ne se retransmet jamais
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return; }
	TArray<FNpcId, TInlineAllocator<32>> Mates;
	EmoHousemates(World, *R, Mates);
	const int32 Passed = Amount * World.Emotion.ContagionPerMille / EmoOne;
	for (const FNpcId M : Mates)
	{
		if (Exclude.Contains(M)) { continue; }
		AddFeeling(World, M, Emotion, Passed, EFeelingCause::Contagion, Id.Value);
	}
}

void DriftPersonality(FSimWorld& World, FNpcId Id, EPersonalityAxis Axis, int32 Points)
{
	if (!World.Emotion.bEnabled || Points == 0 || (int32)Axis >= (int32)EPersonalityAxis::Count) { return; }
	FSimLifeMarks& M = EmoMarksOf(World, Id);
	const int32 Cap = World.Emotion.DriftCap;
	M.AxisDrift[(int32)Axis] = (int8)FMath::Clamp((int32)M.AxisDrift[(int32)Axis] + Points, -Cap, Cap);
}

void DriftValue(FSimWorld& World, FNpcId Id, ESimValue Value, int32 Points)
{
	if (!World.Emotion.bEnabled || Points == 0 || (int32)Value >= (int32)ESimValue::Count) { return; }
	if (Value == ESimValue::Faith && World.Faiths.Num() > 0) { DriftFaith(World, Id, Points); return; }
	FSimLifeMarks& M = EmoMarksOf(World, Id);
	const int32 Cap = World.Emotion.DriftCap;
	M.ValueDrift[(int32)Value] = (int8)FMath::Clamp((int32)M.ValueDrift[(int32)Value] + Points, -Cap, Cap);
}

int32 PhobiaForceNow(const FSimWorld& World, const FSimPhobia& P)
{
	const FEmotionRules& E = World.Emotion;
	const int32 FadeDays = FMath::Max(1, E.PhobiaFadeYears * 365);
	const int32 Days = FMath::Clamp(EmoToday(World) - P.StampDay, 0, FadeDays);
	// En ligne droite jusqu'au fond (25 % de la force de depart), puis elle reste : elle s'atenue sans disparaitre.
	return (int32)P.Force * (EmoOne - (EmoOne - E.PhobiaFloorPerMille) * Days / FadeDays) / EmoOne;
}

void AddPhobia(FSimWorld& World, FNpcId Id, EPhobiaKind Kind, FIntPoint Cell, int32 RadiusCells, int32 Force)
{
	if (!EmoOn(World) || Kind == EPhobiaKind::None || (int32)Kind >= (int32)EPhobiaKind::Count) { return; }
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R || !IsSimulatedNpc(*R)) { return; }
	FSimPhobia New;
	New.Npc = Id;
	New.Kind = (uint8)Kind;
	New.Force = (uint8)FMath::Clamp(Force, 0, 250);
	New.RadiusCells = (uint8)FMath::Clamp(RadiusCells, 0, 255);
	New.CellX = (int16)FMath::Clamp(Cell.X, -32768, 32767);
	New.CellY = (int16)FMath::Clamp(Cell.Y, -32768, 32767);
	New.StampDay = EmoToday(World);
	int32 First, Last;
	EmoPhobiaRange(World, Id, First, Last);
	for (int32 i = First; i < Last; ++i)
	{
		FSimPhobia& P = World.Phobias[i];
		if (P.Kind != (uint8)Kind) { continue; }
		// Un nouveau choc du meme type la ravive : la force remonte, la date repart, le lieu devient le dernier.
		New.Force = (uint8)FMath::Max<int32>(New.Force, PhobiaForceNow(World, P));
		P = New;
		return;
	}
	if (Last - First >= 2)
	{
		// Deux phobies au plus : la plus faible sort, si la nouvelle est plus forte.
		const int32 Weakest = PhobiaForceNow(World, World.Phobias[First]) <= PhobiaForceNow(World, World.Phobias[First + 1]) ? First : First + 1;
		if (PhobiaForceNow(World, World.Phobias[Weakest]) >= New.Force) { return; }
		World.Phobias.RemoveAt(Weakest);
	}
	World.Phobias.Insert(New, Algo::LowerBound(World.Phobias, New, &EmoPhobiaLess));
	DriftPersonality(World, Id, EPersonalityAxis::Courage, World.Emotion.PhobiaCourage);   // une peur nouvelle use le courage
}

int32 PhobiaAt(const FSimWorld& World, FNpcId Id, EPhobiaKind Kind, FIntPoint Meters)
{
	if (World.Phobias.Num() == 0) { return 0; }
	int32 First, Last;
	EmoPhobiaRange(World, Id, First, Last);
	const FIntPoint Cell = SimLand::CellOfMeters(Meters.X, Meters.Y);
	for (int32 i = First; i < Last; ++i)
	{
		const FSimPhobia& P = World.Phobias[i];
		if (P.Kind != (uint8)Kind) { continue; }
		if (Kind == EPhobiaKind::Hunger) { return PhobiaForceNow(World, P); }
		const int64 R = (int64)P.RadiusCells;
		if (EmoDistSq(Cell, FIntPoint(P.CellX, P.CellY)) <= R * R) { return PhobiaForceNow(World, P); }
	}
	return 0;
}

// =====================================================================
//  Les evenements de la vie
// =====================================================================
void EmotionOnDeath(FSimWorld& World, FNpcId DeadId, bool bFamine)
{
	if (!EmoOn(World)) { return; }
	const FEmotionRules& E = World.Emotion;
	const FNpcRecord* Dead = World.FindNpc(DeadId);
	if (!Dead) { return; }
	const FLocationId Home = Dead->State.Home;

	// Qui le pleure, et comment. Tout le monde de la maison le recoit DIRECTEMENT : il n'y a donc pas de contagion apres.
	struct FMourner { FNpcId Id; EFeelingCause Cause; int32 Force; };
	TArray<FMourner, TInlineAllocator<32>> Mourners;
	auto AddMourner = [&](FNpcId Id, EFeelingCause Cause, int32 Force)
	{
		const FNpcRecord* O = World.FindNpc(Id);
		if (!O || !IsSimulatedNpc(*O) || Id == DeadId) { return; }
		for (const FMourner& M : Mourners) { if (M.Id == Id) { return; } }   // le lien le plus fort, ecrit d'abord, l'emporte
		Mourners.Add({ Id, Cause, Force });
	};
	if (Dead->State.Spouse.IsValid())
	{
		const FNpcRecord* S = World.FindNpc(Dead->State.Spouse);
		if (S && S->State.Spouse == DeadId) { AddMourner(Dead->State.Spouse, EFeelingCause::DeathOfSpouse, E.GriefSpouse); }
	}
	AddMourner(Dead->Identity.Father, EFeelingCause::DeathOfChild, E.GriefChild);
	AddMourner(Dead->Identity.Mother, EFeelingCause::DeathOfChild, E.GriefChild);
	if (const TArray<uint32>* Children = World.ChildrenByParent.Find(DeadId.Value))
	{
		for (const uint32 C : *Children) { AddMourner(EmoId(C), EFeelingCause::DeathOfParent, E.GriefParent); }
	}
	for (const FNpcId Parent : { Dead->Identity.Father, Dead->Identity.Mother })
	{
		const TArray<uint32>* Siblings = Parent.IsValid() ? World.ChildrenByParent.Find(Parent.Value) : nullptr;
		if (!Siblings) { continue; }
		for (const uint32 C : *Siblings) { AddMourner(EmoId(C), EFeelingCause::DeathOfSibling, E.GriefSibling); }
	}
	{
		// Les autres de la maison : beaux-parents, gendres et brus, petits-enfants.
		TArray<FNpcId, TInlineAllocator<32>> Kin;
		EmoKin(World, *Dead, Kin);
		Kin.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
		for (const FNpcId K : Kin)
		{
			const FNpcRecord* O = World.FindNpc(K);
			if (O && O->State.Home == Home) { AddMourner(K, EFeelingCause::DeathOfHousemate, E.GriefHousemate); }
		}
	}

	FaithOnBurial(World, DeadId);
	AskFeast(World, EFeast::Funeral, DeadId);                  // phase 11D
	for (const FMourner& M : Mourners)
	{
		const FNpcRecord* O = World.FindNpc(M.Id);
		if (!O) { continue; }
		// Selon la force du lien : un conjoint deteste cause moins de peine.
		const int32 Opinion = FMath::Clamp(GetOpinion(World, M.Id, DeadId, World.Now), -100, 100);
		const int32 Force = FMath::Clamp(M.Force * (EmoOne + Opinion * E.GriefOpinionWeight) / EmoOne, 0, EmoOne);
		AddFeeling(World, M.Id, EEmotion::Grief, Force, M.Cause, DeadId.Value);
		if (M.Cause == EFeelingCause::DeathOfSpouse) { AddFeeling(World, M.Id, EEmotion::Loneliness, E.WidowLoneliness, EFeelingCause::Widowed, DeadId.Value); }
		if (M.Cause == EFeelingCause::DeathOfChild || M.Cause == EFeelingCause::DeathOfSpouse || M.Cause == EFeelingCause::DeathOfParent)   // phase 11A
		{
			FaithOnEvent(World, M.Id, M.Cause == EFeelingCause::DeathOfChild ? EFaithEvent::DeathOfChild : M.Cause == EFeelingCause::DeathOfSpouse ? EFaithEvent::DeathOfSpouse : EFaithEvent::DeathOfParent, DeadId.Value);
		}
		if (M.Cause == EFeelingCause::DeathOfChild) { DriftPersonality(World, M.Id, EPersonalityAxis::Sociability, E.ChildDeathSociability); }
		if (bFamine && World.FindNpc(M.Id) && World.FindNpc(M.Id)->State.Home == Home)
		{
			// Quelqu'un est mort de faim sous son toit : la peur, et la peur de manquer, pour longtemps.
			AddFeeling(World, M.Id, EEmotion::Fear, E.StarvedFear, EFeelingCause::StarvedAtHome, DeadId.Value);
			AddPhobia(World, M.Id, EPhobiaKind::Hunger, FIntPoint::ZeroValue, 0, E.PhobiaForceStart);
		}
	}
}

void EmotionOnBirth(FSimWorld& World, FNpcId ChildId)
{
	if (!EmoOn(World)) { return; }
	const FEmotionRules& E = World.Emotion;
	const FNpcRecord* Child = World.FindNpc(ChildId);
	if (!Child) { return; }
	const FNpcId Parents[2] = { Child->Identity.Mother, Child->Identity.Father };
	for (const FNpcId P : Parents)
	{
		AddFeelingAndSpread(World, P, EEmotion::Joy, E.BirthJoy, EFeelingCause::Birth, ChildId.Value, Parents);
		AddFeeling(World, P, EEmotion::Affection, E.BirthAffection, EFeelingCause::Birth, ChildId.Value);
	}
}

void EmotionOnMarriage(FSimWorld& World, FNpcId A, FNpcId B)
{
	if (!EmoOn(World)) { return; }
	const FEmotionRules& E = World.Emotion;
	const FNpcId Pair[2] = { A, B };
	AddFeelingAndSpread(World, A, EEmotion::Joy, E.MarriageJoy, EFeelingCause::Marriage, B.Value, Pair);
	AddFeelingAndSpread(World, B, EEmotion::Joy, E.MarriageJoy, EFeelingCause::Marriage, A.Value, Pair);
	AddFeeling(World, A, EEmotion::Affection, E.MarriageAffection, EFeelingCause::Marriage, B.Value);
	AddFeeling(World, B, EEmotion::Affection, E.MarriageAffection, EFeelingCause::Marriage, A.Value);
}

void EmotionHarvestYear(FSimWorld& World)
{
	if (!EmoOn(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_EmotionHarvest);
	const FEmotionRules& E = World.Emotion;
	// L'attendu est la moisson de l'an dernier (LastHarvest). Les soles tournent : deux sur trois portent chaque annee,
	// mais pas les memes cultures ; l'avoine rend moins que le ble, d'ou les seuils larges (110 % et 60 %).
	TArray<FNpcId> Ids;
	for (const FNpcRecord& R : World.Population)
	{
		if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 14 && FindParcel(World, R.State.Home)) { Ids.Add(R.Identity.Id); }
	}
	for (const FNpcId Id : Ids)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		const FSimParcel* P = R ? FindParcel(World, R->State.Home) : nullptr;
		if (!P || P->LastHarvest == 0) { continue; }
		const int32 Ratio = (int32)((int64)P->YearHarvest * EmoOne / P->LastHarvest);
		if (Ratio >= E.GoodHarvestPerMille)
		{
			AddFeeling(World, Id, EEmotion::Joy, E.GoodHarvestJoy, EFeelingCause::GoodHarvest, 0);
			AddFeeling(World, Id, EEmotion::Pride, E.GoodHarvestPride, EFeelingCause::GoodHarvest, 0);
			FaithOnEvent(World, Id, EFaithEvent::GoodHarvest);
			if (Ratio >= E.HopeHarvestPerMille) { AddFeeling(World, Id, EEmotion::Hope, E.HarvestHope, EFeelingCause::GoodHarvest, 0); }
		}
		else if (Ratio <= E.BadHarvestPerMille)
		{
			AddFeeling(World, Id, EEmotion::Grief, E.BadHarvestGrief, EFeelingCause::BadHarvest, 0);
			FaithOnEvent(World, Id, EFaithEvent::BadHarvest);
		}
	}
}

void EmotionNewYear(FSimWorld& World)
{
	if (!EmoOn(World)) { return; }
	const FEmotionRules& E = World.Emotion;
	const int32 Today = EmoToday(World);
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (!IsSimulatedNpc(R) || !World.Minds.IsValidIndex(i)) { continue; }
		const FSimMind Mind = World.Minds[i];                 // copie : DriftPersonality peut agrandir LifeMarks, pas Minds
		const FNpcId Id = R.Identity.Id;
		// Une annee de lente habitude : le travail regulier discipline, la taverne quotidienne relache, les visites rendent sociable.
		if (Mind.HabitStrength[MindHabit::Work] >= E.HabitStrong) { DriftPersonality(World, Id, EPersonalityAxis::Discipline, +1); }
		if (Mind.HabitStrength[MindHabit::Relax] >= E.HabitStrong) { DriftPersonality(World, Id, EPersonalityAxis::Discipline, -1); }
		if (Mind.LastVisitDay > 0 && Today - Mind.LastVisitDay <= 2 * World.Mind.VisitEveryDays) { DriftPersonality(World, Id, EPersonalityAxis::Sociability, +1); }
	}
}

void EmotionFloodLoss(FSimWorld& World, FLocationId Home, FIntPoint FieldCenterMeters, int32 LostPerMille)
{
	if (!EmoOn(World) || LostPerMille < World.Emotion.FloodPhobiaLossPerMille) { return; }
	TArray<FNpcId, TInlineAllocator<16>> Adults;
	EmoAdultsOf(World, Home, Adults);
	const FIntPoint Cell = SimLand::CellOfMeters(FieldCenterMeters.X, FieldCenterMeters.Y);
	for (const FNpcId Id : Adults)
	{
		AddPhobia(World, Id, EPhobiaKind::Water, Cell, World.Emotion.WaterPhobiaRadiusM / SimLand::CellMeters, World.Emotion.PhobiaForceStart);
		FaithOnEvent(World, Id, EFaithEvent::Flood);
	}
}

void EmotionOnLandChronicle(FSimWorld& World, EChronicleType Type, FNpcId A, FNpcId B)
{
	if (!EmoOn(World)) { return; }
	const FEmotionRules& E = World.Emotion;
	switch (Type)
	{
	case EChronicleType::LandTaken:       AddFeeling(World, A, EEmotion::Hope, E.LandHope, EFeelingCause::LandGained, 0); break;
	case EChronicleType::LandArbitration: AddFeelingAndSpread(World, B, EEmotion::Anger, E.LandAnger, EFeelingCause::LandRefused, A.Value);
		// Phase 8 : les deux maisons savent qui a eu la terre, et qui la voulait.
		ConflictOnLandLost(World, B, A);                         // phase 9
		if (const FNpcRecord* Winner = World.FindNpc(A)) { WitnessHome(World, Winner->State.Home, EFactType::TookLand, A, B.Value); }
		if (const FNpcRecord* Loser = World.FindNpc(B)) { WitnessHome(World, Loser->State.Home, EFactType::TookLand, A, B.Value); }
		break;
	case EChronicleType::LandCleared:     AddFeeling(World, A, EEmotion::Pride, E.ClearedPride, EFeelingCause::Cleared, 0); break;
	default: break;
	}
}

void EmotionHungryWake(FSimWorld& World, FNpcId Id)
{
	AddFeeling(World, Id, EEmotion::Anger, World.Emotion.HungryAnger, EFeelingCause::HungryWake, 0);
}

void EmotionOnWake(FSimWorld& World, FNpcId Id)
{
	if (!EmoOn(World)) { return; }
	const FNpcRecord* R = World.FindNpc(Id);
	const FSimMind* Mind = FindMind(World, Id);
	if (!R || !Mind || Mind->LastVisitDay == 0 || R->GetAgeYears(World.Now) < 14) { return; }
	// La famille manque depuis deux fois le delai habituel (le meme que le projet « voir la famille »).
	const int32 Every = FMath::Max(3, World.Mind.VisitEveryDays * (1000 - PersonalityAt(World, *R, EPersonalityAxis::Sociability) * 5) / 1000);
	if (EmoToday(World) - Mind->LastVisitDay < 2 * Every) { return; }
	const int32 i = EmoMoodIndex(World, Id);
	if (i != INDEX_NONE)
	{
		for (const FSimFeeling& F : World.Moods[i].Slots)
		{
			if (F.Cause == EFeelingCause::Lonely && EmoIntensity(World, *R, F, EmoNowMinute(World)) > 0) { return; }   // deja seul : une fois
		}
	}
	if (!EmoKinHomeElsewhere(World, *R).IsValid()) { return; }
	AddFeeling(World, Id, EEmotion::Loneliness, World.Emotion.LonelyForce, EFeelingCause::Lonely, 0);
}

void EmotionAlms(FSimWorld& World, FNpcId Id)
{
	if (!EmoOn(World)) { return; }
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return; }
	// Il a trahi son honneur par besoin : la honte, a la mesure de ce qu'il y croyait. On s'habitue un peu.
	const int32 Honour = ValueAt(World, *R, ESimValue::Honour);
	AddFeeling(World, Id, EEmotion::Shame, World.Emotion.BetrayAlms * Honour / 100, EFeelingCause::Alms, 0);
	DriftValue(World, Id, ESimValue::Honour, -1);
	TabooBroken(World, Id, ETaboo::Beg);
}

void EmotionHelped(FSimWorld& World, FLocationId Home, FNpcId Helper)
{
	if (!EmoOn(World) || !Home.IsValid()) { return; }
	const int32 At = Algo::LowerBound(World.HelpedToday, Home, [](FLocationId A, FLocationId B) { return A.Value < B.Value; });
	if (World.HelpedToday.IsValidIndex(At) && World.HelpedToday[At] == Home) { return; }   // une fois par jour et par foyer
	World.HelpedToday.Insert(Home, At);
	const FNpcId Head = HouseholdHead(World, Home);
	if (!Head.IsValid() || Head == Helper) { return; }
	AddFeeling(World, Head, EEmotion::Gratitude, World.Emotion.GratitudeForce, EFeelingCause::HelpReceived, Helper.Value);
	// Aide recue en pleine disette : on ne l'oublie pas, la loyaute grandit.
	const FSimLocation* H = FindLocation(World, Home);
	if (H && World.Eco.IsReady() && IsRationing(World, CountHomeFood(World, *H)))
	{
		DriftPersonality(World, Head, EPersonalityAxis::Loyalty, World.Emotion.FamineHelpLoyalty);
	}
}

void EmotionSeedsEaten(FSimWorld& World, FNpcId Cook)
{
	if (!EmoOn(World)) { return; }
	const FNpcRecord* R = World.FindNpc(Cook);
	if (!R || !R->State.Home.IsValid()) { return; }
	FSimSeedGuilt Key;
	Key.Home = R->State.Home;
	Key.Season = EmoToday(World) / EmoSeasonDays;
	const int32 At = Algo::LowerBound(World.SeedGuilt, Key, [](const FSimSeedGuilt& A, const FSimSeedGuilt& B) { return A.Home.Value < B.Home.Value; });
	if (World.SeedGuilt.IsValidIndex(At) && World.SeedGuilt[At].Home == Key.Home)
	{
		if (World.SeedGuilt[At].Season == Key.Season) { return; }    // deja cette saison
		World.SeedGuilt[At].Season = Key.Season;
	}
	else
	{
		World.SeedGuilt.Insert(Key, At);
	}
	// Tous les adultes de la maison : le grain de l'an prochain, c'est la famille qu'on affame.
	TArray<FNpcId, TInlineAllocator<32>> Who;
	EmoHousemates(World, *R, Who);
	Who.AddUnique(Cook);
	Who.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
	for (const FNpcId Id : Who)
	{
		const FNpcRecord* O = World.FindNpc(Id);
		if (!O || O->GetAgeYears(World.Now) < 14) { continue; }
		AddFeeling(World, Id, EEmotion::Guilt, World.Emotion.BetraySeeds * ValueAt(World, *O, ESimValue::Family) / 100, EFeelingCause::SeedsEaten, R->State.Home.Value);
		DriftValue(World, Id, ESimValue::Family, -1);
	}
	const FLocationId SeedHome = Key.Home;
	WitnessHome(World, SeedHome, EFactType::AteSeeds, Cook, SeedHome.Value);   // phase 8 : la maison le sait
}

void EmotionAfterChoice(FSimWorld& World, const FNpcRecord& R, const FActivityOptions& Options, int32 Chosen)
{
	if (!EmoOn(World) || !Options.IsValidIndex(Chosen)) { return; }
	const EActivityOption Picked = Options[Chosen].Option;
	if (Picked != EActivityOption::Idle && Picked != EActivityOption::Relax) { return; }
	// Il pouvait aider (l'option existait, avec un score), la moisson du voisin presse, et il a choisi de ne rien faire ou de boire.
	const FActivityOption* Help = Options.FindByPredicate([](const FActivityOption& O) { return O.Option == EActivityOption::Help && O.Score > 0; });
	if (!Help) { return; }
	int32 Urgency = 0;
	for (int32 t = 0; t < Help->NumTerms; ++t) { if (Help->Terms[t].Term == EScoreTerm::Urgency) { Urgency = ((int32)Help->Terms[t].Value - 600) * 10 / 6; } }   // le poids vaut 600 + urgence x 0,6
	if (Urgency < World.Emotion.RefuseHelpUrgency) { return; }
	const FNpcId Id = R.Identity.Id;
	const int32 i = EmoMoodIndex(World, Id);
	if (i != INDEX_NONE)
	{
		for (const FSimFeeling& F : World.Moods[i].Slots)
		{
			if (F.Cause == EFeelingCause::RefusedHelp && F.Peak > 0 && F.StampMinute / EmoDayMinutes == EmoToday(World)) { return; }   // une fois par jour
		}
	}
	const int32 Honour = ValueAt(World, R, ESimValue::Honour), Faith = ValueAt(World, R, ESimValue::Faith);
	const ESimValue Betrayed = Faith > Honour ? ESimValue::Faith : ESimValue::Honour;
	AddFeeling(World, Id, EEmotion::Guilt, World.Emotion.BetrayRefuseHelp * FMath::Max(Honour, Faith) / 100, EFeelingCause::RefusedHelp, 0);
	DriftValue(World, Id, Betrayed, -1);
}

void EmotionAfterFlight(FSimWorld& World, TConstArrayView<FNpcId> Fled, FIntPoint Center, int32 ZoneMeters)
{
	if (!EmoOn(World)) { return; }
	const FEmotionRules& E = World.Emotion;
	const int64 ZoneSq = (int64)ZoneMeters * ZoneMeters;
	for (const FNpcId Id : Fled)
	{
		// Un danger interrompt la rupture.
		const int32 m = EmoMarksIndex(World, Id);
		if (m != INDEX_NONE && World.LifeMarks[m].BreakdownUntilMinute != 0) { World.LifeMarks[m].BreakdownUntilMinute = EmoNowMinute(World); }
	}
	for (const FNpcId Id : Fled)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		if (!R || R->GetAgeYears(World.Now) < 16) { continue; }
		const FLocationId MyShelter = R->State.Activity.Location;
		TArray<FNpcId, TInlineAllocator<32>> Mates;
		EmoHousemates(World, *R, Mates);
		bool bLeft = false;
		FNpcId Child;
		for (const FNpcId M : Mates)
		{
			const FNpcRecord* C = World.FindNpc(M);
			if (!C || C->GetAgeYears(World.Now) >= E.FleeChildAge) { continue; }
			const bool bInZone = EmoDistSq(NpcPositionMeters(World, *C, World.Now), Center) <= ZoneSq || Fled.Contains(M);
			// Le petit etait dans la zone et n'est pas parti avec lui (pas vers le meme abri) : il l'a laisse.
			if (bInZone && !(Fled.Contains(M) && C->State.Activity.Location == MyShelter)) { bLeft = true; Child = M; break; }
		}
		if (!bLeft) { continue; }
		WitnessHome(World, World.FindNpc(Id)->State.Home, EFactType::FledFamily, Id, Child.Value);   // phase 8
		AddFeeling(World, Id, EEmotion::Guilt, E.BetrayFlee * ValueAt(World, *World.FindNpc(Id), ESimValue::Family) / 100, EFeelingCause::FledFamily, 0);
		DriftValue(World, Id, ESimValue::Family, -1);
	}
}

void QueueDangerShock(FSimWorld& World, FIntPoint Center, int32 RadiusM, int32 HeardM)
{
	if (!EmoOn(World) || RadiusM <= 0) { return; }
	const int32 Now = EmoNowMinute(World);
	// Deux trous a moins d'un rayon l'un de l'autre, dans les memes 10 minutes : un seul choc, le plus grand rayon gagne.
	for (FSimPendingShock& S : World.PendingShocks)
	{
		const int32 R = FMath::Max(S.RadiusM, RadiusM);
		if (S.Cursor == 0 && FMath::Abs(Now - S.Minute) <= World.Emotion.ShockMergeMinutes && EmoDistSq(FIntPoint(S.CenterX, S.CenterY), Center) < (int64)R * R)
		{
			if (RadiusM > S.RadiusM) { S.CenterX = Center.X; S.CenterY = Center.Y; S.RadiusM = RadiusM; S.HeardM = HeardM; }
			return;
		}
	}
	FSimPendingShock& S = World.PendingShocks.AddDefaulted_GetRef();
	S.CenterX = Center.X;
	S.CenterY = Center.Y;
	S.RadiusM = RadiusM;
	S.HeardM = FMath::Max(1, HeardM);
	S.Minute = Now;
	if (World.PendingShocks.Num() == 1) { ScheduleEvent(World, World.Now + 60, ESimEventType::Shock, FNpcId()); }   // la peur vient une minute apres ; la fuite, tout de suite
}

void ExecuteShock(FSimWorld& World)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_EmotionShock);
	if (World.PendingShocks.Num() == 0) { return; }
	const FEmotionRules& E = World.Emotion;
	const FSimPendingShock S = World.PendingShocks[0];
	const FIntPoint Center(S.CenterX, S.CenterY);
	const int64 R = S.RadiusM, H = FMath::Max(1, S.HeardM);
	const int32 End = FMath::Min(World.Population.Num(), S.Cursor + FMath::Max(1, E.ShockBatch));
	TArray<FNpcId, TInlineAllocator<128>> Touched;
	TArray<int32, TInlineAllocator<128>> Forces;
	TArray<bool, TInlineAllocator<128>> Trauma;
	for (int32 i = S.Cursor; i < End; ++i)
	{
		const FNpcRecord& Rec = World.Population[i];
		if (!IsSimulatedNpc(Rec)) { continue; }
		const int64 D = EmoISqrt(EmoDistSq(NpcPositionMeters(World, Rec, World.Now), Center));
		if (R >= E.TraumaMinRadiusM && D <= 2 * R)
		{
			Touched.Add(Rec.Identity.Id); Forces.Add(E.TraumaFear); Trauma.Add(true);
			continue;
		}
		if (D >= H) { continue; }
		const int64 Force = (int64)900 * R / (R + 10) * (H - D) / H * EmoWeight(-PersonalityAt(World, Rec, EPersonalityAxis::Courage)) / EmoOne;
		if (Force >= E.ShockMinFear) { Touched.Add(Rec.Identity.Id); Forces.Add((int32)FMath::Min<int64>(Force, EmoOne)); Trauma.Add(false); }
	}
	// Les emotions apres le parcours : AddFeeling peut faire craquer, et une rupture ne touche jamais Population.
	for (int32 k = 0; k < Touched.Num(); ++k)
	{
		AddFeeling(World, Touched[k], EEmotion::Fear, Forces[k], EFeelingCause::Danger, 0);
		if (Trauma[k])
		{
			const int32 RadiusCells = FMath::Max(1, (int32)(3 * R / SimLand::CellMeters));
			AddPhobia(World, Touched[k], EPhobiaKind::Place, SimLand::CellOfMeters(Center.X, Center.Y), RadiusCells, E.PhobiaForceStart);
		}
	}
	if (End >= World.Population.Num()) { World.PendingShocks.RemoveAt(0); }
	else { World.PendingShocks[0].Cursor = End; }
	if (World.PendingShocks.Num() > 0) { ScheduleEvent(World, World.Now + 60, ESimEventType::Shock, FNpcId()); }
}

// =====================================================================
//  Activites
// =====================================================================
FEmotionView MakeEmotionView(const FSimWorld& World, const FNpcRecord& R)
{
	FEmotionView V;
	// Une seule recherche dans les marques de vie (memes regles que PersonalityAt, IsInBreakdown et EffectiveHome).
	const int32 m = World.LifeMarks.Num() > 0 ? EmoMarksIndexOf(World, R) : INDEX_NONE;
	const FSimLifeMarks* M = m != INDEX_NONE ? &World.LifeMarks[m] : nullptr;
	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a)
	{
		const int32 Birth = R.Identity.Personality[a];
		V.PNow[a] = (int8)(M ? FMath::Clamp(Birth + M->AxisDrift[a], -100, 100) : Birth);
	}
	V.Home = R.State.Home;
	if (const FSimBurntHouse* Burnt = FindBurntHouse(World, R.State.Home); Burnt && Burnt->Host.IsValid()) { V.Home = Burnt->Host; }   // phase 9
	if (M && M->BreakdownUntilMinute != 0 && EmoNowMinute(World) < M->BreakdownUntilMinute)
	{
		V.Breakdown = (EBreakdownKind)M->BreakdownKind;
		if (V.Breakdown == EBreakdownKind::RunAway)
		{
			FLocationId Host;
			Host.Value = M->HostLocation;
			if (FindLocation(World, Host)) { V.Home = Host; }
		}
	}
	if (!World.Emotion.bEnabled) { return V; }
	V.bActive = true;
	if (World.Moods.Num() > 0)
	{
		EmoLevels(World, R, V.Levels);
		for (const int32 L : V.Levels) { V.bLevels |= L != 0; }
	}
	if (World.Phobias.Num() > 0)
	{
		int32 First, Last;
		EmoPhobiaRange(World, R.Identity.Id, First, Last);
		for (int32 i = First; i < Last; ++i) { V.bPhobias |= World.Phobias[i].Kind != (uint8)EPhobiaKind::Hunger; }
	}
	return V;
}

void ApplyEmotionToOption(const FSimWorld& World, const FNpcRecord& R, FActivityOption& O)
{
	ApplyEmotionToOption(World, R, MakeEmotionView(World, R), O);
}

void ApplyEmotionToOption(const FSimWorld& World, const FNpcRecord& R, const FEmotionView& View, FActivityOption& O)
{
	if (!View.bActive) { return; }
	const EEmoColumn Col = EmoColumnOf(O.Option);
	if (Col == EEmoColumn::None) { return; }
	if (View.bLevels)
	{
		const int32* L = View.Levels;
		int64 Sum = 0;
		for (int32 e = 0; e < (int32)EEmotion::Count; ++e) { if (L[e] != 0) { Sum += (int64)EmoEffect[e][(int32)Col] * L[e] / EmoOne; } }   // presque toutes sont a zero : autant de divisions evitees
		int32 W = FMath::Clamp<int32>((int32)(EmoOne + Sum), 300, 1800);   // le plancher : une emotion n'interdit rien, seule une rupture le peut
		if (Col == EEmoColumn::Sleep) { W = FMath::Max(W, EmoOne); }        // dormir peut etre augmente, jamais reduit
		if (W != EmoOne)
		{
			O.Score = FMath::Clamp((int32)((int64)O.Score * W / EmoOne), 0, 2 * EmoOne);
			O.AddTerm(EScoreTerm::Emotion, W);
		}
	}
	if (View.bPhobias && Col != EEmoColumn::Sleep && Col != EEmoColumn::Home && O.Choice.Location.IsValid())
	{
		const FIntPoint At = EmoLocationMeters(World, O.Choice.Location);
		const int32 F = FMath::Max(PhobiaAt(World, R.Identity.Id, EPhobiaKind::Place, At), PhobiaAt(World, R.Identity.Id, EPhobiaKind::Water, At));
		if (F > 0)
		{
			const int32 W = EmoOne - World.Emotion.PhobiaScorePenalty * F / 250;   // un poids, pas une interdiction
			O.Score = FMath::Clamp((int32)((int64)O.Score * W / EmoOne), 0, 2 * EmoOne);
			O.AddTerm(EScoreTerm::Phobia, W);
		}
	}
}

int32 VisitGraveStrength(const FSimWorld& World, const FNpcRecord& R)
{
	if (!EmoOn(World) || !World.Cemetery.IsValid()) { return 0; }
	const FEmotionRules& E = World.Emotion;
	if ((EmoToday(World) + (int32)(R.Identity.Id.Value % 1024)) % FMath::Max(1, E.MournEveryDays) != 0) { return 0; }   // un jour sur trois, sans date stockee
	const int32 i = EmoMoodIndexOf(World, R);
	if (i == INDEX_NONE) { return 0; }
	int32 Grief = 0;
	for (const FSimFeeling& F : World.Moods[i].Slots)
	{
		if (F.Type == EEmotion::Grief && EmoIsDeathCause(F.Cause)) { Grief = FMath::Max(Grief, EmoIntensity(World, R, F, EmoNowMinute(World))); }
	}
	return Grief > E.MournGriefMin ? 128 + 127 * Grief / EmoOne : 0;
}

void AddEmotionOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	AddEmotionOptions(World, R, MakeEmotionView(World, R), FindMind(World, R.Identity.Id), Options);
}

void AddEmotionOptions(const FSimWorld& World, const FNpcRecord& R, const FEmotionView& View, const FSimMind* Mind, FActivityOptions& Options)
{
	using namespace SimUtility;
	if (!World.Emotion.bEnabled) { return; }
	// Presque toujours : ni tombe a visiter, ni rupture. On s'arrete avant tout calcul.
	const FSimProject* Grave = Mind && World.Cemetery.IsValid() ? FindProject(*Mind, EProjectType::VisitGrave) : nullptr;
	if (!Grave && View.Breakdown == EBreakdownKind::None) { return; }
	const FEmotionRules& E = World.Emotion;
	const FSimTime Now = World.Now;
	const int32 Fatigue = R.Needs[(int32)ENeed::Fatigue].ValueAt(Now);
	const int32 Light = Daylight(Now);

	// Aller sur la tombe : seulement si le projet est actif. Ensuite les poids habituels (inertie, emotion).
	if (Grave)
	{
		const int32 C[] = {
			E.MournBaseScore + (One - E.MournBaseScore) * (int32)Grave->Strength / 255,
			InvQuadratic(Fatigue),
			FMath::Max(100, Light),                            // pas la nuit
		};
		FActivityOption& O = Options.AddDefaulted_GetRef();
		O.Option = EActivityOption::Mourn;
		O.Choice.Type = ENpcActivity::Mourn;
		O.Choice.Location = World.Cemetery;
		O.Choice.DurationMinutes = E.MournMinutes;
		O.Score = Combine(C, UE_ARRAY_COUNT(C));
		O.AddTerm(EScoreTerm::Grief, C[0]);
		O.AddTerm(EScoreTerm::Fatigue, C[1]);
		O.AddTerm(EScoreTerm::Night, C[2]);
	}

	// Rester dans sa rupture : chez l'hote, au bord du village le jour, ou effondre a la maison.
	const EBreakdownKind Kind = View.Breakdown;
	if (Kind == EBreakdownKind::None) { return; }
	if (Kind == EBreakdownKind::RunAway)
	{
		const FLocationId Host = View.Home;
		const bool bHost = Host != R.State.Home;
		if (!bHost && (Light == 0 || !World.Cemetery.IsValid())) { return; }   // sans hote : il rentre manger et dormir
		FActivityOption& O = Options.AddDefaulted_GetRef();
		O.Option = EActivityOption::RunAway;
		O.Choice.Type = ENpcActivity::RunAway;
		O.Choice.Location = bHost ? Host : World.Cemetery;    // le cimetiere est au bord du village : il s'y isole
		O.Choice.DurationMinutes = 2 * 60;
		O.Score = E.BreakdownStayScore;
		O.AddTerm(EScoreTerm::Breakdown, E.BreakdownStayScore);
	}
	else if (Kind == EBreakdownKind::Collapse)
	{
		FActivityOption& O = Options.AddDefaulted_GetRef();
		O.Option = EActivityOption::Collapse;
		O.Choice.Type = ENpcActivity::Collapse;
		O.Choice.Location = R.State.Home;
		O.Choice.DurationMinutes = 2 * 60;
		O.Score = E.BreakdownStayScore;
		O.AddTerm(EScoreTerm::Breakdown, E.BreakdownStayScore);
	}
}

int32 EmotionWorkMinutes(const FSimWorld& World, const FNpcRecord& R, FSimTime ActivityStart, int32 Minutes)
{
	if (World.LifeMarks.Num() == 0) { return Minutes; }
	const int32 m = EmoMarksIndexOf(World, R);
	const FSimLifeMarks* M = m == INDEX_NONE ? nullptr : &World.LifeMarks[m];
	if (M && M->BreakdownKind == (uint8)EBreakdownKind::Binge && M->BreakdownUntilMinute != 0 && (int32)(ActivityStart / 60) < M->BreakdownUntilMinute)
	{
		return Minutes / 2;                                    // le lendemain de la beuverie : mi-rendement
	}
	return Minutes;
}

bool EmotionOnActivityEnd(FSimWorld& World, FNpcId Id, ENpcActivity Finished, FLocationId Where, const FNpcRecord* Known)
{
	if (!EmoOn(World)) { return false; }
	const FEmotionRules& E = World.Emotion;
	switch (Finished)
	{
	case ENpcActivity::Mourn:
		if (FNpcRecord* R = World.FindNpc(Id))
		{
			// Le recueillement aide : le stress baisse, le chagrin un peu.
			FNpcNeed& Stress = R->Needs[(int32)ENeed::Stress];
			Stress.SetValue(Stress.ValueAt(World.Now) - E.MournStressRelief, World.Now);
			const int32 i = EmoMoodIndex(World, Id);
			if (i != INDEX_NONE)
			{
				for (FSimFeeling& F : World.Moods[i].Slots)
				{
					if (F.Peak > 0 && F.Type == EEmotion::Grief) { F.Peak = (uint16)FMath::Max(1, (int32)F.Peak * (EmoOne - E.MournGriefRelief) / EmoOne); }
				}
			}
		}
		{
			// Il y est alle : le projet s'endort jusqu'au prochain reveil.
			FSimMind& Mind = MindOf(World, Id);
			for (FSimProject& P : Mind.Projects) { if (P.Type == EProjectType::VisitGrave) { P = FSimProject(); } }
		}
		break;
	case ENpcActivity::Flee:
		// Le danger est passe et il est sauf.
		AddFeeling(World, Id, EEmotion::Relief, E.ReliefForce, EFeelingCause::DangerPassed, 0);
		break;
	case ENpcActivity::Binge:
	{
		// Jusqu'a quatre bieres, par le meme chemin que la taverne : la bourse paie, le stock baisse, l'argent ne se perd pas.
		FSimLocation* Tavern = SimStock::Find(World, Where);
		const FNpcRecord* R = World.FindNpc(Id);
		FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
		for (int32 b = 0; Tavern && Home && b < E.BingeMaxBeers && World.DrinkGood.IsValid(); ++b)
		{
			const int32 Left = SimStock::Count(*Tavern, World.DrinkGood);
			if (Left <= 0) { break; }
			const int64 Price = World.Eco.IsReady() ? HallPrice(World, World.DrinkGood, Left) : 0;
			if (Home->Money < Price) { break; }
			PayMoney(*Home, *Tavern, Price);
			SimStock::Consume(World, *Tavern, World.DrinkGood, 1);
			if (FNpcRecord* Rw = World.FindNpc(Id))
			{
				FNpcNeed& Stress = Rw->Needs[(int32)ENeed::Stress];
				Stress.SetValue(Stress.ValueAt(World.Now) - World.DailyLife.StressAfterBeer, World.Now);
			}
		}
		break;
	}
	default:
		break;
	}
	// Le cas de presque tout le monde, sans recherche de plus : pas de rupture a fermer, trop peu de stress pour en commencer une.
	const FNpcRecord* R = Known && Known->Identity.Id == Id ? Known : World.FindNpc(Id);
	const int32 m = R ? EmoMarksIndexOf(World, *R) : EmoMarksIndex(World, Id);
	if (m != INDEX_NONE && World.LifeMarks[m].BreakdownUntilMinute != 0) { EmoCloseBreakdown(World, Id); }
	if (!R || R->Needs[(int32)ENeed::Stress].ValueAt(World.Now) < E.BreakdownStress) { return false; }
	return EmoCheckBreakdown(World, Id, false);               // son activite vient de finir : rien a interrompre
}

bool CheckBreakdown(FSimWorld& World, FNpcId Id)
{
	return EmoCheckBreakdown(World, Id, Id != World.EmotionHoldNpc);
}

bool StartBreakdown(FSimWorld& World, FNpcId Id, EBreakdownKind Kind)
{
	if (!EmoOn(World)) { return false; }
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R || !IsSimulatedNpc(*R)) { return false; }
	TArray<FEmoForm, TInlineAllocator<4>> Forms;
	EmoScoreForms(World, *R, Forms);
	int32 Pick = 0;
	if (Kind != EBreakdownKind::None)
	{
		Pick = Forms.IndexOfByPredicate([Kind](const FEmoForm& F) { return F.Kind == Kind; });
		if (Pick == INDEX_NONE) { return false; }             // impossible maintenant (personne avec qui se disputer, pas de biere...)
	}
	if (!Forms.IsValidIndex(Pick)) { return false; }
	const FEmoForm* Second = nullptr;
	for (int32 i = 0; i < Forms.Num() && !Second; ++i) { if (i != Pick) { Second = &Forms[i]; } }
	return EmoStartForm(World, Id, Forms[Pick], Second, Id != World.EmotionHoldNpc);
}

bool LeaveVillage(FSimWorld& World, FNpcId Id, FLocationId Destination)
{
	FNpcRecord* R = World.FindNpc(Id);
	const FSimLocation* Dest = FindLocation(World, Destination);
	if (!R || !IsSimulatedNpc(*R) || !Dest || Dest->Kind != ELocationKind::House || Destination == R->State.Home) { return false; }
	// Le dernier adulte d'une maison avec des enfants ne part pas.
	int32 Adults = 0, Children = 0;
	for (const FNpcRecord& O : World.Population)
	{
		if (!IsSimulatedNpc(O) || O.State.Home != R->State.Home) { continue; }
		(O.GetAgeYears(World.Now) >= 16 ? Adults : Children) += 1;
	}
	if (Children > 0 && Adults <= 1) { return false; }
	// Son argent a lui le suit (il est sur lui) ; la bourse du foyer reste a la maison. TotalMoney ne bouge pas.
	SetHome(World, *R, Destination);
	return true;
}

// =====================================================================
//  Croyances et projets
// =====================================================================
int32 EmotionRiskPerMille(const FSimWorld& World, FNpcId HeadId, int32 Bad, int32 FloodWithFear, int32 FloodNoFear, FIntPoint Center)
{
	return EmotionRiskPerMille(World, MakeEmotionRiskView(World, HeadId), Bad, FloodWithFear, FloodNoFear, Center);
}

FEmotionRiskView MakeEmotionRiskView(const FSimWorld& World, FNpcId HeadId)
{
	FEmotionRiskView V;
	V.Head = HeadId;
	if (!World.Emotion.bEnabled || (World.Moods.Num() == 0 && World.Phobias.Num() == 0)) { return V; }
	const FNpcRecord* Head = World.FindNpc(HeadId);
	if (!Head) { return V; }
	V.bActive = true;
	int32 L[(int32)EEmotion::Count];
	EmoLevels(World, *Head, L);
	const int32 Fear = L[(int32)EEmotion::Fear], Hope = L[(int32)EEmotion::Hope];
	V.bFeels = Fear != 0 || Hope != 0;
	// La peur grossit le risque (+50 % au plus), l'espoir le reduit (-20 % au plus). Les souvenirs ne changent pas.
	V.Mood = (int64)(EmoOne + Fear / 2) * (EmoOne - Hope / 5) / EmoOne;
	int32 First, Last;
	EmoPhobiaRange(World, HeadId, First, Last);
	V.bPhobias = Last > First;
	return V;
}

int32 EmotionRiskPerMille(const FSimWorld& World, const FEmotionRiskView& View, int32 Bad, int32 FloodWithFear, int32 FloodNoFear, FIntPoint Center)
{
	const int32 Base = FMath::Min(EmoOne, Bad + FloodWithFear);
	if (!View.bActive) { return Base; }
	const int32 Water = View.bPhobias ? PhobiaAt(World, View.Head, EPhobiaKind::Water, Center) : 0;
	const int32 Place = View.bPhobias ? PhobiaAt(World, View.Head, EPhobiaKind::Place, Center) : 0;
	if (!View.bFeels && Water == 0 && Place == 0) { return Base; }
	const int64 Mood = View.Mood;
	const int64 BadSeen = (int64)Bad * Mood / EmoOne;
	// L'eau : la peur du foyer apres une crue est deja dans la croyance. On garde le PLUS GRAND des deux effets, jamais leur produit.
	const int64 FloodEmo = (int64)FloodNoFear * Mood / EmoOne * (EmoOne + Water * 4) / EmoOne;
	const int64 FloodSeen = FMath::Max<int64>(FloodWithFear, FloodEmo);
	const int64 Risk = (BadSeen + FloodSeen) * (EmoOne + Place * 4) / EmoOne;   // le lieu du trou : toute parcelle de la zone
	return (int32)FMath::Min<int64>(World.Emotion.RiskCapPerMille, Risk);
}

int32 ReserveGrainDaysFor(const FSimWorld& World, const FNpcRecord& R, int32 BaseDays)
{
	if (!World.Emotion.bEnabled || World.Phobias.Num() == 0) { return BaseDays; }
	const int32 F = PhobiaAt(World, R.Identity.Id, EPhobiaKind::Hunger, FIntPoint::ZeroValue);
	return BaseDays + BaseDays * World.Emotion.HungerPhobiaEarlyPerMille / EmoOne * F / 250;   // jusqu'a 50 % plus tot
}

int32 AlmsUrgency(const FSimWorld& World, const FNpcRecord& R, int32 Urgency)
{
	if (!World.Emotion.bEnabled) { return Urgency; }
	// Trahir une valeur coute AVANT l'acte : avec 100 d'honneur, il reste 70 % de l'attrait. La faim finit par l'emporter.
	const int32 Taboo = R.State.HungryDays >= 3 ? 0 : FMath::Min(700, TabooCost(World, R, ETaboo::Beg));   // phase 11A
	return (int32)((int64)Urgency * (EmoOne - World.Emotion.AlmsHonourWeight * ValueAt(World, R, ESimValue::Honour)) / EmoOne * (EmoOne - Taboo) / EmoOne);
}

// =====================================================================
//  Cimetiere, derive, menage
// =====================================================================
void EnsureCemetery(FSimWorld& World)
{
	if (!World.Emotion.bEnabled || World.Cemetery.IsValid()) { return; }
	FIntVector Pos = World.Town.CemeteryMeters;
	if (!World.Town.bHasCemetery)
	{
		// Au bord du village : premiere cellule libre sur des anneaux croissants, au-dela de la maison la plus eloignee du centre.
		FIntPoint Center = FIntPoint::ZeroValue;
		int64 SX = 0, SY = 0, N = 0;
		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House) { SX += L.PositionMeters.X; SY += L.PositionMeters.Y; ++N; } }
		if (N > 0) { Center = FIntPoint((int32)(SX / N), (int32)(SY / N)); }
		int64 Far = 0;
		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House) { Far = FMath::Max(Far, EmoDistSq(FIntPoint(L.PositionMeters.X, L.PositionMeters.Y), Center)); } }
		const FIntPoint C = SimLand::CellOfMeters(Center.X, Center.Y);
		const int32 Start = EmoISqrt(Far) / SimLand::CellMeters + 1;
		bool bFound = false;
		FIntPoint Pick = C + FIntPoint(Start, 0);
		for (int32 Ring = Start; Ring < Start + 100 && !bFound && World.Land.IsValid(); ++Ring)
		{
			// Le tour de l'anneau dans un ordre fixe : bas, droite, haut, gauche.
			for (int32 k = 0; k < 8 * Ring && !bFound; ++k)
			{
				const int32 Side = k / (2 * Ring), Step = k % (2 * Ring);
				const FIntPoint Cell = Side == 0 ? FIntPoint(C.X - Ring + Step, C.Y - Ring) : Side == 1 ? FIntPoint(C.X + Ring, C.Y - Ring + Step)
					: Side == 2 ? FIntPoint(C.X + Ring - Step, C.Y + Ring) : FIntPoint(C.X - Ring, C.Y + Ring - Step);
				const FSimLandCell* L = World.Land->Find(Cell);
				if (L && L->Use == ELandUse::Free) { Pick = Cell; bFound = true; }   // ni batiment, ni route, ni riviere, ni parcelle
			}
		}
		Pos = FIntVector(Pick.X * SimLand::CellMeters + SimLand::CellMeters / 2, Pick.Y * SimLand::CellMeters + SimLand::CellMeters / 2, 0);
	}
	// Ajoute A LA FIN : l'Id d'un lieu est sa position.
	FSimLocation& L = World.Locations.AddDefaulted_GetRef();
	L.Id.Value = (uint32)World.Locations.Num();
	L.Kind = ELocationKind::Cemetery;
	L.PositionMeters = Pos;
	L.PlaceType = FName(TEXT("Cemetery"));
	L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(L.PlaceType) : FPlaceTypeIndex();
	World.Cemetery = L.Id;
	EmoMarkCemeteryCell(World);
}

void RebuildEmotionDerived(FSimWorld& World)
{
	World.MoodByNpc.Reset();
	for (int32 i = 0; i < World.Moods.Num(); ++i) { World.MoodByNpc.Add(World.Moods[i].Npc.Value, i); }
	EmoRebuildMoodIndex(World);
	EmoRebuildMarksIndex(World);
	World.BirthValues.Reset();
	if (!World.Emotion.bEnabled) { return; }
	EmoMarkCemeteryCell(World);
	// Valeurs de naissance, dans l'ordre (naissance, Id) : un parent est toujours calcule avant son enfant.
	const int32 N = World.Population.Num();
	TArray<int32> Order;
	Order.Reserve(N);
	for (int32 i = 0; i < N; ++i) { Order.Add(i); }
	Order.Sort([&World](int32 A, int32 B)
	{
		const FNpcIdentity& X = World.Population[A].Identity;
		const FNpcIdentity& Y = World.Population[B].Identity;
		return X.BirthTime != Y.BirthTime ? X.BirthTime < Y.BirthTime : X.Id.Value < Y.Id.Value;
	});
	TArray<uint32> Values;
	Values.SetNumZeroed(N);
	TBitArray<> Done(false, N);
	for (const int32 i : Order)
	{
		Values[i] = EmoComputeValues(World, World.Population[i], [&World, &Values, &Done](FNpcId P, uint32& Out)
		{
			const int32* Index = World.IndexById.Find(P.Value);
			if (!Index || !Done[*Index]) { return false; }
			Out = Values[*Index];
			return true;
		});
		Done[i] = true;
	}
	World.BirthValues = MoveTemp(Values);
}

void EmotionNoteNewborn(FSimWorld& World, FNpcId Child)
{
	if (!World.Emotion.bEnabled) { return; }
	const int32* Index = World.IndexById.Find(Child.Value);
	if (!Index) { return; }
	if (World.BirthValues.Num() == *Index && *Index == World.Population.Num() - 1)
	{
		World.BirthValues.Add(EmoBirthValues(World, World.Population[*Index]));   // les parents sont deja dans le cache
		return;
	}
	RebuildEmotionDerived(World);
}

void CompactMoods(FSimWorld& World)
{
	World.HelpedToday.Reset();
	if (World.Moods.Num() == 0) { return; }
	const int32 Now = EmoNowMinute(World);
	int32 Write = 0;
	for (int32 i = 0; i < World.Moods.Num(); ++i)
	{
		FSimMoodRecord& M = World.Moods[i];
		const FNpcRecord* R = World.FindNpc(M.Npc);
		bool bAny = false;
		for (FSimFeeling& F : M.Slots)
		{
			if (R && R->State.bAlive && EmoIntensity(World, *R, F, Now) > 0) { bAny = true; }
			else { F = FSimFeeling(); }                         // oubliee : la case se vide
		}
		if (!bAny) { continue; }                                // un PNJ calme (ou mort) n'a pas de dossier
		if (Write != i) { World.Moods[Write] = M; }
		++Write;
	}
	World.Moods.SetNum(Write, EAllowShrinking::No);
	World.MoodByNpc.Reset();
	for (int32 i = 0; i < World.Moods.Num(); ++i) { World.MoodByNpc.Add(World.Moods[i].Npc.Value, i); }
	EmoRebuildMoodIndex(World);
	if (World.MarksOfIndex.Num() != World.Population.Num()) { EmoRebuildMarksIndex(World); }   // les nes du jour
	const int32 Season = EmoToday(World) / EmoSeasonDays;
	World.SeedGuilt.RemoveAll([Season](const FSimSeedGuilt& G) { return G.Season < Season; });
}

bool ValidateEmotions(const FSimWorld& World, FString& OutError)
{
	if (World.MoodByNpc.Num() != World.Moods.Num()) { OutError = TEXT("Emotions : index des dossiers faux"); return false; }
	for (int32 i = 0; i < World.Moods.Num(); ++i)
	{
		if (EmoMoodIndex(World, World.Moods[i].Npc) != i) { OutError = FString::Printf(TEXT("Emotions : dossier %d mal indexe"), i); return false; }
		for (const FSimFeeling& F : World.Moods[i].Slots)
		{
			if (F.Peak > EmoOne || (int32)F.Type >= (int32)EEmotion::Count || (int32)F.Cause >= (int32)EFeelingCause::Count) { OutError = TEXT("Emotions : case hors bornes"); return false; }
		}
	}
	for (int32 i = 1; i < World.LifeMarks.Num(); ++i)
	{
		if (World.LifeMarks[i - 1].Npc.Value >= World.LifeMarks[i].Npc.Value) { OutError = TEXT("Emotions : marques de vie mal triees"); return false; }
	}
	for (const FSimLifeMarks& M : World.LifeMarks)
	{
		for (const int8 D : M.AxisDrift) { if (FMath::Abs((int32)D) > World.Emotion.DriftCap) { OutError = TEXT("Emotions : caractere au-dela du plafond"); return false; } }
		for (const int8 D : M.ValueDrift) { if (FMath::Abs((int32)D) > World.Emotion.DriftCap) { OutError = TEXT("Emotions : valeur au-dela du plafond"); return false; } }
	}
	for (int32 i = 1; i < World.Phobias.Num(); ++i)
	{
		if (!EmoPhobiaLess(World.Phobias[i - 1], World.Phobias[i])) { OutError = TEXT("Emotions : phobies mal triees ou en double"); return false; }
		if (i >= 2 && World.Phobias[i - 2].Npc == World.Phobias[i].Npc) { OutError = TEXT("Emotions : plus de deux phobies"); return false; }
	}
	if (World.Cemetery.IsValid())
	{
		const FSimLocation* C = FindLocation(World, World.Cemetery);
		if (!C || C->Kind != ELocationKind::Cemetery) { OutError = TEXT("Emotions : cimetiere invalide"); return false; }
	}
	return true;
}

// =====================================================================
//  Debug
// =====================================================================
const TCHAR* EmotionName(EEmotion E)
{
	static const TCHAR* Names[] = { TEXT("joie"), TEXT("fierte"), TEXT("gratitude"), TEXT("affection"), TEXT("soulagement"), TEXT("espoir"),
		TEXT("chagrin"), TEXT("peur"), TEXT("colere"), TEXT("honte"), TEXT("culpabilite"), TEXT("solitude"), TEXT("envie"), TEXT("jalousie"), TEXT("mepris") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EEmotion::Count, "un nom par emotion");
	return (int32)E < (int32)EEmotion::Count ? Names[(int32)E] : TEXT("aucune");
}

const TCHAR* FeelingCauseName(EFeelingCause C)
{
	static const TCHAR* Names[] = { TEXT("rien"), TEXT("mort d'un enfant"), TEXT("mort du conjoint"), TEXT("mort d'un parent"), TEXT("mort d'un frere ou d'une soeur"),
		TEXT("mort d'un proche de la maison"), TEXT("mort de faim sous son toit"), TEXT("danger"), TEXT("danger passe"), TEXT("naissance"), TEXT("mariage"),
		TEXT("bonne recolte"), TEXT("mauvaise recolte"), TEXT("terre obtenue"), TEXT("terre refusee"), TEXT("defrichement fini"), TEXT("reveil le ventre vide"),
		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation"), TEXT("le jeu"), TEXT("un metier refuse"),
		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un"), TEXT("il manque de tout"), TEXT("un interdit brise"), TEXT("une ceremonie"), TEXT("une fete"), TEXT("vide de son energie"), TEXT("un grand maitre est tombe"), TEXT("est reste sous les gravats"), TEXT("sa maison n'est plus debout") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
}

const TCHAR* BreakdownName(EBreakdownKind K)
{
	static const TCHAR* Names[] = { TEXT("aucune"), TEXT("dispute"), TEXT("alcool"), TEXT("fuite"), TEXT("effondrement") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EBreakdownKind::Count, "un nom par forme");
	return (int32)K < (int32)EBreakdownKind::Count ? Names[(int32)K] : TEXT("?");
}

const TCHAR* PhobiaName(EPhobiaKind K)
{
	static const TCHAR* Names[] = { TEXT("aucune"), TEXT("l'eau"), TEXT("un lieu"), TEXT("la faim") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EPhobiaKind::Count, "un nom par phobie");
	return (int32)K < (int32)EPhobiaKind::Count ? Names[(int32)K] : TEXT("?");
}

const TCHAR* ValueName(ESimValue V)
{
	static const TCHAR* Names[] = { TEXT("honneur"), TEXT("foi"), TEXT("famille"), TEXT("argent") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)ESimValue::Count, "un nom par valeur");
	return (int32)V < (int32)ESimValue::Count ? Names[(int32)V] : TEXT("?");
}

EEmotion ParseEmotion(const FString& Text)
{
	static const TCHAR* English[] = { TEXT("Joy"), TEXT("Pride"), TEXT("Gratitude"), TEXT("Affection"), TEXT("Relief"), TEXT("Hope"), TEXT("Grief"), TEXT("Fear"),
		TEXT("Anger"), TEXT("Shame"), TEXT("Guilt"), TEXT("Loneliness"), TEXT("Envy"), TEXT("Jealousy"), TEXT("Contempt") };
	for (int32 e = 0; e < (int32)EEmotion::Count; ++e)
	{
		if (Text.Equals(English[e], ESearchCase::IgnoreCase) || Text.Equals(EmotionName((EEmotion)e), ESearchCase::IgnoreCase)) { return (EEmotion)e; }
	}
	return Text.IsNumeric() ? (EEmotion)FMath::Clamp(FCString::Atoi(*Text), 0, (int32)EEmotion::Count) : EEmotion::Count;
}

EBreakdownKind ParseBreakdown(const FString& Text)
{
	static const TCHAR* English[] = { TEXT("None"), TEXT("Quarrel"), TEXT("Binge"), TEXT("RunAway"), TEXT("Collapse") };
	for (int32 k = 0; k < (int32)EBreakdownKind::Count; ++k)
	{
		if (Text.Equals(English[k], ESearchCase::IgnoreCase) || Text.Equals(BreakdownName((EBreakdownKind)k), ESearchCase::IgnoreCase)) { return (EBreakdownKind)k; }
	}
	return EBreakdownKind::None;
}

FString FormatEmotionSheet(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return FString(); }
	if (!World.Emotion.bEnabled) { return TEXT("  Emotions : phase 7 coupee\n"); }
	const int32 Now = EmoNowMinute(World);
	FString Text = TEXT("  Emotions :");
	int32 N = 0;
	if (const FSimMoodRecord* M = FindMood(World, Id))
	{
		for (const FSimFeeling& F : M->Slots)
		{
			const int32 I = EmoIntensity(World, *R, F, Now);
			if (I <= 0) { continue; }
			const int32 D = EmoDurationDays(World, *R, F.Type, F.Cause, F.Peak) * EmoDayMinutes;
			const int32 Left = FMath::Max(0, (F.StampMinute + D - Now) / EmoDayMinutes);
			Text += FString::Printf(TEXT(" %s %d (%s%s, encore %d j) ;"), EmotionName(F.Type), I, FeelingCauseName(F.Cause),
				F.CauseId != 0 ? *FString::Printf(TEXT(" %u"), F.CauseId) : TEXT(""), Left);
			++N;
		}
	}
	if (N == 0) { Text += TEXT(" calme"); }
	Text += FString::Printf(TEXT("  | humeur %s\n"), *MoodVoiceHint(World, Id));

	static const TCHAR* Axis[] = { TEXT("courage"), TEXT("ambition"), TEXT("sociabilite"), TEXT("agressivite"), TEXT("honnetete"), TEXT("curiosite"), TEXT("discipline"), TEXT("loyaute") };
	static_assert(UE_ARRAY_COUNT(Axis) == (int32)EPersonalityAxis::Count, "un nom par axe");
	const FSimLifeMarks* L = FindLifeMarks(World, Id);
	Text += TEXT("  Caractere (naissance + vie) :");
	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a)
	{
		const int32 Drift = L ? L->AxisDrift[a] : 0;
		Text += Drift != 0 ? FString::Printf(TEXT(" %s %+d (naissance %+d, vie %+d)"), Axis[a], PersonalityAt(World, *R, (EPersonalityAxis)a), (int32)R->Identity.Personality[a], Drift)
			: FString::Printf(TEXT(" %s %+d"), Axis[a], (int32)R->Identity.Personality[a]);
	}
	Text += TEXT("\n  Valeurs (0 a 100) :");
	for (int32 v = 0; v < (int32)ESimValue::Count; ++v)
	{
		const int32 Drift = L ? L->ValueDrift[v] : 0;
		Text += FString::Printf(TEXT(" %s %d"), ValueName((ESimValue)v), ValueAt(World, *R, (ESimValue)v));
		if (Drift != 0) { Text += FString::Printf(TEXT(" (naissance %d, vie %+d)"), BirthValue(World, *R, (ESimValue)v), Drift); }
	}
	int32 First, Last;
	EmoPhobiaRange(World, Id, First, Last);
	Text += TEXT("\n  Phobies :");
	if (First == Last) { Text += TEXT(" aucune"); }
	for (int32 i = First; i < Last; ++i)
	{
		const FSimPhobia& P = World.Phobias[i];
		Text += FString::Printf(TEXT(" peur de %s (force %d/250, depuis le jour %d"), PhobiaName((EPhobiaKind)P.Kind), PhobiaForceNow(World, P), P.StampDay);
		Text += P.Kind != (uint8)EPhobiaKind::Hunger ? FString::Printf(TEXT(", autour de la cellule (%d, %d), %d m)"), P.CellX, P.CellY, P.RadiusCells * SimLand::CellMeters) : FString(TEXT(")"));
	}
	Text += TEXT("\n  Ruptures :");
	int32 B = 0;
	for (const FSimBreakdownReason& W : World.BreakdownLog)
	{
		if (W.Npc != Id) { continue; }
		Text += FString::Printf(TEXT(" jour %d : %s %d (puis %s %d) = %s %d x (base + %s %d) ;"), W.Day, BreakdownName((EBreakdownKind)W.Kind), W.Score,
			BreakdownName((EBreakdownKind)W.Second), W.SecondScore, Axis[FMath::Min<int32>(W.Trait, (int32)EPersonalityAxis::Count - 1)], W.TraitWeight,
			EmotionName((EEmotion)W.Emotion), W.EmotionPart);
		++B;
	}
	if (B == 0) { Text += TEXT(" aucune"); }
	EBreakdownKind Kind;
	if (IsInBreakdown(World, *R, &Kind)) { Text += FString::Printf(TEXT(" | EN RUPTURE (%s) encore %d min"), BreakdownName(Kind), L->BreakdownUntilMinute - Now); }
	return Text + TEXT("\n");
}

FString DescribeMoods(const FSimWorld& World)
{
	int32 Alive = 0;
	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
	int32 Dominant[(int32)EEmotion::Count + 1] = {};
	int32 WithRecord = 0, InBreakdown = 0;
	for (const FSimMoodRecord& M : World.Moods)
	{
		const FNpcRecord* R = World.FindNpc(M.Npc);
		if (!R || !IsSimulatedNpc(*R)) { continue; }
		++WithRecord;
		const FSimMood Mood = GetMood(World, M.Npc);
		++Dominant[(int32)Mood.Emotion];
	}
	for (const FSimLifeMarks& L : World.LifeMarks) { InBreakdown += L.BreakdownUntilMinute != 0 && EmoNowMinute(World) < L.BreakdownUntilMinute ? 1 : 0; }
	FString Text = FString::Printf(TEXT("Humeurs : %d vivants, %d avec un dossier (%d %%), %d en rupture, %d phobies, %d marques de vie, %d ruptures en tout\n  Dominante :"),
		Alive, WithRecord, Alive > 0 ? WithRecord * 100 / Alive : 0, InBreakdown, World.Phobias.Num(), World.LifeMarks.Num(), World.BreakdownLog.Num());
	for (int32 e = 0; e <= (int32)EEmotion::Count; ++e) { if (Dominant[e] > 0) { Text += FString::Printf(TEXT(" %s %d"), EmotionName((EEmotion)e), Dominant[e]); } }
	int32 ByForm[(int32)EBreakdownKind::Count] = {};
	for (const FSimBreakdownReason& B : World.BreakdownLog) { ++ByForm[FMath::Min<int32>(B.Kind, (int32)EBreakdownKind::Count - 1)]; }
	Text += TEXT("\n  Ruptures par forme :");
	for (int32 k = 1; k < (int32)EBreakdownKind::Count; ++k) { Text += FString::Printf(TEXT(" %s %d"), BreakdownName((EBreakdownKind)k), ByForm[k]); }
	const int64 Index = (int64)World.MoodByNpc.Num() * 16 + (int64)(World.MoodOfIndex.Num() + World.MarksOfIndex.Num()) * sizeof(int32);
	const int64 Bytes = (int64)World.Moods.Num() * sizeof(FSimMoodRecord) + (int64)World.LifeMarks.Num() * sizeof(FSimLifeMarks) + (int64)World.Phobias.Num() * sizeof(FSimPhobia)
		+ (int64)World.BirthValues.Num() * sizeof(uint32);
	Text += FString::Printf(TEXT("\n  Octets : %lld (dossiers %d x 52, marques %d x 28, phobies %d x 16, valeurs %d x 4), soit %.1f par vivant ; index derives %lld de plus (%.1f par vivant)"),
		Bytes, World.Moods.Num(), World.LifeMarks.Num(), World.Phobias.Num(), World.BirthValues.Num(), Alive > 0 ? (double)Bytes / Alive : 0.0,
		Index, Alive > 0 ? (double)Index / Alive : 0.0);
	return Text;
}

// =====================================================================
//  Sauvegarde : champ par champ, dans l'ordre de la structure.
// =====================================================================
FArchive& operator<<(FArchive& Ar, FSimFeeling& F)
{
	SimArchive::SerializeEnum(Ar, F.Type);
	SimArchive::SerializeEnum(Ar, F.Cause);
	Ar << F.Peak << F.CauseId << F.StampMinute;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimMoodRecord& M)
{
	Ar << M.Npc;
	for (FSimFeeling& F : M.Slots) { Ar << F; }
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimLifeMarks& L)
{
	Ar << L.Npc;
	for (int8& D : L.AxisDrift) { Ar << D; }
	for (int8& D : L.ValueDrift) { Ar << D; }
	Ar << L.BreakdownUntilMinute << L.LastBreakdownDay << L.Breakdowns << L.BreakdownKind << L.HostLocation;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimPhobia& P)
{
	Ar << P.Npc << P.Kind << P.Force << P.RadiusCells << P.CellX << P.CellY << P.StampDay;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimPendingShock& S)
{
	Ar << S.CenterX << S.CenterY << S.RadiusM << S.HeardM << S.Minute << S.Cursor;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimBreakdownReason& B)
{
	Ar << B.Npc << B.Day << B.Kind << B.Second << B.Trait << B.Emotion << B.Score << B.SecondScore << B.TraitWeight << B.EmotionPart;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimSeedGuilt& G)
{
	Ar << G.Home << G.Season;
	return Ar;
}
