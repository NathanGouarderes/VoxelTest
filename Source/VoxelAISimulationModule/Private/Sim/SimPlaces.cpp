#include "Sim/SimPlaces.h"
#include "Sim/SimWorld.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimArchive.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimPlaces, Log, All);

namespace
{
	// Noms prefixes "Places" : uniques dans le build unity.

	FLocationId PlacesLocationIdFromIndex(int32 Index)
	{
		FLocationId Id;
		Id.Value = (uint32)Index + 1;                 // 0 reste l'Id invalide
		return Id;
	}

	FJobId PlacesJobIdFromIndex(int32 Index)
	{
		FJobId Id;
		Id.Value = (uint32)Index + 1;
		return Id;
	}

	FLocationId PlacesAddLocation(FSimWorld& World, ELocationKind Kind, const FIntVector& PositionMeters, FJobId Job)
	{
		FSimLocation Location;
		Location.Id = PlacesLocationIdFromIndex(World.Locations.Num());   // Id = position + 1, par construction
		Location.Kind = Kind;
		Location.PositionMeters = PositionMeters;
		Location.Job = Job;
		World.Locations.Add(Location);
		return Location.Id;
	}

	// Position de la N-ieme maison : une grille, rangee par rangee.
	FIntVector PlacesHousePosition(const FSimTownLayout& Town, int32 Ordinal)
	{
		if (Town.HousePositionsMeters.IsValidIndex(Ordinal)) { return Town.HousePositionsMeters[Ordinal]; }   // une vraie maison du village
		const int32 Columns = FMath::Max(1, Town.HouseColumns);
		return Town.OriginMeters + FIntVector(
			(Ordinal % Columns) * Town.HouseSpacingMeters,
			(Ordinal / Columns) * Town.HouseSpacingMeters,
			0);
	}

	// La maison d'un proche VIVANT qui en a deja une : mere, puis pere, puis conjoint.
	// L'ordre est fixe : c'est lui qui rend l'attribution deterministe.
	FLocationId PlacesInheritedHome(const FSimWorld& World, const FNpcRecord& Record)
	{
		const FNpcId Candidates[3] = { Record.Identity.Mother, Record.Identity.Father, Record.State.Spouse };
		for (const FNpcId& Candidate : Candidates)
		{
			if (!Candidate.IsValid())
			{
				continue;
			}
			const FNpcRecord* Other = World.FindNpc(Candidate);
			const FSimLocation* Roof = Other != nullptr ? FindLocation(World, Other->State.Home) : nullptr;
			if (Roof && Other->State.bAlive && Roof->Kind != ELocationKind::Camp)   // phase 9C : on ne rejoint pas un camp
			{
				return Other->State.Home;
			}
		}
		return FLocationId();
	}

	// La terre qui reviendrait a chacun dans cette maison : ce que compare quelqu'un qui choisit ou vivre.
	int64 PlacesLandShare(const FSimWorld& World, FLocationId House, int32 Mouths)
	{
		const FSimParcel* P = FindParcel(World, House);
		const int64 Land = P ? FMath::Max<int64>(P->AreaM2(), World.Rules.LandlessHomeM2) : World.Rules.LandlessHomeM2;
		return Land / FMath::Max(1, Mouths);
	}

	// Demenager avec sa part de ce que la maison possede. Les dettes et les outils restent avec la maison et sa terre.
	void PlacesMoveWithShare(FSimWorld& World, FNpcRecord& R, FLocationId To, int32 LivingHere)
	{
		FSimLocation* From = SimStock::Find(World, R.State.Home);
		FSimLocation* Dest = SimStock::Find(World, To);
		if (World.Eco.IsReady() && From && Dest && From != Dest && LivingHere > 0)
		{
			PayMoney(*From, *Dest, FMath::Max<int64>(0, From->Money) / LivingHere);
			for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
			{
				const FGoodIndex Good = FGoodIndex::Make(g);
				if (World.Catalog->Good(Good).MaxDurability > 0) { continue; }
				SimStock::Move(World, *From, *Dest, Good, SimStock::Count(*From, Good) / LivingHere);
			}
		}
		SetHome(World, R, To);
	}

