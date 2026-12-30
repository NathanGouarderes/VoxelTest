#include "Sim/SimPlayerCrime.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Sim/SimConflict.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimInjury.h"
#include "Sim/SimJustice.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimSight.h"
#include "Sim/SimSocial.h"
#include "Sim/SimTalk.h"
#include "Sim/SimTheft.h"

// Phase 9C, section 17. Noms prefixes "Ply". Le vol d'un joueur est dans SimTheft.cpp, qui a le droit de noter la verite.
namespace
{
	int32 PlyToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int64 PlyDays(const FSimWorld& World, int32 Days) { return FMath::Max<int64>(1, (int64)Days * World.Economy.TownWagePerDay * PriceLevel(World) / 1000); }

	int32 PlyLawAt(const FSimWorld& World, FNpcId Player) { return World.PlayerLaw.IndexOfByPredicate([Player](const FSimPlayerLaw& L) { return L.Player == Player; }); }

	void PlyOutlaw(FSimWorld& World, FNpcId Player)
	{
		FSimPlayerLaw& L = World.PlayerLaw[PlyLawAt(World, Player)];
		L.State = (uint8)EPlayerLaw::Outlaw;
		L.SinceDay = PlyToday(World);
		const FNpcId Victim = L.Victim;
		// Le prevot, ses hommes et la victime le savent. Les autres l'apprendront par la rumeur.
		TArray<FNpcId, TInlineAllocator<8>> Told;
		for (const FSimOffice& O : World.Offices) { Told.AddUnique(O.Npc); }
		Told.AddUnique(Victim);
		for (const FNpcId Id : Told) { const FNpcRecord* R = World.FindNpc(Id); if (R && IsSimulatedNpc(*R)) { WitnessFact(World, Id, EFactType::Outlaw, Player, 0, 900); } }
	}

	void PlySummon(FSimWorld& World, FNpcId Player, FNpcId Victim, uint32 Case, EFactType Fact, int64 Fine)
	{
		const int32 At = PlyLawAt(World, Player);
		FSimPlayerLaw& L = At == INDEX_NONE ? World.PlayerLaw.AddDefaulted_GetRef() : World.PlayerLaw[At];
		L.Fine = (At == INDEX_NONE ? 0 : L.Fine) + Fine;             // deux affaires : les amendes s'ajoutent
		L.Player = Player;
		L.Victim = Victim;
		L.Case = Case;
		L.Fact = (uint8)Fact;
		L.SinceDay = PlyToday(World);
		if (L.State != (uint8)EPlayerLaw::Outlaw) { L.State = (uint8)EPlayerLaw::Summoned; }
	}
}

bool PlayersOn(const FSimWorld& World) { return World.Players.bEnabled && JusticeOn(World); }

bool IsPlayerCharacter(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	return R && R->Identity.Kind == ENpcKind::PlayerCharacter;
}

EWoundSeverity StrikeSeverity(const FPlayerRules& Rules, int32 Energy)
{
	return Energy <= 0 ? EWoundSeverity::None : Energy >= Rules.GraveEnergy ? EWoundSeverity::Grave : Energy >= Rules.StrongEnergy ? EWoundSeverity::Strong : EWoundSeverity::Light;
}

EPlayerStrike PlayerStrikes(FSimWorld& World, FNpcId Player, FNpcId Npc, EFightPart Part, EWoundSeverity Severity, FIntPoint Meters)
{
	const FNpcRecord* R = World.FindNpc(Npc);
	if (!PlayersOn(World) || !IsPlayerCharacter(World, Player) || !R || !IsSimulatedNpc(*R) || Severity == EWoundSeverity::None || !IsAllowedTarget(World, Player, Npc, EViolenceKind::Assault)) { return EPlayerStrike::Nothing; }
	const bool bFirst = FindFact(World, Npc, EFactType::Struck, Player, Npc.Value) == nullptr;
	const FLocationId Where = R->State.Activity.Arrive <= World.Now ? R->State.Activity.Location : FLocationId();
	AddInjury(World, Npc, Part, Severity, EFightWeapon::Fists);
	NotePlayerBlow(World, Player, Npc, Where);

	FSimAct Act;
	Act.Fact = EFactType::Struck;
	Act.Author = Player;
	Act.Victim = Npc;
	Act.Where = Where;
	Act.Meters = Meters;
	SightAct(World, Act);
	WitnessFact(World, Npc, EFactType::Struck, Player, Npc.Value);   // il l'a en face de lui
	AddFeeling(World, Npc, EEmotion::Fear, 400, EFeelingCause::Wronged, Player.Value);
	if (bFirst) { AddGrievance(World, Npc, Player, EGrievanceCause::Blows, World.Conflict.BlowsForce); }
	const FJusticeRules& J = World.Justice;
	const bool bGrave = Severity == EWoundSeverity::Grave;
	Complain(World, EFactType::Struck, Npc, Npc, Where, Meters, PlyToday(World), 0, bGrave, bGrave ? J.ComplainGrave : Severity == EWoundSeverity::Strong ? J.ComplainStrong : J.ComplainBlows);

	R = World.FindNpc(Npc);
	if (!R || !IsSimulatedNpc(*R)) { return EPlayerStrike::Down; }
	if (bGrave || IsBedridden(World, Npc)) { return EPlayerStrike::Down; }

	// Fuir, appeler ou se defendre : ce qu'il est, et ce qu'il vient de prendre.
	const int32 Courage = PersonalityAt(World, *R, EPersonalityAxis::Courage), Aggressive = PersonalityAt(World, *R, EPersonalityAxis::Aggressiveness);
	const int32 Defend = 400 + 3 * Courage + 2 * Aggressive - (Severity == EWoundSeverity::Strong ? 300 : 0);
	const int32 Flee = 450 - 3 * Courage + (Severity == EWoundSeverity::Strong ? 200 : 0);
	const int32 Call = 420 + PersonalityAt(World, *R, EPersonalityAxis::Sociability);
	if (Defend >= Flee && Defend >= Call) { return EPlayerStrike::Defends; }
	if (R->State.Activity.Type != ENpcActivity::None && R->State.Activity.Type != ENpcActivity::Held)
	{
		InterruptActivity(World, Npc);
		R = World.FindNpc(Npc);
		if (R && R->State.Activity.Type == ENpcActivity::None)
		{
			FSimActivityChoice Home;                                 // il court chez lui
			Home.Location = R->State.Home;
			Home.DurationMinutes = 60;
			BeginChosenActivity(World, Npc, Home);
		}
	}
	return Flee >= Call ? EPlayerStrike::Flees : EPlayerStrike::Calls;
}

