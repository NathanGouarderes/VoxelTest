#include "Sim/SimWorld.h"
#include "Sim/SimSocial.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"
#include "Random/SimSeed.h"
#include "Sim/SimArchive.h"
#include "Serialization/CustomVersion.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimWorld, Log, All);

namespace
{
	// Noms propres a ce fichier : en unity build, deux "Years" en namespace anonyme entreraient en collision.
	constexpr FSimTime SimYears(int64 N) { return N * SimTime::Year; }
	constexpr FSimTime SimDays(int64 N) { return N * SimTime::Day; }

	// Le 1er janvier qui suit Now (suppose Now >= 0 : la division entiere tronque vers zero).
	FSimTime SimNextNewYear(FSimTime Now) { return (Now / SimTime::Year + 1) * SimTime::Year; }

	// --- Format de sauvegarde du MONDE (distinct de celui de la population) ---
	const FGuid SimWorldSaveGuid(0x7C41A2E9, 0x15F84D63, 0xB2C09E57, 0x4A6D18F3);   // genere le tien
	enum ESimWorldSaveVersion : int32
	{
		SimWorldInitial = 0,
		SimWorldSocial = 1,                                   // + Opinions, Memories
		SimWorldPlaces = 2,                                   // + Locations
		SimWorldDailyLife = 3,                                // + vie quotidienne, joueurs, types de lieux, stocks, compteurs
		SimWorldLand = 4,                                     // + parcelles des foyers, cellules creusees
		SimWorldFarm = 5,                                     // + soles, eau du sol, bourses des lieux, bouches, bilans annuels
		SimWorldTenure = 6,                                   // + tenure des parcelles, champart, friches, raisons des choix
		SimWorldBelief = 7,                                   // + croyances des foyers sur la terre, clients de la taverne
		SimWorldMind = 8,                                     // + habitudes et projets (esprits), travaux laisses en plan
		SimWorldEmotion = 9,                                  // + emotions, marques de vie, phobies, ruptures, cimetiere
		SimWorldBond = 10,                                    // + rencontres du jour (plafond par personne, paires deja vues)
		SimWorldCouple = 11,                                  // + services, frequentations, dots, couples en difficulte, choix
		SimWorldFamily = 12,                                  // + maladies, immunites, naissances repoussees, filiations, gardiens, apprentis, heritages
		SimWorldTalk = 13,                                    // + carnets de faits, pardons, ce qui a ete dit
		SimWorldCrime = 14,                                   // + morts pas encore decouvertes, griefs
		SimWorldJustice = 15,                                 // + indices, prevot, affaires, peines
		SimWorldOutlaw = 16,                                  // + hors-la-loi, argent parti
		SimWorldCraft = 17,                                   // + ce qui s'use dans les maisons
		SimWorldMarket = 18,                                  // + dettes
		SimWorldLord = 19,                                    // + le seigneur, la crise, le pays
		SimWorldTowns = 20,                                   // + les autres villes, les voyages
		SimWorldPlayerTrade = 21,                             // + marchandages, taches, prets et ateliers des joueurs
		SimWorldFaith = 22,                                   // + la foi de chacun, le lieu sacre
		SimWorldRealm = 23,                                   // + les pays, les lois, les cours
		SimWorldSociety = 24,                                 // + les groupes, l'assemblee, les rangs, la servitude
		SimWorldLegend = 25,                                  // + l'energie, les legendes, les branches, les fetes. Jamais la vraie force
		SimWorldSeen = 26,                                    // + ce que chaque joueur a entendu dire
		SimWorldDisaster = 27,                                // + les trous, les batiments abimes, les ensevelis, les reactions
		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
		SimWorldLatestPlusOne,
		SimWorldLatest = SimWorldLatestPlusOne - 1
	};
	FCustomVersionRegistration GRegisterSimWorldSaveVersion(SimWorldSaveGuid, SimWorldLatest, TEXT("SimWorldSaveVersion"));
	constexpr uint32 SimWorldMagic = 0x53494D57;                   // "SIMW"