	bool PlacesIsEligible(const FSimJobDef& Job, int32 AgeYears)
	{
		return AgeYears >= Job.MinAgeYears && AgeYears <= Job.MaxAgeYears;
	}
}

// =====================================================================
//  Configuration
// =====================================================================
TArray<FSimJobDef> MakeDefaultJobs()
{
	TArray<FSimJobDef> Jobs;
	// CatalogJob : la ligne du catalogue (Content/SimCatalog/Jobs.json) qui donne les recettes.
	// NAME_None : metier sans recette pour l'instant (le marchand attend la phase C, le garde la phase F).
	auto AddJob = [&Jobs](const TCHAR* Name, int32 WorkersPerHundred, FName CatalogJob, FName PlaceType)
		{
			FSimJobDef Job;
			Job.Id = PlacesJobIdFromIndex(Jobs.Num());   // Id = position + 1
			Job.Name = Name;
			Job.WorkersPerHundred = WorkersPerHundred;
			Job.CatalogJob = CatalogJob;
			Job.PlaceType = PlaceType;
			Jobs.Add(Job);
		};
	// Les PARTS, elles, peuvent changer : on ne licencie personne, la ville y vient au fil des menages annuels.
	// Presque tout le monde cultive. Les autres sont ce que la ville peut occuper : une faux dure neuf ans, un forgeron en nourrit beaucoup.
	// ORDRE FIGE : les Id sont sauvegardes dans les dossiers. Ajouter a la FIN uniquement.
	AddJob(TEXT("Farmer"), 45, TEXT("Farmer"), TEXT("Farm"));
	Jobs.Last().bWorksLand = true;
	AddJob(TEXT("Woodcutter"), 4, TEXT("Woodcutter"), TEXT("WoodCamp"));
	AddJob(TEXT("Smith"), 2, TEXT("Smith"), TEXT("Forge"));
	AddJob(TEXT("Merchant"), 3, NAME_None, TEXT("Market"));
	AddJob(TEXT("Guard"), 3, NAME_None, TEXT("Barracks"));
	// Ajoutes pour le catalogue de la phase 0 (a la FIN : les Id 1 a 5 ne bougent pas).
	AddJob(TEXT("Miner"), 2, TEXT("Miner"), TEXT("Mine"));
	AddJob(TEXT("Innkeeper"), 2, TEXT("Innkeeper"), TEXT("Tavern"));
	return Jobs;
}

// =====================================================================
//  Recherche
// =====================================================================
const FSimLocation* FindLocation(const FSimWorld& World, FLocationId Id)
{
	if (!Id.IsValid())
	{
		return nullptr;
	}
	const int32 Index = (int32)Id.Value - 1;
	return World.Locations.IsValidIndex(Index) ? &World.Locations[Index] : nullptr;
}

const FSimJobDef* FindJob(const FSimWorld& World, FJobId Id)
{
	if (!Id.IsValid())
	{
		return nullptr;
	}
	const int32 Index = (int32)Id.Value - 1;
	if (!World.Jobs.IsValidIndex(Index) || World.Jobs[Index].Id != Id)
	{
		return nullptr;                               // config incoherente avec la sauvegarde
	}
	return &World.Jobs[Index];
}

FLocationId FindWorkplace(const FSimWorld& World, FJobId Job)
{
	// Les lieux de travail sont crees EN PREMIER : la boucle s'arrete tres vite.
	for (const FSimLocation& Location : World.Locations)
	{
		if (Location.Kind == ELocationKind::Workplace && Location.Job == Job)
		{
			return Location.Id;
		}
	}
	return FLocationId();
}

