# Cours — phase 12A : le danger

## 1. Le modèle mental, avec un exemple suivi

Il est 11 h. Un trou de 22 m de rayon s'ouvre au milieu du village. Que se passe-t-il, dans l'ordre ?

1. **Le trou.** La terre est ôtée, les champs touchés sont perdus.
2. **Les victimes.** Pour chacun, une seule question : à combien de rayons du centre se trouve-t-il ? Moins d'un rayon : mort. Jusqu'à un et demi : blessé gravement. Jusqu'à trois : blessé légèrement ou fortement.
3. **Les bâtiments.** Il manque une part de chacun. À partir de 300 pour mille, on n'y habite plus. Ceux qui étaient dedans peuvent rester dessous.
4. **Les témoins.** Certains reconnaissent l'auteur. D'autres se trompent.
5. **La peur.** Chacun choisit, dans la seconde, ce qu'il fait.

Une mère de 46 ans travaille aux champs, à 156 m. Elle n'a rien vu. Sa peur est presque nulle : 4 sur 1000. Mais son enfant de 9 ans est à la maison, au centre. Elle court **vers** le danger.

L'idée à garder : **la peur ne décide pas seule.** Elle est une note parmi sept, et l'amour peut la battre.

## 2. Une seule porte

```cpp
FAttackResult ApplyAttack(FSimWorld& World, const FSimAttack& Attack);
```

Le coup de poing, l'explosion, le sort, la commande de test : tout passe par là. Ton système de combat n'aura qu'à appeler cette fonction.

Pourquoi une seule ? Parce que l'**ordre** compte. Si l'on ôtait les bâtiments après avoir compté les morts, personne ne serait jamais enseveli. Avec dix fonctions, quelqu'un finirait par se tromper d'ordre. Avec une seule, l'ordre est écrit une fois.

**On regarde d'abord, on change ensuite.** La fonction fait la liste des victimes sans toucher à rien, puis applique. Sinon la mort du premier changerait la situation du deuxième, et l'ordre des habitants dans le tableau déciderait de leur sort.

## 3. L'abri

Entre toi et le centre, le jeu pose 16 points sur la ligne droite. À chaque point, il demande : y a-t-il un mur ? de la terre ? Il additionne l'épaisseur. Chaque mètre plein te rapproche d'une ligne vers le bas du tableau : la mort devient une blessure grave, la blessure grave devient légère.

Seize points, ce n'est pas exact. Un mur très fin peut passer entre deux points. C'est un choix : le calcul exact demanderait des centaines de voxels par personne, pour un résultat presque identique.

**Une foule n'est pas un point.** Pour la simulation, les 509 personnes d'une assemblée ont le même lieu, donc la même position. Un premier essai en jeu l'a montré : un trou de 3 m bien placé les aurait toutes tuées, et dix mètres plus loin, aucune. L'attaque répartit maintenant chacun dans un cercle, 0,9 m² par personne, à l'endroit où le jeu affiche la foule. Une approximation juste pour marcher peut être fausse pour mourir : vérifie toujours une ancienne donnée quand tu lui donnes un nouvel usage.

## 4. Choisir en une seconde

Sept réactions, une note pour chacune, la plus haute gagne.

| Réaction | Ce qui pousse |
|---|---|
| fuir | la peur, une issue libre |
| se cacher | la peur, un abri à moins de 40 m |
| chercher les siens | le lien × le danger **supposé** |
| aider un blessé | la bonté, le lien, le courage |
| supplier, se battre | l'auteur est tout près |
| rester figé | une peur extrême |

Le mot important est **supposé**. Le parent ne sait pas où est son enfant. Il sait où il est **d'habitude** à cette heure. Il peut courir vers une maison vide pendant que l'enfant est à l'abri ailleurs. Le jeu ne corrige pas cette erreur : une personne agit sur ce qu'elle croit.

Toutes les notes sont gardées. `VoxelAI.NpcSheet` montre celle qui a gagné et celles qui ont perdu.

## 5. La peur qui se propage, sans tout parcourir

Voir trois personnes fuir fait peur. L'écriture naïve compare chaque habitant à chaque autre : 750 × 750, soit 562 500 comparaisons par minute.

On découpe plutôt le village en cases de 16 m. On compte d'abord les fuyards par case : un seul passage. Puis chacun regarde sa case et les huit voisines. Deux passages de 750 au lieu d'un demi-million.

**Doser.** Les chercheurs qui étudient les catastrophes trouvent la vraie panique de masse rare, et l'entraide fréquente. Les réglages suivent cela : dans les quatre villages d'essai, 188 personnes restent figées, et 475 cherchent les leurs, aident ou creusent.

## 6. Étaler sans changer le résultat

Un trou de 100 m fait choisir des centaines de personnes dans la même image. Le jeu les fait choisir en dix images. Pendant ce temps, **l'horloge du village attend** : tout le monde choisit à l'heure du danger.

Le piège est plus fin. Le maire calme ses voisins. S'il choisit de fuir dans la première image, il ne calme plus ceux de la deuxième. Le résultat dépendrait du découpage. On lit donc les voix **une fois**, au début, pour tout le monde.

**Règle générale :** pour découper un calcul sans en changer le résultat, tout ce qu'il lit doit être fixé avant le premier morceau.

## 7. Sous les gravats

Combien de temps quelqu'un peut-il tenir ? La courbe du document : 70 % sont vivants à 6 h, 45 % à 24 h, 20 % à 48 h, 5 % à 72 h.

On pourrait tirer un dé chaque heure. On tire plutôt **une seule fois**, au moment où la personne est ensevelie, l'heure de sa mort. Un événement est noté pour cette heure. Si on la sort avant, l'événement ne trouve plus rien et ne fait rien.

Deux avantages : un tirage au lieu de soixante-douze, et une sauvegarde qui garde exactement le même avenir.

**Chercher au bon endroit.** Chacun creuse là où il **croit** que se trouve la personne. Avec les heures, les appels et les voisins, il finit par le savoir. Six personnes au plus par tas.

**Toi aussi.** Ôter les voxels au-dessus de quelqu'un suffit. Le jeu compte les litres, et ceux qui te voient s'en souviendront. Personne ne t'accuse de creuser quand tu sauves quelqu'un.

## 8. Qui l'a fait ?

La vérité va dans un registre fermé, que presque aucun fichier n'a le droit de lire. Les habitants, eux, ont une note :

> Reconnaître = lumière + distance + habitude + tenue + aura

Au même endroit, 113 personnes reconnaissent l'auteur de jour. Avec un masque : 24. Avec un masque et une énergie immense : 122. La nuit, avec un masque : 7. **Une grande puissance trahit celui qui la cache.**

Certains nomment celui qu'ils détestent déjà. Ils ont tort, et leur parole circule comme les autres.

## 9. Ce que l'on montre

Un enfant peut mourir dans une destruction, et son corps peut être vu. C'est ton choix. La façon de le montrer est stricte : un corps immobile, intact, vite couvert d'un drap. Aucune plaie, aucun sang, aucun compteur. Le code ne donne jamais de blessure à un mort : il n'y a donc rien à cacher. `bShowChildBodies` permet à un serveur de ne pas les montrer du tout.

**À savoir avant une publication :** beaucoup de boutiques et de pays sont sévères sur ce point.

**Le sol a changé.** Les personnages posaient leurs pieds à la hauteur donnée par le générateur, qui ne connaît pas les trous. Ils auraient marché dans le vide. Ils relisent maintenant le journal des trous, seulement ses lignes nouvelles.

## 10. Ce qui a été vérifié

| Essai | Ce qu'il montre |
|---|---|
| `AttackTable` | les quatre lignes du tableau, un cran par mètre plein, et la règle des gravats |
| `OffIsPhase11` | coupée, la partie ne change pas un octet |
| `NothingLost` | cent attaques : habitants, argent et marchandises tombent juste |
| `BatchesSameResult` | choisir en une image ou en dix donne le même village, à l'octet près |
| `CraterOrderFree` | l'ordre de trois trous séparés ne change rien |
| `SaveLoadInRescue` | sauver et recharger au milieu d'un sauvetage donne la même suite |
| `PeopleHelpMoreThanTheyFreeze` | l'entraide est plus fréquente que la stupeur |
| `MaskFallsToTheAura` | jour, nuit, masque, puissance : qui est reconnu |
| `FalseAlarmCostsTrust` | crier au loup coûte la confiance de ceux qui ont couru |
| `VillageLearns` | sans refuge, l'assemblée en choisit un |
| `ChildBodyHasNoWound` | aucune blessure sur le corps d'un enfant |
| `CrowdIsNotAPoint` | dans une assemblée de 509 personnes, un trou de 3 m en tue 16 à 45, pas toutes ni aucune |
| `OldDamageHurtsNobody` | une maison trouée avant cette partie est connue comme ouverte, sans nouvelle victime |
| `HundredMetersCost` | le temps d'une attaque de 100 m |
| `VillageRazed` | vingt villages rasés, cinq ans : personne n'est bloqué |

**Mesures**

| Mesure | Résultat |
|---|---|
| Partie coupée, neuf villages de vingt ans | identiques à la phase 11, 9 sur 9 |
| Temps de calcul par temps calme | 35,0 s coupée, 34,9 s allumée : aucun écart mesurable |
| Attaque de 100 m | sous la limite de 5 ms, réactions étalées |
| Affichage de la scène, 38 personnages | 0,21 ms par image en moyenne, 1,06 ms au pire, pour 2 permises |
| Un trou au hasard dans 24 ha | 1 mort pour 10 m de rayon, 9 pour 30 m, 62 pour 100 m |
| Au centre du village | 6, 18 et 92 morts |
| Cent attaques | 163 morts, 58 ensevelis, dont 30 dégagés vivants |

**Deux histoires sorties des essais**
- « Jour 365126 : 3146947 (46 ans) court vers le danger chercher 3146957 (7 ans). Il le croit à la maison, à 107 m. Sa peur valait 355, ce lien 562. »
- « Jour 365218 : 3149001 (13 ans) sort vivant après 18 heures sous 241 cm de gravats, dégagé par 6 personnes. »

**Ce que ces essais ne montrent pas.** `VillageRazed` prouve que personne n'est bloqué. Il ne prouve pas que le village s'en sort : dans plusieurs graines, le grain est perdu avec les maisons, et la famine emporte presque tous les survivants. Le camp, l'aide et les départs arrivent avec la 12D. Ce point y sera mesuré à nouveau.

## 11. Le code, fichier par fichier

Chaque fichier modifié, avec sa raison et sa différence complète.

### `Source/VoxelAIModule/Private/NpcDanger.cpp` (nouveau fichier)

Les trois commandes de test.

```diff
--- avant
+++ apres
@@ -0,0 +1,104 @@
+// Phase 12A : les commandes du danger. Aucune n'existe dans la version livree.
+#include "CoreMinimal.h"
+
+#if !UE_BUILD_SHIPPING
+
+#include "NpcLandSubsystem.h"
+#include "ChunckManager.h"
+#include "Engine/World.h"
+#include "HAL/IConsoleManager.h"
+#include "Sim/SimWorld.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogNpcDanger, Log, All);
+
+namespace
+{
+	void NpcDangerRun(UWorld* World, TFunction<void(UNpcLandSubsystem&, FSimWorld&)> Do)
+	{
+		UNpcLandSubsystem* Land = World && World->GetNetMode() != NM_Client ? UNpcLandSubsystem::Get(World) : nullptr;
+		if (!Land) { UE_LOG(LogNpcDanger, Display, TEXT("Commande du serveur seulement.")); return; }
+		Land->RunWhenReady([Do](UNpcLandSubsystem& Ready) { if (FSimWorld* Village = Ready.GetVillage()) { Do(Ready, *Village); } });
+	}
+
+	// Un champ : un lieu de travail avec une parcelle. Tout le reste a des murs.
+	bool NpcDangerIsField(const FSimWorld& V, const FSimLocation& L) { return L.Kind == ELocationKind::Workplace && FindParcel(V, L.Id); }
+
+	void NpcDangerAttack(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcDangerRun(World, [Args](UNpcLandSubsystem& Land, FSimWorld& V)
+		{
+			if (Args.Num() == 3 && Args[0] == TEXT("foule"))         // en plein air, la ou ils sont le plus nombreux
+			{
+				TArray<FIntPoint> Outside;
+				for (const FNpcRecord& R : V.Population)
+				{
+					if (!IsSimulatedNpc(R) || V.Now < R.State.Activity.Arrive) { continue; }
+					const FIntPoint P = NpcPositionMeters(V, R, V.Now);
+					const ENpcActivity Now = R.State.Activity.Type;
+					const bool bTogether = Now == ENpcActivity::Ceremony || Now == ENpcActivity::Assembly || Now == ENpcActivity::Feast;
+					if (bTogether || !V.Locations.ContainsByPredicate([&V, P](const FSimLocation& L) { return !NpcDangerIsField(V, L) && (FIntPoint(L.PositionMeters.X, L.PositionMeters.Y) - P).SizeSquared() < 15 * 15; })) { Outside.Add(P); }
+				}
+				int32 Best = 0;
+				FIntPoint Spot = FIntPoint::ZeroValue;
+				for (const FIntPoint& P : Outside)
+				{
+					int32 N = 0;
+					for (const FIntPoint& Q : Outside) { N += (P - Q).SizeSquared() <= 6 * 6 ? 1 : 0; }
+					if (N > Best) { Best = N; Spot = P; }
+				}
+				const FSimLandCell* C = Best > 0 && V.Land.IsValid() ? V.Land->Find(SimLand::CellOfMeters(Spot.X, Spot.Y)) : nullptr;
+				UE_LOG(LogNpcDanger, Display, TEXT("%d personnes dehors ; %d autour de (%d m, %d m)"), Outside.Num(), Best, Spot.X, Spot.Y);
+				if (C) { Land.Attack(FVector(Spot.X, Spot.Y, C->AltitudeM) * 100.0, FCString::Atof(*Args[1]), FCString::Atoi(*Args[2]), FNpcId()); }
+				return;
+			}
+			if (Args.Num() < 5) { UE_LOG(LogNpcDanger, Display, TEXT("Usage : VoxelAI.Attack x y z rayon energie [auteur]. En metres ; z = sol : la hauteur du terrain.")); return; }
+			const FVector2D At(FCString::Atod(*Args[0]), FCString::Atod(*Args[1]));
+			double Z = FCString::Atod(*Args[2]);
+			if (Args[2].Equals(TEXT("sol"), ESearchCase::IgnoreCase) && V.Land.IsValid())
+			{
+				const FSimLandCell* C = V.Land->Find(SimLand::CellOfMeters((int32)At.X, (int32)At.Y));
+				Z = C ? C->AltitudeM : 0.0;
+			}
+			const FNpcId Author = Args.Num() > 5 ? FNpcId((uint32)FCString::Strtoui64(*Args[5], nullptr, 10)) : FNpcId();
+			Land.Attack(FVector(At.X, At.Y, Z) * 100.0, FCString::Atof(*Args[3]), FCString::Atoi(*Args[4]), Author);
+		});
+	}
+
+	void NpcDangerCraters(const TArray<FString>&, UWorld* World)
+	{
+		NpcDangerRun(World, [](UNpcLandSubsystem&, FSimWorld& V)
+		{
+			UE_LOG(LogNpcDanger, Display, TEXT("%s"), *DescribeDisasters(V));
+			for (int32 k = FMath::Max(0, V.Craters.Num() - 20); k < V.Craters.Num(); ++k)
+			{
+				const FSimCrater& C = V.Craters[k];
+				UE_LOG(LogNpcDanger, Display, TEXT("  trou %u : (%lld m, %lld m, %d m), rayon %.1f m, jour %d"), C.Id, C.X / 100, C.Y / 100, C.Z / 100, C.RadiusCm / 100.0, C.Minute / (24 * 60));
+			}
+		});
+	}
+
+	void NpcDangerBuried(const TArray<FString>&, UWorld* World)
+	{
+		NpcDangerRun(World, [](UNpcLandSubsystem&, FSimWorld& V)
+		{
+			UE_LOG(LogNpcDanger, Display, TEXT("%d personnes sous les gravats"), V.BuriedPeople.Num());
+			for (const FSimBuried& B : V.BuriedPeople)
+			{
+				const FSimLocation* L = FindLocation(V, B.Building);
+				int32 Digging = 0;
+				for (const FNpcRecord& R : V.Population) { Digging += R.State.bAlive && R.State.Activity.Type == ENpcActivity::Rescue && R.State.Activity.Location == B.Building ? 1 : 0; }
+				UE_LOG(LogNpcDanger, Display, TEXT("  %u, lieu %u (%d m, %d m), %d cm de fond, depuis %d h : %d litres retires sur %d, %d personnes creusent"), B.Npc.Value, B.Building.Value,
+					L ? L->PositionMeters.X : 0, L ? L->PositionMeters.Y : 0, (int32)B.DepthCm, (int32)(V.Now / 60 - B.SinceMinute) / 60, B.DugLitres, B.NeedLitres, Digging);
+			}
+		});
+	}
+
+	FAutoConsoleCommandWithWorldAndArgs GNpcDangerAttack(TEXT("VoxelAI.Attack"),
+		TEXT("Phase 12A : une attaque, avec un vrai trou (serveur). Usage : VoxelAI.Attack x y z|sol rayon energie [auteur], ou VoxelAI.Attack foule rayon energie. En metres."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcDangerAttack));
+	FAutoConsoleCommandWithWorldAndArgs GNpcDangerCrater(TEXT("VoxelAI.Crater"),
+		TEXT("Phase 12A : les trous, les batiments abimes, ce que les gens ont fait (serveur)."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcDangerCraters));
+	FAutoConsoleCommandWithWorldAndArgs GNpcDangerBuried(TEXT("VoxelAI.Buried"),
+		TEXT("Phase 12A : qui est sous les gravats, et qui creuse (serveur)."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcDangerBuried));
+}
+
+#endif
```

### `Source/VoxelAIModule/Private/NpcGather.cpp` (modifié)

Le client montre cette scène ; la commande de visite place le regard au-dessus.

```diff
--- avant
+++ apres
@@ -7,4 +7,6 @@
 #include "VoxelAIModule.h"
 #include "Engine/World.h"
+#include "GameFramework/Character.h"
+#include "GameFramework/CharacterMovementComponent.h"
 #include "GameFramework/Pawn.h"
 #include "GameFramework/PlayerController.h"
@@ -88,5 +90,5 @@
 			const FTownGatherPerson& P = V.People[k];
 			FNpcGatherRep& R = S.People[k];
-			R.Npc = P.Npc; R.Look = P.Look; R.HeightCm = P.HeightCm; R.Slot = P.Slot; R.Sex = P.Sex; R.Pose = P.Pose; R.Cloth = P.Cloth; R.Badge = P.Badge;
+			R.Npc = P.Npc; R.Look = P.Look; R.HeightCm = P.HeightCm; R.Slot = P.Slot; R.Sex = P.Sex; R.Pose = P.Pose; R.Cloth = P.Cloth; R.Badge = P.Badge; R.X = P.X; R.Y = P.Y; R.FromX = P.FromX; R.FromY = P.FromY;
 		}
 	}
@@ -111,5 +113,5 @@
 			FTownGatherPerson& P = V.People.AddDefaulted_GetRef();
 			P.Npc = R.Npc; P.Look = R.Look; P.HeightCm = FMath::Clamp<uint16>(R.HeightCm, 50, 230); P.Sex = R.Sex;
-			P.Pose = R.Pose < (uint8)EGatherPose::Count ? R.Pose : 0; P.Cloth = R.Cloth; P.Badge = R.Badge; P.Slot = R.Slot;
+			P.Pose = R.Pose < (uint8)EGatherPose::Count ? R.Pose : 0; P.Cloth = R.Cloth; P.Badge = R.Badge; P.Slot = R.Slot; P.X = R.X; P.Y = R.Y; P.FromX = R.FromX; P.FromY = R.FromY;
 		}
 	}
@@ -372,5 +374,10 @@
 	const bool bLate = Clock && Clock->IsReady() && Clock->GetSimTime() - Village.Now > NpcGatLate;
 	TArray<FSimGatherView> Views;
-	if (!bLate) { GatherView::Collect(Village, Views); }
+	if (!bLate)
+	{
+		GatherView::Collect(Village, Views);
+		FSimGatherView Danger;
+		if (GatherView::CollectDanger(Village, Danger)) { Views.Add(MoveTemp(Danger)); }   // phase 12A
+	}
 	TArray<FStage> Old = MoveTemp(Stages);
 	Stages.Reset();
@@ -380,5 +387,12 @@
 		const int32 Had = Old.IndexOfByPredicate([&](const FStage& X) { return X.Kind == V.Kind && X.Day == Today && X.Place == V.Place.Value && X.bMourn == bMourn; });
 		FStage& S = Had != INDEX_NONE ? Stages.Add_GetRef(MoveTemp(Old[Had])) : Stages.AddDefaulted_GetRef();
-		if (Had == INDEX_NONE)
+		if (V.Kind == EGatherKind::Danger)
+		{
+			S.Kind = V.Kind; S.Day = Today; S.Place = V.Place.Value;
+			S.Center = FVector2D(V.MiddleMeters) * 100.0;
+			S.RadiusCm = 20000.0;
+			S.bReady = S.bFound = true;
+		}
+		else if (Had == INDEX_NONE)
 		{
 			S.Kind = V.Kind; S.Day = Today; S.Place = V.Place.Value; S.bMourn = bMourn;
@@ -402,4 +416,5 @@
 		W.People.SetNum(V.People.Num());
 		for (int32 k = 0; k < V.People.Num(); ++k) { static_cast<FSimGatherPerson&>(W.People[k]) = V.People[k]; }
+		if (S.Kind == EGatherKind::Danger) { continue; }
 		GiveSlots(S.Slots, W.People);
 		if (S.Kind != EGatherKind::Feast) { PlanSpeech(Land, S, Minute, Now); }
@@ -465,5 +480,13 @@
 }
 
-bool UNpcGatherSubsystem::GoTo()
+void UNpcGatherSubsystem::WhereTheyStand(TArray<TPair<FLocationId, FIntPoint>>& Out) const
+{
+	for (const FStage& S : Stages)
+	{
+		if (S.Kind != EGatherKind::Danger && S.bReady) { Out.Emplace(FLocationId(S.Place), FIntPoint(FMath::FloorToInt32(S.Center.X / 100.0), FMath::FloorToInt32(S.Center.Y / 100.0))); }
+	}
+}
+
+bool UNpcGatherSubsystem::GoTo(bool bBody)
 {
 	APlayerController* PC = GetWorld()->GetFirstPlayerController();
@@ -477,7 +500,24 @@
 	auto Ground = [&](const FVector2D& P) { return FVector(P, M->TerrainGenerator.ComputeHeight((float)(P.X / Vox), (float)(P.Y / Vox)) * Vox); };
 	// Du cote des arcs, un peu en hauteur, tourne vers celui qui parle.
-	const FVector To = Ground(S.Center) + FVector(0.0, 0.0, 120.0), From = Ground(S.Center + FVector2D(S.RadiusCm + 350.0, 0.0)) + FVector(0.0, 0.0, 380.0);
+	FVector To = Ground(S.Center) + FVector(0.0, 0.0, 120.0), From = Ground(S.Center + FVector2D(S.Kind == EGatherKind::Danger ? 3200.0 : S.RadiusCm + 350.0, 0.0)) + FVector(0.0, 0.0, S.Kind == EGatherKind::Danger ? 2100.0 : 380.0);
+	if (bBody && S.Kind == EGatherKind::Danger)
+	{
+		const FSimWorld* V = Land->GetVillage();
+		if (!V || V->Bodies.Num() == 0) { return false; }
+		// Le plus proche du centre : le fond du trou, sans mur entre lui et le regard.
+		const FSimBody* Best = nullptr;
+		double BestSq = 0.0;
+		for (const FSimBody& B : V->Bodies)
+		{
+			const double D = (FVector2D(B.X, B.Y) * 100.0 - S.Center).SizeSquared();
+			if (!Best || D < BestSq) { Best = &B; BestSq = D; }
+		}
+		To = Ground(FVector2D(Best->X, Best->Y) * 100.0) - FVector(0.0, 0.0, 500.0);
+		From = To + FVector(500.0, 0.0, 750.0);
+	}
 	Pawn->SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics);
 	PC->SetControlRotation((To - From).Rotation());
+	// Au-dessus d'un danger, on regarde de haut : sans cela, le joueur retombe dans une maison.
+	if (ACharacter* C = S.Kind == EGatherKind::Danger ? Cast<ACharacter>(Pawn) : nullptr) { C->GetCharacterMovement()->StopMovementImmediately(); C->GetCharacterMovement()->SetMovementMode(MOVE_Flying); }
 	return true;
 }
@@ -490,5 +530,5 @@
 			UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(World);
 			if (!Gather) { return; }
-			if (Args.Num() > 0 && Args[0] == TEXT("aller")) { UE_LOG(LogVoxelAI, Display, TEXT("RASSEMBLEMENTS | aller : %s"), Gather->GoTo() ? TEXT("fait") : TEXT("aucune scene en ce moment")); }
+			if (Args.Num() > 0 && (Args[0] == TEXT("aller") || Args[0] == TEXT("corps"))) { UE_LOG(LogVoxelAI, Display, TEXT("RASSEMBLEMENTS | aller : %s"), Gather->GoTo(Args[0] == TEXT("corps")) ? TEXT("fait") : TEXT("aucune scene en ce moment")); }
 			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Gather->Describe());
 		}));
```

### `Source/VoxelAIModule/Private/NpcInside.cpp` (modifié)

Dès qu'on sait quel bâtiment est à qui, les anciens trous sont relus.

```diff
--- avant
+++ apres
@@ -188,4 +188,5 @@
 	}
 	UE_LOG(LogVoxelAI, Display, TEXT("INTERIEURS | %d lieux simules dans un batiment du plan, sur %d"), Buildings.Num(), Village.Locations.Num());
+	Land.ReadOldDamage();
 }
 
```

### `Source/VoxelAIModule/Private/NpcLandSubsystem.cpp` (modifié)

Un grand trou devient une attaque ; un petit trou peut dégager quelqu'un ; les choix s'étalent sur dix images.