	// --- Outils ---
	// Tout le hasard d'un evenement vient d'ICI. La cle dit ce que l'evenement EST : son type, ses personnes, sa date.
	// Jamais son Seq : c'est un compteur commun a tout le village, donc une seule naissance de plus changeait le sort de tous.
	// Seq ne sert plus qu'a departager deux evenements a la meme seconde et a reconnaitre un evenement perime.
	FSimRandom EventStream(const FSimWorld& W, const FSimEvent& E)
	{
		uint64 Key = SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::Event), (uint64)E.Type);
		Key = SimSeed::Combine(Key, E.Primary.Value);
		Key = SimSeed::Combine(Key, E.Secondary.Value);
		return FSimRandom(SimSeed::Combine(Key, (uint64)E.Time));
	}

	FSimRandom InitStream(const FSimWorld& W, FNpcId Id)          // programmation initiale d'un habitant genere
	{
		return FSimRandom(SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::InitSchedule), Id.Value));
	}

	int32 AgeYearsAt(const FNpcRecord& R, FSimTime Now)           // pour un VIVANT
	{
		return (int32)((Now - R.Identity.BirthTime) / SimTime::Year);
	}

	bool HasLivingSpouse(const FSimWorld& W, const FNpcRecord& R)
	{
		if (!R.State.Spouse.IsValid())
		{
			return false;
		}
		const FNpcRecord* Spouse = W.FindNpc(R.State.Spouse);
		return Spouse && IsBelievedAlive(W, *Spouse);             // veuf = celibataire de fait ; mais il faut le savoir (phase 9)
	}

	bool AreCloseKin(const FNpcRecord& A, const FNpcRecord& B)
	{
		const FNpcId IdA = A.Identity.Id;
		const FNpcId IdB = B.Identity.Id;
		if (IdA == IdB) return true;                                                     // soi-meme
		if (A.Identity.Father == IdB || A.Identity.Mother == IdB) return true;           // B est parent de A
		if (B.Identity.Father == IdA || B.Identity.Mother == IdA) return true;           // A est parent de B
		const bool bSameFather = A.Identity.Father.IsValid() && A.Identity.Father == B.Identity.Father;
		const bool bSameMother = A.Identity.Mother.IsValid() && A.Identity.Mother == B.Identity.Mother;
		return bSameFather || bSameMother;                                                // freres et soeurs
	}

	bool SimIsAlive(const FSimWorld& W, FNpcId Id)
	{
		const FNpcRecord* R = W.FindNpc(Id);
		return R != nullptr && R->State.bAlive;
	}

	// Renvoie la POSITION de la ligne : les souvenirs y font reference.
	int32 AddChronicle(FSimWorld& W, EChronicleType Type, FNpcId A, FNpcId B = FNpcId())
	{
		FChronicleEntry Entry;
		Entry.Time = W.Now;
		Entry.Type = Type;
		Entry.A = A;
		Entry.B = B;
		return W.Chronicle.Add(Entry);
	}

	// --- Programmation ---
	void ScheduleDeath(FSimWorld& W, const FNpcRecord& R)
	{
		const FSimTime When = DrawFutureDeath(W.Params, R.Identity.Seed, R.Identity.BirthTime, W.Now);
		ScheduleEvent(W, When, ESimEventType::Death, R.Identity.Id);
	}

	void ScheduleFirstMarriageAttempt(FSimWorld& W, const FNpcRecord& R, FSimRandom& Rng)
	{
		const FSimTime Adult = R.Identity.BirthTime + SimYears(W.Rules.MinMarriageAgeYears);
		const FSimTime When = (Adult >= W.Now)
			? Adult + Rng.RangeInt(0, SimYears(W.Rules.FirstAttemptSpreadYears))   // un enfant : a sa majorite, etale
			: W.Now + Rng.RangeInt(0, SimYears(1));                                // un adulte : dans l'annee, etale
		if (When - R.Identity.BirthTime > SimYears(W.Rules.MaxMarriageAgeYears))
		{
			return;                                                // trop age pour chercher : rien a programmer
		}
		// Phase 8 : la frequentation retarde les noces, la recherche commence donc plus tot (jamais avant 18 ans).
		const FSimTime Start = CoupleOn(W) ? FMath::Max3(W.Now, Adult, When - SimDays(W.Couple.LeadDays)) : When;
		ScheduleEvent(W, Start, ESimEventType::MarriageAttempt, R.Identity.Id);
	}

	void ScheduleCoupleBirths(FSimWorld& W, const FNpcRecord& Father, const FNpcRecord& Mother,
		FSimTime From, int32 AlreadyBorn, FSimRandom& Rng)
	{
		const FPopulationGenParams& P = W.Params;
		const FSimTime Start = FMath::Max3(From,
			Mother.Identity.BirthTime + SimYears(P.MotherMinAgeAtBirthYears),
			Father.Identity.BirthTime + SimYears(P.FatherMinAgeAtBirthYears));
		const FSimTime End = Mother.Identity.BirthTime + SimYears(P.MotherMaxAgeAtBirthYears);
		// Pas de morts futures ici : elles sont dans la file. Une naissance posterieure s'annulera a l'execution.
		const int32 Wanted = FMath::Max(0, (int32)Rng.RangeInt(0, W.Rules.MaxChildrenPerCouple) - AlreadyBorn);

		TArray<FSimTime> Births;
		const int32 Count = PlaceBirths(Rng, Start, End, SimYears(P.MinBirthGapYears), Wanted, Births);
		for (int32 i = 0; i < Count; ++i)
		{
			ScheduleEvent(W, Births[i], ESimEventType::Birth, Mother.Identity.Id, Father.Identity.Id);
		}
	}

	// --- Les executeurs : chacun verifie d'abord que l'evenement a encore un sens ---
	// Ce qui se passe vraiment, su ou non. Appelee par KillNpc seulement.
	void ApplyDeath(FSimWorld& W, const FNpcId DeadId)
	{
		FNpcRecord* R = W.FindNpc(DeadId);
		R->State.bAlive = false;
		R->State.DeathTime = W.Now;
		// Spouse INCHANGE : c'est l'historique. Ses evenements futurs s'annuleront tout seuls.
		R = nullptr;
		LeaveDailyLife(W, DeadId);                                // libere sa place a la forge, efface son activite
		HoardOnDeath(W, DeadId);                                  // phase 10C : l'argent qu'il avait enterre
	}

	// Ce que les autres en apprennent. Appelee par KillNpc (mort connue) ou RevealDeath, une seule fois par mort.
	void ApplyDeathKnown(FSimWorld& W, const FNpcId DeadId, EChronicleType Cause)
	{
		const FNpcRecord* R = W.FindNpc(DeadId);

		// On copie les Id : la suite n'utilise plus R (plus de pointeur garde a travers des appels).
		const FNpcId SpouseId = R->State.Spouse;
		const FNpcId FatherId = R->Identity.Father;
		const FNpcId MotherId = R->Identity.Mother;
		R = nullptr;

		const int32 DeathEntry = AddChronicle(W, Cause, DeadId);
		EmotionOnDeath(W, DeadId, Cause == EChronicleType::Famine);   // le deuil : la seule porte des emotions de la mort
		const FSocialRules& S = W.Social;

		// Le conjoint ACTUEL (lien reciproque, vivant) se souvient de sa mort.
		if (SpouseId.IsValid())
		{
			const FNpcRecord* Spouse = W.FindNpc(SpouseId);
			if (Spouse && Spouse->State.bAlive && Spouse->State.Spouse == DeadId)
			{
				AddMemory(W, SpouseId, DeathEntry, EMemoryRelation::Spouse,
					S.DeathOfSpouseImportance, SimYears(S.DeathOfSpouseFadeYears));
			}
		}
		// Ses enfants vivants : "mon parent est mort". AddMemory ne touche pas ChildrenByParent : pointeur sur.
		if (const TArray<uint32>* Children = W.ChildrenByParent.Find(DeadId.Value))
		{
			for (const uint32 ChildValue : *Children)
			{
				FNpcId ChildId;
				ChildId.Value = ChildValue;
				if (SimIsAlive(W, ChildId))
				{
					AddMemory(W, ChildId, DeathEntry, EMemoryRelation::Parent,
						S.DeathOfParentImportance, SimYears(S.DeathOfParentFadeYears));
				}
			}
		}
		// Ses parents vivants : "mon enfant est mort".
		const FNpcId Parents[2] = { FatherId, MotherId };
		for (const FNpcId& ParentId : Parents)
		{
			if (ParentId.IsValid() && SimIsAlive(W, ParentId))
			{
				AddMemory(W, ParentId, DeathEntry, EMemoryRelation::Child,
					S.DeathOfChildImportance, SimYears(S.DeathOfChildFadeYears));
			}
		}
		TalkOnDeath(W, DeadId);                                   // phase 8 : la maison et la famille le savent ; il emporte ses secrets
		CoupleOnDeath(W, DeadId, SpouseId);                       // phase 8 : fin d'une frequentation, veuvage
		HealthOnDeath(W, DeadId);
		InjuryOnDeath(W, DeadId);
		if (DeadId == W.Domain.Head && Cause == EChronicleType::Killing && SocietyOn(W)) { ++W.Assembly.Overthrows[(int32)EOverthrow::Murder]; W.Assembly.OverthrowDay = (int32)(W.Now / SimTime::Day); }
		BondageOnDeath(W, DeadId);                                // phase 11C : un testament libere, ou un heritier reprend le contrat
		FamilyOnDeath(W, DeadId, (uint8)Cause);                   // phase 8 : l'heritage, avant que la maison vide aille a la halle
	}

	void ExecuteMarriageAttempt(FSimWorld& W, const FSimEvent& E, FSimRandom& Rng)
	{
		if (CoupleOn(W)) { CoupleSeek(W, E.Primary, Rng); return; }   // phase 8, au present : il cherche quelqu'un a frequenter
		FNpcRecord* Seeker = W.FindNpc(E.Primary);
		if (!Seeker || !Seeker->State.bAlive || Seeker->Identity.Kind != ENpcKind::Npc || HasLivingSpouse(W, *Seeker))
		{
			return;                                                // mort ou deja marie : caduc
		}
		const int32 SeekerAge = AgeYearsAt(*Seeker, W.Now);
		if (SeekerAge < W.Rules.MinMarriageAgeYears || SeekerAge > W.Rules.MaxMarriageAgeYears)
		{
			return;
		}

		const ENpcSex WantedSex = (Seeker->Identity.Sex == ENpcSex::Male) ? ENpcSex::Female : ENpcSex::Male;
		TArray<int32> Candidates;
		for (int32 i = 0; i < W.Population.Num(); ++i)            // ordre du TABLEAU : deterministe
		{
			const FNpcRecord& C = W.Population[i];
			if (!C.State.bAlive || C.Identity.Sex != WantedSex) continue;
			if (C.Identity.Kind != ENpcKind::Npc) continue;       // un personnage joueur n'est pas marie par la simulation
			const int32 Age = AgeYearsAt(C, W.Now);
			if (Age < W.Rules.MinMarriageAgeYears || Age > W.Rules.MaxMarriageAgeYears) continue;
			if (HasLivingSpouse(W, C)) continue;
			if (FMath::Abs(C.Identity.BirthTime - Seeker->Identity.BirthTime) > SimYears(W.Rules.MaxSpouseAgeGapYears)) continue;
			if (AreCloseKin(*Seeker, C)) continue;
			Candidates.Add(i);
		}

		if (Candidates.Num() == 0)
		{
			const FSimTime Retry = W.Now + SimDays(Rng.RangeInt(W.Rules.RetryMinDays, W.Rules.RetryMaxDays));
			ScheduleEvent(W, Retry, ESimEventType::MarriageAttempt, E.Primary);
			return;
		}

		const FNpcId PartnerId = W.Population[Candidates[(int32)Rng.RangeInt(0, Candidates.Num() - 1)]].Identity.Id;
		MarryCouple(W, E.Primary, PartnerId, Rng);
	}

	void ExecuteBirth(FSimWorld& W, const FSimEvent& E, FSimRandom& Rng)
	{
		const FNpcRecord* Mother = W.FindNpc(E.Primary);
		const FNpcRecord* Father = W.FindNpc(E.Secondary);
		if (!Mother || !Father || !Mother->State.bAlive || !Father->State.bAlive)
		{
			return;                                                // un parent est mort : la naissance n'a pas lieu
		}
		if (!CoupleMayHaveChild(W, *Mother, *Father)) { return; }  // phase 8 : ils vivent separes, ou leur mariage est annule
		if (!FamilyBirthNow(W, E.Primary, E.Secondary)) { return; }   // phase 8 : repoussee (dispute, faim, maladie)

		// Allocation de l'Id : foyers "virtuels" au-dela des foyers generes, 32 membres chacun.
		if (W.NextBirthMember >= NpcIdLayout::MaxMembers)
		{
			++W.NextBirthHousehold;
			W.NextBirthMember = 0;
		}
		if (W.NextBirthHousehold >= NpcIdLayout::MaxHouseholds)
		{
			UE_LOG(LogSimWorld, Error, TEXT("Ville %u : espace d'identifiants plein, naissance annulee"), W.Params.TownId);
			return;
		}
		const FNpcId Id = MakeNpcId(W.Params.TownId, W.NextBirthHousehold, W.NextBirthMember);
		++W.NextBirthMember;

		const uint64 Seed = SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::Newborn), Id.Value);
		const FNpcId MotherId = Mother->Identity.Id;
		const FNpcId FatherId = Father->Identity.Id;

		// Construire l'enfant PENDANT que Mother et Father pointent encore dans le tableau.
		FNpcRecord Child = BuildNewborn(W.Params, Id, Seed, W.Now, *Father, *Mother);
		Child.State.Home = Mother->State.Home;                     // il nait chez sa mere
		Child.State.CurrentLocation = Child.State.Home;

		// A partir de cet Add, le tableau peut etre realloue : Mother et Father ne sont plus valides.
		const int32 Index = W.Population.Add(MoveTemp(Child));
		Mother = nullptr;
		Father = nullptr;
		W.IndexById.Add(Id.Value, Index);
		CoupleNoteBorn(W, Index);                                  // phase 8 : index des ages
		W.ChildrenByParent.FindOrAdd(MotherId.Value).Add(Id.Value);   // meme ordre que RebuildSocialIndex
		W.ChildrenByParent.FindOrAdd(FatherId.Value).Add(Id.Value);

		const FNpcRecord& Born = W.Population[Index];              // reference valide : plus aucun Add jusqu'a la fin
		ScheduleDeath(W, Born);
		ScheduleFirstMarriageAttempt(W, Born, Rng);
		const int32 BirthEntry = AddChronicle(W, EChronicleType::Birth, Id, MotherId);

		const FSocialRules& S = W.Social;
		AddMemory(W, MotherId, BirthEntry, EMemoryRelation::Child, S.ChildBirthImportance, SimYears(S.ChildBirthFadeYears));
		AddMemory(W, FatherId, BirthEntry, EMemoryRelation::Child, S.ChildBirthImportance, SimYears(S.ChildBirthFadeYears));
		EmotionNoteNewborn(W, Id);                                 // ses valeurs de naissance (parents deja calcules)

		// Vie quotidienne allumee : le nouveau-ne recoit sa premiere activite. Flux derive de SON Id :
		// il ne consomme aucun tirage du flux Rng de l'evenement.
		if (W.bDailyLifeEnabled)
		{
			FSimRandom DailyRng(SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::DailyLifeStart), Id.Value));
			StartNextActivity(W, Id, DailyRng);
		}
		EmotionOnBirth(W, Id);                                     // apres tout le reste : une rupture d'un parent ne touche plus Population
		TalkOnBirth(W, Id, MotherId, FatherId);                    // phase 8 : la nouvelle
		FamilyAfterBirth(W, Id);                                   // phase 8 : filiation, risque de la mere
		AskFeast(W, EFeast::Birth, Id);                            // phase 11D
	}

	// Menage annuel : retire ce qui ne sert plus, met a jour les metiers, se reprogramme.
	void ExecuteHousekeeping(FSimWorld& W, FSimRandom& Rng)
	{
		CompactSocial(W);
		RankNewYear(W);                                            // phase 11C : qui monte, qui tombe
		FamilyNewYear(W);                                          // phase 8 : apprentis et valeurs, AVANT les embauches
		AssignJobs(W, Rng);
		// Un nouveau paysan a besoin d'une terre. En vie quotidienne, il la cherche a son jour de la saison (ReconsiderLand) :
		// tout le village le meme jour serait un a-coup.
		if (!W.bDailyLifeEnabled) { AssignParcels(W); }
		EmotionNewYear(W);                                         // les habitudes de l'annee deviennent caractere
		ScheduleEvent(W, W.Now + SimTime::Year, ESimEventType::Housekeeping, FNpcId());
	}
}

