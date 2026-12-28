# Solutions — phase 8B

Toutes ces solutions ont été compilées et testées, puis retirées du code.

## 1. 567 et 433

- La dot rejoint le tas : 1000 + 300 = 1300, à partager en 3.
- Aînée : 2/3 de 1300 = 866 (tronqué), moins 300 déjà reçus = 566. Cadet : 433.
- 566 + 433 = 999. Le denier perdu par l'arrondi va au premier : **567 et 433**.

## 2. Un évènement périmé

Un habitant attrape la grippe le jour 0 : fin prévue le jour 8. Le jour 5, il attrape la peste, plus meurtrière : elle remplace
la grippe, fin prévue le jour 17. L'évènement du jour 8 est **toujours dans la file** : on ne retire pas un évènement d'un tas. Sans la
comparaison, il terminerait la peste au bout de trois jours. Avec elle, sa date ne correspond plus : il est ignoré.

## 3. L'arrondi disparaît

Il manque `Out[0] += Pool - Given;`. Avec `ShareOut(100, { 1, 1, 1 }, {}, Out)`, les parts valent 33, 33, 33 : un denier est
détruit. `VoxelSim.Family.Tables` vérifie mille partages au hasard, et `Family.ThreeGenerations` que l'argent total du village
ne bouge pas en 60 ans.

## 4. La rougeole

```cpp
	Diseases.Last().bPlague = true;
	Add(TEXT("rougeole"), 10,  7, 150, 90,  30,   5, -1,    8 * Year, 0,   Year - 1);
```

**Après** la ligne `bPlague`, qui parle de « la dernière ». Placée avant, la rougeole deviendrait la peste. Et toujours à la fin du
tableau, car les sauvegardes gardent la position.

## 5. Les immunisés

```cpp
int32 CountImmune(const FSimWorld& World, int32 Disease)
{
	int32 N = 0;
	for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) && IsImmune(World, R.Identity.Id, Disease) ? 1 : 0; }
	return N;
}
```

Le premier jour, les grands sont **déjà** immunisés : la simulation suppose qu'ils ont eu, enfants, toute maladie à immunité définitive.
Ta nouvelle ligne en profite sans aucun code. (En écrivant cet exercice, j'avais prédit zéro. Le test m'a corrigé : 87.)

Compter les lignes de `World.Immunities` donnerait trop : les immunités expirées n'en sortent qu'au nouvel an.

## 6. Le soignant immunisé

```cpp
	int32 CareImmunePerMille = 1300;                     // FHealthRules, SimHealth.h
```
```cpp
		// AddHealthOptions, juste apres la distance
		if (IsImmune(World, R.Identity.Id, I.Disease)) { Pull = FMath::Min<int64>(One, Pull * H.CareImmunePerMille / 1000); }
```

La borne compte : `Combine` attend des notes entre 0 et 1000. On compare l'immunité à `I.Disease`, pas à n'importe laquelle.
Dans un vrai village, personne ne *saurait* qu'il est immunisé : ici, « j'ai déjà eu ça » est une connaissance raisonnable.

## Le test complet

Les outils (`SolMakeWorld`, `SolStrangers`, `SolLike`) sont dans les solutions de la 8A.

```cpp
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSolBTest, "VoxelSim.Solutions.B", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSolBTest::RunTest(const FString& Parameters)
{
	TArray<int64> Out;
	ShareOut(1000, { 2, 1 }, { 300, 0 }, Out);
	TestTrue(FString::Printf(TEXT("B1 : %lld et %lld"), Out[0], Out[1]), Out[0] == 567 && Out[1] == 433);

	FSimWorld World;
	SolMakeWorld(World);
	const TArray<FNpcId> S = SolStrangers(World, 2);
	if (!TestEqual(TEXT("deux inconnus"), S.Num(), 2)) { return false; }
	const int32 Measles = World.Health.Diseases.Num() - 1;
	TestEqual(TEXT("B4 : la cinquieme"), FString(World.Health.Diseases[Measles].Name), FString(TEXT("rougeole")));
	TestTrue(TEXT("B4 : la peste reste la peste"), World.Health.Diseases[3].bPlague && !World.Health.Diseases[Measles].bPlague);
	const int32 Grown = CountImmune(World, Measles);
	TestTrue(FString::Printf(TEXT("B5 : %d grands l'ont deja eue enfants"), Grown), Grown > 0 && Grown < World.Population.Num());
	World.Immunities.RemoveAll([Measles](const FSimImmunity& X) { return X.Disease == Measles; });   // un village qui ne l'a jamais connue
	TestEqual(TEXT("B5 : plus personne"), CountImmune(World, Measles), 0);

	const FNpcId Carer = S[0], Patient = S[1];
	SolLike(World, Carer, Patient, 40);
	TestTrue(TEXT("il attrape la rougeole"), CatchDisease(World, Patient, Measles));
	World.Now += 11 * SimTime::Day;                               // l'incubation est finie : on le voit malade
	for (FSimIllness& I : World.Illnesses) { if (I.Npc == Patient) { I.Severity = (uint8)EIllnessSeverity::Grave; } }
	WitnessFact(World, Carer, EFactType::Sick, Patient, Measles + 1);
	auto Bond = [&]()
	{
		FActivityOptions Options;
		AddHealthOptions(World, *World.FindNpc(Carer), Options);
		for (const FActivityOption& O : Options) { if (O.Option == EActivityOption::Care) { return O.Score; } }
		return 0;
	};
	const int32 Before = Bond();
	FSimImmunity I;
	I.Npc = Carer;
	I.Disease = (uint8)Measles;
	I.UntilDay = MAX_int32;
	World.Immunities.Insert(I, Algo::LowerBoundBy(World.Immunities, ((uint64)Carer.Value << 8) | (uint64)Measles, [](const FSimImmunity& X) { return ((uint64)X.Npc.Value << 8) | X.Disease; }));
	TestEqual(TEXT("B5 : un seul"), CountImmune(World, Measles), 1);
	const int32 After = Bond();
	AddInfo(FString::Printf(TEXT("B6 : envie de soigner %d puis, immunise, %d"), Before, After));
	TestTrue(TEXT("B6 : il vient plus volontiers"), Before > 0 && After > Before);
	return true;
}
```
