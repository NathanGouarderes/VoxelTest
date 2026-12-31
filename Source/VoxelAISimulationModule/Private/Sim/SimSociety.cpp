#include "Sim/SimSociety.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimBond.h"
#include "Sim/SimCraft.h"
#include "Sim/SimFamily.h"
#include "Sim/SimInjury.h"
#include "Random/SimSeed.h"

// Phase 11C : ce que font les groupes. Noms prefixes "Soc".
namespace
{
	constexpr int32 SocOne = 1000;
	int32 SocToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 SocDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Society), 100 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	const FNpcRecord* SocLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = World.FindNpc(Id); return R && IsSimulatedNpc(*R) ? R : nullptr; }
	bool SocAdult(const FSimWorld& World, const FNpcRecord& R) { return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 18 && !FindOutlaw(World, R.Identity.Id); }
	int64 SocPurse(const FSimWorld& World, const FSimLocation& L) { return (int64)World.Economy.StartPursePerMouth * FMath::Max(1, (int32)L.Mouths) * PriceLevel(World) / SocOne; }
	int32 SocJobOf(const FNpcRecord& R) { return (int32)R.State.Job.Value; }

	/** Un metier ou l'on tient boutique : une guilde y a un sens. */
	bool SocIsCraft(const FSimWorld& World, int32 Job)
	{
		if (!World.Jobs.IsValidIndex(Job - 1)) { return false; }
		const FSimJobDef& J = World.Jobs[Job - 1];
		return !J.bWorksLand && !J.bTownPaid && !J.PlaceType.IsNone() && J.CatalogJobIndex.IsValid();
	}

	/** Une raison de se cacher : une foi poursuivie. Rien d'autre n'est secret pour l'instant ; la servitude s'y ajoute. */
	bool SocNeedsSecret(const FSimWorld& World, const FNpcRecord& R)
	{
		const FSimFaith* F = FaithOf(World, R);
		return (F && F->Has(FaithFlag::Hides)) || IsHunted(World, R) || IsThrall(World, R.Identity.Id);
	}

	bool SocFits(const FSimWorld& World, const FNpcRecord& R, EGroupKind Kind, uint8 School)
	{
		const FSimFaith* F = FaithOf(World, R);
		switch (Kind)
		{
		case EGroupKind::Craft:       return SocJobOf(R) == School;
		case EGroupKind::Brotherhood: return F && F->School == School && School != 0 && !F->Has(FaithFlag::Pretends);
		case EGroupKind::School:      return R.GetAgeYears(World.Now) <= 60;
		case EGroupKind::Secret:      return SocNeedsSecret(World, R) || PersonalityAt(World, R, EPersonalityAxis::Courage) >= 40;
		case EGroupKind::Builders:    { const FSimJobDef* J = FindJob(World, R.State.Job); return J && (J->Name == TEXT("Carpenter") || J->Name == TEXT("Labourer") || J->Name == TEXT("Woodcutter")); }
		default: return false;
		}
	}

	int32 SocCount(const FSimWorld& World, FNpcId Npc) { return MembershipsOf(World, Npc).Num(); }

	/** Il y gagne assez, il a de la place, et on veut de lui. */
	bool SocTryJoin(FSimWorld& World, FNpcId Npc, uint32 Group)
	{
		const FNpcRecord* R = SocLive(World, Npc);
		const FSimGroup* G = FindGroup(World, Group);
		if (!R || !G || !SocAdult(World, *R)) { return false; }
		const int32 Gain = GroupGainOf(World, *R, *G);
		if (Gain <= 0) { return false; }
		if (G->Head.IsValid() && G->Head != Npc && GetOpinion(World, G->Head, Npc, World.Now) < -10) { ++World.GroupStats.Refused; return false; }
		if (SocCount(World, Npc) >= World.Society.Groups.MaxPerNpc)
		{
			// Trois au plus : il quitte celui auquel il tient le moins, si le nouveau vaut mieux.
			const FSimMember* Least = nullptr;
			for (const FSimMember& M : MembershipsOf(World, Npc)) { if (!Least || M.Loyalty < Least->Loyalty) { Least = &M; } }
			if (!Least || Least->Loyalty >= 40 + Gain / 4) { return false; }
			LeaveGroup(World, Npc, Least->Group);
		}
		return JoinGroup(World, Npc, Group, EGroupRole::Member, FMath::Clamp(40 + Gain / 4, 25, 80));
	}

	/** Trois personnes au moins, et CHACUNE y gagne. Rend 0 si ce n'est pas le cas. */
	uint32 SocFound(FSimWorld& World, EGroupKind Kind, uint8 School, FNpcId Founder, TArray<FNpcId> Friends, int32 YearsAgo)
	{
		Friends.Remove(Founder);
		Friends.Insert(Founder, 0);
		TArray<FNpcId> Who;
		FSimGroup Idea;
		Idea.Kind = (uint8)Kind; Idea.School = School; Idea.Head = Founder; Idea.Members = (uint16)World.Society.Groups.LeastToFound;
		for (const FNpcId Id : Friends)
		{
			const FNpcRecord* R = SocLive(World, Id);
			if (R && SocAdult(World, *R) && SocCount(World, Id) < World.Society.Groups.MaxPerNpc && SocFits(World, *R, Kind, School) && GroupGainOf(World, *R, Idea) > 0) { Who.Add(Id); }
			if (Who.Num() >= 12) { break; }
		}
		if (Who.Num() < World.Society.Groups.LeastToFound || Who[0] != Founder) { return 0; }
		const uint32 Id = NewGroupId(World);
		FSimGroup& G = AddGroup(World, Id, Kind, Founder, SocLive(World, Founder)->State.Home);
		G.School = School;
		G.SinceDay -= YearsAgo * 365;
		for (const FNpcId M : Who) { JoinGroup(World, M, Id, M == Founder ? EGroupRole::Head : EGroupRole::Member, 55); }
		if (Kind != EGroupKind::Secret && YearsAgo == 0) { for (int32 i = 1; i < Who.Num(); ++i) { WitnessFact(World, Who[i], EFactType::JoinedGroup, Founder, Id); } }
		return Id;
	}

	// ---------- Au depart : des groupes qui ont deja un passe ----------
	void SocSeed(FSimWorld& World)
	{
		const FGroupRules& G = World.Society.Groups;
		const int32 Want = G.SeedMin + SocDraw(World, 1, 0, 0, G.SeedMax - G.SeedMin);
		struct FIdea { EGroupKind Kind; uint8 School; FNpcId Head; TArray<FNpcId> Who; int32 Score; };
		TArray<FIdea> Ideas;
		auto Collect = [&](EGroupKind Kind, uint8 School, TFunctionRef<int32(const FNpcRecord&)> HeadScore)
		{
			FIdea I;
			I.Kind = Kind; I.School = School;
			int32 Best = MIN_int32;
			for (const FNpcRecord& R : World.Population)
			{
				if (!SocAdult(World, R) || !SocFits(World, R, Kind, School)) { continue; }
				I.Who.Add(R.Identity.Id);
				const int32 S = HeadScore(R);
				if (S > Best) { Best = S; I.Head = R.Identity.Id; }
			}
			I.Score = FMath::Min(20, I.Who.Num()) * 10 + SocDraw(World, 2, (uint64)Kind, School, 150);
			if (I.Who.Num() >= G.LeastToFound) { Ideas.Add(MoveTemp(I)); }
		};
		auto Old = [&World](const FNpcRecord& R) { return R.GetAgeYears(World.Now); };
		auto Pious = [&World](const FNpcRecord& R) { return 2 * ValueAt(World, R, ESimValue::Faith) + PersonalityAt(World, R, EPersonalityAxis::Sociability); };
		for (int32 j = 1; j <= World.Jobs.Num(); ++j) { if (SocIsCraft(World, j)) { Collect(EGroupKind::Craft, (uint8)j, Old); } }
		for (int32 s = 1; World.Schools.IsValid() && s <= World.Schools->List.Num(); ++s) { Collect(EGroupKind::Brotherhood, (uint8)s, Pious); }
		Collect(EGroupKind::Builders, 0, Old);
		Ideas.Sort([](const FIdea& A, const FIdea& B) { return A.Score != B.Score ? A.Score > B.Score : A.Kind != B.Kind ? A.Kind < B.Kind : A.School < B.School; });
		int32 Made = 0, Crafts = 0, Brothers = 0;
		for (const FIdea& I : Ideas)
		{
			if (Made >= Want) { break; }
			int32& Same = I.Kind == EGroupKind::Craft ? Crafts : I.Kind == EGroupKind::Brotherhood ? Brothers : Made;
			if (&Same != &Made && Same >= 2) { continue; }
			if (SocFound(World, I.Kind, I.School, I.Head, I.Who, 2 + SocDraw(World, 3, I.Head.Value, 0, 60)) != 0) { if (&Same != &Made) { ++Same; } ++Made; }
		}
	}

	// ---------- Une fois par mois ----------
	void SocMonth(FSimWorld& World)
	{
		const FGroupRules& X = World.Society.Groups;
		const int32 Today = SocToday(World);
		// 1) Les cotisations : une part de ce qui depasse la bourse ordinaire, par foyer.
		TArray<bool> Paid;
		Paid.SetNumZeroed(World.Locations.Num());
		for (const FSimMember& M : World.Members)
		{
			FSimGroup* G = FindGroup(World, M.Group);
			const FNpcRecord* R = SocLive(World, M.Npc);
			if (!G || !R || G->Kind > (uint8)EGroupKind::Secret) { continue; }
			FSimLocation* Home = SimStock::Find(World, R->State.Home);
			const int64 Over = Home ? Home->Money - SocPurse(World, *Home) : 0;
			if (Over <= 0) { continue; }
			const int64 Part = FMath::Min<int64>(Over * X.DuesPerMille / SocOne, FMath::Max<int64>(0, (int64)MAX_int32 / 4 - G->Money));
			Home->Money -= Part;
			G->Money += (int32)Part;
			World.GroupStats.Dues += Part;
		}
		// 2) L'aide : un membre couche, une veuve, un foyer sans rien. Celui qui en a le moins d'abord.
		for (FSimGroup& G : World.Groups)
		{
			if (G.Kind > (uint8)EGroupKind::Secret || G.Money <= 0) { continue; }
			TArray<TPair<int64, uint32>> Need;
			for (const FSimMember& M : World.Members)
			{
				const FNpcRecord* R = M.Group == G.Id ? SocLive(World, M.Npc) : nullptr;
				const FSimLocation* Home = R ? FindLocation(World, R->State.Home) : nullptr;
				if (Home && Home->Money < SocPurse(World, *Home) / 2 && (IsBedridden(World, M.Npc) || Home->Money < SocPurse(World, *Home) / 5)) { Need.Add({ Home->Money, Home->Id.Value }); }
			}
			Need.Sort([](const TPair<int64, uint32>& A, const TPair<int64, uint32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
			const int32 Each = (int32)((int64)X.SickHelpDays * World.Economy.TownWagePerDay * PriceLevel(World) / SocOne);
			uint32 Last = 0;
			for (const TPair<int64, uint32>& N : Need)
			{
				if (N.Value == Last || G.Money <= 0) { continue; }
				Last = N.Value;
				FLocationId At; At.Value = N.Value;
				const int32 Give = FMath::Min(G.Money, Each);
				G.Money -= Give;
				SimStock::Find(World, At)->Money += Give;
				World.GroupStats.Helped += Give;
			}
		}
		// 3) La loyaute suit ce qu'il y gagne. En dessous d'un seuil, il s'en va.
		TArray<TPair<FNpcId, uint32>> Out;
		for (FSimMember& M : World.Members)
		{
			const FSimGroup* G = FindGroup(World, M.Group);
			if (!G || G->Kind > (uint8)EGroupKind::Secret) { if (!G || G->Kind != (uint8)EGroupKind::Builders) { continue; } }
			const FNpcRecord* R = SocLive(World, M.Npc);
			if (!R || FindOutlaw(World, M.Npc)) { Out.Add({ M.Npc, M.Group }); continue; }
			if ((int32)(M.Npc.Value % 12) != SimCalendar::ToDate(World.Now).Month) { continue; }
			const int32 Aim = FMath::Clamp(40 + GroupGainOf(World, *R, *G) / 3, 0, 100);
			M.Loyalty = (uint8)FMath::Clamp((int32)M.Loyalty + FMath::Clamp(Aim - (int32)M.Loyalty, -15, 10), 0, 100);
			if (M.Loyalty < X.LeaveBelow) { Out.Add({ M.Npc, M.Group }); }
		}
		for (const TPair<FNpcId, uint32>& O : Out) { LeaveGroup(World, O.Key, O.Value); }
		// 4) A deux, ce n'est plus un groupe.
		TArray<uint32> Ends;
		for (const FSimGroup& G : World.Groups) { if ((G.Kind <= (uint8)EGroupKind::Secret || G.Kind == (uint8)EGroupKind::Builders) && G.Members < 3 && Today - G.SinceDay > 90) { Ends.Add(G.Id); } }
		for (const uint32 Id : Ends)
		{
			TArray<FNpcId> Who;
			MembersOf(World, Id, Who);
			for (const FNpcId N : Who) { LeaveGroup(World, N, Id); }
		}
		// 5) Une ecole de pensee forme ses eleves, un peu.
		for (const FSimMember& M : World.Members)
		{
			const FSimGroup* G = FindGroup(World, M.Group);
			if (G && G->Kind == (uint8)EGroupKind::School && G->Head != M.Npc && SocDraw(World, 4, M.Npc.Value, (uint64)Today) < 120) { DriftPersonality(World, M.Npc, EPersonalityAxis::Discipline, 1); }
		}
	}

	// ---------- Un metier vital sans personne : le seigneur passe outre ----------
	void SocVital(FSimWorld& World)
	{
		const int32 Today = SocToday(World);
		World.JobEmptySince.SetNumZeroed(World.Jobs.Num());
		TArray<int32> Workers;
		Workers.SetNumZeroed(World.Jobs.Num());
		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && Workers.IsValidIndex(SocJobOf(R) - 1)) { ++Workers[SocJobOf(R) - 1]; } }
		for (int32 j = 0; j < World.Jobs.Num(); ++j)
		{
			if (!World.Jobs[j].bEssential || Workers[j] > 0 || !IsJobOpen(World, j)) { World.JobEmptySince[j] = 0; continue; }
			if (World.JobEmptySince[j] == 0) { World.JobEmptySince[j] = Today; }
			if (Today - World.JobEmptySince[j] < World.Society.Groups.VitalEmptyDays) { continue; }
			// Celui qui l'a appris, sinon celui a qui il plairait le plus. Ni une charge, ni un atelier : personne n'est arrache a sa place.
			const FNpcRecord* Best = nullptr;
			int32 Most = MIN_int32;
			for (const FNpcRecord& R : World.Population)
			{
				const FNpcId Id = R.Identity.Id;
				const int32 Age = R.GetAgeYears(World.Now);
				if (!IsSimulatedNpc(R) || Age < 16 || Age > 55 || IsNoble(World, R) || FindOutlaw(World, Id) || FindHeld(World, Id) || IsBedridden(World, Id) || IsThrall(World, Id)) { continue; }
				const FSimJobDef* Now = FindJob(World, R.State.Job);
				if (Now && (Now->bEssential || Now->bTownPaid || Now->bClergy)) { continue; }
				if (World.Shops.ContainsByPredicate([Id](const FSimShop& S) { return S.Owner == Id; }) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
				const FSimApprentice* A = FindApprentice(World, Id);
				const bool bFarmHead = FindParcel(World, R.State.Home) && HouseholdHead(World, R.State.Home) == Id;
				const int32 Score = (A && A->Job == j + 1 ? 2000 : 0) + TradeTaste(World, R, j) + (Now ? 0 : 300) - (bFarmHead ? 1500 : 0) - FMath::Abs(Age - 28) * 5;
				if (Score > Most) { Most = Score; Best = &R; }
			}
			if (!Best) { continue; }
			const FNpcId Id = Best->Identity.Id;
			World.FindNpc(Id)->State.Job = World.Jobs[j].Id;
			World.JobEmptySince[j] = 0;
			++World.GroupStats.Overruled;
			World.GroupStats.Story = FString::Printf(TEXT("jour %d : plus personne au metier %s depuis %d jours ; le seigneur y met %u, guilde ou pas."), Today, *World.Jobs[j].Name, World.Society.Groups.VitalEmptyDays, Id.Value);
		}
	}
}

