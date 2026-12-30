# Solutions — phase 9B

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) Portée 150. Proximité 1000 − 200 = 800. 800 × 800 / 1000 = **640** : sûr. b) Portée 26 : il est trop loin, **0** : une silhouette. c) 640 × 300 / 1000 = **192** : une silhouette aussi, juste sous 200.

## 2. Expliquer

Le témoin ne **sait** pas qu'il se trompe. Baisser sa certitude donnerait au prévôt un moyen de deviner la vérité : il lui suffirait de ne croire que les gens sûrs d'eux.

## 3. Le bug

Une demi-preuve suffirait. Un seul témoin, trompé ou menteur, ferait condamner un innocent. `ProofRule` échoue : avec un témoin, il attend zéro condamné sur six.

## 4. Le masque

`FaceHidden = 100` : 933 × 100 / 1000 = 93, sous 200. Il n'est lu que si le visage est caché.

## 5. La distance

`Max(0, …)` protège d'un nombre trop petit, pas d'un nombre trop grand. À −20 m la proximité valait 1133. `Clamp` ferme les deux côtés.

Dans `Private/Sim/SimSight.cpp` :

```diff
-	const int64 Near = FMath::Max(0, 1000 - Distance * 1000 / FMath::Max(1, Range));
+	const int64 Near = FMath::Clamp(1000 - Distance * 1000 / FMath::Max(1, Range), 0, 1000);
```

## 6. Le cheveu

La division par 8 évite le piège : `AppearanceSeed % 5` et `% 8` lisent le même nombre. Diviser d'abord rend les deux indices indépendants : ensemble, ils désignent une personne sur quarante, et non sur huit.

Dans `Public/Sim/SimSight.h` :

```diff
-Cloth = 3, Tool = 4, Count };
+Cloth = 3, Tool = 4, Hair = 5, Count };
```

```diff
-	int32 FootprintPerMille = 500, ClothPerMille = 150;   // [P]
+	int32 FootprintPerMille = 500, ClothPerMille = 150;   // [P]
+	int32 HairPerMille = 80;
```

```diff
-VOXELAISIMULATIONMODULE_API int32 ClothColour(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API int32 ClothColour(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API int32 HairColour(const FSimWorld& World, FNpcId Npc);
```

Dans `Private/Sim/SimSight.cpp` :

```diff
-int32 SightAct(FSimWorld& World, const FSimAct& Act)
+int32 HairColour(const FSimWorld& World, FNpcId Npc)
+{
+	const FNpcRecord* R = World.FindNpc(Npc);
+	return R ? (int32)((R->Identity.AppearanceSeed / 8) % 5) : 0;   // cinq couleurs, independantes de la teinture
+}
+
+int32 SightAct(FSimWorld& World, const FSimAct& Act)
```

```diff
-	return Known;
-}
-
-int32 SightAt(
+	if (SgtDraw(World, 8, Act.Author.Value, 0) < Rules.HairPerMille) { SgtClue(World, EClueKind::Hair, HairColour(World, Act.Author), 40, Act.Meters); }
+	return Known;
+}
+
+int32 SightAt(
```

Dans `Private/Sim/SimJustice.cpp` :

```diff
-? 100 : -50; }
-				if (W == 0)
+? 100 : -50; }
+				else if (K.Kind == (uint8)EClueKind::Hair) { W = HairColour(World, X.Npc) == K.Value ? 100 : -50; }
+				if (W == 0)
```

## Le test complet

```cpp
namespace
{
	void ExoWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 9; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 60, Config);
		EnableDailyLife(World);
	}
	TArray<FNpcId> ExoAdults(const FSimWorld& World, int32 Count)
	{
		TArray<FNpcId> Out;
		TSet<uint32> Homes;
		for (const FNpcRecord& R : World.Population)
		{
			const FNpcId Id = R.Identity.Id;
			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
			if (Age < 20 || Age > 45 || Homes.Contains(R.State.Home.Value) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
			Homes.Add(R.State.Home.Value);
			Out.Add(Id);
			if (Out.Num() == Count) { break; }
		}
		return Out;
	}
	const EAutomationTestFlags ExoFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo9BTest, "VoxelSim.Exo.9B", ExoFlags)
bool FExo9BTest::RunTest(const FString&)
{
	// 1
	FSightRules R;
	TestEqual(TEXT("1a"), RecognisePerMille(R, 30, 1000, 800, false, false), 640);
	TestEqual(TEXT("1b"), RecognisePerMille(R, 30, 50, 800, false, false), 0);
	TestEqual(TEXT("1c"), RecognisePerMille(R, 30, 1000, 800, true, false), 192);
	// 4
	TestTrue(TEXT("4 : avant"), RecognisePerMille(R, 10, 1000, 1000, true, false) >= R.Believes);
	R.FaceHidden = 100;
	TestTrue(TEXT("4 : apres"), RecognisePerMille(R, 10, 1000, 1000, true, false) < R.Believes);
	// 5
	TestEqual(TEXT("5 : jamais mieux que de tout pres"), RecognisePerMille(FSightRules(), -20, 1000, 500, false, false), RecognisePerMille(FSightRules(), 0, 1000, 500, false, false));
	// 6
	FSimWorld World;
	ExoWorld(World, 2101);
	World.Justice.Sight.HairPerMille = 1000;
	const TArray<FNpcId> P = ExoAdults(World, 2);
	SightAt(World, EFactType::Struck, P[0], P[1], World.FindNpc(P[1])->State.Home);
	const FSimClue* Hair = World.Clues.FindByPredicate([](const FSimClue& C) { return C.Kind == (uint8)EClueKind::Hair; });
	TestTrue(TEXT("6 : un cheveu, de sa couleur"), Hair && Hair->Value == HairColour(World, P[0]));
	return true;
}
```