```diff
--- avant
+++ apres
@@ -4,4 +4,5 @@
 #include "Player/NpcTrade.h"
 #include "NpcTownRoads.h"
+#include "NpcGather.h"
 #include "Components/InstancedStaticMeshComponent.h"   // ChunckManager.h le nomme sans le declarer
 #include "ChunckManager.h"
@@ -417,4 +418,12 @@
 	const double Start = FPlatformTime::Seconds();
 	const double BudgetS = FMath::Max(0.05f, CVarNpcVillageBudgetMs.GetValueOnGameThread()) / 1000.0;
+	// Phase 12A : des centaines de gens ont eu peur au meme instant. Ils choisissent sur dix images, a l'heure du danger.
+	if (Village->PendingReactions.Num() > 0)
+	{
+		if (ReactionBatch == 0) { ReactionBatch = Village->PendingReactions.Num() > Village->Disaster.BatchAbove ? FMath::DivideAndRoundUp(Village->PendingReactions.Num(), FMath::Max(1, Village->Disaster.Batches)) : MAX_int32; }
+		++EventCount;
+		if (PumpReactions(*Village, ReactionBatch) > 0) { return; }
+	}
+	ReactionBatch = 0;
 	do
 	{
@@ -439,9 +448,33 @@
 }
 
+// Phase 12A. Le village est refait a chaque partie, les trous restent : sans ceci, on vivrait dans une maison sans toit.
+// Appele quand on sait enfin quel batiment est a qui. Une seule fois : une maison reparee ne redevient pas une ruine.
+void UNpcLandSubsystem::ReadOldDamage()
+{
+	const AChunckManager* M = Manager.Get();
+	UNpcTradeSubsystem* Trade = UNpcTradeSubsystem::Get(GetWorld());
+	if (bOldDamageRead || !Village.IsValid() || !M || !Trade) { return; }
+	bOldDamageRead = true;
+	TArray<TPair<FLocationId, int32>> Missing;                   // les trous sont dans l'ordre : la derniere mesure d'un lieu est la plus grande
+	for (const FVoxelEditEntry& Entry : M->EditJournal.Items) { Trade->NoteHole(*this, Entry.Op, &Missing); }
+	int32 Hurt = 0;
+	for (int32 k = Missing.Num() - 1; k >= 0; --k) { Hurt += NoteOldDamage(*Village, Missing[k].Key, Missing[k].Value) ? 1 : 0; }
+	if (Hurt > 0)
+	{
+		NoteVillageChanged();
+		UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %d batiments deja abimes par d'anciens trous"), Hurt);
+	}
+}
+
 void UNpcLandSubsystem::HandleBrushOp(const FVoxelBrushOp& Op)
 {
 	if (!Village.IsValid()) { return; }
+	const AChunckManager* Mgr = Manager.Get();
+	const int32 Cm = Mgr ? FMath::Max(1, (int32)Mgr->VoxelSize) : 10;
+	const bool bStrike = Op.MaterialId == 0 && DisasterOn(*Village) && Op.RadiusVoxels * Cm >= Village->Disaster.MinCraterCm;
+	TArray<TPair<FLocationId, int32>> Missing;
+	if (UNpcTradeSubsystem* Trade = UNpcTradeSubsystem::Get(GetWorld())) { Trade->NoteHole(*this, Op, bStrike ? &Missing : nullptr); }   // phase 10E : ce qui etait dans ce batiment
+	if (bStrike) { StrikeVillage(Op, Cm, MoveTemp(Missing)); return; }   // phase 12A : une vraie destruction
 	const int32 Touched = ApplyOp(Op);
-	if (UNpcTradeSubsystem* Trade = UNpcTradeSubsystem::Get(GetWorld())) { Trade->NoteHole(*this, Op); }   // phase 10E : ce qui etait dans ce batiment
 	if (Touched > 0)
 	{
@@ -464,5 +497,97 @@
 		}
 	}
+	if (Op.MaterialId == 0 && DigForBuried(Op, VoxCm)) { return; }   // phase 12A
 	if (Op.MaterialId == 0) { AccuseDigger(FIntPoint((int32)((int64)Op.CenterVoxel.X * VoxCm / 100), (int32)((int64)Op.CenterVoxel.Y * VoxCm / 100))); }
+}
+
+// Phase 12A. Retirer les voxels au-dessus de quelqu'un suffit : le joueur devient un vrai sauveteur, avec ses temoins.
+bool UNpcLandSubsystem::DigForBuried(const FVoxelBrushOp& Op, int32 VoxCm)
+{
+	if (!DisasterOn(*Village) || Village->BuriedPeople.Num() == 0) { return false; }
+	const FIntPoint Hole(FMath::FloorToInt32((double)Op.CenterVoxel.X * VoxCm / 100.0), FMath::FloorToInt32((double)Op.CenterVoxel.Y * VoxCm / 100.0));
+	FLocationId Where;
+	int32 Best = 12 * 12 + 1;
+	for (const FSimBuried& B : Village->BuriedPeople)
+	{
+		const FSimLocation* L = FindLocation(*Village, B.Building);
+		const int32 D = L ? (FIntPoint(L->PositionMeters.X, L->PositionMeters.Y) - Hole).SizeSquared() : Best;
+		if (D < Best) { Best = D; Where = B.Building; }
+	}
+	if (!Where.IsValid()) { return false; }
+	FNpcId By;
+	double Near = 1500.0;                                       // le joueur le plus proche du trou, a quinze metres au plus
+	const FVector At = FVector(Op.CenterVoxel) * (double)VoxCm;
+	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
+	{
+		const APlayerController* PC = It->Get();
+		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+		const double D = Pawn ? FVector::Dist(Pawn->GetActorLocation(), At) : Near;
+		if (D < Near) { Near = D; By = NpcOfPlayer(*PC); }
+	}
+	// On creuse une surface : la moitie de la boule est pleine.
+	const double R = Op.RadiusVoxels * VoxCm / 10.0;            // decimetres : des litres
+	const int32 Litres = (int32)FMath::Min(20000.0, 2.0 / 3.0 * UE_DOUBLE_PI * R * R * R);
+	const int32 Freed = ClearRubble(*Village, Where, Litres, By);
+	NoteVillageChanged();
+	if (Freed > 0) { UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %d personnes sorties vivantes des gravats par le joueur %u"), Freed, By.Value); }
+	return true;
+}
+
+// Phase 12A. Un petit trou (moins d'un metre et demi) reste un petit trou : voir plus haut.
+void UNpcLandSubsystem::StrikeVillage(const FVoxelBrushOp& Op, int32 VoxCm, TArray<TPair<FLocationId, int32>>&& Missing)
+{
+	FSimAttack A = Striking ? *Striking : FSimAttack();
+	A.TimeSeconds = Village->Now;
+	A.CenterCm = FInt64Vector((int64)Op.CenterVoxel.X * VoxCm, (int64)Op.CenterVoxel.Y * VoxCm, (int64)Op.CenterVoxel.Z * VoxCm);
+	A.RadiusCm = Op.RadiusVoxels * VoxCm;
+	A.Missing = MoveTemp(Missing);
+	A.Flags |= AttackFlag::Measured;                             // NoteHole a lu la forme exacte des batiments
+	if (const UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(GetWorld())) { Gather->WhereTheyStand(A.Gathered); }   // la ou on les voit, pas ailleurs
+	const FIntPoint Center(FMath::FloorToInt32(A.CenterCm.X / 100.0), FMath::FloorToInt32(A.CenterCm.Y / 100.0));
+	TArray<FSimSeenPlayer> Players;
+	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
+	{
+		const APlayerController* PC = It->Get();
+		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+		if (!Pawn) { continue; }
+		const FVector P = Pawn->GetActorLocation() / 100.0;
+		const FNpcId Id = NpcOfPlayer(*PC);
+		if (Id.IsValid()) { Players.Add({ Id, FIntPoint(FMath::FloorToInt(P.X), FMath::FloorToInt(P.Y)) }); }
+	}
+	if (!Striking)
+	{
+		// Creuse a la main ou au poing : le plus proche du trou, s'il en est assez pres. Sinon, un mystere.
+		int64 Best = FMath::Square<int64>(Village->Talk.HolePlayerMeters + A.RadiusCm / 100);
+		for (const FSimSeenPlayer& P : Players)
+		{
+			const FIntPoint D = P.Meters - Center;
+			const int64 Sq = (int64)D.X * D.X + (int64)D.Y * D.Y;
+			if (Sq < Best) { Best = Sq; A.Author = P.Npc; }
+		}
+	}
+	TArray<FSimSeenPlayer> Before = Village->PlayersNear;
+	Village->PlayersNear = Players;                              // ou etait chacun a cette seconde : les temoins en ont besoin
+	const double Start = FPlatformTime::Seconds();
+	const FAttackResult Hit = ApplyAttack(*Village, A);
+	Village->PlayersNear = MoveTemp(Before);
+	ReactionBatch = 0;
+	NoteVillageChanged();
+	UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | destruction de %.1f m en (%d m, %d m) : %d morts, %d blesses, %d ensevelis, %d batiments touches, %d foyers sans toit, %d personnes choisissent quoi faire (%.2f ms)"),
+		A.RadiusCm / 100.0, Center.X, Center.Y, Hit.Dead, Hit.Grave + Hit.Strong + Hit.Light, Hit.Buried, Hit.Buildings, Hit.Homes, Hit.Reacting, (FPlatformTime::Seconds() - Start) * 1000.0);
+}
+
+bool UNpcLandSubsystem::Attack(const FVector& CenterCm, float RadiusM, int32 Energy, FNpcId Author, EAttackKind Kind, bool bMasked)
+{
+	AChunckManager* M = Manager.Get();
+	if (!M || !M->HasAuthority() || RadiusM <= 0.f) { return false; }
+	FSimAttack A;
+	A.Energy = FMath::Max(0, Energy);
+	A.Author = Author;
+	A.Kind = (uint8)Kind;
+	A.Flags = bMasked ? AttackFlag::Masked : 0;
+	Striking = &A;
+	M->CarveSphereAt(CenterCm, RadiusM);                          // previent HandleBrushOp avant de rendre la main
+	Striking = nullptr;
+	return true;
 }
 
```

### `Source/VoxelAIModule/Private/Player/NpcTrade.cpp` (modifié)

La même mesure sert aux deux usages.

```diff
--- avant
+++ apres
@@ -437,5 +437,5 @@
 }
 
-void UNpcTradeSubsystem::NoteHole(UNpcLandSubsystem& Land, const FVoxelBrushOp& Op)
+void UNpcTradeSubsystem::NoteHole(UNpcLandSubsystem& Land, const FVoxelBrushOp& Op, TArray<TPair<FLocationId, int32>>* Missing)
 {
 	const AChunckManager* M = Land.GetManager();
@@ -476,4 +476,5 @@
 		for (const FLocationId L : Hit)
 		{
+			if (Missing) { Missing->Emplace(L, (Was + New) * 1000 / FMath::Max(1, Gone.Num())); continue; }
 			const int32 Lost = BreakStock(*V, L, PerMille);
 			if (Lost > 0) { UE_LOG(LogNpcTrade, Display, TEXT("Batiment %d touche : %d pour mille du stock de %s est perdu, %d unites"), B.Id, PerMille, *PlaceName(L), Lost); Land.NoteVillageChanged(); }
```

### `Source/VoxelAIModule/Private/Talk/TalkText.cpp` (modifié)

Les phrases des trois faits nouveaux.

```diff
--- avant
+++ apres
@@ -356,4 +356,22 @@
 				{ TEXT("Je suis venu à la cérémonie, pour écouter."), TEXT("I came to the ceremony, to listen.") },
 				{ TEXT("Tu étais à la cérémonie. On t'a remarqué."), TEXT("You were at the ceremony. People noticed you.") } });
+			Add(EFactType::SavedLife, {
+				{ TEXT("{S} a sorti {O} des gravats. Je l'ai vu de mes yeux."), TEXT("{S} pulled {O} out of the rubble. I saw it myself.") },
+				{ TEXT("{S} a sorti {O} des gravats, on me l'a dit."), TEXT("{S} pulled {O} out of the rubble, or so I was told.") },
+				{ TEXT("{S} aurait sorti {O} des gravats, à ce qu'il paraît."), TEXT("They say {S} pulled {O} out of the rubble.") },
+				{ TEXT("J'ai sorti {O} des gravats. N'importe qui l'aurait fait."), TEXT("I pulled {O} out of the rubble. Anyone would have done it.") },
+				{ TEXT("C'est toi qui as sorti {O} des gravats. On ne l'oubliera pas."), TEXT("You pulled {O} out of the rubble. We will not forget it.") } });
+			Add(EFactType::Razed, {
+				{ TEXT("C'est {S} qui a tout détruit. Je l'ai vu de mes yeux."), TEXT("{S} is the one who destroyed everything. I saw it myself.") },
+				{ TEXT("C'est {S} qui a tout détruit, on me l'a dit."), TEXT("{S} is the one who destroyed everything, or so I was told.") },
+				{ TEXT("Ce serait {S} qui a tout détruit, à ce qu'il paraît."), TEXT("They say {S} is the one who destroyed everything.") },
+				{ TEXT("Ce qui est tombé ce jour-là, c'est moi."), TEXT("What fell that day was my doing.") },
+				{ TEXT("On dit que c'est toi qui as tout détruit."), TEXT("They say you are the one who destroyed everything.") } });
+			Add(EFactType::CriedWolf, {
+				{ TEXT("{S} a crié au danger, et il n'y avait rien. J'ai couru pour rien."), TEXT("{S} cried danger, and there was nothing. I ran for nothing.") },
+				{ TEXT("{S} a crié au danger pour rien, on me l'a dit."), TEXT("{S} cried danger over nothing, or so I was told.") },
+				{ TEXT("{S} aurait crié au danger pour rien, à ce qu'il paraît."), TEXT("They say {S} cried danger over nothing.") },
+				{ TEXT("J'ai crié au danger, et je me suis trompé. J'avais peur."), TEXT("I cried danger, and I was wrong. I was afraid.") },
+				{ TEXT("Tu as crié au danger, et il n'y avait rien."), TEXT("You cried danger, and there was nothing.") } });
 			// Seuls les membres le savent, et son importance est nulle : personne n'en parle de lui-meme. Ces phrases ne nomment rien.
 			Add(EFactType::JoinedSecret, {
```

### `Source/VoxelAIModule/Public/NpcGather.h` (modifié)

La scène du danger, et l'endroit où se tient chaque foule.

```diff
--- avant
+++ apres
@@ -26,4 +26,8 @@
 	UPROPERTY() uint8 Cloth = 0;
 	UPROPERTY() uint8 Badge = 0;
+	UPROPERTY() int16 X = 0;                                 // phase 12A : un danger, autour de son centre
+	UPROPERTY() int16 Y = 0;
+	UPROPERTY() int16 FromX = 0;
+	UPROPERTY() int16 FromY = 0;
 };
 
@@ -115,5 +119,6 @@
 
 	FString Describe() const;
-	bool GoTo();
+	void WhereTheyStand(TArray<TPair<FLocationId, FIntPoint>>& Out) const;   // le centre de chaque foule, en metres
+	bool GoTo(bool bBody = false);     // bBody : pres d'un corps, pour verifier qu'il est intact et couvert
 	void SendPage(ANpcGatherActor& Actor);                   // serveur
 	void TakePage(bool bFirst, bool bLast, const TArray<FNpcHeardRow>& Rows);
```

### `Source/VoxelAIModule/Public/NpcLandSubsystem.h` (modifié)

L'entrée du jeu vers `ApplyAttack`.

```diff
--- avant
+++ apres
@@ -46,4 +46,6 @@
 	/** Le village simule, nullptr tant qu'il n'est pas pret. Thread principal seulement. */
 	FSimWorld* GetVillage() { return Village.Get(); }
+	void ReadOldDamage();                                        // phase 12A : les trous d'avant cette partie
+	bool bOldDamageRead = false;
 
 	/** Execute Command tout de suite si le village est pret, sinon des qu'il le sera. */
@@ -58,4 +60,8 @@
 	/** Metres du monde sous le premier joueur. Faux sans joueur. */
 	bool GetPlayerMeters(FIntPoint& OutMeters) const;
+
+	/** Phase 12A : LA porte du combat (serveur). Creuse vraiment, puis tout le reste suit : victimes, batiments, temoins, peur.
+	 *  Author : NpcOfPlayer(PC), l'identite d'un habitant, ou rien si personne ne sait. Rend faux chez un client. */
+	bool Attack(const FVector& CenterCm, float RadiusM, int32 Energy, FNpcId Author = FNpcId(), EAttackKind Kind = EAttackKind::Blast, bool bMasked = false);
 
 protected:
@@ -106,4 +112,9 @@
 	void AdvanceVillage();
 	void HandleBrushOp(const FVoxelBrushOp& Op);
+	bool DigForBuried(const FVoxelBrushOp& Op, int32 VoxCm);   // vrai : ce trou degage quelqu'un, personne n'en accuse le joueur
+	void StrikeVillage(const FVoxelBrushOp& Op, int32 VoxCm, TArray<TPair<FLocationId, int32>>&& Missing);   // phase 12A
+	// Pose par Attack pendant qu'il creuse : l'evenement du terrain ne dit ni qui, ni avec quoi.
+	const FSimAttack* Striking = nullptr;
+	int32 ReactionBatch = 0;                                 // tant qu'il reste des gens a faire choisir, l'heure du village attend
 	int32 ApplyOp(const FVoxelBrushOp& Op);
 	// Phase 8C : qui a creuse ce trou ? Les habitants accusent le joueur qu'ils voient.
```

### `Source/VoxelAIModule/Public/Player/NpcTrade.h` (modifié)

Mesurer ce qui manque à un bâtiment sans rien casser.

```diff
--- avant
+++ apres
@@ -98,5 +98,6 @@
 	void Wish(ANpcTradeActor& Desk, ENpcTradeWish What, FName Good, int32 Quantity, int64 Price);
 	/** Serveur : un trou dans un batiment abime ce qui s'y trouve. */
-	void NoteHole(UNpcLandSubsystem& Land, const FVoxelBrushOp& Op);
+	/** Avec Missing : ne casse rien, dit seulement ce qui manque a chaque batiment (phase 12A). */
+	void NoteHole(UNpcLandSubsystem& Land, const FVoxelBrushOp& Op, TArray<TPair<FLocationId, int32>>* Missing = nullptr);
 	/** Serveur : ce vendeur est dessine dehors, derriere son etal. */
 	bool IsOutside(uint32 Npc) const { return Outside.Contains(Npc); }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimAssembly.cpp` (modifié)

Après une attaque, le village peut voter un lieu où se retrouver.

```diff
--- avant
+++ apres
@@ -91,4 +91,5 @@
 		Score[(int32)ETopic::Watch] = Today >= A.WatchUntil ? FMath::Min(600, AsmThefts(World) * 60) : 0;
 		Score[(int32)ETopic::Strangers] = Today >= FMath::Max(A.WelcomeUntil, A.ClosedUntil) ? 100 + AsmDraw(World, 2, (uint64)Today, 0, 100) : 0;
+		Score[(int32)ETopic::Refuge] = DisasterOn(World) && World.Craters.Num() > 0 && !World.Refuge.Place.IsValid() && AsmToday(World) - World.Craters.Last().Minute / (24 * 60) < 2 * 365 ? 700 : 0;   // phase 12A
 		if (A.LastTopic < (uint8)ETopic::Count) { Score[A.LastTopic] = Score[A.LastTopic] * 6 / 10; }
 		int32 Best = 0;
@@ -110,4 +111,5 @@
 		case ETopic::Complaint: return FMath::Clamp(-GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now), -100, 100);
 		case ETopic::Strangers: return FMath::Clamp((PersonalityAt(World, R, EPersonalityAxis::Curiosity) + PersonalityAt(World, R, EPersonalityAxis::Sociability)) / 3 - WorryOf(World, Home->Id) / 8, -100, 100);
+		case ETopic::Refuge:    return FMath::Clamp(30 + EmotionLevel(World, R, EEmotion::Fear) / 8 - PersonalityAt(World, R, EPersonalityAxis::Courage) / 3, -100, 100);
 		default: return 0;
 		}
@@ -366,4 +368,5 @@
 	case ETopic::Aid:   { const int64 Pot = AsmCollect(World, X.AidPerMille); S.Aid += Pot; AsmGive(World, Pot); break; }
 	case ETopic::Watch: A.WatchMoney += AsmCollect(World, X.WatchPerMille); A.WatchUntil = Today + X.DecisionDays; break;
+	case ETopic::Refuge: World.Refuge.Place = PickRefuge(World); World.Refuge.Day = Today; World.Refuge.bWatch = 1; break;
 	case ETopic::Complaint:
 		A.ComplaintDay = Today;
@@ -473,5 +476,5 @@
 const TCHAR* TopicName(ETopic Topic)
 {
-	static const TCHAR* Names[(int32)ETopic::Count] = { TEXT("aucun"), TEXT("aider les plus pauvres"), TEXT("payer un guet"), TEXT("se plaindre du seigneur"), TEXT("accueillir des etrangers") };
+	static const TCHAR* Names[(int32)ETopic::Count] = { TEXT("aucun"), TEXT("aider les plus pauvres"), TEXT("payer un guet"), TEXT("se plaindre du seigneur"), TEXT("accueillir des etrangers"), TEXT("choisir un refuge et des guetteurs") };
 	return Names[(int32)Topic < (int32)ETopic::Count ? (int32)Topic : 0];
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCrimeTruth.cpp` (modifié)

Son nom dans le registre fermé.

```diff
--- avant
+++ apres
@@ -58,5 +58,5 @@
 const TCHAR* CrimeKindName(ECrimeKind Kind)
 {
-	static const TCHAR* Names[] = { TEXT("?"), TEXT("vol"), TEXT("sabotage"), TEXT("incendie"), TEXT("agression"), TEXT("meurtre"), TEXT("tromperie") };
+	static const TCHAR* Names[] = { TEXT("?"), TEXT("vol"), TEXT("sabotage"), TEXT("incendie"), TEXT("agression"), TEXT("meurtre"), TEXT("tromperie"), TEXT("destruction") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)ECrimeKind::Count, "un nom par crime");
 	return (int32)Kind < (int32)ECrimeKind::Count ? Names[(int32)Kind] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

Une réaction dure ce qu'elle dure, même moins de quinze minutes ; celui qui est dessous ne choisit rien.

```diff
--- avant
+++ apres
@@ -23,5 +23,5 @@
 	bool DLOccupiesPlace(ENpcActivity Type)
 	{
-		return Type == ENpcActivity::Work || Type == ENpcActivity::Relax;
+		return Type == ENpcActivity::Work || Type == ENpcActivity::Relax || Type == ENpcActivity::Rescue;   // Rescue : six personnes au plus par tas
 	}
 
@@ -43,4 +43,6 @@
 		case ENpcActivity::Visit: return Rules.RatesRelax;     // une soiree chez les siens
 		case ENpcActivity::Flee:  return Rules.RatesWork;      // courir se mettre a l'abri
+		case ENpcActivity::React: return Rules.RatesWork;      // phase 12A
+		case ENpcActivity::Rescue: return Rules.RatesWork;     // creuser
 		case ENpcActivity::Mourn: return Rules.RatesRelax;     // phase 7 : un moment au cimetiere
 		case ENpcActivity::Play:  return Rules.RatesRelax;     // phase 8
@@ -106,5 +108,6 @@
 		}
 		bool bSeedsEaten = false;
-		const int32 Minutes = FMath::Max(Choice.DurationMinutes, W.DailyLife.MinActivityMinutes);
+		const int32 Minutes = A.Type == ENpcActivity::React ? FMath::Max(1, Choice.DurationMinutes)   // phase 12A : la stupeur dure une minute, pas un quart d'heure
+			: FMath::Max(Choice.DurationMinutes, W.DailyLife.MinActivityMinutes);
 		A.End = A.Arrive + Minutes * DLMinute;
 
@@ -233,5 +236,5 @@
 {
 	const FSimLocation* Loc = FindLocation(World, Location);
-	if (!Loc) { return 0; }
+	if (!Loc || !IsPlaceUsable(World, Location)) { return 0; }   // phase 12A : on ne travaille pas dans une ruine
 	const int32 Capacity = PlaceCapacity(World, *Loc);
 	return Capacity <= 0 ? MAX_int32 : FMath::Max(0, Capacity - Loc->Occupants);
@@ -362,5 +365,6 @@
 	// Etape 3 de l'ordre du tick : choisir. Ne lit que l'etat ecrit par les etapes precedentes.
 	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_ChooseActivity);
-	const FSimActivityChoice Choice = World.Sentences.Num() > 0 && FindHeld(World, Id) ? HeldActivity(World, *R)   // phase 9B : il ne choisit plus
+	const FSimActivityChoice Choice = World.BuriedPeople.Num() > 0 && FindBuried(World, Id) ? TrappedActivity(World, *R)   // phase 12A : il attend
+		: World.Sentences.Num() > 0 && FindHeld(World, Id) ? HeldActivity(World, *R)   // phase 9B : il ne choisit plus
 		: World.Outlaws.Num() > 0 && FindOutlaw(World, Id) ? OutlawActivity(World, *R)   // phase 9C
 		: World.Journeys.Num() > 0 && IsTravelling(World, Id) ? JourneyActivity(World, *R)   // phase 10D
@@ -528,4 +532,15 @@
 		break;
 
+	case ENpcActivity::React:
+		ReactionEnd(World, Event.Primary, FinishedAt);
+		R = World.FindNpc(Event.Primary);
+		if (!R->State.bAlive) { World.EmotionHoldNpc = PrevHold; return; }
+		break;
+
+	case ENpcActivity::Rescue:
+		Detail = RescueEnd(World, Event.Primary, FinishedAt, (int32)((A.End - A.Arrive) / DLMinute));
+		R = World.FindNpc(Event.Primary);
+		break;
+
 	case ENpcActivity::Steal:
 		Detail = ExecuteStealEnd(World, Event.Primary, FinishedAt, false);
@@ -981,5 +996,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateHeard(World, OutError) || !ValidateFaith(World, OutError) || !ValidateRealm(World, OutError) || !ValidateSociety(World, OutError) || !ValidateLegends(World, OutError) || !ValidateFeasts(World, OutError)) { return false; }
+	if (!ValidateHeard(World, OutError) || !ValidateFaith(World, OutError) || !ValidateRealm(World, OutError) || !ValidateSociety(World, OutError) || !ValidateLegends(World, OutError) || !ValidateFeasts(World, OutError) || !ValidateDisasters(World, OutError)) { return false; }
 	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidateTowns(World, OutError) || !ValidateJourneys(World, OutError) || !ValidateAdventure(World, OutError) || !ValidatePlayers(World, OutError) || !ValidatePlayerTrade(World, OutError)) { return false; }
 
@@ -1165,4 +1180,7 @@
 	case ENpcActivity::Assembly: return TEXT("Assemblee");
 	case ENpcActivity::Feast:    return TEXT("Fete");