int32 GroupGain(const FGroupGainView& V)
{
	if (!V.bFits) { return -200; }
	const int32 Size = FMath::Min(V.Members, 12) * 6;              // a plusieurs, on compte davantage
	int32 Gain = Size + V.LikesHead / 2 + V.Sociability / 4 - V.Dues;
	switch (V.Kind)
	{
	case EGroupKind::Craft:       Gain += 70; break;               // de meilleurs prix, une aide s'il tombe malade
	case EGroupKind::Brotherhood: Gain += 2 * (V.Faith - 50) + (V.bNeedsIt ? 60 : 0); break;
	case EGroupKind::School:      Gain += V.Curiosity / 2 + V.Discipline / 2 - 20; break;
	case EGroupKind::Secret:      Gain += (V.bNeedsIt ? 150 : -20) + V.Courage / 2 - 60; break;   // on y risque sa vie
	case EGroupKind::Builders:    Gain += 50; break;
	default: break;
	}
	return Gain;
}

int32 GroupGainOf(const FSimWorld& World, const FNpcRecord& R, const FSimGroup& G)
{
	FGroupGainView V;
	V.Kind = (EGroupKind)G.Kind;
	V.bFits = SocFits(World, R, V.Kind, G.School);
	V.Members = G.Members;
	V.LikesHead = G.Head.IsValid() && G.Head != R.Identity.Id ? GetOpinion(World, R.Identity.Id, G.Head, World.Now) : 30;
	V.Dues = World.Society.Groups.DuesPerMille;
	V.Faith = ValueAt(World, R, ESimValue::Faith);
	V.Curiosity = PersonalityAt(World, R, EPersonalityAxis::Curiosity);
	V.Discipline = PersonalityAt(World, R, EPersonalityAxis::Discipline);
	V.Courage = PersonalityAt(World, R, EPersonalityAxis::Courage);
	V.Sociability = PersonalityAt(World, R, EPersonalityAxis::Sociability);
	const FSimLocation* Home = FindLocation(World, R.State.Home);
	V.bNeedsIt = V.Kind == EGroupKind::Secret ? SocNeedsSecret(World, R) : Home && Home->Money < SocPurse(World, *Home);
	return GroupGain(V);
}

