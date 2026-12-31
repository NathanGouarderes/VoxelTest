# Solutions — phase 11B

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) `ERole::Judges` : des juges nommés. b) `ERole::Assembly` : le village réuni. c) **50** : une loi ne bouge que de cinq points, même sur commande. d) 40 × (1000 + 300) / 1000 = **52**.

## 2. Expliquer

Les cours sont calculées sur d'autres fils pendant la journée. Sans attendre, on sauverait une cour à moitié avancée : quelqu'un parti de chez lui et arrivé nulle part. Cela dépendrait de la vitesse des fils à cet instant : une fois sur cent peut-être, et jamais pendant que tu cherches. Un défaut qui dépend du temps se corrige en raisonnant, pas en réessayant.

## 3. Le bug

Il manque `World.InitialMoneyTotal -= Purse;`. `NothingLost` additionne tous les mondes : l'argent a bien changé de poche. `CheckSimInvariants` regarde **un seul** monde et compare à ce qu'il devrait contenir. Quand de l'argent sort, il faut aussi baisser cette attente. C'est ce que `CrtMove` fait des deux côtés.

## 4. Sombreval

Aucune ligne de C++. La carte est découpée en bandes, et chaque bande reçoit un pays selon le **nombre** de pays : passer de quatre à cinq redistribue les bandes. Les villes changent donc de pays, et avec elles les péages.

Dans `Content/SimCatalog/Countries.json` :

```diff
-"MarketDay": 1, "RestDay": 5 }
-]
+"MarketDay": 1, "RestDay": 5 },
+	{ "Id": "Sombreval", "Name": "Sombreval", "Regime": "Kingdom", "Money": "deniers", "School": "FamilyChoice", "bAdventurerGuild": false,
+		"Rent": 83, "MarketTax": 20, "Mill": 50, "Oven": 40, "HomeTax": 30, "Tithe": 50, "UsuryTolerance": 0, "Learning": 25, "Tolerance": 30, "Law": 30, "Toll": 10, "Measure": 1000, "MarketDay": 2, "RestDay": 6 }
+]
```

## 5. Arrivée avant le départ

Une boucle dans `ValidateRealm`. `ArrivesDay > 0` d'abord, pour laisser passer les lois des autres pays.

Dans `Private/Sim/SimRealm.cpp` :

```diff
-	for (int32 k = 1; k < M.Mail.Num(); ++k) {
+	for (const FSimLaw& L : M.Laws) { if (L.ArrivesDay > 0 && L.ArrivesDay < L.Day) { OutError = TEXT("Une loi arrive avant d'etre decidee"); return false; } }
+	for (int32 k = 1; k < M.Mail.Num(); ++k) {
```

## 6. Le plus long calme

Les lois sont triées parce que `DecideLaw` les ajoute toujours à la fin (`World.Realm.Laws.Add(L)`) et que le jour ne recule jamais. La fonction pure s'essaie avec quatre nombres, sans créer de monde.

Dans `Public/Sim/SimRealm.h` :

```diff
-VOXELAISIMULATIONMODULE_API int32 AsylumDays(
+VOXELAISIMULATIONMODULE_API int32 LongestCalm(TArrayView<const int32> Days);
+VOXELAISIMULATIONMODULE_API int32 CountryCalm(const FSimWorld& World, int32 Country);
+VOXELAISIMULATIONMODULE_API int32 AsylumDays(
```

Dans `Private/Sim/SimRealm.cpp` :

```diff
-int32 AsylumDays(const FSimWorld& World) {
+int32 LongestCalm(TArrayView<const int32> Days)
+{
+	int32 Best = 0;
+	for (int32 i = 1; i < Days.Num(); ++i) { Best = FMath::Max(Best, Days[i] - Days[i - 1]); }
+	return Best;
+}
+
+int32 CountryCalm(const FSimWorld& World, int32 Country)
+{
+	TArray<int32> Days;
+	for (const FSimLaw& L : World.Realm.Laws) { if (L.Country == Country) { Days.Add(L.Day); } }
+	return LongestCalm(Days);
+}
+
+int32 AsylumDays(const FSimWorld& World) {
```

## Le test complet

```cpp
namespace
{
	void ExoWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 11; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 60, Config);
		EnableDailyLife(World);
	}
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo11BTest, "VoxelSim.Exo.Phase11B", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo11BTest::RunTest(const FString&)
{
	// 1. Predire
	TestTrue(TEXT("1a"), WhoDecides(ERegime::Council, EMatter::HighJustice) == ERole::Judges);
	TestTrue(TEXT("1b"), WhoDecides(ERegime::Clans, EMatter::LocalLaw) == ERole::Assembly);
	FPopulationGenParams P;
	P.WorldSeed = 5201; P.TownId = 11; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
	FSimWorldConfig Config;
	Config.Catalog = LoadDefaultSimCatalog();
	Config.DailyLife.bUseUtility = true;
	Config.TownSeeds = MakeTestTowns(5201, FIntPoint(0, 0), 8);
	FSimWorld World;
	CreateSimWorld(World, P, FSimRules(), 40, Config);
	EnableDailyLife(World);
	AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
	if (!TestTrue(TEXT("les pays existent"), World.Realm.bSeeded)) { return false; }
	const int32 Mine = World.Realm.Mine, Other = Mine == 0 ? 1 : 0;
	World.Realm.States[Other].Def.HomeTax = 45;
	DecideLaw(World, Other, ELaw::Tax, 60, ELawReason::Command);
	TestEqual(TEXT("1c"), World.Realm.States[Other].Def.HomeTax, 50);
	World.Realm.States[Other].Def.Toll = 40;
	World.Realm.States[Mine].Relation[Other] = -60;
	TestEqual(TEXT("1d"), TollInto(World, World.Realm.States[Other].Def.Id), 52);

	// 4. Sombreval
	const TSharedPtr<const FCountryBook> Book = LoadDefaultCountries();
	const FCountryDef* Dark = Book->List.FindByPredicate([](const FCountryDef& C) { return C.Id == TEXT("Sombreval"); });
	if (!TestTrue(TEXT("4 : le pays existe"), Dark != nullptr)) { return false; }
	TestTrue(TEXT("4 : un royaume barbare"), Dark->Regime == ERegime::Kingdom && IsBarbarous(*Dark));

	// 5. Une loi n'arrive pas avant d'etre decidee
	FString Error;
	TestTrue(TEXT("5 : un monde sain"), ValidateRealm(World, Error));
	FSimLaw Law;
	Law.Country = (uint8)Mine; Law.Day = 100; Law.ArrivesDay = 99;
	World.Realm.Laws.Add(Law);
	TestFalse(TEXT("5 : la veille"), ValidateRealm(World, Error));

	// 6. Le plus long calme
	const int32 Four[] = { 100, 500, 1200, 1600 }, One[] = { 100 };
	TestEqual(TEXT("6 : quatre lois"), LongestCalm(Four), 700);
	TestEqual(TEXT("6 : une seule"), LongestCalm(One), 0);
	TestEqual(TEXT("6 : aucune"), LongestCalm(TArrayView<const int32>()), 0);
	return true;
}
```