// =====================================================================
//  API
// =====================================================================
void RebuildIndex(FSimWorld& World)
{
	World.IndexById.Reset();
	World.IndexById.Reserve(World.Population.Num());
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		World.IndexById.Add(World.Population[i].Identity.Id.Value, i);
	}
}

uint64 ScheduleEvent(FSimWorld& World, FSimTime Time, ESimEventType Type, FNpcId Primary, FNpcId Secondary)
{
	check(Time >= World.Now);                                      // jamais dans le passe
	FSimEvent Event;
	Event.Time = Time;
	Event.Seq = World.NextEventSeq++;
	Event.Type = Type;
	Event.Primary = Primary;
	Event.Secondary = Secondary;
	World.EventHeap.HeapPush(Event, FSimEventEarlier());
	return Event.Seq;                                              // 64 bits : jamais tronque
}

void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params, const FSimRules& Rules,
	uint32 NumHouseholds, const FSimWorldConfig& Config)
{
	World = FSimWorld();                                           // repart d'un monde vide
	World.Params = Params;
	World.Rules = Rules;
	World.Social = Config.Social;
	World.Town = Config.Town;
	World.Jobs = Config.Jobs;
	World.DailyLife = Config.DailyLife;
	World.Catalog = Config.Catalog;
	World.LandRules = Config.LandRules;
	World.Land = Config.Land;
	World.Farm = Config.Farm;
	World.Economy = Config.Economy;
	World.Tenure = Config.Tenure;
	World.Belief = Config.Belief;
	World.Mind = Config.Mind;
	World.Emotion = Config.Emotion;
	World.Bond = Config.Bond;
	World.Service = Config.Service;
	World.Couple = Config.Couple;
	World.Health = Config.Health;
	World.Family = Config.Family;
	World.Talk = Config.Talk;
	World.Conflict = Config.Conflict;
	World.Justice = Config.Justice;
	World.Outlaw = Config.Outlaw;
	World.Players = Config.Players;
	World.Craft = Config.Craft;
	World.Beasts = Config.Beasts;
	World.Trade = Config.Trade;
	World.Market = Config.Market;
	World.Hire = Config.Hire;
	World.Lord = Config.Lord;
	World.CrisisRules = Config.Crisis;
	World.MintRules = Config.Mint;
	World.School = Config.School;
	World.TownRules = Config.OtherTowns;
	World.JourneyRules = Config.Journey;
	World.Adventure = Config.Adventure;
	World.FaithRules = Config.Faith;
	World.RealmRules = Config.Realm;
	World.Society = Config.Society;
	World.LegendRules = Config.Legend;
	World.FeastRules = Config.Feast;
	World.Disaster = Config.Disaster;
	World.LegendBook = Config.Legends.IsValid() ? Config.Legends : LoadDefaultLegends();
	if (!Config.Country.IsNone()) { World.Country = Config.Country; }
	World.Schools = Config.Schools;
	World.TownSeeds = Config.TownSeeds;
	World.Countries = Config.Countries;
	World.WorldSeed = Params.WorldSeed;
	World.Now = Params.Now;
	if (!World.Schools.IsValid()) { World.Schools = LoadDefaultSchools(); }
	World.Weather = Config.Weather.IsValid() ? Config.Weather : MakeShared<FSimSimpleWeather>(World.WorldSeed);
	World.SoilWaterTenthMm = ReplaySoilWater(World);

	GenerateTown(Params, NumHouseholds, World.Population);
	// Phase 10C : un foyer de plus, tire comme les autres. Il est le DERNIER : aucun Id existant ne bouge.
	const int32 FirstNoble = World.Population.Num();
	const bool bNoble = World.Lord.bEnabled && World.Market.bEnabled && World.Market.bStalls && World.Craft.bEnabled && World.Catalog.IsValid() && NumHouseholds > 0 && NumHouseholds < NpcIdLayout::MaxHouseholds;
	if (bNoble) { GenerateHousehold(Params, NumHouseholds, World.Population); }
	World.NextBirthHousehold = NumHouseholds + (bNoble ? 1 : 0);   // les naissances commencent apres les foyers generes
	World.NextBirthMember = 0;
	RebuildIndex(World);

	// Lieux, liens derives, metiers : avant la programmation (qui n'en depend pas, mais l'ordre reste lisible).
	BuildPlaces(World);
	for (int32 i = FirstNoble; i < World.Population.Num() && !World.Domain.Home.IsValid(); ++i) { World.Domain.Home = World.Population[i].State.Home; }   // avant les metiers : un noble n'en prend pas
	RebuildSocialIndex(World);
	{
		FSimRandom JobRng(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::JobAssignment), 0));
		AssignJobs(World, JobRng);
	}
	RebuildLandDerived(World);
	AssignParcels(World);                                          // apres les metiers : seuls les foyers de paysans ont un champ
	EnsureCemetery(World);                                         // phase 7 : APRES les champs, sur une cellule libre ; les parcelles ne changent pas
	EnsureLord(World, World.Domain.Home);
	ApplyCountry(World);
	ApplyFaithRules(World);

	// Economie (si un catalogue est fourni) : indices resolus, puis stocks de depart et compteurs.
	RebuildDailyLifeDerived(World);
	if (World.Catalog.IsValid())
	{
		World.CatalogFingerprint = World.Catalog->Fingerprint;
		SeedInitialStocks(World);
	}
	World.InitialMoneyTotal = TotalMoney(World);                   // reference de l'invariant "argent constant", bourses comprises
	RebuildEmotionDerived(World);                                  // valeurs de naissance de tout le village
	RebuildBondDerived(World);                                     // phase 8 : voisins (aucun lien encore : l'histoire n'en cree pas)
	RebuildCoupleDerived(World);                                   // phase 8 : index des ages

	// Nombre d'enfants par mere, en UN seul parcours. Le TMap ne sert qu'a des recherches,
	// jamais a un parcours : son ordre n'influence donc aucune decision.
	TMap<uint32, int32> ChildrenOfMother;
	for (const FNpcRecord& R : World.Population)
	{
		if (R.Identity.Mother.IsValid())
		{
			++ChildrenOfMother.FindOrAdd(R.Identity.Mother.Value);
		}
	}

	for (int32 i = 0; i < World.Population.Num(); ++i)            // ordre du TABLEAU
	{
		const FNpcRecord& R = World.Population[i];                 // aucun Add dans cette boucle : reference sure
		if (!R.State.bAlive)
		{
			continue;
		}
		FSimRandom Rng = InitStream(World, R.Identity.Id);
		ScheduleDeath(World, R);

		if (!HasLivingSpouse(World, R))
		{
			ScheduleFirstMarriageAttempt(World, R, Rng);
		}
		else if (R.Identity.Sex == ENpcSex::Female)               // couple programme UNE fois, cote mere
		{
			const FNpcRecord* Husband = World.FindNpc(R.State.Spouse);
			ScheduleCoupleBirths(World, *Husband, R, World.Now, ChildrenOfMother.FindRef(R.Identity.Id.Value), Rng);
		}
	}

	// Le premier menage : au 1er janvier suivant. Programme EN DERNIER : les Seq des evenements
	// initiaux ne changent pas.
	ScheduleEvent(World, SimNextNewYear(World.Now), ESimEventType::Housekeeping, FNpcId());
}