bool SocietyOn(const FSimWorld& World) { return World.Society.bEnabled && World.bDailyLifeEnabled && LordOn(World) && RealmRuled(World); }

void SocietyMeeting(FSimWorld& World, FNpcId A, FNpcId B)
{
	if (!SocietyOn(World) || !World.bSocietySeeded) { return; }
	const FNpcRecord* R = SocLive(World, A);
	const FNpcRecord* O = SocLive(World, B);
	if (!R || !O || !SocAdult(World, *R) || !SocAdult(World, *O)) { return; }
	const int32 Today = SocToday(World);
	const int32 Drive = World.Society.Groups.FoundPerMille / 5 * (100 + PersonalityAt(World, *R, EPersonalityAxis::Sociability)) / 100;
	if (SocDraw(World, 5, A.Value, (uint64)Today * 1000003ull + B.Value) >= Drive) { return; }   // la plupart du temps, on parle d'autre chose
	// 1) Il parle a l'autre d'un groupe dont il est. D'une societe secrete, seulement a un ami sur.
	const TArray<FSimMember> Mine(MembershipsOf(World, A));
	for (const FSimMember& M : Mine)
	{
		const FSimGroup* G = FindGroup(World, M.Group);
		if (!G || G->Kind == (uint8)EGroupKind::Band || G->Kind == (uint8)EGroupKind::Adventurers || G->Kind == (uint8)EGroupKind::Branch) { continue; }
		if (G->Kind == (uint8)EGroupKind::Secret && GetOpinion(World, A, B, World.Now) < 40) { continue; }
		const uint32 Id = G->Id;
		const bool bSecret = G->Kind == (uint8)EGroupKind::Secret;
		if (SocTryJoin(World, B, Id)) { if (bSecret) { WitnessFact(World, A, EFactType::JoinedSecret, B, Id); } return; }
	}
	// 2) Ou il pense a en fonder un, avec ceux qu'il connait. Jamais une recherche dans tout le village.
	if (PersonalityAt(World, *R, EPersonalityAxis::Ambition) + PersonalityAt(World, *R, EPersonalityAxis::Sociability) < 40) { return; }
	TArray<FNpcId> Known;
	FriendCandidates(World, A, Known);
	Known.AddUnique(B);
	const FSimFaith* F = FaithOf(World, *R);
	auto Has = [&World](EGroupKind Kind, uint8 School) { return World.Groups.ContainsByPredicate([Kind, School](const FSimGroup& G) { return G.Kind == (uint8)Kind && G.School == School; }); };
	if (SocNeedsSecret(World, *R) && !Has(EGroupKind::Secret, 0)) { if (SocFound(World, EGroupKind::Secret, 0, A, Known, 0)) { return; } }
	if (SocIsCraft(World, SocJobOf(*R)) && !Has(EGroupKind::Craft, (uint8)SocJobOf(*R))) { if (SocFound(World, EGroupKind::Craft, (uint8)SocJobOf(*R), A, Known, 0)) { return; } }
	if (F && F->School != 0 && !Has(EGroupKind::Brotherhood, F->School)) { if (SocFound(World, EGroupKind::Brotherhood, F->School, A, Known, 0)) { return; } }
	if (R->GetAgeYears(World.Now) >= 45 && PersonalityAt(World, *R, EPersonalityAxis::Discipline) >= 30 && !Has(EGroupKind::School, 0)) { SocFound(World, EGroupKind::School, 0, A, Known, 0); }
}