FLocationId FindWorkplaceOf(const FSimWorld& World, const FNpcRecord& Record)
{
	const FSimJobDef* Job = FindJob(World, Record.State.Job);
	if (Job == nullptr) { return FLocationId(); }
	if (!Job->bWorksLand) { return FindWorkplace(World, Job->Id); }
	const FSimParcel* Parcel = FindParcel(World, Record.State.Home);
	return Parcel ? Parcel->Place : FLocationId();
}

// =====================================================================
//  Construction
// =====================================================================
void BuildPlaces(FSimWorld& World)
{
	if (World.Locations.Num() > 0)
	{
		UE_LOG(LogSimPlaces, Warning, TEXT("BuildPlaces : des lieux existent deja, rien a faire"));
		return;
	}
	const FSimTownLayout& Town = World.Town;

	// 1) Un lieu de travail par metier, dans l'ordre des metiers. Les paysans n'en ont pas : AssignParcels leur donne un champ par foyer.
	//    Crees AVANT les maisons : leurs Id ne dependent donc pas de la taille de la population.
	for (int32 JobIndex = 0; JobIndex < World.Jobs.Num(); ++JobIndex)
	{
		if (World.Jobs[JobIndex].bWorksLand) { continue; }
		const FIntVector Position = Town.OriginMeters
			+ FIntVector(JobIndex * Town.WorkplaceSpacingMeters, Town.WorkplaceRowOffsetMeters, 0);
		const FLocationId Workplace = PlacesAddLocation(World, ELocationKind::Workplace, Position, World.Jobs[JobIndex].Id);
		World.Locations[(int32)Workplace.Value - 1].PlaceType = World.Jobs[JobIndex].PlaceType;
	}

	// 2) Les maisons, dans l'ordre du TABLEAU (deterministe).
	//    Le generateur range un foyer d'un bloc : fondateurs, enfants, conjoint rapporte, petits-enfants.
	//    Chacun rejoint la maison d'un proche deja loge ; sinon, on construit une maison.
	int32 HouseOrdinal = 0;
	for (int32 Index = 0; Index < World.Population.Num(); ++Index)
	{
		FNpcRecord& Record = World.Population[Index];  // aucun Add dans Population ici : reference sure
		if (!Record.State.bAlive || Record.State.Home.IsValid() || Record.Identity.Kind != ENpcKind::Npc)
		{
			continue;
		}
		FLocationId Home = PlacesInheritedHome(World, Record);
		if (!Home.IsValid())
		{
			Home = PlacesAddLocation(World, ELocationKind::House, PlacesHousePosition(Town, HouseOrdinal), FJobId());
			World.Locations[(int32)Home.Value - 1].PlaceType = TEXT("House");
			++HouseOrdinal;
		}
		Record.State.Home = Home;
		Record.State.CurrentLocation = Home;          // au depart, tout le monde est chez soi
	}
}

void SetHome(FSimWorld& World, FNpcRecord& Record, FLocationId Home)
{
	if (Record.State.Home == Home) { return; }
	// Mouths sert entre deux recomptes (CountMouths, chaque jour) : on le tient juste.
	if (FSimLocation* Old = SimStock::Find(World, Record.State.Home)) { Old->Mouths = Old->Mouths > 0 ? Old->Mouths - 1 : 0; }
	if (FSimLocation* New = SimStock::Find(World, Home)) { ++New->Mouths; }
	Record.State.Home = Home;
	Record.State.CurrentLocation = Home;
}