+	case ENpcActivity::React:    return TEXT("Reagir au danger");
+	case ENpcActivity::Rescue:   return TEXT("Creuser dans les gravats");
+	case ENpcActivity::Trapped:  return TEXT("Sous les gravats");
 	default:                  return TEXT("?");
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDisaster.cpp` (nouveau fichier)

`ApplyAttack` et tout ce qui la suit : victimes, bâtiments, témoins, réactions, foule, gravats, soins, refuge, fausses alertes, sauvegarde.

```diff
--- avant
+++ apres
@@ -0,0 +1,1308 @@
+#include "Sim/SimDisaster.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimUtility.h"
+#include "Sim/SimFire.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimFight.h"
+#include "Sim/SimCrimeTruth.h"          // permis : ce fichier EXECUTE l'acte
+#include "Sim/SimLegend.h"
+#include "Sim/SimPlayerTrade.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 12A : le danger. Noms prefixes "Dis".
+namespace
+{
+	constexpr int32 DisOne = 1000;
+
+	int32 DisMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }
+	int32 DisToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 DisDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Disaster), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	int64 DisISqrt(int64 N)              // racine entiere : le meme resultat sur toutes les machines
+	{
+		if (N < 2) { return FMath::Max<int64>(0, N); }
+		int64 X = N, Y = (X + 1) / 2;
+		while (Y < X) { X = Y; Y = (X + N / X) / 2; }
+		return X;
+	}
+	int64 DisSq(FIntPoint A, FIntPoint B) { const int64 X = (int64)A.X - B.X, Y = (int64)A.Y - B.Y; return X * X + Y * Y; }
+	int32 DisMeters(FIntPoint A, FIntPoint B) { return (int32)DisISqrt(DisSq(A, B)); }
+	int64 DisFloor(int64 A, int64 B) { return A >= 0 ? A / B : -((-A + B - 1) / B); }
+	FIntPoint DisAt(const FSimLocation& L) { return FIntPoint(L.PositionMeters.X, L.PositionMeters.Y); }
+
+	int32 DisLowerBuild(const FSimWorld& World, FLocationId Place) { return Algo::LowerBoundBy(World.BuildStates, Place.Value, [](const FSimBuildState& B) { return B.Place.Value; }); }
+	int32 DisLowerBuried(const FSimWorld& World, FNpcId Npc) { return Algo::LowerBoundBy(World.BuriedPeople, Npc.Value, [](const FSimBuried& B) { return B.Npc.Value; }); }
+	int32 DisLowerReaction(const FSimWorld& World, FNpcId Npc) { return Algo::LowerBoundBy(World.Reactions, Npc.Value, [](const FSimReaction& R) { return R.Npc.Value; }); }
+
+	const int32* DisBox(const FDisasterRules& X, const FSimLocation& L) { return L.Kind == ELocationKind::House ? X.HouseHalfCm : X.WorkHalfCm; }
+
+	bool DisIsBuilding(const FSimWorld& World, const FSimLocation& L)
+	{
+		return L.Kind == ELocationKind::House || (L.Kind == ELocationKind::Workplace && !FindParcel(World, L.Id));   // un champ n'a pas de murs
+	}
+
+	// Dans un batiment : il y est arrive, et ce n'est pas un champ ni une assemblee dehors.
+	const FSimLocation* DisInside(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FNpcActivity& A = R.State.Activity;
+		if (A.Type != ENpcActivity::None && World.Now < A.Arrive) { return nullptr; }
+		if (A.Type == ENpcActivity::Ceremony || A.Type == ENpcActivity::Assembly || A.Type == ENpcActivity::Feast) { return nullptr; }
+		const FSimLocation* L = FindLocation(World, A.Type == ENpcActivity::None ? R.State.CurrentLocation : A.Location);
+		return L && DisIsBuilding(World, *L) ? L : nullptr;
+	}
+
+	// L'epaisseur pleine entre lui et le centre, lue sur 16 points de la ligne : les murs des batiments, et la terre.
+	int32 DisProtection(const FSimWorld& World, const FInt64Vector& From, const FInt64Vector& To, const FSimLocation* Inside, TConstArrayView<const FSimLocation*> Near)
+	{
+		const FDisasterRules& X = World.Disaster;
+		const int64 DX = To.X - From.X, DY = To.Y - From.Y, DZ = To.Z - From.Z;
+		const int64 Length = DisISqrt(DX * DX + DY * DY + DZ * DZ);
+		int64 Cm = 0;
+		TArray<uint32, TInlineAllocator<8>> Crossed;
+		// D'abord ceux que la ligne peut toucher : sinon, chacun des 16 points relirait tous les batiments.
+		TArray<const FSimLocation*, TInlineAllocator<32>> Along;
+		for (const FSimLocation* L : Near)
+		{
+			const int32* Half = DisBox(X, *L);
+			const int64 LX = (int64)L->PositionMeters.X * 100, LY = (int64)L->PositionMeters.Y * 100;
+			if (LX + Half[0] >= FMath::Min(From.X, To.X) && LX - Half[0] <= FMath::Max(From.X, To.X) && LY + Half[1] >= FMath::Min(From.Y, To.Y) && LY - Half[1] <= FMath::Max(From.Y, To.Y)) { Along.Add(L); }
+		}
+		for (int32 k = 0; k < 16; ++k)
+		{
+			const int64 PX = From.X + DX * (2 * k + 1) / 32, PY = From.Y + DY * (2 * k + 1) / 32, PZ = From.Z + DZ * (2 * k + 1) / 32;
+			const FSimLandCell* C = World.Land.IsValid() ? World.Land->Find(SimLand::CellOfMeters((int32)DisFloor(PX, 100), (int32)DisFloor(PY, 100))) : nullptr;
+			if (C && PZ < (int64)C->AltitudeM * 100 - 100) { Cm += Length / 16 * X.CellarFactor; continue; }   // sous la terre : une cave, une butte
+			for (const FSimLocation* L : Along)
+			{
+				const int32* Half = DisBox(X, *L);
+				if (FMath::Abs(PX - (int64)L->PositionMeters.X * 100) > Half[0] || FMath::Abs(PY - (int64)L->PositionMeters.Y * 100) > Half[1]
+					|| PZ > (int64)L->PositionMeters.Z * 100 + Half[2] || Crossed.Contains(L->Id.Value)) { continue; }
+				Crossed.Add(L->Id.Value);
+				Cm += L == Inside ? X.WallCm : 2 * X.WallCm;       // un mur s'il est dedans, deux s'il est derriere
+			}
+		}
+		return (int32)FMath::Min<int64>(X.MaxProtectionCm, Cm);
+	}
+
+	// Une foule n'est pas un point. Une assemblee de cinq cents personnes couvre douze metres : l'attaque doit le savoir.
+	struct FDisCrowd { FLocationId Place; int32 Num = 0; };
+	bool DisInCrowd(const FNpcRecord& R, FSimTime Now)
+	{
+		const FNpcActivity& A = R.State.Activity;
+		return Now >= A.Arrive && (A.Type == ENpcActivity::Ceremony || A.Type == ENpcActivity::Assembly || A.Type == ENpcActivity::Feast);
+	}
+	void DisCrowds(const FSimWorld& World, TArray<FDisCrowd, TInlineAllocator<4>>& Out)
+	{
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R) || !DisInCrowd(R, World.Now)) { continue; }
+			FDisCrowd* C = Out.FindByPredicate([&R](const FDisCrowd& Q) { return Q.Place == R.State.Activity.Location; });
+			if (!C) { C = &Out.AddDefaulted_GetRef(); C->Place = R.State.Activity.Location; }
+			++C->Num;
+		}
+	}
+	FIntPoint DisStands(const FSimWorld& World, const FSimAttack& A, TConstArrayView<FDisCrowd> Crowds, const FNpcRecord& R)
+	{
+		FIntPoint P = NpcPositionMeters(World, R, World.Now);
+		const FLocationId Place = R.State.Activity.Location;
+		int32 Spread = 0;
+		if (DisInCrowd(R, World.Now))
+		{
+			for (const FDisCrowd& C : Crowds) { if (C.Place == Place) { Spread = (int32)DisISqrt(16 + (int64)C.Num * 29 / 100); } }   // quatre metres vides au milieu, puis 0,9 m2 chacun
+			for (const TPair<FLocationId, FIntPoint>& G : A.Gathered) { if (G.Key == Place) { P = G.Value; } }
+		}
+		else if (World.Now >= R.State.Activity.Arrive && R.State.Activity.Type != ENpcActivity::None)
+		{
+			const FSimLocation* L = FindLocation(World, Place);
+			if (L && L->Kind == ELocationKind::Workplace && FindParcel(World, L->Id)) { Spread = World.Disaster.FieldSpreadM; }
+		}
+		// Sa place dans la foule vient de son numero : la meme pour deux trous a la meme minute.
+		for (int32 Try = 0; Spread > 0 && Try < 8; ++Try)
+		{
+			const int32 X = DisDraw(World, 28, R.Identity.Id.Value, (uint64)Place.Value * 16 + Try, 2 * Spread) - Spread, Y = DisDraw(World, 29, R.Identity.Id.Value, (uint64)Place.Value * 16 + Try, 2 * Spread) - Spread;
+			if (X * X + Y * Y <= Spread * Spread) { return P + FIntPoint(X, Y); }
+		}
+		return P;
+	}
+
+	// Ceux qu'il irait chercher : conjoint, enfants, parents.
+	void DisKin(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<16>>& Out)
+	{
+		if (R.State.Spouse.IsValid()) { Out.Add(R.State.Spouse); }
+		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value)) { for (const uint32 C : *Children) { Out.Add(FNpcId(C)); } }
+		if (R.Identity.Mother.IsValid()) { Out.Add(R.Identity.Mother); }
+		if (R.Identity.Father.IsValid()) { Out.Add(R.Identity.Father); }
+	}
+
+	// Ou il le CROIT, pas ou il est : la nuit chez lui, le jour a son travail, un petit a la maison.
+	FLocationId DisSupposedPlace(const FSimWorld& World, const FNpcRecord& O)
+	{
+		const int32 Hour = (int32)(TimeOfDay(World.Now) / SimTime::Hour);
+		const FLocationId Work = O.GetAgeYears(World.Now) >= 14 ? FindWorkplaceOf(World, O) : FLocationId();
+		return Hour >= 8 && Hour < 18 && Work.IsValid() ? Work : O.State.Home;
+	}
+
+	bool DisCanMove(const FSimWorld& World, const FNpcRecord& R)
+	{
+		return !IsBedridden(World, R.Identity.Id) && !FindBuried(World, R.Identity.Id) && !(World.Sentences.Num() > 0 && FindHeld(World, R.Identity.Id));
+	}
+
+	FSimReaction& DisReactionOf(FSimWorld& World, FNpcId Npc)
+	{
+		const int32 At = DisLowerReaction(World, Npc);
+		if (!World.Reactions.IsValidIndex(At) || World.Reactions[At].Npc != Npc) { FSimReaction R; R.Npc = Npc; World.Reactions.Insert(R, At); }
+		return World.Reactions[At];
+	}
+
+	// Le plus sur qu'il CONNAISSE : le refuge du village, sa maison, sinon le lieu solide le plus proche hors du danger.
+	FLocationId DisShelter(const FSimWorld& World, const FNpcRecord& R, FIntPoint Here, FIntPoint Center, int64 ZoneSq)
+	{
+		int32 Seen = 0, Hit = 0;
+		if (World.BuildStates.Num() > 0)
+		{
+			for (const FSimLocation& L : World.Locations)
+			{
+				if (L.Kind != ELocationKind::House || DisSq(DisAt(L), Here) > 100 * 100) { continue; }
+				++Seen;
+				Hit += IsPlaceUsable(World, L.Id) ? 0 : 1;
+			}
+		}
+		const bool bLeaves = Seen >= 4 && Hit * 2 > Seen;        // plus de la moitie des maisons qu'il voit : il quitte le village
+		const FLocationId HomeId = EffectiveHome(World, R);
+		if (!bLeaves)
+		{
+			for (const FLocationId Known : { World.Refuge.Place, HomeId })
+			{
+				const FSimLocation* L = FindLocation(World, Known);
+				if (L && DisSq(DisAt(*L), Center) > ZoneSq && IsPlaceUsable(World, Known)) { return Known; }
+			}
+		}
+		FLocationId Best;
+		int64 BestSq = MAX_int64;
+		for (const FSimLocation& L : World.Locations)
+		{
+			const int64 Away = DisSq(DisAt(L), Center);
+			if (Away <= ZoneSq || L.Kind == ELocationKind::Cart || !IsPlaceUsable(World, L.Id)) { continue; }
+			const int64 D = bLeaves ? -Away : DisSq(DisAt(L), Here);
+			if (D < BestSq) { BestSq = D; Best = L.Id; }          // a egalite, le plus petit numero
+		}
+		return Best.IsValid() ? Best : HomeId;
+	}
+
+	bool DisIsCalm(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FSimJobDef* Job = FindJob(World, R.State.Job);
+		return R.Identity.Id == World.Assembly.Mayor || (Job && Job->bClergy) || World.Offices.ContainsByPredicate([&R](const FSimOffice& O) { return O.Npc == R.Identity.Id; })
+			|| World.Legends.Exploits.ContainsByPredicate([&R](const FSimExploit& E) { return E.Hero == R.Identity.Id; });
+	}
+
+	bool DisIsDeaf(const FSimWorld& World, FNpcId Npc) { const FSimReaction* Q = FindReaction(World, Npc); return Q && Q->DeafUntil > DisMinute(World); }
+
+	struct FDisVoice { FNpcId Npc; FIntPoint At; };
+
+	// Ceux que l'on ecoute, et qui ne fuient pas eux-memes : maire, clerge, sergents, heros.
+	void DisVoices(const FSimWorld& World, FIntPoint Center, int32 Meters, TArray<FDisVoice>& Out)
+	{
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R) || R.State.Activity.Type == ENpcActivity::Flee || R.State.Activity.Type == ENpcActivity::Sleep || !DisIsCalm(World, R) || !DisCanMove(World, R)) { continue; }
+			const FIntPoint P = NpcPositionMeters(World, R, World.Now);
+			if (DisSq(P, Center) <= (int64)Meters * Meters) { Out.Add({ R.Identity.Id, P }); }
+		}
+	}
+
+	int32 DisVoice(const FSimWorld& World, FNpcId Me, FIntPoint Here, TConstArrayView<FDisVoice> Voices)
+	{
+		const int64 M = World.Disaster.CalmMeters;
+		for (const FDisVoice& V : Voices)
+		{
+			if (V.Npc != Me && DisSq(V.At, Here) <= M * M && GetOpinion(World, Me, V.Npc, World.Now) >= -10) { return World.Disaster.CalmFear; }
+		}
+		return 0;
+	}
+
+	bool DisAuthorAt(const FSimWorld& World, FNpcId Author, FIntPoint& Out)
+	{
+		if (!Author.IsValid()) { return false; }
+		for (const FSimSeenPlayer& P : World.PlayersNear) { if (P.Npc == Author) { Out = P.Meters; return true; } }
+		const FNpcRecord* A = World.FindNpc(Author);
+		if (!A || !IsSimulatedNpc(*A)) { return false; }
+		Out = NpcPositionMeters(World, *A, World.Now);
+		return true;
+	}
+
+	void DisScheduleCrowd(FSimWorld& World, int32 Minutes)
+	{
+		World.CrowdUntilMinute = FMath::Max(World.CrowdUntilMinute, DisMinute(World) + Minutes);
+		if (World.CrowdAt != 0) { return; }                      // une seule vague par minute, quoi qu'il arrive
+		World.CrowdAt = World.Now + 60;
+		ScheduleEvent(World, World.CrowdAt, ESimEventType::Rescue, FNpcId());
+	}
+
+	// ---------- Choisir, vite ----------
+	void DisReact(FSimWorld& World, const FSimPendingReaction& P)
+	{
+		const FDisasterRules& X = World.Disaster;
+		const FNpcRecord* R = World.FindNpc(P.Npc);
+		if (!R || !IsSimulatedNpc(*R) || !DisCanMove(World, *R)) { return; }
+		const FIntPoint Here = NpcPositionMeters(World, *R, World.Now), Center(P.X, P.Y);
+		const int32 Age = R->GetAgeYears(World.Now), Courage = PersonalityAt(World, *R, EPersonalityAxis::Courage);
+		const FSimReaction* Before = FindReaction(World, P.Npc);
+		const bool bJustFroze = Before && Before->FrozeMinute != 0 && Before->FrozeMinute >= DisMinute(World) - X.FreezeRestMinutes;
+		const int32 First = Before && Before->Times > 0 ? 0 : 100;
+		const int32 Voice = P.Voice;
+		const int32 Fear = FMath::Clamp(P.Fear + First + Voice - Courage * 3 - (World.Refuge.Place.IsValid() ? 80 : 0), 0, DisOne);
+		const uint64 Key = P.Npc.Value, When = (uint64)DisMinute(World);
+		int32 S[(int32)EReaction::Count] = {};
+		int32 T[(int32)EReaction::Count][(int32)EReactTerm::Count] = {};
+		auto Add = [&S, &T](EReaction Choice, EReactTerm Term, int32 V) { S[(int32)Choice] += V; T[(int32)Choice][(int32)Term] += V; };
+
+		// Fuir.
+		Add(EReaction::Flee, EReactTerm::Fear, Fear);
+		Add(EReaction::Flee, EReactTerm::Exit, DisInside(World, *R) ? 60 : 160);
+		// Se cacher : un abri debout, a moins de 40 m.
+		FLocationId Hole;
+		int64 HoleSq = 40 * 40 + 1;
+		for (const FSimLocation& L : World.Locations)
+		{
+			const int64 D = DisSq(DisAt(L), Here);
+			if (D < HoleSq && DisIsBuilding(World, L) && IsPlaceUsable(World, L.Id)) { HoleSq = D; Hole = L.Id; }
+		}
+		if (Hole.IsValid())
+		{
+			Add(EReaction::Hide, EReactTerm::Fear, Fear * 7 / 10);
+			Add(EReaction::Hide, EReactTerm::Shelter, 240 - 5 * (int32)DisISqrt(HoleSq));
+		}
+		// Chercher les siens : le lien x le danger SUPPOSE. Il peut courir vers une maison vide.
+		FNpcId Sought;
+		FLocationId SoughtAt;
+		int32 BestPull = 0, BestSupposed = 0;
+		TArray<FNpcId, TInlineAllocator<16>> Kin;
+		DisKin(World, *R, Kin);
+		for (const FNpcId K : Kin)
+		{
+			const FNpcRecord* O = World.FindNpc(K);
+			if (!O || !IsBelievedNpc(World, *O)) { continue; }
+			const FLocationId At = DisSupposedPlace(World, *O);
+			const FSimLocation* L = FindLocation(World, At);
+			if (!L || DisSq(DisAt(*L), Here) < 15 * 15) { continue; }   // il est la, sous ses yeux
+			const int32 Zone = FMath::Max(1, P.RadiusM * 3 + X.SightMeters);
+			const int32 Supposed = FMath::Clamp(DisOne - DisOne * DisMeters(DisAt(*L), Center) / Zone, 0, DisOne);
+			const int32 OAge = O->GetAgeYears(World.Now);
+			const int32 Bond = FMath::Clamp(GetOpinion(World, P.Npc, K, World.Now), 0, 100) * 6 + (OAge < 8 ? 1300 : OAge < 16 ? 900 : 350);
+			const int32 Pull = Bond * Supposed / DisOne;
+			if (Pull > BestPull) { BestPull = Pull; BestSupposed = Supposed; Sought = K; SoughtAt = At; }
+		}
+		if (Sought.IsValid() && Age >= 12)
+		{
+			Add(EReaction::SeekKin, EReactTerm::Bond, BestPull);
+			Add(EReaction::SeekKin, EReactTerm::Supposed, BestSupposed / 10);
+			Add(EReaction::SeekKin, EReactTerm::Courage, Courage);
+		}
+		else if (Sought.IsValid()) { Add(EReaction::SeekKin, EReactTerm::Bond, 700); }   // un petit court vers ses parents
+		// Aider un blesse que l'on voit.
+		FNpcId Wounded;
+		if (Age >= 14)
+		{
+			int32 Best = MIN_int32;
+			for (const FSimInjury& I : World.Injuries)
+			{
+				if (I.StartMinute < DisMinute(World) - 60 || I.Severity < (uint8)EWoundSeverity::Strong || I.Npc == P.Npc) { continue; }
+				const FNpcRecord* O = World.FindNpc(I.Npc);
+				if (!O || !IsSimulatedNpc(*O) || FindBuried(World, I.Npc) || DisSq(NpcPositionMeters(World, *O, World.Now), Here) > (int64)X.HelpMeters * X.HelpMeters) { continue; }
+				const int32 Pull = GetOpinion(World, P.Npc, I.Npc, World.Now) * 3 + I.Severity * 60;
+				if (Pull > Best) { Best = Pull; Wounded = I.Npc; }
+			}
+			if (Wounded.IsValid())
+			{
+				Add(EReaction::Help, EReactTerm::Kindness, 520 + PersonalityAt(World, *R, EPersonalityAxis::Loyalty) + PersonalityAt(World, *R, EPersonalityAxis::Sociability) + ValueAt(World, *R, ESimValue::Family));
+				Add(EReaction::Help, EReactTerm::Bond, Best);
+				Add(EReaction::Help, EReactTerm::Courage, Courage * 2);
+			}
+		}
+		// L'auteur est tout pres.
+		FIntPoint AuthorAt;
+		if (P.Author != P.Npc && DisAuthorAt(World, P.Author, AuthorAt) && DisSq(AuthorAt, Here) <= (int64)X.AuthorMeters * X.AuthorMeters)
+		{
+			Add(EReaction::Beg, EReactTerm::Fear, Fear * 8 / 10);
+			Add(EReaction::Beg, EReactTerm::Exit, DisInside(World, *R) ? 250 : 60);
+			if (Age >= 18)
+			{
+				const FSimFaith* F = FaithOf(World, *R);
+				Add(EReaction::Fight, EReactTerm::Courage, Courage * 7);
+				Add(EReaction::Fight, EReactTerm::School, F && PowerOfSchool(World, F->School) == EPowerSource::Ki ? 200 : 0);
+				Add(EReaction::Fight, EReactTerm::Bond, Wounded.IsValid() ? 200 : 0);
+			}
+		}
+		// Rester fige, une minute au plus.
+		if (Fear > 800 && !bJustFroze)
+		{
+			Add(EReaction::Freeze, EReactTerm::Fear, 350 + (Fear - 800) * 3);
+			Add(EReaction::Freeze, EReactTerm::FirstTime, First * 2);
+			Add(EReaction::Freeze, EReactTerm::Courage, -Courage * 3);
+		}
+
+		int32 Best = (int32)EReaction::Flee;
+		for (int32 k = 1; k < (int32)EReaction::Count; ++k)
+		{
+			if (S[k] <= 0) { continue; }
+			Add((EReaction)k, EReactTerm::Chance, DisDraw(World, 20 + k, Key, When, 90));
+			if (S[k] > S[Best]) { Best = k; }
+		}
+		if (Fear < 250 && S[Best] < 450) { return; }             // il a entendu, il leve la tete, il reprend
+
+		const EReaction Choice = (EReaction)Best;
+		FSimActivityChoice C;
+		C.Type = ENpcActivity::React;
+		C.Location = R->State.Activity.Type != ENpcActivity::None && World.Now >= R->State.Activity.Arrive ? R->State.Activity.Location : R->State.CurrentLocation;
+		FNpcId For;
+		switch (Choice)
+		{
+		case EReaction::Flee:
+		{
+			const int64 Zone = (int64)FMath::Max(1, P.RadiusM) * 3;
+			C.Type = ENpcActivity::Flee;
+			C.Location = DisShelter(World, *R, Here, Center, Zone * Zone);
+			C.DurationMinutes = P.bFalse ? X.FalseMinutes : World.Mind.FleeMinutes;
+			break;
+		}
+		case EReaction::Hide:    C.Location = Hole; C.DurationMinutes = P.bFalse ? X.FalseMinutes / 2 : 60; break;
+		case EReaction::SeekKin: C.Location = SoughtAt; C.DurationMinutes = 20; For = Sought; break;
+		case EReaction::Help:    C.DurationMinutes = 45; For = Wounded; break;
+		case EReaction::Beg:
+		case EReaction::Fight:   C.DurationMinutes = 5; For = P.Author; break;
+		default:                 C.DurationMinutes = 1; break;
+		}
+		const FLocationId Home = R->State.Home;
+		InterruptActivity(World, P.Npc);
+		if (FNpcRecord* Rw = World.FindNpc(P.Npc))
+		{
+			FNpcNeed& Stress = Rw->Needs[(int32)ENeed::Stress];
+			Stress.SetValue(Stress.ValueAt(World.Now) + World.Mind.FleeStress * Fear / DisOne, World.Now);
+		}
+		FSimReaction& Row = DisReactionOf(World, P.Npc);
+		Row.Minute = DisMinute(World);
+		Row.Where = C.Location;
+		Row.For = For;
+		Row.Choice = (uint8)Choice;
+		Row.Times = (uint8)FMath::Min(255, Row.Times + 1);
+		Row.bFalse = P.bFalse;
+		if (Choice == EReaction::Freeze) { Row.FrozeMinute = Row.Minute; }
+		for (int32 k = 0; k < (int32)EReaction::Count; ++k) { Row.Score[k] = (int16)FMath::Clamp(S[k], -32000, 32000); }
+		for (int32 k = 0; k < (int32)EReactTerm::Count; ++k) { Row.Terms[k] = (int16)FMath::Clamp(T[Best][k], -32000, 32000); }
+		++World.DisasterStats.Reactions[Best];
+		if (Voice != 0) { ++World.DisasterStats.Calmed; }
+		if (P.bFalse) { ++World.DisasterStats.FalseFled; }
+		BeginChosenActivity(World, P.Npc, C);
+		if (Choice == EReaction::Flee) { DisScheduleCrowd(World, X.CrowdMinutes); }
+		if (Choice == EReaction::SeekKin && World.DisasterStats.Parent.IsEmpty())
+		{
+			const FNpcRecord* O = World.FindNpc(For);
+			const FSimLocation* L = FindLocation(World, SoughtAt);
+			if (O && O->GetAgeYears(World.Now) < 16 && Age >= 18 && L)
+			{
+				World.DisasterStats.Parent = FString::Printf(TEXT("jour %d : %u (%d ans) court vers le danger chercher %u (%d ans). Il le croit %s, a %d m. Sa peur valait %d, ce lien %d."),
+					DisToday(World), P.Npc.Value, Age, For.Value, O->GetAgeYears(World.Now), SoughtAt == Home ? TEXT("a la maison") : TEXT("ailleurs"), DisMeters(DisAt(*L), Here), Fear, BestPull);
+			}
+		}
+	}
+
+	// Une fois par minute : voir au moins trois personnes fuir vaut un danger de moitie. Par case de 16 m, jamais par paire.
+	void DisCrowd(FSimWorld& World)
+	{
+		const FDisasterRules& X = World.Disaster;
+		const int32 Now = DisMinute(World);
+		auto CellOf = [&X](FIntPoint P) { return FIntPoint((int32)DisFloor(P.X, X.CrowdCell), (int32)DisFloor(P.Y, X.CrowdCell)); };
+		TMap<FIntPoint, int32> Fleers;                         // recherche seulement
+		int32 Num = 0;
+		bool bFalse = false;
+		for (const FSimReaction& Q : World.Reactions)
+		{
+			if (Q.Choice != (uint8)EReaction::Flee || Q.Minute < Now - X.CrowdMinutes) { continue; }
+			const FNpcRecord* R = World.FindNpc(Q.Npc);
+			if (!R || R->State.Activity.Type != ENpcActivity::Flee) { continue; }
+			++Fleers.FindOrAdd(CellOf(NpcPositionMeters(World, *R, World.Now)));
+			bFalse |= Q.bFalse != 0;
+			++Num;
+		}
+		if (Num < X.FleersNeeded) { return; }
+		for (const FNpcRecord& R : World.Population)
+		{
+			const ENpcActivity Type = R.State.Activity.Type;
+			if (!IsSimulatedNpc(R) || Type == ENpcActivity::Flee || Type == ENpcActivity::Sleep || Type == ENpcActivity::React || Type == ENpcActivity::Trapped) { continue; }
+			const FSimReaction* Mine = FindReaction(World, R.Identity.Id);
+			if (Mine && Mine->Minute >= Now - 30) { continue; }    // il a deja choisi
+			const FIntPoint Cell = CellOf(NpcPositionMeters(World, R, World.Now));
+			int32 Seen = 0;
+			for (int32 dy = -1; dy <= 1; ++dy) { for (int32 dx = -1; dx <= 1; ++dx) { Seen += Fleers.FindRef(Cell + FIntPoint(dx, dy)); } }
+			if (Seen < X.FleersNeeded) { continue; }
+			FSimPendingReaction Q;
+			Q.Npc = R.Identity.Id;
+			Q.X = World.LastDanger.X; Q.Y = World.LastDanger.Y;
+			Q.RadiusM = 5;
+			Q.Fear = X.SecondHand * FMath::Min(Seen, X.FleersMax) / X.FleersMax;
+			Q.bFalse = bFalse ? 1 : 0;
+			World.PendingReactions.Add(Q);
+			++World.DisasterStats.Contagion;
+		}
+	}
+
+	// ---------- Les batiments ----------
+	void DisHit(FSimWorld& World, int32 Index, FAttackResult& Out, int32 Known = -1, bool bOld = false)
+	{
+		const FDisasterRules& X = World.Disaster;
+		const FLocationId Id = World.Locations[Index].Id;
+		const int32 At = DisLowerBuild(World, Id);
+		const bool bHad = World.BuildStates.IsValidIndex(At) && World.BuildStates[At].Place == Id;
+		const int32 Old = bHad ? World.BuildStates[At].Missing : 0;
+		const int32 Missing = Known >= 0 ? FMath::Min(DisOne, Known) : MissingPerMille(World, World.Locations[Index], bHad ? World.BuildStates[At].Repaired : 0);
+		if (Missing <= Old) { return; }
+		if (!bHad) { FSimBuildState New; New.Place = Id; World.BuildStates.Insert(New, At); }
+		FSimBuildState& B = World.BuildStates[At];
+		const EBuildState Now = BuildStateOf(X, Missing);
+		const bool bWasUsable = B.State < (uint8)EBuildState::Uninhabitable;
+		B.Missing = (uint16)Missing;
+		B.State = (uint8)Now;
+		B.ReadyDay = Now >= EBuildState::Damaged ? DisToday(World) + X.RepairDays + Missing * X.RepairDaysPerMille / DisOne : 0;
+		const int32 Ready = B.ReadyDay;
+		++Out.Buildings;
+		// Ce qui etait dedans : la part de ce qui tenait encore debout. L'argent, en metal, reste sous les pierres.
+		if (!bOld) { BreakStock(World, Id, (Missing - Old) * DisOne / FMath::Max(1, DisOne - Old)); }   // un vieux trou a deja casse ce qu'il devait casser
+		if (Now >= EBuildState::Uninhabitable && World.Locations[Index].Kind == ELocationKind::House)
+		{
+			Out.Homes += bWasUsable ? 1 : 0;
+			LoseHome(World, Id, Ready, Missing);
+		}
+	}
+
+	void DisBury(FSimWorld& World, FNpcId Npc, FLocationId Building, bool bDead, EWoundSeverity Severity, uint32 Crater)
+	{
+		const FDisasterRules& X = World.Disaster;
+		const int32 At = DisLowerBuried(World, Npc);
+		if (World.BuriedPeople.IsValidIndex(At) && World.BuriedPeople[At].Npc == Npc) { return; }
+		FSimBuried B;
+		B.Npc = Npc;
+		B.Building = Building;
+		B.SinceMinute = DisMinute(World);
+		B.DepthCm = (uint16)(X.DepthMinCm + DisDraw(World, 5, Npc.Value, Crater, X.DepthMaxCm - X.DepthMinCm));
+		B.NeedLitres = (int32)B.DepthCm * X.LitresPerMetre / 100;
+		B.Severity = (uint8)Severity;
+		B.bDead = bDead ? 1 : 0;
+		B.DeathMinute = bDead ? B.SinceMinute : B.SinceMinute + BuriedMinutes(DisDraw(World, 6, Npc.Value, Crater, 9999), Severity == EWoundSeverity::Grave);
+		if (!bDead) { InterruptActivity(World, Npc); }
+		World.BuriedPeople.Insert(B, At);
+		if (bDead) { return; }
+		ScheduleEvent(World, (FSimTime)B.DeathMinute * 60 + World.Now % 60, ESimEventType::Rescue, Npc);
+		BeginChosenActivity(World, Npc, TrappedActivity(World, *World.FindNpc(Npc)));
+	}
+
+	void DisAddBody(FSimWorld& World, FNpcId Npc, FIntPoint P, bool bSeen)
+	{
+		FSimBody B;
+		B.Npc = Npc;
+		B.X = P.X; B.Y = P.Y;
+		B.Minute = DisMinute(World);
+		B.CoveredMinute = B.Minute + (bSeen ? 3 + DisDraw(World, 7, Npc.Value, (uint64)B.Minute, 12) : 24 * 60);
+		World.Bodies.Add(B);
+	}
+
+	void DisFree(FSimWorld& World, int32 At, FNpcId By)
+	{
+		const FSimBuried B = World.BuriedPeople[At];
+		World.BuriedPeople.RemoveAt(At);
+		const FSimLocation* L = FindLocation(World, B.Building);
+		const FIntPoint P = L ? DisAt(*L) : FIntPoint::ZeroValue;
+		if (B.bDead) { DisAddBody(World, B.Npc, P, true); RevealDeath(World, B.Npc, By); return; }
+		++World.DisasterStats.Freed;
+		const int32 Hours = (DisMinute(World) - B.SinceMinute) / 60;
+		// Tous ceux qui creusent la, pas seulement le dernier.
+		TArray<FNpcId, TInlineAllocator<8>> Diggers;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Rescue && R.State.Activity.Location == B.Building && World.Now >= R.State.Activity.Arrive) { Diggers.Add(R.Identity.Id); }
+		}
+		if (By.IsValid()) { Diggers.AddUnique(By); }
+		const FLocationId Home = World.FindNpc(B.Npc)->State.Home;
+		for (const FNpcId D : Diggers)
+		{
+			AddService(World, B.Npc, D, EServiceKind::Defence, 60);
+			WitnessFact(World, B.Npc, EFactType::SavedLife, D, B.Npc.Value);
+			WitnessHome(World, Home, EFactType::SavedLife, D, B.Npc.Value);
+		}
+		if (By.IsValid()) { NoteExploit(World, By, EExploit::SavedFromRubble); }
+		if (Hours >= 48) { NoteExploit(World, B.Npc, EExploit::SurvivedAlone); }
+		if (World.DisasterStats.Freeing.IsEmpty() || Hours > World.DisasterStats.FreeingHours)
+		{
+			World.DisasterStats.FreeingHours = Hours;
+			World.DisasterStats.Freeing = FString::Printf(TEXT("jour %d : %u (%d ans) sort vivant apres %d heures sous %d cm de gravats, degage par %d personnes."),
+				DisToday(World), B.Npc.Value, World.FindNpc(B.Npc)->GetAgeYears(World.Now), Hours, (int32)B.DepthCm, Diggers.Num());
+		}
+		AddFeeling(World, B.Npc, EEmotion::Fear, 700, EFeelingCause::Buried, 0);
+		AddPhobia(World, B.Npc, EPhobiaKind::Place, SimLand::CellOfMeters(P.X, P.Y), 1, 150);
+		InterruptActivity(World, B.Npc);
+		if (B.Severity != 0) { AddInjury(World, B.Npc, (EFightPart)DisDraw(World, 8, B.Npc.Value, (uint64)B.SinceMinute, 3), (EWoundSeverity)B.Severity, EFightWeapon::Rubble); }
+		if (!World.FindNpc(B.Npc)->State.bAlive) { return; }
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Disaster), SimSeed::Combine(B.Npc.Value, (uint64)DisMinute(World))));
+		StartNextActivity(World, B.Npc, Rng);
+	}
+
+	// Ou CE chercheur croit que l'on est enseveli. Les appels, les voisins et les heures qui passent finissent par le dire.
+	FLocationId DisWhereToDig(const FSimWorld& World, const FNpcRecord& R, const FSimBuried& B, const FNpcRecord& O)
+	{
+		const int32 Hours = FMath::Max(0, DisMinute(World) - B.SinceMinute) / 60;
+		const int32 Knows = 550 + Hours * 25 - (B.bDead ? 200 : 0);
+		if (DisDraw(World, 9, SimSeed::Combine(R.Identity.Id.Value, B.Npc.Value), (uint64)(Hours / 3)) < Knows) { return B.Building; }
+		const FLocationId Guess = O.State.Home != B.Building ? O.State.Home : FindWorkplaceOf(World, O);
+		return Guess.IsValid() && !IsPlaceUsable(World, Guess) ? Guess : B.Building;
+	}
+
+	void DisWitness(FSimWorld& World, const FSimAttack& A, FIntPoint Center, TConstArrayView<int32> Seeing)
+	{
+		if (!A.Author.IsValid()) { return; }
+		const FDisasterRules& X = World.Disaster;
+		FIntPoint From;
+		const bool bThere = DisAuthorAt(World, A.Author, From);
+		const int32 Light = SimUtility::Daylight(TimeOfDay(World.Now));
+		const uint32 Cell = PackFactCell(Center);
+		for (const int32 i : Seeing)
+		{
+			const FNpcRecord& R = World.Population[i];
+			const FNpcId Me = R.Identity.Id;
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 5 || Me == A.Author || FindBuried(World, Me)) { continue; }
+			const int32 D = bThere ? DisMeters(NpcPositionMeters(World, R, World.Now), From) : MAX_int32;
+			if (D <= 150)
+			{
+				// Lumiere, distance, habitude, tenue, aura : une grande energie trahit meme un masque.
+				const bool bHeardOf = FactsOf(World, Me).ContainsByPredicate([&A](const FSimFact& F) { return F.Subject == A.Author; });
+				const int32 Habit = FMath::Min(250, FMath::Abs(GetOpinion(World, Me, A.Author, World.Now)) * 5 + (bHeardOf ? 100 : 0));
+				const int32 Score = Light / 4 + 300 * (150 - D) / 150 + Habit + ((A.Flags & AttackFlag::Masked) ? 0 : 150) + FMath::Min(350, A.Energy / 10);
+				if (Score >= X.RecogniseFrom) { WitnessFact(World, Me, EFactType::Razed, A.Author, Cell, FMath::Min(DisOne, Score)); ++World.DisasterStats.Recognised; continue; }
+			}
+			// Il n'a rien reconnu. Certains nomment celui qu'ils detestent deja ; ils peuvent se tromper.
+			if (DisDraw(World, 10, Me.Value, Cell) >= 60) { continue; }
+			const FSimGrievance* Worst = nullptr;
+			for (const FSimGrievance& G : World.Grievances) { if (G.Holder == Me && G.Target != Me && (!Worst || G.Force > Worst->Force)) { Worst = &G; } }
+			if (!Worst) { continue; }
+			const FNpcId Suspect = Worst->Target;
+			const FNpcRecord* Sus = World.FindNpc(Suspect);
+			if (!Sus || Sus->GetAgeYears(World.Now) < 16) { continue; }   // personne n'accuse un enfant
+			WitnessFact(World, Me, EFactType::Razed, Suspect, Cell, 320);
+			World.DisasterStats.Wrong += Suspect != A.Author ? 1 : 0;
+		}
+	}
+}
+
+// =====================================================================
+//  Fonctions pures
+// =====================================================================
+int32 AttackRow(const FDisasterRules& X, int64 D, int32 Radius)
+{
+	const int64 R = FMath::Max(1, Radius);
+	return D <= R ? 0 : D * DisOne <= R * X.GraveUpTo ? 1 : D * DisOne <= R * X.WoundUpTo ? 2 : 3;
+}
+
+int32 BuriedMinutes(int32 Draw, bool bGrave)
+{
+	// Part encore vivante (sur 10 000) a chaque heure ; entre deux points, une droite.
+	static const int32 Hour[] = { 0, 6, 24, 48, 72, 120 }, Alive[] = { 10000, 7000, 4500, 2000, 500, 0 };
+	int32 k = 0;
+	while (k < 4 && Draw < Alive[k + 1]) { ++k; }
+	const int32 Minutes = Hour[k] * 60 + (Alive[k] - Draw) * (Hour[k + 1] - Hour[k]) * 60 / FMath::Max(1, Alive[k] - Alive[k + 1]);
+	return FMath::Max(1, bGrave ? Minutes / 2 : Minutes);
+}
+
+int32 MissingPerMille(const FSimWorld& World, const FSimLocation& L, uint32 After)
+{
+	const int32* Half = DisBox(World.Disaster, L);
+	const int64 CX = (int64)L.PositionMeters.X * 100, CY = (int64)L.PositionMeters.Y * 100, CZ = (int64)L.PositionMeters.Z * 100;
+	TArray<const FSimCrater*, TInlineAllocator<16>> Near;
+	for (const FSimCrater& C : World.Craters)
+	{
+		const int64 Reach = (int64)C.RadiusCm + FMath::Max(Half[0], Half[1]);
+		if (C.Id > After && !(C.Flags & AttackFlag::OnlyHole) && FMath::Abs(C.X - CX) <= Reach && FMath::Abs(C.Y - CY) <= Reach) { Near.Add(&C); }
+	}
+	if (Near.Num() == 0) { return 0; }
+	int32 Gone = 0;
+	for (int32 z = 0; z < 4; ++z)
+	{
+		for (int32 y = 0; y < 5; ++y)
+		{
+			for (int32 x = 0; x < 6; ++x)
+			{
+				const int64 PX = CX - Half[0] + (2 * x + 1) * Half[0] / 6, PY = CY - Half[1] + (2 * y + 1) * Half[1] / 5, PZ = CZ + (2 * z + 1) * Half[2] / 8;
+				for (const FSimCrater* C : Near)
+				{
+					const int64 DX = PX - C->X, DY = PY - C->Y, DZ = PZ - C->Z;
+					if (DX * DX + DY * DY + DZ * DZ <= (int64)C->RadiusCm * C->RadiusCm) { ++Gone; break; }
+				}
+			}
+		}
+	}
+	return Gone * DisOne / 120;
+}
+
+EBuildState BuildStateOf(const FDisasterRules& X, int32 Missing)
+{
+	return Missing >= X.DestroyedFrom ? EBuildState::Destroyed : Missing >= X.UninhabitableFrom ? EBuildState::Uninhabitable : Missing >= X.DamagedFrom ? EBuildState::Damaged : EBuildState::Intact;
+}
+
+bool NoteOldDamage(FSimWorld& World, FLocationId Place, int32 MissingPerMille)
+{
+	const int32 Index = World.Locations.IndexOfByPredicate([Place](const FSimLocation& L) { return L.Id == Place; });
+	if (!DisasterOn(World) || !World.Locations.IsValidIndex(Index) || !DisIsBuilding(World, World.Locations[Index]) || MissingPerMille <= 0) { return false; }
+	FAttackResult Out;
+	DisHit(World, Index, Out, MissingPerMille, true);
+	return Out.Buildings > 0;
+}
+
+// =====================================================================
+//  Lire
+// =====================================================================
+bool DisasterOn(const FSimWorld& World) { return World.Disaster.bEnabled && World.bDailyLifeEnabled; }
+
+const FSimBuildState* FindBuildState(const FSimWorld& World, FLocationId Place)
+{
+	if (World.BuildStates.Num() == 0) { return nullptr; }
+	const int32 At = DisLowerBuild(World, Place);
+	return World.BuildStates.IsValidIndex(At) && World.BuildStates[At].Place == Place ? &World.BuildStates[At] : nullptr;
+}
+
+bool IsPlaceUsable(const FSimWorld& World, FLocationId Place)
+{
+	const FSimBuildState* B = FindBuildState(World, Place);
+	return !B || B->State < (uint8)EBuildState::Uninhabitable;
+}
+
+const FSimBuried* FindBuried(const FSimWorld& World, FNpcId Npc)
+{
+	if (World.BuriedPeople.Num() == 0) { return nullptr; }
+	const int32 At = DisLowerBuried(World, Npc);
+	return World.BuriedPeople.IsValidIndex(At) && World.BuriedPeople[At].Npc == Npc ? &World.BuriedPeople[At] : nullptr;
+}
+
+const FSimReaction* FindReaction(const FSimWorld& World, FNpcId Npc)
+{
+	if (World.Reactions.Num() == 0) { return nullptr; }
+	const int32 At = DisLowerReaction(World, Npc);
+	return World.Reactions.IsValidIndex(At) && World.Reactions[At].Npc == Npc ? &World.Reactions[At] : nullptr;
+}
+
+FSimActivityChoice TrappedActivity(const FSimWorld& World, const FNpcRecord& R)
+{
+	FSimActivityChoice C;
+	const FSimBuried* B = FindBuried(World, R.Identity.Id);
+	C.Type = ENpcActivity::Trapped;
+	C.Location = B ? B->Building : R.State.CurrentLocation;
+	C.DurationMinutes = 6 * 60;
+	return C;
+}
+
+// =====================================================================
+//  L'attaque
+// =====================================================================
+FAttackResult ApplyAttack(FSimWorld& World, const FSimAttack& A)
+{
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Attack);
+	FAttackResult Out;
+	const FDisasterRules& X = World.Disaster;
+	const int32 Radius = X.MaxAttackRadiusCm > 0 ? FMath::Min(A.RadiusCm, X.MaxAttackRadiusCm) : A.RadiusCm;
+	if (Radius <= 0) { return Out; }
+
+	// 1. Le trou.
+	ApplyCrater(World, A.CenterCm, Radius);
+	if (!DisasterOn(World)) { return Out; }
+	if (Radius >= X.MinCraterCm)
+	{
+		FSimCrater C;
+		C.X = A.CenterCm.X; C.Y = A.CenterCm.Y; C.Z = (int32)A.CenterCm.Z;
+		C.RadiusCm = Radius;
+		C.Minute = DisMinute(World);
+		C.Kind = A.Kind;
+		C.Flags = A.Flags & AttackFlag::OnlyHole;
+		// Creuser longtemps au meme endroit : un trou contenu dans un autre n'ajoute rien.
+		const bool bInside = World.Craters.ContainsByPredicate([&C](const FSimCrater& O)
+		{
+			const int64 Room = (int64)O.RadiusCm - C.RadiusCm, DX = O.X - C.X, DY = O.Y - C.Y, DZ = (int64)O.Z - C.Z;
+			return Room >= 0 && O.FilledCm == 0 && O.Flags <= C.Flags && DX * DX + DY * DY + DZ * DZ <= Room * Room;
+		});
+		// Mais si l'on a repare la depuis, il compte de nouveau.
+		if (!bInside || World.BuildStates.ContainsByPredicate([](const FSimBuildState& B) { return B.Repaired != 0; }))
+		{
+			if (World.Craters.Num() >= X.KeepCraters)              // le plus petit s'oublie ; les batiments ont deja garde leur etat
+			{
+				int32 Least = 0;
+				for (int32 k = 1; k < World.Craters.Num(); ++k) { if (World.Craters[k].RadiusCm < World.Craters[Least].RadiusCm) { Least = k; } }
+				World.Craters.RemoveAt(Least);
+			}
+			C.Id = ++World.LastCrater;
+			World.Craters.Add(C);
+			Out.Crater = C.Id;
+		}
+	}
+	if (A.Flags & AttackFlag::OnlyHole) { return Out; }
+	++World.DisasterStats.Attacks;
+	const FIntPoint Center((int32)DisFloor(A.CenterCm.X, 100), (int32)DisFloor(A.CenterCm.Y, 100));
+	const int32 RadiusM = FMath::Max(1, Radius / 100);
+	const uint64 Key = SimSeed::Combine(SimSeed::Combine((uint64)World.Now, (uint64)A.CenterCm.X), SimSeed::Combine((uint64)A.CenterCm.Y, (uint64)Radius));
+	const uint32 Key32 = (uint32)(Key ^ (Key >> 32));
+	World.LastDanger = Center;
+
+	// 2. Les victimes. D'abord on regarde, sans rien changer.
+	const int64 Reach = (int64)RadiusM * X.WoundUpTo / DisOne + 12;
+	TArray<const FSimLocation*> Near;
+	for (const FSimLocation& L : World.Locations) { if (DisIsBuilding(World, L) && DisSq(DisAt(L), Center) <= Reach * Reach) { Near.Add(&L); } }
+	struct FVictim { FNpcId Npc; FIntPoint At; FLocationId Building; int32 Row; };
+	TArray<FVictim> Victims;
+	TArray<int32> Seeing;
+	TArray<FSimPendingReaction> React;
+	const int64 Heard = (int64)World.Mind.DangerHeardBaseMeters + (int64)World.Mind.DangerHeardPerMeter * RadiusM, Zone = (int64)RadiusM * 3 + X.SightMeters;
+	const int64 Look = FMath::Max3<int64>(Heard, Zone, Reach);
+	TArray<FDisCrowd, TInlineAllocator<4>> Crowds;
+	DisCrowds(World, Crowds);
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (!IsSimulatedNpc(R)) { continue; }
+		const FIntPoint P = DisStands(World, A, Crowds, R);
+		const int64 Sq = DisSq(P, Center);
+		if (Sq > Look * Look) { continue; }
+		Out.Heard += Sq <= Heard * Heard ? 1 : 0;
+		if (Sq <= FMath::Square((int64)150 + RadiusM)) { Seeing.Add(i); }
+		if (Sq <= Reach * Reach && !FindBuried(World, R.Identity.Id))
+		{
+			const FSimLocation* In = DisInside(World, R);
+			const FSimLocation* Ground = In ? In : FindLocation(World, World.Now >= R.State.Activity.Arrive ? R.State.Activity.Location : R.State.Activity.From);
+			const FInt64Vector Body((int64)P.X * 100, (int64)P.Y * 100, (Ground ? (int64)Ground->PositionMeters.Z * 100 : A.CenterCm.Z) + 100);
+			const int64 DX = Body.X - A.CenterCm.X, DY = Body.Y - A.CenterCm.Y, DZ = Body.Z - A.CenterCm.Z;
+			int32 Row = AttackRow(X, DisISqrt(DX * DX + DY * DY + DZ * DZ), Radius);
+			if (Row < 3)
+			{
+				// Chaque metre plein entre lui et le centre fait descendre d'une ligne ; le reste est une chance.
+				const int32 Cm = DisProtection(World, Body, A.CenterCm, In, Near);
+				Row = FMath::Min(3, Row + Cm / 100 + (DisDraw(World, 1, R.Identity.Id.Value, Key, 99) < Cm % 100 ? 1 : 0));
+			}
+			if (Row < 3 || In) { Victims.Add({ R.Identity.Id, P, In ? In->Id : FLocationId(), Row }); }
+		}
+		if (Sq <= FMath::Max(Zone, Heard) * FMath::Max(Zone, Heard))
+		{
+			FSimPendingReaction Q;
+			Q.Npc = R.Identity.Id;
+			Q.X = Center.X; Q.Y = Center.Y;
+			Q.RadiusM = RadiusM;
+			Q.Fear = FMath::Clamp((int32)(1100 - 850 * DisISqrt(Sq) / FMath::Max<int64>(1, Zone)), 200, 1100);
+			if (Sq > Zone * Zone) { Q.Fear = X.FarFear; }      // au loin : il entend, et pense aux siens
+			Q.Author = A.Author;
+			React.Add(Q);
+		}
+	}
+	const FLocationId Where = Near.Num() > 0 ? Near[0]->Id : FLocationId();
+
+	// 3. Les batiments, avant les morts : on doit savoir qui est dessous.
+	if (A.Flags & AttackFlag::Measured)
+	{
+		for (const TPair<FLocationId, int32>& M : A.Missing)
+		{
+			const int32 i = (int32)M.Key.Value - 1;
+			if (World.Locations.IsValidIndex(i) && DisIsBuilding(World, World.Locations[i])) { DisHit(World, i, Out, M.Value); }
+		}
+	}
+	for (int32 i = 0; i < World.Locations.Num() && !(A.Flags & AttackFlag::Measured); ++i)
+	{
+		if (DisSq(DisAt(World.Locations[i]), Center) <= FMath::Square((int64)RadiusM + 12) && DisIsBuilding(World, World.Locations[i])) { DisHit(World, i, Out); }
+	}
+
+	// 4. Morts, blesses, ensevelis. La mort passe toujours par KillNpc.
+	FNpcId FirstDead;
+	TArray<FVictim> Dead;
+	for (const FVictim& V : Victims)
+	{
+		const FNpcRecord* R = World.FindNpc(V.Npc);
+		if (!R || !R->State.bAlive) { continue; }
+		const FSimBuildState* B = V.Building.IsValid() ? FindBuildState(World, V.Building) : nullptr;
+		const bool bFell = B && B->State >= (uint8)EBuildState::Uninhabitable;
+		const bool bUnder = bFell && DisDraw(World, 4, V.Npc.Value, Key) < (int32)B->Missing * X.BuryPerMille / DisOne;
+		const bool bDead = V.Row == 0 || (V.Row == 1 && DisDraw(World, 2, V.Npc.Value, Key) < X.GraveDies);
+		const EWoundSeverity Severity = V.Row == 1 ? EWoundSeverity::Grave
+			: V.Row == 2 ? (DisDraw(World, 3, V.Npc.Value, Key) < X.StrongPerMille ? EWoundSeverity::Strong : EWoundSeverity::Light)
+			: bUnder && DisDraw(World, 11, V.Npc.Value, Key) < 400 ? EWoundSeverity::Strong : EWoundSeverity::None;
+		if (bDead)
+		{
+			if (!FirstDead.IsValid()) { FirstDead = V.Npc; }
+			++Out.Dead;
+			KillNpc(World, V.Npc, EChronicleType::Disaster, false);    // personne ne le sait encore
+			if (bUnder) { DisBury(World, V.Npc, V.Building, true, EWoundSeverity::None, Key32); } else { Dead.Add(V); }
+			continue;
+		}
+		if (bUnder) { ++Out.Buried; DisBury(World, V.Npc, V.Building, false, Severity, Key32); continue; }
+		if (V.Row == 2) { DisReactionOf(World, V.Npc).DeafUntil = DisMinute(World) + X.DeafMinutes; }
+		if (Severity == EWoundSeverity::None) { continue; }
+		(Severity == EWoundSeverity::Grave ? Out.Grave : Severity == EWoundSeverity::Strong ? Out.Strong : Out.Light) += 1;
+		AddInjury(World, V.Npc, (EFightPart)DisDraw(World, 12, V.Npc.Value, Key, 3), Severity, A.Kind == (uint8)EAttackKind::Fire ? EFightWeapon::Fire : A.Kind == (uint8)EAttackKind::Cut ? EFightWeapon::Blade : EFightWeapon::Blast);
+	}
+	World.DisasterStats.Dead += Out.Dead;
+	World.DisasterStats.Buried += Out.Buried;
+
+	// 5. La verite, dans le registre ferme. Puis ce que chacun a VU.
+	if (A.Author.IsValid() && (Out.Dead > 0 || Out.Homes > 0))
+	{
+		FSimCrime Crime;
+		Crime.Author = A.Author;
+		Crime.Victim = FirstDead;
+		Crime.Amount = Out.Dead;
+		Crime.Kind = (uint8)ECrimeKind::Disaster;
+		Crime.Where = Where;
+		FCrimeTruth::Record(World, Crime);
+	}
+	DisWitness(World, A, Center, Seeing);
+	// Les corps que quelqu'un voit : on les couvre, et les proches l'apprennent. Les autres, au matin.
+	for (const FVictim& V : Dead)
+	{
+		FNpcId Finder;
+		for (const int32 i : Seeing)
+		{
+			const FNpcRecord& W = World.Population[i];
+			if (!IsSimulatedNpc(W) || W.GetAgeYears(World.Now) < 12 || FindBuried(World, W.Identity.Id) || DisSq(NpcPositionMeters(World, W, World.Now), V.At) > (int64)X.SightMeters * X.SightMeters) { continue; }
+			Finder = W.Identity.Id;
+			break;
+		}
+		DisAddBody(World, V.Npc, V.At, Finder.IsValid());
+		if (Finder.IsValid()) { RevealDeath(World, V.Npc, Finder); }
+	}
+
+	// 6. La peur. Les choix ont l'heure du danger : les etaler sur plusieurs images ne change rien.
+	QueueDangerShock(World, Center, RadiusM, (int32)Heard);
+	for (const FSimPendingReaction& Q : React)
+	{
+		const FNpcRecord* R = World.FindNpc(Q.Npc);
+		if (R && R->State.bAlive && !FindBuried(World, Q.Npc)) { World.PendingReactions.Add(Q); ++Out.Reacting; }
+	}
+	return Out;
+}
+
+int32 PumpReactions(FSimWorld& World, int32 Max)
+{
+	if (World.PendingReactions.Num() == 0) { return 0; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Reactions);
+	while (Max > 0 && World.PendingReactions.Num() > 0)
+	{
+		if (World.PendingReactions[0].Voice > 0)
+		{
+			// Une vague : on lit les voix UNE fois, pour tous. Lues a chaque morceau, elles changeraient avec le decoupage.
+			TArray<FDisVoice> Voices;
+			DisVoices(World, World.LastDanger, 400, Voices);
+			for (FSimPendingReaction& P : World.PendingReactions)
+			{
+				const FNpcRecord* R = World.FindNpc(P.Npc);
+				P.Voice = R && !DisIsDeaf(World, P.Npc) ? (int16)DisVoice(World, P.Npc, NpcPositionMeters(World, *R, World.Now), Voices) : 0;
+			}
+		}
+		int32 N = 0;
+		while (N < Max && N < World.PendingReactions.Num() && World.PendingReactions[N].Voice <= 0)
+		{
+			const FSimPendingReaction P = World.PendingReactions[N++];   // copie : une reaction peut en ajouter
+			DisReact(World, P);
+		}
+		World.PendingReactions.RemoveAt(0, N);
+		Max -= N;
+	}
+	return World.PendingReactions.Num();
+}
+
+int32 FalseAlarm(FSimWorld& World, FNpcId Crier, FIntPoint Meters)
+{
+	if (!DisasterOn(World)) { return 0; }
+	const FDisasterRules& X = World.Disaster;
+	PumpReactions(World);
+	++World.DisasterStats.FalseAlarms;
+	World.LastDanger = Meters;
+	int32 Num = 0;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.Identity.Id == Crier || R.State.Activity.Type == ENpcActivity::Sleep || DisIsDeaf(World, R.Identity.Id)) { continue; }
+		const int32 D = DisMeters(NpcPositionMeters(World, R, World.Now), Meters);
+		if (D > 2 * X.SightMeters) { continue; }
+		FSimPendingReaction Q;
+		Q.Npc = R.Identity.Id;
+		Q.X = Meters.X; Q.Y = Meters.Y;
+		Q.RadiusM = 10;
+		Q.Fear = 650 - D * 3 + (Crier.IsValid() ? FMath::Clamp(GetOpinion(World, R.Identity.Id, Crier, World.Now), -60, 60) * 3 : 0);
+		if (Crier.IsValid() && FactsOf(World, R.Identity.Id).ContainsByPredicate([Crier](const FSimFact& F) { return F.Type == EFactType::CriedWolf && F.Subject == Crier; })) { Q.Fear -= 400; }   // il a deja menti
+		Q.bFalse = 1;
+		World.PendingReactions.Add(Q);
+		++Num;
+	}
+	const int32 Before = World.DisasterStats.FalseFled;
+	PumpReactions(World);
+	const int32 Believed = World.DisasterStats.FalseFled - Before;
+	if (Crier.IsValid())
+	{
+		// Ceux qui ont couru pour rien le diront : sa parole vaut moins.
+		TArray<FNpcId> Fooled;
+		for (const FSimReaction& Q : World.Reactions) { if (Q.bFalse && Q.Minute == DisMinute(World)) { Fooled.Add(Q.Npc); } }
+		for (const FNpcId Id : Fooled) { WitnessFact(World, Id, EFactType::CriedWolf, Crier, PackFactCell(Meters)); }
+	}
+	if (Believed > 0 && World.DisasterStats.False.IsEmpty())
+	{
+		const FString Cause = Crier.IsValid() ? FString::Printf(TEXT("%u crie au danger"), Crier.Value) : FString(TEXT("un coup de tonnerre ressemble trop a l'autre bruit"));
+		World.DisasterStats.False = FString::Printf(TEXT("jour %d : %s. %d personnes l'entendent, %d laissent leur travail. Il n'y avait rien."), DisToday(World), *Cause, Num, Believed);
+	}
+	return Believed;
+}
+
+void ExecuteRescue(FSimWorld& World, FNpcId Npc)
+{
+	if (!DisasterOn(World)) { return; }
+	if (!Npc.IsValid())
+	{
+		if (World.FalseAlarmAt == World.Now)
+		{
+			World.FalseAlarmAt = 0;
+			const FNpcId Crier = World.FalseAlarmBy;
+			const FNpcRecord* R = World.FindNpc(Crier);
+			if (Crier.IsValid() && (!R || !IsSimulatedNpc(*R))) { return; }
+			const FIntPoint At = R ? NpcPositionMeters(World, *R, World.Now) : World.LastDanger;
+			FalseAlarm(World, Crier, At);
+			return;
+		}
+		if (World.CrowdAt != World.Now) { return; }
+		World.CrowdAt = 0;
+		DisCrowd(World);
+		PumpReactions(World);
+		if (World.CrowdUntilMinute > DisMinute(World)) { DisScheduleCrowd(World, 0); }
+		return;
+	}
+	const int32 At = DisLowerBuried(World, Npc);
+	if (!World.BuriedPeople.IsValidIndex(At) || World.BuriedPeople[At].Npc != Npc || World.BuriedPeople[At].bDead || World.BuriedPeople[At].DeathMinute != DisMinute(World)) { return; }   // on l'a sorti
+	World.BuriedPeople[At].bDead = 1;
+	++World.DisasterStats.DiedUnder;
+	KillNpc(World, Npc, EChronicleType::Disaster, false);
+}
+
+void BuriedDied(FSimWorld& World, FNpcId Npc)
+{
+	if (World.BuriedPeople.Num() == 0) { return; }
+	const int32 At = DisLowerBuried(World, Npc);
+	if (World.BuriedPeople.IsValidIndex(At) && World.BuriedPeople[At].Npc == Npc) { World.BuriedPeople[At].bDead = 1; }
+}
+
+void ReactionEnd(FSimWorld& World, FNpcId Id, FLocationId Where)
+{
+	const FSimReaction* Found = FindReaction(World, Id);
+	if (!Found) { return; }
+	const FSimReaction Q = *Found;
+	switch ((EReaction)Q.Choice)
+	{
+	case EReaction::Freeze:                                     // il se reveille : maintenant, il choisit
+	{
+		FSimPendingReaction P;
+		P.Npc = Id;
+		P.X = World.LastDanger.X; P.Y = World.LastDanger.Y;
+		P.RadiusM = 10;
+		P.Fear = 700;
+		World.PendingReactions.Add(P);
+		break;
+	}
+	case EReaction::Help:
+	{
+		FSimInjury* Worst = nullptr;
+		for (FSimInjury& I : World.Injuries) { if (I.Npc == Q.For && (!Worst || I.Severity > Worst->Severity)) { Worst = &I; } }
+		if (!Worst) { break; }
+		Worst->Care = (uint8)FMath::Min(255, Worst->Care + 1);
+		++World.InjuryStats.CareGiven;
+		AddService(World, Q.For, Id, EServiceKind::Care, 25);
+		break;
+	}
+	case EReaction::Fight:
+	{
+		const FNpcRecord* A = World.FindNpc(Q.For);
+		if (A && IsSimulatedNpc(*A) && IsAllowedTarget(World, Id, Q.For, EViolenceKind::Assault) && IsInPlace(*A, Where, World.Now))
+		{
+			FightNow(World, Id, Q.For, Where, EFightIntent::Arrest, EFightWeapon::Tool, EFightWeapon::Fists, false);
+		}
+		break;
+	}
+	default: break;
+	}
+}
+
+// =====================================================================
+//  Les secours
+// =====================================================================
+void AddRescueOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
+{
+	using namespace SimUtility;
+	if (World.BuriedPeople.Num() == 0) { return; }
+	const FDisasterRules& X = World.Disaster;
+	const int32 Age = R.GetAgeYears(World.Now);
+	if (Age < 16 || Age > 65 || IsBedridden(World, R.Identity.Id)) { return; }
+	const FIntPoint Here = NpcPositionMeters(World, R, World.Now);
+	const FSimJobDef* Job = FindJob(World, R.State.Job);
+	const bool bDuty = (Job && Job->bClergy) || World.Offices.ContainsByPredicate([&R](const FSimOffice& O) { return O.Npc == R.Identity.Id; });
+	FLocationId Best;
+	int32 BestPull = 0;
+	for (const FSimBuried& B : World.BuriedPeople)
+	{
+		const FNpcRecord* O = World.FindNpc(B.Npc);
+		const FSimLocation* L = FindLocation(World, B.Building);
+		if (!O || !L) { continue; }
+		const int32 Days = (DisMinute(World) - B.SinceMinute) / (24 * 60);
+		const bool bKin = O->State.Home == R.State.Home || O->Identity.Mother == R.Identity.Id || O->Identity.Father == R.Identity.Id || O->State.Spouse == R.Identity.Id
+			|| R.Identity.Mother == B.Npc || R.Identity.Father == B.Npc;
+		if (Days >= (bKin ? 10 : 3) || (!bKin && DisSq(DisAt(*L), Here) > (int64)X.SearchMeters * X.SearchMeters)) { continue; }   // l'espoir s'use ; celui des siens, moins vite
+		const FLocationId Where = DisWhereToDig(World, R, B, *O);
+		const FSimLocation* At = FindLocation(World, Where);
+		if (!At || At->Occupants >= X.MaxDiggers) { continue; }
+		const int32 Pull = FMath::Clamp((bKin ? 1400 : bDuty ? 900 : 620) + GetOpinion(World, R.Identity.Id, B.Npc, World.Now) * 4 - Days * 120 - DisMeters(DisAt(*At), Here) / 4, 0, 1800);
+		if (Pull > BestPull) { BestPull = Pull; Best = Where; }
+	}
+	if (!Best.IsValid()) { return; }
+	const int32 C[] = { InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)), FMath::Max(700, Daylight(TimeOfDay(World.Now))) };
+	FActivityOption& O = Options.AddDefaulted_GetRef();
+	O.Option = EActivityOption::Rescue;
+	O.Choice.Type = ENpcActivity::Rescue;
+	O.Choice.Location = Best;
+	O.Choice.DurationMinutes = X.DigMinutes;
+	O.Score = (int32)((int64)Combine(C, UE_ARRAY_COUNT(C)) * BestPull / One);
+	O.AddTerm(EScoreTerm::Fatigue, C[0]);
+	O.AddTerm(EScoreTerm::Night, C[1]);
+	O.AddTerm(EScoreTerm::Kin, BestPull);
+}
+
+int32 ClearRubble(FSimWorld& World, FLocationId Building, int32 Litres, FNpcId By)
+{
+	int32 Freed = 0;
+	while (Litres > 0)
+	{
+		// Celui qui est le plus pres d'etre degage ; a egalite, le plus petit numero.
+		int32 At = INDEX_NONE;
+		for (int32 k = 0; k < World.BuriedPeople.Num(); ++k)
+		{
+			const FSimBuried& B = World.BuriedPeople[k];
+			if (B.Building == Building && (At == INDEX_NONE || B.NeedLitres - B.DugLitres < World.BuriedPeople[At].NeedLitres - World.BuriedPeople[At].DugLitres)) { At = k; }
+		}
+		if (At == INDEX_NONE) { break; }
+		FSimBuried& B = World.BuriedPeople[At];
+		const int32 Used = FMath::Min(Litres, B.NeedLitres - B.DugLitres);
+		B.DugLitres += Used;
+		Litres -= Used;
+		if (B.DugLitres < B.NeedLitres) { break; }
+		Freed += B.bDead ? 0 : 1;
+		DisFree(World, At, By);
+	}
+	return Freed;
+}
+
+int32 RescueEnd(FSimWorld& World, FNpcId Id, FLocationId Where, int32 Minutes)
+{
+	const bool bSomeone = World.BuriedPeople.ContainsByPredicate([Where](const FSimBuried& B) { return B.Building == Where; });
+	if (!bSomeone) { ++World.DisasterStats.WrongPlace; return 0; }
+	return ClearRubble(World, Where, (int32)((int64)World.Disaster.DigLitresPerHour * Minutes / 60 * InjuryWorkPerMille(World, Id) / DisOne), Id);
+}
+
+FLocationId PickRefuge(const FSimWorld& World)
+{
+	FIntPoint Middle = World.LastDanger;
+	int64 SX = 0, SY = 0, N = 0;
+	for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { SX += L.PositionMeters.X; SY += L.PositionMeters.Y; ++N; } }
+	if (N > 0) { Middle = FIntPoint((int32)(SX / N), (int32)(SY / N)); }
+	FLocationId Best;
+	int32 BestScore = MIN_int32;
+	for (const FSimLocation& L : World.Locations)
+	{
+		if (L.Kind != ELocationKind::Workplace || !DisIsBuilding(World, L) || !IsPlaceUsable(World, L.Id)) { continue; }
+		int32 Near = 300;
+		for (const FSimCrater& C : World.Craters) { Near = FMath::Min(Near, DisMeters(DisAt(L), FIntPoint((int32)DisFloor(C.X, 100), (int32)DisFloor(C.Y, 100))) - C.RadiusCm / 100); }
+		const int32 Score = Near * 2 - DisMeters(DisAt(L), Middle);
+		if (Score > BestScore) { BestScore = Score; Best = L.Id; }
+	}
+	return Best;
+}
+
+// =====================================================================
+//  Chaque nuit
+// =====================================================================
+void DisasterVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!DisasterOn(World)) { return; }
+	const FDisasterRules& X = World.Disaster;
+	const int32 Today = DisToday(World), Minute = DisMinute(World);
+
+	// Les corps que personne n'avait vus sont trouves ; ceux de la veille sont enterres.
+	for (int32 k = 0; k < World.Bodies.Num(); ++k)
+	{
+		RevealDeath(World, World.Bodies[k].Npc);
+		World.Bodies[k].CoveredMinute = FMath::Min(World.Bodies[k].CoveredMinute, Minute);
+	}
+	World.Bodies.RemoveAll([Minute](const FSimBody& B) { return Minute - B.Minute > 24 * 60; });
+	// Les disparus : l'espoir, puis le deuil sans corps.
+	for (int32 k = World.BuriedPeople.Num() - 1; k >= 0; --k)
+	{
+		const FSimBuried B = World.BuriedPeople[k];
+		if (Minute - B.SinceMinute < X.MissingDays * 24 * 60) { continue; }
+		World.BuriedPeople.RemoveAt(k);
+		++World.DisasterStats.Missing;
+		RevealDeath(World, B.Npc);
+	}
+	// Ce qui est repare. En phase 12D, de vrais ouvriers et de vraies pierres remplacent cette attente.
+	for (FSimBuildState& B : World.BuildStates)
+	{
+		if (B.ReadyDay == 0 || Today < B.ReadyDay) { continue; }
+		B.Missing = 0; B.State = 0; B.ReadyDay = 0;
+		B.Repaired = World.LastCrater;
+	}
+
+	// Plus de blesses que de soins : le guerisseur choisit, et ce choix se voit.
+	const bool bBlasted = World.Injuries.ContainsByPredicate([](const FSimInjury& I) { return I.Weapon == (uint8)EFightWeapon::Blast || I.Weapon == (uint8)EFightWeapon::Rubble; });
+	if (bBlasted)
+	{
+		static const FName HealerJob(TEXT("Healer"));
+		TArray<FNpcId> Healers;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
+			if (Job && Job->CatalogJob == HealerJob && DisCanMove(World, R)) { Healers.Add(R.Identity.Id); }
+		}
+		struct FCase { int32 At; int32 Note; };
+		TArray<FCase> Cases;
+		for (int32 k = 0; k < World.Injuries.Num(); ++k)
+		{
+			const FSimInjury& I = World.Injuries[k];
+			const FNpcRecord* R = World.FindNpc(I.Npc);
+			if (!R || I.Severity < (uint8)EWoundSeverity::Strong || I.Care >= World.Conflict.Injury.CareSessions || (I.Weapon != (uint8)EFightWeapon::Blast && I.Weapon != (uint8)EFightWeapon::Rubble)) { continue; }
+			const int32 Bond = Healers.Num() > 0 ? GetOpinion(World, Healers[0], I.Npc, World.Now) : 0;
+			Cases.Add({ k, I.Severity * 300 + Bond * 2 + (int32)RankOf(World, *R) * 80 });
+		}
+		Cases.StableSort([](const FCase& A, const FCase& B) { return A.Note > B.Note; });
+		const int32 Room = Healers.Num() * X.HealerPatients;
+		for (int32 k = 0; k < Cases.Num(); ++k)
+		{
+			FSimInjury& I = World.Injuries[Cases[k].At];
+			if (k < Room) { I.Care = (uint8)(I.Care + 1); ++World.InjuryStats.CareGiven; continue; }
+			++World.DisasterStats.Untreated;
+			const FNpcId Patient = I.Npc;
+			if (Healers.Num() > 0 && I.Severity == (uint8)EWoundSeverity::Grave) { WitnessHome(World, World.FindNpc(Patient)->State.Home, EFactType::RefusedHelp, Healers[0], Patient.Value); }
+		}
+	}
+
+	// Une fausse alerte : seulement chez des gens qui ont connu un vrai danger dans l'annee.
+	if (World.Craters.Num() > 0 && Minute - World.Craters.Last().Minute < 365 * 24 * 60 && World.FalseAlarmAt == 0
+		&& World.Weather.IsValid() && World.Weather->DayAt(Today).RainMm >= 15 && DisDraw(World, 13, (uint64)Today, 0) < X.FalsePerMille)
+	{
+		FNpcId Crier;
+		if (DisDraw(World, 14, (uint64)Today, 0) < 500)            // une fois sur deux, c'est quelqu'un qui crie
+		{
+			TArray<FNpcId> Fearful;
+			for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16 && EmotionLevel(World, R, EEmotion::Fear) >= 150) { Fearful.Add(R.Identity.Id); } }
+			if (Fearful.Num() > 0) { Crier = Fearful[DisDraw(World, 15, (uint64)Today, 0, Fearful.Num() - 1)]; }
+		}
+		World.FalseAlarmBy = Crier;
+		World.FalseAlarmAt = (FSimTime)Today * SimTime::Day + (9 + DisDraw(World, 16, (uint64)Today, 0, 6)) * SimTime::Hour + 7;   // 7 s : jamais la seconde d'une foule
+		ScheduleEvent(World, World.FalseAlarmAt, ESimEventType::Rescue, FNpcId());
+	}
+	const int32 Oldest = Minute - X.KeepReactionDays * 24 * 60;
+	if (World.Refuge.Place.IsValid() && !IsPlaceUsable(World, World.Refuge.Place)) { World.Refuge = FSimRefuge(); }   // il a ete touche : l'assemblee en reparlera
+	World.Reactions.RemoveAll([Oldest](const FSimReaction& Q) { return Q.Minute < Oldest; });
+}
+
+// =====================================================================
+//  Dire, verifier, garder
+// =====================================================================
+const TCHAR* ReactionName(EReaction Reaction)
+{
+	static const TCHAR* Names[] = { TEXT("rien"), TEXT("fuir"), TEXT("se cacher"), TEXT("chercher les siens"), TEXT("aider un blesse"), TEXT("supplier"), TEXT("se battre"), TEXT("rester fige") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EReaction::Count, "un nom par reaction");
+	return (int32)Reaction < (int32)EReaction::Count ? Names[(int32)Reaction] : TEXT("?");
+}
+
+const TCHAR* BuildStateName(EBuildState State)
+{
+	static const TCHAR* Names[] = { TEXT("intact"), TEXT("abime"), TEXT("dangereux"), TEXT("inhabitable"), TEXT("detruit") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EBuildState::Count, "un nom par etat");
+	return (int32)State < (int32)EBuildState::Count ? Names[(int32)State] : TEXT("?");
+}
+
+FString FormatDisasterSheet(const FSimWorld& World, FNpcId Npc)
+{
+	FString Text;
+	if (const FSimBuried* B = FindBuried(World, Npc)) { Text += FString::Printf(TEXT("Sous les gravats depuis %d h, a %d cm.\n"), (DisMinute(World) - B->SinceMinute) / 60, (int32)B->DepthCm); }
+	if (const FSimReaction* Q = FindReaction(World, Npc))
+	{
+		static const TCHAR* Terms[] = { TEXT("peur"), TEXT("issue"), TEXT("abri"), TEXT("lien"), TEXT("danger suppose"), TEXT("courage"), TEXT("bonte"), TEXT("premiere fois"), TEXT("ecole"), TEXT("hasard") };
+		static_assert(UE_ARRAY_COUNT(Terms) == (int32)EReactTerm::Count, "un nom par terme");
+		Text += FString::Printf(TEXT("Au danger, il y a %d jours%s : %s"), (DisMinute(World) - Q->Minute) / (24 * 60), Q->bFalse ? TEXT(" (une fausse alerte)") : TEXT(""), ReactionName((EReaction)Q->Choice));
+		for (int32 k = 0; k < (int32)EReactTerm::Count; ++k) { if (Q->Terms[k] != 0) { Text += FString::Printf(TEXT(" ; %s %d"), Terms[k], (int32)Q->Terms[k]); } }
+		Text += TEXT("\n  sinon :");
+		for (int32 k = 1; k < (int32)EReaction::Count; ++k) { if (k != Q->Choice && Q->Score[k] > 0) { Text += FString::Printf(TEXT(" %s %d ;"), ReactionName((EReaction)k), (int32)Q->Score[k]); } }
+		Text += TEXT("\n");
+	}
+	const FNpcRecord* R = World.FindNpc(Npc);
+	const FSimBuildState* B = R ? FindBuildState(World, R->State.Home) : nullptr;
+	if (B && B->State != 0) { Text += FString::Printf(TEXT("Sa maison : %s, il en manque %d pour mille.\n"), BuildStateName((EBuildState)B->State), (int32)B->Missing); }
+	return Text;
+}
+
+FString DescribeDisasters(const FSimWorld& World)
+{
+	const FDisasterStats& S = World.DisasterStats;
+	FString Text = FString::Printf(TEXT("Dangers : %d attaques, %d morts, %d ensevelis, %d sortis vivants, %d morts dessous, %d jamais retrouves, %d encore dessous."),
+		S.Attacks, S.Dead, S.Buried, S.Freed, S.DiedUnder, S.Missing, World.BuriedPeople.Num());
+	Text += TEXT("\n  Reactions :");
+	for (int32 k = 1; k < (int32)EReaction::Count; ++k) { Text += FString::Printf(TEXT(" %s %d ;"), ReactionName((EReaction)k), S.Reactions[k]); }
+	Text += FString::Printf(TEXT("\n  Gagnes par la foule : %d ; calmes par une voix : %d ; fausses alertes : %d (%d ont couru) ; auteur reconnu %d fois, un autre accuse %d fois ; fouilles au mauvais endroit : %d ; soins refuses faute de bras : %d."),
+		S.Contagion, S.Calmed, S.FalseAlarms, S.FalseFled, S.Recognised, S.Wrong, S.WrongPlace, S.Untreated);
+	int32 States[(int32)EBuildState::Count] = {};
+	for (const FSimBuildState& B : World.BuildStates) { ++States[B.State]; }
+	Text += FString::Printf(TEXT("\n  Trous : %d. Batiments : %d abimes, %d dangereux, %d inhabitables, %d detruits."), World.Craters.Num(), States[1], States[2], States[3], States[4]);
+	for (const FString* Story : { &S.Parent, &S.False, &S.Freeing }) { if (!Story->IsEmpty()) { Text += TEXT("\n  ") + *Story; } }
+	return Text;
+}
+
+bool ValidateDisasters(const FSimWorld& World, FString& OutError)
+{
+	for (int32 k = 0; k < World.Craters.Num(); ++k)
+	{
+		if (World.Craters[k].RadiusCm <= 0 || World.Craters[k].Id > World.LastCrater || (k > 0 && World.Craters[k - 1].Id >= World.Craters[k].Id)) { OutError = TEXT("trou incoherent"); return false; }
+	}
+	for (int32 k = 0; k < World.BuildStates.Num(); ++k)
+	{
+		const FSimBuildState& B = World.BuildStates[k];
+		if (!FindLocation(World, B.Place) || B.Missing > 1000 || B.State >= (uint8)EBuildState::Count || (k > 0 && World.BuildStates[k - 1].Place.Value >= B.Place.Value)) { OutError = TEXT("etat de batiment incoherent"); return false; }
+	}
+	for (int32 k = 0; k < World.BuriedPeople.Num(); ++k)
+	{
+		const FSimBuried& B = World.BuriedPeople[k];
+		const FNpcRecord* R = World.FindNpc(B.Npc);
+		if (!R || !FindLocation(World, B.Building) || (k > 0 && World.BuriedPeople[k - 1].Npc.Value >= B.Npc.Value)) { OutError = TEXT("enseveli incoherent"); return false; }
+		if (R->State.bAlive == (B.bDead != 0)) { OutError = FString::Printf(TEXT("%u : sous les gravats, %s"), B.Npc.Value, R->State.bAlive ? TEXT("note mort alors qu'il vit") : TEXT("mort sans etre note")); return false; }
+		if (R->State.bAlive && R->State.Activity.Type != ENpcActivity::Trapped) { OutError = FString::Printf(TEXT("%u est sous les gravats et fait autre chose (%d)"), B.Npc.Value, (int32)R->State.Activity.Type); return false; }
+	}
+	for (int32 k = 1; k < World.Reactions.Num(); ++k) { if (World.Reactions[k - 1].Npc.Value >= World.Reactions[k].Npc.Value) { OutError = TEXT("reactions en desordre"); return false; } }
+	return true;
+}
+
+static FArchive& operator<<(FArchive& Ar, FSimCrater& C) { return Ar << C.X << C.Y << C.Z << C.RadiusCm << C.Minute << C.Id << C.FilledCm << C.Kind << C.Flags; }
+static FArchive& operator<<(FArchive& Ar, FSimBuildState& B) { return Ar << B.Place << B.Missing << B.State << B.Flags << B.ReadyDay << B.Repaired; }
+static FArchive& operator<<(FArchive& Ar, FSimBuried& B) { return Ar << B.Npc << B.Building << B.SinceMinute << B.DeathMinute << B.NeedLitres << B.DugLitres << B.DepthCm << B.Severity << B.bDead; }
+static FArchive& operator<<(FArchive& Ar, FSimBody& B) { return Ar << B.Npc << B.X << B.Y << B.Minute << B.CoveredMinute; }
+static FArchive& operator<<(FArchive& Ar, FSimPendingReaction& P) { return Ar << P.Npc << P.X << P.Y << P.RadiusM << P.Fear << P.Author << P.bFalse << P.Voice; }
+static FArchive& operator<<(FArchive& Ar, FSimReaction& R)
+{
+	Ar << R.Npc << R.Minute << R.Where << R.For << R.Choice << R.Times << R.bFalse << R.FrozeMinute << R.DeafUntil;
+	for (int16& S : R.Score) { Ar << S; }
+	for (int16& T : R.Terms) { Ar << T; }
+	return Ar;
+}
+
+void SerializeDisasters(FArchive& Ar, FSimWorld& World)
+{
+	Ar << World.Craters << World.LastCrater << World.BuildStates << World.BuriedPeople << World.Bodies << World.Reactions << World.PendingReactions;
+	Ar << World.Refuge.Place << World.Refuge.Day << World.Refuge.bWatch;
+	Ar << World.LastDanger.X << World.LastDanger.Y << World.CrowdUntilMinute << World.CrowdAt << World.FalseAlarmBy << World.FalseAlarmAt;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp` (modifié)

Leurs noms et leurs effets.

```diff
--- avant
+++ apres
@@ -271,4 +271,6 @@
 		case EFeelingCause::Emptied:          return 40;
 		case EFeelingCause::MasterFell:       return 60;
+		case EFeelingCause::Buried:           return 60;
+		case EFeelingCause::HomeLost:         return 60;
 		case EFeelingCause::Contagion:
 			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
@@ -1879,5 +1881,5 @@
 		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
 		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation"), TEXT("le jeu"), TEXT("un metier refuse"),
-		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un"), TEXT("il manque de tout"), TEXT("un interdit brise"), TEXT("une ceremonie"), TEXT("une fete"), TEXT("vide de son energie"), TEXT("un grand maitre est tombe") };
+		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un"), TEXT("il manque de tout"), TEXT("un interdit brise"), TEXT("une ceremonie"), TEXT("une fete"), TEXT("vide de son energie"), TEXT("un grand maitre est tombe"), TEXT("est reste sous les gravats"), TEXT("sa maison n'est plus debout") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
 	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

L'appel de chaque nuit.

```diff
--- avant
+++ apres
@@ -834,4 +834,5 @@
 	LegendVillageDay(World, Date);                             // phase 11D : apres la foi : elle lit l'energie et la foi de chacun
 	FeastVillageDay(World, Date);                              // phase 11D : ce que l'on fete ce soir
+	DisasterVillageDay(World, Date);                           // phase 12A : corps, disparus, blesses, fausses alertes
 	OutlawVillageDay(World);                                   // phase 9C : haro, camps
 	ConflictVillageDay(World);                                 // phase 9 : le premier du mois, envies et griefs
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFight.cpp` (modifié)

Leurs lignes dans la table.

```diff
--- avant
+++ apres
@@ -15,4 +15,6 @@
 		{ TEXT("arc"),         330,  60 },   // [P] le premier echange seulement ; ensuite les poings
 		{ TEXT("feu"),            0,   0 },   // jamais dans un combat
+		{ TEXT("souffle"),        0,   0 },   // phase 12A, idem
+		{ TEXT("gravats"),        0,   0 },
 	};
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFire.cpp` (modifié)

`LoseHome` réutilise le chemin des maisons brûlées : un hôte, puis un retour.

```diff
--- avant
+++ apres
@@ -156,4 +156,27 @@
 bool StartFire(FSimWorld& World, FLocationId Home, bool bPeopleInside) { return ConflictOn(World) && FirBurn(World, Home, bPeopleInside, 0); }
 
+void LoseHome(FSimWorld& World, FLocationId Home, int32 UntilDay, int32 LossPerMille)
+{
+	const int32 At = FirLower(World, Home);
+	if (World.BurntHouses.IsValidIndex(At) && World.BurntHouses[At].Home == Home)
+	{
+		World.BurntHouses[At].UntilDay = FMath::Max(World.BurntHouses[At].UntilDay, UntilDay);
+		World.BurntHouses[At].LossPerMille = FMath::Max(World.BurntHouses[At].LossPerMille, LossPerMille);
+		return;
+	}
+	FSimBurntHouse H;
+	H.Home = Home;
+	H.StartMinute = (int32)(World.Now / 60);
+	H.UntilDay = UntilDay;
+	H.LossPerMille = LossPerMille;
+	World.BurntHouses.Insert(H, At);                             // d'abord : une maison par terre n'heberge personne
+	const FNpcId Head = HouseholdHead(World, Home);
+	if (!Head.IsValid()) { return; }
+	const FLocationId Host = FirHost(World, Home, Head);
+	World.BurntHouses[FirLower(World, Home)].Host = Host;
+	if (Host.IsValid()) { AddService(World, Head, HouseholdHead(World, Host), EServiceKind::Hosting, 30); }
+	AddFeeling(World, Head, EEmotion::Grief, 400, EFeelingCause::HomeLost, 0);
+}
+
 void FireVillageDay(FSimWorld& World)
 {
```

### `Source/VoxelAISimulationModule/Private/Sim/SimGather.cpp` (modifié)

`CollectDanger` : qui l'on voit dehors, où il va, d'où il part.

```diff
--- avant
+++ apres
@@ -143,5 +143,5 @@
 	const FAssemblyStats& Vote = World.AssemblyStats;
 	const bool bVoted = Vote.ShownDay == Today;
-	static_assert((int32)EGatherKind::Count == 4, "une scene par sorte de rassemblement");
+	static_assert((int32)EGatherKind::Count == 5, "une scene par sorte de rassemblement");   // le danger : CollectDanger
 	FSimGatherView Views[(int32)EGatherKind::Count];
 	const FNpcRecord* Leads[(int32)EGatherKind::Count] = {};
@@ -225,7 +225,67 @@
 }
 
+bool GatherView::CollectDanger(const FSimWorld& World, FSimGatherView& Out)
+{
+	if (!DisasterOn(World) || World.Reactions.Num() + World.BuriedPeople.Num() + World.Bodies.Num() == 0) { return false; }
+	const int32 Now = (int32)(World.Now / 60);
+	Out = FSimGatherView();
+	Out.Kind = EGatherKind::Danger;
+	Out.MiddleMeters = World.LastDanger;
+	auto Dm = [&Out](int32 Meters, int32 Middle, int32 Extra) { return (int16)FMath::Clamp((Meters - Middle) * 10 + Extra, -32000, 32000); };
+	auto Put = [&](FSimGatherPerson& P, FIntPoint To, FIntPoint From, int32 RingDm)
+	{
+		// Autour du lieu, pas les uns sur les autres : la place vient de son numero.
+		static const int32 CosK[8] = { 1000, 707, 0, -707, -1000, -707, 0, 707 };
+		const uint32 H = GthMix(P.Npc, 0xD16u);
+		const int32 k = H % 8, Reach = RingDm + (int32)(H / 8 % 14);
+		P.X = Dm(To.X, Out.MiddleMeters.X, CosK[k] * Reach / 1000);
+		P.Y = Dm(To.Y, Out.MiddleMeters.Y, CosK[(k + 6) % 8] * Reach / 1000);
+		P.FromX = Dm(From.X, Out.MiddleMeters.X, CosK[k] * Reach / 1000);
+		P.FromY = Dm(From.Y, Out.MiddleMeters.Y, CosK[(k + 6) % 8] * Reach / 1000);
+	};
+	for (const FNpcRecord& R : World.Population)
+	{
+		const FNpcActivity& A = R.State.Activity;
+		if (!IsSimulatedNpc(R) || (A.Type != ENpcActivity::React && A.Type != ENpcActivity::Flee && A.Type != ENpcActivity::Rescue)) { continue; }
+		const FSimReaction* Q = FindReaction(World, R.Identity.Id);
+		if (A.Type != ENpcActivity::Rescue && (!Q || Now - Q->Minute > 4 * 60)) { continue; }
+		++Out.Total;
+		if (Out.People.Num() >= MaxPeople) { continue; }
+		const bool bOnTheWay = World.Now < A.Arrive;
+		const EReaction Choice = Q ? (EReaction)Q->Choice : EReaction::None;
+		EGatherPose Pose = EGatherPose::Run;
+		if (A.Type == ENpcActivity::Rescue) { Pose = bOnTheWay ? EGatherPose::Run : EGatherPose::Dig; }
+		else if (Choice == EReaction::Freeze) { Pose = EGatherPose::Frozen; }
+		else if (!bOnTheWay)
+		{
+			if (A.Type == ENpcActivity::Flee || Choice == EReaction::Hide || Choice == EReaction::Flee) { continue; }   // a l'abri, dedans
+			Pose = Choice == EReaction::Help ? EGatherPose::Tend : Choice == EReaction::Beg ? EGatherPose::Beg : Choice == EReaction::Fight ? EGatherPose::Fight : EGatherPose::Call;
+		}
+		const FSimLocation* To = FindLocation(World, A.Location);
+		const FSimLocation* From = FindLocation(World, A.From);
+		if (!To) { continue; }
+		const FIntPoint ToAt(To->PositionMeters.X, To->PositionMeters.Y), FromAt = From ? FIntPoint(From->PositionMeters.X, From->PositionMeters.Y) : ToAt;
+		FSimGatherPerson P = GthBody(World, R);
+		P.Pose = (uint8)Pose;
+		Put(P, ToAt, FromAt, Pose == EGatherPose::Dig ? 45 : 65);
+		Out.People.Add(P);
+	}
+	for (const FSimBody& B : World.Bodies)
+	{
+		const FNpcRecord* R = World.FindNpc(B.Npc);
+		if (!R || Now - B.Minute > 24 * 60 || (!World.Disaster.bShowChildBodies && R->GetAgeYears(R->State.DeathTime) < 16)) { continue; }
+		++Out.Total;
+		FSimGatherPerson P = GthBody(World, *R);
+		if (R->GetAgeYears(R->State.DeathTime) < 16) { P.Cloth = P.Badge = 0; }
+		P.Pose = (uint8)(Now >= B.CoveredMinute ? EGatherPose::Covered : EGatherPose::Body);
+		Put(P, FIntPoint(B.X, B.Y), FIntPoint(B.X, B.Y), 8);
+		Out.People.Add(P);
+	}
+	return Out.People.Num() > 0;
+}
+
 const TCHAR* GatherView::PoseName(EGatherPose Pose)
 {
-	static const TCHAR* Names[] = { TEXT("ecoute"), TEXT("mene"), TEXT("prie, debout, le souffle lent"), TEXT("prie, les mains ouvertes"), TEXT("prie, la main sur la poitrine"), TEXT("leve la main"), TEXT("danse"), TEXT("mange et boit"), TEXT("concourt"), TEXT("se recueille") };
+	static const TCHAR* Names[] = { TEXT("ecoute"), TEXT("mene"), TEXT("prie, debout, le souffle lent"), TEXT("prie, les mains ouvertes"), TEXT("prie, la main sur la poitrine"), TEXT("leve la main"), TEXT("danse"), TEXT("mange et boit"), TEXT("concourt"), TEXT("se recueille"), TEXT("court"), TEXT("reste fige"), TEXT("supplie"), TEXT("se bat"), TEXT("creuse"), TEXT("soigne"), TEXT("appelle les siens"), TEXT("un corps"), TEXT("un corps sous un drap") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EGatherPose::Count, "un nom par posture");
 	return Names[(int32)Pose < (int32)EGatherPose::Count ? (int32)Pose : 0];
@@ -233,5 +293,5 @@
 const TCHAR* GatherView::KindName(EGatherKind Kind)
 {
-	static const TCHAR* Names[] = { TEXT("rien"), TEXT("ceremonie"), TEXT("assemblee"), TEXT("fete") };
+	static const TCHAR* Names[] = { TEXT("rien"), TEXT("ceremonie"), TEXT("assemblee"), TEXT("fete"), TEXT("danger") };
 	return Names[(int32)Kind < (int32)EGatherKind::Count ? (int32)Kind : 0];
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimLegend.cpp` (modifié)

Son nom.

```diff
--- avant
+++ apres
@@ -445,5 +445,5 @@
 const TCHAR* ExploitName(EExploit Kind)
 {
-	static const TCHAR* Names[] = { TEXT("n'a rien fait"), TEXT("a sauve des gens du feu"), TEXT("a vaincu une bande"), TEXT("a nourri des affames"), TEXT("a survecu, seul, a ce qui tue") };
+	static const TCHAR* Names[] = { TEXT("n'a rien fait"), TEXT("a sauve des gens du feu"), TEXT("a vaincu une bande"), TEXT("a nourri des affames"), TEXT("a survecu, seul, a ce qui tue"), TEXT("a sorti quelqu'un des gravats") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EExploit::Count, "un nom par exploit");
 	return Names[(int32)Kind < (int32)EExploit::Count ? (int32)Kind : 0];
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp` (modifié)

Son nom.

```diff
--- avant
+++ apres
@@ -380,5 +380,5 @@
 	static const TCHAR* Names[] = { TEXT("Atelier"), TEXT("Champ"), TEXT("Aider"), TEXT("Cuisiner"), TEXT("Porter"), TEXT("Dormir"),
 		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir"), TEXT("Cimetiere"), TEXT("Boire"), TEXT("Dispute"),
-		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole"), TEXT("Ceremonie"), TEXT("Assemblee"), TEXT("Fete") };
+		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole"), TEXT("Ceremonie"), TEXT("Assemblee"), TEXT("Fete"), TEXT("Secours") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EActivityOption::Count, "un nom par option");
 	return (int32)Option < (int32)EActivityOption::Count ? Names[(int32)Option] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp` (modifié)

La fiche montre la réaction choisie, les autres notes et l'état de la maison.

```diff
--- avant
+++ apres
@@ -168,4 +168,5 @@
 		return Text + FString::Printf(TEXT("  Mort : %s\n"), *SimCalendar::FormatDate(R->State.DeathTime));
 	}
+	Text += FormatDisasterSheet(World, Id);                        // phase 12A
 
 	Text += TEXT("  Caractere (-100 a +100, naissance + vie) :");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTalk.cpp` (modifié)

Leur poids et leur durée.

```diff
--- avant
+++ apres
@@ -80,4 +80,7 @@
 		{ TEXT("annonce la chute d'un grand maitre"), 0, 100, 850, 1825, ESimValue::Count, false, false, false },
 		{ TEXT("a assiste a une ceremonie"),  0,    0,  350,    60, ESimValue::Count,  false, false, false },
+		{ TEXT("a sorti des gravats"),       25,    0,  900,  3650, ESimValue::Count,  false, false, false },
+		{ TEXT("a tout detruit"),           -45,  100, 1000,  7300, ESimValue::Count,  false, false, true  },
+		{ TEXT("a crie au danger pour rien"), -6,   0,  500,   365, ESimValue::Count,  false, false, false },
 	};
 	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

Creuser passe par le même choix que manger ou dormir.

```diff
--- avant
+++ apres
@@ -311,4 +311,5 @@
 	if (World.Assembly.Day != 0) { AddAssemblyOptions(World, R, Options); }   // phase 11C
 	if (World.Feasts.Tonight.Day != 0 && !IsBedridden(World, R.Identity.Id)) { AddFeastOptions(World, R, Options); }   // phase 11D
+	if (World.BuriedPeople.Num() > 0) { AddRescueOptions(World, R, Options); }   // phase 12A
 
 	// --- Ne rien faire : le plancher ---
@@ -331,5 +332,5 @@
 				|| O.Option == EActivityOption::Cook || O.Option == EActivityOption::Carry || O.Option == EActivityOption::Trade
 				|| O.Option == EActivityOption::HireWait || O.Option == EActivityOption::Serve || O.Option == EActivityOption::School || O.Option == EActivityOption::Ceremony
-				|| O.Option == EActivityOption::Assembly || O.Option == EActivityOption::Feast;
+				|| O.Option == EActivityOption::Assembly || O.Option == EActivityOption::Feast || O.Option == EActivityOption::Rescue;
 		});
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