bool FamilyArrives(FSimWorld& W, FLocationId HomeId, int32& OutPeople)
{
	OutPeople = 0;
	// Deux numeros de foyer : le leur, et un neuf pour les prochaines naissances. Les joueurs descendent par le haut : ne jamais les croiser.
	if (W.NextBirthHousehold + 3 >= W.NextPlayerHousehold || !FindLocation(W, HomeId))
	{
		UE_LOG(LogSimWorld, Warning, TEXT("Ville %u : plus de numeros, personne ne s'installe"), W.Params.TownId);
		return false;
	}
	const uint32 Household = W.NextBirthHousehold + 1;
	W.NextBirthHousehold = Household + 1;
	W.NextBirthMember = 0;
	FPopulationGenParams P = W.Params;
	P.Now = W.Now;                                                 // une famille d'aujourd'hui, pas de l'an un
	const int32 First = W.Population.Num();
	GenerateHousehold(P, Household, W.Population);
	const int32 End = W.Population.Num();
	for (int32 i = First; i < End; ++i)
	{
		FNpcRecord& R = W.Population[i];
		W.IndexById.Add(R.Identity.Id.Value, i);
		if (R.State.bAlive) { R.State.Home = HomeId; R.State.CurrentLocation = HomeId; ++OutPeople; }
	}
	RebuildSocialIndex(W);
	RebuildEmotionDerived(W);
	TMap<uint32, int32> Born;                                      // recherche seulement
	for (int32 i = First; i < End; ++i) { if (W.Population[i].Identity.Mother.IsValid()) { ++Born.FindOrAdd(W.Population[i].Identity.Mother.Value); } }
	for (int32 i = First; i < End; ++i)
	{
		CoupleNoteBorn(W, i);
		const FNpcRecord& R = W.Population[i];                     // aucun Add dans cette boucle
		if (!R.State.bAlive) { continue; }
		FSimRandom Rng = InitStream(W, R.Identity.Id);
		ScheduleDeath(W, R);
		if (!HasLivingSpouse(W, R)) { ScheduleFirstMarriageAttempt(W, R, Rng); }
		else if (R.Identity.Sex == ENpcSex::Female) { ScheduleCoupleBirths(W, *W.FindNpc(R.State.Spouse), R, W.Now, Born.FindRef(R.Identity.Id.Value), Rng); }
	}
	CountMouths(W);
	// Leur bourse vient de l'argent parti avec d'autres : rien n'est cree.
	if (FSimLocation* Home = SimStock::Find(W, HomeId))
	{
		int64& From = TownsOn(W) ? W.Towns[TownNearest(W)].Money : W.MoneyAway;   // phase 10D : ils viennent de quelque part
		const int64 Purse = FMath::Clamp<int64>((int64)W.Economy.StartPursePerMouth * OutPeople * W.MarketLevel / 1000, 0, FMath::Max<int64>(0, From));
		From -= Purse;
		Home->Money += Purse;
	}
	for (int32 i = First; W.bDailyLifeEnabled && i < End; ++i)
	{
		const FNpcId Id = W.Population[i].Identity.Id;
		if (!IsSimulatedNpc(W.Population[i])) { continue; }
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::DailyLifeStart), Id.Value));
		StartNextActivity(W, Id, Rng);
	}
	return OutPeople > 0;
}

void MarryCouple(FSimWorld& W, FNpcId SeekerId, FNpcId PartnerId, FSimRandom& Rng)
{
	FNpcRecord* Seeker = W.FindNpc(SeekerId);
	FNpcRecord* Partner = W.FindNpc(PartnerId);
	if (!Seeker || !Partner || Seeker == Partner) { return; }
	check(AgeYearsAt(*Seeker, W.Now) >= 18 && AgeYearsAt(*Partner, W.Now) >= 18);   // regle absolue : des adultes
	Seeker->State.Spouse = PartnerId;                              // dans les deux sens
	Partner->State.Spouse = SeekerId;
	const int32 MarriageEntry = AddChronicle(W, EChronicleType::Marriage, SeekerId, PartnerId);

	// Aucun Add dans Population jusqu'a la fin : Husband et Wife restent valides.
	const bool bSameSex = Seeker->Identity.Sex == Partner->Identity.Sex;
	FNpcRecord& Husband = (bSameSex || Seeker->Identity.Sex == ENpcSex::Male) ? *Seeker : *Partner;
	FNpcRecord& Wife = (&Husband == Seeker) ? *Partner : *Seeker;
	SettleCouple(W, Husband, Wife);
	if (!bSameSex) { ScheduleCoupleBirths(W, Husband, Wife, W.Now + SimDays(W.Rules.FirstBirthDelayDays), 0, Rng); }
	// La recherche deja programmee du partenaire s'annulera seule : il est marie.

	// Opinions et souvenirs : sans hasard, donc sans effet sur le flux Rng ci-dessus.
	const FSocialRules& S = W.Social;
	AddOpinion(W, SeekerId, PartnerId, EOpinionReason::Married, S.MarriedValue, SimYears(S.MarriedDurationYears));
	AddOpinion(W, PartnerId, SeekerId, EOpinionReason::Married, S.MarriedValue, SimYears(S.MarriedDurationYears));
	AddMemory(W, SeekerId, MarriageEntry, EMemoryRelation::Self, S.MarriageImportance, SimYears(S.MarriageFadeYears));
	AddMemory(W, PartnerId, MarriageEntry, EMemoryRelation::Self, S.MarriageImportance, SimYears(S.MarriageFadeYears));
	EmotionOnMarriage(W, SeekerId, PartnerId);
	TalkOnMarriage(W, SeekerId, PartnerId);
	FaithOnMarriage(W, SeekerId, PartnerId);                   // phase 11A : le moins croyant y pense
	AskFeast(W, EFeast::Wedding, SeekerId);                    // phase 11D
	ConflictOnMarriage(W, SeekerId, PartnerId);                // phase 9 : celui qui aimait l'un des deux
}