void SettleCouple(FSimWorld& World, FNpcRecord& Husband, FNpcRecord& Wife)
{
	if (!FindLocation(World, Husband.State.Home) || !FindLocation(World, Wife.State.Home)) { return; }

	// Qui habite ou : recompte ici, car sans vie quotidienne (l'« histoire ») personne ne tient Mouths a jour.
	TArray<int32> Living;
	Living.SetNumZeroed(World.Locations.Num());
	for (const FNpcRecord& R : World.Population)
	{
		const int32 Index = (int32)R.State.Home.Value - 1;
		if (IsSimulatedNpc(R) && Living.IsValidIndex(Index)) { ++Living[Index]; }
	}

	// Ceux qui suivent le couple : ses enfants encore petits qui vivent avec lui (remariage).
	TArray<FNpcId, TInlineAllocator<8>> Children;
	const FNpcRecord* Parents[2] = { &Husband, &Wife };
	for (const FNpcRecord* Parent : Parents)
	{
		const TArray<uint32>* Known = World.ChildrenByParent.Find(Parent->Identity.Id.Value);
		for (int32 k = 0; Known && k < Known->Num(); ++k)
		{
			FNpcId Id;
			Id.Value = (*Known)[k];
			const FNpcRecord* Child = World.FindNpc(Id);
			if (Child && IsSimulatedNpc(*Child) && Child->State.Home == Parent->State.Home
				&& Child->GetAgeYears(World.Now) < World.Rules.MinMarriageAgeYears) { Children.AddUnique(Id); }
		}
	}
	const int32 Family = 2 + Children.Num();

	// La part de chacun apres l'arrivee. Les deux maisons natales d'abord : a egalite, on reste pres des siens.
	const FLocationId Natal[2] = { Husband.State.Home, Wife.State.Home };
	FLocationId Best;
	int64 BestShare = -1;
	auto Consider = [&](const FSimLocation& House, int32 MouthsAfter)
	{
		const int64 Share = PlacesLandShare(World, House.Id, MouthsAfter);
		if (Share > BestShare) { BestShare = Share; Best = House.Id; }
	};
	for (const FLocationId Id : Natal)
	{
		int32 Already = 0;                                     // ceux de la famille qui y vivent deja ne s'ajoutent pas
		Already += Husband.State.Home == Id ? 1 : 0;
		Already += Wife.State.Home == Id ? 1 : 0;
		for (const FNpcId ChildId : Children) { Already += World.FindNpc(ChildId)->State.Home == Id ? 1 : 0; }
		Consider(*FindLocation(World, Id), Living[(int32)Id.Value - 1] - Already + Family);
	}
	for (const FSimLocation& L : World.Locations)              // ordre du tableau : deterministe
	{
		if (L.Kind == ELocationKind::House && Living[(int32)L.Id.Value - 1] == 0) { Consider(L, Family); }
	}

	auto Move = [&](FNpcRecord& R)
	{
		const int32 OldIndex = (int32)R.State.Home.Value - 1;
		if (R.State.Home != Best) { PlacesMoveWithShare(World, R, Best, Living[OldIndex]--); }
	};
	// Un foyer neuf emporte les croyances des deux maisons natales ; sinon, celui qui arrive raconte ce qu'il sait.
	if (Best != Natal[0] && Best != Natal[1]) { BeliefFoundHousehold(World, Best, Natal[0], Natal[1]); }
	else { BeliefJoinHousehold(World, Best, Best == Natal[0] ? Natal[1] : Natal[0]); }
	Move(Husband);
	Move(Wife);
	for (const FNpcId ChildId : Children) { Move(*World.FindNpc(ChildId)); }
}