La version 27 de la sauvegarde, et les événements du danger.

```diff
--- avant
+++ apres
@@ -51,4 +51,5 @@
 		SimWorldLegend = 25,                                  // + l'energie, les legendes, les branches, les fetes. Jamais la vraie force
 		SimWorldSeen = 26,                                    // + ce que chaque joueur a entendu dire
+		SimWorldDisaster = 27,                                // + les trous, les batiments abimes, les ensevelis, les reactions
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -424,4 +425,5 @@
 	World.LegendRules = Config.Legend;
 	World.FeastRules = Config.Feast;
+	World.Disaster = Config.Disaster;
 	World.LegendBook = Config.Legends.IsValid() ? Config.Legends : LoadDefaultLegends();
 	if (!Config.Country.IsNone()) { World.Country = Config.Country; }
@@ -599,5 +601,7 @@
 	const FNpcRecord* R = World.FindNpc(Id);
 	if (!R || !R->State.bAlive) { return false; }                  // annulation paresseuse : une mort programmee peut arriver trop tard
+	if (bKnown && FindBuried(World, Id)) { bKnown = false; }       // phase 12A : sous les gravats, personne ne le sait
 	ApplyDeath(World, Id);
+	BuriedDied(World, Id);
 	if (bKnown) { ApplyDeathKnown(World, Id, Cause); return true; }
 	HealthOnDeath(World, Id);                                      // un mort n'est plus malade, meme si personne ne le sait
@@ -640,4 +644,5 @@
 	check(Target >= World.Now);                                    // on ne remonte jamais le temps
 	int32 Executed = 0;
+	PumpReactions(World);                                          // phase 12A : ceux qui ont eu peur choisissent a l'heure du danger
 	while (World.EventHeap.Num() > 0 && World.EventHeap[0].Time <= Target)
 	{
@@ -672,8 +677,10 @@
 		case ESimEventType::Assembly:        ExecuteAssembly(World);                    break;
 		case ESimEventType::Feast:           ExecuteFeast(World);                       break;
+		case ESimEventType::Rescue:          ExecuteRescue(World, Event.Primary);       break;
 		case ESimEventType::Brawl:           ExecuteBrawl(World, Event.Primary, Event.Secondary, FLocationId()); break;
 		default:                             checkNoEntry();                            break;
 		}
 		++Executed;
+		PumpReactions(World);
 	}
 	World.Now = Target;                                            // le temps a passe, meme sans evenement
@@ -1086,4 +1093,12 @@
 	if (Version >= SimWorldSeen) { SerializeHeard(Ar, World); }
 	else if (Ar.IsLoading()) { World.Heard.Empty(); }
+
+	// --- Version 27 : la phase 12A. Plus ancien : rien n'est abime. ---
+	if (Version >= SimWorldDisaster) { SerializeDisasters(Ar, World); }
+	else if (Ar.IsLoading())
+	{
+		World.Craters.Empty(); World.LastCrater = 0; World.BuildStates.Empty(); World.BuriedPeople.Empty(); World.Bodies.Empty(); World.Reactions.Empty(); World.PendingReactions.Empty();
+		World.Refuge = FSimRefuge(); World.LastDanger = FIntPoint::ZeroValue; World.CrowdUntilMinute = 0; World.CrowdAt = 0; World.FalseAlarmBy = FNpcId(); World.FalseAlarmAt = 0;
+	}
 
 	if (Ar.IsLoading() && !Ar.IsError())
@@ -1194,4 +1209,7 @@
 			Text += FString::Printf(TEXT("An %lld, jour %lld : %u est mis a mort par la justice\n"), Year, Day, E.A.Value);
 			break;
+		case EChronicleType::Disaster:
+			Text += FString::Printf(TEXT("An %lld, jour %lld : %u meurt dans une destruction\n"), Year, Day, E.A.Value);
+			break;
 		case EChronicleType::Killing:
 			Text += FString::Printf(TEXT("An %lld, jour %lld : %u est retrouve mort, tue\n"), Year, Day, E.A.Value);
```

