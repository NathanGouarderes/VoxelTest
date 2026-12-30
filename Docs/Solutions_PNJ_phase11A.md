# Solutions — phase 11A

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) (40 + 20) × 5 = **300**. b) 1000, ramené au plafond : **950**. Même un savant peut se tromper. c) 60 × 350 / 100 = 210, puis la moitié, car personne ne le regarde : **105**. d) Le regard vaut 500 + 800 / 2 = 900 : 210 × 900 / 1000 = **189**.

## 2. Expliquer

Une école est un **numéro** en mémoire : sa place dans le fichier. Une école ajoutée au début décale toutes les autres. Sans cette ligne, tout le village changerait de religion en chargeant la partie. La sauvegarde écrit donc aussi la liste des **clés**, et `Now` traduit l'ancien numéro en nouveau. Une école retirée devient « aucune ».

## 3. Le bug

Moyenne de départ : 140 / 3 = 46. Dans l'ordre 30, 48, 62 : 30 est à 16 points, il passe à 31. La somme vaut alors 141 et la moyenne **47**. 62 n'est plus qu'à 15 points : il ne bouge pas. Résultat : **31, 48, 62**. Dans l'autre ordre : 62 est à 16 points, il passe à 61 ; la moyenne reste 46 ; 30 passe à 31. Résultat : **31, 48, 61**. La même maison donne deux réponses selon l'ordre du tableau. Il faut deux boucles : d'abord toutes les moyennes, puis tous les pas. C'est ce que fait `FthNewYear` avec `Sum` et `Num`.

## 4. La marée

Aucune ligne de C++. L'essai `NamesLiveInOneFile` échoue, car il attend dix écoles. Il a raison : il signale un vrai changement du contenu. On corrige alors son nombre, en connaissance de cause.

Dans `Content/SimCatalog/Religions.json` :

```diff
-[
-	{"Id": "KiMastery",
+[
+	{"Id": "ManaTide", "Power": "Mana", "Values": {"Family": 5}, "Traits": {"Curiosity": 1}, "Taboos": [{"Act": "Drink", "Weight": 200}, {"Act": "RefuseHelp", "Weight": 300}, {"Act": "BatheInSea", "Weight": 100, "bInactive": true}], "Explain": {"Natural": 100, "Balance": 100}, "Lean": {"Visit": 40}, "FeastMonth": 4, "FeastDay": 1},
+	{"Id": "KiMastery",
```

Dans `Content/SimCatalog/Names_fr.csv` :

```diff
-"School.KiSpirit.One",
+"School.ManaTide.One","marée"
+"School.ManaTide.Many","marées"
+"School.ManaTide.The","la marée"
+"School.ManaTide.Of","de la marée"
+"Feast.ManaTide","la grande marée"
+"Clergy.ManaTide","veilleur"
+"School.KiSpirit.One",
```

Dans `Content/SimCatalog/Names_en.csv` :

```diff
-"School.KiSpirit.One",
+"School.ManaTide.One","tide"
+"School.ManaTide.Many","tides"
+"School.ManaTide.The","the Tide"
+"School.ManaTide.Of","of the Tide"
+"Feast.ManaTide","the great tide"
+"Clergy.ManaTide","watcher"
+"School.KiSpirit.One",
```

## 5. Son propre élève

Une ligne. `IsValid()` d'abord : sans clergé et sans élève, les deux numéros valent zéro, et un village vide de clergé serait refusé.

Dans `Private/Sim/SimFaith.cpp` :

```diff
-	if (World.FaithStats.KiHostile > 0) {
+	if (World.Cult.Pupil.IsValid() && World.Cult.Pupil == FindClergy(World)) { OutError = TEXT("Le clerge est son propre eleve"); return false; }
+	if (World.FaithStats.KiHostile > 0) {
```

## 6. L'unité

La première fonction ne connaît ni le monde ni les maisons : quatre nombres suffisent pour l'essayer. La seconde ne fait que préparer sa liste. Si le résultat est faux, on sait tout de suite de quel côté chercher.

Dans `Public/Sim/SimFaith.h` :