void JoinKin(FSimWorld& World)
{
	const int32 N = World.Locations.Num();
	TArray<uint8> Living;                                      // 1 : cette maison a une terre ou quelqu'un qui a un metier
	Living.SetNumZeroed(N);
	for (const FSimParcel& P : World.Parcels)
	{
		if (FindLocation(World, P.Home)) { Living[(int32)P.Home.Value - 1] = 1; }
	}
	for (const FNpcRecord& R : World.Population)
	{
		const int32 Index = (int32)R.State.Home.Value - 1;
		if (IsSimulatedNpc(R) && R.State.Job.IsValid() && Living.IsValidIndex(Index)) { Living[Index] = 1; }
	}

	// Pour chaque maison demunie, le proche chez qui il y aura le plus de terre par bouche. Toute la maison part ensemble.
	TArray<FLocationId> Host;
	Host.SetNum(N);
	TArray<int64> HostShare;
	HostShare.Init(-1, N);
	for (const FNpcRecord& R : World.Population)
	{
		const int32 Index = (int32)R.State.Home.Value - 1;
		if (!IsSimulatedNpc(R) || !Living.IsValidIndex(Index) || Living[Index]) { continue; }
		auto Consider = [&](uint32 KinValue)
		{
			FNpcId Id;
			Id.Value = KinValue;
			const FNpcRecord* Kin = Id.IsValid() ? World.FindNpc(Id) : nullptr;
			const int32 KinHome = Kin ? (int32)Kin->State.Home.Value - 1 : INDEX_NONE;
			if (!Kin || !IsSimulatedNpc(*Kin) || !Living.IsValidIndex(KinHome) || !Living[KinHome]) { return; }
			const int64 Share = PlacesLandShare(World, Kin->State.Home, World.Locations[KinHome].Mouths + World.Locations[Index].Mouths);
			if (Share > HostShare[Index]) { HostShare[Index] = Share; Host[Index] = Kin->State.Home; }
		};
		// Ses enfants, ses parents, puis ses freres et soeurs (les enfants de sa mere).
		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value)) { for (const uint32 C : *Children) { Consider(C); } }
		Consider(R.Identity.Mother.Value);
		Consider(R.Identity.Father.Value);
		if (const TArray<uint32>* Siblings = World.ChildrenByParent.Find(R.Identity.Mother.Value)) { for (const uint32 C : *Siblings) { Consider(C); } }
	}
	// Ceux qui arrivent racontent ce qu'ils savent de la terre : leurs crues, leurs mauvaises annees, les champs qu'ils ont vus.
	for (int32 i = 0; i < N; ++i)
	{
		if (Host[i].IsValid()) { BeliefJoinHousehold(World, Host[i], World.Locations[i].Id); }
	}
	for (FNpcRecord& R : World.Population)                     // aucun Add ici : reference sure
	{
		const int32 Index = (int32)R.State.Home.Value - 1;
		if (!IsSimulatedNpc(R) || !Host.IsValidIndex(Index) || !Host[Index].IsValid()) { continue; }
		PlacesMoveWithShare(World, R, Host[Index], World.Locations[Index].Mouths);
	}
}