bool KillNpc(FSimWorld& World, FNpcId Id, EChronicleType Cause, bool bKnown)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R || !R->State.bAlive) { return false; }                  // annulation paresseuse : une mort programmee peut arriver trop tard
	if (bKnown && FindBuried(World, Id)) { bKnown = false; }       // phase 12A : sous les gravats, personne ne le sait
	ApplyDeath(World, Id);
	BuriedDied(World, Id);
	if (bKnown) { ApplyDeathKnown(World, Id, Cause); return true; }
	HealthOnDeath(World, Id);                                      // un mort n'est plus malade, meme si personne ne le sait
	InjuryOnDeath(World, Id);
	FSimHiddenDeath H;
	H.Npc = Id;
	H.Day = (int32)(World.Now / SimTime::Day);
	H.Cause = (uint8)Cause;
	World.HiddenDeaths.Add(H);
	return true;
}

bool IsDeathHidden(const FSimWorld& World, FNpcId Id)
{
	return World.HiddenDeaths.ContainsByPredicate([Id](const FSimHiddenDeath& H) { return H.Npc == Id; });   // quelques lignes au plus
}

bool RevealDeath(FSimWorld& World, FNpcId Id, FNpcId Finder)
{
	const int32 At = World.HiddenDeaths.IndexOfByPredicate([Id](const FSimHiddenDeath& H) { return H.Npc == Id; });
	if (At == INDEX_NONE) { return false; }                        // vivant, ou deja connu
	const EChronicleType Cause = (EChronicleType)World.HiddenDeaths[At].Cause;
	World.HiddenDeaths.RemoveAt(At);                               // d'abord : a partir d'ici, plus personne ne le croit vivant
	if (Finder.IsValid()) { WitnessFact(World, Finder, EFactType::Death, Id, 0); }
	ApplyDeathKnown(World, Id, Cause);
	return true;
}

void RevealLongAbsences(FSimWorld& World)
{
	const int32 Today = (int32)(World.Now / SimTime::Day);
	while (World.HiddenDeaths.Num() > 0 && Today - World.HiddenDeaths[0].Day >= World.Rules.AbsentDeadDays)   // la plus ancienne d'abord
	{
		RevealDeath(World, World.HiddenDeaths[0].Npc);
	}
}

int32 AdvanceSimTo(FSimWorld& World, FSimTime Target)
{
	check(Target >= World.Now);                                    // on ne remonte jamais le temps
	int32 Executed = 0;
	PumpReactions(World);                                          // phase 12A : ceux qui ont eu peur choisissent a l'heure du danger
	while (World.EventHeap.Num() > 0 && World.EventHeap[0].Time <= Target)
	{
		FSimEvent Event;
		World.EventHeap.HeapPop(Event, FSimEventEarlier(), EAllowShrinking::No);   // pas de reallocation a chaque sortie
		check(Event.Time >= World.Now);
		World.Now = Event.Time;                                    // l'horloge saute a l'evenement

		FSimRandom Rng = EventStream(World, Event);
		switch (Event.Type)
		{
		case ESimEventType::Death:                                                                // deja mort : sans effet
		{
			uint8 Cause = 0;                                   // phase 8 : certaines morts naturelles sont repoussees, pour ne pas compter les morts deux fois
			if (!FamilySpare(World, Event.Primary, Cause)) { KillNpc(World, Event.Primary, (EChronicleType)Cause); }
			break;
		}
		case ESimEventType::MarriageAttempt: ExecuteMarriageAttempt(World, Event, Rng); break;
		case ESimEventType::Birth:           ExecuteBirth(World, Event, Rng);           break;
		case ESimEventType::Housekeeping:    ExecuteHousekeeping(World, Rng);           break;
		case ESimEventType::ActivityEnd:     ExecuteActivityEnd(World, Event, Rng);     break;
		case ESimEventType::VillageDay:      ExecuteVillageDay(World);                  break;
		case ESimEventType::Shock:           ExecuteShock(World);                       break;
		case ESimEventType::Encounter:       ExecuteEncounter(World, Event);            break;
		case ESimEventType::IllnessEnd:      ExecuteIllnessEnd(World, Event.Primary);   break;
		case ESimEventType::InjuryEnd:       ExecuteInjuryEnd(World, Event.Primary);    break;
		case ESimEventType::PlotStep:        ExecutePlotStep(World, Event.Primary);     break;
		case ESimEventType::CorpseFound:     ExecuteCorpseFound(World, Event.Primary, Event.Secondary); break;
		case ESimEventType::TripStep:        ExecuteJourneyStep(World, Event.Primary, Event.Seq); break;
		case ESimEventType::Ceremony:        ExecuteCeremony(World);                    break;
		case ESimEventType::LawArrives:      ExecuteLawArrives(World);                  break;
		case ESimEventType::Assembly:        ExecuteAssembly(World);                    break;
		case ESimEventType::Feast:           ExecuteFeast(World);                       break;
		case ESimEventType::Rescue:          ExecuteRescue(World, Event.Primary);       break;
		case ESimEventType::Brawl:           ExecuteBrawl(World, Event.Primary, Event.Secondary, FLocationId()); break;
		default:                             checkNoEntry();                            break;
		}
		++Executed;
		PumpReactions(World);
	}
	World.Now = Target;                                            // le temps a passe, meme sans evenement
	return Executed;
}

static FArchive& operator<<(FArchive& Ar, FSimHiddenDeath& H) { return Ar << H.Npc << H.Day << H.Cause; }

void SerializeCraftBlock(FArchive& Ar, FSimWorld& World)
{
	Ar << World.HomeNeeds << World.Animals << World.Flocks << World.Commons << World.NextAnimalId;
	Ar << World.HousePlans << World.Shops << World.TownDuties << World.bTradesSeeded;
	// La qualite, a part : le format des lignes de stock n'a pas change depuis la version 3.
	for (FSimLocation& L : World.Locations) { for (FSimStockLine& Line : L.Stock) { Ar << Line.Quality; } }
}

