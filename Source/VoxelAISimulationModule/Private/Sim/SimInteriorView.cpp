#include "Sim/SimInteriorView.h"

#include "Sim/SimWorld.h"
#include "Sim/SimFaith.h"
#include "Sim/SimGather.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimHealth.h"
#include "Sim/SimInjury.h"
#include "Sim/SimJustice.h"
#include "Sim/SimSocial.h"

namespace
{
	int32 InsHour(const FSimWorld& World) { return (int32)((World.Now % SimTime::Day) / 3600); }

	FSimInsideView InsBody(const FSimWorld& World, const FNpcRecord& R, EInsidePosture Posture)
	{
		FSimInsideView V;
		V.Npc = R.Identity.Id.Value;
		V.Look = R.Identity.AppearanceSeed;
		const int32 Adult = R.Identity.AdultHeightCm > 0 ? R.Identity.AdultHeightCm : 170;
		const int32 Age = R.GetAgeYears(World.Now);
		V.HeightCm = (uint16)(Age >= 16 ? Adult : Adult * (45 + Age * 55 / 16) / 100);   // un enfant est petit
		V.Sex = (uint8)R.Identity.Sex;
		V.Posture = (uint8)Posture;
		V.Wounds = InteriorView::WoundsOf(World, R.Identity.Id);
		V.Weak = (uint8)FMath::Clamp(R.State.HungryDays * 15, 0, 100);
		return V;
	}

	EInsidePosture InsPosture(const FSimWorld& World, const FNpcRecord& R)
	{
		if (IsBedridden(World, R.Identity.Id)) { return EInsidePosture::SickBed; }
		// Phase 11E : trois minutes de priere avant le repas ou le travail, pour qui montre une foi assez forte.
		const FNpcActivity& A = R.State.Activity;
		if ((A.Type == ENpcActivity::Eat || A.Type == ENpcActivity::Work) && World.Now >= A.Arrive && World.Now - A.Arrive < 180)
		{
			const FSimFaith* F = FaithOf(World, R);
			if (F && (F->Faith >= 50 || F->Has(FaithFlag::Pretends)))
			{
				switch (GatherView::ShownPower(World, R))
				{
				case EPowerSource::Ki:    return EInsidePosture::PrayKi;
				case EPowerSource::Mana:  return EInsidePosture::PrayMana;
				case EPowerSource::Fruit: return EInsidePosture::PrayFruit;
				default: break;
				}
			}
		}
		switch (R.State.Activity.Type)
		{
		case ENpcActivity::Sleep:    return EInsidePosture::Sleep;
		case ENpcActivity::Collapse: return EInsidePosture::SickBed;
		case ENpcActivity::Eat:      return EInsidePosture::Eat;
		case ENpcActivity::Relax:
		case ENpcActivity::Binge:    return EInsidePosture::Drink;
		case ENpcActivity::Work:     return EInsidePosture::Work;
		case ENpcActivity::Care:     return EInsidePosture::Care;
		case ENpcActivity::Idle:
		case ENpcActivity::Visit:    return EInsidePosture::Sit;
		default:                     return EInsidePosture::Stand;                      // y compris un voleur
		}
	}
}

uint8 InteriorView::WoundsOf(const FSimWorld& World, FNpcId Npc)
{
	int32 Worst[4] = {};
	for (const FSimInjury& I : World.Injuries) { if (I.Npc == Npc && I.Part < 4) { Worst[I.Part] = FMath::Max<int32>(Worst[I.Part], I.Severity & 3); } }
	return (uint8)(Worst[0] | Worst[1] << 2 | Worst[2] << 4 | Worst[3] << 6);
}

void InteriorView::CollectInside(const FSimWorld& World, FLocationId Where, TArray<FSimInsideView>& Out)
{
	Out.Reset();
	if (!Where.IsValid()) { return; }
	for (const FNpcRecord& R : World.Population)                 // Population est triee par numero : l'ordre est le meme partout
	{
		const FNpcActivity& A = R.State.Activity;
		if (A.Location != Where || !IsSimulatedNpc(R) || A.Arrive > World.Now || A.Type == ENpcActivity::None) { continue; }
		if (JusticeOn(World) && FindHeld(World, R.Identity.Id)) { continue; }          // il est chez le prevot
		if (A.Type == ENpcActivity::Ceremony || A.Type == ENpcActivity::Assembly || A.Type == ENpcActivity::Feast) { continue; }   // phase 11E : dehors, avec les autres
		if (Out.Num() >= MaxPerRoom) { break; }
		Out.Add(InsBody(World, R, InsPosture(World, R)));
	}
}