### `Source/VoxelAISimulationModule/Private/Test/SimDisasterTest.cpp` (nouveau fichier)

Les dix-sept essais de cette partie.

```diff
--- avant
+++ apres
@@ -0,0 +1,572 @@
+#include "Misc/AutomationTest.h"
+#include "Sim/SimCalendar.h"
+#include "Async/ParallelFor.h"
+#include "HAL/PlatformTime.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimCrimeTruth.h"
+#include "Sim/SimTown.h"
+#include "Sim/SimGather.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 12A : le danger. Noms prefixes "DisTest".
+namespace
+{
+	void DisTestWorld(FSimWorld& World, uint64 Seed, int32 Households, bool bOn = true)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
+		Config.Realm.bCourts = false;                              // ces essais parlent du village
+		Config.Disaster.bEnabled = bOn;
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+	void DisTestDays(FSimWorld& World, int32 Days) { AdvanceSimTo(World, World.Now + (FSimTime)Days * SimTime::Day); }
+	void DisTestHour(FSimWorld& World, int32 Hour) { AdvanceSimTo(World, NextTimeOfDay(World.Now, Hour * SimTime::Hour)); }
+	void DisTestSave(const FSimWorld& World, TArray<uint8>& Out) { Out.Reset(); FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); }
+	bool DisTestOk(FAutomationTestBase& T, const FSimWorld& World, const TCHAR* When)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		return T.TestTrue(FString::Printf(TEXT("%s : monde coherent %s"), When, *Error), bOk);
+	}
+	FIntVector DisTestMiddle(const FSimWorld& World)
+	{
+		int64 X = 0, Y = 0, Z = 0, N = 0;
+		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { X += L.PositionMeters.X; Y += L.PositionMeters.Y; Z += L.PositionMeters.Z; ++N; } }
+		return FIntVector((int32)(X / N), (int32)(Y / N), (int32)(Z / N));
+	}
+	FSimAttack DisTestAttack(FIntVector Meters, int32 RadiusM, FNpcId Author = FNpcId(), int32 Energy = 0)
+	{
+		FSimAttack A;
+		A.CenterCm = FInt64Vector((int64)Meters.X * 100, (int64)Meters.Y * 100, (int64)Meters.Z * 100 + 100);
+		A.RadiusCm = RadiusM * 100;
+		A.Author = Author;
+		A.Energy = Energy;
+		return A;
+	}
+	int32 DisTestAlive(const FSimWorld& World) { int32 N = 0; for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; } return N; }
+}
+
+#define DIS_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Disaster." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+
+DIS_TEST(FDisTestTable, "AttackTable")
+bool FDisTestTable::RunTest(const FString&)
+{
+	const FDisasterRules X;
+	TestEqual(TEXT("au centre : mort"), AttackRow(X, 0, 1000), 0);
+	TestEqual(TEXT("au bord : mort"), AttackRow(X, 1000, 1000), 0);
+	TestEqual(TEXT("1,5 rayon : grave"), AttackRow(X, 1500, 1000), 1);
+	TestEqual(TEXT("3 rayons : legere ou forte"), AttackRow(X, 3000, 1000), 2);
+	TestEqual(TEXT("au-dela : rien"), AttackRow(X, 3001, 1000), 3);
+	TestEqual(TEXT("un trou de 5 km ne deborde pas"), AttackRow(X, 499999, 500000), 0);
+	// La survie sous les gravats, sur tous les tirages possibles : exactement la courbe du document.
+	int32 At[4] = {};
+	const int32 Hours[4] = { 6, 24, 48, 72 }, Wanted[4] = { 7000, 4500, 2000, 500 };
+	for (int32 d = 0; d < 10000; ++d) { for (int32 k = 0; k < 4; ++k) { At[k] += BuriedMinutes(d, false) >= Hours[k] * 60 ? 1 : 0; } }
+	for (int32 k = 0; k < 4; ++k) { TestTrue(FString::Printf(TEXT("a %d h : %d pour dix mille, attendu %d"), Hours[k], At[k], Wanted[k]), FMath::Abs(At[k] - Wanted[k]) <= 20); }
+	TestTrue(TEXT("un blesse grave tient moins longtemps"), BuriedMinutes(5000, true) < BuriedMinutes(5000, false));
+	return true;
+}
+
+DIS_TEST(FDisTestOff, "OffIsPhase11")
+bool FDisTestOff::RunTest(const FString&)
+{
+	// 1) Sans danger, allumee ou coupee : le meme monde, a l'octet pres. 2) Coupee, une attaque n'est qu'un trou dans la terre.
+	FSimWorld On, Off, Crater;
+	DisTestWorld(On, 7001, 60, true);
+	DisTestWorld(Off, 7001, 60, false);
+	DisTestWorld(Crater, 7001, 60, false);
+	for (FSimWorld* W : { &On, &Off, &Crater }) { DisTestDays(*W, 60); }
+	TArray<uint8> A, B, C;
+	DisTestSave(On, A); DisTestSave(Off, B);
+	TestTrue(TEXT("sans danger, rien ne change"), A == B);
+	const FSimAttack Hit = DisTestAttack(DisTestMiddle(Off), 12);
+	const FAttackResult R = ApplyAttack(Off, Hit);
+	ApplyCrater(Crater, Hit.CenterCm, Hit.RadiusCm);
+	TestEqual(TEXT("coupee : personne n'est touche"), R.Dead + R.Buried + R.Buildings, 0);
+	DisTestDays(Off, 40); DisTestDays(Crater, 40);
+	DisTestSave(Off, B); DisTestSave(Crater, C);
+	TestTrue(TEXT("coupee : le meme trou qu'en phase 11"), B == C);
+	return true;
+}
+
+DIS_TEST(FDisTestWho, "WhoIsHit")
+bool FDisTestWho::RunTest(const FString&)
+{
+	// L'ordre de grandeur du document : 10 m tue une personne, 30 m une dizaine, 100 m une centaine.
+	// Le centre du village est plus serre que la moyenne : on tire aussi au hasard dans les 24 ha.
+	for (const int32 Radius : { 10, 30, 100 })
+	{
+		int32 AnyDead = 0;
+		int32 Dead = 0, Hurt = 0, Buried = 0, People = 0, Homes = 0;
+		for (uint64 Seed = 1; Seed <= 3; ++Seed)
+		{
+			FSimWorld World;
+			DisTestWorld(World, 7100 + Seed, 143);
+			DisTestDays(World, 10);
+			DisTestHour(World, 11);
+			People += DisTestAlive(World);
+			const FAttackResult R = ApplyAttack(World, DisTestAttack(DisTestMiddle(World), Radius));
+			Dead += R.Dead; Hurt += R.Grave + R.Strong + R.Light; Buried += R.Buried; Homes += R.Homes;
+			PumpReactions(World);
+			DisTestOk(*this, World, TEXT("apres"));
+			for (int32 k = 0; k < 4; ++k)
+			{
+				FSimWorld Any;
+				DisTestWorld(Any, 7100 + Seed, 143);
+				DisTestDays(Any, 10);
+				DisTestHour(Any, 11);
+				FSimRandom Rng(SimSeed::Combine(7100 + Seed, (uint64)k));
+				const FIntVector M = DisTestMiddle(Any);
+				const int32 X = M.X + (int32)Rng.RangeInt(-245, 245), Y = M.Y + (int32)Rng.RangeInt(-245, 245);
+				const FSimLandCell* C = Any.Land.IsValid() ? Any.Land->Find(SimLand::CellOfMeters(X, Y)) : nullptr;
+				AnyDead += ApplyAttack(Any, DisTestAttack(FIntVector(X, Y, C ? C->AltitudeM : M.Z), Radius)).Dead;
+			}
+		}
+		AddInfo(FString::Printf(TEXT("%d m, tire au hasard dans 24 ha : %.1f morts en moyenne"), Radius, AnyDead / 12.0));
+		AddInfo(FString::Printf(TEXT("%d m : par village de %d personnes, %d morts, %d blesses, %d ensevelis, %d foyers sans toit"), Radius, People / 3, Dead / 3, Hurt / 3, Buried / 3, Homes / 3));
+		if (Radius == 100) { TestTrue(TEXT("100 m : des dizaines de morts"), Dead / 3 >= 30); }
+	}
+	return true;
+}
+
+DIS_TEST(FDisTestChild, "ChildBodyHasNoWound")
+bool FDisTestChild::RunTest(const FString&)
+{
+	FSimWorld World;
+	DisTestWorld(World, 7201, 143);
+	DisTestDays(World, 5);
+	DisTestHour(World, 22);
+	const FIntVector M = DisTestMiddle(World);
+	FNpcId Author;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 30) { Author = R.Identity.Id; break; } }
+	for (int32 k = 0; k < 6; ++k) { ApplyAttack(World, DisTestAttack(FIntVector(M.X + (k % 3 - 1) * 60, M.Y + (k / 3) * 60, M.Z), 25, Author, 3000)); }
+	int32 Children = 0;
+	for (const FSimBody& B : World.Bodies)
+	{
+		const FNpcRecord* R = World.FindNpc(B.Npc);
+		TestFalse(TEXT("un corps n'a aucune blessure"), World.Injuries.ContainsByPredicate([&B](const FSimInjury& I) { return I.Npc == B.Npc; }));
+		if (R->GetAgeYears(R->State.DeathTime) < 16)
+		{
+			++Children;
+			TestTrue(TEXT("il est couvert dans la journee"), B.CoveredMinute - B.Minute <= 24 * 60);
+		}
+	}
+	TestTrue(TEXT("l'essai a bien vu ce cas"), Children > 0);
+	// Personne ne VISE un enfant : la porte des violences dit toujours non, et personne n'en accuse un.
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R)) { continue; }
+		if (R.GetAgeYears(World.Now) < 16) { for (int32 v = 0; v < (int32)EViolenceKind::Count; ++v) { TestFalse(TEXT("un enfant n'est jamais vise"), IsAllowedTarget(World, Author, R.Identity.Id, (EViolenceKind)v)); } }
+		for (const FSimFact& F : FactsOf(World, R.Identity.Id)) { if (F.Type == EFactType::Razed) { TestTrue(TEXT("un enfant n'est jamais accuse"), World.FindNpc(F.Subject)->GetAgeYears(World.Now) >= 16); } }
+	}
+	PumpReactions(World);
+	for (const FSimReaction& Q : World.Reactions)
+	{
+		if (Q.Choice != (uint8)EReaction::Fight) { continue; }
+		TestTrue(TEXT("seul un adulte se bat"), World.FindNpc(Q.Npc)->GetAgeYears(World.Now) >= 18);
+	}
+	return DisTestOk(*this, World, TEXT("apres"));
+}
+
+DIS_TEST(FDisTestLost, "NothingLost")
+bool FDisTestLost::RunTest(const FString&)
+{
+	// Cent attaques en cent jours. Biens, argent et gens : tout se compte, a l'unite pres (CheckSimInvariants tient les registres).
+	FSimWorld World;
+	DisTestWorld(World, 7301, 143);
+	DisTestDays(World, 5);
+	const FIntVector M = DisTestMiddle(World);
+	for (int32 k = 0; k < 100; ++k)
+	{
+		FSimRandom Rng(SimSeed::Combine(7301, (uint64)k));
+		AdvanceSimTo(World, World.Now + SimTime::Day + Rng.RangeInt(-6, 6) * SimTime::Hour);
+		ApplyAttack(World, DisTestAttack(FIntVector(M.X + (int32)Rng.RangeInt(-150, 150), M.Y + (int32)Rng.RangeInt(-150, 150), M.Z), (int32)Rng.RangeInt(2, 14)));
+		if (!DisTestOk(*this, World, *FString::Printf(TEXT("attaque %d"), k + 1))) { return false; }
+	}
+	DisTestDays(World, 60);
+	TestEqual(TEXT("plus personne n'attend de choisir"), World.PendingReactions.Num(), 0);
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R)) { TestTrue(TEXT("chacun fait quelque chose"), R.State.Activity.Type != ENpcActivity::None); } }
+	AddInfo(DescribeDisasters(World));
+	return DisTestOk(*this, World, TEXT("deux mois apres"));
+}
+
+DIS_TEST(FDisTestBatch, "BatchesSameResult")
+bool FDisTestBatch::RunTest(const FString&)
+{
+	// Etaler les choix sur dix images ne change rien.
+	TArray<uint8> Saved[2];
+	for (int32 Way = 0; Way < 2; ++Way)
+	{
+		FSimWorld World;
+		DisTestWorld(World, 7401, 143);
+		DisTestDays(World, 5);
+		DisTestHour(World, 10);
+		ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 60));
+		const int32 Num = World.PendingReactions.Num();
+		if (Way == 1) { TestTrue(FString::Printf(TEXT("plus de 200 personnes (%d)"), Num), Num > 200); int32 Images = 0; while (PumpReactions(World, FMath::DivideAndRoundUp(Num, 10)) > 0) { ++Images; } TestTrue(FString::Printf(TEXT("dix images au plus, plus une par vague (%d)"), Images), Images < 12); }
+		DisTestDays(World, 10);
+		DisTestSave(World, Saved[Way]);
+	}
+	TestTrue(TEXT("le meme monde, a l'octet pres"), Saved[0] == Saved[1]);
+	return true;
+}
+
+DIS_TEST(FDisTestSave, "SaveLoadInRescue")
+bool FDisTestSave::RunTest(const FString&)
+{
+	FSimWorld World;
+	DisTestWorld(World, 7501, 143);
+	DisTestDays(World, 5);
+	DisTestHour(World, 21);
+	const FIntVector M = DisTestMiddle(World);
+	for (int32 k = 0; k < 8; ++k) { ApplyAttack(World, DisTestAttack(FIntVector(M.X + (k % 4 - 2) * 40, M.Y + (k / 4 * 2 - 1) * 40, M.Z), 9)); }
+	TestTrue(TEXT("des gens attendent sous les gravats"), World.BuriedPeople.Num() > 0);
+	int32 Digging = 0;
+	for (int32 h = 0; h < 12 && Digging == 0; ++h)
+	{
+		AdvanceSimTo(World, World.Now + SimTime::Hour);
+		for (const FNpcRecord& R : World.Population) { Digging += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Rescue ? 1 : 0; }
+	}
+	TestTrue(TEXT("on creuse"), Digging > 0);
+	TArray<uint8> Mid, EndA, EndB;
+	DisTestSave(World, Mid);
+	FSimWorld Back;
+	DisTestWorld(Back, 7501, 143);                                // les reglages viennent du monde neuf, l'etat de la sauvegarde
+	{ FMemoryReader R(Mid, true); if (!TestTrue(TEXT("charger"), SerializeSimWorld(R, Back))) { return false; } }
+	DisTestSave(Back, EndB);
+	TestTrue(TEXT("relu, c'est le meme"), Mid == EndB);
+	DisTestDays(World, 40); DisTestDays(Back, 40);
+	DisTestSave(World, EndA); DisTestSave(Back, EndB);
+	TestTrue(TEXT("quarante jours plus tard aussi"), EndA == EndB);
+	TestEqual(TEXT("plus personne dessous apres trente jours"), World.BuriedPeople.Num(), 0);
+	AddInfo(DescribeDisasters(World));
+	return DisTestOk(*this, World, TEXT("apres"));
+}
+
+DIS_TEST(FDisTestOrder, "CraterOrderFree")
+bool FDisTestOrder::RunTest(const FString&)
+{
+	// Le meme lot de trous, dans deux ordres : les memes batiments debout.
+	TArray<int32> Missing[2];
+	for (int32 Way = 0; Way < 2; ++Way)
+	{
+		FSimWorld World;
+		DisTestWorld(World, 7601, 60);
+		const FIntVector M = DisTestMiddle(World);
+		for (int32 k = 0; k < 40; ++k)
+		{
+			const int32 i = Way == 0 ? k : 39 - k;
+			FSimRandom Rng(SimSeed::Combine(7601, (uint64)i));
+			const int32 X = M.X + (int32)Rng.RangeInt(-90, 90), Y = M.Y + (int32)Rng.RangeInt(-90, 90);
+			ApplyAttack(World, DisTestAttack(FIntVector(X, Y, M.Z), (int32)Rng.RangeInt(2, 12)));
+		}
+		for (const FSimLocation& L : World.Locations) { const FSimBuildState* B = FindBuildState(World, L.Id); Missing[Way].Add(B ? B->Missing : 0); }
+	}
+	TestTrue(TEXT("les memes ruines"), Missing[0] == Missing[1]);
+	TestTrue(TEXT("il y en a"), Missing[0].ContainsByPredicate([](int32 V) { return V > 300; }));
+	return true;
+}
+
+DIS_TEST(FDisTestReact, "PeopleHelpMoreThanTheyFreeze")
+bool FDisTestReact::RunTest(const FString&)
+{
+	// L'entraide domine : ceux qui vont vers les leurs, vers un blesse ou vers les gravats, contre ceux qui restent figes.
+	int32 Sum[(int32)EReaction::Count] = {}, Diggers = 0, Freed = 0, Under = 0;
+	FString Story;
+	for (uint64 Seed = 1; Seed <= 4; ++Seed)
+	{
+		FSimWorld World;
+		DisTestWorld(World, 7700 + Seed, 143);
+		DisTestDays(World, 5);
+		DisTestHour(World, Seed % 2 ? 11 : 20);
+		ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 22));
+		PumpReactions(World);
+		TSet<uint32> Dug;
+		for (int32 h = 0; h < 72; ++h)
+		{
+			AdvanceSimTo(World, World.Now + SimTime::Hour);
+			TMap<uint32, int32> PerPlace;
+			for (const FNpcRecord& R : World.Population)
+			{
+				if (!IsSimulatedNpc(R) || R.State.Activity.Type != ENpcActivity::Rescue) { continue; }
+				Dug.Add(R.Identity.Id.Value);
+				TestTrue(TEXT("personne de moins de 16 ans ne creuse"), R.GetAgeYears(World.Now) >= 16);
+				TestTrue(TEXT("six personnes au plus par tas"), ++PerPlace.FindOrAdd(R.State.Activity.Location.Value) <= World.Disaster.MaxDiggers);
+			}
+		}
+		for (int32 k = 0; k < (int32)EReaction::Count; ++k) { Sum[k] += World.DisasterStats.Reactions[k]; }
+		Diggers += Dug.Num(); Freed += World.DisasterStats.Freed; Under += World.DisasterStats.Buried;
+		if (Story.IsEmpty()) { Story = World.DisasterStats.Parent; }
+		AddInfo(DescribeDisasters(World));
+	}
+	const int32 Kind = Sum[(int32)EReaction::SeekKin] + Sum[(int32)EReaction::Help] + Diggers;
+	AddInfo(FString::Printf(TEXT("fuir %d, se cacher %d, chercher les siens %d, aider %d, supplier %d, se battre %d, fige %d ; %d personnes creusent ; %d ensevelis, %d sortis vivants"),
+		Sum[1], Sum[2], Sum[3], Sum[4], Sum[5], Sum[6], Sum[7], Diggers, Under, Freed));
+	TestTrue(TEXT("l'entraide domine la stupeur"), Kind > Sum[(int32)EReaction::Freeze]);
+	TestTrue(TEXT("un parent court vers le danger"), !Story.IsEmpty());
+	TestTrue(TEXT("des gens sont sauves"), Freed > 0);
+	return true;
+}
+
+DIS_TEST(FDisTestFalse, "FalseAlarmCostsTrust")
+bool FDisTestFalse::RunTest(const FString&)
+{
+	FSimWorld World;
+	DisTestWorld(World, 7801, 143);
+	DisTestDays(World, 5);
+	DisTestHour(World, 18);
+	FNpcId Crier;
+	FIntPoint At;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20 && R.State.Activity.Type != ENpcActivity::Sleep) { Crier = R.Identity.Id; At = NpcPositionMeters(World, R, World.Now); break; } }
+	const int32 First = FalseAlarm(World, Crier, At);
+	TestTrue(FString::Printf(TEXT("on le croit (%d)"), First), First > 0);
+	DisTestDays(World, 3);
+	DisTestHour(World, 18);
+	const int32 Again = FalseAlarm(World, Crier, At);
+	TestTrue(FString::Printf(TEXT("la deuxieme fois, beaucoup moins (%d puis %d)"), First, Again), Again * 2 < First);
+	AddInfo(World.DisasterStats.False);
+	return DisTestOk(*this, World, TEXT("apres"));
+}
+
+DIS_TEST(FDisTestSeen, "MaskFallsToTheAura")
+bool FDisTestSeen::RunTest(const FString&)
+{
+	auto Seen = [this](int32 Hour, uint8 Flags, int32 Energy)
+	{
+		FSimWorld World;
+		DisTestWorld(World, 7901, 143);
+		DisTestDays(World, 5);
+		DisTestHour(World, Hour);
+		const FIntVector M = DisTestMiddle(World);
+		FNpcId Author;
+		int64 Best = MAX_int64;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FIntPoint P = NpcPositionMeters(World, R, World.Now);
+			const int64 D = FMath::Square<int64>(P.X - M.X - 40) + FMath::Square<int64>(P.Y - M.Y);
+			if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20 && D < Best) { Best = D; Author = R.Identity.Id; }
+		}
+		FSimAttack A = DisTestAttack(M, 8, Author, Energy);
+		A.Flags = Flags;
+		ApplyAttack(World, A);
+		TestTrue(TEXT("la verite est au registre, ou il n'y a rien a dire"), FCrimeTruth::Rows(World).Num() > 0 || World.DisasterStats.Dead == 0);
+		return World.DisasterStats.Recognised;
+	};
+	const int32 Day = Seen(11, 0, 0), Masked = Seen(11, AttackFlag::Masked, 0), Aura = Seen(11, AttackFlag::Masked, 5000), Night = Seen(23, AttackFlag::Masked, 0);
+	AddInfo(FString::Printf(TEXT("reconnu par : %d de jour, %d masque, %d masque mais immense, %d masque la nuit"), Day, Masked, Aura, Night));
+	TestTrue(TEXT("de jour, on le reconnait"), Day > 0);
+	TestTrue(TEXT("un masque aide"), Masked < Day);
+	TestTrue(TEXT("une grande energie trahit le masque"), Aura > Masked);
+	TestTrue(TEXT("la nuit cache"), Night <= Masked);
+	return true;
+}
+
+DIS_TEST(FDisTestRefuge, "VillageLearns")
+bool FDisTestRefuge::RunTest(const FString&)
+{
+	// Apres une premiere attaque, l'assemblee finit par choisir un refuge ; il est debout et loin du trou.
+	int32 Chosen = 0;
+	for (uint64 Seed = 1; Seed <= 3; ++Seed)
+	{
+		FSimWorld World;
+		DisTestWorld(World, 8000 + Seed, 143);
+		DisTestDays(World, 5);
+		DisTestHour(World, 12);
+		ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 15));
+		for (int32 m = 0; m < 14 && !World.Refuge.Place.IsValid(); ++m) { DisTestDays(World, 30); }
+		if (World.Refuge.Place.IsValid()) { ++Chosen; TestTrue(TEXT("il est debout"), IsPlaceUsable(World, World.Refuge.Place)); AddInfo(World.AssemblyStats.Vote); }
+		DisTestOk(*this, World, TEXT("apres"));
+	}
+	TestTrue(FString::Printf(TEXT("un village au moins sur trois a choisi (%d)"), Chosen), Chosen > 0);
+	return true;
+}
+
+DIS_TEST(FDisTestScene, "WhatOneSees")
+bool FDisTestScene::RunTest(const FString&)
+{
+	// La vue ne change rien au monde, ne montre personne deux fois, et un corps d'enfant se cache si le serveur le veut.
+	FSimWorld World;
+	DisTestWorld(World, 8301, 143);
+	DisTestDays(World, 5);
+	DisTestHour(World, 21);
+	FSimGatherView V;
+	TestFalse(TEXT("rien a voir avant"), GatherView::CollectDanger(World, V));
+	ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 24));
+	PumpReactions(World);
+	int32 Poses[(int32)EGatherPose::Count] = {}, Bodies = 0, All = 0;
+	for (int32 m = 0; m < 180; ++m)
+	{
+		AdvanceSimTo(World, World.Now + 60);
+		TArray<uint8> A, B;
+		if (m % 60 == 0) { DisTestSave(World, A); }
+		if (!GatherView::CollectDanger(World, V)) { continue; }
+		if (m % 60 == 0) { DisTestSave(World, B); TestTrue(TEXT("lecture seule"), A == B); }
+		TSet<uint32> Seen;
+		for (const FSimGatherPerson& P : V.People) { bool bTwice = false; Seen.Add(P.Npc, &bTwice); TestFalse(TEXT("chacun une fois"), bTwice); ++Poses[P.Pose]; }
+		if (m == 60)
+		{
+			for (const FSimGatherPerson& P : V.People) { All += P.Pose == (uint8)EGatherPose::Body || P.Pose == (uint8)EGatherPose::Covered ? 1 : 0; }
+			World.Disaster.bShowChildBodies = false;
+			FSimGatherView Hidden;
+			GatherView::CollectDanger(World, Hidden);
+			for (const FSimGatherPerson& P : Hidden.People)
+			{
+				if (P.Pose != (uint8)EGatherPose::Body && P.Pose != (uint8)EGatherPose::Covered) { continue; }
+				++Bodies;
+				const FNpcRecord* R = World.FindNpc(FNpcId(P.Npc));
+				TestTrue(TEXT("aucun corps d'enfant si le serveur le refuse"), R->GetAgeYears(R->State.DeathTime) >= 16);
+			}
+			World.Disaster.bShowChildBodies = true;
+		}
+	}
+	FString Text;
+	for (int32 k = 0; k < (int32)EGatherPose::Count; ++k) { if (Poses[k] > 0) { Text += FString::Printf(TEXT(" %s %d ;"), GatherView::PoseName((EGatherPose)k), Poses[k]); } }
+	AddInfo(FString::Printf(TEXT("en trois heures, minutes vues :%s corps a une heure : %d, dont %d adultes"), *Text, All, Bodies));
+	TestTrue(TEXT("on court"), Poses[(int32)EGatherPose::Run] > 0);
+	TestTrue(TEXT("on couvre les corps"), Poses[(int32)EGatherPose::Covered] > 0);
+	return true;
+}
+
+DIS_TEST(FDisTestCost, "HundredMetersCost")
+bool FDisTestCost::RunTest(const FString&)
+{
+	// Limite : 5 ms, etalees. Le pire morceau est ce que le joueur sent.
+	TArray<double> First, Batch;
+	for (int32 k = 0; k < 5; ++k)
+	{
+		FSimWorld World;
+		DisTestWorld(World, 8100 + k, 143);
+		DisTestDays(World, 3);
+		DisTestHour(World, 11);
+		double T = FPlatformTime::Seconds();
+		ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 100));
+		First.Add((FPlatformTime::Seconds() - T) * 1000.0);
+		const int32 Size = FMath::DivideAndRoundUp(World.PendingReactions.Num(), 10);
+		double Worst = 0.0;
+		while (World.PendingReactions.Num() > 0) { T = FPlatformTime::Seconds(); PumpReactions(World, Size); Worst = FMath::Max(Worst, (FPlatformTime::Seconds() - T) * 1000.0); }
+		Batch.Add(Worst);
+	}
+	First.Sort(); Batch.Sort();
+	AddInfo(FString::Printf(TEXT("100 m : l'attaque %.2f ms (mediane), puis dix morceaux dont le pire %.2f ms (mediane)"), First[2], Batch[2]));
+	TestTrue(TEXT("moins de 5 ms par morceau"), First[2] < 5.0 && Batch[2] < 5.0);
+	return true;
+}
+
+DIS_TEST(FDisTestRazed, "VillageRazed")
+bool FDisTestRazed::RunTest(const FString&)
+{
+	// Toutes les maisons, l'une apres l'autre, un matin. Puis cinq ans, sans aide. Personne ne doit rester bloque.
+	constexpr int32 Seeds = 20;
+	TArray<FString> Errors, Lines;
+	Errors.SetNum(Seeds); Lines.SetNum(Seeds);
+	ParallelFor(Seeds, [&](int32 k)
+	{
+		FSimWorld World;
+		DisTestWorld(World, 8200 + k, 143);
+		DisTestDays(World, 30);
+		DisTestHour(World, 10);
+		const int32 Start = DisTestAlive(World);
+		TArray<FIntVector> Houses;
+		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { Houses.Add(L.PositionMeters); } }
+		for (const FIntVector& H : Houses) { ApplyAttack(World, DisTestAttack(H, 6)); AdvanceSimTo(World, World.Now + 60); }
+		int32 Down = 0;
+		for (const FSimBuildState& B : World.BuildStates) { Down += B.State >= (uint8)EBuildState::Uninhabitable ? 1 : 0; }
+		const int32 After = DisTestAlive(World);
+		int32 Year1 = 0;
+		for (int32 d = 0; d < 5 * 365 && Errors[k].IsEmpty(); d += 73)
+		{
+			DisTestDays(World, 73);
+			if (d + 73 == 365) { Year1 = DisTestAlive(World); }
+			if (!CheckSimInvariants(World, Errors[k])) { break; }
+			for (const FNpcRecord& R : World.Population)
+			{
+				if (!IsSimulatedNpc(R)) { continue; }
+				const FLocationId Home = EffectiveHome(World, R);
+				if (R.State.Activity.Type == ENpcActivity::None) { Errors[k] = FString::Printf(TEXT("%u n'a rien a faire, jour %d"), R.Identity.Id.Value, d); }
+				if (d > 0 && R.State.Activity.Type == ENpcActivity::Trapped) { Errors[k] = FString::Printf(TEXT("%u est encore dessous, jour %d"), R.Identity.Id.Value, d); }
+				if (d > 730 && !IsPlaceUsable(World, Home)) { Errors[k] = FString::Printf(TEXT("%u dort dans une ruine, jour %d"), R.Identity.Id.Value, d); }
+			}
+		}
+		int32 Hungry = 0;
+		for (const FChronicleEntry& E : World.Chronicle) { Hungry += E.Type == EChronicleType::Famine ? 1 : 0; }
+		Lines[k] = FString::Printf(TEXT("graine %d : %d maisons, %d par terre ; %d habitants, %d le soir, %d un an apres, %d cinq ans apres, %d morts de faim\n%s"), 8200 + k, Houses.Num(), Down, Start, After, Year1, DisTestAlive(World), Hungry, *DescribeDisasters(World));
+	}, EParallelForFlags::Unbalanced);
+	for (int32 k = 0; k < Seeds; ++k) { AddInfo(Lines[k]); TestTrue(FString::Printf(TEXT("graine %d : %s"), 8200 + k, *Errors[k]), Errors[k].IsEmpty()); }
+	return true;
+}
+
+// =====================================================================
+//  Un vieux trou : le village d'aujourd'hui sait que la maison est ouverte, et personne n'en souffre deux fois.
+// =====================================================================
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDisTestOldDamage, "VoxelSim.Disaster.OldDamageHurtsNobody", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FDisTestOldDamage::RunTest(const FString&)
+{
+	FSimWorld World;
+	DisTestWorld(World, 8300, 80);
+	const int32 Before = DisTestAlive(World);
+	FLocationId Home, Field;
+	for (const FSimLocation& L : World.Locations)
+	{
+		if (!Home.IsValid() && L.Kind == ELocationKind::House && L.Mouths > 0) { Home = L.Id; }
+		if (!Field.IsValid() && L.Kind == ELocationKind::Workplace && FindParcel(World, L.Id)) { Field = L.Id; }
+	}
+	TestTrue(TEXT("la maison change d'etat"), NoteOldDamage(World, Home, 600));
+	TestFalse(TEXT("une seule fois"), NoteOldDamage(World, Home, 600));
+	TestFalse(TEXT("un champ n'a pas de murs"), Field.IsValid() && NoteOldDamage(World, Field, 600));
+	const FSimBuildState* B = FindBuildState(World, Home);
+	TestTrue(TEXT("inhabitable"), B && B->State == (uint8)EBuildState::Uninhabitable);
+	TestEqual(TEXT("aucun mort"), DisTestAlive(World), Before);
+	TestEqual(TEXT("aucun enseveli, aucune peur"), World.BuriedPeople.Num() + World.PendingReactions.Num() + World.Reactions.Num() + World.DisasterStats.Attacks, 0);
+	DisTestOk(*this, World, TEXT("apres"));
+	DisTestDays(World, 30);
+	DisTestOk(*this, World, TEXT("un mois plus tard"));
+	return true;
+}
+
+// =====================================================================
+//  Une assemblee n'est pas un point : un petit trou ne tue ni tout le village, ni personne.
+// =====================================================================
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDisTestCrowd, "VoxelSim.Disaster.CrowdIsNotAPoint", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FDisTestCrowd::RunTest(const FString&)
+{
+	struct FCase { const TCHAR* Name; int32 OffM; int32 MovedM; };
+	const FCase Cases[] = { { TEXT("au milieu"), 5, 0 }, { TEXT("au bord"), 9, 0 }, { TEXT("la ou le jeu l'a placee"), 45, 40 }, { TEXT("la ou elle n'est pas"), 0, 40 } };
+	int32 Dead[4] = {}, Crowd = 0;
+	for (int32 k = 0; k < 4; ++k)
+	{
+		FSimWorld World;
+		DisTestWorld(World, 8400, 143);
+		for (int32 Day = 0; Day < 120; ++Day)
+		{
+			DisTestHour(World, 16);
+			const FSimDate Date = SimCalendar::ToDate(World.Now);
+			if (Date.Month % 3 == 1 && Date.DayOfMonth == 15) { break; }
+		}
+		TMap<uint32, int32> At;
+		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Assembly && World.Now >= R.State.Activity.Arrive) { ++At.FindOrAdd(R.State.Activity.Location.Value); } }
+		if (!TestEqual(TEXT("une assemblee, un lieu"), At.Num(), 1)) { return false; }
+		const FLocationId Place(At.CreateConstIterator()->Key);
+		Crowd = At.CreateConstIterator()->Value;
+		const FIntVector P = FindLocation(World, Place)->PositionMeters;
+		FSimAttack A = DisTestAttack(P + FIntVector(Cases[k].OffM, 0, 0), 3);
+		if (Cases[k].MovedM > 0) { A.Gathered.Emplace(Place, FIntPoint(P.X + Cases[k].MovedM, P.Y)); }
+		Dead[k] = ApplyAttack(World, A).Dead;
+		DisTestOk(*this, World, Cases[k].Name);
+		AddInfo(FString::Printf(TEXT("un trou de 3 m, %s : %d morts sur %d presents"), Cases[k].Name, Dead[k], Crowd));
+	}
+	for (int32 k = 0; k < 3; ++k) { TestTrue(FString::Printf(TEXT("%s : quelques-uns, pas tous"), Cases[k].Name), Dead[k] > 0 && Dead[k] < Crowd / 4); }
+	TestTrue(TEXT("la foule a change de place"), Dead[3] < Dead[2]);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

Une vieille sauvegarde est fabriquée à la main : elle doit contenir le nouveau bloc.

```diff
--- avant
+++ apres
@@ -14,4 +14,5 @@
 #include "Sim/SimTown.h"
 #include "Sim/SimPlayerTrade.h"