void SerializeMarketBlock(FArchive& Ar, FSimWorld& World)
{
	Ar << World.Debts << World.Pledges << World.MarketLevel << World.Stalls << World.Hires << World.Seekers << World.Wanted;
	// Les biens par leur NOM : l'indice change quand on ajoute une marchandise.
	const FSimCatalog* Cat = World.Catalog.Get();
	auto Good = [&](FGoodIndex& Index)
	{
		FName Name = Ar.IsSaving() && Cat && Index.IsValid() ? Cat->Good(Index).Id : FName();
		SimArchive::SerializeName(Ar, Name);
		if (Ar.IsLoading()) { Index = Cat ? Cat->FindGood(Name) : FGoodIndex(); }
	};
	auto Row = [&](auto& Rows, auto&& Fields)
	{
		int32 N = Rows.Num();
		Ar << N;
		if (Ar.IsLoading()) { Rows.Reset(); Rows.SetNum(FMath::Clamp(N, 0, 1000000)); }
		for (auto& X : Rows) { if (Ar.IsError()) { break; } Good(X.Good); Fields(X); }
		if (Ar.IsLoading()) { Rows.RemoveAll([](const auto& X) { return !X.Good.IsValid(); }); }
	};
	Row(World.Orders, [&](FSimOrder& O) { Good(O.MaterialGood); Ar << O.Client << O.Maker << O.Workshop << O.Price << O.Advance << O.DueDay << O.Quantity << O.Quality << O.State << O.Material; });
	Row(World.Faults, [&](FSimFault& F) { Ar << F.Place << F.Day << F.Value << F.Means; });
	Row(World.Bought, [&](FSimBought& B) { Ar << B.Place << B.Seller << B.Day; });
	if (Ar.IsLoading()) { World.Bought.Sort([](const FSimBought& A, const FSimBought& B) { return A.Place.Value != B.Place.Value ? A.Place.Value < B.Place.Value : A.Good.Value < B.Good.Value; }); }
	int32 Num = World.Sellers.Num();
	Ar << Num;
	if (Ar.IsLoading()) { World.Sellers.Reset(); }
	for (int32 i = 0; i < Num && !Ar.IsError(); ++i)
	{
		FSimSellerPrice P;
		if (Ar.IsSaving()) { P = World.Sellers[i]; }
		Good(P.Good);
		Ar << P;
		if (Ar.IsLoading() && P.Good.IsValid()) { World.Sellers.Add(P); }
	}
	int32 NumGoing = World.Going.Num();
	Ar << NumGoing;
	if (Ar.IsLoading()) { World.Going.Reset(); if (Cat && NumGoing > 0) { World.Going.SetNumZeroed(Cat->Goods.Num()); } }
	for (int32 g = 0; g < NumGoing && !Ar.IsError(); ++g)
	{
		FGoodIndex Index = Ar.IsSaving() ? FGoodIndex::Make(g) : FGoodIndex();
		int32 Price = Ar.IsSaving() ? World.Going[g] : 0;
		Good(Index);
		Ar << Price;
		if (Ar.IsLoading() && Index.IsValid()) { World.Going[Index.Value] = Price; }
	}
	if (Ar.IsLoading()) { World.Sellers.Sort([](const FSimSellerPrice& A, const FSimSellerPrice& B) { return A.Good.Value != B.Good.Value ? A.Good.Value < B.Good.Value : A.Place.Value < B.Place.Value; }); }
}

