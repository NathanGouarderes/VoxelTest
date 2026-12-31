# Solutions — phase 12B

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

- a) Appui : 16 × 40 × 100 = 64 000. Besoin : (8 000 + 80) × 10 = 80 800. Il **cède**.
- b) Appui : 25 × 40 × 100 = 100 000. Besoin : (8 000 + 125) × 10 = 81 250. Il **tient**.
- c) 1 499 est sous 1 500 : **dangereux**. Avec 150 pour mille du toit parti, **inhabitable** : on garde le pire des deux.
- d) Il reste Z = 30, 31, 32 et 33 : **4** voxels.

## 2. La ligne

Tranche du haut : la tour. Tranche du milieu : le point trop fin, la tour y cède. Tranche du bas : le mur épais.

Sans le contrôle, le mur se relierait à la tour qui vient de céder. Il recevrait son volume, alors qu'elle n'est déjà plus portée par lui. Pire : le groupe aurait l'état « a cédé », et tout ce qui est relié en dessous tomberait avec. Un clocher coupé emporterait l'église.

Avec le contrôle, la chute s'arrête au point faible. En dessous, le compte repart de zéro.

## 3. Le bug

Le plafond du rez-de-chaussée a tenu. Les murs de l'étage sont tombés dessus : le tas commence à Z = 40. En bas, les pieds sont à Z = 10. La fonction compte tout ce qui est **plus haut** que les pieds, donc tout le tas, à travers un plancher intact.

Les quatre premiers essais avaient tous un tas qui commençait au sol. Ils étaient justes, mais ils posaient tous la même question.

La correction : un tas qui commence au-dessus de la tête ne recouvre personne. Il faut aussi retenir jusqu'où le tas monte, sinon une couche de bois posée sur la pierre ne compterait plus.

## 4. Une matière

`/Source/VoxelModule/Public/Collapse/VoxelCollapse.h`

```diff
 	int32 WoodM = 40;
+	int32 BrickM = 45;
 
-	constexpr int32 AlgorithmVersion = 1; 
+	constexpr int32 AlgorithmVersion = 2; 
```

`/Source/VoxelModule/Private/Collapse/VoxelCollapse.cpp`

```diff
+	case 5: return BrickM;              // tuile et brique : meme numero
 	case 7: return WoodM;
```

`AlgorithmVersion` monte d'un cran, parce que la même attaque ne donne plus la même chute. Un vieux monde garde ses voxels sauvés. Un client resté à l'ancienne version trouvera une autre somme, et recevra les voxels du serveur.

Avant de garder le réglage : `Voxel.Collapse.Check monde`. Une matière plus faible peut faire céder des maisons que personne n'a touchées. Si une seule cède, on relève la résistance ; on ne crée pas d'exception.

## 5. Deux fois la même

`Private/Sim/SimDisaster.cpp`

```diff
+	FLocationId Last;
 	for (const FSimFallen* F : Sorted)
 	{
+		if (F->Place == Last) { continue; }                      // deja traite dans ce lot
+		Last = F->Place;
 		const int32 Index = (int32)F->Place.Value - 1;
```

La liste est déjà triée par lieu : deux chutes du même bâtiment sont donc voisines, et il suffit de regarder la précédente. Sans le tri, il aurait fallu un ensemble.

Pourquoi `GotOut` et pas le nombre d'ensevelis ? Parce que quelqu'un d'enseveli n'est plus « dans la maison » au deuxième passage. Ceux qui sont sortis, eux, y sont encore pour le calcul.

## 6. Sortir avec les petits

`Private/Sim/SimDisaster.cpp`

```diff
+		// Premier passage : un adulte de la maison atteint-il la porte ?
+		auto Leaves = [&](const FNpcRecord& R)
+		{
+			if (F->WarnSeconds == 0 || R.State.Activity.Type == ENpcActivity::Sleep) { return false; }
+			const int32 Age = R.GetAgeYears(World.Now), Pace = Age < 8 || Age > 65 ? X.StepCmPerSecond / 2 : X.StepCmPerSecond;
+			const int32 Floors = FMath::Clamp<int32>(F->Floors, 1, 4), Floor = Floors == 1 ? 0 : DisDraw(World, 30, R.Identity.Id.Value, Key, Floors - 1);
+			return DisDraw(World, 31, R.Identity.Id.Value, Key, X.ExitCm) + Floor * X.StairsCm <= F->WarnSeconds * Pace;
+		};
+		const bool bAdultOut = In.ContainsByPredicate([&](FNpcId Id) { const FNpcRecord* R = World.FindNpc(Id); return R && R->State.bAlive && R->GetAgeYears(World.Now) >= 16 && Leaves(*R); });
 		for (const FNpcId Id : In)
 			if (!R || !R->State.bAlive) { continue; }
+			if (bAdultOut && R->GetAgeYears(World.Now) < 8 && R->State.Activity.Type != ENpcActivity::Sleep) { ++World.DisasterStats.GotOut; continue; }
 			// L'etage
```

En un seul passage, le résultat dépendrait du tableau : un enfant rangé avant sa mère serait traité trop tôt, et resterait dessous. Le premier passage répond à une question sur toute la maison ; le second l'utilise.

