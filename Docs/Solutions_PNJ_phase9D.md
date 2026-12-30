# Solutions — phase 9D

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) non. b) oui : suggéré montre le prisonnier, après. c) **1** : l'air fait 1 m de côté, il faut 60 cm de libre, et la deuxième place devrait être à 80 cm.

## 2. Expliquer

La liste est triée par numéro de personne, et les places sont calculées depuis le même plan, sans hasard. Même rang, même place.

## 3. Le bug

La propriété est encore `COND_OwnerOnly` : les noms ne partent pas. Mais l'acteur lui-même arrive chez tous : un client triché sait combien de joueurs sont là, et la moindre propriété ajoutée plus tard sans cette condition fuirait. Deux protections valent mieux qu'une.

## 4. Le seau

Les pièces sont des données : le dessin, l'instanciation et la rotation du décor suivent sans une ligne de plus.

Dans `Private/TownLife/TownInterior.cpp` :

```diff
-80.0, 90.0, 12.0, 2);     // la paille
+80.0, 90.0, 12.0, 2);     // la paille
+		Box(-440.0 + 180.0 * c, -425.0, 25.0, 26.0, 26.0, 30.0, 0);      // le seau
```

## 5. Les prisonniers

`Rank / NumCells % 2` n'a que deux valeurs : huit places. Avec trois rangs écartés de 55 cm, il y en a douze, et il faut partir plus à gauche pour rester loin du mur.

Dans `Private/TownLife/TownInterior.cpp` :

```diff
-FVector(-535.0 + 180.0 * (Rank % NumCells) + (Rank / NumCells % 2) * 60.0, -330.0, 10.0)
+FVector(-555.0 + 180.0 * (Rank % NumCells) + (Rank / NumCells % 3) * 55.0, -330.0, 10.0)
```

## 6. La marmite

La fonction est pure : on l'essaie sans ouvrir de fenêtre. Le dessin tient en deux lignes.

Dans `Public/TownLife/TownInterior.h` :

```diff
-	/** Pur : cette scene dure se montre-t-elle a ce niveau ? */
+	/** Pur : ou poser une marmite. Faux : pas de place libre. */
+	VOXELTOWNLIFEMODULE_API bool PotSpot(const FTownRoom& Room, int32 People, FVector& Out);
+	/** Pur : cette scene dure se montre-t-elle a ce niveau ? */
```

Dans `Private/TownLife/TownInterior.cpp` :

```diff
-bool TownInterior::IsShown(EInsidePosture Posture, EHardScenes Level)
+bool TownInterior::PotSpot(const FTownRoom& Room, int32 People, FVector& Out)
+{
+	// Les deux dernieres places servent deja au tonneau et au coffre.
+	if (People < 1 || People >= Room.Spots.Num() - 2) { return false; }
+	Out = Room.Spots[People].Cm;
+	return true;
+}
+
+bool TownInterior::IsShown(EInsidePosture Posture, EHardScenes Level)
```

Dans `Private/TownLife/TownCrowdInside.cpp` :

```diff
-			// Un coffre et un tonneau aux deux dernieres places, si personne ne les prend.
+			FVector Pot;
+			if (TownInterior::PotSpot(*P.Room, P.View->People.Num(), Pot)) { Put(4, Pot + FVector(0.0, 0.0, 22.0), 0.f, FVector(48.0, 48.0, 44.0)); }
+			// Un coffre et un tonneau aux deux dernieres places, si personne ne les prend.
```

## Le test complet

```cpp

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo9DTest, "TownLife.Exo.9D", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo9DTest::RunTest(const FString&)
{
	using namespace TownInterior;
	// 1
	TestFalse(TEXT("1a"), IsShown(EInsidePosture::Pillory, EHardScenes::Suggested));
	TestTrue(TEXT("1b"), IsShown(EInsidePosture::Held, EHardScenes::Suggested));
	TArray<FRawSpot> Raw;
	FindSpots(FIntPoint(0, 0), FIntPoint(12, 12), 0, 10, [](int32 X, int32 Y, int32 Z) { return Z == 0 || X == 0 || Y == 0 || X == 11 || Y == 11 ? 1 : 0; }, Raw);
	TestEqual(TEXT("1c"), Raw.Num(), 1);
	// 4
	TArray<TownPrison::FPiece> Pieces;
	TownPrison::Pieces(false, Pieces);
	int32 Buckets = 0;
	for (const TownPrison::FPiece& B : Pieces) { Buckets += B.Size.Equals(FVector(26.0, 26.0, 30.0)) ? 1 : 0; }
	TestEqual(TEXT("4 : un seau par cellule"), Buckets, TownPrison::NumCells);
	// 5
	for (int32 a = 0; a < 12; ++a) { for (int32 b = 0; b < a; ++b) { TestTrue(TEXT("5 : douze places distinctes"), FVector::Dist(TownPrison::Anchor(EInsidePosture::Held, a).Cm, TownPrison::Anchor(EInsidePosture::Held, b).Cm) >= 50.0); } }
	// 6
	FTownRoom Room;
	for (int32 k = 0; k < 6; ++k) { Room.Spots.AddDefaulted_GetRef().Cm = FVector(100.0 * k, 0.0, 0.0); }
	FVector Pot;
	TestTrue(TEXT("6 : la premiere place libre"), PotSpot(Room, 3, Pot) && Pot.X == 300.0);
	TestFalse(TEXT("6 : piece pleine"), PotSpot(Room, 4, Pot));
	TestFalse(TEXT("6 : piece vide"), PotSpot(Room, 0, Pot));
	return true;
}
```