bool GuildAllowsShop(FSimWorld& World, const FNpcRecord& Who, const FSimJobDef& Job)
{
	if (!SocietyOn(World)) { return true; }
	const FSimGroup* G = World.Groups.FindByPredicate([&Job](const FSimGroup& X) { return X.Kind == (uint8)EGroupKind::Craft && X.School == (uint8)Job.Id.Value; });
	if (!G || GroupOf(World, Who.Identity.Id, EGroupKind::Craft) == G->Id) { return true; }
	if (!G->Head.IsValid() || GetOpinion(World, G->Head, Who.Identity.Id, World.Now) >= 20) { return true; }
	++World.GroupStats.Refused;                                   // la porte est fermee
	return false;
}

int32 GuildQualityPerMille(const FSimWorld& World, const FNpcRecord& Who) { return SocietyOn(World) && GroupOf(World, Who.Identity.Id, EGroupKind::Craft) != 0 ? SocOne + World.Society.Groups.QualityBonus : SocOne; }
int32 GuildFloorPerMille(const FSimWorld& World, const FNpcRecord& Seller) { return SocietyOn(World) && GroupOf(World, Seller.Identity.Id, EGroupKind::Craft) != 0 ? World.Society.Groups.PriceFloorPerMille : 0; }

void SecretMatesOf(const FSimWorld& World, FNpcId Npc, TArray<FNpcId>& Out)
{
	// Un anneau : chacun connait celui d'avant, celui d'apres, et un troisieme plus loin. Il ne sait pas combien ils sont.
	const uint32 Group = GroupOf(World, Npc, EGroupKind::Secret);
	if (Group == 0) { return; }
	TArray<FNpcId> All;
	MembersOf(World, Group, All);
	const int32 N = All.Num(), At = All.IndexOfByKey(Npc);
	for (const int32 Step : { 1, N - 1, N / 2 })
	{
		const FNpcId Other = N > 1 ? All[(At + Step) % N] : Npc;
		if (Other != Npc && Out.Num() < World.Society.Groups.CellKnows) { Out.AddUnique(Other); }
	}
}

