# Solutions — phase 10D

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

Le voyage dure deux jours de 12 heures, donc 24 heures de route pour 56 000 m. a) 6 heures : **14 000**. b) 12 heures : **28 000**. La nuit ne compte pas. c) 12 + 3 = 15 heures : **35 000**.

## 2. Expliquer

Il a vu le vrai prix : certitude 1000. L'auberge raconte autre chose, avec 500 ou 700. Sans le `if`, un bruit effacerait ce qu'il a vu la veille. Mais une certitude perd 10 pour mille par jour : après trente à cinquante jours, ce qu'il a vu vaut moins que ce qu'on raconte, et il change d'avis. Le même test sert donc aux deux.

## 3. Le bug

`JnyFreeCart` ajoute parfois un lieu à `World.Locations`. Si le tableau n'a plus de place, il **déménage**, et `Home` pointe sur de la mémoire rendue. C'est faux seulement ce jour-là : le reste du temps, il y a une charrette libre, ou de la place en réserve. C'est pourquoi cent essais peuvent passer. On garde le **numéro** du foyer, jamais son adresse, et on le cherche de nouveau après l'ajout.

## 4. Les planches

Une ligne. Le foin prend beaucoup de place et ne vaut presque rien : une charrette pleine ne paierait pas ses bêtes. Le laisser à 0 évite de le calculer chaque jour pour chaque ville.

Dans `Private/Sim/SimTown.cpp` :

```diff
-		{ TEXT("Charrue"), 10 },
+		{ TEXT("Planche"), 2000 }, { TEXT("Charrue"), 10 },
```

## 5. Le garde payé deux fois

Deux places vides ont le même numéro, zéro. Il faut donc d'abord vérifier que le garde existe : sans cela, tous les voyages sans garde seraient refusés.

Dans `Private/Sim/SimJourney.cpp` :

```diff
-		if (J.State != EJourneyState::Selling && J.Arrive <= J.Depart)
+		if (J.Guards[0].IsValid() && J.Guards[0] == J.Guards[1]) { OutError = FString::Printf(TEXT("Voyage de %u : le meme garde deux fois"), J.Npc.Value); return false; }
+		if (J.State != EJourneyState::Selling && J.Arrive <= J.Depart)
```

## 6. La roue

`JourneyMeters` répartit la route entre le départ et l'arrivée. Si l'on ajoute cinq heures à l'arrivée, l'arrivée peut tomber en pleine nuit, et la charrette avance simplement moins vite partout. Le départ retardé garde une règle simple : tout se recalcule comme pour un départ normal.

Dans `Public/Sim/SimJourney.h` :

```diff
-	int32 SickWaitDays = 60;
+	int32 SickWaitDays = 60;
+	int32 WheelPerMille = 20, WheelHours = 5;   // exercice 6 : par 10 km, a pleine charge
```

```diff
-VOXELAISIMULATIONMODULE_API bool  JourneysOn(
+/** Exercice 6 : la chance, pour mille, de casser une roue. Pure. */
+VOXELAISIMULATIONMODULE_API int32 WheelRisk(const FJourneyRules& Rules, int32 RoadM, int32 Kg);
+VOXELAISIMULATIONMODULE_API bool  JourneysOn(
```

Dans `Private/Sim/SimJourney.cpp` :

```diff
-FIntPoint PointOnRoad(TConstArrayView<FIntPoint> Road, int32 Meters)
-{
+int32 WheelRisk(const FJourneyRules& Rules, int32 RoadM, int32 Kg)
+{
+	return (int32)FMath::Clamp<int64>((int64)Rules.WheelPerMille * RoadM * Kg / (10000ll * FMath::Max(1, Rules.CartKg)), 0, 500);
+}
+
+FIntPoint PointOnRoad(TConstArrayView<FIntPoint> Road, int32 Meters)
+{
```

```diff
-	if (J.Depart < World.Now) { J.Depart += SimTime::Day; }
-	J.Arrive = JnyArrival(World, J.Depart, World.Towns[Plan.Town].RoadM);
+	if (J.Depart < World.Now) { J.Depart += SimTime::Day; }
+	int64 Grams = 0;
+	for (const FSimStockLine& L : FindLocation(World, J.Cart)->Stock) { if (L.GoodIndex.IsValid()) { Grams += (int64)L.Quantity * World.Catalog->Good(L.GoodIndex).WeightG; } }
+	if (JnyDraw(World, 20, Npc.Value, (uint64)JnyToday(World)) < WheelRisk(Rules, World.Towns[Plan.Town].RoadM, (int32)(Grams / 1000))) { J.Depart += (int64)Rules.WheelHours * 3600; }
+	J.Arrive = JnyArrival(World, J.Depart, World.Towns[Plan.Town].RoadM);
```

## Le test complet

```cpp
namespace
{
	void ExoWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 60, Config);
		EnableDailyLife(World);
	}
}


#include "Sim/SimJourney.h"
#include "Sim/SimTown.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo10DTest, "VoxelSim.Exo.Phase10D", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo10DTest::RunTest(const FString&)
{
	// 1. Predire
	const FJourneyRules Rules;
	const FSimTime H = 3600, Depart = 6 * H, Arrive = SimTime::Day + 18 * H;
	TestEqual(TEXT("1a"), JourneyMeters(Rules, Depart, Arrive, 56000, 12 * H), 14000);
	TestEqual(TEXT("1b"), JourneyMeters(Rules, Depart, Arrive, 56000, 24 * H - 60), 28000);
	TestEqual(TEXT("1c"), JourneyMeters(Rules, Depart, Arrive, 56000, SimTime::Day + 9 * H), 35000);

	// 4. Les planches voyagent
	TestEqual(TEXT("4 : les planches"), TownNeedPerThousand(TEXT("Planche")), 2000);
	TestEqual(TEXT("4 : pas le foin"), TownNeedPerThousand(TEXT("Foin")), 0);

	// 5. Le meme garde deux fois
	FSimWorld World;
	ExoWorld(World, 4004);
	FSimLocation& Cart = World.Locations.AddDefaulted_GetRef();
	Cart.Id.Value = (uint32)World.Locations.Num();
	Cart.Kind = ELocationKind::Cart;
	FSimJourney J;
	J.Npc = World.Population[0].Identity.Id;
	J.Cart = Cart.Id;
	J.Depart = Depart;
	J.Arrive = Arrive;
	World.Journeys.Add(J);
	FString Error;
	TestTrue(TEXT("5 : aucun garde"), ValidateJourneys(World, Error));
	World.Journeys[0].Guards[0] = World.Population[1].Identity.Id;
	World.Journeys[0].Guards[1] = World.Population[2].Identity.Id;
	TestTrue(TEXT("5 : deux gardes"), ValidateJourneys(World, Error));
	World.Journeys[0].Guards[1] = World.Journeys[0].Guards[0];
	TestFalse(TEXT("5 : le meme deux fois"), ValidateJourneys(World, Error));

	// 6. La roue
	TestEqual(TEXT("6 : a vide"), WheelRisk(Rules, 50000, 0), 0);
	TestEqual(TEXT("6 : 10 km, pleine charge"), WheelRisk(Rules, 10000, Rules.CartKg), 20);
	TestEqual(TEXT("6 : 50 km"), WheelRisk(Rules, 50000, Rules.CartKg), 100);
	TestEqual(TEXT("6 : jamais plus d'une sur deux"), WheelRisk(Rules, 1000000, Rules.CartKg), 500);
	return true;
}
```