void SummonPlayer(FSimWorld& World, FNpcId Player, const FSimCase& Case)
{
	const FPlayerRules& P = World.Players;
	PlySummon(World, Player, Case.Victim, Case.Id, Case.Fact, Case.Value + PlyDays(World, Case.Grave ? P.GraveFineDays : P.FineDays));
}

const FSimPlayerLaw* FindPlayerLaw(const FSimWorld& World, FNpcId Player)
{
	const int32 At = PlyLawAt(World, Player);
	return At == INDEX_NONE ? nullptr : &World.PlayerLaw[At];
}

bool PlayerAnswers(FSimWorld& World, FNpcId Player, EPlayerAnswer Answer)
{
	const int32 At = PlyLawAt(World, Player);
	FNpcRecord* R = World.FindNpc(Player);
	if (At == INDEX_NONE || !R || (int32)Answer >= (int32)EPlayerAnswer::Count) { return false; }
	const FSimPlayerLaw L = World.PlayerLaw[At];
	switch (Answer)
	{
	case EPlayerAnswer::Pay:                                         // toujours possible, meme hors-la-loi : c'est ainsi qu'on revient
	{
		const FNpcRecord* V = World.FindNpc(L.Victim);
		FSimLocation* To = V && IsSimulatedNpc(*V) ? SimStock::Find(World, V->State.Home) : nullptr;
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		if (R->State.Money < L.Fine || (!To && !Hall)) { return false; }
		const int64 Half = To && Hall ? L.Fine / 2 : To ? L.Fine : 0;   // la victime, puis la halle
		R->State.Money -= L.Fine;
		if (To) { To->Money += Half; }
		if (Hall) { Hall->Money += L.Fine - Half; }
		World.PlayerLaw.RemoveAt(At);
		return true;
	}
	case EPlayerAnswer::Surrender:
		if (L.State == (uint8)EPlayerLaw::Held) { return false; }
		World.PlayerLaw[At].State = (uint8)EPlayerLaw::Held;
		return true;
	default:
		if (L.State != (uint8)EPlayerLaw::Summoned) { return false; }
		PlyOutlaw(World, Player);
		return true;
	}
}

void PlayerLeavesJail(FSimWorld& World, FNpcId Player, bool bServed)
{
	const int32 At = PlyLawAt(World, Player);
	if (At == INDEX_NONE || World.PlayerLaw[At].State != (uint8)EPlayerLaw::Held) { return; }
	if (bServed) { World.PlayerLaw.RemoveAt(At); return; }
	PlyOutlaw(World, Player);
}