```diff
-VOXELAISIMULATIONMODULE_API int32 SeesConjuredPerMille(
+VOXELAISIMULATIONMODULE_API int32 UnityPerMille(TArrayView<const uint8> Schools);
+VOXELAISIMULATIONMODULE_API int32 HomeUnity(const FSimWorld& World, FLocationId Home);
+VOXELAISIMULATIONMODULE_API int32 SeesConjuredPerMille(
```

Dans `Private/Sim/SimFaith.cpp` :

```diff
-int32 SeesConjuredPerMille(
+int32 UnityPerMille(TArrayView<const uint8> Schools)
+{
+	int32 Best = 0;
+	for (const uint8 A : Schools)
+	{
+		int32 Same = 0;
+		for (const uint8 B : Schools) { Same += A == B ? 1 : 0; }
+		Best = FMath::Max(Best, Same);
+	}
+	return Schools.Num() > 0 ? Best * 1000 / Schools.Num() : 0;
+}
+
+int32 HomeUnity(const FSimWorld& World, FLocationId Home)
+{
+	TArray<uint8, TInlineAllocator<16>> Schools;
+	for (int32 i = 0; i < World.Faiths.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (R.State.Home == Home && IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 14) { Schools.Add(World.Faiths[i].School); }
+	}
+	return UnityPerMille(Schools);
+}
+
+int32 SeesConjuredPerMille(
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


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo11ATest, "VoxelSim.Exo.Phase11A", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo11ATest::RunTest(const FString&)
{
	// 1. Predire
	TestEqual(TEXT("1a"), SeesConjuredPerMille(40, 20), 300);
	TestEqual(TEXT("1b"), SeesConjuredPerMille(100, 100), 950);
	FSimWorld World;
	ExoWorld(World, 5001);
	const int32 i = World.Population.IndexOfByPredicate([&World](const FNpcRecord& R) { return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 30 && R.Identity.Id != FindClergy(World); });
	const FNpcRecord& Someone = World.Population[i];
	World.Faiths[i].School = SchoolByName(World, TEXT("KiMastery"));
	World.Faiths[i].Faith = 60;
	World.Cult.Dominant = SchoolByName(World, TEXT("ManaStudy"));
	TestEqual(TEXT("1c : seul de son ecole"), TabooCost(World, Someone, ETaboo::Drink), 105);
	World.Cult.Dominant = World.Faiths[i].School;
	World.Cult.DominantShare = 800;
	TestEqual(TEXT("1d : au milieu des siens"), TabooCost(World, Someone, ETaboo::Drink), 189);

	// 4. La maree
	const uint8 Tide = SchoolByName(World, TEXT("ManaTide"));
	if (!TestTrue(TEXT("4 : l'ecole existe"), Tide != FaithSchool::None)) { return false; }
	TestTrue(TEXT("4 : c'est du mana"), PowerOfSchool(World, Tide) == EPowerSource::Mana);
	TestEqual(TEXT("4 : trois interdits"), SchoolDef(World, Tide)->Taboos.Num(), 3);
	TestEqual(TEXT("4 : son nom"), SimNameTextIn(TEXT("fr"), TEXT("School.ManaTide.Of")), FString(TEXT("de la marée")));

	// 5. Le clerge n'est pas son propre eleve
	FString Error;
	World.Cult.Pupil = FNpcId();
	TestTrue(TEXT("5 : sans eleve"), ValidateFaith(World, Error));
	World.Cult.Pupil = FindClergy(World);
	TestFalse(TEXT("5 : lui-meme"), ValidateFaith(World, Error));

	// 6. L'unite d'une maison
	const uint8 Mixed[] = { 1, 2, 1, 1 }, Alone[] = { 4 }, Split[] = { 1, 2, 3 };
	TestEqual(TEXT("6 : trois sur quatre"), UnityPerMille(Mixed), 750);
	TestEqual(TEXT("6 : seul"), UnityPerMille(Alone), 1000);
	TestEqual(TEXT("6 : chacun la sienne"), UnityPerMille(Split), 333);
	TestEqual(TEXT("6 : maison vide"), UnityPerMille(TArrayView<const uint8>()), 0);
	const int32 Before = HomeUnity(World, Someone.State.Home);
	TestTrue(TEXT("6 : dans le village"), Before > 0 && Before <= 1000);
	return true;
}
```