void AssignJobs(FSimWorld& World, FSimRandom& Rng)
{
	const int32 NumJobs = World.Jobs.Num();
	if (NumJobs == 0)
	{
		return;
	}
	const FSimTime Now = World.Now;

	// Capacite de chaque metier : proportionnelle aux habitants VIVANTS.
	int32 Inhabitants = 0;
	for (const FNpcRecord& Record : World.Population)
	{
		if (Record.State.bAlive && Record.Identity.Kind == ENpcKind::Npc)   // un joueur ne prend pas de poste
		{
			++Inhabitants;
		}
	}
	TArray<int32> Capacity;
	TArray<int32> Workers;
	Capacity.SetNumZeroed(NumJobs);
	Workers.SetNumZeroed(NumJobs);
	for (int32 JobIndex = 0; JobIndex < NumJobs; ++JobIndex)
	{
		Capacity[JobIndex] = Inhabitants * FMath::Max(0, World.Jobs[JobIndex].WorkersPerHundred) / 100;
	}

	// 1) Retraites et decompte des postes occupes.
	//    Un poste au-dela de la capacite (la ville a retreci) est garde : on ne licencie pas.
	for (FNpcRecord& Record : World.Population)
	{
		if (!Record.State.bAlive || !Record.State.Job.IsValid())
		{
			continue;
		}
		const FSimJobDef* Job = FindJob(World, Record.State.Job);
		if (Job == nullptr || !PlacesIsEligible(*Job, Record.GetAgeYears(Now)))
		{
			Record.State.Job = FJobId();              // retraite (ou metier inconnu)
			continue;
		}
		++Workers[(int32)Job->Id.Value - 1];
	}

	// 2) Embauches, dans l'ordre du TABLEAU. Chacun tire au hasard parmi les metiers
	//    qui ont une place ET qui acceptent son age. Un flux par PERSONNE, derive de son Id :
	//    un habitant de plus ne change pas les tirages des autres.
	const uint64 HiringSeed = Rng.Next64();
	// Phase 8 : celui qui a appris ce metier passe avant les autres. Personne n'est en apprentissage si la phase est coupee.
	for (const FSimApprentice& A : World.Apprentices)
	{
		FNpcRecord* R = World.FindNpc(A.Npc);
		const int32 JobIndex = (int32)A.Job - 1;
		if (!R || !R->State.bAlive || !R->State.bPresent || R->State.Job.IsValid() || FindOutlaw(World, A.Npc) || !Workers.IsValidIndex(JobIndex)) { continue; }
		if (Workers[JobIndex] >= Capacity[JobIndex] || !PlacesIsEligible(World.Jobs[JobIndex], R->GetAgeYears(Now))) { continue; }
		R->State.Job = World.Jobs[JobIndex].Id;
		++Workers[JobIndex];
	}
	TArray<int32> Open;
	Open.Reserve(NumJobs);
	for (FNpcRecord& Record : World.Population)
	{
		// Phase 9C : on n'embauche ni un banni, ni un absent.
		if (!Record.State.bAlive || !Record.State.bPresent || Record.State.Job.IsValid() || Record.Identity.Kind != ENpcKind::Npc || FindOutlaw(World, Record.Identity.Id))
		{
			continue;
		}
		const int32 Age = Record.GetAgeYears(Now);
		Open.Reset();
		for (int32 JobIndex = 0; JobIndex < NumJobs; ++JobIndex)
		{
			if (Workers[JobIndex] < Capacity[JobIndex] && PlacesIsEligible(World.Jobs[JobIndex], Age))
			{
				Open.Add(JobIndex);
			}
		}
		if (Open.Num() == 0)
		{
			continue;
		}
		FSimRandom PersonRng(SimSeed::Combine(HiringSeed, Record.Identity.Id.Value));
		const int32 Picked = Open[(int32)PersonRng.RangeInt(0, Open.Num() - 1)];
		Record.State.Job = World.Jobs[Picked].Id;
		++Workers[Picked];
	}
}

// =====================================================================
//  Verification et debug
// =====================================================================
bool ValidatePlaces(const FSimWorld& World, FString& OutError)
{
	for (int32 Index = 0; Index < World.Locations.Num(); ++Index)
	{
		const FSimLocation& Location = World.Locations[Index];
		if (Location.Id.Value != (uint32)Index + 1)
		{
			OutError = FString::Printf(TEXT("Lieu %d : Id %u different de position + 1"), Index, Location.Id.Value);
			return false;
		}
		if (Location.Kind == ELocationKind::Workplace && FindJob(World, Location.Job) == nullptr)
		{
			OutError = FString::Printf(TEXT("Lieu %u : lieu de travail sans metier connu"), Location.Id.Value);
			return false;
		}
	}

	for (const FNpcRecord& Record : World.Population)
	{
		if (!Record.State.bAlive || Record.Identity.Kind != ENpcKind::Npc)   // un joueur n'a pas de maison simulee
		{
			continue;
		}
		const uint32 Id = Record.Identity.Id.Value;
		const FSimLocation* Home = FindLocation(World, Record.State.Home);
		if (Home == nullptr || Home->Kind != ELocationKind::House)
		{
			OutError = FString::Printf(TEXT("%u : vivant sans maison"), Id);
			return false;
		}
		if (FindLocation(World, Record.State.CurrentLocation) == nullptr)
		{
			OutError = FString::Printf(TEXT("%u : position courante invalide"), Id);
			return false;
		}
		if (Record.State.Job.IsValid())
		{
			const FSimJobDef* Job = FindJob(World, Record.State.Job);
			if (Job == nullptr)
			{
				OutError = FString::Printf(TEXT("%u : metier inconnu %u"), Id, Record.State.Job.Value);
				return false;
			}
			// +1 : la retraite n'a lieu qu'au menage annuel, on peut depasser l'age d'au plus un an.
			const int32 Age = Record.GetAgeYears(World.Now);
			if (Age < Job->MinAgeYears || Age > Job->MaxAgeYears + 1)
			{
				OutError = FString::Printf(TEXT("%u : %d ans, hors des ages du metier %s"), Id, Age, *Job->Name);
				return false;
			}
		}
	}
	return ValidateParcels(World, OutError);
}

