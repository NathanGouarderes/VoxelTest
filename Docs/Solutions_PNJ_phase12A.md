# Solutions — phase 12A

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

- a) 29 / 20 = 1,45 : entre 1 et 1,5 rayon, donc la ligne **1**, grave.
- b) À 300, **inhabitable** : la comparaison est « supérieur ou égal ». À 299, seulement abîmée.
- c) 4500 sur 10 000 est exactement la part encore vivante à **24 heures**.
- d) Une blessure grave divise par deux : **12 heures**.

## 2. La ligne

Le maire calme ceux qui sont à moins de 20 m. Mais il choisit, lui aussi, et il peut fuir. Une personne qui fuit n'est plus une voix calme.

Si l'on relisait les voix à chaque paquet, le premier paquet entendrait le maire, et le deuxième non. Le résultat dépendrait de la taille des paquets, donc du serveur. Deux machines n'auraient plus le même village.

En lisant les voix **une fois pour toute la vague**, on répond à la question « qui était calme quand c'est arrivé ? ». Cette réponse ne dépend pas du découpage. `VoxelSim.Disaster.BatchesSameResult` compare les deux mondes à l'octet près.

## 3. Le bug

La stupeur demande une minute, mais la deuxième ligne lui en donne quinze. Quinze minutes plus tard, la personne se réveille et choisit. `Before->Minute` date de plus de cinq minutes : `bJustFroze` est faux. Si sa peur est restée forte, elle se fige à nouveau. Et ainsi de suite.

Aucune des deux lignes n'est fausse seule. La durée minimale est utile pour les activités ordinaires. La fenêtre de cinq minutes suffisait pour une stupeur d'une minute.

Il fallait changer **les deux**, pour deux raisons différentes. La durée : une réaction au danger n'est pas une activité ordinaire, elle échappe au minimum. La fenêtre : « il s'est figé il y a peu » ne doit pas dépendre de la dernière réaction, mais de la dernière **stupeur**. C'est le rôle de `FrozeMinute`.

La leçon : un compteur qui dépasse le nombre de personnes est un signal. Ici, c'est lui qui a montré le défaut, pas un essai.

## 4. Une huitième réaction

`Public/Sim/SimDisaster.h`

```diff
-Fight = 6, Freeze = 7, Count };
+Fight = 6, Freeze = 7, Warn = 8, Count };
```

`Private/Sim/SimDisaster.cpp`

```diff
-TEXT("rester fige") };
+TEXT("rester fige"), TEXT("donner l'alerte") };
 	static_assert
+		// Donner l'alerte : il a peur, mais pas trop, et il pense aux voisins.
+		if (Age >= 14 && Fear < 600 && !P.bFalse)
+		{
+			Add(EReaction::Warn, EReactTerm::Kindness, 350 + PersonalityAt(World, *R, EPersonalityAxis::Sociability) * 3);
+			Add(EReaction::Warn, EReactTerm::Courage, Courage * 2);
+		}
 		// Rester fige, une minute au plus.
+		case EReaction::Warn:    C.DurationMinutes = 2; break;
 		default:                 C.DurationMinutes = 1; break;
+	case EReaction::Warn:                                       // ceux qui n'ont encore rien fait, a 40 m, levent la tete
+	{
+		const FIntPoint Here = NpcPositionMeters(World, *World.FindNpc(Id), World.Now);
+		for (const FNpcRecord& O : World.Population)
+		{
+			if (!IsSimulatedNpc(O) || O.Identity.Id == Id || DisSq(NpcPositionMeters(World, O, World.Now), Here) > 40 * 40) { continue; }
+			const FSimReaction* Did = FindReaction(World, O.Identity.Id);
+			if (Did && Did->Minute >= DisMinute(World) - 60) { continue; }   // sans cette ligne, deux crieurs se repondraient sans fin
+			FSimPendingReaction P;
+			P.Npc = O.Identity.Id;
+			P.X = World.LastDanger.X; P.Y = World.LastDanger.Y;
+			P.RadiusM = 5;
+			P.Fear = 450;
+			World.PendingReactions.Add(P);
+		}
+		break;
+	}
 	case EReaction::Help:
```

Le compilateur s'arrête sur `static_assert` : « un nom par reaction ». C'est voulu. Une énumération qui grandit sans son nom est un oubli classique ; ici, il ne peut pas passer.

Sans le contrôle « n'a encore rien fait », deux personnes côte à côte se répondraient : la première crie, la deuxième crie, la première choisit à nouveau… La file ne se viderait jamais.

Une sauvegarde d'hier devient **illisible** : `Score` a une case par réaction, et la lecture en attend maintenant neuf au lieu de huit. Dans le vrai jeu, il faut une nouvelle version de sauvegarde, et lire huit cases quand la version est ancienne. Ajouter à la fin garde le **sens** des valeurs déjà écrites ; cela ne garde pas la **taille** des tableaux.

## 5. Un corps, mais il vit

`Private/Sim/SimDisaster.cpp`

