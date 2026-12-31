# Solutions — phase 11D

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) La racine cubique de 8 000 000 est 200, fois 4 : **800**. b) La racine est 10 000, fois 4 : 40 000, ramené au plafond : **5 000**. c) Moyenne des parents 60, puis (60 + 30) / 2 = 45, à 15 près : **de 30 à 60**. d) 60 × 10 / 30 = **20** : `D.Before * FMath::Clamp(Today - D.Day, 0, Back) / Back`.

## 2. Expliquer

Si la chance dépendait de la force, il suffirait de compter pendant des siècles pour savoir qui est le plus fort. Le secret fuirait sans être écrit nulle part. Sans `Date.Year`, la clé serait la même chaque année, et le tirage aussi : un « dieu » viderait ses fidèles tous les ans, ou jamais.

## 3. Le bug

Le jour 110, il en est à 20. Cette version écrit donc 20 dans `Before`. Le jour 200, il a **20** au lieu de **60** : quarante points perdus pour toujours. Le vrai code n'écrit `Before` que s'il crée la ligne. Si elle existe déjà, seul le jour change.

## 4. La courbe

Une ligne. 8 000 + 9 000 = 17 000, toujours sous 20 000. `VoxelSim.Legend.PrayerIsACubeRoot` échoue, car il attend 5 000 au plus. Il a raison de le signaler : on corrige son nombre en connaissance de cause. Le plafond peut monter jusqu'à **11 999** : à 12 000, le plus fort « dieu » égalerait le plus faible grand maître. Le tableau du cours ne change pas : même 100 millions de fidèles restent sous l'ancien plafond.

Dans `Public/Sim/SimLegend.h` :

```diff
-	int32 PrayerCap = 5000,
+	int32 PrayerCap = 9000,
```

## 5. Née demain

Une ligne, dans la boucle qui visite déjà les branches.

Dans `Private/Sim/SimLegend.cpp` :

```diff
-	for (const FSimBranch& B : L.Branches)
-	{
-		if ((B.Dropped == 0 && B.Added == 0)
+	for (const FSimBranch& B : L.Branches)
+	{
+		if (B.BornDay > LegToday(World)) { OutError = FString::Printf(TEXT("Branche %u : nee dans l'avenir"), B.Group); return false; }
+		if ((B.Dropped == 0 && B.Added == 0)
```

## 6. La plus longue foi

La fonction pure reçoit le jour : on peut donc essayer n'importe quelle date sans faire vieillir un monde. Une branche vivante grandit avec le temps, c'est ce que vérifie la seconde mesure.

Dans `Public/Sim/SimLegend.h` :

```diff
-VOXELAISIMULATIONMODULE_API bool LegendOn(
+/** La plus longue vie d'une branche, en jours. Une vivante compte jusqu'a Today. */
+VOXELAISIMULATIONMODULE_API int32 LongestBranchDays(TArrayView<const FSimBranch> Branches, int32 Today);
+VOXELAISIMULATIONMODULE_API int32 LongestFaithDays(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool LegendOn(
```

Dans `Private/Sim/SimLegend.cpp` :

```diff
-bool ValidateLegends(const FSimWorld& World, FString& OutError)
+int32 LongestBranchDays(TArrayView<const FSimBranch> Branches, int32 Today)
+{
+	int32 Best = 0;
+	for (const FSimBranch& B : Branches) { Best = FMath::Max(Best, (B.EndDay != 0 ? B.EndDay : Today) - B.BornDay); }
+	return Best;
+}
+
+int32 LongestFaithDays(const FSimWorld& World) { return LongestBranchDays(World.Legends.Branches, LegToday(World)); }
+
+bool ValidateLegends(const FSimWorld& World, FString& OutError)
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


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo11DTest, "VoxelSim.Exo.Phase11D", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo11DTest::RunTest(const FString&)
{
	// 1. Predire (b change avec l'exercice 4 : le plafond passe de 5000 a 9000)
	const FLegendRules Rules;
	TestEqual(TEXT("1a"), PrayerForce(8000000), (int64)800);
	TestEqual(TEXT("1b et 4 : le plafond"), PrayerForce(1000000000000), (int64)Rules.PrayerCap);
	FLegendRules NoGift;
	NoGift.GiftPerMille = 0;
	int32 Least = 100, Most = 0;
	for (uint64 Seed = 1; Seed <= 5000; ++Seed) { const int32 V = BornPotential(NoGift, 70, 50, Seed); Least = FMath::Min(Least, V); Most = FMath::Max(Most, V); }
	TestEqual(TEXT("1c : au moins"), Least, 30);
	TestEqual(TEXT("1c : au plus"), Most, 60);

	// 4. Le plus fort dieu possible (8000) reste sous le plus faible grand maitre (20000)
	TestEqual(TEXT("4 : le nouveau plafond"), PrayerForce(MAX_int64), (int64)9000);
	TestTrue(TEXT("4 : Julien reste au-dessus"), 8000 + PrayerForce(MAX_int64) < 20000);

	// 5. Une branche ne nait pas demain
	FSimWorld World;
	ExoWorld(World, 5401);
	AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
	const int32 Today = (int32)(World.Now / SimTime::Day);
	FString Error;
	TestTrue(TEXT("5 : l'energie est tiree"), World.Legends.bSeeded);
	FSimBranch Branch;
	Branch.BornDay = Today; Branch.Dropped = 1;
	World.Legends.Branches.Add(Branch);
	TestTrue(TEXT("5 : nee aujourd'hui"), ValidateLegends(World, Error));
	World.Legends.Branches[0].BornDay = Today + 10;
	TestFalse(TEXT("5 : nee dans dix jours"), ValidateLegends(World, Error));

	// 6. La plus longue foi
	FSimBranch Two[2];
	Two[0].BornDay = 100; Two[0].EndDay = 500;
	Two[1].BornDay = 700;
	TestEqual(TEXT("6 : la morte a dure plus longtemps"), LongestBranchDays(Two, 1000), 400);
	TestEqual(TEXT("6 : puis la vivante la depasse"), LongestBranchDays(Two, 1600), 900);
	TestEqual(TEXT("6 : aucune"), LongestBranchDays(TArrayView<const FSimBranch>(), 1000), 0);
	World.Legends.Branches[0].BornDay = Today - 30;
	TestEqual(TEXT("6 : celle du monde"), LongestFaithDays(World), 30);
	return true;
}
```
