#include "Sim/SimPlaces.h"
#include "Sim/SimWorld.h"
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
			if (Other != nullptr && Other->State.bAlive && Other->State.Home.IsValid())
			{
				return Other->State.Home;
			}
		}
		return FLocationId();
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
	auto AddJob = [&Jobs](const TCHAR* Name, int32 WorkersPerHundred, int32 StartHour, int32 EndHour)
		{
			FSimJobDef Job;
			Job.Id = PlacesJobIdFromIndex(Jobs.Num());   // Id = position + 1
			Job.Name = Name;
			Job.WorkersPerHundred = WorkersPerHundred;
			Job.StartHour = StartHour;
			Job.EndHour = EndHour;
			Jobs.Add(Job);
		};
	// ORDRE FIGE : les Id sont sauvegardes dans les dossiers. Ajouter a la FIN uniquement.
	AddJob(TEXT("Farmer"), 30, 6, 18);
	AddJob(TEXT("Woodcutter"), 8, 7, 17);
	AddJob(TEXT("Smith"), 4, 8, 18);
	AddJob(TEXT("Merchant"), 6, 9, 19);
	AddJob(TEXT("Guard"), 5, 20, 6);       // de nuit : traverse minuit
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

	// 1) Un lieu de travail par metier, dans l'ordre des metiers.
	//    Crees AVANT les maisons : leurs Id ne dependent donc pas de la taille de la population.
	for (int32 JobIndex = 0; JobIndex < World.Jobs.Num(); ++JobIndex)
	{
		const FIntVector Position = Town.OriginMeters
			+ FIntVector(JobIndex * Town.WorkplaceSpacingMeters, Town.WorkplaceRowOffsetMeters, 0);
		PlacesAddLocation(World, ELocationKind::Workplace, Position, World.Jobs[JobIndex].Id);
	}

	// 2) Les maisons, dans l'ordre du TABLEAU (deterministe).
	//    Le generateur range un foyer d'un bloc : fondateurs, enfants, conjoint rapporte, petits-enfants.
	//    Chacun rejoint la maison d'un proche deja loge ; sinon, on construit une maison.
	int32 HouseOrdinal = 0;
	for (int32 Index = 0; Index < World.Population.Num(); ++Index)
	{
		FNpcRecord& Record = World.Population[Index];  // aucun Add dans Population ici : reference sure
		if (!Record.State.bAlive || Record.State.Home.IsValid())
		{
			continue;
		}
		FLocationId Home = PlacesInheritedHome(World, Record);
		if (!Home.IsValid())
		{
			Home = PlacesAddLocation(World, ELocationKind::House, PlacesHousePosition(Town, HouseOrdinal), FJobId());
			++HouseOrdinal;
		}
		Record.State.Home = Home;
		Record.State.CurrentLocation = Home;          // au depart, tout le monde est chez soi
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
		if (Record.State.bAlive)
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
	//    qui ont une place ET qui acceptent son age. Aucun tirage si la liste est vide.
	TArray<int32> Open;
	Open.Reserve(NumJobs);
	for (FNpcRecord& Record : World.Population)
	{
		if (!Record.State.bAlive || Record.State.Job.IsValid())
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
		const int32 Picked = Open[(int32)Rng.RangeInt(0, Open.Num() - 1)];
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
		if (!Record.State.bAlive)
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
	return true;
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