bool SerializeSimWorld(FArchive& Ar, FSimWorld& World)
{
	uint32 Magic = SimWorldMagic;
	Ar << Magic;
	if (Ar.IsLoading() && Magic != SimWorldMagic)
	{
		Ar.SetError();
		return false;
	}

	int32 Version = 0;
	if (Ar.IsSaving())
	{
		Ar.UsingCustomVersion(SimWorldSaveGuid);
		Version = Ar.CustomVer(SimWorldSaveGuid);
	}
	Ar << Version;
	if (Ar.IsLoading())
	{
		if (Version < 0 || Version > SimWorldLatest)
		{
			Ar.SetError();
			return false;
		}
		Ar.SetCustomVersion(SimWorldSaveGuid, Version, TEXT("SimWorldSaveVersion"));
	}

	Ar << World.WorldSeed;
	Ar << World.Now;
	Ar << World.NextEventSeq;
	Ar << World.NextBirthHousehold;
	Ar << World.NextBirthMember;
	if (!SerializeNpcPopulation(Ar, World.Population))            // garde son propre en-tete de version
	{
		return false;
	}
	Ar << World.EventHeap;                                         // tel quel : un tas recharge a l'identique ressort pareil
	Ar << World.Chronicle;

	// --- Version 1 : opinions et souvenirs ---
	if (Version >= SimWorldSocial)
	{
		Ar << World.Opinions;
		Ar << World.Memories;
	}
	else if (Ar.IsLoading())
	{
		World.Opinions.Empty();                                    // ancienne sauvegarde : tables sociales vides
		World.Memories.Empty();
	}

	// --- Version 2 : lieux ---
	if (Version >= SimWorldPlaces)
	{
		Ar << World.Locations;
	}
	else if (Ar.IsLoading())
	{
		World.Locations.Empty();
	}

	// --- Version 3 : vie quotidienne, joueurs, economie ---
	if (Version >= SimWorldDailyLife)
	{
		Ar << World.bDailyLifeEnabled;
		Ar << World.NextPlayerHousehold;
		Ar << World.NextPlayerMember;
		Ar << World.PlayerCharacters;
		for (FSimLocation& Location : World.Locations)            // le nombre de lieux est deja connu (v2)
		{
			SimArchive::SerializeName(Ar, Location.PlaceType);
			Ar << Location.Stock;
		}
		Ar << World.Ledger;
		Ar << World.InitialMoneyTotal;
		Ar << World.CatalogFingerprint;
		Ar << World.bStocksSeeded;
	}
	else if (Ar.IsLoading())
	{
		World.bDailyLifeEnabled = false;
		World.NextPlayerHousehold = NpcIdLayout::MaxHouseholds - 1;
		World.NextPlayerMember = 0;
		World.PlayerCharacters.Empty();
		World.Ledger.Empty();
		World.InitialMoneyTotal = 0;
		World.CatalogFingerprint = 0;
		World.bStocksSeeded = false;
	}

	// --- Version 4 : la terre. La grille elle-meme n'est PAS ici : elle se recalcule depuis le terrain. ---
	if (Version >= SimWorldFarm) { Ar << World.Parcels; }
	else if (Ar.IsLoading())
	{
		World.Parcels.Empty();
		if (Version >= SimWorldLand) { SkipParcelsV4(Ar); }       // les foyers recoivent plus bas une terre de la nouvelle taille
	}
	if (Version >= SimWorldLand) { Ar << World.LandDamage; }
	else if (Ar.IsLoading()) { World.LandDamage.Empty(); }

	// --- Version 5 : l'annee agricole et les bourses ---
	if (Version >= SimWorldFarm)
	{
		for (FSimLocation& Location : World.Locations)            // le nombre de lieux est deja connu (v2)
		{
			Ar << Location.Money;
			Ar << Location.Mouths;
		}
		Ar << World.SoilWaterTenthMm;
		Ar << World.GrainToFindKg;
		Ar << World.StocksSeededAt;
		Ar << World.FarmYears;
	}
	else if (Ar.IsLoading())
	{
		World.StocksSeededAt = -1;
		World.FarmYears.Empty();
	}

	// --- Version 6 : tenir sa terre. Les parcelles et les bilans sont deja lus : leur nombre est connu. ---
	if (Version >= SimWorldTenure)
	{
		for (FSimParcel& P : World.Parcels)
		{
			Ar << P.HeldSinceDay;
			Ar << P.PrepMinutesLeft;
			Ar << P.Flags;
		}
		for (FSimFarmYear& Y : World.FarmYears) { Ar << Y.RentKg; }
		Ar << World.WildPlots;
		Ar << World.LandChoices;
	}
	else if (Ar.IsLoading())
	{
		World.WildPlots.Empty();                                   // une terre tenue depuis toujours : HeldSinceDay = 0
		World.LandChoices.Empty();
	}

	// --- Version 7 : ce que croient les foyers. Plus ancien : chacun croit ce que racontent les anciens (tire de la graine). ---
	if (Version >= SimWorldBelief)
	{
		Ar << World.HouseBeliefs;
		Ar << World.TavernTalkers;
		Ar << World.TavernNext;
		for (FSimLandChoice& C : World.LandChoices) { SerializeLandChoiceOwn(Ar, C); }   // meme ordre que le tableau lu plus haut
	}
	else if (Ar.IsLoading())
	{
		World.HouseBeliefs.Empty();
		World.TavernTalkers.Empty();
		World.TavernNext = 0;
	}

	// --- Version 8 : habitudes et projets. Plus ancien : des esprits neufs, qui prendront leurs habitudes en quelques jours. ---
	if (Version >= SimWorldMind)
	{
		Ar << World.Minds;
		Ar << World.PausedWork;
	}
	else if (Ar.IsLoading())
	{
		World.Minds.Empty();
		World.PausedWork.Empty();
	}

	// --- Version 9 : emotions. Plus ancien : personne ne ressent rien, aucune vie n'a laisse de trace ; le cimetiere est cree. ---
	if (Version >= SimWorldEmotion)
	{
		Ar << World.Moods;
		Ar << World.LifeMarks;
		Ar << World.Phobias;
		Ar << World.PendingShocks;
		Ar << World.BreakdownLog;
		Ar << World.SeedGuilt;
		Ar << World.HelpedToday;
		Ar << World.Cemetery;
	}
	else if (Ar.IsLoading())
	{
		World.Moods.Empty();
		World.LifeMarks.Empty();
		World.Phobias.Empty();
		World.PendingShocks.Empty();
		World.BreakdownLog.Empty();
		World.SeedGuilt.Empty();
		World.HelpedToday.Empty();
		World.Cemetery = FLocationId();
	}

	// --- Version 10 : rencontres du jour. Plus ancien : personne n'a encore rencontre personne aujourd'hui. ---
	if (Version >= SimWorldBond)
	{
		Ar << World.EncountersToday;
		Ar << World.PairsMetToday;
	}
	else if (Ar.IsLoading())
	{
		World.EncountersToday.Empty();
		World.PairsMetToday.Empty();
	}

	// --- Version 11 : services et couples. Plus ancien : aucun service en memoire, personne ne se frequente encore. ---
	if (Version >= SimWorldCouple)
	{
		Ar << World.Services;
		Ar << World.Courtships;
		Ar << World.Advances;
		Ar << World.Strains;
		Ar << World.CoupleChoices;
	}
	else if (Ar.IsLoading())
	{
		World.Services.Empty();
		World.Courtships.Empty();
		World.Advances.Empty();
		World.Strains.Empty();
		World.CoupleChoices.Empty();
	}

	// --- Version 12 : famille et maladies. Plus ancien : tout le monde est en bonne sante, personne n'apprend encore de metier. ---
	if (Version >= SimWorldFamily)
	{
		Ar << World.Illnesses;
		Ar << World.Immunities;
		Ar << World.BirthDelays;
		Ar << World.Filiations;
		Ar << World.Carers;
		Ar << World.Apprentices;
		Ar << World.OrphansAlone;
		Ar << World.Inheritances;
	}
	else if (Ar.IsLoading())
	{
		World.Illnesses.Empty();
		World.Immunities.Empty();
		World.BirthDelays.Empty();
		World.Filiations.Empty();
		World.Carers.Empty();
		World.Apprentices.Empty();
		World.OrphansAlone.Empty();
		World.Inheritances.Empty();
	}

	// --- Version 13 : ce que l'on sait. Plus ancien : des carnets vides, qui se rempliront. ---
	if (Version >= SimWorldTalk)
	{
		Ar << World.Facts;
		Ar << World.Pardons;
		Ar << World.Told;
	}
	else if (Ar.IsLoading())
	{
		World.Facts.Empty();
		World.Pardons.Empty();
		World.Told.Empty();
	}

	// --- Version 14 : les morts que personne ne connait. Plus ancien : toute mort est connue. ---
	if (Version >= SimWorldCrime)
	{
		Ar << World.HiddenDeaths;
		Ar << World.Grievances;
		Ar << World.Injuries;
		Ar << World.BodyMarks;
		Ar << World.LastFightNumber;
		Ar << World.Loot;
		Ar << World.Missing;
		Ar << World.Crimes;
		Ar << World.BurntHouses;
		Ar << World.Plots;
		Ar << World.Corpses;
		Ar << World.Confessions;
	}
	else if (Ar.IsLoading())
	{
		World.HiddenDeaths.Empty();
		World.Grievances.Empty();
		World.Injuries.Empty();
		World.BodyMarks.Empty();
		World.LastFightNumber = 0;
		World.Loot.Empty();
		World.Missing.Empty();
		World.Crimes = FSimCrimeBook();
		World.BurntHouses.Empty();
		World.Plots.Empty();
		World.Corpses.Empty();
		World.Confessions.Empty();
	}

	// --- Version 15 : la justice. Plus ancien : aucun prevot, il sera nomme le lendemain. ---
	if (Version >= SimWorldJustice) { SerializeJustice(Ar, World); }
	else if (Ar.IsLoading())
	{
		World.Clues.Empty();
		World.Offices.Empty();
		World.Cases.Empty();
		World.LastCaseId = 0;
		World.Sentences.Empty();
		World.Blackmails.Empty();
	}

	// --- Version 16 : ceux qui vivent hors du village. ---
	if (Version >= SimWorldOutlaw) { Ar << World.Outlaws; Ar << World.MoneyAway; Ar << World.PlayerLaw; Ar << World.PlayerGoods; }
	else if (Ar.IsLoading()) { World.Outlaws.Empty(); World.MoneyAway = 0; World.PlayerLaw.Empty(); World.PlayerGoods.Empty(); }

	// --- Version 17 : la phase 10A. Plus ancien : chacun a de bons habits, ils s'useront. ---
	if (Version >= SimWorldCraft)
	{
		SerializeCraftBlock(Ar, World);
	}
	else if (Ar.IsLoading()) { World.HomeNeeds.Empty(); World.Animals.Empty(); World.Flocks.Empty(); World.Commons = FSimCommons(); World.NextAnimalId = 0; World.HousePlans.Empty(); World.Shops.Empty(); World.TownDuties.Empty(); World.bTradesSeeded = false; }

	// --- Version 18 : la phase 10B. ---
	if (Version >= SimWorldMarket) { SerializeMarketBlock(Ar, World); }
	else if (Ar.IsLoading()) { World.Debts.Empty(); World.Pledges.Empty(); World.Sellers.Empty(); World.Stalls.Empty(); World.Hires.Empty(); World.Orders.Empty(); World.Faults.Empty(); World.Bought.Empty(); World.Seekers.Empty(); World.Wanted.Empty(); World.Going.Empty(); World.MarketLevel = 1000; }

	// --- Version 19 : la phase 10C. ---
	if (Version >= SimWorldLord) { Ar << World.Domain; SerializeCrisisBlock(Ar, World); SerializeCountryBlock(Ar, World); }
	else if (Ar.IsLoading()) { World.Domain = FSimLord(); World.Worry.Empty(); World.Withhold.Empty(); World.Crisis = FSimCrisis(); World.Country = FName(); World.Mint = FSimMint(); World.Hoards.Empty(); World.Pupils.Empty(); World.bSchoolSeeded = false; }

	// --- Version 20 : la phase 10D. ---
	if (Version >= SimWorldTowns) { SerializeTownBlock(Ar, World); SerializeJourneyBlock(Ar, World); SerializeAdventureBlock(Ar, World); }
	else if (Ar.IsLoading()) { World.Towns.Empty(); World.Journeys.Empty(); World.PriceBeliefs.Empty(); World.SickWaits.Empty(); World.Adventurers.Empty(); World.Contracts.Empty(); World.Guild = FSimGuild(); ResetSociety(World); }

	// --- Version 21 : la phase 10E. ---
	if (Version >= SimWorldPlayerTrade) { SerializePlayerTradeBlock(Ar, World); }
	else if (Ar.IsLoading()) { World.PlayerDeals.Empty(); World.PlayerTasks.Empty(); World.PlayerLoans.Empty(); World.PlayerSeen.Empty(); World.PlayerShops.Empty(); }

	// --- Version 22 : la phase 11A. Plus ancien : chacun recevra sa foi la nuit prochaine, celle qu'il avait deja. ---
	if (Version >= SimWorldFaith) { SerializeFaithBlock(Ar, World); }
	else if (Ar.IsLoading()) { World.Faiths.Empty(); World.Cult = FSimCult(); World.Explanations.Empty(); }

	// --- Version 23 : la phase 11B. Plus ancien : les pays naissent la nuit prochaine, avec leur fiche. ---
	if (Version >= SimWorldRealm) { SerializeRealmBlock(Ar, World); }
	else if (Ar.IsLoading()) { World.Realm = FSimRealm(); }

	// --- Version 24 : la phase 11C. Plus ancien : aucun groupe, puis les bandes d'apres les camps ; le village fonde les siens la nuit prochaine. ---
	if (Version >= SimWorldSociety) { SerializeSocietyBlock(Ar, World); }
	else if (Ar.IsLoading()) { SyncBands(World); }                // les groupes d'aventuriers viennent d'etre relus avec la version 20

	// --- Version 25 : la phase 11D. Plus ancien : chacun recoit son energie la nuit prochaine. ---
	if (Version >= SimWorldLegend) { SerializeLegendBlock(Ar, World); SerializeFeasts(Ar, World); }
	else if (Ar.IsLoading()) { World.Legends = FSimLegends(); World.Feasts = FSimFeasts(); if (!World.LegendBook.IsValid()) { World.LegendBook = LoadDefaultLegends(); } }

	// --- Version 26 : la phase 11E. Plus ancien : la page est vide. ---
	if (Version >= SimWorldSeen) { SerializeHeard(Ar, World); }
	else if (Ar.IsLoading()) { World.Heard.Empty(); }

	// --- Version 27 : la phase 12A. Plus ancien : rien n'est abime. ---
	if (Version >= SimWorldDisaster) { SerializeDisasters(Ar, World); }
	else if (Ar.IsLoading())
	{
		World.Craters.Empty(); World.LastCrater = 0; World.BuildStates.Empty(); World.BuriedPeople.Empty(); World.Bodies.Empty(); World.Reactions.Empty(); World.PendingReactions.Empty();
		World.Refuge = FSimRefuge(); World.LastDanger = FIntPoint::ZeroValue; World.CrowdUntilMinute = 0; World.CrowdAt = 0; World.FalseAlarmBy = FNpcId(); World.FalseAlarmAt = 0;
	}

	if (Ar.IsLoading() && !Ar.IsError())
	{
		RebuildIndex(World);                                       // donnees derivees : recalculees, jamais sauvegardees
		if (Version < SimWorldPlaces)
		{
			BuildPlaces(World);                                    // ancienne sauvegarde : maisons reconstruites
		}
		if (Version < SimWorldDailyLife)
		{
			// Ancienne sauvegarde : types de lieux deduits (maisons, metier du lieu de travail), argent de reference.
			for (FSimLocation& Location : World.Locations)
			{
				const FSimJobDef* Job = FindJob(World, Location.Job);
				Location.PlaceType = (Location.Kind == ELocationKind::House) ? FName(TEXT("House")) : (Job ? Job->PlaceType : FName());
			}
			for (const FNpcRecord& R : World.Population)
			{
				World.InitialMoneyTotal += R.State.Money;
			}
		}
		RebuildPlayerIndex(World);
		if (!World.Weather.IsValid()) { World.Weather = MakeShared<FSimSimpleWeather>(World.WorldSeed); }
		RebuildLandDerived(World);
		RebuildDailyLifeDerived(World);
		if (Version < SimWorldCraft && World.bStocksSeeded && World.Eco.IsReady())   // tout de suite : un boeuf vendu avant la premiere nuit n'aurait pas de fiche
		{
			if (AnimalsOn(World)) { SeedAnimals(World); }
			if (TradeOn(World)) { AddMissingWorkplaces(World); SeedTrades(World); }
		}
		if (Version < SimWorldMarket && World.bStocksSeeded) { AdoptNegativePurses(World); }   // une bourse negative devient un contrat
		if (Version < SimWorldLord) { EnsureLord(World, FLocationId()); }   // personne au donjon : le village se choisit un seigneur
		ApplyCountry(World);                                       // les regles du pays ne sont pas sauvees : son nom, si
		ApplyFaithRules(World);
		if (World.Emotion.bEnabled && !World.Cemetery.IsValid()) { EnsureCemetery(World); }   // ancienne sauvegarde : le village se donne un cimetiere
		if (Version < SimWorldFarm)
		{
			// Ancienne sauvegarde : la recolte etait quotidienne, personne n'a de reserve, d'argent ni de semences. Sans rien faire,
			// tout le village mourrait avant aout. On donne les terres, les stocks et les bourses d'un village qui commence a cette date,
			// en plus de ce qu'il a. Les compteurs le notent comme un nouveau depart.
			World.SoilWaterTenthMm = ReplaySoilWater(World);
			const bool bEnabled = World.bDailyLifeEnabled;
			World.bDailyLifeEnabled = false;                       // des champs deja cultives, pas des friches
			AssignParcels(World);
			World.bDailyLifeEnabled = bEnabled;
			RebuildDailyLifeDerived(World);
			World.bStocksSeeded = false;
			SeedInitialStocks(World);
			World.InitialMoneyTotal = TotalMoney(World);
			if (bEnabled && World.Catalog.IsValid())
			{
				ScheduleEvent(World, NextTimeOfDay(World.Now, 3 * SimTime::Hour), ESimEventType::VillageDay, FNpcId());
			}
		}
		// Le catalogue a-t-il change depuis la sauvegarde ? (tuto 0.6, etape 6 : un avertissement clair suffit pour l'instant)
		if (World.Catalog.IsValid() && World.CatalogFingerprint != 0 && World.CatalogFingerprint != World.Catalog->Fingerprint)
		{
			UE_LOG(LogSimWorld, Warning, TEXT("Sauvegarde faite avec un AUTRE catalogue (empreinte %016llx, actuel %016llx) : recettes et quantites peuvent differer"),
				World.CatalogFingerprint, World.Catalog->Fingerprint);
		}
		RebuildSocialIndex(World);
		RebuildEmotionDerived(World);                              // index des dossiers, valeurs de naissance, cellule du cimetiere
		RebuildBondDerived(World);                                 // phase 8 : liens, occupants des lieux, voisins, trajets
		RebuildCoupleDerived(World);                               // phase 8 : services par proprietaire, index des ages
		RebuildTalkDerived(World);                                 // phase 8 : ce qui a deja ete dit
		if (Version < SimWorldSocial)
		{
			// Une sauvegarde de version 0 n'a pas de menage dans sa file : on en programme un.
			// Les metiers seront attribues a ce menage.
			ScheduleEvent(World, SimNextNewYear(World.Now), ESimEventType::Housekeeping, FNpcId());
		}
	}
	return !Ar.IsError();
}