+#include "Sim/SimDisaster.h"
 
 #if WITH_DEV_AUTOMATION_TESTS
@@ -764,4 +765,5 @@
 		SerializeFeasts(Writer, P6);
 		SerializeHeard(Writer, P6);                               // la 11E
+		SerializeDisasters(Writer, P6);                           // la 12A
 		Bytes.SetNum(Bytes.Num() - Tail.Num());
 	}
```

### `Source/VoxelAISimulationModule/Private/Test/SimFightTest.cpp` (modifié)

`SimDisaster.cpp` est ajouté à la courte liste des fichiers qui ont le droit d'écrire la vérité d'un crime.

```diff
--- avant
+++ apres
@@ -276,5 +276,5 @@
 	TArray<FString> Files;
 	IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.*"), true, false);
-	const TArray<FString> Allowed = { TEXT("SimCrimeTruth.cpp"), TEXT("SimTheft.cpp"), TEXT("SimPlot.cpp"), TEXT("SimFraud.cpp"), TEXT("NpcCrimeCommands.cpp") };   // l'acte et la sauvegarde ; les essais sont dans Test/
+	const TArray<FString> Allowed = { TEXT("SimCrimeTruth.cpp"), TEXT("SimTheft.cpp"), TEXT("SimPlot.cpp"), TEXT("SimFraud.cpp"), TEXT("SimDisaster.cpp"), TEXT("NpcCrimeCommands.cpp") };   // l'acte et la sauvegarde ; les essais sont dans Test/
 	int32 Seen = 0;
 	for (const FString& F : Files)