```diff
+	for (const FSimBody& B : World.Bodies) { const FNpcRecord* R = World.FindNpc(B.Npc); if (!R || R->State.bAlive) { OutError = FString::Printf(TEXT("%u : un corps, mais il vit"), B.Npc.Value); return false; } }
 	for (int32 k = 1; k < World.Reactions.Num(); ++k) { if (World.Reactions[k - 1]
```

Aucune partie du jeu ne crée ce cas aujourd'hui. Le contrôle sert pour demain : la prochaine personne qui ajoutera un corps sans passer par `KillNpc` sera prévenue par n'importe quel essai long.

## 6. Le trou le plus proche

`Public/Sim/SimDisaster.h`

```diff
+/** Metres entre ce point et le bord du trou le plus proche. 0 : dedans. -1 : aucun trou. */
+VOXELAISIMULATIONMODULE_API int32 NearestCraterMeters(TConstArrayView<FSimCrater> Craters, FIntPoint At);
+VOXELAISIMULATIONMODULE_API int32 HomeToCrater(const FSimWorld& World, FNpcId Npc);
 VOXELAISIMULATIONMODULE_API bool DisasterOn(
```

`Private/Sim/SimDisaster.cpp`

```diff
+int32 NearestCraterMeters(TConstArrayView<FSimCrater> Craters, FIntPoint At)
+{
+	int32 Best = -1;
+	for (const FSimCrater& C : Craters)
+	{
+		const FIntPoint Middle((int32)DisFloor(C.X, 100), (int32)DisFloor(C.Y, 100));
+		const int32 Edge = FMath::Max(0, DisMeters(At, Middle) - C.RadiusCm / 100);
+		if (Best < 0 || Edge < Best) { Best = Edge; }
+	}
+	return Best;
+}
+
+int32 HomeToCrater(const FSimWorld& World, FNpcId Npc)
+{
+	const FNpcRecord* R = World.FindNpc(Npc);
+	const FSimLocation* L = R ? FindLocation(World, R->State.Home) : nullptr;
+	return L ? NearestCraterMeters(World.Craters, DisAt(*L)) : -1;
+}
+
 bool DisasterOn(const FSimWorld& World) {
```

On cherche le **bord**, pas le centre. Au point (50, 0), les deux centres sont à 50 m. Mais le grand trou s'étend sur 30 m : son bord est à 20 m, celui du petit à 40 m.

La première fonction ne connaît ni le monde ni les habitants. On peut l'essayer avec deux trous inventés, sans créer de village. La deuxième ne fait que préparer ses données.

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo12ATest, "VoxelSim.Exo.Phase12A", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo12ATest::RunTest(const FString&)
{
	// 1. Predire
	const FDisasterRules X;
	TestEqual(TEXT("1a"), AttackRow(X, 2900, 2000), 1);
	TestEqual(TEXT("1b"), BuildStateOf(X, 300) == EBuildState::Uninhabitable, true);
	TestEqual(TEXT("1c"), BuriedMinutes(4500, false), 24 * 60);
	TestEqual(TEXT("1d"), BuriedMinutes(4500, true), 12 * 60);

	// 4. Donner l'alerte
	int32 Warned = 0;
	for (uint64 Seed = 1; Seed <= 3; ++Seed)
	{
		FSimWorld World;
		ExoWorld(World, 5120 + Seed);
		ApplyAttack(World, ExoHole(World, 12));
		AdvanceSimTo(World, World.Now + 2 * SimTime::Hour);
		Warned += World.DisasterStats.Reactions[(int32)EReaction::Warn];
		FString Error;
		TestTrue(TEXT("4 : monde coherent"), CheckSimInvariants(World, Error));
		TestTrue(TEXT("4 : personne ne crie sans fin"), World.DisasterStats.Reactions[(int32)EReaction::Warn] < World.Population.Num());
	}
	AddInfo(FString::Printf(TEXT("4 : %d alertes dans trois villages"), Warned));
	TestTrue(TEXT("4 : quelqu'un a crie"), Warned > 0);

	// 5. Un corps, mais il vit
	FSimWorld World;
	ExoWorld(World, 5130);
	FString Error;
	TestTrue(TEXT("5 : avant"), ValidateDisasters(World, Error));
	FSimBody Body;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R)) { Body.Npc = R.Identity.Id; break; } }
	World.Bodies.Add(Body);
	TestFalse(TEXT("5 : un vivant n'a pas de corps a couvrir"), ValidateDisasters(World, Error));
	World.Bodies.Reset();

	// 6. Le trou le plus proche
	FSimCrater A, B;
	A.X = 0; A.Y = 0; A.RadiusCm = 1000;
	B.X = 10000; B.Y = 0; B.RadiusCm = 3000;
	TestEqual(TEXT("6 : aucun trou"), NearestCraterMeters({}, FIntPoint(5, 5)), -1);
	TestEqual(TEXT("6 : dedans"), NearestCraterMeters({ A, B }, FIntPoint(3, 4)), 0);
	TestEqual(TEXT("6 : le bord du plus gros est plus pres"), NearestCraterMeters({ A, B }, FIntPoint(50, 0)), 20);
	TestEqual(TEXT("6 : sans trou au village"), HomeToCrater(World, Body.Npc), -1);
	return true;
}

#endif
```