bool PlayerTestifies(FSimWorld& World, FNpcId Player, uint32 CaseId, FNpcId Against)
{
	FSimCase* C = World.Cases.FindByPredicate([CaseId](const FSimCase& X) { return X.Id == CaseId; });
	const FNpcRecord* A = World.FindNpc(Against);
	const FNpcId Provost = FindOffice(World, EOffice::Provost);
	const bool bAccusable = A && A->State.bAlive && A->GetAgeYears(World.Now) >= 16 && (IsSimulatedNpc(*A) || IsPlayerCharacter(World, Against));
	if (!PlayersOn(World) || !IsPlayerCharacter(World, Player) || !C || C->Stage != (uint8)ECaseStage::Inquiry || !bAccusable || Against == C->Victim || Against == Player || !Provost.IsValid()) { return false; }
	bool bOther = false;                                             // un autre joueur a-t-il deja parle ?
	for (const FSimDeposition& D : C->Deposits)
	{
		if (D.By == Player) { return false; }                        // une par joueur et par affaire
		bOther |= D.Kind == (uint8)EDepositionKind::Direct && IsPlayerCharacter(World, D.By);
	}
	const int32 Trust = FMath::Clamp(500 + 5 * GetOpinion(World, Provost, Player, World.Now), 100, 1000);
	FSimDeposition D;
	D.By = Player;
	D.Against = Against;
	D.Day = PlyToday(World);
	D.Kind = (uint8)EDepositionKind::Direct;
	D.Weight = (int16)(World.Players.WeightWitness * Trust / 1000 / (bOther ? 4 : 1));
	C->Deposits.Add(D);
	int32 At = C->Suspects.IndexOfByPredicate([Against](const FSimSuspect& X) { return X.Npc == Against; });
	if (At == INDEX_NONE)
	{
		if (C->Suspects.Num() >= World.Justice.MaxSuspects) { return true; }   // note, sans effet
		FSimSuspect X;
		X.Npc = Against;
		At = C->Suspects.Add(X);
	}
	C->Suspects[At].Weight += D.Weight;
	// Tous les joueurs ensemble comptent pour UN temoin : cinq complices ne condamnent personne a eux seuls.
	if (!bOther && Trust >= 400) { C->Suspects[At].Direct = (uint8)FMath::Min(250, C->Suspects[At].Direct + 1); }
	return true;
}

void CheckPlayerWitnesses(FSimWorld& World, uint32 CaseId)
{
	const FSimCase* C = FindCase(World, CaseId);
	if (!PlayersOn(World) || !C) { return; }
	int32 Locals = 0;
	for (const FSimDeposition& D : C->Deposits) { Locals += D.Kind == (uint8)EDepositionKind::Direct && D.Against == C->Accused && !IsPlayerCharacter(World, D.By) ? 1 : 0; }
	if (Locals < 2) { return; }
	const FNpcId Provost = FindOffice(World, EOffice::Provost), Accused = C->Accused;
	TArray<FSimDeposition, TInlineAllocator<4>> Lies;
	for (const FSimDeposition& D : C->Deposits) { if (D.Kind == (uint8)EDepositionKind::Direct && D.Against != Accused && IsPlayerCharacter(World, D.By)) { Lies.Add(D); } }
	for (const FSimDeposition& D : Lies)
	{
		if (Provost.IsValid()) { WitnessFact(World, Provost, EFactType::FalseWitness, D.By, D.Against.Value, 900); }
		PlySummon(World, D.By, D.Against, CaseId, EFactType::FalseWitness, PlyDays(World, World.Players.FineDays));
	}
}

int32 CountPlayerGood(const FSimWorld& World, FNpcId Player, FName Good)
{
	const FSimPlayerGood* G = World.PlayerGoods.FindByPredicate([&](const FSimPlayerGood& X) { return X.Player == Player && X.Good == Good; });
	return G ? G->Quantity : 0;
}

void AddPlayerGood(FSimWorld& World, FNpcId Player, FName Good, int32 Quantity)
{
	const int32 At = World.PlayerGoods.IndexOfByPredicate([&](const FSimPlayerGood& X) { return X.Player == Player && X.Good == Good; });
	if (At == INDEX_NONE) { if (Quantity > 0) { World.PlayerGoods.Add({ Player, Good, Quantity }); } return; }
	World.PlayerGoods[At].Quantity += Quantity;
	if (World.PlayerGoods[At].Quantity <= 0) { World.PlayerGoods.RemoveAt(At); }
}

bool ValidatePlayers(const FSimWorld& World, FString& OutError)
{
	for (const FSimPlayerLaw& L : World.PlayerLaw) { if (!IsPlayerCharacter(World, L.Player) || L.Fine < 0) { OutError = TEXT("sommation incoherente"); return false; } }
	for (const FSimPlayerGood& G : World.PlayerGoods) { if (!IsPlayerCharacter(World, G.Player) || G.Quantity <= 0) { OutError = TEXT("sac de joueur incoherent"); return false; } }
	for (const FSimSentence& S : World.Sentences) { if (IsPlayerCharacter(World, S.Npc)) { OutError = TEXT("un joueur est enferme de force"); return false; } }
	return true;
}

FArchive& operator<<(FArchive& Ar, FSimPlayerLaw& L) { Ar << L.Player; Ar << L.Victim; Ar << L.Case; Ar << L.Fine; Ar << L.SinceDay; Ar << L.State; Ar << L.Fact; return Ar; }
FArchive& operator<<(FArchive& Ar, FSimPlayerGood& G) { Ar << G.Player; SimArchive::SerializeName(Ar, G.Good); Ar << G.Quantity; return Ar; }