```

### `Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h` (modifié)

Trois activités : réagir, creuser, être dessous.

```diff
--- avant
+++ apres
@@ -123,4 +123,7 @@
 	Assembly = 25,           // phase 11C : sur la place, une fois par saison
 	Feast = 26,              // phase 11D : a une fete
+	React = 27,              // phase 12A : au danger. Laquelle : World.Reactions
+	Rescue = 28,             // phase 12A : il creuse dans les gravats
+	Trapped = 29,            // phase 12A : il est dessous
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Des tirages à part pour le danger : le reste du jeu garde les siens.

```diff
--- avant
+++ apres
@@ -77,4 +77,5 @@
 	Society = 38,            // phase 11C : les groupes, l'assemblee, les rangs, la servitude
 	Legend = 39,             // phase 11D : l'energie, les legendes, les fetes
+	Disaster = 40,           // phase 12A : qui est touche, qui reagit, qui survit dessous
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimAssembly.h` (modifié)

Un sujet de plus : choisir un refuge.

```diff
--- avant
+++ apres
@@ -23,5 +23,5 @@
 	Complaint = 3,      // une plainte au souverain, avec de vrais faits
 	Strangers = 4,      // accueillir, ou fermer la porte
-	// Les reparations manquent expres : la simulation ne connait aucun batiment abime, le vote n'aurait aucun effet.
+	Refuge = 5,         // phase 12A : apres une premiere attaque, ou se retrouver, et qui guette
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCrimeBook.h` (modifié)

Une destruction est un crime comme les autres.

```diff
--- avant
+++ apres
@@ -14,5 +14,5 @@
 
 // Valeurs SAUVEGARDEES : ajouter avant Count.
-enum class ECrimeKind : uint8 { None = 0, Theft = 1, Sabotage = 2, Arson = 3, Assault = 4, Murder = 5, Fraud = 6, Count };
+enum class ECrimeKind : uint8 { None = 0, Theft = 1, Sabotage = 2, Arson = 3, Assault = 4, Murder = 5, Fraud = 6, Disaster = 7, Count };
 
 struct FSimCrime
```

### `Source/VoxelAISimulationModule/Public/Sim/SimDisaster.h` (nouveau fichier)

Les données et les réglages du danger. Tout ce qui se calcule sans le monde est déclaré à part, pour être essayé seul.

```diff
--- avant
+++ apres
@@ -0,0 +1,208 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimMind.h"
+
+struct FSimWorld;
+struct FSimDate;
+struct FSimLocation;
+
+// =====================================================================
+//  Phase 12A : le danger.
+//
+//  UNE SEULE PORTE : ApplyAttack. Le systeme de combat de l'auteur du projet n'aura qu'a l'appeler.
+//  Ici, rien n'est anime et aucun voxel n'est lu : la simulation raisonne sur la FORME du trou, en entiers, sur le serveur,
+//  meme quand personne ne regarde. Aucun scenario n'est ecrit : chacun choisit, d'apres ce qu'il CROIT.
+//
+//  Un moins de 16 ans peut etre victime d'une ZONE. Personne ne le VISE jamais : IsAllowedTarget ne change pas, et cette
+//  porte ne prend pas de cible, seulement un lieu.
+//  Coupee (bEnabled = false) : la simulation est identique a la phase 11.
+// =====================================================================
+
+enum class EAttackKind : uint8 { Blast = 0, Cut = 1, Fire = 2, Wave = 3, Count };                        // SAUVEGARDE
+/** SAUVEGARDE. Ce que quelqu'un fait dans la seconde. */
+enum class EReaction : uint8 { None = 0, Flee = 1, Hide = 2, SeekKin = 3, Help = 4, Beg = 5, Fight = 6, Freeze = 7, Count };
+/** SAUVEGARDE. */
+enum class EBuildState : uint8 { Intact = 0, Damaged = 1, Dangerous = 2, Uninhabitable = 3, Destroyed = 4, Count };
+/** SAUVEGARDE. Ce qui a pese dans la reaction. */
+enum class EReactTerm : uint8 { Fear = 0, Exit = 1, Shelter = 2, Bond = 3, Supposed = 4, Courage = 5, Kindness = 6, FirstTime = 7, School = 8, Chance = 9, Count };
+
+struct FSimAttack
+{
+	int64        TimeSeconds = 0;        // pour le journal ; l'attaque a lieu maintenant
+	FInt64Vector CenterCm = FInt64Vector(0, 0, 0);
+	int32        RadiusCm = 0;
+	int32        Energy = 0;             // lue par les indices : une grande energie se reconnait de loin
+	FNpcId       Author;                 // joueur, PNJ, ou personne
+	uint8        Kind = 0;               // EAttackKind
+	uint8        Flags = 0;
+	/** Avec Measured : ce qui manque VRAIMENT a chaque batiment, pour mille, lu dans les voxels. Sinon la simulation l'estime. */
+	TArray<TPair<FLocationId, int32>> Missing;
+	/** Ou se tient VRAIMENT une foule, en metres, quand le jeu lui a choisi une place libre. Sinon : au lieu de la reunion. */
+	TArray<TPair<FLocationId, FIntPoint>> Gathered;
+};
+namespace AttackFlag { enum : uint8 { Masked = 1, OnlyHole = 2, Measured = 4 }; }   // OnlyHole : la terre seule, personne n'est touche. Measured : voir FSimAttack::Missing
+
+struct FAttackResult
+{
+	int32 Dead = 0, Grave = 0, Strong = 0, Light = 0, Buried = 0, Reacting = 0, Heard = 0;
+	int32 Buildings = 0, Homes = 0;      // touches ; foyers sans toit
+	uint32 Crater = 0;
+};
+
+// ---------- Etat, sauvegarde ----------
+struct FSimCrater                        // 40 octets. World.Craters, par numero
+{
+	int64  X = 0, Y = 0;                 // cm
+	int32  Z = 0;
+	int32  RadiusCm = 0;
+	int32  Minute = 0;
+	uint32 Id = 0;
+	int32  FilledCm = 0;                 // phase 12D : terre remise, depuis le fond
+	uint8  Kind = 0, Flags = 0;
+	uint16 Pad = 0;
+};
+static_assert(sizeof(FSimCrater) == 40, "FSimCrater : 40 octets");
+
+struct FSimBuildState                    // 16 octets. World.BuildStates, par lieu : les batiments abimes, et ceux que l'on a repares
+{
+	FLocationId Place;
+	uint16 Missing = 0;                  // pour mille
+	uint8  State = 0;                    // EBuildState
+	uint8  Flags = 0;
+	int32  ReadyDay = 0;                 // quand il resservira ; 0 : il sert deja
+	uint32 Repaired = 0;                 // les trous jusqu'a celui-ci sont rebouches ici
+};
+static_assert(sizeof(FSimBuildState) == 16, "FSimBuildState : 16 octets");
+
+struct FSimBuried                        // World.BuriedPeople, tries par personne
+{
+	FNpcId      Npc;
+	FLocationId Building;
+	int32       SinceMinute = 0;
+	int32       DeathMinute = 0;         // tire UNE fois, a l'instant ou il est enseveli
+	int32       NeedLitres = 0, DugLitres = 0;
+	uint16      DepthCm = 0;
+	uint8       Severity = 0;            // EWoundSeverity
+	uint8       bDead = 0;
+};
+struct FSimBody { FNpcId Npc; int32 X = 0, Y = 0; int32 Minute = 0, CoveredMinute = 0; };   // un corps immobile, intact. Jamais une plaie
+struct FSimReaction                      // World.Reactions, tries par personne : la derniere fois qu'il a eu a choisir
+{
+	FNpcId      Npc;
+	int32       Minute = 0;
+	FLocationId Where;
+	FNpcId      For;                     // celui qu'il cherche ou qu'il aide
+	int16       Score[(int32)EReaction::Count] = {};
+	int16       Terms[(int32)EReactTerm::Count] = {};   // ceux du choix retenu
+	uint8       Choice = 0;              // EReaction
+	uint8       Times = 0;               // combien de fois dans sa vie, 255 au plus
+	uint8       bFalse = 0;              // une fausse alerte
+	uint8       Pad = 0;
+	int32       FrozeMinute = 0;         // 0 : jamais. On ne reste pas fige deux fois dans l'heure
+	int32       DeafUntil = 0;           // sourd un moment, apres un bruit trop proche
+};
+struct FSimPendingReaction
+{
+	FNpcId Npc; int32 X = 0, Y = 0; int32 RadiusM = 0; int32 Fear = 0; FNpcId Author; uint8 bFalse = 0;
+	int16  Voice = 1;                    // ce qu'une voix calme retire ; 1 : pas encore lu
+};
+struct FSimRefuge { FLocationId Place; int32 Day = 0; uint8 bWatch = 0; };   // ce que le village a decide a froid
+
+// ---------- Reglages : non sauvegardes ----------
+struct FDisasterRules
+{
+	bool  bEnabled = true;
+	bool  bShowChildBodies = true;       // pour un serveur ou une version vendue
+	int32 MaxAttackRadiusCm = 0;         // 0 : aucune limite
+	int32 FieldSpreadM = 8;                // des gens au meme champ ne sont pas au meme point
+	int32 MinCraterCm = 150;             // en dessous, le trou n'est pas retenu
+	int32 KeepCraters = 4096;
+	// ---------- Qui est touche ----------
+	int32 GraveUpTo = 1500, WoundUpTo = 3000;          // en pour mille du rayon
+	int32 GraveDies = 300;               // pour mille, entre 1 et 1,5 rayon
+	int32 StrongPerMille = 350;          // sinon, une blessure legere
+	int32 MaxProtectionCm = 300, WallCm = 35, CellarFactor = 2;
+	int32 DeafMinutes = 120;             // sourd : il n'entend ni un cri, ni une voix qui calme
+	// ---------- Batiments ----------
+	int32 HouseHalfCm[3] = { 500, 400, 600 };          // demi-largeur, demi-profondeur, hauteur
+	int32 WorkHalfCm[3] = { 600, 500, 600 };
+	int32 DamagedFrom = 20, UninhabitableFrom = 300, DestroyedFrom = 700;
+	int32 RepairDays = 20, RepairDaysPerMille = 250;   // avant la phase 12D : un batiment se repare avec le temps
+	// ---------- Ensevelis ----------
+	int32 BuryPerMille = 1300;           // x la part manquante du batiment
+	int32 DepthMinCm = 60, DepthMaxCm = 320;
+	int32 LitresPerMetre = 2000;
+	int32 DigLitresPerHour = 300;        // 3 m3 par personne et par jour de dix heures
+	int32 MaxDiggers = 6, DigMinutes = 120, SearchMeters = 250;
+	int32 MissingDays = 30;              // puis le deuil, sans corps
+	// ---------- Reagir ----------
+	int32 SightMeters = 60, SecondHand = 500;          // voir trois personnes fuir : un danger de moitie
+	int32 FleersNeeded = 3, FleersMax = 12, CrowdCell = 16, CrowdMinutes = 5;
+	int32 CalmMeters = 20, CalmFear = -300;
+	int32 AuthorMeters = 25, HelpMeters = 40;
+	int32 FarFear = 150;                 // il entend, il ne voit rien : assez pour penser aux siens
+	int32 FreezeRestMinutes = 60;
+	int32 BatchAbove = 200, Batches = 10;
+	int32 KeepReactionDays = 365;
+	// ---------- Fausses alertes ----------
+	int32 FalsePerMille = 25;            // par jour d'orage, dans l'annee qui suit un vrai danger
+	int32 FalseMinutes = 240;
+	// ---------- Reconnaitre ----------
+	int32 RecogniseFrom = 500;
+	int32 HealerPatients = 6;            // plaies graves ou fortes qu'un guerisseur suit en un jour
+};
+struct FDisasterStats                    // jamais sauvegarde
+{
+	int32 Attacks = 0, Dead = 0, Buried = 0, Freed = 0, DiedUnder = 0, Missing = 0, Contagion = 0, Calmed = 0;
+	int32 FalseAlarms = 0, FalseFled = 0, Recognised = 0, Wrong = 0, WrongPlace = 0, Untreated = 0, Trampled = 0;
+	int32 Reactions[(int32)EReaction::Count] = {}, FreeingHours = 0;
+	FString Parent, False, Freeing;      // des recits, pour le rapport
+};
+
+// ---------- Fonctions pures ----------
+/** La ligne du tableau : 0 mort, 1 grave, 2 legere ou forte, 3 rien. */
+VOXELAISIMULATIONMODULE_API int32 AttackRow(const FDisasterRules& Rules, int64 DistanceCm, int32 RadiusCm);
+/** Minutes de vie sous les gravats : 70 % a 6 h, 45 % a 24 h, 20 % a 48 h, 5 % a 72 h. Draw : 0 a 9999. */
+VOXELAISIMULATIONMODULE_API int32 BuriedMinutes(int32 Draw, bool bGrave);
+/** Ce qui manque a un batiment, pour mille : 120 points de sa boite, ceux qui tombent dans une boule. L'ordre des trous ne compte pas. */
+VOXELAISIMULATIONMODULE_API int32 MissingPerMille(const FSimWorld& World, const FSimLocation& Place, uint32 AfterCrater = 0);
+VOXELAISIMULATIONMODULE_API EBuildState BuildStateOf(const FDisasterRules& Rules, int32 Missing);
+
+// ---------- Agir ----------
+VOXELAISIMULATIONMODULE_API bool DisasterOn(const FSimWorld& World);
+/** LA porte. Ordre : trou, victimes, batiments, ensevelis, temoins, peur. Une seule transaction. */
+VOXELAISIMULATIONMODULE_API FAttackResult ApplyAttack(FSimWorld& World, const FSimAttack& Attack);
+/** Un degat ancien, d'avant ce village : le batiment prend son etat, ceux qui y vivaient ont deja un hote. Ni victime, ni perte, ni peur. Vrai si l'etat change. */
+VOXELAISIMULATIONMODULE_API bool NoteOldDamage(FSimWorld& World, FLocationId Place, int32 MissingPerMille);
+/** Fait choisir au plus Max personnes. AdvanceSimTo les fait toutes choisir d'abord : etaler ne change aucun resultat. Rend ce qui reste. */
+VOXELAISIMULATIONMODULE_API int32 PumpReactions(FSimWorld& World, int32 Max = MAX_int32);
+/** Un cri, un orage, un menteur. Rend le nombre de ceux qui y croient. */
+VOXELAISIMULATIONMODULE_API int32 FalseAlarm(FSimWorld& World, FNpcId Crier, FIntPoint Meters);
+/** ESimEventType::Rescue. Avec quelqu'un : sa vie sous les gravats finit. Sans personne : la minute suivante d'une foule qui court. */
+VOXELAISIMULATIONMODULE_API void ExecuteRescue(FSimWorld& World, FNpcId Buried);
+/** Il est mort dessous, de faim ou d'age : le tas doit le savoir. KillNpc l'appelle. */
+VOXELAISIMULATIONMODULE_API void BuriedDied(FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API void ReactionEnd(FSimWorld& World, FNpcId Id, FLocationId Where);
+VOXELAISIMULATIONMODULE_API int32 RescueEnd(FSimWorld& World, FNpcId Id, FLocationId Where, int32 Minutes);
+VOXELAISIMULATIONMODULE_API void AddRescueOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
+/** Quelqu'un (un joueur, un mage) retire des gravats ici. Rend le nombre de personnes degagees. */
+VOXELAISIMULATIONMODULE_API int32 ClearRubble(FSimWorld& World, FLocationId Building, int32 Litres, FNpcId By);
+/** Le lieu le plus sur du village, vu ses trous. Invalide : aucun. */
+VOXELAISIMULATIONMODULE_API FLocationId PickRefuge(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void DisasterVillageDay(FSimWorld& World, const FSimDate& Date);
+
+// ---------- Lire ----------
+VOXELAISIMULATIONMODULE_API const FSimBuildState* FindBuildState(const FSimWorld& World, FLocationId Place);
+/** On peut y travailler ou y dormir. */
+VOXELAISIMULATIONMODULE_API bool IsPlaceUsable(const FSimWorld& World, FLocationId Place);
+VOXELAISIMULATIONMODULE_API const FSimBuried* FindBuried(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API FSimActivityChoice TrappedActivity(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API const FSimReaction* FindReaction(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API const TCHAR* ReactionName(EReaction Reaction);
+VOXELAISIMULATIONMODULE_API const TCHAR* BuildStateName(EBuildState State);
+VOXELAISIMULATIONMODULE_API FString FormatDisasterSheet(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API FString DescribeDisasters(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateDisasters(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API void SerializeDisasters(FArchive& Ar, FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h` (modifié)

Deux peines de plus : avoir attendu sous les gravats, avoir perdu sa maison.

```diff
--- avant
+++ apres
@@ -76,4 +76,6 @@
 	Emptied = 43,        // phase 11D : celui qu'il prie lui a tout pris. Il ne comprend pas
 	MasterFell = 44,     // phase 11D : un grand maitre du ki est tombe
+	Buried = 45,         // phase 12A : il a attendu sous les gravats
+	HomeLost = 46,       // phase 12A : sa maison n'est plus debout
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

L'événement « secours » : la fin d'une réaction, et la mort de quelqu'un sous les gravats.

```diff
--- avant
+++ apres
@@ -27,4 +27,5 @@
 	Assembly    = 18,      // phase 11C : la fin de l'assemblee, le vote. Aucun personnage.
 	Feast       = 19,      // phase 11D : la fin d'une fete. Aucun personnage.
+	Rescue      = 20,      // phase 12A : Primary meurt sous les gravats, si on ne l'a pas sorti. Sans personnage : une foule qui court, une fausse alerte.
 	Count
 };
@@ -66,4 +67,5 @@
 	Fire            = 13,  // phase 9 : A = mort dans l'incendie de sa maison
 	Execution       = 14,  // phase 9B : A = mis a mort par la justice
+	Disaster        = 15,  // phase 12A : A = mort dans une destruction
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFight.h` (modifié)

Le souffle et les gravats blessent, mais personne ne peut les choisir comme arme.

```diff
--- avant
+++ apres
@@ -24,5 +24,5 @@
 // Valeurs SAUVEGARDEES : ajouter a la fin de chaque liste.
 enum class EFightIntent : uint8 { Brawl = 0, Rob = 1, Kill = 2, Duel = 3, Arrest = 4, Count };
-enum class EFightWeapon : uint8 { Fists = 0, Stick = 1, Tool = 2, Knife = 3, Blade = 4, Bow = 5, Fire = 6, Count };   // Fire : une brulure, jamais une arme
+enum class EFightWeapon : uint8 { Fists = 0, Stick = 1, Tool = 2, Knife = 3, Blade = 4, Bow = 5, Fire = 6, Blast = 7, Rubble = 8, Count };   // Fire, Blast, Rubble : jamais une arme
 enum class EFightPart   : uint8 { Head = 0, Torso = 1, Arm = 2, Leg = 3, Count };
 enum class EWoundSeverity : uint8 { None = 0, Light = 1, Strong = 2, Grave = 3 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFire.h` (modifié)

Perdre sa maison sans incendie.

```diff
--- avant
+++ apres
@@ -46,4 +46,6 @@
 VOXELAISIMULATIONMODULE_API bool IsHouseEmpty(const FSimWorld& World, FLocationId Home);
 VOXELAISIMULATIONMODULE_API const FSimBurntHouse* FindBurntHouse(const FSimWorld& World, FLocationId Home);
+/** Phase 12A : une maison n'est plus habitable, sans incendie. Meme chemin : un hote, jusqu'a UntilDay. */
+VOXELAISIMULATIONMODULE_API void LoseHome(FSimWorld& World, FLocationId Home, int32 UntilDay, int32 LossPerMille);
 /** Chaque nuit : accidents, maisons reparees, hotes disparus. */
 VOXELAISIMULATIONMODULE_API void FireVillageDay(FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimGather.h` (modifié)

Une scène de plus à montrer, et neuf poses.

```diff
--- avant
+++ apres
@@ -14,5 +14,5 @@
 //  resultat qu'aux joueurs proches. La vue montre la foi AFFICHEE, jamais la vraie, et jamais une societe secrete.
 // =====================================================================
-enum class EGatherKind : uint8 { None = 0, Ceremony = 1, Assembly = 2, Feast = 3, Count };
+enum class EGatherKind : uint8 { None = 0, Ceremony = 1, Assembly = 2, Feast = 3, Danger = 4, Count };
 
 enum class EGatherPose : uint8
@@ -23,4 +23,8 @@
 	HandUp,          // il vote oui. Leur nombre est le vrai vote
 	Dance, EatDrink, Contest, Mourn,
+	// Phase 12A, autour d'un danger :
+	Run, Frozen, Beg, Fight, Dig, Tend, Call,
+	Body,            // un corps immobile, intact. Jamais de plaie, jamais de sang
+	Covered,         // le meme, sous un drap
 	Count
 };
@@ -34,5 +38,6 @@
 	uint8  Pose = 0;                     // EGatherPose
 	uint8  Cloth = 0, Badge = 0;         // rangs dans la table des tenues ; 0 : rien de particulier
-	bool operator==(const FSimGatherPerson& O) const { return Npc == O.Npc && Look == O.Look && HeightCm == O.HeightCm && Sex == O.Sex && Pose == O.Pose && Cloth == O.Cloth && Badge == O.Badge; }
+	int16  X = 0, Y = 0, FromX = 0, FromY = 0;   // Danger : ou il va, d'ou il part, en decimetres autour du centre
+	bool operator==(const FSimGatherPerson& O) const { return Npc == O.Npc && Look == O.Look && HeightCm == O.HeightCm && Sex == O.Sex && Pose == O.Pose && Cloth == O.Cloth && Badge == O.Badge && X == O.X && Y == O.Y && FromX == O.FromX && FromY == O.FromY; }
 };
 