FNpcId SecretHelper(const FSimWorld& World, FNpcId Fugitive)
{
	if (!SocietyOn(World)) { return FNpcId(); }
	TArray<FNpcId> Mates;
	SecretMatesOf(World, Fugitive, Mates);
	if (Mates.Num() > 0) { return Mates[0]; }
	for (const FSimMember& M : World.Members)
	{
		const FSimGroup* G = FindGroup(World, M.Group);
		if (G && G->Kind == (uint8)EGroupKind::Secret && GetOpinion(World, M.Npc, Fugitive, World.Now) >= 20) { return M.Npc; }
	}
	return FNpcId();
}

FString GroupPast(const FSimWorld& World, const FSimGroup& G)
{
	static const TCHAR* Why[] = { TEXT("apres un hiver trop long"), TEXT("apres un incendie"), TEXT("pour enterrer leurs morts dignement"), TEXT("parce qu'un marchand les avait trompes"), TEXT("un soir de moisson"), TEXT("quand la riviere avait tout pris") };
	const int32 Year = SimCalendar::ToDate((FSimTime)G.SinceDay * SimTime::Day).Year;
	return FString::Printf(TEXT("%s, fondee en l'an %d %s"), GroupKindName((EGroupKind)G.Kind), Year, Why[SocDraw(World, 6, G.Id, (uint64)G.SinceDay, UE_ARRAY_COUNT(Why) - 1)]);
}

void SocietyVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!SocietyOn(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Society);
	if (!World.bSocietySeeded)
	{
		if (!World.Cult.bSeeded && FaithRuled(World)) { return; }  // demain : la foi de chacun d'abord
		World.bSocietySeeded = true;
		SocSeed(World);
	}
	if (Date.DayOfMonth == 2) { SocMonth(World); }
	if (SocToday(World) % 7 == 3) { SocVital(World); }
	AssemblyVillageDay(World, Date);
	BondageVillageDay(World, Date);
}

void SyncBands(FSimWorld& World)
{
	// Qui n'est plus au camp sort de la bande. Puis chacun entre dans celle de son camp, dans l'ordre des hors-la-loi.
	TArray<FSimMember> Gone;
	for (const FSimMember& M : World.Members)
	{
		const FSimGroup* G = FindGroup(World, M.Group);
		if (!G || G->Kind != (uint8)EGroupKind::Band) { continue; }
		const FSimOutlaw* O = FindOutlaw(World, M.Npc);
		if (!O || !O->Camp.IsValid() || O->Camp != G->Place) { Gone.Add(M); }
	}
	for (const FSimMember& M : Gone) { LeaveGroup(World, M.Npc, M.Group); }
	for (const FSimOutlaw& O : World.Outlaws)
	{
		if (!O.Camp.IsValid() || GroupOf(World, O.Npc, EGroupKind::Band) != 0) { continue; }
		const FSimGroup* At = FindGroupAt(World, EGroupKind::Band, O.Camp);
		const uint32 Id = At ? At->Id : AddGroup(World, NewGroupId(World), EGroupKind::Band, O.Npc, O.Camp).Id;
		JoinGroup(World, O.Npc, Id);
	}
}