FString DescribePlaces(const FSimWorld& World)
{
	// Occupants par lieu : un tableau indexe par position (pas de TMap a parcourir).
	TArray<int32> Occupants;
	Occupants.SetNumZeroed(World.Locations.Num());
	TArray<int32> Workers;
	Workers.SetNumZeroed(World.Jobs.Num());
	int32 Alive = 0;
	int32 JoblessAdults = 0;

	for (const FNpcRecord& Record : World.Population)
	{
		if (!Record.State.bAlive)
		{
			continue;
		}
		++Alive;
		if (const FSimLocation* Home = FindLocation(World, Record.State.Home))
		{
			++Occupants[(int32)Home->Id.Value - 1];
		}
		if (const FSimJobDef* Job = FindJob(World, Record.State.Job))
		{
			++Workers[(int32)Job->Id.Value - 1];
		}
		else
		{
			const int32 Age = Record.GetAgeYears(World.Now);
			if (Age >= 16 && Age <= 60)
			{
				++JoblessAdults;
			}
		}
	}

	int32 Houses = 0;
	int32 MaxOccupants = 0;
	for (int32 Index = 0; Index < World.Locations.Num(); ++Index)
	{
		if (World.Locations[Index].Kind == ELocationKind::House)
		{
			++Houses;
			MaxOccupants = FMath::Max(MaxOccupants, Occupants[Index]);
		}
	}

	FString Text = FString::Printf(TEXT("Lieux : %d (%d maisons). Vivants : %d, %.1f par maison en moyenne, %d au maximum\n"),
		World.Locations.Num(), Houses, Alive, Houses > 0 ? (double)Alive / Houses : 0.0, MaxOccupants);
	for (int32 JobIndex = 0; JobIndex < World.Jobs.Num(); ++JobIndex)
	{
		const FSimJobDef& Job = World.Jobs[JobIndex];
		Text += FString::Printf(TEXT("  %-12s %4d (capacite %d)\n"),
			*Job.Name, Workers[JobIndex], Alive * FMath::Max(0, Job.WorkersPerHundred) / 100);
	}
	Text += FString::Printf(TEXT("  Adultes sans metier (16-60 ans) : %d\n"), JoblessAdults);
	return Text;
}

// =====================================================================
//  Sauvegarde
// =====================================================================
FArchive& operator<<(FArchive& Ar, FSimLocation& Location)
{
	Ar << Location.Id;
	SimArchive::SerializeEnum(Ar, Location.Kind);
	Ar << Location.PositionMeters;
	Ar << Location.Job;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimStockLine& Line)
{
	// L'IDENTIFIANT du catalogue, jamais l'indice (QS3.1) : ajouter "Acier" ne decale rien dans les sauvegardes.
	SimArchive::SerializeName(Ar, Line.Good);
	Ar << Line.Quantity;
	Ar << Line.Durability;
	return Ar;
}