void InteriorView::CollectPrison(const FSimWorld& World, TArray<FSimInsideView>& Out)
{
	Out.Reset();
	if (!JusticeOn(World)) { return; }
	const int32 Hour = InsHour(World), Today = (int32)(World.Now / SimTime::Day);
	const bool bDay = Hour >= 8 && Hour < 18;
	const FNpcId Provost = FindOffice(World, EOffice::Provost);
	bool bQuestion = false, bCrowd = false;
	auto Adult = [&World](const FNpcRecord* R) { return R && R->GetAgeYears(World.Now) >= 16; };
	for (const FSimSentence& S : World.Sentences)
	{
		const FNpcRecord* R = World.FindNpc(S.Npc);
		if (!Adult(R) || !R->State.bAlive) { continue; }
		EInsidePosture P = Hour >= 21 || Hour < 6 ? EInsidePosture::Sleep : EInsidePosture::Held;
		if (S.Kind == (uint8)ESentence::Pillory && bDay) { P = EInsidePosture::Pillory; bCrowd = true; }
		const FSimCase* C = World.Cases.FindByPredicate([&S](const FSimCase& X) { return X.Accused == S.Npc && X.Stage == (uint8)ECaseStage::Pressure; });
		if (C && !bQuestion && Hour >= 10 && Hour < 12) { P = EInsidePosture::Questioned; bQuestion = true; }   // un seul a la fois
		FSimInsideView V = InsBody(World, *R, P);
		V.Weak = (uint8)FMath::Clamp(V.Weak + (Today - S.SinceDay) * 2, 0, 100);      // le cachot use
		Out.Add(V);
	}
	if (const FNpcRecord* R = World.FindNpc(Provost); bQuestion && Adult(R) && R->State.bAlive) { Out.Add(InsBody(World, *R, EInsidePosture::Questioner)); }
	// Une execution a lieu au passage du jour dans la simulation : a midi, la foule est autour d'un corps couvert.
	for (const FSimCase& C : World.Cases)
	{
		const FNpcRecord* R = World.FindNpc(C.Accused);
		if (C.Verdict != (uint8)EVerdict::Guilty || C.CloseDay != Today || !Adult(R) || R->State.bAlive || Hour < 11 || Hour >= 14) { continue; }
		FSimInsideView V = InsBody(World, *R, EInsidePosture::Covered);
		V.Wounds = 0;
		Out.Add(V);
		bCrowd = true;
	}
	if (!bCrowd || Hour < 11 || Hour >= 14) { return; }
	int32 Crowd = 0;
	for (const FNpcRecord& R : World.Population)                 // ceux qui sont libres a cette heure ; jamais un enfant
	{
		if (Crowd >= 14 || Out.Num() >= MaxPerRoom) { break; }
		const ENpcActivity T = R.State.Activity.Type;
		if (!IsSimulatedNpc(R) || !Adult(&R) || (T != ENpcActivity::Idle && T != ENpcActivity::Visit && T != ENpcActivity::Relax) || FindHeld(World, R.Identity.Id) || R.Identity.Id == Provost) { continue; }
		Out.Add(InsBody(World, R, EInsidePosture::Watch));
		++Crowd;
	}
}

const TCHAR* InteriorView::PostureName(EInsidePosture P)
{
	static const TCHAR* Names[] = { TEXT("debout"), TEXT("dort"), TEXT("assis"), TEXT("mange"), TEXT("boit"), TEXT("travaille"), TEXT("soigne"), TEXT("alite"),
		TEXT("enferme"), TEXT("au pilori"), TEXT("interroge"), TEXT("interroge les autres"), TEXT("sous un drap"), TEXT("regarde"),
		TEXT("prie (ki)"), TEXT("prie (mana)"), TEXT("prie (fruits)") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EInsidePosture::Count);
	return P < EInsidePosture::Count ? Names[(int32)P] : TEXT("?");
}