@@ -48,4 +53,5 @@
 	int32  StartMinute = 0, EndMinute = 0;
 	FLocationId Place;
+	FIntPoint MiddleMeters = FIntPoint::ZeroValue;   // Danger seulement
 	TArray<FSimGatherPerson> People;     // ceux qui menent d'abord, puis par numero
 };
@@ -69,4 +75,6 @@
 	/** Ce qui se passe en ce moment dans le village : 0, 1 ou plusieurs scenes. */
 	VOXELAISIMULATIONMODULE_API void Collect(const FSimWorld& World, TArray<FSimGatherView>& Out);
+	/** Phase 12A : ce qui se passe autour du dernier danger. Dehors seulement : qui se cache ne se voit pas. */
+	VOXELAISIMULATIONMODULE_API bool CollectDanger(const FSimWorld& World, FSimGatherView& Out);
 	/** La tenue et l'embleme de quelqu'un, d'apres ce que TOUT LE MONDE sait de lui. */
 	VOXELAISIMULATIONMODULE_API void OutfitOf(const FSimWorld& World, const FNpcRecord& Record, uint8& OutCloth, uint8& OutBadge);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimLegend.h` (modifié)

Un exploit de plus : sortir quelqu'un des gravats.

```diff
--- avant
+++ apres
@@ -39,5 +39,5 @@
 
 // ---------- L'etat ----------
-enum class EExploit : uint8 { None = 0, SavedFromFire = 1, BeatBand = 2, FedTheHungry = 3, SurvivedAlone = 4, Count };   // SAUVEGARDE
+enum class EExploit : uint8 { None = 0, SavedFromFire = 1, BeatBand = 2, FedTheHungry = 3, SurvivedAlone = 4, SavedFromRubble = 5, Count };   // SAUVEGARDE
 
 struct FSimExploit                           // un exploit dont on parle encore
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h` (modifié)

Une option de vie : creuser.

```diff
--- avant
+++ apres
@@ -41,4 +41,5 @@
 	Assembly,                                   // phase 11C
 	Feast,                                      // phase 11D
+	Rescue,                                     // phase 12A : creuser dans les gravats
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTalk.h` (modifié)

Trois faits qui circulent : il l'a sauvé, il a tout détruit, il a crié pour rien.

```diff
--- avant
+++ apres
@@ -78,4 +78,7 @@
 	SaysMasterFell = 57,      // il raconte qu'un grand maitre est tombe
 	StrangerAtPrayer = 58,    // phase 11E. Object : 0. Subject : un joueur, vu a une ceremonie
+	SavedLife = 59,           // phase 12A. Object : celui que Subject a sorti des gravats
+	Razed = 60,               // Object : la cellule. Subject a detruit, ou on le croit
+	CriedWolf = 61,           // il a crie au danger, et il n'y avait rien
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les nouvelles listes du monde, toutes sauvegardées.

```diff
--- avant
+++ apres
@@ -46,4 +46,5 @@
 #include "Sim/SimFeast.h"
 #include "Sim/SimHeard.h"
+#include "Sim/SimDisaster.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -109,4 +110,5 @@
 	FLegendRules       Legend;                  // phase 11D
 	FFeastRules        Feast;                   // phase 11D
+	FDisasterRules     Disaster;                // phase 12A
 	TSharedPtr<const FLegendBook> Legends;      // phase 11D. Nul : les fichiers livres
 	FName              Country;                 // vide : celui de la carte. Les bancs et les essais en choisissent un
@@ -204,4 +206,5 @@
 	FLegendRules         LegendRules;
 	FFeastRules          FeastRules;
+	FDisasterRules       Disaster;
 	TSharedPtr<const FLegendBook> LegendBook; // phase 11D : ce que tout le monde raconte
 	TSharedPtr<const FLegendTruth> LegendTruth;   // phase 11D : LA VRAIE FORCE. Sur le serveur, jamais sauvegardee, jamais envoyee. Lire SimLegendTruth.h
@@ -396,4 +399,17 @@
 	FSimLegends                  Legends;           // phase 11D : l'energie, les prieres, les branches. Sauvegarde
 	FSimFeasts                   Feasts;            // phase 11D. Sauvegarde
+	TArray<FSimCrater>           Craters;           // phase 12A. Sauvegarde, comme tout ce bloc
+	uint32                       LastCrater = 0;
+	TArray<FSimBuildState>       BuildStates;       // tries par lieu ; intacts jamais touches : absents
+	TArray<FSimBuried>           BuriedPeople;      // tries par personne
+	TArray<FSimBody>             Bodies;
+	TArray<FSimReaction>         Reactions;         // tries par personne
+	TArray<FSimPendingReaction>  PendingReactions;  // ceux qui n'ont pas encore choisi : vide apres AdvanceSimTo
+	FSimRefuge                   Refuge;
+	FIntPoint                    LastDanger = FIntPoint::ZeroValue;
+	int32                        CrowdUntilMinute = 0;
+	FSimTime                     CrowdAt = 0;       // la prochaine vague ; 0 : aucune
+	FNpcId                       FalseAlarmBy;
+	FSimTime                     FalseAlarmAt = 0;
 	TArray<FSimHeard>            Heard;             // phase 11E : la page de chaque joueur. Sauvegarde ; aucune regle ne la lit
 
@@ -440,4 +456,5 @@
 	FLegendStats                 LegendStats;
 	FFeastStats                  FeastStats;
+	FDisasterStats               DisasterStats;
 	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
 	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

L'option `-nodisaster`.

```diff
--- avant
+++ apres
@@ -158,4 +158,5 @@
 	Config.Legend.bEnabled = !FParse::Param(*Params, TEXT("nolegend"));            // -nolegend : la phase 11D coupee (doit refaire la 11C)
 	Config.Feast.bEnabled = !FParse::Param(*Params, TEXT("nofeast"));
+	Config.Disaster.bEnabled = !FParse::Param(*Params, TEXT("nodisaster"));        // -nodisaster : la phase 12A coupee
 	int32 Fake = 0;
 	if (FParse::Value(*Params, TEXT("legends="), Fake) && Fake > 0)                // -legends=3 : autant de fiches d'ESSAI remplies ; les vraies restent a l'utilisateur
@@ -333,4 +334,5 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeLegends(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFeasts(World));
+		if (World.DisasterStats.Attacks > 0) { UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeDisasters(World)); }
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFraud(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeOrders(World));
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownCrowd.cpp` (modifié)

Ils relisent le journal des trous, seulement ses lignes nouvelles.

```diff
--- avant
+++ apres
@@ -397,6 +397,25 @@
 }
 
+void ATownCrowdActor::ReadDigs(const AChunckManager& Manager)
+{
+	const TArray<FVoxelEditEntry>& Items = Manager.EditJournal.Items;
+	if (Items.Num() < DigsRead) { DigsRead = 0; Digs.Reset(); GroundCache.Reset(); }   // un autre monde
+	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
+	for (; DigsRead < Items.Num(); ++DigsRead)
+	{
+		const FVoxelBrushOp& Op = Items[DigsRead].Op;
+		const FDig D{ FVector(Op.CenterVoxel) * VoxCm, Op.RadiusVoxels * VoxCm };
+		if (Op.MaterialId != 0 || D.RadiusCm < 60.0) { continue; }
+		Digs.Add(D);
+		const int32 X0 = FMath::FloorToInt32((D.Cm.X - D.RadiusCm) / 100.0), X1 = FMath::CeilToInt32((D.Cm.X + D.RadiusCm) / 100.0);
+		const int32 Y0 = FMath::FloorToInt32((D.Cm.Y - D.RadiusCm) / 100.0), Y1 = FMath::CeilToInt32((D.Cm.Y + D.RadiusCm) / 100.0);
+		if ((int64)(X1 - X0 + 1) * (Y1 - Y0 + 1) > GroundCache.Num()) { for (auto It = GroundCache.CreateIterator(); It; ++It) { const FIntPoint K = It.Key(); if (K.X >= X0 && K.X <= X1 && K.Y >= Y0 && K.Y <= Y1) { It.RemoveCurrent(); } } }
+		else { for (int32 y = Y0; y <= Y1; ++y) { for (int32 x = X0; x <= X1; ++x) { GroundCache.Remove(FIntPoint(x, y)); } } }
+	}
+}
+
 double ATownCrowdActor::GroundZ(const AChunckManager& Manager, const FVector2D& Cm)
 {
+	if (Manager.EditJournal.Items.Num() != DigsRead) { ReadDigs(Manager); }
 	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
 	const double GX = Cm.X / 100.0, GY = Cm.Y / 100.0;
@@ -406,5 +425,13 @@
 		const FIntPoint Key(X, Y);
 		if (const float* Z = GroundCache.Find(Key)) return *Z;
-		return GroundCache.Add(Key, (float)(Manager.TerrainGenerator.ComputeHeight((float)(X * 100.0 / VoxCm), (float)(Y * 100.0 / VoxCm)) * VoxCm));
+		double Z = Manager.TerrainGenerator.ComputeHeight((float)(X * 100.0 / VoxCm), (float)(Y * 100.0 / VoxCm)) * VoxCm;
+		for (const FDig& D : Digs)                                 // dans l'ordre des trous : chacun ote ce qui reste
+		{
+			const double R2 = D.RadiusCm * D.RadiusCm - FMath::Square(X * 100.0 - D.Cm.X) - FMath::Square(Y * 100.0 - D.Cm.Y);
+			if (R2 <= 0.0) { continue; }
+			const double Half = FMath::Sqrt(R2);
+			if (Z > D.Cm.Z - Half && Z <= D.Cm.Z + Half) { Z = D.Cm.Z - Half; }
+		}
+		return GroundCache.Add(Key, (float)Z);
 	};
 	const double FX = GX - X0, FY = GY - Y0;
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownCrowdGather.cpp` (modifié)

Courir, creuser, soigner ; un corps immobile, intact, puis un drap.

```diff
--- avant
+++ apres
@@ -28,4 +28,6 @@
 	constexpr double GthArriveCm = 700.0;     // celui qui arrive entre par le bord
 	constexpr double GthLeaveS = 7.0;
+	constexpr double GthRunCmS = 430.0;       // celui qui court : le temps du jeu va vingt-quatre fois plus vite que ses jambes
+	constexpr double GthRunS = 20.0;          // au-dela, il est loin
 
 	void GthAct(const FTownGatherView& V, const FTownGatherPerson& P, const FTownGatherSpot& S, FTownAct& Act)
@@ -43,4 +45,13 @@
 		case EGatherPose::Contest:   Act.Gesture = V.Contest == (uint8)EContest::Riddles ? ETownGesture::Speak : V.Contest == (uint8)EContest::Race ? ETownGesture::Pant : V.Contest == (uint8)EContest::Joust ? ETownGesture::SpearReady : ETownGesture::Spar; break;
 		case EGatherPose::Mourn:     Act.Gesture = ETownGesture::Mourn; break;
+		// Phase 12A.
+		case EGatherPose::Run:       Act.Gesture = P.Npc % 3 == 0 ? ETownGesture::CoverHead : ETownGesture::None; break;
+		case EGatherPose::Frozen:    Act.Gesture = P.Npc % 2 == 0 ? ETownGesture::Cower : ETownGesture::None; break;
+		case EGatherPose::Beg:       Act.Gesture = ETownGesture::PrayMana; break;
+		case EGatherPose::Fight:     Act.Gesture = ETownGesture::Spar; break;
+		case EGatherPose::Dig:       Act.Gesture = ETownGesture::Hoe; break;
+		case EGatherPose::Tend:      Act.Gesture = ETownGesture::Nurse; break;
+		case EGatherPose::Call:      Act.Gesture = ETownGesture::Speak; break;
+		case EGatherPose::Body:      Act.bLie = true; break;
 		default:                     Act.Gesture = ETownGesture::Listen; break;
 		}
@@ -93,6 +104,7 @@
 	};
 	GatherBanner = Tint(FLinearColor(0.3f, 0.2f, 0.1f));
-	UMaterialInterface* Looks[7] = { PropLook.Wood, PropLook.Metal, PropLook.Straw, Tint(FLinearColor(0.16f, 0.155f, 0.145f)), PropLook.Wood, GatherBanner, Tint(FLinearColor(1.f, 0.32f, 0.04f)) };
-	for (int32 k = 0; k < 7; ++k) { GatherProps.Add(Make(FString::Printf(TEXT("Rassemblement_%d"), k), k == 4 ? PropLook.Cylinder : k == 6 ? PropLook.Cone : PropLook.Cube, Looks[k], k != 6)); }
+	UMaterialInterface* Looks[8] = { PropLook.Wood, PropLook.Metal, PropLook.Straw, Tint(FLinearColor(0.16f, 0.155f, 0.145f)), PropLook.Wood, GatherBanner, Tint(FLinearColor(1.f, 0.32f, 0.04f)), Tint(FLinearColor(0.52f, 0.49f, 0.43f)) };
+	UStaticMesh* Round = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));   // le drap
+	for (int32 k = 0; k < 8; ++k) { GatherProps.Add(Make(FString::Printf(TEXT("Rassemblement_%d"), k), k == 4 ? PropLook.Cylinder : k == 6 ? PropLook.Cone : k == 7 ? Round : PropLook.Cube, Looks[k], k != 6)); }
 	const TArray<FOutfitDef>& Table = DefaultOutfits();
 	for (int32 k = 0; k < Table.Num(); ++k) { GatherCrowd.Add(Make(FString::Printf(TEXT("Assistance_%d"), k), PropLook.Cylinder, Tint(GthColor(Table[k])), false)); }
@@ -111,8 +123,9 @@
 void ATownCrowdActor::ReleaseGather()
 {
-	for (TPair<uint32, FGatherBody>& P : GatherBodies) { if (P.Value.Actor) { P.Value.Actor->GetBody()->SetComponentTickInterval(0.f); P.Value.Actor->SetEmblem(FString(), nullptr, nullptr); GiveBack(P.Value.Actor); } }
+	for (TPair<uint32, FGatherBody>& P : GatherBodies) { if (P.Value.Actor) { P.Value.Actor->GetBody()->bPauseAnims = false; P.Value.Actor->GetBody()->SetComponentTickInterval(0.f); P.Value.Actor->SetEmblem(FString(), nullptr, nullptr); GiveBack(P.Value.Actor); } }
 	GatherBodies.Reset();
 	GatherActors.Reset();
 	GatherKnown.Reset();
+	GatherSince.Reset();
 	GatherLeads.Reset();
 	for (UInstancedStaticMeshComponent* C : GatherProps) { if (C) { C->ClearInstances(); } }
@@ -150,5 +163,5 @@
 
 	// 1) Qui est la, et ou est sa place. Les plus proches d'abord ; celui qui a deja un corps le garde un peu plus longtemps.
-	struct FPick { const FTownGatherView* View; const FTownGatherPerson* Who; FTownGatherSpot Spot; double Dist; };
+	struct FPick { const FTownGatherView* View; const FTownGatherPerson* Who; FTownGatherSpot Spot; double Dist; bool bRuns = false; FVector2D Goal = FVector2D::ZeroVector; };
 	TArray<FPick> Picks;
 	const FTownGatherView* Near = nullptr;
@@ -157,12 +170,27 @@
 	{
 		const double D = FVector2D::Distance(V.CenterCm, Eye);
-		if (D > TownGather::ShowCm) { continue; }
+		const bool bDanger = V.Kind == EGatherKind::Danger;
+		if (D > TownGather::ShowCm * (bDanger ? 4.0 : 1.0)) { continue; }
 		++GatherStats.Scenes;
 		if (D < NearCm) { NearCm = D; Near = &V; }
 		for (const FTownGatherPerson& P : V.People)
 		{
-			if (TalkBodies.Contains(P.Npc) || SimBodies.Contains(P.Npc)) { continue; }
-			FPick K{ &V, &P, TownGather::Spot(V.Kind, V.bMourn, TownGather::SeatOf((EGatherPose)P.Pose), P.Slot, Real), 0.0 };
+			if (TalkBodies.Contains(P.Npc) || SimBodies.Contains(P.Npc) || P.Pose == (uint8)EGatherPose::Covered) { continue; }
+			FPick K{ &V, &P, bDanger ? TownGather::DangerSpot(P) : TownGather::Spot(V.Kind, V.bMourn, TownGather::SeatOf((EGatherPose)P.Pose), P.Slot, Real), 0.0 };
 			K.Spot.Cm += V.CenterCm;
+			if (bDanger && P.Pose == (uint8)EGatherPose::Run)
+			{
+				// Sans corps, il court quand meme : du depart vers l'arrivee, a la vitesse d'un homme.
+				const double* Seen = GatherSince.Find(P.Npc);
+				const double Since = T0 - (Seen ? *Seen : GatherSince.Add(P.Npc, T0));
+				const FVector2D From = V.CenterCm + FVector2D(P.FromX, P.FromY) * 10.0;
+				const double Way = FVector2D::Distance(From, K.Spot.Cm);
+				const FGatherBody* Has = GatherBodies.Find(P.Npc);
+				K.Goal = K.Spot.Cm;
+				K.Spot.Cm = Has ? Has->Cm : FMath::Lerp(From, K.Spot.Cm, Way > 1.0 ? FMath::Min(1.0, Since * GthRunCmS / Way) : 1.0);
+				K.Spot.SpeedCmS = (float)GthRunCmS;
+				K.bRuns = true;
+			}
+			if (bDanger && FVector2D::Distance(K.Spot.Cm, Eye) > TownGather::ShowCm) { continue; }
 			K.Dist = FVector2D::Distance(K.Spot.Cm, Eye) - (GatherBodies.Contains(P.Npc) ? 200.0 : 0.0);
 			if (P.Pose == (uint8)EGatherPose::Lead) { K.Dist -= 1000.0; }     // celui que l'on ecoute se voit toujours en vrai
@@ -228,5 +256,5 @@
 			Body->Yaw = K.Spot.Yaw;
 			OneMs = FMath::Max(OneMs, (FPlatformTime::Seconds() - One) * 1000.0);
-			if (!bFirst && !GatherKnown.Contains(Who.Npc))        // il vient d'arriver : il entre par le bord, a pied
+			if (!bFirst && K.View->Kind != EGatherKind::Danger && !GatherKnown.Contains(Who.Npc))        // il vient d'arriver : il entre par le bord, a pied
 			{
 				const FVector2D Out = (K.Spot.Cm - K.View->CenterCm).GetSafeNormal();
@@ -247,4 +275,23 @@
 		FTownAct Act;
 		GthAct(*K.View, Who, K.Spot, Act);
+		Body->bRuns = K.bRuns;
+		Body->Goal = K.Goal;
+		Body->Actor->GetBody()->bPauseAnims = Act.bLie;               // immobile : il ne respire pas
+		if (K.bRuns)
+		{
+			const FVector2D Way = K.Goal - Body->Cm;
+			const double Far = Way.Size();
+			if (Far > 30.0) { Body->Cm += Way / Far * FMath::Min(Far, GthRunCmS * Dt); Body->Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)); }
+			Body->Actor->GetBody()->SetComponentTickInterval(K.Dist > 2000.0 ? 0.1f : 0.f);
+			Body->Actor->Place(FVector(Body->Cm, GroundZ(Manager, Body->Cm)), Body->Yaw, Far > 30.0 ? (float)GthRunCmS : 0.f, Act, Real, Dt);
+			continue;
+		}
+		if (Act.bLie)
+		{
+			Body->Cm = K.Spot.Cm;
+			const FVector2D Front(FRotator(0.f, K.Spot.Yaw, 0.f).Vector());
+			Body->Actor->Place(FVector(Body->Cm + Front * (0.5 * Who.HeightCm), GroundZ(Manager, Body->Cm) + 14.0), K.Spot.Yaw, 0.f, Act, Real, Dt);
+			continue;
+		}
 		const FVector2D To = K.Spot.Cm - Body->Cm;
 		const double Left = To.Size();
@@ -275,6 +322,19 @@
 		FGatherBody& B = It.Value();
 		if (Kept.Contains(It.Key())) { continue; }
-		if (B.LeaveAt == 0.0 && !Now.Contains(It.Key()) && !TalkBodies.Contains(It.Key())) { B.LeaveAt = T0 + GthLeaveS; }
-		if (B.LeaveAt > T0)
+		if (B.LeaveAt == 0.0 && !Now.Contains(It.Key()) && !TalkBodies.Contains(It.Key())) { B.LeaveAt = T0 + (B.bRuns ? GthRunS : GthLeaveS); }
+		if (B.LeaveAt > T0 && B.bRuns)
+		{
+			// Le serveur le dit deja a l'abri. Ici, on le voit finir sa course, puis entrer.
+			const FVector2D Way = B.Goal - B.Cm;
+			const double Far = Way.Size();
+			if (Far > 60.0)
+			{
+				B.Cm += Way / Far * FMath::Min(Far, GthRunCmS * Dt);
+				B.Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
+				B.Actor->Place(FVector(B.Cm, GroundZ(Manager, B.Cm)), B.Yaw, (float)GthRunCmS, FTownAct(), Real, Dt);
+				continue;
+			}
+		}
+		else if (B.LeaveAt > T0)
 		{
 			FVector2D Out = (B.Cm - B.Away).GetSafeNormal();
@@ -286,4 +346,5 @@
 		}
 		B.Actor->GetBody()->SetComponentTickInterval(0.f);
+		B.Actor->GetBody()->bPauseAnims = false;
 		B.Actor->SetEmblem(FString(), nullptr, nullptr);
 		GiveBack(B.Actor);
@@ -292,4 +353,5 @@
 	}
 	GatherKnown = MoveTemp(Now);
+	if (GatherSince.Num() > 0) { for (auto It = GatherSince.CreateIterator(); It; ++It) { if (!GatherKnown.Contains(It.Key())) { It.RemoveCurrent(); } } }
 	GatherStats.People = Kept.Num();
 	GatherStats.Simple = Picks.Num() - Kept.Num();
@@ -306,5 +368,5 @@
 		for (const FPick& K : Picks)
 		{
-			if (Kept.Contains(K.Who->Npc)) { continue; }
+			if (Kept.Contains(K.Who->Npc) || K.Who->Pose == (uint8)EGatherPose::Body) { continue; }   // un corps n'est jamais une silhouette debout
 			const double H = K.Who->HeightCm, Z = GroundZ(Manager, K.Spot.Cm) - (K.Spot.bSit ? 0.24 * H : 0.0);
 			const int32 Look = Far.IsValidIndex(K.Who->Cloth) ? K.Who->Cloth : 0;
@@ -332,11 +394,25 @@
 	// 5) Le decor de la scene la plus proche, et les autres : il ne change qu'avec la scene.
 	uint32 PropKey = 1;
-	for (const FTownGatherView& V : Views) { PropKey = HashCombineFast(PropKey, HashCombineFast((uint32)V.Kind * 16u + (V.bMourn ? 1u : 0u), GetTypeHash(V.CenterCm) + (uint32)V.People.Num() / 20u)); }
+	for (const FTownGatherView& V : Views) { 
+		PropKey = HashCombineFast(PropKey, HashCombineFast((uint32)V.Kind * 16u + (V.bMourn ? 1u : 0u), GetTypeHash(V.CenterCm) + (uint32)V.People.Num() / 20u));
+		if (V.Kind == EGatherKind::Danger) { for (const FTownGatherPerson& P : V.People) { if (P.Pose == (uint8)EGatherPose::Covered) { PropKey = HashCombineFast(PropKey, P.Npc); } } }
+	}
 	if (PropKey != GatherPropKey)
 	{
 		GatherPropKey = PropKey;
-		TArray<FTransform> Xf[7];
+		TArray<FTransform> Xf[8];
 		for (const FTownGatherView& V : Views)
 		{
+			if (V.Kind == EGatherKind::Danger)
+			{
+				for (const FTownGatherPerson& P : V.People)
+				{
+					if (P.Pose != (uint8)EGatherPose::Covered) { continue; }
+					const FTownGatherSpot S = TownGather::DangerSpot(P);
+					const FVector2D At = V.CenterCm + S.Cm;
+					Xf[7].Add(FTransform(FRotator(0.f, S.Yaw, 0.f), FVector(At, GroundZ(Manager, At) + 9.0), FVector(P.HeightCm * 0.0112, 0.62, 0.36)));
+				}
+				continue;
+			}
 			const double Z = GroundZ(Manager, V.CenterCm);
 			TArray<TownGather::FPiece> Pieces;
@@ -361,5 +437,5 @@
 			}
 		}
-		for (int32 k = 0; k < 7; ++k) { GatherProps[k]->ClearInstances(); if (Xf[k].Num() > 0) { GatherProps[k]->AddInstances(Xf[k], false, true); } }
+		for (int32 k = 0; k < 8; ++k) { GatherProps[k]->ClearInstances(); if (Xf[k].Num() > 0) { GatherProps[k]->AddInstances(Xf[k], false, true); } }
 	}
 	if (GatherBanner && Near)
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownGather.cpp` (modifié)

Les places viennent de la simulation, pas d'un cercle.

```diff
--- avant
+++ apres
@@ -1,3 +1,4 @@
 #include "TownLife/TownGather.h"
+#include "Random/SimSeed.h"
 
 #include "Settlement/FSettlementPlan.h"
@@ -122,7 +123,21 @@
 //  Les objets
 // =====================================================================
+FTownGatherSpot TownGather::DangerSpot(const FSimGatherPerson& P)
+{
+	FTownGatherSpot S;
+	S.Cm = FVector2D(P.X, P.Y) * 10.0;
+	const EGatherPose Pose = (EGatherPose)P.Pose;
+	if (Pose == EGatherPose::Dig || Pose == EGatherPose::Tend)     // il fait face au tas : l'oppose de sa place dans l'anneau
+	{
+		S.Yaw = (float)(180 + 45 * (((uint32)SimSeed::Combine(P.Npc, 0xD16u)) % 8));
+	}
+	else { S.Yaw = (float)(P.Npc * 97u % 360u); }
+	return S;
+}
+
 void TownGather::Pieces(EGatherKind Kind, bool bMourn, double RadiusCm, TArray<FPiece>& Out)
 {
 	Out.Reset();
+	if (Kind == EGatherKind::Danger) { return; }                   // rien n'est installe : la terre est ouverte
 	auto Box = [&Out](double X, double Y, double Z, double SX, double SY, double SZ, uint8 Look, float Yaw = 0.f) { Out.Add({ FVector(X, Y, Z), FVector(SX, SY, SZ), Yaw, Look }); };
 	auto Banner = [&Box](double X, double Y, float Yaw)
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownCrowd.h` (modifié)

Le sol des personnages suit les trous.

```diff
--- avant
+++ apres
@@ -242,4 +242,9 @@
 	// Sol (cm) en ce point : interpole sur une grille de 1 m gardee en cache.
 	double GroundZ(const AChunckManager& Manager, const FVector2D& Cm);
+	// Phase 12A : le generateur ne connait pas les trous. On relit le journal du monde, seulement ses lignes nouvelles.
+	void ReadDigs(const AChunckManager& Manager);
+	struct FDig { FVector Cm; double RadiusCm; };
+	TArray<FDig> Digs;
+	int32 DigsRead = 0;
 	void ApplyInstances(const FTownPopulation& Pop);
 	// Cet habitant se voit-il quand il est arrete a ce lieu ? (dehors, ou client en terrasse de taverne)
@@ -274,5 +279,6 @@
 	void EnsureFurniture();
 	// Phase 11E : dans un rassemblement.
-	struct FGatherBody { ATownResidentActor* Actor = nullptr; FVector2D Cm = FVector2D::ZeroVector, Away = FVector2D::ZeroVector; float Yaw = 0.f; double LeaveAt = 0.0; uint8 Cloth = 0, Badge = 0; };
+	struct FGatherBody { ATownResidentActor* Actor = nullptr; FVector2D Cm = FVector2D::ZeroVector, Away = FVector2D::ZeroVector; float Yaw = 0.f; double LeaveAt = 0.0; uint8 Cloth = 0, Badge = 0; bool bRuns = false; FVector2D Goal = FVector2D::ZeroVector; };
+	TMap<uint32, double> GatherSince;                                  // danger : depuis quand on voit courir celui-ci
 	struct FGatherStats { int32 Scenes = 0, People = 0, Simple = 0, Hands = 0; double AvgMs = 0.0, WorstMs = 0.0, BodiesMs = 0.0, CrowdMs = 0.0, PropsMs = 0.0, OneMs = 0.0; int32 WorstFresh = 0, WorstChanged = 0; };
 	TMap<uint32, FGatherBody> GatherBodies;
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownGather.h` (modifié)

Où se tient chacun autour du danger.

```diff
--- avant
+++ apres
@@ -48,4 +48,6 @@
 	VOXELTOWNLIFEMODULE_API void RingSlot(int32 Slot, double R0, double StepCm, double Spacing, double ArcRad, double& OutR, double& OutAngle);
 	VOXELTOWNLIFEMODULE_API FTownGatherSpot Spot(EGatherKind Kind, bool bMourn, EGatherSeat Seat, int32 Slot, double RealSeconds);
+	/** Phase 12A : la place ne vient pas d'un rang, elle vient du serveur. */
+	VOXELTOWNLIFEMODULE_API FTownGatherSpot DangerSpot(const FSimGatherPerson& Person);
 	VOXELTOWNLIFEMODULE_API double RadiusFor(EGatherKind Kind, bool bMourn, int32 People);
 	/** Un endroit degage pres de ce batiment : le premier assez libre, sinon le plus libre. Lecture seule du plan.
```