void ResetSociety(FSimWorld& World)
{
	World.Groups.Empty(); World.Members.Empty(); World.LastGroup = 0; World.bSocietySeeded = false; World.JobEmptySince.Empty();
	World.Assembly = FSimAssembly(); World.Bonds.Empty(); World.Ranks.Empty(); World.RankYear = 0;
}

void SerializeSocietyBlock(FArchive& Ar, FSimWorld& World)
{
	if (Ar.IsLoading()) { ResetSociety(World); }
	SerializeGroupBlock(Ar, World);
	SerializeAssembly(Ar, World.Assembly);
	Ar << World.bSocietySeeded << World.JobEmptySince << World.Bonds << World.Ranks << World.RankYear;
}

int64 SocietyMoney(const FSimWorld& World) { return GroupMoney(World) + World.Assembly.WatchMoney + HiddenMoney(World); }
bool ValidateSociety(const FSimWorld& World, FString& OutError) { return ValidateGroups(World, OutError) && ValidateAssembly(World, OutError) && ValidateBonds(World, OutError) && ValidateRanks(World, OutError); }
FString DescribeSociety(const FSimWorld& World) { return DescribeGroups(World) + TEXT("\n") + DescribeAssembly(World) + TEXT("\n") + DescribeRanks(World) + TEXT("\n") + DescribeBondage(World); }