Les tirages ne changent pas : la même personne, le même lieu et la même seconde donnent le même nombre, dans les deux passages.

## Le test qui vérifie tout

```cpp
#include "Misc/AutomationTest.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimTown.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	void ExoWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 100, Config);
		EnableDailyLife(World);
		AdvanceSimTo(World, NextTimeOfDay(World.Now + 3 * SimTime::Day, 11 * SimTime::Hour));
	}
	FSimAttack ExoHole(const FSimWorld& World, int32 RadiusM)
	{
		const FIntVector At = World.Locations[World.Locations.IndexOfByPredicate([](const FSimLocation& L) { return L.Kind == ELocationKind::House && L.Mouths > 0; })].PositionMeters;
		FSimAttack A;
		A.CenterCm = FInt64Vector((int64)At.X * 100, (int64)At.Y * 100, (int64)At.Z * 100 + 100);
		A.RadiusCm = RadiusM * 100;
		return A;
	}
}

#include "Collapse/VoxelCollapse.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo12BTest, "VoxelSim.Exo.Phase12B", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo12BTest::RunTest(const FString&)
{
	// 1 et 4. Un bloc de 20 x 20 x 20 sur un poteau de Side x Side, haut de 5.
	auto Falls = [](int32 Side, uint8 Material)
	{
		FCollapseGrid G;
		G.Init(FIntVector(0), FIntVector(40, 40, 50), 1, 10);
		auto Fill = [&G](int32 X0, int32 Y0, int32 Z0, int32 X1, int32 Y1, int32 Z1, uint8 M) { for (int32 Z = Z0; Z <= Z1; ++Z) { for (int32 Y = Y0; Y <= Y1; ++Y) { for (int32 X = X0; X <= X1; ++X) { G.Mat[G.At(X, Y, Z)] = M; } } } };
		Fill(0, 0, 0, 39, 39, 4, 3);
		Fill(18, 18, 5, 17 + Side, 17 + Side, 9, Material);
		Fill(10, 10, 10, 29, 29, 29, 8);
		FCollapseSupport S;
		VoxelCollapse::Reference().BuildSupport(G, FCollapseRules(), S);
		return S.Fallen > 0;
	};
	TestTrue(TEXT("1a"), Falls(4, 7));
	TestFalse(TEXT("1b"), Falls(5, 7));
	const FDisasterRules X;
	TestTrue(TEXT("1c"), StateFromVoxels(X, 1499, 0) == EBuildState::Dangerous && StateFromVoxels(X, 1499, 150) == EBuildState::Uninhabitable);
	auto Heap = [](int32 Z, int32 Count) { FVoxelRun R; R.Z = Z; R.Count = Count; R.Material = 2; TArray<TPair<int32, FVoxelRun>> L; L.Emplace(0, R); FVoxelPatch P; P.Build(FIntVector(0, 0, Z), FIntVector(0, 0, Z + Count - 1), L); return P; };
	TestEqual(TEXT("1d"), VoxelCollapse::Reference().BuriedDepth(Heap(10, 24), FIntVector(0, 0, 30)), 4);
	// 3. Le plafond a tenu.
	TestEqual(TEXT("3"), VoxelCollapse::Reference().BuriedDepth(Heap(40, 12), FIntVector(0, 0, 10)), 0);
	// 4. La brique.
	TestTrue(TEXT("4 : la brique cede"), Falls(4, 5));
	TestFalse(TEXT("4 : la pierre tient"), Falls(4, 8));

	// 5. Deux fois la meme chute. 6. Les petits.
	auto List = [](const FSimWorld& World)
	{
		TArray<FSimFallen> Out;
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
			FSimFallen& F = Out.AddDefaulted_GetRef();
			F.Place = L.Id; F.Missing = 900; F.bFell = 1; F.Floors = 2; F.WarnSeconds = 6;
			for (int32 k = 0; k < 4; ++k) { F.Under[k] = 1000; F.DepthCm[k] = 120; }
		}
		return Out;
	};
	int32 Out[2] = {};
	for (int32 Way = 0; Way < 2; ++Way)
	{
		FSimWorld World;
		ExoWorld(World, 5140);
		AdvanceSimTo(World, NextTimeOfDay(World.Now, 19 * SimTime::Hour));
		TArray<FSimFallen> F = List(World);
		if (Way == 1) { F.Append(List(World)); }
		TMap<uint32, TArray<FNpcId>> Awake;
		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) < 8 && R.State.Activity.Type != ENpcActivity::Sleep) { Awake.FindOrAdd(R.State.Home.Value).Add(R.Identity.Id); } }
		ApplyCollapse(World, F, FNpcId(), false);
		Out[Way] = World.DisasterStats.GotOut;
		FString Error;
		TestTrue(TEXT("6 : monde coherent"), CheckSimInvariants(World, Error));
		if (Way == 0) { AddInfo(FString::Printf(TEXT("6 : %d sortis, %d dessous"), Out[0], World.BuriedPeople.Num())); }
	}
	TestTrue(TEXT("6 : des gens sont sortis"), Out[0] > 0);
	TestEqual(TEXT("5 : deux fois la meme chute compte une fois"), Out[0], Out[1]);
	return true;
}

#endif
```