FString FormatChronicle(const FSimWorld& World, int32 MaxLines)
{
	FString Text;
	const int32 First = FMath::Max(0, World.Chronicle.Num() - MaxLines);
	for (int32 i = First; i < World.Chronicle.Num(); ++i)
	{
		const FChronicleEntry& E = World.Chronicle[i];
		const int64 Year = E.Time / SimTime::Year;
		const int64 Day = (E.Time % SimTime::Year) / SimTime::Day;
		switch (E.Type)
		{
		case EChronicleType::Birth:
			Text += FString::Printf(TEXT("An %lld, jour %lld : naissance de %u (mere %u)\n"), Year, Day, E.A.Value, E.B.Value);
			break;
		case EChronicleType::Death:
		{
			const FNpcRecord* Dead = World.FindNpc(E.A);
			const int32 Age = Dead ? Dead->GetAgeYears(E.Time) : -1;
			Text += FString::Printf(TEXT("An %lld, jour %lld : mort de %u, %d ans\n"), Year, Day, E.A.Value, Age);
			break;
		}
		case EChronicleType::Illness:
			Text += FString::Printf(TEXT("An %lld, jour %lld : mort de maladie de %u\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::Fire:
			Text += FString::Printf(TEXT("An %lld, jour %lld : %u meurt dans un incendie\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::Wounds:
			Text += FString::Printf(TEXT("An %lld, jour %lld : %u meurt de ses blessures\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::Execution:
			Text += FString::Printf(TEXT("An %lld, jour %lld : %u est mis a mort par la justice\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::Disaster:
			Text += FString::Printf(TEXT("An %lld, jour %lld : %u meurt dans une destruction\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::Killing:
			Text += FString::Printf(TEXT("An %lld, jour %lld : %u est retrouve mort, tue\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::Childbirth:
			Text += FString::Printf(TEXT("An %lld, jour %lld : mort en couches ou a la naissance de %u\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::Famine:
			Text += FString::Printf(TEXT("An %lld, jour %lld : mort de faim de %u\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::Marriage:
			Text += FString::Printf(TEXT("An %lld, jour %lld : mariage de %u et %u\n"), Year, Day, E.A.Value, E.B.Value);
			break;
		case EChronicleType::LandTaken:
			Text += FString::Printf(TEXT("An %lld, jour %lld : le foyer de %u prend une nouvelle terre\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::LandDeal:
			Text += FString::Printf(TEXT("An %lld, jour %lld : %u cede une terre a %u contre dedommagement\n"), Year, Day, E.B.Value, E.A.Value);
			break;
		case EChronicleType::LandArbitration:
			Text += FString::Printf(TEXT("An %lld, jour %lld : le village donne a %u la terre que %u voulait aussi\n"), Year, Day, E.A.Value, E.B.Value);
			break;
		case EChronicleType::LandCleared:
			Text += FString::Printf(TEXT("An %lld, jour %lld : le foyer de %u a fini de preparer sa terre\n"), Year, Day, E.A.Value);
			break;
		case EChronicleType::Annulment:
			Text += FString::Printf(TEXT("An %lld, jour %lld : le mariage de %u et %u est annule\n"), Year, Day, E.A.Value, E.B.Value);
			break;
		default:
			break;
		}
	}
	return Text;
}