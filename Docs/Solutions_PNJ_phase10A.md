# Solutions — phase 10A

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) 1000 + 150 × 15 / 20 = 1112,5, donc **1112**. b) 700 + 2 × 100 = **900**. c) **ordinaire** : « bon » commence à 1150.

## 2. Expliquer

Une vieille sauvegarde n'a pas ce champ : il vaut zéro partout. Avec `Poor = 0`, tout ce que le village possédait deviendrait mauvais, et se vendrait 40 % moins cher au premier marché.

## 3. Le bug

On part de la fin. Le bœuf usé est retiré, puis remis « neuf » : il **rejoint la première ligne**, qui compte maintenant 2. Une fiche est créée. La boucle passe à cette première ligne, la retire, et remet 2 bœufs : deux fiches de plus. **Trois fiches pour deux bœufs.** Il faut d'abord tout retirer dans une liste, puis tout remettre. L'essai `VoxelSim.Craft.OldSave` l'a trouvé dans le vrai code.

## 4. La grande fournée

`CuirePots` : (48 − 10 − 12) × 408 / 480 = 22. `GrandeFournee` : (96 − 20 − 16) × 408 / 720 = 34. Le double de pots pour seulement 1,5 fois le temps, et moins de bois par pot : c'est l'économie d'échelle. Le frein est ailleurs, il faut deux fois plus d'argile d'un coup. Aucune ligne de C++ : la poterie accepte toute recette qui demande un tour.

Dans `Content/SimCatalog/Recipes.json` :

```diff
-"Name": "CuirePots", 
+"Name": "GrandeFournee", "Inputs": [{"Good": "Argile", "Quantity": 20}, {"Good": "Bois", "Quantity": 8}], "Tools": [], "Equipment": ["Equipement.Tour"], "DurationMinutes": 720, "Skill": "Poterie", "MinLevel": 0, "Outputs": [{"Good": "Pot", "Quantity": 16}], "bExtraction": false },
+	{ "Name": "CuirePots", 
```

Dans `Content/SimCatalog/Jobs.json` :

```diff
-["ExtraireArgile", "CuirePots"]
+["ExtraireArgile", "CuirePots", "GrandeFournee"]
```

## 5. Deux fonctions

On compare chaque paire une fois. Trois ou quatre lignes au plus : une double boucle est ici plus claire qu'un ensemble.

Dans `Private/Sim/SimTrade.cpp` :

```diff
-	for (const FSimShop& S : World.Shops)
-	{
-		const FSimLocation* L = FindLocation(World, S.Place);
-		if (!L || L->Kind != ELocationKind::Workplace)
+	for (int32 i = 0; i < World.TownDuties.Num(); ++i)
+	{
+		for (int32 k = 0; k < i; ++k)
+		{
+			const FSimTownDuty& A = World.TownDuties[i];
+			const FSimTownDuty& B = World.TownDuties[k];
+			if (A.Kind == ETownDuty::HealerDay || B.Kind == ETownDuty::HealerDay || A.Holder != B.Holder) { continue; }
+			OutError = FString::Printf(TEXT("%u a deux fonctions"), A.Holder.Value);
+			return false;
+		}
+	}
+	for (const FSimShop& S : World.Shops)
+	{
+		const FSimLocation* L = FindLocation(World, S.Place);
+		if (!L || L->Kind != ELocationKind::Workplace)
```

## 6. Le maître

La fonction est pure : on l'essaie sans fabriquer une seule pièce. Le bonus passe par la note, donc il ne dépasse jamais ce qu'un bon outil apporte.

Dans `Public/Sim/SimTrade.h` :

```diff
-	int32 Luck = 100, Stuff = 30;
+	int32 Luck = 100, Stuff = 30;
+	int32 MasterYears = 10, PupilYears = 5, MasterBonus = 20;   // exercice 6 : un ancien corrige le geste
```

```diff
-/** La qualite de cette piece.
+/** Un ancien du meme metier au village, et lui encore debutant ? */
+VOXELAISIMULATIONMODULE_API bool HasMaster(const FSimWorld& World, const FNpcRecord& Maker);
+/** La qualite de cette piece.
```

Dans `Private/Sim/SimTrade.cpp` :

