# Solutions — phase 9A

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) 450 − 60 + 100 = **490**. b) L'avantage est limité à 150 : 450 + 150 + 250 = **850**, qui est aussi le maximum. c) 800 + 2 × (−50) − 130 × 2 = **440**.

## 2. Expliquer

L'envie seule ne mène jamais à un meurtre. L'envieux peut encore médire, menacer, saboter, agresser. Pour tuer, il faut une autre cause : la terre, l'amour, un proche tué.

## 3. Le bug

`FightIsSame` échoue. L'heure entre dans le tirage : un combat étalé sur quinze secondes devant un joueur lirait des heures différentes, donc d'autres coups. **En s'approchant, le joueur changerait qui gagne.** `F.Index` est la bonne clé.

## 4. La hache

À la fin, juste avant `Count` : la position est écrite dans les sauvegardes. Insérée au milieu, elle changerait les couteaux des anciennes parties en épées.

Dans `Public/Sim/SimFight.h` :

```diff
-Fire = 6, Count };   // Fire
+Fire = 6, Axe = 7, Count };   // Fire
```

Dans `Private/Sim/SimFight.cpp` :

```diff
-		{ TEXT("feu"),            0,   0 },   // jamais dans un combat
+		{ TEXT("feu"),            0,   0 },   // jamais dans un combat
+		{ TEXT("hache"),        400,  80 },
```

## 5. L'alité

La règle va dans la porte, et nulle part ailleurs : la bagarre, la taverne et la vengeance passent toutes par elle. Le meurtre, `Kill`, n'est pas concerné par cet énoncé.

Dans `Private/Sim/SimConflict.cpp` :

```diff
-	if (CflSpouses(World, *A, *T)) { return false; }
+	if (CflSpouses(World, *A, *T)) { return false; }
+	if (Kind == EViolenceKind::Assault && IsBedridden(World, Target)) { return false; }   // on ne frappe pas un alite
```

## 6. La prudence

Le champ `Prudence` n'est pas nécessaire au calcul. Il sert à **expliquer** la décision dans la fiche et dans le test.

Dans `Public/Sim/SimConflict.h` :

```diff
-	int32 DependantWeight = 100, DependantMax = 400;
+	int32 DependantWeight = 100, DependantMax = 400;
+	int32 OldFrom = 50, OldPerYear = 15, OldMax = 300;   // exercice 6 : la prudence de l'age
```

```diff
-Dependants = 0, Calm = 0;
+Dependants = 0, Calm = 0, Prudence = 0;
```

Dans `Private/Sim/SimConflict.cpp` :

```diff
-		Out.Calm = FriendCalm * S / 5;
+		Out.Calm = FriendCalm * S / 5;
+		Out.Prudence = S >= 3 ? FMath::Clamp((H->GetAgeYears(World.Now) - C.OldFrom) * C.OldPerYear, 0, C.OldMax) : 0;
```

```diff
-- Out.Dependants - Out.Calm > Bar
+- Out.Dependants - Out.Calm - Out.Prudence > Bar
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


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo9ATest, "VoxelSim.Exo.9A", ExoFlags)
bool FExo9ATest::RunTest(const FString&)
{
	// 1
	const FFightRules F;
	TestEqual(TEXT("1a"), FightHitPerMille(F, 1, 100, false), 490);
	TestEqual(TEXT("1b"), FightHitPerMille(F, 0, 400, true), 850);
	TestEqual(TEXT("1c"), FightGoOnPerMille(F, -50, 2, 0), 440);
	// 4
	FCalculatedFight Fight;
	const FFightMeasure Tool = MeasureFights(Fight, F, EFightIntent::Brawl, EFightWeapon::Tool, EFightWeapon::Tool, false, 4000);
	const FFightMeasure Axe = MeasureFights(Fight, F, EFightIntent::Brawl, EFightWeapon::Axe, EFightWeapon::Axe, false, 4000);
	const FFightMeasure Blade = MeasureFights(Fight, F, EFightIntent::Brawl, EFightWeapon::Blade, EFightWeapon::Blade, false, 4000);
	TestTrue(TEXT("4 : entre l'outil et l'epee"), Tool.StrongWounded < Axe.StrongWounded && Axe.StrongWounded < Blade.StrongWounded);
	// 5
	FSimWorld World;
	ExoWorld(World, 2100);
	const TArray<FNpcId> P = ExoAdults(World, 3);
	TestTrue(TEXT("5 : debout, permis"), IsAllowedTarget(World, P[0], P[1], EViolenceKind::Assault));
	AddInjury(World, P[1], EFightPart::Leg, EWoundSeverity::Grave, EFightWeapon::Tool);
	TestTrue(TEXT("5 : il est alite"), IsBedridden(World, P[1]));
	TestFalse(TEXT("5 : alite, interdit"), IsAllowedTarget(World, P[0], P[1], EViolenceKind::Assault));
	// 6
	FSimGrievance G;
	G.Holder = P[0]; G.Target = P[2]; G.Force = 700; G.Stage = 3;
	G.CauseBits = (uint8)EGrievanceCause::Land;
	FNpcRecord* R = World.FindNpc(P[0]);
	R->Identity.BirthTime = World.Now - 30 * SimTime::Year;
	const FSimConflictChoice Young = WeighConflict(World, G);
	R->Identity.BirthTime = World.Now - 60 * SimTime::Year - SimTime::Day;
	const FSimConflictChoice Old = WeighConflict(World, G);
	TestTrue(TEXT("6 : une etape grave est pesee"), (int32)Young.Tried >= 3 && (int32)Old.Tried >= 3);
	TestEqual(TEXT("6 : trente ans, aucune prudence"), Young.Prudence, 0);
	TestEqual(TEXT("6 : soixante ans"), Old.Prudence, 150);
	return true;
}
```