```diff
-EQuality CraftQuality(FSimWorld& World,
+bool HasMaster(const FSimWorld& World, const FNpcRecord& Maker)
+{
+	if (!TradeOn(World) || !Maker.State.Job.IsValid() || TradeYears(World, Maker, Maker.State.Job) >= World.Trade.PupilYears) { return false; }
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (IsSimulatedNpc(R) && R.Identity.Id != Maker.Identity.Id && R.State.Job == Maker.State.Job && TradeYears(World, R, R.State.Job) >= World.Trade.MasterYears) { return true; }
+	}
+	return false;
+}
+
+EQuality CraftQuality(FSimWorld& World,
```

```diff
-TradeSpeedOf(World, Maker) + Tool + Stuff + Luck)
+TradeSpeedOf(World, Maker) + Tool + Stuff + Luck + (HasMaster(World, Maker) ? T.MasterBonus : 0))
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


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo10ATest, "VoxelSim.Exo.Phase10A", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo10ATest::RunTest(const FString&)
{
	// 1. Predire
	const FTradeRules T;
	TestEqual(TEXT("1a"), TradeSpeed(T, 15 * (int64)T.MinutesPerYear, false), 1112);
	TestEqual(TEXT("1b"), TradeSpeed(T, 2 * (int64)T.MinutesPerYear, true), 900);
	TestTrue(TEXT("1c"), QualityFromNote(T, 1149) == EQuality::Common);

	// 4. La grande fournee
	FSimWorld World;
	ExoWorld(World, 4001);
	const FRecipeIndex Small = World.Catalog->FindRecipe(TEXT("CuirePots")), Big = World.Catalog->FindRecipe(TEXT("GrandeFournee"));
	if (!TestTrue(TEXT("4 : la recette existe"), Small.IsValid() && Big.IsValid())) { return false; }
	auto PerDay = [&World](FRecipeIndex R)
	{
		const FSimRecipeDef& D = World.Catalog->Recipe(R);
		int32 Gain = 0;
		for (const FSimQuantity& Q : D.Outputs) { Gain += World.Catalog->Good(Q.Good).ReferenceValue * Q.Quantity; }
		for (const FSimQuantity& Q : D.Inputs) { Gain -= World.Catalog->Good(Q.Good).ReferenceValue * Q.Quantity; }
		return Gain * 408 / D.DurationMinutes;
	};
	TestEqual(TEXT("4 : la petite"), PerDay(Small), 22);
	TestEqual(TEXT("4 : la grande"), PerDay(Big), 34);

	// 5. Deux fonctions pour une personne
	FString Error;
	TestTrue(TEXT("5 : le village est sain"), ValidateTrades(World, Error));
	FSimTownDuty A, B;
	A.Holder = B.Holder = World.Population[0].Identity.Id;
	A.Kind = ETownDuty::Crier;
	B.Kind = ETownDuty::Executioner;
	World.TownDuties = { A, B };
	TestFalse(TEXT("5 : deux fonctions, refuse"), ValidateTrades(World, Error));
	World.TownDuties.Reset();

	// 6. Le maitre
	FNpcRecord* Pupil = nullptr;
	FNpcRecord* Master = nullptr;
	FJobId Potter;
	for (const FSimJobDef& J : World.Jobs) { if (J.Name == TEXT("Potter")) { Potter = J.Id; } }
	for (FNpcRecord& R : World.Population)
	{
		if (R.State.Job == Potter) { R.State.Job = FJobId(); }
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 20) { continue; }
		if (!Pupil) { Pupil = &R; } else if (!Master) { Master = &R; }
	}
	Pupil->State.Job = Potter;
	Pupil->State.Skills.Reset();
	TestFalse(TEXT("6 : seul, pas de maitre"), HasMaster(World, *Pupil));
	Master->State.Job = Potter;
	Master->State.Skills.Reset();
	TradePractice(World, *Master, 12 * World.Trade.MinutesPerYear);
	TestTrue(TEXT("6 : un ancien est la"), HasMaster(World, *Pupil));
	TestFalse(TEXT("6 : l'ancien n'a pas de maitre"), HasMaster(World, *Master));
	return true;
}
```
