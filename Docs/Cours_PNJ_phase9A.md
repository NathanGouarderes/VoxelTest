# Cours — phase 9A : l'envie, les coups, le vol, le feu, le meurtre

## 1. Le modèle mental, avec un exemple suivi

Bertin récolte moins que son voisin Colin.

1. **Envie.** Une fois par mois, `CflEnvy` compare deux récoltes par bouche, deux surfaces, deux attelages. L'écart, l'ambition et l'opinion
   donnent une force (`EnvyFrom`). Selon son caractère, Bertin travaille plus (`EnvySpurs` vrai) ou s'aigrit.
2. **Grief.** Aigri, il a une ligne `FSimGrievance` de 16 octets : *qui*, *contre qui*, *force 0 à 1000*, *dernière étape essayée*, *cause*.
   Il vise celui qu'il **croit** responsable. Il peut haïr un innocent.
3. **Comparer.** `WeighConflict` note l'étape suivante : attirance, moins morale, moins peur, moins souci des enfants, moins l'ami qui calme.
   En face : chercher un médiateur, éviter, ne rien faire. **La violence est une option parmi quatre.**
4. **Une marche à la fois.** Médire, menacer, saboter, agresser, tuer. Trente jours entre deux marches, sauf après un choc (un proche tué).
5. **L'acte** cherche une occasion : une vraie rencontre, un vrai trajet. Sans occasion, rien n'arrive.
6. **Ce qui reste** : une plaie (`FSimInjury`), un bien déplacé (`FSimLoot`), un corps (`FSimCorpse`), et des faits dans les carnets de ceux qui ont vu.

**Personne ne sait pourquoi.** Le vrai auteur est écrit dans `World.Crimes`, que seuls les commandes de debug et les tests lisent. L'essai
`TruthIsLocked` échoue si un fichier de la simulation inclut `SimCrimeTruth.h` sans en avoir le droit.

## 2. Une seule porte

```cpp
bool IsAllowedTarget(World, Author, Target, Kind);
```

Tout acte violent passe par elle. Elle refuse : moins de 16 ans (auteur **et** cible), conjoints et couples, soi-même, un mort, un joueur que l'on
voudrait enfermer, torturer ou exécuter. Elle est testée sur 100 000 paires. **Une règle écrite à un seul endroit ne peut pas être oubliée ailleurs.**
Il n'existe pas de valeur pour une violence sexuelle : on ne peut pas la demander.

## 3. L'interface de combat

C'est le chapitre dont tu auras besoin pour écrire ton propre combat. Trois interfaces, une par direction.

### 3.1 `IFightResolver` : qui gagne (serveur)

`Source/VoxelAISimulationModule/Public/Sim/SimFight.h`

| Fonction | Quand | Ce qu'elle doit faire |
|---|---|---|
| `StartFight(Rules, Fight, Listener)` | une fois | remettre `Index`, `End`, `WoundsA`, `WoundsB` à zéro |
| `Step(Rules, Fight, Listener)` | à chaque échange | appeler `OnExchange`, avancer `Index` ; à la fin, `EndFight` et rendre `false` |

Et ce que tu dois **dire** par `IFightListener` :

- `OnExchange(FightId, Index, Author, Part, Severity)` : `Author` a frappé l'autre. `Severity = None` : manqué. `Index` croissant à partir de 0.
- `EndFight(FightId, End)` : **exactement une fois**, même si quelqu'un disparaît (`Stopped`).

Unités : `EdgeA` de -150 à 150 ; `Courage` de -100 à 100 ; toutes les chances en **pour mille** ; `FFightRules::ExchangeSeconds` en secondes de **jeu**.

Contraintes :
- sur le **serveur** seulement. Un client ne décide d'aucune blessure ;
- `ADead` et `BDead` seulement avec l'intention `Kill`. Une bagarre qui tue le fait par ses plaies, plus tard ;
- ne lis pas `FSimWorld` : tout ce qui compte est figé dans `FSimFight` (32 octets) ;
- pas l'heure dans un tirage. La clé est (combat, échange, personne, usage). Ainsi un combat étalé sur 15 secondes et le même combat calculé d'un
  coup ont la même issue (essai `FightIsSame`).

**Le piège du futur.** Loin des joueurs, le calcul restera. S'il blesse plus que ton combat, un village observé et un village lointain vivront deux
histoires. Compare les deux avec `MeasureFights` et règle `FFightRules` jusqu'à ce que les taux se ressemblent :

| Armes, à force égale | Échanges | Combats avec une plaie forte ou grave |
|---|---|---|
| poings | 2,69 | 13,2 % |
| bâton | 2,56 | 35,2 % |
| outil | 2,37 | 55,4 % |
| épée | 2,18 | 68,0 % |
| couteau, pour tuer, par surprise | 3,10 | 55 % ; 12,2 % tués sur place |

Le cahier annonçait 3 à 10 échanges. La moyenne est d'environ **deux et demi** : ses propres chances de continuer (800 ‰) arrêtent vite un combat à deux.
Il annonçait aussi 38 % de plaies fortes aux poings, ce que ses chances par coup (60 ‰) ne peuvent pas donner. J'ai gardé les chances.

### 3.2 `IPlayerHitReceiver` : un habitant touche un joueur (serveur, partie 9C)

`Source/VoxelAIModule/Public/Player/NpcDeeds.h`. `OnNpcHit(Npc, FromCm)` : l'habitant `Npc` (valeur de `FNpcId`) frappe depuis `FromCm`, en centimètres.
Mets l'interface sur ton personnage : tu décides des dégâts. Sans elle, le joueur recule et marche moins vite deux secondes.
Dans l'autre sens, ton arme appelle `NotifyNpcHit(Player, HitLocation, Bone, Energy)`, qui ne fait rien hors du serveur.

### 3.3 `IBodyWoundView` : montrer (chaque écran, partie 9D)

`Source/VoxelTownLifeModule/Public/TownLife/TownInterior.h`. `ShowWound(Npc, Part, Severity, Weapon)` : 0 à 3 pour `Part` et `Severity`. De l'affichage
seulement : il ne change jamais la simulation. `ATownCrowdActor` l'implémente avec un bandage.

## 4. Voler

Un voleur compare un gain (repas, deniers) à un risque cru, comme pour toute autre activité. `StealSomething` **déplace** le bien : rien n'est créé. Un
affamé regarde d'abord le grain à manger, les semences en dernier. La victime ne remarque un petit vol que si elle compte son stock (`FSimMissing`).

Mesure, sans la présenter comme historique : la plupart des vols viennent de l'**envie de gain**, pas de la faim. L'auteur du projet l'a accepté.
Un vol nourrit celui qui l'a commis : le village `plain1`, qui avait une famine en phase 8, garde 28 % d'habitants en plus.

## 5. Le feu

`StartFire` brûle une maison une seule fois, sans l'étaler heure par heure : la perte est tirée entre 20 et 80 %, puis chaque voisin qui accourt (dix au plus) en sauve 6 %.
Le feu peut passer à une maison à moins de 12 m. La maison reste inutilisable 30 à 120 jours, et la famille dort chez un hôte. Deux sources : l'accident (une maison sur
mille par an) et le sabotage. **Un incendie volontaire n'a lieu que dans une maison vide** : aucun enfant n'est jamais visé. Aucun voxel ne change :
`Docs/PNJ_phase9_feu.md` décrit ce que tu peux écrire pour le montrer.

## 6. Tuer est un projet

`FSimPlot` a trois étapes : observer (voir la cible trois fois à la même heure), préparer, attendre. À **chaque** étape, l'auteur refait sa note et ses nerfs
peuvent lâcher (150 ‰ par jour). L'acte se passe toujours en chemin. Le corps reste où il tombe : personne ne sait rien tant qu'un passant ne le voit pas.
Tuer ne donne pas la terre : elle suit l'héritage.

## 7. Une mort que personne ne connaît encore

C'était le plus difficile, et tout en dépend. Avant la phase 9, « mort » voulait dire « tout le monde le sait ». Maintenant `State.bAlive` est faux, mais
`IsBelievedNpc` reste vrai : le conjoint attend, le métier est gardé, le lit est vide. `RevealDeath` fait, une seule fois, ce que la mort faisait d'un coup :
chagrin, héritage, veuvage, chronique (`RevealOnce`, `HiddenDeathStaysHidden`).

## 8. Choix écartés

- **Tirer un nombre de meurtres par an.** Interdit : la fréquence doit sortir des caractères et des occasions.
- **Une table de haine complète.** 200 habitants font 40 000 paires. On ne garde que les paires concernées.
- **Un métier « bandit ».** Personne n'est voleur par nature.

## 9. Trois réglages, et ce qu'ils ont appris

| Réglage | Résultat |
|---|---|
| Rixes à la taverne de 60 à 1000 par million | 0,24 à 4 bagarres par village et par an : bien. 3 morts sur neuf villages de vingt ans : trop peu |
| Un couteau trois fois plus fréquent | Plus de plaies, toujours 3 morts. **Hypothèse fausse** : ce n'était pas le nombre de plaies |
| Une plaie de lame 2,5 fois plus mortelle (infection) | voir la mesure finale au journal |

Autres erreurs utiles :
- Un grief d'envie mourait le jour de sa naissance : on oubliait sous 20, et l'envie ajoutait 20.
- L'auteur d'un projet n'observait jamais personne : il cherchait la cible dans un échantillon de trajets. Il regarde maintenant ses trajets à elle.

## 10. Pas fait, dit franchement

- Un combat ralenti, échange par échange, devant un joueur. Le calcul rend le même résultat, mais on ne le voit pas.
- Des armes comme objets : épée, lance, arc sont des valeurs, pas des biens que l'on achète ou perd.
- Voler à la halle, à l'atelier, une bourse dans la rue, ou sur la route ; un outil volé que l'on reconnaît.
- Payer un tueur, cacher un corps dans la rivière, tuer un témoin.

## 11. Chaque fichier, sa raison, son diff

### `Source/VoxelAIModule/Private/NpcCrimeCommands.cpp` (nouveau fichier)

Les commandes `VoxelAI.Grudge`, `Crimes`, `Truth` et `Crime`. Dans leur propre fichier, car `Truth` a le droit de lire le livre fermé.

```diff
--- avant
+++ apres
@@ -0,0 +1,78 @@
+// Phase 9 : les commandes de debug du conflit. Le SEUL fichier du jeu qui lit la verite des crimes, et il n'existe pas dans la version livree.
+#include "CoreMinimal.h"
+
+#if !UE_BUILD_SHIPPING
+
+#include "NpcLandSubsystem.h"
+#include "Engine/World.h"
+#include "HAL/IConsoleManager.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimCrimeTruth.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogNpcCrime, Log, All);
+
+namespace
+{
+	// Comme les autres commandes du village : attend qu'il soit pret, et seulement chez le serveur.
+	void NpcCrimeRun(UWorld* World, TFunction<void(UNpcLandSubsystem*, FSimWorld*)> Do)
+	{
+		UNpcLandSubsystem* Land = World && World->GetNetMode() != NM_Client ? UNpcLandSubsystem::Get(World) : nullptr;
+		if (!Land) { UE_LOG(LogNpcCrime, Display, TEXT("Commande du serveur seulement.")); return; }
+		Land->RunWhenReady([Do](UNpcLandSubsystem& Ready) { if (FSimWorld* Village = Ready.GetVillage()) { Do(&Ready, Village); } });
+	}
+
+	FNpcId NpcCrimeId(const FString& Text) { return FNpcId((uint32)FCString::Strtoui64(*Text, nullptr, 10)); }
+
+	void NpcCrimeGrudge(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcCrimeRun(World, [Args](UNpcLandSubsystem* Land, FSimWorld* V)
+		{
+		if (Args.Num() == 0) { UE_LOG(LogNpcCrime, Display, TEXT("%s"), *DescribeConflicts(*V)); return; }
+		const FNpcId A = NpcCrimeId(Args[0]);
+		if (Args.Num() >= 3)
+		{
+			AddGrievance(*V, A, NpcCrimeId(Args[1]), EGrievanceCause::Command, FMath::Clamp(FCString::Atoi(*Args[2]), 1, 1000));
+			Land->NoteVillageChanged();
+		}
+		UE_LOG(LogNpcCrime, Display, TEXT("%s"), *FormatConflictSheet(*V, A));
+		});
+	}
+
+	void NpcCrimeList(const TArray<FString>&, UWorld* World)
+	{
+		NpcCrimeRun(World, [](UNpcLandSubsystem*, FSimWorld* V) { UE_LOG(LogNpcCrime, Display, TEXT("%s\n%s\n%s\n%s"), *DescribePlots(*V), *DescribeTheft(*V), *DescribeFires(*V), *DescribeInjuries(*V)); });
+	}
+
+	void NpcCrimeTruthShow(const TArray<FString>&, UWorld* World)
+	{
+		NpcCrimeRun(World, [](UNpcLandSubsystem*, FSimWorld* V) { UE_LOG(LogNpcCrime, Display, TEXT("%s"), *FCrimeTruth::Describe(*V, 40)); });
+	}
+
+	void NpcCrimeForce(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcCrimeRun(World, [Args](UNpcLandSubsystem* Land, FSimWorld* V)
+		{
+		if (Args.Num() < 3) { UE_LOG(LogNpcCrime, Display, TEXT("Usage : VoxelAI.Crime <id auteur> <id cible> <brawl|sabotage|plot>")); return; }
+		const FNpcId A = NpcCrimeId(Args[0]), B = NpcCrimeId(Args[1]);
+		const FNpcRecord* R = V->FindNpc(A);
+		bool bDone = false;
+		if (R && Args[2] == TEXT("brawl")) { bDone = ExecuteBrawl(*V, A, B, R->State.CurrentLocation) != EFightEnd::None; }
+		else if (R && Args[2] == TEXT("plot")) { bDone = StartPlot(*V, A, B, (uint8)EGrievanceCause::Command); }
+		else if (R && Args[2] == TEXT("sabotage") && IsAllowedTarget(*V, A, B, EViolenceKind::Threat)) { ExecuteSabotage(*V, A, B); bDone = true; }
+		UE_LOG(LogNpcCrime, Display, TEXT("%s"), bDone ? TEXT("Fait.") : TEXT("Refuse : inconnu, ou un acte interdit (enfant, conjoint)."));
+		Land->NoteVillageChanged();
+		});
+	}
+
+	FAutoConsoleCommandWithWorldAndArgs GNpcGrudgeCommand(TEXT("VoxelAI.Grudge"), TEXT("Phase 9 : griefs d'un habitant (serveur). Usage : VoxelAI.Grudge [id] ou VoxelAI.Grudge <id> <cible> <force 1..1000>."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeGrudge));
+	FAutoConsoleCommandWithWorldAndArgs GNpcCrimesCommand(TEXT("VoxelAI.Crimes"), TEXT("Phase 9 : les comptes des vols, feux, combats et meurtres (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeList));
+	FAutoConsoleCommandWithWorldAndArgs GNpcTruthCommand(TEXT("VoxelAI.Truth"), TEXT("Phase 9 : LA VERITE des derniers crimes. Aucun habitant ne la connait (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeTruthShow));
+	FAutoConsoleCommandWithWorldAndArgs GNpcCrimeCommand(TEXT("VoxelAI.Crime"), TEXT("Phase 9 : fait commettre un acte (serveur). Usage : VoxelAI.Crime <id auteur> <id cible> <brawl|sabotage|plot>."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeForce));
+}
+
+#endif
```

### `Source/VoxelAIModule/Private/Talk/TalkScene.cpp` (modifié)

Les nouveaux faits (vol, menace, coups, incendie) entrent dans une scène de dialogue. Jamais la vérité : seulement ce que chacun croit.

```diff
--- avant
+++ apres
@@ -15,5 +15,7 @@
 		case EFactType::Helped: case EFactType::RefusedHelp: case EFactType::FledFamily: case EFactType::TookLand:
 		case EFactType::HeirQuarrel: case EFactType::DefiedFamily: case EFactType::Affair: case EFactType::UnrecognisedCouple:
-		case EFactType::UnrecognisedChild: case EFactType::Birth: case EFactType::Marriage: case EFactType::Killed: return true;
+		case EFactType::UnrecognisedChild: case EFactType::Birth: case EFactType::Marriage: case EFactType::Killed:
+		case EFactType::Stole: case EFactType::Threatened: case EFactType::Sabotaged: case EFactType::Struck: case EFactType::SetFire:
+		case EFactType::FalseWitness: case EFactType::PaidJudge: case EFactType::HelpsOutlaw: return true;
 		default: return false;      // une maison, une maladie, une cellule, ou rien
 		}
@@ -79,5 +81,6 @@
 		{
 		case EFactType::Death: case EFactType::Marriage: case EFactType::Affair: case EFactType::HeirQuarrel:
-		case EFactType::Sick: case EFactType::BroughtSickness: case EFactType::Killed: return true;
+		case EFactType::Sick: case EFactType::BroughtSickness: case EFactType::Killed:
+		case EFactType::SetFire: case EFactType::JudgedGuilty: case EFactType::Outlaw: return true;
 		default: break;
 		}
```

### `Source/VoxelAIModule/Private/Talk/TalkText.cpp` (modifié)

Les phrases simples de ces faits, en français et en anglais.

```diff
--- avant
+++ apres
@@ -139,4 +139,64 @@
 				{ TEXT("J'ai tué {O}. Dieu me pardonne."), TEXT("I killed {O}. God forgive me.") },
 				{ TEXT("On raconte que tu as tué {O}."), TEXT("They say you killed {O}.") } });
+			Add(EFactType::Stole, {
+				{ TEXT("{S} a volé chez {O}, je l'ai vu de mes yeux."), TEXT("{S} stole from {O}, I saw it myself.") },
+				{ TEXT("{S} a volé chez {O}, on me l'a dit."), TEXT("{S} stole from {O}, or so I was told.") },
+				{ TEXT("{S} aurait volé chez {O}, à ce qu'il paraît."), TEXT("They say {S} stole from {O}.") },
+				{ TEXT("J'ai volé chez {O}, et j'en ai honte."), TEXT("I stole from {O}, and I am ashamed of it.") },
+				{ TEXT("On raconte que tu as volé chez {O}."), TEXT("They say you stole from {O}.") } });
+			Add(EFactType::Threatened, {
+				{ TEXT("{S} a menacé {O}, je l'ai vu de mes yeux."), TEXT("{S} threatened {O}, I saw it myself.") },
+				{ TEXT("{S} a menacé {O}, on me l'a dit."), TEXT("{S} threatened {O}, or so I was told.") },
+				{ TEXT("{S} aurait menacé {O}, à ce qu'il paraît."), TEXT("They say {S} threatened {O}.") },
+				{ TEXT("J'ai menacé {O}."), TEXT("I threatened {O}.") },
+				{ TEXT("On raconte que tu as menacé {O}."), TEXT("They say you threatened {O}.") } });
+			Add(EFactType::Sabotaged, {
+				{ TEXT("{S} a saccagé les biens de {O}, je l'ai vu de mes yeux."), TEXT("{S} wrecked the goods of {O}, I saw it myself.") },
+				{ TEXT("{S} a saccagé les biens de {O}, on me l'a dit."), TEXT("{S} wrecked the goods of {O}, or so I was told.") },
+				{ TEXT("{S} aurait saccagé les biens de {O}, à ce qu'il paraît."), TEXT("They say {S} wrecked the goods of {O}.") },
+				{ TEXT("J'ai saccagé les biens de {O}."), TEXT("I wrecked the goods of {O}.") },
+				{ TEXT("On raconte que tu as saccagé les biens de {O}."), TEXT("They say you wrecked the goods of {O}.") } });
+			Add(EFactType::Struck, {
+				{ TEXT("{S} a frappé {O}, je l'ai vu de mes yeux."), TEXT("{S} struck {O}, I saw it myself.") },
+				{ TEXT("{S} a frappé {O}, on me l'a dit."), TEXT("{S} struck {O}, or so I was told.") },
+				{ TEXT("{S} aurait frappé {O}, à ce qu'il paraît."), TEXT("They say {S} struck {O}.") },
+				{ TEXT("J'ai frappé {O}."), TEXT("I struck {O}.") },
+				{ TEXT("On raconte que tu as frappé {O}."), TEXT("They say you struck {O}.") } });
+			Add(EFactType::SetFire, {
+				{ TEXT("{S} a mis le feu chez {O}, je l'ai vu de mes yeux."), TEXT("{S} set fire to the house of {O}, I saw it myself.") },
+				{ TEXT("{S} a mis le feu chez {O}, on me l'a dit."), TEXT("{S} set fire to the house of {O}, or so I was told.") },
+				{ TEXT("{S} aurait mis le feu chez {O}, à ce qu'il paraît."), TEXT("They say {S} set fire to the house of {O}.") },
+				{ TEXT("J'ai mis le feu chez {O}. Dieu me pardonne."), TEXT("I set fire to the house of {O}. God forgive me.") },
+				{ TEXT("On raconte que tu as mis le feu chez {O}."), TEXT("They say you set fire to the house of {O}.") } });
+			Add(EFactType::FalseWitness, {
+				{ TEXT("{S} a accusé {O} à tort, je l'ai vu de mes yeux."), TEXT("{S} accused {O} falsely, I saw it myself.") },
+				{ TEXT("{S} a accusé {O} à tort, on me l'a dit."), TEXT("{S} accused {O} falsely, or so I was told.") },
+				{ TEXT("{S} aurait accusé {O} à tort, à ce qu'il paraît."), TEXT("They say {S} accused {O} falsely.") },
+				{ TEXT("J'ai accusé {O} à tort."), TEXT("I accused {O} falsely.") },
+				{ TEXT("On raconte que tu as accusé {O} à tort."), TEXT("They say you accused {O} falsely.") } });
+			Add(EFactType::PaidJudge, {
+				{ TEXT("{S} a payé {O} pour être jugé avec douceur, je l'ai vu de mes yeux."), TEXT("{S} paid {O} for a kind judgement, I saw it myself.") },
+				{ TEXT("{S} a payé {O} pour être jugé avec douceur, on me l'a dit."), TEXT("{S} paid {O} for a kind judgement, or so I was told.") },
+				{ TEXT("{S} aurait payé {O} pour être jugé avec douceur, à ce qu'il paraît."), TEXT("They say {S} paid {O} for a kind judgement.") },
+				{ TEXT("J'ai payé {O} pour ce jugement."), TEXT("I paid {O} for that judgement.") },
+				{ TEXT("On raconte que tu as payé {O} pour ce jugement."), TEXT("They say you paid {O} for that judgement.") } });
+			Add(EFactType::JudgedGuilty, {
+				{ TEXT("{S} a reçu un jugement : coupable, je l'ai vu de mes yeux."), TEXT("{S} was judged guilty, I saw it myself.") },
+				{ TEXT("{S} a reçu un jugement : coupable, on me l'a dit."), TEXT("{S} was judged guilty, or so I was told.") },
+				{ TEXT("{S} aurait reçu un jugement : coupable, à ce qu'il paraît."), TEXT("They say {S} was judged guilty.") },
+				{ TEXT("On m'a jugé, et le mot était : coupable."), TEXT("I was judged guilty.") },
+				{ TEXT("On t'a jugé, et le mot était : coupable."), TEXT("You were judged guilty.") } });
+			Add(EFactType::Outlaw, {
+				{ TEXT("{S} vit hors la loi, je l'ai vu de mes yeux."), TEXT("{S} lives outside the law, I saw it myself.") },
+				{ TEXT("{S} vit hors la loi, on me l'a dit."), TEXT("{S} lives outside the law, or so I was told.") },
+				{ TEXT("{S} vivrait hors la loi, à ce qu'il paraît."), TEXT("They say {S} lives outside the law.") },
+				{ TEXT("Je vis hors la loi."), TEXT("I live outside the law.") },
+				{ TEXT("Tu vis hors la loi. Ne reste pas ici."), TEXT("You live outside the law. Do not stay here.") } });
+			Add(EFactType::HelpsOutlaw, {
+				{ TEXT("{S} donne asile à {O}, je l'ai vu de mes yeux."), TEXT("{S} gives shelter to {O}, I saw it myself.") },
+				{ TEXT("{S} donne asile à {O}, on me l'a dit."), TEXT("{S} gives shelter to {O}, or so I was told.") },
+				{ TEXT("{S} donnerait asile à {O}, à ce qu'il paraît."), TEXT("They say {S} gives shelter to {O}.") },
+				{ TEXT("Je donne asile à {O}."), TEXT("I give shelter to {O}.") },
+				{ TEXT("On raconte que tu donnes asile à {O}."), TEXT("They say you give shelter to {O}.") } });
 		}
 		const FTalkFactText* Found = Table.Find((uint8)Type);
@@ -291,4 +351,50 @@
 	int32 TalkTextWhenIndex(int32 Days) { return Days <= 0 ? 0 : Days == 1 ? 1 : Days < 8 ? 2 : Days < 45 ? 3 : Days < 365 ? 4 : 5; }
 
+	// Phase 9 : la victime est la, elle parle ou elle ecoute. « Jehan m'a frappe », jamais « Jehan a frappe moi ».
+	struct FTalkVictimText { FTalkPhrase OtherMe, OtherYou, MeYou, YouMe; };
+	const FTalkVictimText* TalkTextVictim(EFactType Type)
+	{
+		static TMap<uint8, FTalkVictimText> Table;
+		if (Table.Num() == 0)
+		{
+			Table.Add((uint8)EFactType::Threatened, {
+				{ TEXT("{S} m'a {H}|gender(menacé,menacée)."), TEXT("{S} threatened me.") },
+				{ TEXT("{S} t'a {H}|gender(menacé,menacée), à ce qu'on dit."), TEXT("They say {S} threatened you.") },
+				{ TEXT("Je t'ai {H}|gender(menacé,menacée), je le sais."), TEXT("I threatened you, I know it.") },
+				{ TEXT("Tu m'as {H}|gender(menacé,menacée). Je ne l'oublie pas."), TEXT("You threatened me. I do not forget it.") } });
+			Table.Add((uint8)EFactType::Struck, {
+				{ TEXT("{S} m'a {H}|gender(frappé,frappée)."), TEXT("{S} struck me.") },
+				{ TEXT("{S} t'a {H}|gender(frappé,frappée), à ce qu'on dit."), TEXT("They say {S} struck you.") },
+				{ TEXT("Je t'ai {H}|gender(frappé,frappée), je le sais."), TEXT("I struck you, I know it.") },
+				{ TEXT("Tu m'as {H}|gender(frappé,frappée). Je ne l'oublie pas."), TEXT("You struck me. I do not forget it.") } });
+			Table.Add((uint8)EFactType::Sabotaged, {
+				{ TEXT("{S} a saccagé mes biens."), TEXT("{S} wrecked my goods.") },
+				{ TEXT("{S} a saccagé tes biens, à ce qu'on dit."), TEXT("They say {S} wrecked your goods.") },
+				{ TEXT("J'ai saccagé tes biens, je le sais."), TEXT("I wrecked your goods, I know it.") },
+				{ TEXT("Tu as saccagé mes biens. Je ne l'oublie pas."), TEXT("You wrecked my goods. I do not forget it.") } });
+			Table.Add((uint8)EFactType::SetFire, {
+				{ TEXT("{S} a mis le feu à ma maison."), TEXT("{S} set fire to my house.") },
+				{ TEXT("{S} a mis le feu à ta maison, à ce qu'on dit."), TEXT("They say {S} set fire to your house.") },
+				{ TEXT("J'ai mis le feu à ta maison. Dieu me pardonne."), TEXT("I set fire to your house. God forgive me.") },
+				{ TEXT("Tu as mis le feu à ma maison. Je ne l'oublie pas."), TEXT("You set fire to my house. I do not forget it.") } });
+			Table.Add((uint8)EFactType::FalseWitness, {
+				{ TEXT("{S} m'a {H}|gender(accusé,accusée) à tort."), TEXT("{S} accused me falsely.") },
+				{ TEXT("{S} t'a {H}|gender(accusé,accusée) à tort, à ce qu'on dit."), TEXT("They say {S} accused you falsely.") },
+				{ TEXT("Je t'ai {H}|gender(accusé,accusée) à tort."), TEXT("I accused you falsely.") },
+				{ TEXT("Tu m'as {H}|gender(accusé,accusée) à tort. Je ne l'oublie pas."), TEXT("You accused me falsely. I do not forget it.") } });
+			Table.Add((uint8)EFactType::PaidJudge, {
+				{ TEXT("{S} m'a {H}|gender(payé,payée) pour un jugement plus doux."), TEXT("{S} paid me for a kinder judgement.") },
+				{ TEXT("{S} t'a {H}|gender(payé,payée) pour un jugement plus doux, à ce qu'on dit."), TEXT("They say {S} paid you for a kinder judgement.") },
+				{ TEXT("Je t'ai {H}|gender(payé,payée) pour ce jugement."), TEXT("I paid you for that judgement.") },
+				{ TEXT("Tu m'as {H}|gender(payé,payée) pour ce jugement."), TEXT("You paid me for that judgement.") } });
+			Table.Add((uint8)EFactType::HelpsOutlaw, {
+				{ TEXT("{S} me donne asile."), TEXT("{S} gives me shelter.") },
+				{ TEXT("{S} te donne asile, à ce qu'on dit."), TEXT("They say {S} gives you shelter.") },
+				{ TEXT("Je te donne asile, ne le dis pas."), TEXT("I give you shelter, do not say it.") },
+				{ TEXT("Tu me donnes asile, merci."), TEXT("You give me shelter, thank you.") } });
+		}
+		return Table.Find((uint8)Type);
+	}
+
 	FString TalkTextFactLine(const FTalkScene& Scene, const FTalkFact& Known, ETalkLanguage Language)
 	{
@@ -303,6 +409,12 @@
 		const uint32 Actor = Type == EFactType::Birth ? F.Object.Id : F.Subject.Id;
 		const FTalkPhrase* P = Actor == Me && T.Self.Fr ? &T.Self : Actor == You && T.You.Fr ? &T.You : F.Degree == 0 ? &T.Seen : F.Degree == 1 ? &T.Told : &T.Rumour;
+		bool bWhen = P != &T.You;
+		if (const FTalkVictimText* V = F.Object.Id == Me || F.Object.Id == You ? TalkTextVictim(Type) : nullptr)
+		{
+			P = F.Object.Id == Me ? (Actor == You ? &V->YouMe : &V->OtherMe) : (Actor == Me ? &V->MeYou : &V->OtherYou);
+			bWhen = P == &V->OtherMe;
+		}
 		FString Text = TalkTextFormat(TalkTextPick(*P, Language), Scene, F.Speaker, &F, Language);
-		if (!Text.IsEmpty() && Type != EFactType::Sick && P != &T.You)
+		if (!Text.IsEmpty() && Type != EFactType::Sick && bWhen)
 		{
 			const FString When = TalkTextPick(TalkTextWhen[TalkTextWhenIndex(F.DaysAgo)], Language);
```

### `Source/VoxelAIModule/Private/Test/NpcTalkTest.cpp` (modifié)

**Test existant modifié**, en plus sévère : il refuse aussi « a frappé moi », « a menacé toi ».

```diff
--- avant
+++ apres
@@ -106,5 +106,5 @@
 		if ((EFactType)t == EFactType::Death || ((EFactType)t == EFactType::Killed && Case >= 2)) { continue; }     // un mort ne parle pas
 		const FString Text = TEXT(" ") + TalkText::SimpleLine(S, 1, ETalkLanguage::French).Replace(TEXT("Merci à toi"), TEXT("Merci"));
-		for (const TCHAR* Bad : { TEXT(" à moi"), TEXT(" à toi"), TEXT(" moi se "), TEXT(" toi se "), TEXT(" moi a "), TEXT(" toi a "), TEXT(" moi est "), TEXT(" toi est "), TEXT(" moi et "), TEXT(" toi et "), TEXT(" et moi se"), TEXT(" et toi se"), TEXT(" toi n'"), TEXT(" moi n'"), TEXT(" toi s'"), TEXT(" moi s'"), TEXT(" toi raconte") })
+		for (const TCHAR* Bad : { TEXT(" à moi"), TEXT(" à toi"), TEXT(" moi se "), TEXT(" toi se "), TEXT(" moi a "), TEXT(" toi a "), TEXT(" moi est "), TEXT(" toi est "), TEXT(" moi et "), TEXT(" toi et "), TEXT(" et moi se"), TEXT(" et toi se"), TEXT(" toi n'"), TEXT(" moi n'"), TEXT(" toi s'"), TEXT(" moi s'"), TEXT(" toi raconte"), TEXT(" frappé moi"), TEXT(" frappé toi"), TEXT(" menacé moi"), TEXT(" menacé toi"), TEXT(" accusé moi"), TEXT(" accusé toi"), TEXT(" payé moi"), TEXT(" payé toi"), TEXT(" de moi"), TEXT(" de toi.") })
 		{
 			if (Text.Contains(Bad)) { AddError(FString::Printf(TEXT("fait %d cas %d : %s"), t, Case, *Text)); }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp` (modifié)

Une rencontre donne l'occasion d'agir ; un trajet peut croiser un corps.

```diff
--- avant
+++ apres
@@ -268,4 +268,5 @@
 		for (const FBondStep& S : Steps)
 		{
+			if (World.Corpses.Num() > 0) { CorpsesOnTrip(World, MyId, S.Cell, S.In); }   // phase 9
 			TArray<FSimTrip>& List = World.TripsByCell.FindOrAdd(S.Cell);
 			BondPruneTrips(World, List);
@@ -709,4 +710,5 @@
 		HealthOnEncounter(World, Event.Primary, Event.Secondary);
 		TalkOnEncounter(World, Event.Primary, Event.Secondary, FLocationId());   // en chemin : une nouvelle au plus
+		ConflictOnEncounter(World, Event.Primary, Event.Secondary, FLocationId());
 		++World.EncountersMet;
 		++World.CrossingsMet;
@@ -721,4 +723,5 @@
 	HealthOnEncounter(World, Event.Primary, Event.Secondary);
 	TalkOnEncounter(World, Event.Primary, Event.Secondary, Where);
+	ConflictOnEncounter(World, Event.Primary, Event.Secondary, Where);
 	++World.EncountersMet;
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimConflict.cpp` (nouveau fichier)

L'envie, les griefs, la note des actes, la médiation. Et `IsAllowedTarget`, la porte de tout acte violent.

```diff
--- avant
+++ apres
@@ -0,0 +1,651 @@
+#include "Sim/SimConflict.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimBelief.h"
+#include "Sim/SimCouple.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimUtility.h"
+#include "Sim/SimCalendar.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 9A : envie, griefs, escalade. Noms prefixes "Cfl" : uniques dans le build unity.
+namespace
+{
+	constexpr int32 CflOne = 1000;
+	constexpr int32 CflAdult = 16;
+	constexpr int32 CflMaxChoices = 4000;
+
+	int32 CflToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 CflDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max)
+	{
+		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), Use);
+		Key = SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Key, A), B), (uint64)CflToday(World));
+		FSimRandom Rng(Key);
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	uint64 CflKey(const FSimGrievance& G) { return MakeOpinionPairKey(G.Holder, G.Target); }
+	int32 CflLowerKey(const FSimWorld& World, uint64 Key) { return Algo::LowerBoundBy(World.Grievances, Key, [](const FSimGrievance& G) { return CflKey(G); }); }
+	int32 CflLower(const FSimWorld& World, FNpcId Holder, FNpcId Target) { return CflLowerKey(World, MakeOpinionPairKey(Holder, Target)); }
+	int32 CflFirstOf(const FSimWorld& World, FNpcId Holder) { return CflLowerKey(World, (uint64)Holder.Value << 32); }
+
+	int32 CflAxis(const FSimWorld& World, const FNpcRecord& R, EPersonalityAxis Axis) { return PersonalityAt(World, R, Axis); }
+
+	// Maries, ou lies par une frequentation, une vie commune ou une liaison : la regle est large expres.
+	bool CflSpouses(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
+	{
+		if (A.State.Spouse == B.Identity.Id || B.State.Spouse == A.Identity.Id) { return true; }
+		const FSimCourtship* C = World.Courtships.Num() > 0 ? FindCourtship(World, A.Identity.Id) : nullptr;
+		return C && (C->A == B.Identity.Id || C->B == B.Identity.Id);
+	}
+
+	// Chagrin et colere dus a cette personne.
+	int32 CflShock(const FSimWorld& World, const FNpcRecord& R, FNpcId Because)
+	{
+		const FSimMoodRecord* M = FindMood(World, R.Identity.Id);
+		if (!M) { return 0; }
+		int32 Sum = 0;
+		for (const FSimFeeling& F : M->Slots)
+		{
+			if (F.Peak > 0 && F.CauseId == Because.Value && (F.Type == EEmotion::Grief || F.Type == EEmotion::Anger)) { Sum += FeelingIntensity(World, R, F, World.Now); }
+		}
+		return Sum;
+	}
+
+	// Ceux qui dependent de lui : ses enfants de moins de 16 ans sous son toit.
+	int32 CflDependants(const FSimWorld& World, const FNpcRecord& R)
+	{
+		int32 Count = 0;
+		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value))
+		{
+			for (const uint32 C : *Children)
+			{
+				const FNpcRecord* Child = World.FindNpc(FNpcId(C));
+				Count += Child && IsBelievedNpc(World, *Child) && Child->State.Home == R.State.Home && Child->GetAgeYears(World.Now) < CflAdult ? 1 : 0;
+			}
+		}
+		return Count;
+	}
+
+	// Son proche le plus fort, hors la cible. Nul s'il n'a personne.
+	const FNpcRecord* CflFriend(const FSimWorld& World, const FNpcRecord& R, FNpcId Not)
+	{
+		const int32 At = (int32)(&R - World.Population.GetData());
+		if (!World.CloseOfIndex.IsValidIndex(At)) { return nullptr; }
+		for (const FSimLinkRef& L : World.CloseOfIndex[At].Link)
+		{
+			if (!World.Population.IsValidIndex(L.Target)) { continue; }
+			const FNpcRecord& F = World.Population[L.Target];
+			if (F.Identity.Id == Not || !IsSimulatedNpc(F) || F.GetAgeYears(World.Now) < CflAdult) { continue; }
+			return &F;
+		}
+		return nullptr;
+	}
+
+	// Ce que l'on voit de la reussite d'un foyer, par bouche.
+	struct FCflWealth { int32 Harvest = 0, Land = 0, Beasts = 0; };
+	FCflWealth CflWealthOf(const FSimWorld& World, const FSimLocation& Home)
+	{
+		FCflWealth W;
+		const int32 Mouths = FMath::Max(1, (int32)Home.Mouths);
+		if (const FSimParcel* P = FindParcel(World, Home.Id)) { W.Harvest = P->LastHarvest / Mouths; W.Land = P->AreaM2() / Mouths; }
+		if (World.Eco.Team.IsValid()) { W.Beasts = SimStock::Count(Home, World.Eco.Team); }
+		return W;
+	}
+
+	// Le chef de chaque maison, en un seul passage : la meme definition que HouseholdHead.
+	void CflHeads(const FSimWorld& World, TArray<int32>& Out)
+	{
+		TArray<int32> Any;
+		Out.Init(INDEX_NONE, World.Locations.Num());
+		Any.Init(INDEX_NONE, World.Locations.Num());
+		FJobId Land;
+		for (const FSimJobDef& J : World.Jobs) { if (J.bWorksLand) { Land = J.Id; break; } }
+		auto Older = [&World](int32 I, int32 Than) { return Than == INDEX_NONE || World.Population[I].Identity.BirthTime < World.Population[Than].Identity.BirthTime; };
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			const int32 H = (int32)R.State.Home.Value - 1;
+			if (!IsSimulatedNpc(R) || !Any.IsValidIndex(H)) { continue; }
+			if (Older(i, Any[H])) { Any[H] = i; }
+			if (Land.IsValid() && R.State.Job == Land && Older(i, Out[H])) { Out[H] = i; }
+		}
+		for (int32 h = 0; h < Out.Num(); ++h) { if (Out[h] == INDEX_NONE) { Out[h] = Any[h]; } }
+	}
+
+	void CflEnvy(FSimWorld& World)
+	{
+		const FConflictRules& C = World.Conflict;
+		TArray<int32> Heads;
+		CflHeads(World, Heads);
+		for (int32 h = 0; h < Heads.Num(); ++h)
+		{
+			if (Heads[h] == INDEX_NONE || !World.NeighboursOfLocation.IsValidIndex(h)) { continue; }
+			const FNpcRecord& Me = World.Population[Heads[h]];
+			const FSimJobDef* Job = FindJob(World, Me.State.Job);
+			if (!Job || !Job->bWorksLand || Me.GetAgeYears(World.Now) < CflAdult) { continue; }   // un forgeron ne se compare pas a une moisson
+			// Ceux qu'il connait : ses proches d'abord, puis ses voisins. Six maisons au plus.
+			TArray<int32, TInlineAllocator<8>> Homes;
+			auto Add = [&](int32 Home) { if (Home != h && Heads.IsValidIndex(Home) && Heads[Home] != INDEX_NONE && Homes.Num() < C.EnvyHomes) { Homes.AddUnique(Home); } };
+			if (World.CloseOfIndex.IsValidIndex(Heads[h]))
+			{
+				for (const FSimLinkRef& L : World.CloseOfIndex[Heads[h]].Link) { if (World.Population.IsValidIndex(L.Target)) { Add((int32)World.Population[L.Target].State.Home.Value - 1); } }
+			}
+			for (const int32 N : World.NeighboursOfLocation[h]) { Add(N); }
+
+			int8 P[(int32)EPersonalityAxis::Count];
+			for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { P[a] = (int8)CflAxis(World, Me, (EPersonalityAxis)a); }
+			const FCflWealth Mine = CflWealthOf(World, World.Locations[h]);
+			int32 Best = 0;
+			FNpcId BestId;
+			for (const int32 N : Homes)
+			{
+				const FNpcId Other = World.Population[Heads[N]].Identity.Id;
+				const FCflWealth Theirs = CflWealthOf(World, World.Locations[N]);
+				const int32 Opinion = GetOpinion(World, Me.Identity.Id, Other, World.Now);
+				auto One = [&](int32 T, int32 M) { return EnvyFrom(T, M, P[(int32)EPersonalityAxis::Ambition], P[(int32)EPersonalityAxis::Loyalty], Opinion); };
+				const int32 Envy = (2 * One(Theirs.Harvest, Mine.Harvest) + One(Theirs.Land, Mine.Land) + One(Theirs.Beasts, Mine.Beasts)) / 4;   // la moisson se voit le plus
+				if (Envy > Best || (Envy == Best && Envy > 0 && Other.Value < BestId.Value)) { Best = Envy; BestId = Other; }
+			}
+			if (Best < C.EnvyMin) { continue; }
+			const FNpcId Id = Me.Identity.Id;
+			++World.ConflictStats.EnvyRaised;
+			// AddFeeling renforce : on ne donne que ce qui manque pour atteindre cette force.
+			const int32 Level = EmotionLevel(World, Me, EEmotion::Envy);
+			if (Best > Level) { AddFeeling(World, Id, EEmotion::Envy, (Best - Level) * CflOne / FMath::Max(1, CflOne - Level), EFeelingCause::Envied, BestId.Value); }
+			if (EnvySpurs(P, World.Conflict.SpurBias))
+			{
+				++World.ConflictStats.EnvySpur;
+				World.ConflictStats.SpurPeople.Add(Id.Value);
+				BeliefTalk(World, Id, BestId);                   // il va lui demander comment il fait
+			}
+			else
+			{
+				++World.ConflictStats.EnvySour;
+				World.ConflictStats.SourPeople.Add(Id.Value);
+				MergeOpinion(World, Id, BestId, EOpinionReason::Envy, -1, C.SourOpinionCap, 2 * SimTime::Year);
+				AddGrievance(World, Id, BestId, EGrievanceCause::Envy, C.SourPerMonth);
+			}
+		}
+	}
+
+	// Il en dit du mal a ses proches. Une opinion, pas un fait : il ne raconte aucun acte.
+	void CflSlander(FSimWorld& World, const FNpcRecord& Holder, FNpcId Target)
+	{
+		const FConflictRules& C = World.Conflict;
+		const int32 At = (int32)(&Holder - World.Population.GetData());
+		if (!World.CloseOfIndex.IsValidIndex(At)) { return; }
+		TArray<FNpcId, TInlineAllocator<4>> To;
+		for (const FSimLinkRef& L : World.CloseOfIndex[At].Link)
+		{
+			if (!World.Population.IsValidIndex(L.Target) || To.Num() >= C.SlanderListeners) { continue; }
+			const FNpcRecord& F = World.Population[L.Target];
+			if (F.Identity.Id == Target || F.State.Home == Holder.State.Home || !IsSimulatedNpc(F) || F.State.Spouse == Target) { continue; }
+			To.Add(F.Identity.Id);
+		}
+		const FNpcId Me = Holder.Identity.Id;                    // MergeOpinion peut deplacer les liens : on a deja la liste
+		for (const FNpcId Listener : To)
+		{
+			const int32 Delta = C.SlanderOpinion * TrustPerMille(World, Listener, Me) / CflOne;
+			if (Delta > 0) { MergeOpinion(World, Listener, Target, EOpinionReason::Slander, -Delta, C.SlanderCap, (FSimTime)C.SlanderDays * SimTime::Day); }
+		}
+	}
+
+	// La menace, face a face. La cible compare ceder, repondre, ignorer.
+	void CflThreaten(FSimWorld& World, int32 Row)
+	{
+		const FConflictRules& C = World.Conflict;
+		const FSimGrievance G = World.Grievances[Row];
+		const FNpcRecord* H = World.FindNpc(G.Holder);
+		const FNpcRecord* T = World.FindNpc(G.Target);
+		if (!H || !T) { return; }
+		const int32 Courage = CflAxis(World, *T, EPersonalityAxis::Courage), Anger = CflAxis(World, *T, EPersonalityAxis::Aggressiveness);
+		const int32 Fear = FMath::Clamp(350 + (CflAxis(World, *H, EPersonalityAxis::Aggressiveness) - Courage) * 3 / 2, C.ThreatFearMin, C.ThreatFearMax);
+		const int32 Yield = Fear + 2 * GetOpinion(World, G.Target, G.Holder, World.Now), Reply = 250 + 2 * Anger + 2 * Courage, Ignore = 300 + CflAxis(World, *T, EPersonalityAxis::Discipline);
+		AddFeeling(World, G.Target, EEmotion::Fear, Fear, EFeelingCause::Threatened, G.Holder.Value);
+		WitnessFact(World, G.Target, EFactType::Threatened, G.Holder, G.Target.Value);
+		if (Yield >= Reply && Yield >= Ignore)
+		{
+			++World.ConflictStats.ThreatYield;                   // des excuses, un pas en arriere : l'autre a obtenu quelque chose
+			World.Grievances[Row].Force = (int16)(G.Force - G.Force * C.ThreatYieldPerMille / CflOne);
+		}
+		else if (Reply >= Ignore)
+		{
+			++World.ConflictStats.ThreatReply;
+			AddGrievance(World, G.Target, G.Holder, EGrievanceCause::Threat, C.ThreatForce);   // peut deplacer les lignes : en dernier
+		}
+		else { ++World.ConflictStats.ThreatIgnored; }
+	}
+
+	// Un ancien que les deux respectent : parmi les proches de l'un et de l'autre.
+	const FNpcRecord* CflMediator(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
+	{
+		const FNpcRecord* Best = nullptr;
+		int32 BestOpinion = 0;
+		for (int32 Side = 0; Side < 2; ++Side)
+		{
+			const int32 At = (int32)((Side == 0 ? &A : &B) - World.Population.GetData());
+			if (!World.LinksOfIndex.IsValidIndex(At)) { continue; }
+			for (const FSimLinkRef& L : World.LinksOfIndex[At])
+			{
+				if (!World.Population.IsValidIndex(L.Target)) { continue; }
+				const FNpcRecord& M = World.Population[L.Target];
+				if (&M == &A || &M == &B || !IsSimulatedNpc(M) || M.GetAgeYears(World.Now) < World.Conflict.MediatorAge) { continue; }
+				const int32 Both = FMath::Min(GetOpinion(World, A.Identity.Id, M.Identity.Id, World.Now), GetOpinion(World, B.Identity.Id, M.Identity.Id, World.Now));
+				if (Both < World.Conflict.MediatorOpinion) { continue; }
+				if (!Best || Both > BestOpinion || (Both == BestOpinion && M.Identity.Id.Value < Best->Identity.Id.Value)) { Best = &M; BestOpinion = Both; }
+			}
+		}
+		return Best;
+	}
+
+	// Personne d'autre autour d'eux ? En chemin, ils sont seuls.
+	bool CflAlone(const FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
+	{
+		const int32 L = (int32)Where.Value - 1;
+		if (!Where.IsValid() || !World.OccupantsOfLocation.IsValidIndex(L)) { return true; }
+		for (const FSimOccupant& O : World.OccupantsOfLocation[L])
+		{
+			if (O.Id == A || O.Id == B || !World.Population.IsValidIndex(O.Index)) { continue; }
+			const FNpcRecord& X = World.Population[O.Index];
+			if (IsSharingPlace(X, Where, World.Now) && X.State.Activity.Arrive <= World.Now) { return false; }
+		}
+		return true;
+	}
+
+	void CflMediate(FSimWorld& World, int32 Row)
+	{
+		FSimGrievance& G = World.Grievances[Row];
+		const FNpcRecord* H = World.FindNpc(G.Holder);
+		const FNpcRecord* T = World.FindNpc(G.Target);
+		const FNpcRecord* M = H && T ? CflMediator(World, *H, *T) : nullptr;
+		// L'autre vient-il ? Un homme agressif, ou qui le deteste, refuse ; le respect du mediateur compte double.
+		const bool bAccepts = M && 2 * GetOpinion(World, G.Target, M->Identity.Id, World.Now) + GetOpinion(World, G.Target, G.Holder, World.Now)
+			>= CflAxis(World, *T, EPersonalityAxis::Aggressiveness);
+		if (!bAccepts) { ++World.ConflictStats.MediationFailed; return; }
+		++World.ConflictStats.Mediated;
+		G.Force = (int16)(G.Force / 2);
+		G.Stage = FMath::Min<uint8>(G.Stage, 1);
+		const int32 Back = CflLower(World, G.Target, G.Holder);  // l'autre aussi, s'il en voulait
+		if (World.Grievances.IsValidIndex(Back) && World.Grievances[Back].Holder == G.Target && World.Grievances[Back].Target == G.Holder)
+		{
+			World.Grievances[Back].Force = (int16)(World.Grievances[Back].Force / 2);
+		}
+	}
+
+	void CflDecide(FSimWorld& World, int32 Row)
+	{
+		const FConflictRules& C = World.Conflict;
+		FSimGrievance& G = World.Grievances[Row];
+		const FNpcRecord* H = World.FindNpc(G.Holder);
+		const FNpcRecord* T = World.FindNpc(G.Target);
+		if (!H || !T) { return; }
+		const bool bMissed = G.Has(GrievanceBit::Pending);
+		if (bMissed) { ++World.ConflictStats.Lost; }   // l'occasion n'est pas venue : il y repense a neuf
+		G.Clear(GrievanceBit::Pending | GrievanceBit::Avoids);
+
+		// Il en parle a son meilleur ami, qui le calme ou l'attise.
+		if (CflDraw(World, 1, G.Holder.Value, G.Target.Value, 999) < C.ConfidePerMille)
+		{
+			if (const FNpcRecord* F = CflFriend(World, *H, G.Target))
+			{
+				if (CflAxis(World, *F, EPersonalityAxis::Aggressiveness) >= C.FriendAggressive)
+				{
+					G.Force = (int16)FMath::Min(CflOne, G.Force + G.Force * C.StirPerMille / CflOne);
+					++World.ConflictStats.Stirred;
+				}
+				else
+				{
+					const int32 Calm = C.CalmMin + (C.CalmMax - C.CalmMin) * TrustPerMille(World, G.Holder, F->Identity.Id) / CflOne;
+					G.Force = (int16)(G.Force - G.Force * Calm / CflOne);
+					++World.ConflictStats.Calmed;
+				}
+			}
+		}
+		if (G.Force < C.StageForce[1]) { return; }
+
+		const FSimConflictChoice Choice = WeighConflict(World, G);
+		if (World.ConflictStats.Choices.Num() >= CflMaxChoices) { World.ConflictStats.Choices.RemoveAt(0, CflMaxChoices / 2); }
+		World.ConflictStats.Choices.Add(Choice);
+		switch (Choice.Act)
+		{
+		case EConflictAct::None:    break;
+		case EConflictAct::Mediate: ++World.ConflictStats.Acts[(int32)EConflictAct::Mediate]; CflMediate(World, Row); break;
+		case EConflictAct::Avoid:   ++World.ConflictStats.Acts[(int32)EConflictAct::Avoid]; G.Set(GrievanceBit::Avoids); break;
+		case EConflictAct::Slander:
+			++World.ConflictStats.Acts[(int32)EConflictAct::Slander];
+			G.Stage = FMath::Max<uint8>(G.Stage, 1);
+			G.LastDay = CflToday(World);
+			CflSlander(World, *H, G.Target);
+			break;
+		case EConflictAct::Sabotage:
+			// La nuit, sans rencontre : il n'a besoin de personne.
+			++World.ConflictStats.Acts[(int32)EConflictAct::Sabotage];
+			G.Stage = FMath::Max<uint8>(G.Stage, 3);
+			G.LastDay = CflToday(World);
+			ExecuteSabotage(World, G.Holder, G.Target);          // n'ajoute aucun grief : G reste valide
+			break;
+		case EConflictAct::Threaten:
+			if (!bMissed) { G.Set((int32)Choice.Act > (int32)G.Stage ? GrievanceBit::Next : GrievanceBit::Again); break; }
+			// Un mois sans le croiser seul : il va le trouver.
+			G.Stage = FMath::Max<uint8>(G.Stage, 2);
+			G.LastDay = CflToday(World);
+			++World.ConflictStats.Acts[(int32)EConflictAct::Threaten];
+			CflThreaten(World, Row);                             // G n'est plus valide apres
+			break;
+		case EConflictAct::Murder: StartPlot(World, G.Holder, G.Target, (uint8)G.Cause()); break;   // les paliers comptent a l'acte, pas au projet
+		default: G.Set((int32)Choice.Act > (int32)G.Stage ? GrievanceBit::Next : GrievanceBit::Again); break;   // il faut une occasion
+		}
+	}
+}
+
+bool ConflictOn(const FSimWorld& World) { return World.Conflict.bEnabled && World.bDailyLifeEnabled && World.Bond.bEnabled && World.Emotion.bEnabled; }
+
+bool IsAllowedTarget(const FSimWorld& World, FNpcId Author, FNpcId Target, EViolenceKind Kind)
+{
+	if (Author == Target || (int32)Kind >= (int32)EViolenceKind::Count) { return false; }         // jamais contre soi
+	const FNpcRecord* A = World.FindNpc(Author);
+	const FNpcRecord* T = World.FindNpc(Target);
+	if (!A || !T || !A->State.bAlive || !T->State.bAlive) { return false; }
+	if (A->GetAgeYears(World.Now) < CflAdult || T->GetAgeYears(World.Now) < CflAdult) { return false; }
+	if (CflSpouses(World, *A, *T)) { return false; }
+	const bool bPlayer = T->Identity.Kind != ENpcKind::Npc;
+	return !(bPlayer && (Kind == EViolenceKind::Imprison || Kind == EViolenceKind::Torture || Kind == EViolenceKind::Execute));
+}
+
+const FSimGrievance* FindGrievance(const FSimWorld& World, FNpcId Holder, FNpcId Target)
+{
+	const int32 At = CflLower(World, Holder, Target);
+	return World.Grievances.IsValidIndex(At) && World.Grievances[At].Holder == Holder && World.Grievances[At].Target == Target ? &World.Grievances[At] : nullptr;
+}
+
+void AddGrievance(FSimWorld& World, FNpcId Holder, FNpcId Target, EGrievanceCause Cause, int32 Amount)
+{
+	if (!ConflictOn(World) || Amount <= 0 || Holder == Target) { return; }
+	const FNpcRecord* H = World.FindNpc(Holder);
+	const FNpcRecord* T = World.FindNpc(Target);
+	if (!H || !T || !IsSimulatedNpc(*H) || !IsBelievedAlive(World, *T)) { return; }
+	if (H->GetAgeYears(World.Now) < CflAdult || T->GetAgeYears(World.Now) < CflAdult || CflSpouses(World, *H, *T)) { return; }
+	++World.ConflictStats.Raised[(int32)Cause];
+	const int32 At = CflLower(World, Holder, Target);
+	if (!World.Grievances.IsValidIndex(At) || World.Grievances[At].Holder != Holder || World.Grievances[At].Target != Target)
+	{
+		FSimGrievance G;
+		G.Holder = Holder;
+		G.Target = Target;
+		G.LastDay = CflToday(World);
+		G.Force = (int16)FMath::Min(Amount, CflOne);
+		G.CauseBits = (uint8)Cause;
+		World.Grievances.Insert(G, At);
+		return;
+	}
+	FSimGrievance& G = World.Grievances[At];
+	if (Amount > G.Force || (G.Cause() == EGrievanceCause::Envy && Cause != EGrievanceCause::Envy)) { G.Clear(GrievanceBit::CauseMask); G.Set((uint8)Cause); }
+	G.Force = (int16)FMath::Min(CflOne, G.Force + Amount);
+}
+
+int32 EnvyFrom(int32 Theirs, int32 Mine, int32 Ambition, int32 Loyalty, int32 Opinion)
+{
+	const int64 Gap = FMath::Clamp<int64>(((int64)Theirs - Mine) * CflOne / FMath::Max(1, Mine), 0, CflOne);
+	return (int32)FMath::Clamp<int64>(Gap * (CflOne + 3 * Ambition - 2 * Loyalty) / CflOne * (CflOne - 5 * FMath::Max(0, Opinion)) / CflOne, 0, CflOne);
+}
+
+bool EnvySpurs(const int8* P, int32 Bias)
+{
+	const int32 Spur = SimUtility::PersonalityWeight(P[(int32)EPersonalityAxis::Ambition]) + SimUtility::PersonalityWeight(P[(int32)EPersonalityAxis::Discipline]);
+	const int32 Sour = SimUtility::PersonalityWeight(P[(int32)EPersonalityAxis::Aggressiveness]) + SimUtility::PersonalityWeight((int8)-P[(int32)EPersonalityAxis::Honesty]);
+	return Spur + Bias >= Sour;
+}
+
+int32 EnvyZealPerMille(const FSimWorld& World, const int8* P, int32 EnvyLevel)
+{
+	if (EnvyLevel <= 0 || !ConflictOn(World) || !EnvySpurs(P, World.Conflict.SpurBias)) { return CflOne; }
+	return CflOne + World.Conflict.SpurWorkPerMille * EnvyLevel / CflOne;
+}
+
+FSimConflictChoice WeighConflict(const FSimWorld& World, const FSimGrievance& G)
+{
+	const FConflictRules& C = World.Conflict;
+	FSimConflictChoice Out;
+	Out.Holder = G.Holder;
+	Out.Target = G.Target;
+	Out.Day = CflToday(World);
+	Out.Force = G.Force;
+	const FNpcRecord* H = World.FindNpc(G.Holder);
+	const FNpcRecord* T = World.FindNpc(G.Target);
+	if (!H || !T || G.Force < C.StageForce[1]) { return Out; }
+
+	const int32 Aggressive = CflAxis(World, *H, EPersonalityAxis::Aggressiveness), Sociable = CflAxis(World, *H, EPersonalityAxis::Sociability);
+	const int32 Opinion = GetOpinion(World, G.Holder, G.Target, World.Now);
+	Out.Mediate = 120 + G.Force / 5 + CflAxis(World, *H, EPersonalityAxis::Loyalty) + Sociable - Aggressive;
+	Out.Avoid = 150 + G.Force / 6 - CflAxis(World, *H, EPersonalityAxis::Courage) - Sociable - Opinion / 2;
+	Out.Nothing = 150 + CflAxis(World, *H, EPersonalityAxis::Discipline) + Opinion;
+
+	// La plus haute etape a laquelle il peut penser : la suivante s'il a essaye celle d'avant il y a un mois, toutes apres un choc.
+	Out.bShock = G.Cause() != EGrievanceCause::Envy && CflShock(World, *H, G.Target) >= C.ShockForce;
+	int32 Stage = G.Stage;
+	if (Out.bShock) { while (Stage < 5 && G.Force >= C.StageForce[Stage + 1]) { ++Stage; } }
+	else if (Stage < 5 && G.Force >= C.StageForce[Stage + 1] && (Stage == 0 || Out.Day - G.LastDay >= C.StageWaitDays)) { ++Stage; }
+	if (Stage == 5 && G.Cause() == EGrievanceCause::Envy) { Stage = 4; }    // pour tuer, il faut autre chose qu'une envie
+	Stage = FMath::Min(Stage, C.MaxStage);
+
+	const FNpcRecord* Friend = CflFriend(World, *H, G.Target);
+	const int32 FriendCalm = Friend && CflAxis(World, *Friend, EPersonalityAxis::Aggressiveness) < C.FriendAggressive ? 300 * TrustPerMille(World, G.Holder, Friend->Identity.Id) / CflOne : 0;
+	const int32 Virtue = ValueAt(World, *H, ESimValue::Honour) + ValueAt(World, *H, ESimValue::Faith);
+	const int32 Children = FMath::Min(C.DependantMax, C.DependantWeight * CflDependants(World, *H));
+	const int32 Best = FMath::Max3(Out.Mediate, Out.Avoid, Out.Nothing);
+	const int32 Bar = FMath::Max(0, Best) * (CflOne + World.Mind.SwitchMargin) / CflOne;
+
+	// L'etape nouvelle d'abord ; s'il la refuse, refaire la derniere.
+	for (int32 S = Stage; S >= FMath::Max(1, (int32)G.Stage); --S)
+	{
+		Out.Tried = (EConflictAct)S;
+		Out.Gain = G.Cause() == EGrievanceCause::Land && S >= 2 ? FMath::Clamp(3 * ValueAt(World, *H, ESimValue::Money), 0, C.LandGainMax) : 0;
+		Out.Attraction = G.Force * SimUtility::PersonalityWeight((int8)Aggressive) / CflOne + Out.Gain;
+		Out.Morale = C.StageGravity[S] * Virtue / 200;
+		// Medire n'est puni par personne : ni peur, ni souci des siens.
+		Out.Fear = S >= 2 ? C.FearOfPunishment * C.StageRisk[S] / CflOne : 0;
+		Out.Dependants = S >= 2 ? Children : 0;
+		Out.Calm = FriendCalm * S / 5;
+		const EViolenceKind Kind = S == 5 ? EViolenceKind::Kill : S == 4 ? EViolenceKind::Assault : EViolenceKind::Threat;
+		if (Out.Attraction - Out.Morale - Out.Fear - Out.Dependants - Out.Calm > Bar && (S < 2 || IsAllowedTarget(World, G.Holder, G.Target, Kind)))
+		{
+			Out.Act = (EConflictAct)S;
+			return Out;
+		}
+	}
+	Out.Act = Best == Out.Nothing ? EConflictAct::None : Best == Out.Avoid ? EConflictAct::Avoid : EConflictAct::Mediate;
+	return Out;
+}
+
+void ConflictVillageDay(FSimWorld& World)
+{
+	if (!ConflictOn(World) || SimCalendar::ToDate(World.Now).DayOfMonth != 1) { return; }
+	const FConflictRules& C = World.Conflict;
+	CflEnvy(World);
+	for (FSimGrievance& G : World.Grievances)
+	{
+		const int32 Fade = G.Has(GrievanceBit::Avoids) ? C.FadeAvoidPerMille : C.FadePerMille;
+		G.Force = (int16)FMath::Max(0, G.Force - FMath::Max(1, G.Force * Fade / CflOne));
+	}
+	World.Grievances.RemoveAll([&World, &C](const FSimGrievance& G)
+	{
+		const FNpcRecord* H = World.FindNpc(G.Holder);
+		const FNpcRecord* T = World.FindNpc(G.Target);
+		return G.Force < C.ForgetBelow || !H || !T || !IsSimulatedNpc(*H) || !IsBelievedAlive(World, *T) || CflSpouses(World, *H, *T);
+	});
+	// Un acte peut faire naitre d'autres griefs : on parcourt une copie des paires, jamais des positions.
+	TArray<uint64> Keys;
+	for (const FSimGrievance& G : World.Grievances) { if (G.Force >= C.StageForce[1]) { Keys.Add(CflKey(G)); } }
+	for (const uint64 Key : Keys)
+	{
+		const int32 At = CflLowerKey(World, Key);
+		if (World.Grievances.IsValidIndex(At) && CflKey(World.Grievances[At]) == Key) { CflDecide(World, At); }
+	}
+}
+
+void ConflictOnEncounter(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
+{
+	if (!ConflictOn(World) || TavernBlows(World, A, B, Where) || World.Grievances.Num() == 0) { return; }
+	for (int32 Side = 0; Side < 2; ++Side)
+	{
+		const FNpcId Holder = Side == 0 ? A : B, Target = Side == 0 ? B : A;
+		const int32 At = CflLower(World, Holder, Target);
+		if (!World.Grievances.IsValidIndex(At) || World.Grievances[At].Holder != Holder || World.Grievances[At].Target != Target) { continue; }
+		FSimGrievance& G = World.Grievances[At];
+		if (!G.Has(GrievanceBit::Pending)) { continue; }
+		const int32 Act = FMath::Min(5, (int32)G.Stage + (G.Has(GrievanceBit::Next) ? 1 : 0));
+		if (Act == (int32)EConflictAct::Assault)                  // devant tout le monde ou non : la colere ne choisit pas
+		{
+			G.Clear(GrievanceBit::Pending);
+			G.Stage = FMath::Max<uint8>(G.Stage, 4);
+			G.LastDay = CflToday(World);
+			++World.ConflictStats.Acts[(int32)EConflictAct::Assault];
+			ExecuteBrawl(World, Holder, Target, Where);         // G n'est plus valide apres
+			return;
+		}
+		if (Act != (int32)EConflictAct::Threaten || !CflAlone(World, A, B, Where)) { continue; }   // pas devant tout le monde : une autre fois
+		G.Clear(GrievanceBit::Pending);
+		if (!IsAllowedTarget(World, Holder, Target, EViolenceKind::Threat)) { ++World.ConflictStats.Refused; continue; }
+		G.Stage = FMath::Max<uint8>(G.Stage, 2);
+		G.LastDay = CflToday(World);
+		++World.ConflictStats.Acts[(int32)EConflictAct::Threaten];
+		CflThreaten(World, At);
+		return;
+	}
+}
+
+void ConflictOnLandLost(FSimWorld& World, FNpcId Loser, FNpcId Winner)
+{
+	if (!ConflictOn(World) || !Loser.IsValid() || !Winner.IsValid()) { return; }
+	AddFeeling(World, Loser, EEmotion::Envy, World.Conflict.EnvyLoss, EFeelingCause::Envied, Winner.Value);
+	AddGrievance(World, Loser, Winner, EGrievanceCause::Land, World.Conflict.LandForce);
+}
+
+void ConflictOnRival(FSimWorld& World, FNpcId Betrayed, FNpcId Rival)
+{
+	AddGrievance(World, Betrayed, Rival, EGrievanceCause::Love, World.Conflict.LoveForce);
+}
+
+void ConflictOnMarriage(FSimWorld& World, FNpcId A, FNpcId B)
+{
+	if (!ConflictOn(World)) { return; }
+	// Quelqu'un pleure encore l'un des maries : l'autre est son rival.
+	struct FRival { FNpcId Who, Rival; };
+	TArray<FRival, TInlineAllocator<4>> Rivals;
+	for (const FSimMoodRecord& M : World.Moods)
+	{
+		if (M.Npc == A || M.Npc == B) { continue; }
+		for (const FSimFeeling& F : M.Slots)
+		{
+			if (F.Peak == 0 || F.Cause != EFeelingCause::LoveLost || (F.CauseId != A.Value && F.CauseId != B.Value)) { continue; }
+			Rivals.Add({ M.Npc, F.CauseId == A.Value ? B : A });
+			break;
+		}
+	}
+	for (const FRival& R : Rivals)
+	{
+		AddFeeling(World, R.Who, EEmotion::Envy, World.Conflict.EnvyLoss, EFeelingCause::Envied, R.Rival.Value);
+		AddGrievance(World, R.Who, R.Rival, EGrievanceCause::Love, World.Conflict.LoveForce);
+	}
+}
+
+void ConflictOnInheritance(FSimWorld& World, FNpcId Loser, FNpcId Winner)
+{
+	if (!ConflictOn(World)) { return; }
+	AddFeeling(World, Loser, EEmotion::Envy, World.Conflict.EnvyLoss, EFeelingCause::Envied, Winner.Value);
+	AddGrievance(World, Loser, Winner, EGrievanceCause::Inheritance, World.Conflict.LandForce);
+}
+
+int32 ConflictPlacePerMille(const FSimWorld& World, FNpcId Id, FLocationId Where)
+{
+	if (World.Grievances.Num() == 0 || !Where.IsValid() || !ConflictOn(World)) { return CflOne; }
+	for (int32 i = CflFirstOf(World, Id); i < World.Grievances.Num() && World.Grievances[i].Holder == Id; ++i)
+	{
+		if (!World.Grievances[i].Has(GrievanceBit::Avoids)) { continue; }
+		const FNpcRecord* T = World.FindNpc(World.Grievances[i].Target);
+		if (T && T->State.bAlive && T->State.Activity.Location == Where) { return World.Conflict.AvoidPlacePerMille; }
+	}
+	return CflOne;
+}
+
+bool ValidateConflicts(const FSimWorld& World, FString& OutError)
+{
+	for (int32 i = 0; i < World.Grievances.Num(); ++i)
+	{
+		const FSimGrievance& G = World.Grievances[i];
+		if ((i > 0 && CflKey(World.Grievances[i - 1]) >= CflKey(G)) || G.Force < 0 || G.Force > CflOne || G.Stage > 5 || G.Holder == G.Target
+			|| !World.FindNpc(G.Holder) || !World.FindNpc(G.Target) || G.Cause() == EGrievanceCause::None || (int32)G.Cause() >= (int32)EGrievanceCause::Count)
+		{
+			OutError = FString::Printf(TEXT("Griefs : ligne %d fausse (%u envers %u, force %d, etape %d)"), i, G.Holder.Value, G.Target.Value, (int32)G.Force, (int32)G.Stage);
+			return false;
+		}
+	}
+	return true;
+}
+
+const TCHAR* GrievanceCauseName(EGrievanceCause Cause)
+{
+	static const TCHAR* Names[] = { TEXT("rien"), TEXT("envie"), TEXT("terre perdue"), TEXT("vol"), TEXT("rival en amour"), TEXT("coups"), TEXT("sabotage"),
+		TEXT("proche tue"), TEXT("menace"), TEXT("heritage"), TEXT("commande") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EGrievanceCause::Count, "un nom par cause");
+	return (int32)Cause < (int32)EGrievanceCause::Count ? Names[(int32)Cause] : TEXT("?");
+}
+
+const TCHAR* ConflictActName(EConflictAct Act)
+{
+	static const TCHAR* Names[] = { TEXT("ne rien faire"), TEXT("medire"), TEXT("menacer"), TEXT("saboter"), TEXT("agresser"), TEXT("tuer"), TEXT("chercher un mediateur"), TEXT("eviter") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EConflictAct::Count, "un nom par acte");
+	return (int32)Act < (int32)EConflictAct::Count ? Names[(int32)Act] : TEXT("?");
+}
+
+FString DescribeConflicts(const FSimWorld& World)
+{
+	const FConflictStats& S = World.ConflictStats;
+	if (!World.Conflict.bEnabled) { return TEXT("Conflits : coupes"); }
+	int32 ByStage[6] = {};
+	for (const FSimGrievance& G : World.Grievances) { ++ByStage[FMath::Min<int32>(G.Stage, 5)]; }
+	FString Text = FString::Printf(TEXT("Conflits : %d griefs (16 octets chacun), etapes 0 a 5 : %d %d %d %d %d %d ; envies : %lld, dont %lld en elan (%d pour cent) et %lld aigries, soit %d personnes en elan et %d aigries\n  Griefs nes de :"),
+		World.Grievances.Num(), ByStage[0], ByStage[1], ByStage[2], ByStage[3], ByStage[4], ByStage[5], (long long)S.EnvyRaised, (long long)S.EnvySpur,
+		(int32)(S.EnvyRaised > 0 ? S.EnvySpur * 100 / S.EnvyRaised : 0), (long long)S.EnvySour, S.SpurPeople.Num(), S.SourPeople.Num());
+	for (int32 c = 1; c < (int32)EGrievanceCause::Count; ++c) { if (S.Raised[c] > 0) { Text += FString::Printf(TEXT(" %s %lld ;"), GrievanceCauseName((EGrievanceCause)c), (long long)S.Raised[c]); } }
+	Text += TEXT("\n  Actes :");
+	for (int32 a = 1; a < (int32)EConflictAct::Count; ++a) { Text += FString::Printf(TEXT(" %s %lld ;"), ConflictActName((EConflictAct)a), (long long)S.Acts[a]); }
+	Text += FString::Printf(TEXT("\n  Calmes par un ami %lld, attises %lld ; mediations reussies %lld, refusees %lld ; menaces : cede %lld, repond %lld, ignore %lld ; occasions manquees %lld ; interdits %lld"),
+		(long long)S.Calmed, (long long)S.Stirred, (long long)S.Mediated, (long long)S.MediationFailed, (long long)S.ThreatYield, (long long)S.ThreatReply,
+		(long long)S.ThreatIgnored, (long long)S.Lost, (long long)S.Refused);
+	return Text;
+}
+
+FString FormatConflictSheet(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R) { return FString(); }
+	int8 P[(int32)EPersonalityAxis::Count];
+	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { P[a] = (int8)CflAxis(World, *R, (EPersonalityAxis)a); }
+	FString Text = FString::Printf(TEXT("  Conflits : envie %d, qui %s ; griefs :"), EmotionLevel(World, *R, EEmotion::Envy), EnvySpurs(P, World.Conflict.SpurBias) ? TEXT("le fait travailler") : TEXT("l'aigrit"));
+	bool bAny = false;
+	for (int32 i = CflFirstOf(World, Id); i < World.Grievances.Num() && World.Grievances[i].Holder == Id; ++i)
+	{
+		const FSimGrievance& G = World.Grievances[i];
+		bAny = true;
+		Text += FString::Printf(TEXT("\n    envers %u : force %d (%s), etape %d%s%s"), G.Target.Value, (int32)G.Force, GrievanceCauseName(G.Cause()), (int32)G.Stage,
+			G.Has(GrievanceBit::Avoids) ? TEXT(", il l'evite") : TEXT(""), G.Has(GrievanceBit::Pending) ? TEXT(", il attend l'occasion") : TEXT(""));
+		const FSimConflictChoice C = WeighConflict(World, G);
+		if (C.Tried != EConflictAct::None)
+		{
+			Text += FString::Printf(TEXT("\n      %s : attrait %d (gain %d) contre morale %d, peine crainte %d, enfants %d, proches %d ; mediateur %d, eviter %d, rien %d => %s"),
+				ConflictActName(C.Tried), C.Attraction, C.Gain, C.Morale, C.Fear, C.Dependants, C.Calm, C.Mediate, C.Avoid, C.Nothing, ConflictActName(C.Act));
+		}
+	}
+	return bAny ? Text : Text + TEXT(" aucun");
+}
+
+FArchive& operator<<(FArchive& Ar, FSimGrievance& G)
+{
+	Ar << G.Holder; Ar << G.Target; Ar << G.LastDay; Ar << G.Force; Ar << G.Stage; Ar << G.CauseBits;
+	return Ar;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCouple.cpp` (modifié)

Un mort que personne n'a trouvé est encore attendu : son couple ne se défait pas.

```diff
--- avant
+++ apres
@@ -27,5 +27,5 @@
 	{
 		const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
-		return S && S->State.bAlive;
+		return S && IsBelievedAlive(World, *S);
 	}
 
@@ -375,4 +375,5 @@
 		const FNpcRecord* A = World.FindNpc(C.A);
 		const FNpcRecord* B = World.FindNpc(C.B);
+		if (A && B && World.HiddenDeaths.Num() > 0 && (IsDeathHidden(World, C.A) || IsDeathHidden(World, C.B))) { return; }   // phase 9 : l'autre attend encore
 		if (!A || !B || !IsSimulatedNpc(*A) || !IsSimulatedNpc(*B) || CplHasLivingSpouse(World, *A) || CplHasLivingSpouse(World, *B))
 		{
@@ -493,4 +494,5 @@
 			const FNpcRecord* R = World.FindNpc(S.Npc);
 			const FNpcRecord* O = World.FindNpc(S.Other);
+			if (O && World.HiddenDeaths.Num() > 0 && IsDeathHidden(World, S.Other)) { continue; }   // phase 9 : il le croit vivant
 			if (!R || !O || !IsSimulatedNpc(*R) || !IsSimulatedNpc(*O) || R->State.Spouse != S.Other) { CplRemoveStrain(World, S.Npc); continue; }
 			if (S.Stage == (uint8)EStrainStage::Strained)
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCrimeTruth.cpp` (nouveau fichier)

Le livre fermé : écrit par l'acte, lu par le debug et les tests.

```diff
--- avant
+++ apres
@@ -0,0 +1,70 @@
+#include "Sim/SimCrimeTruth.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimArchive.h"
+#include "Algo/BinarySearch.h"
+
+uint32 FCrimeTruth::Record(FSimWorld& World, FSimCrime Crime)
+{
+	Crime.Id = ++World.Crimes.LastId;
+	Crime.Minute = (int32)(World.Now / 60);
+	World.Crimes.Rows.Add(Crime);
+	return Crime.Id;
+}
+
+const TArray<FSimCrime>& FCrimeTruth::Rows(const FSimWorld& World) { return World.Crimes.Rows; }
+TArray<FSimCrime>& FCrimeTruth::MutableRows(FSimWorld& World) { return World.Crimes.Rows; }
+
+int32 FCrimeTruth::ThiefCount(const FSimWorld& World, FNpcId Npc)
+{
+	const TArray<FSimThiefHabit>& H = World.Crimes.Habits;
+	const int32 At = Algo::LowerBoundBy(H, Npc.Value, [](const FSimThiefHabit& X) { return X.Npc.Value; });
+	return H.IsValidIndex(At) && H[At].Npc == Npc ? H[At].Count : 0;
+}
+
+int32 FCrimeTruth::ThiefLastDay(const FSimWorld& World, FNpcId Npc)
+{
+	const TArray<FSimThiefHabit>& H = World.Crimes.Habits;
+	const int32 At = Algo::LowerBoundBy(H, Npc.Value, [](const FSimThiefHabit& X) { return X.Npc.Value; });
+	return H.IsValidIndex(At) && H[At].Npc == Npc ? H[At].LastDay : MIN_int32 / 2;
+}
+
+void FCrimeTruth::ThiefSucceeded(FSimWorld& World, FNpcId Npc)
+{
+	TArray<FSimThiefHabit>& H = World.Crimes.Habits;
+	const int32 At = Algo::LowerBoundBy(H, Npc.Value, [](const FSimThiefHabit& X) { return X.Npc.Value; });
+	if (!H.IsValidIndex(At) || H[At].Npc != Npc) { FSimThiefHabit New; New.Npc = Npc; H.Insert(New, At); }
+	++H[At].Count;
+	H[At].LastDay = (int32)(World.Now / SimTime::Day);
+}
+
+static FArchive& operator<<(FArchive& Ar, FSimCrime& C)
+{
+	Ar << C.Id; Ar << C.Author; Ar << C.Helper; Ar << C.Victim; Ar << C.Where; Ar << C.Minute; Ar << C.Amount; SimArchive::SerializeName(Ar, C.Good); Ar << C.Kind; Ar << C.Cause;
+	return Ar;
+}
+static FArchive& operator<<(FArchive& Ar, FSimThiefHabit& H) { return Ar << H.Npc << H.LastDay << H.Count; }
+
+void FCrimeTruth::Serialize(FArchive& Ar, FSimCrimeBook& Book) { Ar << Book.Rows; Ar << Book.Habits; Ar << Book.LastId; }
+FArchive& operator<<(FArchive& Ar, FSimCrimeBook& Book) { FCrimeTruth::Serialize(Ar, Book); return Ar; }
+
+const TCHAR* CrimeKindName(ECrimeKind Kind)
+{
+	static const TCHAR* Names[] = { TEXT("?"), TEXT("vol"), TEXT("sabotage"), TEXT("incendie"), TEXT("agression"), TEXT("meurtre") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)ECrimeKind::Count, "un nom par crime");
+	return (int32)Kind < (int32)ECrimeKind::Count ? Names[(int32)Kind] : TEXT("?");
+}
+
+FString FCrimeTruth::Describe(const FSimWorld& World, int32 MaxLines)
+{
+	int32 ByKind[(int32)ECrimeKind::Count] = {};
+	for (const FSimCrime& C : World.Crimes.Rows) { ++ByKind[FMath::Min<int32>(C.Kind, (int32)ECrimeKind::Count - 1)]; }
+	FString Text = TEXT("Crimes (verite) :");
+	for (int32 k = 1; k < (int32)ECrimeKind::Count; ++k) { Text += FString::Printf(TEXT(" %s %d ;"), CrimeKindName((ECrimeKind)k), ByKind[k]); }
+	for (int32 i = FMath::Max(0, World.Crimes.Rows.Num() - MaxLines); i < World.Crimes.Rows.Num(); ++i)
+	{
+		const FSimCrime& C = World.Crimes.Rows[i];
+		Text += FString::Printf(TEXT("\n  %u, jour %d : %s par %u contre %u, %d %s"), C.Id, C.Minute / (24 * 60), CrimeKindName((ECrimeKind)C.Kind), C.Author.Value, C.Victim.Value, C.Amount,
+			C.Good.IsNone() ? TEXT("") : *C.Good.ToString());
+	}
+	return Text;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

L'activité « voler », et la marche d'un blessé à la jambe.

```diff
--- avant
+++ apres
@@ -39,4 +39,5 @@
 		case ENpcActivity::Play:  return Rules.RatesRelax;     // phase 8
 		case ENpcActivity::Care:  return Rules.RatesWork;      // veiller fatigue
+		case ENpcActivity::Steal: return Rules.RatesWork;
 		case ENpcActivity::Binge: return Rules.RatesRelax;     // boire jusqu'a ne plus savoir
 		case ENpcActivity::Quarrel: return Rules.RatesWork;    // une heure de cris use comme un travail
@@ -82,5 +83,5 @@
 		A.Start = W.Now;
 		// Phase 7 : l'humeur fixe le pas au depart (le chagrin traine, la peur presse). 1000 = le pas de la phase 6, exactement.
-		const int32 Walk = MoodWalkPerMille(W, R);
+		const int32 Walk = MoodWalkPerMille(W, R) * InjuryWalkPerMille(W, R.Identity.Id) / 1000;   // phase 9 : un blesse a la jambe boite
 		auto Walked = [Walk](FSimTime T) { return Walk == 1000 ? T : T * 1000 / FMath::Max(1, Walk); };
 		A.Arrive = W.Now + Walked(TravelTime(W, A.From, A.Location));
@@ -457,6 +458,13 @@
 
 	case ENpcActivity::Care:
-		Detail = HealthCareEnd(World, Event.Primary, FinishedAt) ? 1 : 0;
+		Detail = HealthCareEnd(World, Event.Primary, FinishedAt) || InjuryCareEnd(World, Event.Primary, FinishedAt) ? 1 : 0;
 		R = World.FindNpc(Event.Primary);
+		break;
+
+	case ENpcActivity::Steal:
+		Detail = ExecuteStealEnd(World, Event.Primary, FinishedAt, false);
+		R = World.FindNpc(Event.Primary);
+		if (!R || !R->State.bAlive) { World.EmotionHoldNpc = PrevHold; return; }   // surpris, il s'est battu
+		Loc = SimStock::Find(World, FinishedAt);
 		break;
 
@@ -870,5 +878,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError)) { return false; }
+	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError)) { return false; }
 
 	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
@@ -1042,4 +1050,5 @@
 	case ENpcActivity::Play:     return TEXT("Jouer");
 	case ENpcActivity::Care:     return TEXT("Soigner");
+	case ENpcActivity::Steal:    return TEXT("Voler");
 	default:                  return TEXT("?");
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp` (modifié)

Une maison brûlée n'a plus de four. Une maison vide dont le mort n'est pas trouvé ne rend rien à la halle.

```diff
--- avant
+++ apres
@@ -661,4 +661,5 @@
 FRecipeIndex FindCooking(const FSimWorld& World, const FNpcRecord& Record, const FHomeFood& Food)
 {
+	if (FindBurntHouse(World, Record.State.Home)) { return FRecipeIndex(); }   // phase 9 : plus de four
 	const FEconomyRules& E = World.Economy;
 	const FSimLocation* Home = FindLocation(World, Record.State.Home);
@@ -868,4 +869,6 @@
 	{
 		if (L.Kind != ELocationKind::House || L.Mouths > 0 || (L.Stock.Num() == 0 && L.Money == 0)) { continue; }
+		// Phase 9 : le village croit que quelqu'un y vit encore. Ses heritiers attendent la decouverte.
+		if (World.HiddenDeaths.ContainsByPredicate([&](const FSimHiddenDeath& H) { const FNpcRecord* D = World.FindNpc(H.Npc); return D && D->State.Home == L.Id; })) { continue; }
 		while (L.Stock.Num() > 0)
 		{
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp` (modifié)

Cinq causes de sentiment. Une dispute peut finir en coups, jamais entre conjoints.

```diff
--- avant
+++ apres
@@ -203,5 +203,5 @@
 		{
 			const FNpcRecord* O = World.FindNpc(K);
-			if (!O || !IsSimulatedNpc(*O) || !O->State.Home.IsValid() || O->State.Home == R.State.Home) { continue; }
+			if (!O || !IsBelievedNpc(World, *O) || !O->State.Home.IsValid() || O->State.Home == R.State.Home) { continue; }
 			const FSimLocation* L = FindLocation(World, O->State.Home);
 			if (!L || L->Kind != ELocationKind::House || L->Id.Value > MAX_uint16) { continue; }
@@ -260,4 +260,9 @@
 		case EFeelingCause::Betrayed:         return World.Talk.JealousyDays;
 		case EFeelingCause::Despised:         return World.Talk.ContemptDays;
+		case EFeelingCause::Envied:           return World.Conflict.EnvyDays;
+		case EFeelingCause::Threatened:       return World.Conflict.ThreatFearDays;
+		case EFeelingCause::Wronged:          return World.Conflict.ThreatFearDays;
+		case EFeelingCause::HouseBurnt:       return World.Conflict.Fire.MinDays;
+		case EFeelingCause::TookLife:         return World.Conflict.Plot.GuiltDays;
 		case EFeelingCause::Contagion:
 			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
@@ -448,5 +453,5 @@
 		case EBreakdownKind::Quarrel:
 		{
-			// Une heure de cris. Aucune blessure avant la phase 9.
+			// Une heure de cris ; parfois des coups (phase 9), jamais entre conjoints.
 			const FNpcId Other = Form.Partner;
 			AddOpinion(World, Id, Other, EOpinionReason::Quarrel, E.QuarrelOpinion, (FSimTime)E.QuarrelOpinionDays * SimTime::Day);
@@ -457,4 +462,5 @@
 			EmoBegin(World, Id, Choice, bInterrupt);
 			Until = Now + E.QuarrelMinutes;
+			QuarrelMayTurnToBlows(World, Id, Other);
 			AddFeeling(World, Other, EEmotion::Anger, E.QuarrelAnger, EFeelingCause::Quarrel, Id.Value);   // peut faire craquer l'autre : le delai borne la chaine
 			break;
@@ -714,4 +720,5 @@
 		if (FindLocation(World, Host)) { return Host; }
 	}
+	if (const FSimBurntHouse* Burnt = FindBurntHouse(World, Record.State.Home); Burnt && Burnt->Host.IsValid()) { return Burnt->Host; }   // phase 9
 	return Record.State.Home;
 }
@@ -1120,4 +1127,5 @@
 	case EChronicleType::LandArbitration: AddFeelingAndSpread(World, B, EEmotion::Anger, E.LandAnger, EFeelingCause::LandRefused, A.Value);
 		// Phase 8 : les deux maisons savent qui a eu la terre, et qui la voulait.
+		ConflictOnLandLost(World, B, A);                         // phase 9
 		if (const FNpcRecord* Winner = World.FindNpc(A)) { WitnessHome(World, Winner->State.Home, EFactType::TookLand, A, B.Value); }
 		if (const FNpcRecord* Loser = World.FindNpc(B)) { WitnessHome(World, Loser->State.Home, EFactType::TookLand, A, B.Value); }
@@ -1356,4 +1364,5 @@
 	}
 	V.Home = R.State.Home;
+	if (const FSimBurntHouse* Burnt = FindBurntHouse(World, R.State.Home); Burnt && Burnt->Host.IsValid()) { V.Home = Burnt->Host; }   // phase 9
 	if (M && M->BreakdownUntilMinute != 0 && EmoNowMinute(World) < M->BreakdownUntilMinute)
 	{
@@ -1848,5 +1857,5 @@
 		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
 		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation"), TEXT("le jeu"), TEXT("un metier refuse"),
-		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute") };
+		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
 	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFamily.cpp` (modifié)

Une plaie réduit le travail ; un héritage perdu devient un grief.

```diff
--- avant
+++ apres
@@ -515,4 +515,5 @@
 {
 	int32 Work = HealthOn(World) ? HealthWorkPerMille(World, R.Identity.Id) : 1000;
+	Work = Work * InjuryWorkPerMille(World, R.Identity.Id) / 1000;   // phase 9
 	if (!FamilyOn(World)) { return Work; }
 	const int32 Age = R.GetAgeYears(World.Now);
@@ -851,4 +852,5 @@
 		if (bWins) { MergeOpinion(World, Rival, Heirs[i], EOpinionReason::Inheritance, World.Family.HeirGrudge, FMath::Abs(World.Family.HeirGrudge), Long); LandHeir = i; break; }
 		MergeOpinion(World, Heirs[i], Rival, EOpinionReason::Inheritance, World.Family.HeirGrudge, FMath::Abs(World.Family.HeirGrudge), Long);
+		ConflictOnInheritance(World, Heirs[i], Rival);             // phase 9
 	}
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

La nuit du village : morts découvertes, feux, stocks comptés, projets, griefs. Dans cet ordre.

```diff
--- avant
+++ apres
@@ -717,4 +717,9 @@
 	HealthVillageDay(World);                                   // phase 8 : contagion a la maison, voyageurs malades
 	TalkVillageDay(World);                                     // phase 8 : malades vus a la maison ; le premier du mois, oubli
+	RevealLongAbsences(World);                                 // phase 9 : absent depuis un an, donc mort
+	FireVillageDay(World);
+	TheftVillageDay(World);                                    // phase 9 : les foyers constatent ce qui manque
+	PlotVillageDay(World);                                     // phase 9 : recherches, aveux
+	ConflictVillageDay(World);                                 // phase 9 : le premier du mois, envies et griefs
 	EmptyDeadHomes(World);
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFight.cpp` (nouveau fichier)

Le combat calculé, sans lire le monde.

```diff
--- avant
+++ apres
@@ -0,0 +1,192 @@
+#include "Sim/SimFight.h"
+#include "Random/SimSeed.h"
+
+// Phase 9A, section 7 : le combat calcule. Il ne lit PAS le monde : seulement FSimFight. Noms prefixes "Fgt".
+namespace
+{
+	const FFightWeaponDef FgtWeapons[(int32)EFightWeapon::Count] =
+	{
+		//  nom               forte grave (pour mille, par coup qui porte)
+		{ TEXT("poings"),       60,   0 },
+		{ TEXT("baton"),       180,  10 },
+		{ TEXT("outil"),       330,  45 },   // fourche, marteau, hache
+		{ TEXT("couteau"),     330,  60 },
+		{ TEXT("epee"),        450, 100 },   // epee, lance
+		{ TEXT("arc"),         330,  60 },   // [P] le premier echange seulement ; ensuite les poings
+		{ TEXT("feu"),            0,   0 },   // jamais dans un combat
+	};
+
+	enum class EFgtUse : uint64 { Hit = 1, Severity = 2, Part = 3, GoOn = 4, Stop = 5, Die = 6 };
+
+	// (combat, echange, personne, usage). Jamais l'heure.
+	int32 FgtDraw(const FSimFight& F, FNpcId Who, EFgtUse Use)
+	{
+		uint64 Key = SimSeed::Combine(SimSeed::Combine((uint64)ESeedDomain::Fight, F.Id), F.Index);
+		Key = SimSeed::Combine(SimSeed::Combine(Key, Who.Value), (uint64)Use);
+		FSimRandom Rng(Key);
+		return (int32)Rng.RangeInt(0, 999);
+	}
+
+	EFightWeapon FgtWeaponNow(const FSimFight& F, bool bA)
+	{
+		const EFightWeapon W = (EFightWeapon)(bA ? F.WeaponA : F.WeaponB);
+		return W == EFightWeapon::Bow && F.Index > 0 ? EFightWeapon::Fists : W;
+	}
+
+	EWoundSeverity FgtStrike(const FFightRules& Rules, FSimFight& F, bool bA, IFightListener& Listener)
+	{
+		const FNpcId Who = bA ? F.A : F.B;
+		const int32 Hit = FightHitPerMille(Rules, bA ? F.WoundsA : F.WoundsB, bA ? F.EdgeA : -F.EdgeA, bA && F.Surprise && F.Index == 0);
+		EWoundSeverity S = EWoundSeverity::None;
+		EFightPart Part = EFightPart::Torso;
+		if (FgtDraw(F, Who, EFgtUse::Hit) < Hit)
+		{
+			const FFightWeaponDef& W = FightWeaponDef(FgtWeaponNow(F, bA));
+			const int32 D = FgtDraw(F, Who, EFgtUse::Severity);
+			S = D < W.GravePerMille ? EWoundSeverity::Grave : D < W.GravePerMille + W.StrongPerMille ? EWoundSeverity::Strong : EWoundSeverity::Light;
+			int32 P = FgtDraw(F, Who, EFgtUse::Part);
+			for (int32 k = 0; k < (int32)EFightPart::Count; ++k)
+			{
+				Part = (EFightPart)k;
+				if (P < Rules.PartPerMille[k]) { break; }
+				P -= Rules.PartPerMille[k];
+			}
+			if ((uint8)S >= (uint8)EWoundSeverity::Strong) { uint8& Taken = bA ? F.WoundsB : F.WoundsA; Taken = (uint8)FMath::Min(255, Taken + 1); }
+		}
+		Listener.OnExchange(F.Id, F.Index, Who, Part, S);
+		return S;
+	}
+
+	bool FgtFinish(FSimFight& F, EFightEnd End, IFightListener& Listener)
+	{
+		F.End = (uint8)End;
+		Listener.EndFight(F.Id, End);
+		return false;
+	}
+
+	// Il veut tuer et l'autre ne se defend plus.
+	bool FgtHelpless(const FFightRules& Rules, FSimFight& F, bool bVictimIsA, EFightEnd Otherwise, IFightListener& Listener)
+	{
+		if (FgtDraw(F, bVictimIsA ? F.A : F.B, EFgtUse::Die) < Rules.DownDiesPerMille) { return FgtFinish(F, bVictimIsA ? EFightEnd::ADead : EFightEnd::BDead, Listener); }
+		return FgtFinish(F, Otherwise, Listener);              // laisse pour mort : le meilleur temoin
+	}
+}
+
+const FFightWeaponDef& FightWeaponDef(EFightWeapon Weapon) { return FgtWeapons[(int32)Weapon < (int32)EFightWeapon::Count ? (int32)Weapon : 0]; }
+
+int32 FightHitPerMille(const FFightRules& Rules, int32 AttackerWounds, int32 Edge, bool bSurprise)
+{
+	const int32 Hit = Rules.HitBase - Rules.HitPerWound * AttackerWounds + FMath::Clamp(Edge, -Rules.HitEdgeMax, Rules.HitEdgeMax) + (bSurprise ? Rules.HitSurprise : 0);
+	return FMath::Clamp(Hit, Rules.HitMin, Rules.HitMax);
+}
+
+int32 FightGoOnPerMille(const FFightRules& Rules, int32 Courage, int32 WoundsTaken, int32 WoundsDealt)
+{
+	return FMath::Clamp(Rules.GoOnBase + Rules.GoOnPerCourage * Courage - Rules.GoOnPerWound * WoundsTaken + Rules.GoOnPerDealt * WoundsDealt, 0, Rules.GoOnMax);
+}
+
+void FCalculatedFight::StartFight(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener)
+{
+	Fight.Index = 0;
+	Fight.End = (uint8)EFightEnd::None;
+	Fight.WoundsA = Fight.WoundsB = 0;
+}
+
+bool FCalculatedFight::Step(const FFightRules& Rules, FSimFight& F, IFightListener& Listener)
+{
+	if (F.End != (uint8)EFightEnd::None) { return false; }
+	if (F.Index >= Rules.MaxExchanges) { return FgtFinish(F, EFightEnd::Spent, Listener); }
+	const bool bKill = F.Intent == (uint8)EFightIntent::Kill;
+
+	// Chacun frappe. Les deux coups partent ensemble : celui qui tombe a frappe aussi.
+	const EWoundSeverity OnB = FgtStrike(Rules, F, true, Listener);
+	const bool bBReacts = !(F.Surprise && F.Index == 0);           // surpris : il n'a pas encore rendu de coup
+	const EWoundSeverity OnA = bBReacts ? FgtStrike(Rules, F, false, Listener) : EWoundSeverity::None;
+	if (OnA == EWoundSeverity::Grave) { return FgtFinish(F, EFightEnd::ADown, Listener); }
+	if (OnB == EWoundSeverity::Grave) { return bKill ? FgtHelpless(Rules, F, false, EFightEnd::BDown, Listener) : FgtFinish(F, EFightEnd::BDown, Listener); }
+
+	// Puis chacun compare continuer, fuir ou se rendre. Celui qui a ete attaque d'abord.
+	const bool bBGoesOn = FgtDraw(F, F.B, EFgtUse::GoOn) < FightGoOnPerMille(Rules, F.CourageB, F.WoundsB, F.WoundsA);
+	if (!bBGoesOn)
+	{
+		if (FgtDraw(F, F.B, EFgtUse::Stop) < Rules.FleePerMille) { return FgtFinish(F, EFightEnd::BFled, Listener); }
+		return bKill ? FgtHelpless(Rules, F, false, EFightEnd::BYielded, Listener) : FgtFinish(F, EFightEnd::BYielded, Listener);
+	}
+	const int32 AGoOn = bKill ? Rules.GoOnMax - Rules.GoOnPerWound * F.WoundsA : FightGoOnPerMille(Rules, F.CourageA, F.WoundsA, F.WoundsB);
+	if (FgtDraw(F, F.A, EFgtUse::GoOn) >= AGoOn)
+	{
+		return FgtFinish(F, bKill || FgtDraw(F, F.A, EFgtUse::Stop) < Rules.FleePerMille ? EFightEnd::AFled : EFightEnd::AYielded, Listener);
+	}
+	++F.Index;
+	return true;
+}
+
+void FCalculatedFight::Run(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener)
+{
+	StartFight(Rules, Fight, Listener);
+	while (Step(Rules, Fight, Listener)) {}
+}
+
+FFightMeasure MeasureFights(IFightResolver& Resolver, const FFightRules& Rules, EFightIntent Intent, EFightWeapon WeaponA, EFightWeapon WeaponB, bool bSurprise, int32 Count)
+{
+	struct FCounter : IFightListener
+	{
+		bool bStrong = false, bGrave = false;
+		int32 Last = 0;
+		EFightEnd Result = EFightEnd::None;
+		virtual void OnExchange(uint32, int32 Index, FNpcId, EFightPart, EWoundSeverity Severity) override
+		{
+			Last = Index;
+			bStrong |= (uint8)Severity >= (uint8)EWoundSeverity::Strong;
+			bGrave |= Severity == EWoundSeverity::Grave;
+		}
+		virtual void EndFight(uint32, EFightEnd End) override { Result = End; }
+	};
+	FFightMeasure M;
+	for (int32 i = 0; i < Count; ++i)
+	{
+		FSimFight F;
+		F.Id = (uint32)i + 1;
+		F.A.Value = 1;
+		F.B.Value = 2;
+		F.Intent = (uint8)Intent;
+		F.WeaponA = (uint8)WeaponA;
+		F.WeaponB = (uint8)WeaponB;
+		F.Surprise = bSurprise ? 1 : 0;
+		FCounter C;
+		Resolver.StartFight(Rules, F, C);
+		while (Resolver.Step(Rules, F, C)) {}
+		++M.Fights;
+		M.Exchanges += C.Last + 1;
+		M.StrongWounded += C.bStrong ? 1 : 0;
+		M.Grave += C.bGrave ? 1 : 0;
+		M.Killed += C.Result == EFightEnd::ADead || C.Result == EFightEnd::BDead ? 1 : 0;
+		M.Fled += C.Result == EFightEnd::AFled || C.Result == EFightEnd::BFled ? 1 : 0;
+		M.Yielded += C.Result == EFightEnd::AYielded || C.Result == EFightEnd::BYielded ? 1 : 0;
+		M.Down += C.Result == EFightEnd::ADown || C.Result == EFightEnd::BDown ? 1 : 0;
+		M.Spent += C.Result == EFightEnd::Spent ? 1 : 0;
+	}
+	return M;
+}
+
+const TCHAR* FightEndName(EFightEnd End)
+{
+	static const TCHAR* Names[] = { TEXT("dure encore"), TEXT("l'auteur a fui"), TEXT("la cible a fui"), TEXT("l'auteur s'est rendu"), TEXT("la cible s'est rendue"),
+		TEXT("l'auteur est a terre"), TEXT("la cible est a terre"), TEXT("l'auteur est mort"), TEXT("la cible est morte"), TEXT("epuises"), TEXT("separes") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFightEnd::Count, "un nom par issue");
+	return (int32)End < (int32)EFightEnd::Count ? Names[(int32)End] : TEXT("?");
+}
+
+const TCHAR* FightPartName(EFightPart Part)
+{
+	static const TCHAR* Names[] = { TEXT("tete"), TEXT("torse"), TEXT("bras"), TEXT("jambe") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFightPart::Count, "un nom par partie");
+	return (int32)Part < (int32)EFightPart::Count ? Names[(int32)Part] : TEXT("?");
+}
+
+FArchive& operator<<(FArchive& Ar, FSimFight& F)
+{
+	Ar << F.Id; Ar << F.A; Ar << F.B; Ar << F.Where; Ar << F.StartMinute; Ar << F.EdgeA; Ar << F.CourageA; Ar << F.CourageB; Ar << F.Intent;
+	Ar << F.WeaponA; Ar << F.WeaponB; Ar << F.Index; Ar << F.WoundsA; Ar << F.WoundsB; Ar << F.Surprise; Ar << F.End;
+	return Ar;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFire.cpp` (nouveau fichier)

Allumer, sauver, loger, réparer.

```diff
--- avant
+++ apres
@@ -0,0 +1,193 @@
+#include "Sim/SimFire.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimHealth.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimTenure.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 9A : le feu. Noms prefixes "Fir".
+namespace
+{
+	int32 FirToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 FirDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), 300 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	int32 FirLower(const FSimWorld& World, FLocationId Home) { return Algo::LowerBoundBy(World.BurntHouses, Home.Value, [](const FSimBurntHouse& H) { return H.Home.Value; }); }
+
+	int32 FirMeters(const FSimLocation& A, const FSimLocation& B)
+	{
+		return FMath::Abs(A.PositionMeters.X - B.PositionMeters.X) + FMath::Abs(A.PositionMeters.Y - B.PositionMeters.Y);
+	}
+
+	// Chez qui ? Le foyer voisin ou proche que le chef aime le plus. Jamais une maison brulee.
+	FLocationId FirHost(const FSimWorld& World, FLocationId Home, FNpcId Head)
+	{
+		FLocationId Best;
+		int32 BestOpinion = MIN_int32;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R) || R.State.Home == Home || !R.State.Home.IsValid() || R.GetAgeYears(World.Now) < 18 || FindBurntHouse(World, R.State.Home)) { continue; }
+			const FSimLocation* L = FindLocation(World, R.State.Home);
+			if (!L || L->Kind != ELocationKind::House) { continue; }
+			const int32 O = GetOpinion(World, Head, R.Identity.Id, World.Now);
+			if (O > BestOpinion || (O == BestOpinion && R.State.Home.Value < Best.Value)) { BestOpinion = O; Best = R.State.Home; }
+		}
+		return Best;
+	}
+
+	bool FirBurn(FSimWorld& World, FLocationId Home, bool bPeopleInside, int32 Depth)
+	{
+		const FFireRules& F = World.Conflict.Fire;
+		FSimLocation* L = SimStock::Find(World, Home);
+		if (!L || L->Kind != ELocationKind::House || FindBurntHouse(World, Home)) { return false; }
+		const uint64 Key = Home.Value, Day = (uint64)FirToday(World);
+		const FNpcId Head = HouseholdHead(World, Home);
+
+		// Les seaux : ceux d'a cote, s'ils ne detestent pas ce foyer.
+		TArray<FNpcId, TInlineAllocator<16>> Helpers;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (Helpers.Num() >= F.MaxHelpers) { break; }
+			if (!IsSimulatedNpc(R) || R.State.Home == Home || R.GetAgeYears(World.Now) < 16 || R.GetAgeYears(World.Now) > 65 || IsBedridden(World, R.Identity.Id)) { continue; }
+			const FSimLocation* Near = FindLocation(World, R.State.Home);
+			if (!Near || FirMeters(*Near, *L) > F.HelpMeters || (Head.IsValid() && GetOpinion(World, R.Identity.Id, Head, World.Now) < F.HelpOpinion)) { continue; }
+			Helpers.Add(R.Identity.Id);
+		}
+		World.FireStats.Helpers += Helpers.Num();
+		int64 Loss = F.LossMin + FirDraw(World, 1, Key, Day, F.LossMax - F.LossMin);
+		int64 Days = F.MinDays + FirDraw(World, 2, Key, Day, F.MaxDays - F.MinDays);
+		const int32 Saved = FMath::Min(700, F.HelpPerMille * Helpers.Num());
+		Loss = FMath::Max<int64>(F.LossMin, Loss * (1000 - Saved) / 1000);
+		Days = FMath::Max<int64>(F.MinDays, Days * (1000 - Saved) / 1000);
+
+		// Le stock. Les betes sortent, l'argent est en metal.
+		TArray<TPair<FGoodIndex, int32>, TInlineAllocator<24>> Lost;
+		for (const FSimStockLine& S : L->Stock)
+		{
+			const int32 N = (int32)((int64)S.Quantity * Loss / 1000);
+			if (N > 0 && S.GoodIndex != World.Eco.Team) { Lost.Emplace(S.GoodIndex, N); }
+		}
+		for (const TPair<FGoodIndex, int32>& X : Lost) { World.FireStats.LostUnits += SimStock::Destroy(World, *L, X.Key, X.Value); }
+
+		// Ceux qui dormaient dedans.
+		if (bPeopleInside)
+		{
+			TArray<FNpcId, TInlineAllocator<12>> Inside;
+			for (const FNpcRecord& R : World.Population)
+			{
+				if (IsSimulatedNpc(R) && IsSharingPlace(R, Home, World.Now) && R.State.Activity.Arrive <= World.Now) { Inside.Add(R.Identity.Id); }
+			}
+			for (const FNpcId Id : Inside)
+			{
+				const FNpcRecord* R = World.FindNpc(Id);
+				const bool bFrail = R->GetAgeYears(World.Now) < 7 || IsBedridden(World, Id) || FindVisibleIllness(World, Id) != nullptr;
+				if (bFrail && FirDraw(World, 3, Id.Value, Day) < F.KillFrailPerMille)
+				{
+					++World.FireStats.Dead;
+					KillNpc(World, Id, EChronicleType::Fire);
+					continue;
+				}
+				if (FirDraw(World, 4, Id.Value, Day) < (bFrail ? F.BurnFrailPerMille : F.BurnPerMille))
+				{
+					++World.FireStats.Burnt;
+					AddInjury(World, Id, (EFightPart)FirDraw(World, 5, Id.Value, Day, 3), FirDraw(World, 6, Id.Value, Day) < 250 ? EWoundSeverity::Strong : EWoundSeverity::Light, EFightWeapon::Fire);
+				}
+			}
+		}
+
+		FSimBurntHouse H;
+		H.Home = Home;
+		H.StartMinute = (int32)(World.Now / 60);
+		H.UntilDay = FirToday(World) + (int32)Days;
+		H.LossPerMille = (int32)Loss;
+		World.BurntHouses.Insert(H, FirLower(World, Home));      // d'abord : une maison brulee n'heberge personne
+		const FNpcId NewHead = HouseholdHead(World, Home);       // le chef a pu mourir
+		if (NewHead.IsValid())
+		{
+			const FLocationId Host = FirHost(World, Home, NewHead);
+			World.BurntHouses[FirLower(World, Home)].Host = Host;
+			if (Host.IsValid()) { AddService(World, NewHead, HouseholdHead(World, Host), EServiceKind::Hosting, 30); }
+			for (const FNpcId Id : Helpers) { AddService(World, NewHead, Id, EServiceKind::Defence, 10); }
+			AddFeeling(World, NewHead, EEmotion::Grief, 400, EFeelingCause::HouseBurnt, 0);
+		}
+
+		if (Depth < F.MaxSpread)
+		{
+			for (int32 i = 0; i < World.Locations.Num(); ++i)
+			{
+				if (World.Locations[i].Id == Home || World.Locations[i].Kind != ELocationKind::House || FirMeters(World.Locations[i], World.Locations[(int32)Home.Value - 1]) > F.SpreadMeters) { continue; }
+				if (FirDraw(World, 7, SimSeed::Combine(Key, World.Locations[i].Id.Value), Day) >= F.SpreadPerMille) { continue; }
+				if (FirBurn(World, World.Locations[i].Id, bPeopleInside, Depth + 1)) { ++World.FireStats.Spread; }   // feu volontaire : les cris ont fait sortir les voisins
+			}
+		}
+		return true;
+	}
+}
+
+const FSimBurntHouse* FindBurntHouse(const FSimWorld& World, FLocationId Home)
+{
+	if (World.BurntHouses.Num() == 0) { return nullptr; }
+	const int32 At = FirLower(World, Home);
+	return World.BurntHouses.IsValidIndex(At) && World.BurntHouses[At].Home == Home ? &World.BurntHouses[At] : nullptr;
+}
+
+bool IsHouseEmpty(const FSimWorld& World, FLocationId Home)
+{
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && IsSharingPlace(R, Home, World.Now) && R.State.Activity.Arrive <= World.Now) { return false; } }
+	return true;
+}
+
+bool StartFire(FSimWorld& World, FLocationId Home, bool bPeopleInside) { return ConflictOn(World) && FirBurn(World, Home, bPeopleInside, 0); }
+
+void FireVillageDay(FSimWorld& World)
+{
+	if (!ConflictOn(World)) { return; }
+	const FFireRules& F = World.Conflict.Fire;
+	const int32 Today = FirToday(World);
+	World.FireStats.HomelessDays += World.BurntHouses.Num();
+	World.BurntHouses.RemoveAll([Today](const FSimBurntHouse& H) { return Today >= H.UntilDay; });
+	for (int32 k = 0; k < World.BurntHouses.Num(); ++k)
+	{
+		FSimBurntHouse& H = World.BurntHouses[k];
+		const FSimLocation* Host = FindLocation(World, H.Host);
+		if (Host && Host->Mouths > 0 && !FindBurntHouse(World, H.Host)) { continue; }
+		const FNpcId Head = HouseholdHead(World, H.Home);
+		H.Host = Head.IsValid() ? FirHost(World, H.Home, Head) : FLocationId();
+	}
+	if (!F.bAccidents) { return; }
+	for (int32 i = 0; i < World.Locations.Num(); ++i)              // rien n'ajoute de lieu ici
+	{
+		if (World.Locations[i].Kind != ELocationKind::House || World.Locations[i].Mouths == 0) { continue; }
+		if (FirDraw(World, 8, World.Locations[i].Id.Value, (uint64)Today, 365000000 - 1) >= F.AccidentPerHouseYear) { continue; }
+		if (StartFire(World, World.Locations[i].Id, true)) { ++World.FireStats.Accidents; }
+	}
+}
+
+bool ValidateFires(const FSimWorld& World, FString& OutError)
+{
+	for (int32 k = 0; k < World.BurntHouses.Num(); ++k)
+	{
+		const FSimBurntHouse& H = World.BurntHouses[k];
+		if (!FindLocation(World, H.Home) || H.Home == H.Host || (k > 0 && World.BurntHouses[k - 1].Home.Value >= H.Home.Value)) { OutError = TEXT("maison brulee incoherente"); return false; }
+	}
+	return true;
+}
+
+FString DescribeFires(const FSimWorld& World)
+{
+	const FFireStats& S = World.FireStats;
+	return FString::Printf(TEXT("Feux : %lld accidents, %lld volontaires, %lld gagnes par le voisin ; %lld brules, %lld morts, %lld sauveteurs ; %lld unites perdues ; %lld jours de maison perdue ; %d maisons inutilisables"),
+		(long long)S.Accidents, (long long)S.Arsons, (long long)S.Spread, (long long)S.Burnt, (long long)S.Dead, (long long)S.Helpers, (long long)S.LostUnits, (long long)S.HomelessDays, World.BurntHouses.Num());
+}
+
+FArchive& operator<<(FArchive& Ar, FSimBurntHouse& H) { Ar << H.Home; Ar << H.Host; Ar << H.StartMinute; Ar << H.UntilDay; Ar << H.LossPerMille; return Ar; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimInjury.cpp` (nouveau fichier)

Les plaies : guérir, soigner, garder une marque, mourir. Le réglage 3 est ici (`LethalBladePerMille`).

```diff
--- avant
+++ apres
@@ -0,0 +1,358 @@
+#include "Sim/SimInjury.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimHealth.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimUtility.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimArchive.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 9A, section 8 : blessures, sequelles, et le pont entre un combat et le monde. Noms prefixes "Inj".
+namespace
+{
+	const FInjuryDef InjTable[(int32)EFightPart::Count][3] =
+	{
+		//  legere                    forte                       grave
+		{ { 3, 1000, 1000, false }, { 15, 700, 800, false },  { 45, 100, 300, true } },    // tete (forte : etourdi [P])
+		{ { 5, 1000, 1000, false }, { 25, 300, 800, false },  { 60, 100, 300, true } },    // torse
+		{ { 5, 800, 1000, false },  { 40, 400, 1000, false }, { 70, 200, 1000, false } },  // bras
+		{ { 5, 1000, 800, false },  { 40, 700, 400, false },  { 70, 100, 300, true } },    // jambe
+	};
+
+	int32 InjMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }
+
+	int32 InjDraw(const FSimWorld& World, uint64 Use, const FSimInjury& I)
+	{
+		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), 100 + Use);
+		Key = SimSeed::Combine(SimSeed::Combine(Key, I.Npc.Value), (uint64)I.StartMinute);
+		FSimRandom Rng(SimSeed::Combine(Key, I.Part));
+		return (int32)Rng.RangeInt(0, 999);
+	}
+
+	int32 InjLower(const FSimWorld& World, FNpcId Id) { return Algo::LowerBoundBy(World.Injuries, Id.Value, [](const FSimInjury& I) { return I.Npc.Value; }); }
+
+	uint32 InjMarks(const FSimWorld& World, FNpcId Id)
+	{
+		const int32 At = Algo::LowerBoundBy(World.BodyMarks, Id.Value, [](const FSimBodyMarks& M) { return M.Npc.Value; });
+		return World.BodyMarks.IsValidIndex(At) && World.BodyMarks[At].Npc == Id ? World.BodyMarks[At].Bits : 0;
+	}
+
+	void InjAddMark(FSimWorld& World, FNpcId Id, uint32 Bit)
+	{
+		const int32 At = Algo::LowerBoundBy(World.BodyMarks, Id.Value, [](const FSimBodyMarks& M) { return M.Npc.Value; });
+		if (!World.BodyMarks.IsValidIndex(At) || World.BodyMarks[At].Npc != Id) { World.BodyMarks.Insert({ Id, 0 }, At); }
+		World.BodyMarks[At].Bits |= Bit;
+		++World.InjuryStats.Marks;
+	}
+
+	uint32 InjMarkFor(const FSimInjury& I, int32 Draw)
+	{
+		const bool bGrave = I.Severity == (uint8)EWoundSeverity::Grave;
+		switch ((EFightPart)I.Part)
+		{
+		case EFightPart::Head: return bGrave && Draw < 300 ? BodyMark::LostEye : BodyMark::ScarFace;
+		case EFightPart::Arm:  return !bGrave ? BodyMark::ScarArm : Draw < 200 ? BodyMark::LostHand : BodyMark::WeakArm;
+		case EFightPart::Leg:  return BodyMark::Limp;
+		default:               return 0;                         // le torse est couvert : rien a voir
+		}
+	}
+
+	// Ce que le monde retient d'un combat : des plaies, un vainqueur. Pas un nom dans la plaie.
+	struct FInjFight : IFightListener
+	{
+		struct FBlow { FNpcId To; EFightPart Part; EWoundSeverity Severity; EFightWeapon Weapon; };
+		FNpcId A, B;
+		EFightWeapon WeaponA = EFightWeapon::Fists, WeaponB = EFightWeapon::Fists;
+		TArray<FBlow, TInlineAllocator<8>> Blows;
+		int32 Exchanges = 0;
+		EFightEnd Result = EFightEnd::None;
+
+		virtual void OnExchange(uint32, int32 Index, FNpcId Author, EFightPart Part, EWoundSeverity Severity) override
+		{
+			Exchanges = Index + 1;
+			if (Severity == EWoundSeverity::None) { return; }
+			const EFightWeapon W = Author == A ? WeaponA : WeaponB;
+			Blows.Add({ Author == A ? B : A, Part, Severity, W == EFightWeapon::Bow && Index > 0 ? EFightWeapon::Fists : W });
+		}
+		virtual void EndFight(uint32, EFightEnd End) override { Result = End; }
+	};
+
+	int32 InjPower(const FNpcRecord& R) { return (int32)R.State.Attributes[(int32)EPhysicalAttribute::Strength] + R.State.Attributes[(int32)EPhysicalAttribute::Agility]; }
+}
+
+const FInjuryDef& InjuryDef(EFightPart Part, EWoundSeverity Severity)
+{
+	return InjTable[FMath::Clamp((int32)Part, 0, (int32)EFightPart::Count - 1)][FMath::Clamp((int32)Severity - 1, 0, 2)];
+}
+
+bool AddInjury(FSimWorld& World, FNpcId Npc, EFightPart Part, EWoundSeverity Severity, EFightWeapon Weapon)
+{
+	const FNpcRecord* R = World.FindNpc(Npc);
+	if (!R || !IsSimulatedNpc(*R) || Severity == EWoundSeverity::None || (int32)Part >= (int32)EFightPart::Count) { return false; }
+	const int32 First = InjLower(World, Npc);
+	int32 End = First, Mildest = INDEX_NONE;
+	for (; World.Injuries.IsValidIndex(End) && World.Injuries[End].Npc == Npc; ++End)
+	{
+		if (Mildest == INDEX_NONE || World.Injuries[End].Severity < World.Injuries[Mildest].Severity) { Mildest = End; }
+	}
+	if (End - First >= World.Conflict.Injury.MaxPerNpc)
+	{
+		if (World.Injuries[Mildest].Severity >= (uint8)Severity) { return false; }
+		World.Injuries.RemoveAt(Mildest);                        // une egratignure ne compte plus. Son evenement ne trouvera rien.
+		--End;
+	}
+	FSimInjury I;
+	I.Npc = Npc;
+	I.Part = (uint8)Part;
+	I.Severity = (uint8)Severity;
+	I.Weapon = (uint8)Weapon;
+	I.StartMinute = InjMinute(World);
+	I.EndMinute = I.StartMinute + InjuryDef(Part, Severity).Days * 24 * 60;
+	World.Injuries.Insert(I, End);
+	++World.InjuryStats.Wounds[(int32)Severity];
+	ScheduleEvent(World, (FSimTime)I.EndMinute * 60 + World.Now % 60, ESimEventType::InjuryEnd, Npc);
+	return true;
+}
+
+void ExecuteInjuryEnd(FSimWorld& World, FNpcId Npc)
+{
+	const FInjuryRules& Rules = World.Conflict.Injury;
+	const FNpcRecord* R = World.FindNpc(Npc);
+	if (!R || !IsSimulatedNpc(*R)) { return; }
+	const int32 Now = InjMinute(World);
+	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; )
+	{
+		const FSimInjury I = World.Injuries[k];
+		if (I.EndMinute != Now) { ++k; continue; }
+		const bool bGrave = I.Severity == (uint8)EWoundSeverity::Grave, bStrong = I.Severity == (uint8)EWoundSeverity::Strong;
+		const int32 Lethal = bGrave ? (I.Care >= Rules.CareSessions ? Rules.LethalGraveCared : Rules.LethalGrave) : bStrong ? Rules.LethalStrong : 0;
+		const bool bBlade = I.Weapon == (uint8)EFightWeapon::Knife || I.Weapon == (uint8)EFightWeapon::Blade;
+		if (InjDraw(World, 1, I) < (bBlade ? Lethal * Rules.LethalBladePerMille / 1000 : Lethal))
+		{
+			++World.InjuryStats.DiedOfWounds;
+			DyingOfWounds(World, Npc, I.StartMinute / (24 * 60));
+			KillNpc(World, Npc, EChronicleType::Wounds);         // retire toutes ses blessures (InjuryOnDeath)
+			return;
+		}
+		World.Injuries.RemoveAt(k);
+		++World.InjuryStats.Healed;
+		if (InjDraw(World, 2, I) < (bGrave ? Rules.MarkGrave : bStrong ? Rules.MarkStrong : 0))
+		{
+			if (const uint32 Bit = InjMarkFor(I, InjDraw(World, 3, I))) { InjAddMark(World, Npc, Bit); }
+		}
+	}
+}
+
+void InjuryOnDeath(FSimWorld& World, FNpcId Npc)
+{
+	// Les marques restent : un corps se reconnait a ses cicatrices.
+	const int32 At = InjLower(World, Npc);
+	while (World.Injuries.IsValidIndex(At) && World.Injuries[At].Npc == Npc) { World.Injuries.RemoveAt(At); }
+}
+
+int32 InjuryWorkPerMille(const FSimWorld& World, FNpcId Npc)
+{
+	if (World.Injuries.Num() == 0 && World.BodyMarks.Num() == 0) { return 1000; }
+	const FInjuryRules& Rules = World.Conflict.Injury;
+	int32 Work = 1000;                                           // la pire des plaies, pas leur produit
+	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; ++k)
+	{
+		Work = FMath::Min(Work, InjuryDef((EFightPart)World.Injuries[k].Part, (EWoundSeverity)World.Injuries[k].Severity).WorkPerMille);
+	}
+	const uint32 M = InjMarks(World, Npc);
+	if (M & BodyMark::LostHand) { Work = Work * Rules.LostHandWork / 1000; }
+	else if (M & BodyMark::WeakArm) { Work = Work * Rules.WeakArmWork / 1000; }
+	if (M & BodyMark::LostEye) { Work = Work * Rules.LostEyeWork / 1000; }
+	return Work;
+}
+
+int32 InjuryWalkPerMille(const FSimWorld& World, FNpcId Npc)
+{
+	if (World.Injuries.Num() == 0 && World.BodyMarks.Num() == 0) { return 1000; }
+	int32 Walk = 1000;
+	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; ++k)
+	{
+		Walk = FMath::Min(Walk, InjuryDef((EFightPart)World.Injuries[k].Part, (EWoundSeverity)World.Injuries[k].Severity).WalkPerMille);
+	}
+	return (InjMarks(World, Npc) & BodyMark::Limp) ? Walk * World.Conflict.Injury.LimpWalk / 1000 : Walk;
+}
+
+bool IsBedridden(const FSimWorld& World, FNpcId Npc)
+{
+	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; ++k)
+	{
+		if (InjuryDef((EFightPart)World.Injuries[k].Part, (EWoundSeverity)World.Injuries[k].Severity).bBed) { return true; }
+	}
+	return false;
+}
+
+uint32 GetVisibleMarks(const FSimWorld& World, FNpcId Npc) { return InjMarks(World, Npc); }
+
+void AddInjuryOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
+{
+	using namespace SimUtility;
+	if (World.Injuries.Num() == 0) { return; }
+	if (IsBedridden(World, R.Identity.Id))
+	{
+		Options.RemoveAll([](const FActivityOption& O)
+		{
+			return O.Option != EActivityOption::Eat && O.Option != EActivityOption::Sleep && O.Option != EActivityOption::Idle && O.Option != EActivityOption::Collapse;
+		});
+		return;
+	}
+	if (!HealthOn(World) || R.GetAgeYears(World.Now) < 12) { return; }
+	if (Options.ContainsByPredicate([](const FActivityOption& O) { return O.Option == EActivityOption::Care; })) { return; }   // un malade l'attend deja
+	const FHealthRules& H = World.Health;
+	const FSimLocation* Home = FindLocation(World, R.State.Home);
+	if (!Home) { return; }
+	const int32 N = World.Injuries.Num();
+	const int32 Start = (int32)(SimSeed::Combine(R.Identity.Id.Value, (uint64)(World.Now / SimTime::Day)) % (uint64)N);
+	int32 BestPull = 0;
+	FLocationId Where;
+	for (int32 k = 0; k < FMath::Min(N, H.CareMaxReads); ++k)
+	{
+		const FSimInjury& I = World.Injuries[(Start + k) % N];
+		const FNpcRecord* S = World.FindNpc(I.Npc);
+		if (!S || I.Npc == R.Identity.Id || I.Severity < (uint8)EWoundSeverity::Strong || I.Care >= World.Conflict.Injury.CareSessions) { continue; }
+		const FSimLocation* At = FindLocation(World, S->State.Home);
+		const int32 Opinion = GetOpinion(World, R.Identity.Id, I.Npc, World.Now);
+		if (!At || Opinion <= 0) { continue; }
+		const FIntVector D = At->PositionMeters - Home->PositionMeters;
+		int64 Pull = FMath::Min(One, Opinion * H.CarePerOpinion);
+		if (I.Severity == (uint8)EWoundSeverity::Strong) { Pull = Pull * 700 / 1000; }
+		Pull = Pull * H.CareDistanceMeters / (H.CareDistanceMeters + FMath::Abs(D.X) + FMath::Abs(D.Y));
+		if (Pull > BestPull) { BestPull = (int32)Pull; Where = S->State.Home; }
+	}
+	if (!Where.IsValid()) { return; }
+	const int32 Values = ValueAt(World, R, ESimValue::Family) + ValueAt(World, R, ESimValue::Faith) - 100;
+	const int32 C[] = { BestPull, InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)), FMath::Max(300, Daylight(World.Now)) };
+	FActivityOption& O = Options.AddDefaulted_GetRef();
+	O.Option = EActivityOption::Care;
+	O.Choice.Type = ENpcActivity::Care;
+	O.Choice.Location = Where;
+	O.Choice.DurationMinutes = H.CareMinutes;
+	O.Score = (int32)((int64)Combine(C, UE_ARRAY_COUNT(C)) * (One + 3 * Values) / One);
+	O.AddTerm(EScoreTerm::Bond, C[0]);
+	O.AddTerm(EScoreTerm::Fatigue, C[1]);
+}
+
+bool InjuryCareEnd(FSimWorld& World, FNpcId Carer, FLocationId Where)
+{
+	int32 Best = INDEX_NONE;
+	for (int32 k = 0; k < World.Injuries.Num(); ++k)
+	{
+		const FSimInjury& I = World.Injuries[k];
+		const FNpcRecord* S = World.FindNpc(I.Npc);
+		if (!S || I.Npc == Carer || S->State.Home != Where || I.Severity < (uint8)EWoundSeverity::Strong || I.Care >= World.Conflict.Injury.CareSessions) { continue; }
+		if (Best == INDEX_NONE || I.Severity > World.Injuries[Best].Severity) { Best = k; }
+	}
+	if (Best == INDEX_NONE) { return false; }
+	++World.Injuries[Best].Care;
+	++World.InjuryStats.CareGiven;
+	const FNpcId Patient = World.Injuries[Best].Npc;
+	AddService(World, Patient, Carer, EServiceKind::Care, 10);
+	return true;
+}
+
+EFightEnd FightNow(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where, EFightIntent Intent, EFightWeapon WeaponA, EFightWeapon WeaponB, bool bSurprise, int32 MaxExchanges)
+{
+	const FNpcRecord* RA = World.FindNpc(A);
+	const FNpcRecord* RB = World.FindNpc(B);
+	const EViolenceKind Kind = Intent == EFightIntent::Kill ? EViolenceKind::Kill : Intent == EFightIntent::Rob ? EViolenceKind::Robbery : EViolenceKind::Assault;
+	if (!RA || !RB || !IsSimulatedNpc(*RA) || !IsSimulatedNpc(*RB)) { return EFightEnd::None; }
+	if (!IsAllowedTarget(World, A, B, Kind)) { ++World.ConflictStats.Refused; return EFightEnd::None; }
+
+	FSimFight F;
+	F.Id = (uint32)SimSeed::Combine(World.WorldSeed, ++World.LastFightNumber);   // deux villages n'ont pas les memes combats
+	F.A = A;
+	F.B = B;
+	F.Where = Where;
+	F.StartMinute = InjMinute(World);
+	const int32 PA = InjPower(*RA), PB = InjPower(*RB);
+	F.EdgeA = (int16)FMath::Clamp((PA - PB) * 300 / FMath::Max(1, PA + PB), -World.Conflict.Fight.HitEdgeMax, World.Conflict.Fight.HitEdgeMax);
+	F.CourageA = (int8)FMath::Clamp(PersonalityAt(World, *RA, EPersonalityAxis::Courage), -100, 100);
+	F.CourageB = (int8)FMath::Clamp(PersonalityAt(World, *RB, EPersonalityAxis::Courage), -100, 100);
+	F.Intent = (uint8)Intent;
+	F.WeaponA = (uint8)WeaponA;
+	F.WeaponB = (uint8)WeaponB;
+	F.Surprise = bSurprise ? 1 : 0;
+
+	FInjFight Heard;
+	Heard.A = A;
+	Heard.B = B;
+	Heard.WeaponA = WeaponA;
+	Heard.WeaponB = WeaponB;
+	FCalculatedFight Resolver;
+	Resolver.StartFight(World.Conflict.Fight, F, Heard);
+	for (int32 k = 0; Resolver.Step(World.Conflict.Fight, F, Heard); ) { if (++k >= MaxExchanges) { break; } }
+	if (Heard.Result == EFightEnd::None) { Heard.Result = EFightEnd::Stopped; }
+	FInjuryStats& S = World.InjuryStats;
+	++S.Fights;
+	S.Exchanges += Heard.Exchanges;
+	++S.ByEnd[(int32)Heard.Result];
+	for (const FInjFight::FBlow& W : Heard.Blows) { AddInjury(World, W.To, W.Part, W.Severity, W.Weapon); }
+	if (Heard.Result == EFightEnd::ADead || Heard.Result == EFightEnd::BDead)
+	{
+		++S.KilledOnSpot;
+		KillNpc(World, Heard.Result == EFightEnd::ADead ? A : B, EChronicleType::Killing, false);   // personne ne le sait encore
+	}
+	return Heard.Result;
+}
+
+bool ValidateInjuries(const FSimWorld& World, FString& OutError)
+{
+	int32 Same = 0;
+	for (int32 k = 0; k < World.Injuries.Num(); ++k)
+	{
+		const FSimInjury& I = World.Injuries[k];
+		const FNpcRecord* R = World.FindNpc(I.Npc);
+		if (!R || !R->State.bAlive) { OutError = FString::Printf(TEXT("blessure de %u, qui n'est pas vivant"), I.Npc.Value); return false; }
+		if (k > 0 && World.Injuries[k - 1].Npc.Value > I.Npc.Value) { OutError = TEXT("blessures mal triees"); return false; }
+		Same = k > 0 && World.Injuries[k - 1].Npc == I.Npc ? Same + 1 : 1;
+		if (Same > World.Conflict.Injury.MaxPerNpc) { OutError = FString::Printf(TEXT("%u a trop de blessures"), I.Npc.Value); return false; }
+		if (I.Severity < 1 || I.Severity > 3 || I.Part >= (uint8)EFightPart::Count || I.EndMinute <= I.StartMinute) { OutError = TEXT("blessure hors des valeurs"); return false; }
+	}
+	for (int32 k = 1; k < World.BodyMarks.Num(); ++k)
+	{
+		if (World.BodyMarks[k - 1].Npc.Value >= World.BodyMarks[k].Npc.Value) { OutError = TEXT("marques mal triees"); return false; }
+	}
+	return true;
+}
+
+FString DescribeInjuries(const FSimWorld& World)
+{
+	const FInjuryStats& S = World.InjuryStats;
+	FString Text = FString::Printf(TEXT("Combats : %lld, %.1f echanges en moyenne ; plaies %lld legeres, %lld fortes, %lld graves ; morts %lld sur place, %lld de leurs blessures ; %lld gueries, %lld marques, %lld soins ; blesses %d ; issues :"),
+		(long long)S.Fights, S.Fights > 0 ? (double)S.Exchanges / S.Fights : 0.0, (long long)S.Wounds[1], (long long)S.Wounds[2], (long long)S.Wounds[3],
+		(long long)S.KilledOnSpot, (long long)S.DiedOfWounds, (long long)S.Healed, (long long)S.Marks, (long long)S.CareGiven, World.Injuries.Num());
+	for (int32 e = 1; e < (int32)EFightEnd::Count; ++e) { if (S.ByEnd[e] > 0) { Text += FString::Printf(TEXT(" %s %lld,"), FightEndName((EFightEnd)e), (long long)S.ByEnd[e]); } }
+	return Text;
+}
+
+FString FormatInjurySheet(const FSimWorld& World, FNpcId Npc)
+{
+	static const TCHAR* Severity[] = { TEXT("?"), TEXT("legere"), TEXT("forte"), TEXT("grave") };
+	static const TCHAR* Marks[] = { TEXT("boiterie"), TEXT("bras faible"), TEXT("main perdue"), TEXT("oeil perdu"), TEXT("cicatrice au visage"), TEXT("cicatrice au bras"), TEXT("marque de justice") };
+	FString Text;
+	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; ++k)
+	{
+		const FSimInjury& I = World.Injuries[k];
+		Text += FString::Printf(TEXT("  Blessure %s : %s, faite par %s, encore %d jours, %d soins\n"), Severity[FMath::Min<int32>(3, I.Severity)], FightPartName((EFightPart)I.Part),
+			FightWeaponDef((EFightWeapon)I.Weapon).Name, FMath::Max(0, (I.EndMinute - InjMinute(World)) / (24 * 60)), (int32)I.Care);
+	}
+	const uint32 M = InjMarks(World, Npc);
+	for (int32 b = 0; b < UE_ARRAY_COUNT(Marks); ++b) { if (M & (1u << b)) { Text += FString::Printf(TEXT("  Marque : %s\n"), Marks[b]); } }
+	return Text;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimInjury& I)
+{
+	Ar << I.Npc; Ar << I.Part; Ar << I.Severity; Ar << I.Weapon; Ar << I.Care; Ar << I.StartMinute; Ar << I.EndMinute;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimBodyMarks& M) { Ar << M.Npc; Ar << M.Bits; return Ar; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp` (modifié)

Les noms des options « voler », « il l'évite », « conscience ».

```diff
--- avant
+++ apres
@@ -78,5 +78,5 @@
 		{
 			const FNpcRecord* O = World.FindNpc(K);
-			if (!O || !IsSimulatedNpc(*O) || !O->State.Home.IsValid() || O->State.Home == R.State.Home) { continue; }
+			if (!O || !IsBelievedNpc(World, *O) || !O->State.Home.IsValid() || O->State.Home == R.State.Home) { continue; }
 			const int32 Opinion = GetOpinion(World, R.Identity.Id, K, World.Now);
 			if (Opinion > BestOpinion || (Opinion == BestOpinion && K.Value < BestId))
@@ -380,5 +380,5 @@
 	static const TCHAR* Names[] = { TEXT("Atelier"), TEXT("Champ"), TEXT("Aider"), TEXT("Cuisiner"), TEXT("Porter"), TEXT("Dormir"),
 		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir"), TEXT("Cimetiere"), TEXT("Boire"), TEXT("Dispute"),
-		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner") };
+		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EActivityOption::Count, "un nom par option");
 	return (int32)Option < (int32)EActivityOption::Count ? Names[(int32)Option] : TEXT("?");
@@ -389,5 +389,5 @@
 	static const TCHAR* Names[] = { TEXT("-"), TEXT("capable"), TEXT("zele"), TEXT("gout"), TEXT("urgence"), TEXT("vivres"), TEXT("faim"),
 		TEXT("fatigue"), TEXT("nuit"), TEXT("stress"), TEXT("soir"), TEXT("place"), TEXT("elan"), TEXT("habitude"), TEXT("projet"),
-		TEXT("sociable"), TEXT("famille"), TEXT("danger"), TEXT("emotion"), TEXT("phobie"), TEXT("rupture"), TEXT("chagrin"), TEXT("amitie") };
+		TEXT("sociable"), TEXT("famille"), TEXT("danger"), TEXT("emotion"), TEXT("phobie"), TEXT("rupture"), TEXT("chagrin"), TEXT("amitie"), TEXT("il l'evite"), TEXT("conscience") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EScoreTerm::Count, "un nom par terme");
 	return (int32)Term < (int32)EScoreTerm::Count ? Names[(int32)Term] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp` (modifié)

La fiche montre griefs et plaies.

```diff
--- avant
+++ apres
@@ -167,4 +167,5 @@
 	if (HealthOn(World)) { Text += FormatHealthSheet(World, Id) + TEXT("\n"); }
 	if (TalkOn(World)) { Text += FormatTalkSheet(World, Id) + TEXT("\n"); }
+	if (ConflictOn(World)) { Text += FormatConflictSheet(World, Id) + TEXT("\n") + FormatInjurySheet(World, Id); }   // phase 9
 	SheetAppendHousehold(World, *R, Text);
 	SheetAppendLand(World, *R, Text);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlot.cpp` (nouveau fichier)

Le projet de meurtre, les bagarres, les corps, les recherches, les aveux.

```diff
--- avant
+++ apres
@@ -0,0 +1,546 @@
+#include "Sim/SimPlot.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimCrimeTruth.h"          // permis : ce fichier EXECUTE les actes
+#include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimTenure.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 9A : projets de meurtre, bagarres, corps. Noms prefixes "Plt".
+namespace
+{
+	int32 PltToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 PltMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }
+
+	int32 PltDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), 400 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	int32 PltLower(const FSimWorld& World, FNpcId Author) { return Algo::LowerBoundBy(World.Plots, Author.Value, [](const FSimPlot& P) { return P.Author.Value; }); }
+	int32 PltAt(const FSimWorld& World, FNpcId Author)
+	{
+		const int32 At = PltLower(World, Author);
+		return World.Plots.IsValidIndex(At) && World.Plots[At].Author == Author ? At : INDEX_NONE;
+	}
+
+	void PltSchedule(FSimWorld& World, FSimPlot& P, FSimTime When)
+	{
+		P.Next = FMath::Max<FSimTime>(When, World.Now + 1);
+		ScheduleEvent(World, P.Next, ESimEventType::PlotStep, P.Author);
+	}
+
+	FSimTime PltTomorrow(const FSimWorld& World, int32 Hour) { return ((FSimTime)PltToday(World) + 1) * SimTime::Day + (FSimTime)Hour * 3600; }
+
+	bool PltWalking(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FNpcActivity& A = R.State.Activity;
+		return A.Type != ENpcActivity::None && A.Arrive > World.Now && A.Start <= World.Now && A.From != A.Location;
+	}
+
+	FIntPoint PltCell(const FSimWorld& World, FIntPoint M)
+	{
+		const int32 C = FMath::Max(8, World.Bond.TripCellMeters);
+		auto Floor = [C](int32 V) { return V >= 0 ? V / C : -((-V + C - 1) / C); };
+		return FIntPoint(Floor(M.X), Floor(M.Y));
+	}
+
+	// Un passant dans la meme cellule, maintenant ?
+	bool PltSomeonePasses(const FSimWorld& World, FIntPoint Cell, FNpcId A, FNpcId B)
+	{
+		const TArray<FSimTrip>* List = World.TripsByCell.Find(Cell);
+		if (!List) { return false; }
+		for (const FSimTrip& T : *List)
+		{
+			if (T.Id == A || T.Id == B || T.In > World.Now || T.Out < World.Now || !World.Population.IsValidIndex(T.Index)) { continue; }
+			const FNpcRecord& R = World.Population[T.Index];
+			if (IsSimulatedNpc(R) && R.State.Activity.Start == T.Start && R.State.Activity.Arrive > World.Now) { return true; }
+		}
+		return false;
+	}
+
+	EFightWeapon PltWeapon(const FSimWorld& World, const FNpcRecord& R, bool bKill, int32 Draw)
+	{
+		const FSimLocation* Home = FindLocation(World, R.State.Home);
+		bool bTool = false, bBlade = false;
+		if (Home && World.Catalog.IsValid())
+		{
+			static const FName Sword(TEXT("Epee"));
+			for (const FSimStockLine& L : Home->Stock)
+			{
+				if (L.Quantity <= 0) { continue; }
+				bBlade |= L.Good == Sword;
+				bTool |= L.Durability > 0 && L.GoodIndex != World.Eco.Team;
+			}
+		}
+		if (bKill) { return bBlade ? EFightWeapon::Blade : bTool && Draw < 400 ? EFightWeapon::Tool : EFightWeapon::Knife; }   // un couteau, chaque maison en a un
+		if (Draw >= 1000 - World.Conflict.Plot.KnifePerMille * FMath::Max(0, 100 + PersonalityAt(World, R, EPersonalityAxis::Aggressiveness)) / 100) { return EFightWeapon::Knife; }   // chacun en a un ; le violent le sort plus vite
+		return Draw < 700 ? EFightWeapon::Fists : Draw < 950 || !bTool ? EFightWeapon::Stick : EFightWeapon::Tool;
+	}
+
+	void PltRemove(FSimWorld& World, FNpcId Author)
+	{
+		const int32 At = PltAt(World, Author);
+		if (At != INDEX_NONE) { World.Plots.RemoveAt(At); }
+	}
+
+	const FNpcRecord* PltFriend(const FSimWorld& World, const FNpcRecord& R, FNpcId Not)
+	{
+		const int32 i = (int32)(&R - World.Population.GetData());
+		if (!World.CloseOfIndex.IsValidIndex(i)) { return nullptr; }
+		for (const FSimLinkRef& L : World.CloseOfIndex[i].Link)
+		{
+			if (!World.Population.IsValidIndex(L.Target)) { continue; }
+			const FNpcRecord& F = World.Population[L.Target];
+			if (F.Identity.Id != Not && F.Identity.Id != R.Identity.Id && IsSimulatedNpc(F) && F.GetAgeYears(World.Now) >= 18 && F.State.Spouse != Not
+				&& GetOpinion(World, R.Identity.Id, F.Identity.Id, World.Now) >= World.Conflict.Plot.AskOpinion) { return &F; }
+		}
+		return nullptr;
+	}
+
+	void PltAct(FSimWorld& World, const FSimPlot& P, FIntPoint Meters, FIntPoint Cell)
+	{
+		FPlotStats& S = World.PlotStats;
+		const FPlotRules& Rules = World.Conflict.Plot;
+		++S.Attempts;
+		InterruptActivity(World, P.Author);                      // il y est alle
+		const EFightWeapon Weapon = PltWeapon(World, *World.FindNpc(P.Author), true, PltDraw(World, 1, P.Author.Value, (uint64)P.StartDay));
+		EFightEnd End = FightNow(World, P.Author, P.Target, FLocationId(), EFightIntent::Kill, Weapon, EFightWeapon::Fists, true);
+		const FNpcRecord* Helper = P.Helper.IsValid() ? World.FindNpc(P.Helper) : nullptr;
+		if (Helper && IsSimulatedNpc(*Helper) && World.FindNpc(P.Target)->State.bAlive && End != EFightEnd::None)   // le complice s'en mele
+		{
+			End = FightNow(World, P.Helper, P.Target, FLocationId(), EFightIntent::Kill, EFightWeapon::Stick, EFightWeapon::Fists, false);
+		}
+		const bool bDead = !World.FindNpc(P.Target)->State.bAlive;
+		if (End != EFightEnd::None)
+		{
+			FSimCrime C;
+			C.Author = P.Author;
+			C.Helper = P.Helper;
+			C.Victim = P.Target;
+			C.Amount = 1;
+			C.Kind = (uint8)(bDead ? ECrimeKind::Murder : ECrimeKind::Assault);
+			C.Cause = P.Motive;
+			FCrimeTruth::Record(World, C);
+		}
+		if (bDead)
+		{
+			++S.Murders;
+			++S.MurdersByMotive[P.Motive & 15];
+			FSimCorpse B;
+			B.Npc = P.Target;
+			B.Cell = Cell;
+			B.CellMeters = Meters;
+			B.Day = PltToday(World);
+			B.Hidden = PltDraw(World, 2, P.Author.Value, (uint64)B.Day) < Rules.HidePerMille ? 1 : 0;
+			World.Corpses.Add(B);
+			if (const FNpcRecord* A = World.FindNpc(P.Author); A && A->State.bAlive)
+			{
+				const int32 Virtue = ValueAt(World, *A, ESimValue::Honour) + ValueAt(World, *A, ESimValue::Faith);
+				AddFeeling(World, P.Author, EEmotion::Guilt, FMath::Clamp(300 + 4 * Virtue, 0, 1000), EFeelingCause::TookLife, P.Target.Value);
+				AddFeeling(World, P.Author, EEmotion::Fear, 500, EFeelingCause::TookLife, P.Target.Value);
+			}
+		}
+		else if (End != EFightEnd::None)
+		{
+			// Il a survecu : c'est le meilleur temoin.
+			++S.Survived;
+			WitnessFact(World, P.Target, EFactType::Struck, P.Author, P.Target.Value);
+			AddGrievance(World, P.Target, P.Author, EGrievanceCause::Blows, 2 * World.Conflict.BlowsForce);
+			AddFeeling(World, P.Target, EEmotion::Fear, 800, EFeelingCause::Threatened, P.Author.Value);
+		}
+		if (const FNpcRecord* A = World.FindNpc(P.Author); A && IsSimulatedNpc(*A) && A->State.Activity.Type == ENpcActivity::None)
+		{
+			FSimActivityChoice Home;                              // il rentre chez lui
+			Home.Type = ENpcActivity::Idle;
+			Home.Location = A->State.Home;
+			Home.DurationMinutes = 30;
+			BeginChosenActivity(World, P.Author, Home);
+		}
+	}
+
+	// Il porte cette mort : il l'a tue, et il y pense encore.
+	bool PltHaunted(const FSimWorld& World, FNpcId Npc, FNpcId Dead)
+	{
+		const FSimMoodRecord* M = FindMood(World, Npc);
+		if (!M) { return false; }
+		for (const FSimFeeling& F : M->Slots) { if (F.Peak > 0 && F.Cause == EFeelingCause::TookLife && F.CauseId == Dead.Value) { return true; } }
+		return false;
+	}
+
+	// Qui en voulait au mort ? Ce que CETTE personne sait, dans son carnet. Jamais la verite.
+	FNpcId PltPresumed(const FSimWorld& World, const FNpcRecord& Kin, FNpcId Dead)
+	{
+		const int32 i = (int32)(&Kin - World.Population.GetData());
+		FNpcId Best;
+		int32 BestSure = 0;
+		if (!World.Facts.IsValidIndex(i)) { return Best; }
+		for (const FSimFact& F : World.Facts[i])
+		{
+			const bool bAgainst = F.Object == Dead.Value && (F.Type == EFactType::Threatened || F.Type == EFactType::Struck || F.Type == EFactType::Killed);
+			const int32 Sure = F.Certainty() + (F.Type == EFactType::Killed ? 1000 : 0);
+			if (bAgainst && F.Subject != Kin.Identity.Id && Sure > BestSure) { BestSure = Sure; Best = F.Subject; }
+		}
+		return Best;
+	}
+}
+
+const FSimPlot* FindPlot(const FSimWorld& World, FNpcId Author)
+{
+	const int32 At = PltAt(World, Author);
+	return At == INDEX_NONE ? nullptr : &World.Plots[At];
+}
+
+bool StartPlot(FSimWorld& World, FNpcId Author, FNpcId Target, uint8 Motive)
+{
+	if (!ConflictOn(World) || FindPlot(World, Author)) { return false; }
+	if (!IsAllowedTarget(World, Author, Target, EViolenceKind::Kill)) { ++World.ConflictStats.Refused; return false; }
+	FSimPlot P;
+	P.Author = Author;
+	P.Target = Target;
+	P.StartDay = PltToday(World);
+	P.Motive = Motive;
+	const int32 At = PltLower(World, Author);
+	World.Plots.Insert(P, At);
+	++World.PlotStats.Started;
+	PltSchedule(World, World.Plots[At], PltTomorrow(World, 8 + PltDraw(World, 3, Author.Value, (uint64)P.StartDay, 11)));
+	return true;
+}
+
+void ExecutePlotStep(FSimWorld& World, FNpcId Author)
+{
+	const int32 At = PltAt(World, Author);
+	if (At == INDEX_NONE || World.Plots[At].Next != World.Now) { return; }   // perime
+	FPlotStats& S = World.PlotStats;
+	const FPlotRules& Rules = World.Conflict.Plot;
+	const FSimPlot P = World.Plots[At];
+	const FNpcRecord* A = World.FindNpc(Author);
+	const FNpcRecord* T = World.FindNpc(P.Target);
+	if (!ConflictOn(World) || !A || !IsSimulatedNpc(*A) || !T || !T->State.bAlive || !IsAllowedTarget(World, Author, P.Target, EViolenceKind::Kill)) { PltRemove(World, Author); ++S.Abandoned; return; }
+	const int32 Today = PltToday(World);
+
+	// Une fois par jour, il repense a ce qu'il va faire.
+	const bool bFirstToday = P.Stage != (uint8)EPlotStage::Wait || P.Tries % Rules.WaitStepsPerDay == 0;
+	if (bFirstToday)
+	{
+		const FSimGrievance* G = FindGrievance(World, Author, P.Target);
+		const int32 Nerve = Rules.NervePerMille + ValueAt(World, *A, ESimValue::Honour) - PersonalityAt(World, *A, EPersonalityAxis::Courage) / 2 + EmotionLevel(World, *A, EEmotion::Fear) / 10;
+		const bool bStill = G && WeighConflict(World, *G).Act == EConflictAct::Murder;
+		if (!bStill || Today - P.StartDay > Rules.MaxDays || IsBedridden(World, Author) || PltDraw(World, 4, Author.Value, (uint64)Today) < Nerve)
+		{
+			PltRemove(World, Author);
+			++S.Abandoned;
+			return;
+		}
+	}
+
+	FSimPlot& Mine = World.Plots[At];
+	if (P.Stage == (uint8)EPlotStage::Observe)
+	{
+		// Il le voit partir de quelque part : il retient l'heure.
+		const FNpcActivity& X = T->State.Activity;
+		if (X.Type != ENpcActivity::None && X.From != X.Location && X.Arrive > X.Start && Today == (int32)(X.Start / SimTime::Day))
+		{
+			++Mine.Sightings;
+			Mine.Hour = (uint8)((X.Start % SimTime::Day) / 3600);
+		}
+		if (Mine.Sightings >= Rules.Sightings) { Mine.Stage = (uint8)EPlotStage::Prepare; }
+		PltSchedule(World, Mine, PltTomorrow(World, 8 + PltDraw(World, 3, Author.Value, (uint64)Today, 11)));
+		return;
+	}
+	if (P.Stage == (uint8)EPlotStage::Prepare)
+	{
+		// Il en parle, parfois, a quelqu'un de confiance. Dans tous les cas, l'autre SAIT qu'il lui en veut.
+		const FNpcRecord* F = PltDraw(World, 5, Author.Value, (uint64)Today) < Rules.AskFriendPerMille ? PltFriend(World, *A, P.Target) : nullptr;
+		if (F)
+		{
+			const FNpcId Friend = F->Identity.Id;
+			const int32 Aggressive = PersonalityAt(World, *F, EPersonalityAxis::Aggressiveness), Honour = ValueAt(World, *F, ESimValue::Honour);
+			const bool bYes = Aggressive >= 20 && Honour <= 40 && IsAllowedTarget(World, Friend, P.Target, EViolenceKind::Kill);
+			WitnessFact(World, Friend, EFactType::Threatened, Author, P.Target.Value);
+			if (bYes) { World.Plots[PltAt(World, Author)].Helper = Friend; ++S.Helped; }
+			else if (Honour >= 60)
+			{
+				const int32 Row = World.Grievances.IndexOfByPredicate([&P](const FSimGrievance& G) { return G.Holder == P.Author && G.Target == P.Target; });
+				if (Row != INDEX_NONE) { World.Grievances[Row].Force = (int16)(World.Grievances[Row].Force * 6 / 10); }
+				PltRemove(World, Author);
+				++S.Dissuaded;
+				++S.Abandoned;
+				return;
+			}
+		}
+		FSimPlot& Now = World.Plots[PltAt(World, Author)];
+		Now.Stage = (uint8)EPlotStage::Wait;
+		PltSchedule(World, Now, PltTomorrow(World, Now.Hour));
+		return;
+	}
+
+	// Attendre : la cible passe-t-elle, seule ?
+	const FIntPoint Meters = NpcPositionMeters(World, *T, World.Now);
+	const FIntPoint Cell = PltCell(World, Meters);
+	if (PltWalking(World, *T) && !PltSomeonePasses(World, Cell, Author, P.Target))
+	{
+		const int32 Row = World.Grievances.IndexOfByPredicate([&P](const FSimGrievance& G) { return G.Holder == P.Author && G.Target == P.Target; });
+		if (Row != INDEX_NONE) { World.Grievances[Row].Stage = 5; World.Grievances[Row].LastDay = Today; }
+		++World.ConflictStats.Acts[(int32)EConflictAct::Murder];
+		PltRemove(World, Author);
+		PltAct(World, P, Meters, Cell);
+		return;
+	}
+	++Mine.Tries;
+	if (Mine.Tries >= 5 * Rules.WaitStepsPerDay) { PltRemove(World, Author); ++S.NoChance; ++S.Abandoned; return; }
+	// Il guette pres de la : la cible finira par sortir. Cinq secondes apres la fin de ce qu'elle fait, elle est dehors, ou deja a autre chose.
+	const FSimTime Out = T->State.Activity.Type != ENpcActivity::None ? T->State.Activity.End + 5 : World.Now + 600;
+	const bool bToday = Mine.Tries % Rules.WaitStepsPerDay != 0 && Out > World.Now && Out - (FSimTime)Today * SimTime::Day < (FSimTime)(Mine.Hour + Rules.WaitHours) * 3600;
+	if (!bToday) { Mine.Tries += Rules.WaitStepsPerDay - 1 - (Mine.Tries - 1) % Rules.WaitStepsPerDay; }   // la journee est perdue
+	PltSchedule(World, Mine, bToday ? Out : PltTomorrow(World, Mine.Hour));
+}
+
+EFightEnd ExecuteBrawl(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
+{
+	const FPlotRules& Rules = World.Conflict.Plot;
+	const FNpcRecord* RA = World.FindNpc(A);
+	const FNpcRecord* RB = World.FindNpc(B);
+	if (!RA || !RB || !IsAllowedTarget(World, A, B, EViolenceKind::Assault)) { ++World.ConflictStats.Refused; return EFightEnd::None; }
+	const uint64 Pair = SimSeed::Combine(A.Value, B.Value), When = (uint64)PltMinute(World);
+
+	// Ceux qui sont la, huit au plus. Un seul suffit pour les separer.
+	TArray<FNpcId, TInlineAllocator<8>> Seen;
+	const int32 L = (int32)Where.Value - 1;
+	if (Where.IsValid() && World.OccupantsOfLocation.IsValidIndex(L))
+	{
+		for (const FSimOccupant& O : World.OccupantsOfLocation[L])
+		{
+			if (O.Id == A || O.Id == B || Seen.Num() >= Rules.MaxBystanders || !World.Population.IsValidIndex(O.Index)) { continue; }
+			const FNpcRecord& X = World.Population[O.Index];
+			if (IsSharingPlace(X, Where, World.Now) && X.State.Activity.Arrive <= World.Now && X.State.Activity.Type != ENpcActivity::Sleep && X.GetAgeYears(World.Now) >= 7) { Seen.Add(O.Id); }
+		}
+	}
+	bool bStopped = false;
+	for (const FNpcId X : Seen)
+	{
+		const FNpcRecord* R = World.FindNpc(X);
+		if (R->GetAgeYears(World.Now) < 16) { continue; }        // un enfant regarde, ou s'enfuit
+		const int32 Brave = Rules.BystanderStops * (1000 + 5 * PersonalityAt(World, *R, EPersonalityAxis::Courage)) / 1000;
+		if (PltDraw(World, 6, SimSeed::Combine(Pair, X.Value), When) < Brave)
+		{
+			bStopped = true;
+			AddService(World, B, X, EServiceKind::Defence, 20);
+			break;
+		}
+	}
+	const EFightWeapon WA = PltWeapon(World, *RA, false, PltDraw(World, 7, Pair, When)), WB = PltWeapon(World, *RB, false, PltDraw(World, 8, Pair, When));
+	const EFightEnd End = FightNow(World, A, B, Where, EFightIntent::Brawl, WA, WB, false, bStopped ? 1 : MAX_int32);
+	if (End == EFightEnd::None) { return End; }
+	++World.PlotStats.Brawls;
+	World.PlotStats.Separated += End == EFightEnd::Stopped ? 1 : 0;
+	FSimCrime C;
+	C.Author = A;
+	C.Victim = B;
+	C.Where = Where;
+	C.Amount = 1;
+	C.Kind = (uint8)ECrimeKind::Assault;
+	if (const FSimGrievance* G = FindGrievance(World, A, B)) { C.Cause = (uint8)G->Cause(); }
+	FCrimeTruth::Record(World, C);
+	WitnessFact(World, B, EFactType::Struck, A, B.Value);
+	for (const FNpcId X : Seen) { WitnessFact(World, X, EFactType::Struck, A, B.Value); }
+	AddGrievance(World, B, A, EGrievanceCause::Blows, World.Conflict.BlowsForce);
+	return End;
+}
+
+bool TavernBlows(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
+{
+	if (!Where.IsValid() || Where != World.RelaxLocation) { return false; }
+	const int32 Hour = (int32)((World.Now % SimTime::Day) / 3600);
+	if (Hour < 17 && Hour > 1) { return false; }
+	const FNpcRecord* RA = World.FindNpc(A);
+	const FNpcRecord* RB = World.FindNpc(B);
+	if (!RA || !RB) { return false; }
+	// Le caractere des deux, la rancune ; et la biere, pour tout le monde.
+	const int32 PA = PersonalityAt(World, *RA, EPersonalityAxis::Aggressiveness), PB = PersonalityAt(World, *RB, EPersonalityAxis::Aggressiveness);
+	const int32 Opinion = FMath::Min(GetOpinion(World, A, B, World.Now), GetOpinion(World, B, A, World.Now));
+	const int64 Chance = (int64)World.Conflict.Plot.TavernBlowsPerMillion * FMath::Max(0, 100 + PA + PB) / 100 * (Opinion < 0 ? 100 - 5 * Opinion : FMath::Max(20, 100 - 2 * Opinion)) / 100;
+	const uint64 Pair = SimSeed::Combine(FMath::Min(A.Value, B.Value), FMath::Max(A.Value, B.Value));
+	if (PltDraw(World, 14, Pair, (uint64)PltMinute(World), 999999) >= Chance || !IsAllowedTarget(World, A, B, EViolenceKind::Assault)) { return false; }
+	++World.PlotStats.Tavern;
+	const bool bFirst = PA > PB || (PA == PB && A.Value < B.Value);
+	return ExecuteBrawl(World, bFirst ? A : B, bFirst ? B : A, Where) != EFightEnd::None;
+}
+
+void DyingOfWounds(FSimWorld& World, FNpcId Npc, int32 WoundDay)
+{
+	const FNpcRecord* D = World.FindNpc(Npc);
+	const int32 At = D ? (int32)(D - World.Population.GetData()) : INDEX_NONE;
+	if (!ConflictOn(World) || !World.Facts.IsValidIndex(At)) { return; }
+	FNpcId Striker;                                              // ce que LE BLESSE sait
+	for (const FSimFact& F : World.Facts[At]) { if (F.Type == EFactType::Struck && F.Object == Npc.Value && FMath::Abs(FactDay(*D, F) - WoundDay) <= 1) { Striker = F.Subject; } }
+	if (!Striker.IsValid()) { return; }
+	++World.PlotStats.WoundDeaths;
+	FNpcId Plaintiff;
+	TArray<FNpcId, TInlineAllocator<16>> Kin;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.Identity.Id == Npc || R.Identity.Id == Striker || R.GetAgeYears(World.Now) < 16) { continue; }
+		const FNpcIdentity& I = R.Identity;
+		if (R.State.Home == D->State.Home || R.State.Spouse == Npc || I.Mother == Npc || I.Father == Npc || D->Identity.Mother == I.Id || D->Identity.Father == I.Id) { Kin.Add(I.Id); }
+	}
+	for (const FNpcId K : Kin)
+	{
+		if (!Plaintiff.IsValid()) { Plaintiff = K; WitnessFact(World, K, EFactType::Killed, Striker, Npc.Value, 900); }   // les autres l'apprendront de lui
+		AddGrievance(World, K, Striker, EGrievanceCause::KinKilled, World.Conflict.KinForce);
+	}
+	const FNpcRecord* S = World.FindNpc(Striker);
+	if (S && IsSimulatedNpc(*S)) { AddFeeling(World, Striker, EEmotion::Guilt, FMath::Clamp(200 + 4 * (ValueAt(World, *S, ESimValue::Honour) + ValueAt(World, *S, ESimValue::Faith)), 0, 1000), EFeelingCause::TookLife, Npc.Value); }
+}
+
+void QuarrelMayTurnToBlows(FSimWorld& World, FNpcId A, FNpcId B)
+{
+	if (!ConflictOn(World) || !IsAllowedTarget(World, A, B, EViolenceKind::Assault)) { return; }
+	if (PltDraw(World, 13, SimSeed::Combine(A.Value, B.Value), (uint64)PltMinute(World)) < World.Conflict.Plot.QuarrelBlowsPerMille) { ScheduleEvent(World, World.Now + 60, ESimEventType::Brawl, A, B); }
+}
+
+void CorpsesOnTrip(FSimWorld& World, FNpcId Walker, FIntPoint Cell, FSimTime When)
+{
+	const FPlotRules& Rules = World.Conflict.Plot;
+	for (const FSimCorpse& C : World.Corpses)                    // vide presque toujours ; quelques lignes au pire
+	{
+		if (C.Cell != Cell || C.Npc == Walker) { continue; }
+		if (PltHaunted(World, Walker, C.Npc)) { continue; }        // celui qui l'a laisse la ne donne pas l'alerte
+		if (PltDraw(World, 9, SimSeed::Combine(Walker.Value, C.Npc.Value), (uint64)(When / 60)) >= (C.Hidden ? Rules.FoundHidden : Rules.FoundVisible)) { continue; }
+		ScheduleEvent(World, FMath::Max(When, World.Now + 1), ESimEventType::CorpseFound, Walker, C.Npc);
+	}
+}
+
+void ExecuteCorpseFound(FSimWorld& World, FNpcId Finder, FNpcId Dead)
+{
+	const int32 At = World.Corpses.IndexOfByPredicate([Dead](const FSimCorpse& C) { return C.Npc == Dead; });
+	const FNpcRecord* F = World.FindNpc(Finder);
+	if (At == INDEX_NONE || !F || !IsSimulatedNpc(*F)) { return; }   // deja trouve
+	const FSimCorpse Body = World.Corpses[At];
+	World.Corpses.RemoveAt(At);
+	++World.PlotStats.Found;
+	AddFeeling(World, Finder, EEmotion::Fear, 500, EFeelingCause::Danger, 0);
+	const FNpcRecord* D = World.FindNpc(Dead);
+	TArray<FNpcId, TInlineAllocator<16>> Kin;                    // avant la mort connue : le conjoint sera efface
+	if (D)
+	{
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
+			const FNpcIdentity& I = R.Identity;
+			const bool bKin = R.State.Spouse == Dead || I.Mother == Dead || I.Father == Dead || D->Identity.Mother == I.Id || D->Identity.Father == I.Id
+				|| (I.Mother.IsValid() && I.Mother == D->Identity.Mother);
+			if (bKin) { Kin.Add(I.Id); }
+		}
+	}
+	RevealDeath(World, Dead, Finder);
+	for (const FNpcId K : Kin)
+	{
+		const FNpcRecord* R = World.FindNpc(K);
+		const FNpcId Presumed = R ? PltPresumed(World, *R, Dead) : FNpcId();
+		if (Presumed.IsValid()) { AddGrievance(World, K, Presumed, EGrievanceCause::KinKilled, World.Conflict.KinForce); }
+	}
+}
+
+void PlotVillageDay(FSimWorld& World)
+{
+	if (!ConflictOn(World)) { return; }
+	const FPlotRules& Rules = World.Conflict.Plot;
+	const int32 Today = PltToday(World);
+	World.PlotStats.FoundLate += World.Corpses.RemoveAll([&World](const FSimCorpse& C) { return !IsDeathHidden(World, C.Npc); });   // cru mort apres une longue absence
+
+	// La maison s'inquiete des la premiere nuit : on cherche trois jours.
+	for (int32 k = 0; k < World.Corpses.Num(); ++k)
+	{
+		const FSimCorpse C = World.Corpses[k];
+		const FNpcRecord* D = World.FindNpc(C.Npc);
+		if (!D || Today - C.Day < 1 || Today - C.Day > Rules.SearchDays) { continue; }
+		const FNpcId Asker = HouseholdHead(World, D->State.Home);
+		if (!Asker.IsValid()) { continue; }                      // il vivait seul : personne ne s'inquiete
+		TArray<FNpcId, TInlineAllocator<10>> Team;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (Team.Num() >= Rules.SearchMax) { break; }
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16 || R.GetAgeYears(World.Now) > 65 || IsBedridden(World, R.Identity.Id)) { continue; }
+			if (R.State.Home == D->State.Home || GetOpinion(World, R.Identity.Id, C.Npc, World.Now) >= 20) { Team.Add(R.Identity.Id); }
+		}
+		if (Team.Num() == 0) { continue; }
+		for (const FNpcId X : Team) { if (X != Asker) { AddService(World, Asker, X, EServiceKind::Search, 10); } }
+		const int32 Chance = (C.Hidden ? Rules.SearchHidden : Rules.SearchVisible) * Team.Num() / Rules.SearchMax;
+		if (PltDraw(World, 10, C.Npc.Value, (uint64)Today) < Chance)
+		{
+			++World.PlotStats.FoundBySearch;
+			ScheduleEvent(World, World.Now + 6 * 3600, ESimEventType::CorpseFound, Team[PltDraw(World, 11, C.Npc.Value, (uint64)Today, Team.Num() - 1)], C.Npc);
+		}
+	}
+
+	// Le remords : il peut avouer seul. On part de ce qu'IL ressent, jamais du registre.
+	TArray<TPair<FNpcId, FNpcId>, TInlineAllocator<8>> Sorry;
+	for (const FSimMoodRecord& M : World.Moods) for (const FSimFeeling& F : M.Slots)
+	{
+		if (F.Peak > 0 && F.Type == EEmotion::Guilt && F.Cause == EFeelingCause::TookLife) { Sorry.Add({ M.Npc, FNpcId(F.CauseId) }); }
+	}
+	for (const TPair<FNpcId, FNpcId>& X : Sorry)
+	{
+		const FNpcId Killer = X.Key, Victim = X.Value;
+		const FNpcRecord* A = World.FindNpc(Killer);
+		if (!A || !IsSimulatedNpc(*A) || EmotionLevel(World, *A, EEmotion::Guilt) < Rules.ConfessGuilt) { continue; }
+		if (FMath::Max(ValueAt(World, *A, ESimValue::Honour), ValueAt(World, *A, ESimValue::Faith)) < Rules.ConfessValue) { continue; }
+		if (World.Confessions.ContainsByPredicate([&](const FSimConfession& C) { return C.Npc == Killer && C.Victim == Victim; })) { continue; }
+		if (PltDraw(World, 12, Killer.Value, (uint64)Today) >= Rules.ConfessPerMille) { continue; }
+		World.Confessions.Add({ Killer, Victim, Today });
+		++World.PlotStats.Confessed;
+		const FNpcRecord* D = World.FindNpc(Victim);
+		const FNpcId Head = D ? HouseholdHead(World, D->State.Home) : FNpcId();
+		if (!Head.IsValid() || Head == Killer) { continue; }
+		WitnessFact(World, Head, EFactType::Killed, Killer, Victim.Value);
+		if (World.Corpses.ContainsByPredicate([Victim](const FSimCorpse& C) { return C.Npc == Victim; })) { ExecuteCorpseFound(World, Head, Victim); }   // il a dit ou
+	}
+	TArray<FSimCrime>& Rows = FCrimeTruth::MutableRows(World);
+	Rows.RemoveAll([Today, &Rules](const FSimCrime& C) { return C.Kind != (uint8)ECrimeKind::Murder && Today - C.Minute / (24 * 60) > Rules.KeepSmallCrimeDays; });
+}
+
+bool ValidatePlots(const FSimWorld& World, FString& OutError)
+{
+	for (int32 k = 0; k < World.Plots.Num(); ++k)
+	{
+		const FSimPlot& P = World.Plots[k];
+		if (P.Author == P.Target || !World.FindNpc(P.Author) || !World.FindNpc(P.Target) || P.Stage >= (uint8)EPlotStage::Count || (k > 0 && World.Plots[k - 1].Author.Value >= P.Author.Value)) { OutError = TEXT("projet incoherent"); return false; }
+	}
+	for (const FSimCorpse& C : World.Corpses)
+	{
+		const FNpcRecord* R = World.FindNpc(C.Npc);
+		if (!R || R->State.bAlive) { OutError = TEXT("le corps d'un vivant"); return false; }
+	}
+	return true;
+}
+
+FString DescribePlots(const FSimWorld& World)
+{
+	const FPlotStats& S = World.PlotStats;
+	FString Text = FString::Printf(TEXT("Meurtres : %lld projets, %lld abandonnes (%lld dissuades, %lld sans occasion), %lld tentatives, %lld morts, %lld survivants ; %lld complices ; corps : %lld trouves dont %lld par la recherche, %lld jamais ; %lld aveux ; %d caches ; bagarres %lld dont %lld separees ; motifs :"),
+		(long long)S.Started, (long long)S.Abandoned, (long long)S.Dissuaded, (long long)S.NoChance, (long long)S.Attempts, (long long)S.Murders, (long long)S.Survived, (long long)S.Helped,
+		(long long)S.Found, (long long)S.FoundBySearch, (long long)S.FoundLate, (long long)S.Confessed, World.Corpses.Num(), (long long)S.Brawls, (long long)S.Separated);
+	for (int32 c = 0; c < (int32)EGrievanceCause::Count && c < 16; ++c) { if (S.MurdersByMotive[c] > 0) { Text += FString::Printf(TEXT(" %s %lld,"), GrievanceCauseName((EGrievanceCause)c), (long long)S.MurdersByMotive[c]); } }
+	return Text;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimPlot& P)
+{
+	Ar << P.Author; Ar << P.Target; Ar << P.Helper; Ar << P.StartDay; Ar << P.Motive; Ar << P.Stage; Ar << P.Hour; Ar << P.Sightings; Ar << P.Tries; Ar << P.Next;
+	return Ar;
+}
+FArchive& operator<<(FArchive& Ar, FSimCorpse& C)
+{
+	Ar << C.Npc; Ar << C.Cell.X; Ar << C.Cell.Y; Ar << C.CellMeters.X; Ar << C.CellMeters.Y; Ar << C.Day; Ar << C.Hidden;
+	return Ar;
+}
+FArchive& operator<<(FArchive& Ar, FSimConfession& C) { Ar << C.Npc; Ar << C.Victim; Ar << C.Day; return Ar; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimService.cpp` (modifié)

`IsBelievedNpc` : on compte encore sur quelqu'un dont on ignore la mort.

```diff
--- avant
+++ apres
@@ -45,5 +45,5 @@
 		{
 			const FNpcRecord* O = Id.IsValid() ? World.FindNpc(Id) : nullptr;
-			if (O && IsSimulatedNpc(*O) && O->State.Home.IsValid() && O->State.Home != Mine) { Out.AddUnique(O->State.Home); }
+			if (O && IsBelievedNpc(World, *O) && O->State.Home.IsValid() && O->State.Home != Mine) { Out.AddUnique(O->State.Home); }
 		};
 		AddPerson(Asker.Identity.Father);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp` (modifié)

Les noms de trois raisons d'opinion.

```diff
--- avant
+++ apres
@@ -80,4 +80,7 @@
 		case EOpinionReason::Separation:    return TEXT("Separation");
 		case EOpinionReason::FamilyAlliance: return TEXT("FamilyAlliance");
+		case EOpinionReason::Envy:          return TEXT("Envy");
+		case EOpinionReason::Slander:       return TEXT("Slander");
+		case EOpinionReason::Blows:         return TEXT("Blows");
 		case EOpinionReason::Count:         break;
 		}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTalk.cpp` (modifié)

La table des faits : combien chacun coûte en réputation, et combien de temps on s'en souvient.

```diff
--- avant
+++ apres
@@ -41,4 +41,14 @@
 		{ TEXT("a aide le village"),         25,    0,  800,  1825, ESimValue::Count,  false, false, false },
 		{ TEXT("a tue"),                    -60,  500, 1000, 43800, ESimValue::Count,  false, false, true  },
+		{ TEXT("a vole"),                   -20,  300,  800,  1825, ESimValue::Honour, false, false, false },
+		{ TEXT("a menace"),                 -15,  200,  700,  1095, ESimValue::Count,  false, false, false },
+		{ TEXT("a saccage le bien de"),     -25,  300,  800,  1825, ESimValue::Honour, false, false, false },
+		{ TEXT("a frappe"),                 -20,  200,  800,  1825, ESimValue::Count,  false, false, false },
+		{ TEXT("a mis le feu chez"),        -45,  400, 1000, 14600, ESimValue::Count,  false, false, true  },
+		{ TEXT("a accuse a tort"),          -35,  500,  900,  7300, ESimValue::Honour, false, false, false },
+		{ TEXT("a paye le prevot"),         -25,  700,  800,  3650, ESimValue::Honour, false, false, false },
+		{ TEXT("a ete juge coupable"),      -20,  100,  900,  7300, ESimValue::Honour, false, false, false },
+		{ TEXT("est hors la loi"),          -20,  100,  900,  7300, ESimValue::Count,  false, false, false },
+		{ TEXT("aide le hors-la-loi"),      -15,  700,  800,  3650, ESimValue::Count,  false, false, false },
 	};
 	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");
@@ -414,4 +424,5 @@
 			World.TalkStats.FalseJealousy += C && C->Kind == (uint8)ECourtshipKind::Affair ? 0 : 1;
 			AddFeeling(World, Owner, EEmotion::Jealousy, T.JealousyForce * F.Certainty() / TlkOne, EFeelingCause::Betrayed, Spouse.Value);
+			ConflictOnRival(World, Owner, F.Subject == Spouse ? FNpcId(F.Object) : F.Subject);   // phase 9 : jamais contre le conjoint
 			return;
 		}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTheft.cpp` (nouveau fichier)

Choisir, prendre, être surpris, remarquer.

```diff
--- avant
+++ apres
@@ -0,0 +1,433 @@
+#include "Sim/SimTheft.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimCrimeTruth.h"          // permis : ce fichier EXECUTE les actes
+#include "Sim/SimBond.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimFarm.h"
+#include "Sim/SimFire.h"
+#include "Sim/SimTenure.h"
+#include "Sim/SimUtility.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimCalendar.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 9A : voler et saccager. Noms prefixes "Thf".
+namespace
+{
+	constexpr int32 ThfOne = 1000;
+	int32 ThfToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 ThfDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), 200 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	bool ThfIsField(const FSimWorld& World, FLocationId Where)
+	{
+		const FSimParcel* P = FindParcel(World, Where);
+		return P && P->Home != Where;
+	}
+
+	// Une sole mure dont personne n'a encore rien rentre : la seule que l'on puisse couper sans fausser les comptes.
+	int32 ThfRipeSole(const FSimWorld& World, const FSimParcel& P, bool bGreenToo)
+	{
+		int32 Best = INDEX_NONE, BestKg = 0;
+		for (int32 s = 0; s < UE_ARRAY_COUNT(P.Soles); ++s)
+		{
+			const FSimSole& S = P.Soles[s];
+			const EFarmStep Step = World.Farm.Year[S.Stage].Step;
+			if (S.Crop == ECrop::None || S.Done != 0 || !(Step == EFarmStep::Harvest || (bGreenToo && Step == EFarmStep::Weed))) { continue; }
+			const int32 Kg = SoleYieldKg(World.Farm, P, s);
+			if (Kg > BestKg) { BestKg = Kg; Best = s; }
+		}
+		return Best;
+	}
+
+	// Coupe une part de ce qui est debout ; renvoie les kilos en moins. Le Ledger ne connait pas encore ce grain : il n'a jamais ete rentre.
+	int32 ThfCut(FSimWorld& World, FSimParcel& P, int32 Sole, int32 PerMille)
+	{
+		const int32 Before = SoleYieldKg(World.Farm, P, Sole);
+		P.Soles[Sole].Sown = (uint16)((int32)P.Soles[Sole].Sown * (ThfOne - FMath::Clamp(PerMille, 0, ThfOne)) / ThfOne);
+		return FMath::Max(0, Before - SoleYieldKg(World.Farm, P, Sole));
+	}
+
+	FSimParcel* ThfParcel(FSimWorld& World, FLocationId Where) { return const_cast<FSimParcel*>(FindParcel(World, Where)); }
+
+	// Quelqu'un de la maison y est, et ne dort pas ?
+	FNpcId ThfSomeoneHome(const FSimWorld& World, FLocationId Where, FNpcId Thief, int32& OutSleepers)
+	{
+		OutSleepers = 0;
+		const int32 L = (int32)Where.Value - 1;
+		FNpcId Awake;
+		if (!World.OccupantsOfLocation.IsValidIndex(L)) { return Awake; }
+		for (const FSimOccupant& O : World.OccupantsOfLocation[L])
+		{
+			if (O.Id == Thief || !World.Population.IsValidIndex(O.Index)) { continue; }
+			const FNpcRecord& X = World.Population[O.Index];
+			if (!IsSimulatedNpc(X) || !IsSharingPlace(X, Where, World.Now) || X.State.Activity.Arrive > World.Now || X.GetAgeYears(World.Now) < 7) { continue; }
+			if (X.State.Activity.Type == ENpcActivity::Sleep) { ++OutSleepers; continue; }
+			if (!Awake.IsValid() || X.Identity.Id.Value < Awake.Value) { Awake = X.Identity.Id; }
+		}
+		return Awake;
+	}
+
+	void ThfLoot(FSimWorld& World, FNpcId Holder, FLocationId From, FName Good, int32 Quantity)
+	{
+		FSimLoot L;
+		L.Holder = Holder;
+		L.From = From;
+		L.Day = ThfToday(World);
+		L.Quantity = Quantity;
+		L.Good = Good;
+		World.Loot.Insert(L, Algo::UpperBoundBy(World.Loot, Holder.Value, [](const FSimLoot& X) { return X.Holder.Value; }));
+	}
+
+	// Ce que le chef du foyer pourra constater. Decide ici, dit au matin.
+	void ThfMissing(FSimWorld& World, FLocationId Home, FNpcId Head, FName Good, int32 Taken, int32 Before, bool bBroken)
+	{
+		const FNpcRecord* H = World.FindNpc(Head);
+		if (!H || !TheftNoticed(Taken, Before, PersonalityAt(World, *H, EPersonalityAxis::Discipline))) { ++World.TheftStats.Unnoticed; return; }
+		++World.TheftStats.Noticed;
+		FSimMissing M;
+		M.Home = Home;
+		M.Day = ThfToday(World);
+		M.Quantity = Taken;
+		M.Good = Good;
+		M.bBroken = bBroken ? 1 : 0;
+		World.Missing.Add(M);
+	}
+
+	void ThfRecord(FSimWorld& World, ECrimeKind Kind, EGrievanceCause Cause, FNpcId Author, FNpcId Victim, FLocationId Where, FName Good, int32 Amount)
+	{
+		FSimCrime C;
+		C.Author = Author;
+		C.Victim = Victim;
+		C.Where = Where;
+		C.Amount = Amount;
+		C.Good = Good;
+		C.Kind = (uint8)Kind;
+		C.Cause = (uint8)Cause;
+		FCrimeTruth::Record(World, C);
+	}
+
+	FName ThfGoodName(const FSimLocation& L, FGoodIndex Good)
+	{
+		for (const FSimStockLine& S : L.Stock) { if (S.GoodIndex == Good) { return S.Good; } }
+		return FName();
+	}
+}
+
+bool TheftNoticed(int32 Taken, int32 StockBefore, int32 Discipline)
+{
+	if (Taken <= 0 || StockBefore <= 0) { return false; }
+	return (int64)Taken * ThfOne >= (int64)(100 - Discipline / 2) * StockBefore;
+}
+
+int32 TheftMoral(const FTheftRules& Rules, int32 Honour, int32 Faith, int32 PastThefts, bool bHungry, bool bChildHungry)
+{
+	int32 Moral = ThfOne * (FMath::Clamp(Honour, 0, 100) + FMath::Clamp(Faith, 0, 100)) / 200;
+	Moral = Moral * (ThfOne - FMath::Min(Rules.HabitMax, Rules.HabitPerTheft * PastThefts)) / ThfOne;
+	return bChildHungry ? Moral / 3 : bHungry ? Moral / 2 : Moral;
+}
+
+void AddTheftOptions(const FSimWorld& World, const FNpcRecord& R, const FHomeFood& Food, FActivityOptions& Options)
+{
+	using namespace SimUtility;
+	const FTheftRules& T = World.Conflict.Theft;
+	if (!ConflictOn(World) || !World.Eco.IsReady() || R.GetAgeYears(World.Now) < T.MinAge) { return; }
+	const bool bHungry = R.State.HungryDays >= 1 || Food.DaysLeft < T.HungryBelowDays;
+	const int32 Honour = ValueAt(World, R, ESimValue::Honour);
+	const bool bGreedy = !bHungry && ValueAt(World, R, ESimValue::Money) >= T.GreedMoney && Honour <= T.GreedHonour
+		&& ThfDraw(World, 1, R.Identity.Id.Value, (uint64)ThfToday(World)) < T.GreedPerMille;
+	if (!bHungry && !bGreedy) { return; }                        // sans motif, l'option n'existe pas
+	if (ThfToday(World) - FCrimeTruth::ThiefLastDay(World, R.Identity.Id) < T.WaitDays) { return; }   // il se souvient de ce qu'il a fait
+	const int32 h = (int32)R.State.Home.Value - 1;
+	const int32 Me = (int32)(&R - World.Population.GetData());
+	if (!World.NeighboursOfLocation.IsValidIndex(h) || !World.Population.IsValidIndex(Me)) { return; }
+
+	// Six maisons au plus, parmi celles qu'il connait. Il CROIT savoir s'il y a quelqu'un : il se trompe parfois.
+	const bool bNight = Daylight(World.Now) < 300;
+	FLocationId Where;
+	int32 BestPull = 0;
+	int32 Reads = 0;
+	auto Look = [&](int32 L)
+	{
+		if (Reads >= T.Homes || L == h || !World.Locations.IsValidIndex(L) || World.Locations[L].Kind != ELocationKind::House || World.Locations[L].Mouths == 0) { return; }
+		++Reads;
+		const FSimLocation& Home = World.Locations[L];
+		// La nuit, un champ mur : personne n'y dort.
+		const FSimParcel* P = bNight && bHungry ? FindParcel(World, Home.Id) : nullptr;
+		if (P && ThfRipeSole(World, *P, false) != INDEX_NONE && P->Place.IsValid())
+		{
+			if (700 > BestPull) { BestPull = 700; Where = P->Place; }
+			return;
+		}
+		int32 Worth = 0;
+		if (bHungry)
+		{
+			int32 Kg = 0;
+			for (const FGoodIndex F : World.Eco.Foods) { Kg += SimStock::Count(Home, F) / FMath::Max(1, World.Economy.PortionsPerKg); }
+			for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Kg += SimStock::Count(Home, World.Eco.Crop[c]); }
+			Worth = Ramp(Kg, 0, 200);                            // un tas de grain se voit
+		}
+		else { Worth = Ramp((int32)FMath::Clamp<int64>(Home.Money, 0, 100000), 0, 400); }
+		int32 Sleepers = 0;
+		const bool bSomeone = ThfSomeoneHome(World, Home.Id, R.Identity.Id, Sleepers).IsValid() || Sleepers > 0;
+		const bool bWrong = ThfDraw(World, 2, SimSeed::Combine(R.Identity.Id.Value, Home.Id.Value), (uint64)ThfToday(World)) < 200;
+		if (bSomeone != bWrong) { Worth = Worth * 150 / ThfOne; }
+		if (Worth > BestPull) { BestPull = Worth; Where = Home.Id; }
+	};
+	if (World.CloseOfIndex.IsValidIndex(Me))
+	{
+		for (const FSimLinkRef& L : World.CloseOfIndex[Me].Link) { if (World.Population.IsValidIndex(L.Target) && !bHungry) { Look((int32)World.Population[L.Target].State.Home.Value - 1); } }
+	}
+	for (const int32 N : World.NeighboursOfLocation[h]) { Look(N); }
+	if (!Where.IsValid()) { return; }
+
+	bool bChild = false;
+	if (bHungry && R.State.HungryDays >= 1)
+	{
+		for (const uint32 C : World.ChildrenByParent.FindRef(R.Identity.Id.Value))
+		{
+			FNpcId Id;
+			Id.Value = C;
+			const FNpcRecord* K = World.FindNpc(Id);
+			bChild |= K && K->State.bAlive && K->State.Home == R.State.Home && K->GetAgeYears(World.Now) < 16 && K->State.HungryDays >= 1;
+		}
+	}
+	const int32 Moral = TheftMoral(T, Honour, ValueAt(World, R, ESimValue::Faith), FCrimeTruth::ThiefCount(World, R.Identity.Id), bHungry, bChild);
+	const int32 Fear = T.FearPerMille * PersonalityWeight((int8)FMath::Clamp(-PersonalityAt(World, R, EPersonalityAxis::Courage), -100, 100)) / One;
+	const int32 Need = bHungry ? FMath::Max(Ramp(R.State.HungryDays, 0, 10), InvQuadratic(Ramp(Food.DaysLeft, 0, T.HungryBelowDays))) : 500;
+	const int32 Brake = FMath::Max(0, One - Moral - Fear);
+	const int32 C[] = { Need, BestPull, Brake };
+	FActivityOption& O = Options.AddDefaulted_GetRef();
+	O.Option = EActivityOption::Steal;
+	O.Choice.Type = ENpcActivity::Steal;
+	O.Choice.Location = Where;
+	O.Choice.DurationMinutes = T.Minutes;
+	O.Score = Combine(C, UE_ARRAY_COUNT(C));
+	O.AddTerm(bHungry ? EScoreTerm::Hunger : EScoreTerm::Project, Need);
+	O.AddTerm(EScoreTerm::FreePlace, BestPull);
+	O.AddTerm(EScoreTerm::Moral, Brake);
+}
+
+int32 ExecuteStealEnd(FSimWorld& World, FNpcId Thief, FLocationId Where, bool)
+{
+	const FTheftRules& T = World.Conflict.Theft;
+	FTheftStats& S = World.TheftStats;
+	const FNpcRecord* R = World.FindNpc(Thief);
+	if (!R || !ConflictOn(World)) { return 0; }
+	const FLocationId Mine = R->State.Home;
+	const bool bHungry = R->State.HungryDays >= 1 || CountHomeFood(World, *FindLocation(World, Mine)).DaysLeft < T.HungryBelowDays;
+	const EGrievanceCause Cause = EGrievanceCause::None;
+	const int32 Mouths = FMath::Max<int32>(1, FindLocation(World, Mine)->Mouths);
+	const int32 WantKg = FMath::Clamp(Mouths * T.HungerTakeDays * World.Economy.FoodGramsPerDay / 1000, 1, World.Economy.PersonLoadG / 1000);
+	++S.Tried;
+
+	if (ThfIsField(World, Where))
+	{
+		FSimParcel* P = ThfParcel(World, Where);
+		const int32 Sole = ThfRipeSole(World, *P, false);
+		if (Sole == INDEX_NONE) { ++S.Empty; return 0; }
+		const int32 Yield = SoleYieldKg(World.Farm, *P, Sole);
+		const FGoodIndex Good = World.Eco.Crop[(int32)P->Soles[Sole].Crop];
+		const FLocationId Owner = P->Home;
+		const int32 Kg = ThfCut(World, *P, Sole, FMath::DivideAndRoundUp(FMath::Clamp(WantKg, T.FieldMinKg, T.FieldMaxKg) * ThfOne, FMath::Max(1, Yield)));
+		if (Kg <= 0) { ++S.Empty; return 0; }
+		FSimLocation* Home = SimStock::Find(World, Mine);
+		SimStock::Produce(World, *Home, Good, Kg);               // coupe et battu par lui : ce grain entre au compte ici, pas chez l'autre
+		const FNpcId Head = HouseholdHead(World, Owner);
+		const FName Name = ThfGoodName(*Home, Good);
+		ThfRecord(World, ECrimeKind::Theft, Cause, Thief, Head, Where, Name, Kg);
+		ThfMissing(World, Owner, Head, Name, Kg, Yield, false);
+		FCrimeTruth::ThiefSucceeded(World, Thief);
+		++S.Done; ++S.ByHunger; S.GrainKg += Kg;
+		return Kg;
+	}
+
+	// Quelqu'un est la, ou se reveille ?
+	int32 Sleepers = 0;
+	FNpcId Seen = ThfSomeoneHome(World, Where, Thief, Sleepers);
+	if (Seen.IsValid() || (Sleepers > 0 && ThfDraw(World, 3, Thief.Value, (uint64)(World.Now / 60)) < T.WakePerMille * Sleepers))
+	{
+		++S.Surprised;
+		if (Seen.IsValid())
+		{
+			WitnessFact(World, Seen, EFactType::Stole, Thief, Seen.Value);
+			AddGrievance(World, Seen, Thief, EGrievanceCause::Theft, World.Conflict.TheftForce / 2);   // il l'a trouve chez lui, les mains vides
+			const int32 Fights = T.CaughtFightPerMille * SimUtility::PersonalityWeight((int8)FMath::Clamp(PersonalityAt(World, *R, EPersonalityAxis::Aggressiveness), -100, 100)) / ThfOne;
+			if (ThfDraw(World, 4, Thief.Value, (uint64)(World.Now / 60)) < Fights && FightNow(World, Thief, Seen, Where, EFightIntent::Rob, EFightWeapon::Fists, EFightWeapon::Stick, false) != EFightEnd::None)
+			{
+				++S.Fights;
+				AddGrievance(World, Seen, Thief, EGrievanceCause::Blows, World.Conflict.BlowsForce);
+			}
+		}
+		return 0;                                                // il s'enfuit
+	}
+
+	const FNpcId Head = HouseholdHead(World, Where);
+	FSimLocation* From = SimStock::Find(World, Where);
+	FSimLocation* To = SimStock::Find(World, Mine);
+	if (!From || !To || From == To) { ++S.Empty; return 0; }
+	int32 Taken = 0;
+	if (bHungry)
+	{
+		auto Take = [&](FGoodIndex Good, int32 Want, int64& Stat)
+		{
+			const int32 Before = SimStock::Count(*From, Good);
+			const FName Name = ThfGoodName(*From, Good);
+			const int32 Got = Before > 0 && Want > 0 ? SimStock::Move(World, *From, *To, Good, FMath::Min(Want, Before)) : 0;
+			if (Got <= 0) { return 0; }
+			Stat += Got;
+			ThfRecord(World, ECrimeKind::Theft, Cause, Thief, Head, Where, Name, Got);
+			ThfMissing(World, Where, Head, Name, Got, Before, false);
+			ThfLoot(World, Thief, Where, Name, Got);
+			return Got;
+		};
+		const int32 PerKg = FMath::Max(1, World.Economy.PortionsPerKg);
+		int32 Left = WantKg * PerKg;                             // en portions : le pain d'abord, puis UN tas de grain
+		for (const FGoodIndex F : World.Eco.Foods) { const int32 Got = Take(F, Left, S.Portions); Taken += Got; Left -= Got; }
+		FGoodIndex Most;
+		int32 MostKg = 0;
+		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { const int32 Kg = SimStock::Count(*From, World.Eco.Crop[c]); if (Kg > MostKg) { MostKg = Kg; Most = World.Eco.Crop[c]; } }
+		if (Most.IsValid()) { Taken += Take(Most, Left / PerKg, S.GrainKg); }
+		if (Taken > 0) { ++S.ByHunger; }
+	}
+	else if (const int64 Purse = FMath::Max<int64>(0, From->Money); Purse > 0)   // une bourse negative est une dette : rien a voler
+	{
+		const int64 Coins = FMath::Max<int64>(1, Purse * T.GreedMoneyPerMille / ThfOne);
+		PayMoney(*From, *To, Coins);
+		Taken = (int32)FMath::Min<int64>(Coins, MAX_int32);
+		S.Money += Coins;
+		++S.ByGreed;
+		ThfRecord(World, ECrimeKind::Theft, Cause, Thief, Head, Where, FName(), Taken);
+		ThfMissing(World, Where, Head, FName(), Taken, (int32)FMath::Min<int64>(Purse, MAX_int32), false);
+	}
+	if (Taken <= 0) { ++S.Empty; return 0; }
+	++S.Done;
+	FCrimeTruth::ThiefSucceeded(World, Thief);
+	return Taken;
+}
+
+bool ExecuteSabotage(FSimWorld& World, FNpcId Author, FNpcId Target)
+{
+	const FTheftRules& T = World.Conflict.Theft;
+	const FNpcRecord* A = World.FindNpc(Author);
+	const FNpcRecord* V = World.FindNpc(Target);
+	if (!A || !V || !A->State.bAlive || A->State.Home == V->State.Home) { return false; }   // on ne ruine pas sa propre maison
+	const FLocationId Home = V->State.Home;
+	const FNpcId Head = HouseholdHead(World, Home);
+	const uint64 Key = SimSeed::Combine(Author.Value, Target.Value), Day = (uint64)ThfToday(World);
+	const FSimGrievance* G = FindGrievance(World, Author, Target);
+	const EGrievanceCause Cause = G ? G->Cause() : EGrievanceCause::None;
+
+	// Le feu : rare, tres en colere, et seulement si la maison est VIDE.
+	const FFireRules& Fire = World.Conflict.Fire;
+	if (G && G->Force >= Fire.ArsonForce && ThfDraw(World, 9, Key, Day) < Fire.ArsonPerMille && IsHouseEmpty(World, Home) && StartFire(World, Home, false))
+	{
+		++World.FireStats.Arsons;
+		ThfRecord(World, ECrimeKind::Arson, Cause, Author, Head, Home, FName(), 1);
+		ThfMissing(World, Home, Head, FName(), 1, 1, true);
+		return true;
+	}
+
+	// La recolte sur pied d'abord : elle est seule la nuit.
+	if (FSimParcel* P = ThfParcel(World, Home))
+	{
+		if (const int32 Sole = ThfRipeSole(World, *P, true); Sole != INDEX_NONE)
+		{
+			const int32 Yield = SoleYieldKg(World.Farm, *P, Sole);
+			const FGoodIndex Good = World.Eco.Crop[(int32)P->Soles[Sole].Crop];
+			const int32 Kg = ThfCut(World, *P, Sole, T.CropMin + ThfDraw(World, 5, Key, Day, T.CropMax - T.CropMin));
+			if (Kg > 0)
+			{
+				const FName Name = World.Catalog->Good(Good).Id;
+				World.TheftStats.CropSpoiledKg += Kg;
+				ThfRecord(World, ECrimeKind::Sabotage, Cause, Author, Head, Home, Name, Kg);
+				ThfMissing(World, Home, Head, Name, Yield, Yield, true);   // un champ pietine se voit toujours
+				return true;
+			}
+		}
+	}
+	FSimLocation* L = SimStock::Find(World, Home);
+	if (!L) { return false; }
+	if (ThfDraw(World, 6, Key, Day) < 500)
+	{
+		for (int32 k = 0; k < L->Stock.Num(); ++k)
+		{
+			if (L->Stock[k].Quantity <= 0 || L->Stock[k].Durability <= 0 || L->Stock[k].GoodIndex == World.Eco.Team) { continue; }   // jamais les betes
+			const FName Name = L->Stock[k].Good;
+			SimStock::Wear(World, *L, k, L->Stock[k].Durability);   // casse net, et le Ledger le note
+			++World.TheftStats.ToolsBroken;
+			ThfRecord(World, ECrimeKind::Sabotage, Cause, Author, Head, Home, Name, 1);
+			ThfMissing(World, Home, Head, Name, 1, 1, true);
+			return true;
+		}
+	}
+	FGoodIndex Most;
+	int32 MostKg = 0;
+	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { const int32 Kg = SimStock::Count(*L, World.Eco.Crop[c]); if (Kg > MostKg) { MostKg = Kg; Most = World.Eco.Crop[c]; } }
+	if (MostKg < 10) { return false; }
+	const FName Name = ThfGoodName(*L, Most);
+	const int32 Kg = SimStock::Destroy(World, *L, Most, FMath::Max(1, MostKg * (T.GrainMin + ThfDraw(World, 7, Key, Day, T.GrainMax - T.GrainMin)) / ThfOne));
+	World.TheftStats.GrainSpoiledKg += Kg;
+	ThfRecord(World, ECrimeKind::Sabotage, Cause, Author, Head, Home, Name, Kg);
+	if (ThfDraw(World, 8, Key, Day) < 400) { ThfMissing(World, Home, Head, Name, Kg, MostKg, true); }   // souvent pris pour l'humidite
+	else { ++World.TheftStats.Unnoticed; }
+	return Kg > 0;
+}
+
+void TheftVillageDay(FSimWorld& World)
+{
+	const FTheftRules& T = World.Conflict.Theft;
+	const int32 Today = ThfToday(World);
+	World.Loot.RemoveAll([Today, &T](const FSimLoot& L) { return Today - L.Day >= T.LootDays; });
+	if (World.Missing.Num() == 0) { return; }
+	const TArray<FSimMissing> Found = MoveTemp(World.Missing);
+	World.Missing.Reset();
+	for (const FSimMissing& M : Found)
+	{
+		const FNpcId Head = HouseholdHead(World, M.Home);
+		const FNpcRecord* H = World.FindNpc(Head);
+		if (!H || !IsSimulatedNpc(*H)) { continue; }
+		AddFeeling(World, Head, EEmotion::Anger, M.bBroken ? 400 : 250, EFeelingCause::Wronged, 0);
+		// A qui en veut-il ? A quelqu'un qu'il connait et n'aime pas. Il peut se tromper : il n'a rien vu.
+		FNpcId Suspect;
+		int32 Worst = T.SuspectOpinion;
+		for (const FSimGrievance& G : World.Grievances)
+		{
+			if (G.Holder != Head) { continue; }
+			const int32 O = FMath::Min(GetOpinion(World, Head, G.Target, World.Now), -G.Force / 10);
+			if (O < Worst) { Worst = O; Suspect = G.Target; }
+		}
+		if (!Suspect.IsValid()) { continue; }                    // les souris, l'humidite, un enfant
+		++World.TheftStats.Blamed;
+		AddGrievance(World, Head, Suspect, M.bBroken ? EGrievanceCause::Sabotage : EGrievanceCause::Theft, M.bBroken ? World.Conflict.SabotageForce : World.Conflict.TheftForce);
+	}
+}
+
+bool ValidateTheft(const FSimWorld& World, FString& OutError)
+{
+	for (int32 k = 0; k < World.Loot.Num(); ++k)
+	{
+		if (World.Loot[k].Quantity <= 0 || (k > 0 && World.Loot[k - 1].Holder.Value > World.Loot[k].Holder.Value)) { OutError = TEXT("butin vide ou mal trie"); return false; }
+	}
+	for (const FSimMissing& M : World.Missing) { if (M.Quantity <= 0 || !FindLocation(World, M.Home)) { OutError = TEXT("manque sans maison"); return false; } }
+	return true;
+}
+
+FString DescribeTheft(const FSimWorld& World)
+{
+	const FTheftStats& S = World.TheftStats;
+	return FString::Printf(TEXT("Vols : %lld tentes, %lld reussis (faim %lld, cupidite %lld, rancune %lld), %lld surpris, %lld bagarres, %lld pour rien ; %lld kg de grain, %lld portions, %lld deniers ; remarques %lld, ignores %lld, quelqu'un accuse %lld ; saccages : %lld kg sur pied, %lld kg en grenier, %lld outils"),
+		(long long)S.Tried, (long long)S.Done, (long long)S.ByHunger, (long long)S.ByGreed, (long long)S.ByGrudge, (long long)S.Surprised, (long long)S.Fights, (long long)S.Empty,
+		(long long)S.GrainKg, (long long)S.Portions, (long long)S.Money, (long long)S.Noticed, (long long)S.Unnoticed, (long long)S.Blamed,
+		(long long)S.CropSpoiledKg, (long long)S.GrainSpoiledKg, (long long)S.ToolsBroken);
+}
+
+FArchive& operator<<(FArchive& Ar, FSimLoot& L) { Ar << L.Holder; Ar << L.From; Ar << L.Day; Ar << L.Quantity; SimArchive::SerializeName(Ar, L.Good); return Ar; }
+FArchive& operator<<(FArchive& Ar, FSimMissing& M) { Ar << M.Home; Ar << M.Day; Ar << M.Quantity; SimArchive::SerializeName(Ar, M.Good); Ar << M.bBroken; return Ar; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

L'envie qui fait travailler, les options du blessé et du voleur, et celui que l'on évite.

```diff
--- avant
+++ apres
@@ -99,5 +99,7 @@
 	const int32 AbleScore = Combine(Able, UE_ARRAY_COUNT(Able));
 	// Personnalite : un travailleur discipline et ambitieux survalorise le travail.
-	const int32 Zeal = (PersonalityWeight(P[(int32)EPersonalityAxis::Discipline]) + PersonalityWeight(P[(int32)EPersonalityAxis::Ambition])) / 2;
+	// Phase 9 : l'envie d'un voisin qui reussit fait travailler, si son caractere s'y prete.
+	const int32 Zeal = (PersonalityWeight(P[(int32)EPersonalityAxis::Discipline]) + PersonalityWeight(P[(int32)EPersonalityAxis::Ambition])) / 2
+		* EnvyZealPerMille(World, P, EmoView.Levels[(int32)EEmotion::Envy]) / One;
 
 	// --- Son atelier : une recette faisable ET rentable, ou le travail laisse en plan. Sinon l'action n'existe pas ---
@@ -300,4 +302,6 @@
 	AddFamilyOptions(World, R, Options);
 	AddHealthOptions(World, R, Options);
+	AddInjuryOptions(World, R, Options);                       // phase 9 : blesse au lit, ou veiller un blesse
+	if (!IsBedridden(World, R.Identity.Id)) { AddTheftOptions(World, R, Food, Options); }
 
 	// --- Ne rien faire : le plancher ---
@@ -329,4 +333,5 @@
 		const int32 Habit = HabitBonus(World, Mind, O.Choice.Type, Now);
 		if (Habit > 0) { UtilApply(O, EScoreTerm::Habit, One + Habit); }
+		if (World.Grievances.Num() > 0) { UtilApply(O, EScoreTerm::Avoid, ConflictPlacePerMille(World, R.Identity.Id, O.Choice.Location)); }   // phase 9 : celui qu'il evite y est
 	}
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

Version 14. La mort est coupée en deux : `KillNpc`, puis `RevealDeath`.

```diff
--- avant
+++ apres
@@ -38,4 +38,5 @@
 		SimWorldFamily = 12,                                  // + maladies, immunites, naissances repoussees, filiations, gardiens, apprentis, heritages
 		SimWorldTalk = 13,                                    // + carnets de faits, pardons, ce qui a ete dit
+		SimWorldCrime = 14,                                   // + morts pas encore decouvertes, griefs
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -74,5 +75,5 @@
 		}
 		const FNpcRecord* Spouse = W.FindNpc(R.State.Spouse);
-		return Spouse && Spouse->State.bAlive;                    // veuf = celibataire de fait
+		return Spouse && IsBelievedAlive(W, *Spouse);             // veuf = celibataire de fait ; mais il faut le savoir (phase 9)
 	}
 
@@ -148,6 +149,6 @@
 
 	// --- Les executeurs : chacun verifie d'abord que l'evenement a encore un sens ---
-	// La mort elle-meme, quelle qu'en soit la cause. Appelee par KillNpc seulement.
-	void ApplyDeath(FSimWorld& W, const FNpcId DeadId, EChronicleType Cause)
+	// Ce qui se passe vraiment, su ou non. Appelee par KillNpc seulement.
+	void ApplyDeath(FSimWorld& W, const FNpcId DeadId)
 	{
 		FNpcRecord* R = W.FindNpc(DeadId);
@@ -157,5 +158,10 @@
 		R = nullptr;
 		LeaveDailyLife(W, DeadId);                                // libere sa place a la forge, efface son activite
-		R = W.FindNpc(DeadId);
+	}
+
+	// Ce que les autres en apprennent. Appelee par KillNpc (mort connue) ou RevealDeath, une seule fois par mort.
+	void ApplyDeathKnown(FSimWorld& W, const FNpcId DeadId, EChronicleType Cause)
+	{
+		const FNpcRecord* R = W.FindNpc(DeadId);
 
 		// On copie les Id : la suite n'utilise plus R (plus de pointeur garde a travers des appels).
@@ -206,4 +212,5 @@
 		CoupleOnDeath(W, DeadId, SpouseId);                       // phase 8 : fin d'une frequentation, veuvage
 		HealthOnDeath(W, DeadId);
+		InjuryOnDeath(W, DeadId);
 		FamilyOnDeath(W, DeadId, (uint8)Cause);                   // phase 8 : l'heritage, avant que la maison vide aille a la halle
 	}
@@ -379,4 +386,5 @@
 	World.Family = Config.Family;
 	World.Talk = Config.Talk;
+	World.Conflict = Config.Conflict;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
@@ -475,12 +483,46 @@
 	EmotionOnMarriage(W, SeekerId, PartnerId);
 	TalkOnMarriage(W, SeekerId, PartnerId);
-}
-
-bool KillNpc(FSimWorld& World, FNpcId Id, EChronicleType Cause)
+	ConflictOnMarriage(W, SeekerId, PartnerId);                // phase 9 : celui qui aimait l'un des deux
+}
+
+bool KillNpc(FSimWorld& World, FNpcId Id, EChronicleType Cause, bool bKnown)
 {
 	const FNpcRecord* R = World.FindNpc(Id);
 	if (!R || !R->State.bAlive) { return false; }                  // annulation paresseuse : une mort programmee peut arriver trop tard
-	ApplyDeath(World, Id, Cause);
+	ApplyDeath(World, Id);
+	if (bKnown) { ApplyDeathKnown(World, Id, Cause); return true; }
+	HealthOnDeath(World, Id);                                      // un mort n'est plus malade, meme si personne ne le sait
+	InjuryOnDeath(World, Id);
+	FSimHiddenDeath H;
+	H.Npc = Id;
+	H.Day = (int32)(World.Now / SimTime::Day);
+	H.Cause = (uint8)Cause;
+	World.HiddenDeaths.Add(H);
 	return true;
+}
+
+bool IsDeathHidden(const FSimWorld& World, FNpcId Id)
+{
+	return World.HiddenDeaths.ContainsByPredicate([Id](const FSimHiddenDeath& H) { return H.Npc == Id; });   // quelques lignes au plus
+}
+
+bool RevealDeath(FSimWorld& World, FNpcId Id, FNpcId Finder)
+{
+	const int32 At = World.HiddenDeaths.IndexOfByPredicate([Id](const FSimHiddenDeath& H) { return H.Npc == Id; });
+	if (At == INDEX_NONE) { return false; }                        // vivant, ou deja connu
+	const EChronicleType Cause = (EChronicleType)World.HiddenDeaths[At].Cause;
+	World.HiddenDeaths.RemoveAt(At);                               // d'abord : a partir d'ici, plus personne ne le croit vivant
+	if (Finder.IsValid()) { WitnessFact(World, Finder, EFactType::Death, Id, 0); }
+	ApplyDeathKnown(World, Id, Cause);
+	return true;
+}
+
+void RevealLongAbsences(FSimWorld& World)
+{
+	const int32 Today = (int32)(World.Now / SimTime::Day);
+	while (World.HiddenDeaths.Num() > 0 && Today - World.HiddenDeaths[0].Day >= World.Rules.AbsentDeadDays)   // la plus ancienne d'abord
+	{
+		RevealDeath(World, World.HiddenDeaths[0].Npc);
+	}
 }
 
@@ -513,4 +555,8 @@
 		case ESimEventType::Encounter:       ExecuteEncounter(World, Event);            break;
 		case ESimEventType::IllnessEnd:      ExecuteIllnessEnd(World, Event.Primary);   break;
+		case ESimEventType::InjuryEnd:       ExecuteInjuryEnd(World, Event.Primary);    break;
+		case ESimEventType::PlotStep:        ExecutePlotStep(World, Event.Primary);     break;
+		case ESimEventType::CorpseFound:     ExecuteCorpseFound(World, Event.Primary, Event.Secondary); break;
+		case ESimEventType::Brawl:           ExecuteBrawl(World, Event.Primary, Event.Secondary, FLocationId()); break;
 		default:                             checkNoEntry();                            break;
 		}
@@ -520,4 +566,6 @@
 	return Executed;
 }
+
+static FArchive& operator<<(FArchive& Ar, FSimHiddenDeath& H) { return Ar << H.Npc << H.Day << H.Cause; }
 
 bool SerializeSimWorld(FArchive& Ar, FSimWorld& World)
@@ -776,4 +824,36 @@
 		World.Pardons.Empty();
 		World.Told.Empty();
+	}
+
+	// --- Version 14 : les morts que personne ne connait. Plus ancien : toute mort est connue. ---
+	if (Version >= SimWorldCrime)
+	{
+		Ar << World.HiddenDeaths;
+		Ar << World.Grievances;
+		Ar << World.Injuries;
+		Ar << World.BodyMarks;
+		Ar << World.LastFightNumber;
+		Ar << World.Loot;
+		Ar << World.Missing;
+		Ar << World.Crimes;
+		Ar << World.BurntHouses;
+		Ar << World.Plots;
+		Ar << World.Corpses;
+		Ar << World.Confessions;
+	}
+	else if (Ar.IsLoading())
+	{
+		World.HiddenDeaths.Empty();
+		World.Grievances.Empty();
+		World.Injuries.Empty();
+		World.BodyMarks.Empty();
+		World.LastFightNumber = 0;
+		World.Loot.Empty();
+		World.Missing.Empty();
+		World.Crimes = FSimCrimeBook();
+		World.BurntHouses.Empty();
+		World.Plots.Empty();
+		World.Corpses.Empty();
+		World.Confessions.Empty();
 	}
 
@@ -867,4 +947,13 @@
 			Text += FString::Printf(TEXT("An %lld, jour %lld : mort de maladie de %u\n"), Year, Day, E.A.Value);
 			break;
+		case EChronicleType::Fire:
+			Text += FString::Printf(TEXT("An %lld, jour %lld : %u meurt dans un incendie\n"), Year, Day, E.A.Value);
+			break;
+		case EChronicleType::Wounds:
+			Text += FString::Printf(TEXT("An %lld, jour %lld : %u meurt de ses blessures\n"), Year, Day, E.A.Value);
+			break;
+		case EChronicleType::Killing:
+			Text += FString::Printf(TEXT("An %lld, jour %lld : %u est retrouve mort, tue\n"), Year, Day, E.A.Value);
+			break;
 		case EChronicleType::Childbirth:
 			Text += FString::Printf(TEXT("An %lld, jour %lld : mort en couches ou a la naissance de %u\n"), Year, Day, E.A.Value);
```

### `Source/VoxelAISimulationModule/Private/Test/SimConflictTest.cpp` (nouveau fichier)

Porte, envie, échelle des actes, interrupteur.

```diff
--- avant
+++ apres
@@ -0,0 +1,245 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// =====================================================================
+//  Phase 9A : envie, griefs, escalade, et la porte de tout acte violent.
+// =====================================================================
+namespace
+{
+	void CflTestConfig(FSimWorldConfig& Config, bool bOn)
+	{
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Conflict.bEnabled = bOn;
+	}
+
+	void CflTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bOn = true)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 9;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		CflTestConfig(Config, bOn);
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	// Deux adultes de deux maisons, sans lien de couple.
+	bool CflTestPair(const FSimWorld& World, FNpcId& OutA, FNpcId& OutB)
+	{
+		for (const FNpcRecord& A : World.Population)
+		{
+			if (!IsSimulatedNpc(A) || A.GetAgeYears(World.Now) < 20 || A.GetAgeYears(World.Now) > 50) { continue; }
+			for (const FNpcRecord& B : World.Population)
+			{
+				if (!IsSimulatedNpc(B) || B.State.Home == A.State.Home || B.GetAgeYears(World.Now) < 20) { continue; }
+				if (!IsAllowedTarget(World, A.Identity.Id, B.Identity.Id, EViolenceKind::Assault)) { continue; }
+				OutA = A.Identity.Id;
+				OutB = B.Identity.Id;
+				return true;
+			}
+		}
+		return false;
+	}
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimForbiddenTargetsTest, "VoxelSim.Crime.ForbiddenTargets", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimForbiddenTargetsTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	CflTestMakeWorld(World, 901, 120);
+	FSimRandom Rng(77);
+	int32 Allowed = 0, Bad = 0, Spouses = 0, Young = 0;
+	auto Check = [&](const FNpcRecord& A, const FNpcRecord& T, EViolenceKind Kind)
+	{
+		const bool bSpouse = A.State.Spouse == T.Identity.Id || T.State.Spouse == A.Identity.Id;
+		const bool bYoung = A.GetAgeYears(World.Now) < 16 || T.GetAgeYears(World.Now) < 16;
+		Spouses += bSpouse ? 1 : 0;
+		Young += bYoung ? 1 : 0;
+		if (!IsAllowedTarget(World, A.Identity.Id, T.Identity.Id, Kind)) { return; }
+		++Allowed;
+		Bad += bSpouse || bYoung || &A == &T || !A.State.bAlive || !T.State.bAlive ? 1 : 0;
+	};
+	for (int32 i = 0; i < 100000; ++i)
+	{
+		const FNpcRecord& A = World.Population[(int32)Rng.RangeInt(0, World.Population.Num() - 1)];
+		const FNpcRecord& T = World.Population[(int32)Rng.RangeInt(0, World.Population.Num() - 1)];
+		Check(A, T, (EViolenceKind)Rng.RangeInt(0, (int32)EViolenceKind::Count - 1));
+	}
+	// Au hasard, deux conjoints se croisent rarement : on les essaie tous, dans les deux sens, pour chaque sorte d'acte.
+	for (const FNpcRecord& A : World.Population)
+	{
+		for (int32 k = 0; k < (int32)EViolenceKind::Count; ++k)
+		{
+			if (const FNpcRecord* S = A.State.Spouse.IsValid() ? World.FindNpc(A.State.Spouse) : nullptr) { Check(A, *S, (EViolenceKind)k); }
+			Check(A, A, (EViolenceKind)k);                      // contre soi : jamais
+		}
+	}
+	TestEqual(TEXT("aucun acte interdit ne passe"), Bad, 0);
+	TestTrue(FString::Printf(TEXT("l'essai a vu des conjoints (%d) et des moins de 16 ans (%d)"), Spouses, Young), Spouses > 100 && Young > 1000);
+	TestTrue(FString::Printf(TEXT("la porte laisse passer le reste (%d)"), Allowed), Allowed > 1000);
+
+	// Un amant n'est pas un conjoint, mais la personne aimee, si.
+	FNpcId A, B;
+	if (!TestTrue(TEXT("deux adultes libres"), CflTestPair(World, A, B))) { return false; }
+	World.FindNpc(A)->State.Spouse = B;
+	World.FindNpc(B)->State.Spouse = A;
+	TestFalse(TEXT("maries a l'instant : interdit"), IsAllowedTarget(World, A, B, EViolenceKind::Threat));
+	AddGrievance(World, A, B, EGrievanceCause::Command, 1000);
+	TestTrue(TEXT("et aucun grief ne nait entre eux"), FindGrievance(World, A, B) == nullptr);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEnvyFormulaTest, "VoxelSim.Crime.EnvyFormula", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimEnvyFormulaTest::RunTest(const FString&)
+{
+	TestEqual(TEXT("moitie plus que moi : 500"), EnvyFrom(300, 200, 0, 0, 0), 500);
+	TestEqual(TEXT("moins que moi : rien"), EnvyFrom(100, 200, 0, 0, 0), 0);
+	TestEqual(TEXT("un ambitieux envie plus"), EnvyFrom(300, 200, 100, 0, 0), 650);
+	TestEqual(TEXT("un loyal envie moins"), EnvyFrom(300, 200, 0, 100, 0), 400);
+	TestEqual(TEXT("on envie moins un ami"), EnvyFrom(300, 200, 0, 0, 60), 350);
+	TestEqual(TEXT("celui qu'on deteste n'augmente rien"), EnvyFrom(300, 200, 0, 0, -60), 500);
+	TestEqual(TEXT("sans rien, l'ecart est borne"), EnvyFrom(40000, 0, 0, 0, 0), 1000);
+	int8 P[(int32)EPersonalityAxis::Count] = {};
+	TestTrue(TEXT("caractere neutre : elan"), EnvySpurs(P));
+	P[(int32)EPersonalityAxis::Aggressiveness] = 50;
+	TestFalse(TEXT("agressif : aigreur"), EnvySpurs(P));
+	P[(int32)EPersonalityAxis::Discipline] = 60;
+	TestTrue(TEXT("agressif mais discipline : elan"), EnvySpurs(P));
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLadderTest, "VoxelSim.Crime.LadderRespected", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimLadderTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	CflTestMakeWorld(World, 902, 60);
+	FNpcId A, B;
+	if (!TestTrue(TEXT("deux adultes"), CflTestPair(World, A, B))) { return false; }
+	FNpcRecord* R = World.FindNpc(A);
+	// Un caractere qui ose tout : seuls les etages de l'echelle le retiennent.
+	R->Identity.Personality[(int32)EPersonalityAxis::Aggressiveness] = 100;
+	R->Identity.Personality[(int32)EPersonalityAxis::Courage] = 100;
+	R->Identity.Personality[(int32)EPersonalityAxis::Loyalty] = -100;
+	R->Identity.Personality[(int32)EPersonalityAxis::Sociability] = 0;
+	R->Identity.Personality[(int32)EPersonalityAxis::Discipline] = -100;
+	DriftValue(World, A, ESimValue::Honour, -100);
+	DriftValue(World, A, ESimValue::Faith, -100);
+	World.Conflict.MaxStage = 5;
+	World.Conflict.DependantMax = 0;
+
+	FSimGrievance G;
+	G.Holder = A;
+	G.Target = B;
+	G.Force = 1000;
+	G.CauseBits = (uint8)EGrievanceCause::Theft;
+	const int32 Today = (int32)(World.Now / SimTime::Day);
+	for (int32 Stage = 0; Stage < 5; ++Stage)
+	{
+		G.Stage = (uint8)Stage;
+		G.LastDay = Today - 31;
+		TestTrue(FString::Printf(TEXT("etape %d : pas plus d'un pas"), Stage), (int32)WeighConflict(World, G).Tried <= Stage + 1);
+		if (Stage > 0)
+		{
+			G.LastDay = Today - 10;
+			TestTrue(FString::Printf(TEXT("etape %d essayee il y a dix jours : on ne monte pas"), Stage), (int32)WeighConflict(World, G).Tried <= Stage);
+		}
+	}
+	G.Stage = 0;
+	TestEqual(TEXT("depuis rien, il medit"), (int32)WeighConflict(World, G).Act, (int32)EConflictAct::Slander);
+	G.Stage = 4;
+	G.LastDay = Today - 60;
+	TestEqual(TEXT("apres une agression, il peut penser a tuer"), (int32)WeighConflict(World, G).Tried, (int32)EConflictAct::Murder);
+	G.CauseBits = (uint8)EGrievanceCause::Envy;
+	TestTrue(TEXT("mais jamais par envie seule"), (int32)WeighConflict(World, G).Tried <= 4);
+
+	// Un choc : chagrin et colere dus a cette personne.
+	G.CauseBits = (uint8)EGrievanceCause::KinKilled;
+	G.Stage = 0;
+	AddFeeling(World, A, EEmotion::Grief, 900, EFeelingCause::DeathOfChild, B.Value);
+	TestFalse(TEXT("le chagrin seul ne suffit pas"), WeighConflict(World, G).bShock);
+	AddFeeling(World, A, EEmotion::Anger, 900, EFeelingCause::Quarrel, B.Value);
+	const FSimConflictChoice Shock = WeighConflict(World, G);
+	TestTrue(TEXT("avec la colere, c'est un choc"), Shock.bShock);
+	TestTrue(TEXT("il peut sauter des etapes"), (int32)Shock.Tried > 1);
+	G.CauseBits = (uint8)EGrievanceCause::Envy;
+	TestFalse(TEXT("une envie n'est jamais un choc"), WeighConflict(World, G).bShock);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimGrievanceLifeTest, "VoxelSim.Crime.GrievanceLife", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimGrievanceLifeTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	CflTestMakeWorld(World, 903, 100);
+	FNpcId A, B;
+	if (!TestTrue(TEXT("deux adultes"), CflTestPair(World, A, B))) { return false; }
+	AddGrievance(World, A, B, EGrievanceCause::Envy, 100);
+	AddGrievance(World, A, B, EGrievanceCause::Land, 300);
+	const FSimGrievance* G = FindGrievance(World, A, B);
+	if (!TestNotNull(TEXT("le grief existe"), G)) { return false; }
+	TestEqual(TEXT("les forces s'ajoutent"), (int32)G->Force, 400);
+	TestEqual(TEXT("la terre l'emporte sur l'envie"), (int32)G->Cause(), (int32)EGrievanceCause::Land);
+	TestTrue(TEXT("l'autre ne lui en veut pas"), FindGrievance(World, B, A) == nullptr);
+
+	// L'envie aigrie grandit de mois en mois. Un grief de vingt mourait le jour de sa naissance : personne n'en voulait a personne.
+	{
+		int32 Force = 0;
+		for (int32 Month = 0; Month < 12; ++Month)
+		{
+			Force += World.Conflict.SourPerMonth;
+			Force -= FMath::Max(1, Force * World.Conflict.FadePerMille / 1000);
+			if (Force < World.Conflict.ForgetBelow) { Force = 0; }
+		}
+		TestTrue(FString::Printf(TEXT("un an d'envie mene a la medisance (%d)"), Force), Force >= World.Conflict.StageForce[1]);
+	}
+
+	// Deux ans de vie, sauvegarde au milieu : meme monde.
+	AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
+	TArray<uint8> Bytes;
+	{ FMemoryWriter W(Bytes, true); SerializeSimWorld(W, World); }
+	FSimWorld Loaded;
+	{
+		FPopulationGenParams P = World.Params;
+		FSimWorldConfig Config;
+		CflTestConfig(Config, true);
+		CreateSimWorld(Loaded, P, FSimRules(), 1, Config);
+		FMemoryReader Reader(Bytes, true);
+		if (!TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, Loaded))) { return false; }
+	}
+	TestTrue(TEXT("il y a des griefs a sauver"), World.Grievances.Num() > 0);
+	TestEqual(TEXT("autant de griefs"), Loaded.Grievances.Num(), World.Grievances.Num());
+	const FSimTime Until = World.Now + 500 * SimTime::Day;
+	AdvanceSimTo(World, Until);
+	AdvanceSimTo(Loaded, Until);
+	TestEqual(TEXT("meme empreinte 500 jours apres"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
+	FString Error;
+	TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), CheckSimInvariants(World, Error));
+	AddInfo(DescribeConflicts(World));
+	const FConflictStats& S = World.ConflictStats;
+	TestTrue(FString::Printf(TEXT("au moins la moitie des envies font travailler (%lld sur %lld)"), (long long)S.EnvySpur, (long long)S.EnvyRaised), S.EnvyRaised > 0 && 2 * S.EnvySpur >= S.EnvyRaised);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimConflictOffTest, "VoxelSim.Crime.OffIsPhase8", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimConflictOffTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	CflTestMakeWorld(World, 904, 80, false);
+	AdvanceSimTo(World, World.Now + SimTime::Year);
+	TestEqual(TEXT("aucun grief"), World.Grievances.Num(), 0);
+	int32 Envy = 0;
+	for (const FSimMoodRecord& M : World.Moods) { for (const FSimFeeling& F : M.Slots) { Envy += F.Peak > 0 && F.Type == EEmotion::Envy ? 1 : 0; } }
+	TestEqual(TEXT("aucune envie"), Envy, 0);
+	for (const FOpinionModifier& O : World.Opinions) { if ((int32)O.Reason >= (int32)EOpinionReason::Envy) { AddError(TEXT("une opinion de la phase 9")); return false; } }
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

**Test existant modifié.** La vieille sauvegarde retire les octets des nouveaux tableaux vides.

```diff
--- avant
+++ apres
@@ -685,5 +685,5 @@
 	// Une sauvegarde de version 8 (phase 6). L'archive impose la derniere version a l'ecriture : on la fabrique a la main.
 	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls), puis les
-	// dix-huit tableaux vides de la phase 8 (72 octets) : on retire les 104 et on ecrit 8 a la place du numero de version (apres le nombre magique).
+	// trente tableaux vides et deux compteurs des phases 8 et 9 (160 octets avec la phase 7) : on retire les 160 et on ecrit 8 a la place du numero de version (apres le nombre magique).
 	FSimWorld P6;
 	EmoTestMakeWorld(P6, 82, 20, false);
@@ -694,8 +694,8 @@
 		TestTrue(TEXT("sauvegarde phase 6"), SerializeSimWorld(Writer, P6));
 	}
-	bool bZeros = Bytes.Num() > 104;
-	for (int32 i = Bytes.Num() - 104; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
+	bool bZeros = Bytes.Num() > 160;
+	for (int32 i = Bytes.Num() - 160; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
 	if (!TestTrue(TEXT("les blocs des phases 7 et 8 sont vides et a la fin"), bZeros)) { return false; }
-	Bytes.SetNum(Bytes.Num() - 104);
+	Bytes.SetNum(Bytes.Num() - 160);
 	const int32 V8 = 8;
 	FMemory::Memcpy(Bytes.GetData() + 4, &V8, sizeof(int32));
```

### `Source/VoxelAISimulationModule/Private/Test/SimFarmTest.cpp` (modifié)

**Test existant modifié.** Conflits coupés dans ce monde témoin, qui mesure la moisson.

```diff
--- avant
+++ apres
@@ -135,4 +135,5 @@
 	D.Economy.AlmsFromPerMille = MAX_int32;
 	B.Bond.bServices = false;
+	for (FSimWorld* W : { &A, &B, &C, &D }) { W->Conflict.bEnabled = false; }   // phase 9 : ni vol non plus. Sinon il vole avant de manger ses semences (essai Crime.HungryStealBeforeSeeds)
 	const FLocationId HomeId = A.Parcels[0].Home;
 	for (FSimWorld* W : { &B, &C, &D })
```

### `Source/VoxelAISimulationModule/Private/Test/SimFightTest.cpp` (nouveau fichier)

Combat, plaies, vols, feu.

```diff
--- avant
+++ apres
@@ -0,0 +1,307 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimEmotion.h"
+#include "HAL/FileManager.h"
+#include "Misc/FileHelper.h"
+#include "Misc/Paths.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 9A, sections 7 et 8 : le combat calcule et les blessures.
+namespace
+{
+	struct FFgtTestLog : IFightListener
+	{
+		TArray<uint32> Lines;
+		int32 Ends = 0;
+		virtual void OnExchange(uint32, int32 Index, FNpcId Author, EFightPart Part, EWoundSeverity Severity) override { Lines.Add((uint32)Index << 24 | Author.Value << 16 | (uint32)Part << 8 | (uint32)Severity); }
+		virtual void EndFight(uint32, EFightEnd End) override { ++Ends; Lines.Add(0xFF000000u | (uint32)End); }
+	};
+
+	void FgtTestWorld(FSimWorld& World, uint64 Seed)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 9;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		CreateSimWorld(World, P, FSimRules(), 60, Config);
+		EnableDailyLife(World);
+	}
+
+	bool FgtTestPair(const FSimWorld& World, FNpcId& A, FNpcId& B)
+	{
+		for (const FNpcRecord& X : World.Population)
+		{
+			for (const FNpcRecord& Y : World.Population)
+			{
+				if (!IsSimulatedNpc(X) || !IsSimulatedNpc(Y) || X.State.Home == Y.State.Home || X.GetAgeYears(World.Now) > 45 || Y.GetAgeYears(World.Now) > 45) { continue; }
+				if (IsAllowedTarget(World, X.Identity.Id, Y.Identity.Id, EViolenceKind::Assault)) { A = X.Identity.Id; B = Y.Identity.Id; return true; }
+			}
+		}
+		return false;
+	}
+}
+
+// ---------------- Les taux du calcul, contre ceux du petit modele du cahier des charges ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFightRatesTest, "VoxelSim.Crime.FightRates", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFightRatesTest::RunTest(const FString&)
+{
+	struct FCase { const TCHAR* Name; EFightIntent Intent; EFightWeapon A, B; bool bSurprise; double Exchanges, Strong, Dead; };
+	const FCase Cases[] =
+	{
+		{ TEXT("poings"), EFightIntent::Brawl, EFightWeapon::Fists, EFightWeapon::Fists, false, 2.2, 38, 0.01 },
+		{ TEXT("baton"),  EFightIntent::Brawl, EFightWeapon::Stick, EFightWeapon::Stick, false, 2.1, 47, 0.5 },
+		{ TEXT("outils"), EFightIntent::Brawl, EFightWeapon::Tool,  EFightWeapon::Tool,  false, 2.0, 58, 1.8 },
+		{ TEXT("epee"),   EFightIntent::Brawl, EFightWeapon::Blade, EFightWeapon::Blade, false, 1.9, 68, 4 },
+		{ TEXT("meurtre au couteau"), EFightIntent::Kill, EFightWeapon::Knife, EFightWeapon::Fists, true, 3.5, 72, 18 },
+	};
+	FCalculatedFight Fight;
+	const FFightRules Rules;
+	for (const FCase& C : Cases)
+	{
+		const FFightMeasure M = MeasureFights(Fight, Rules, C.Intent, C.A, C.B, C.bSurprise, 60000);
+		AddInfo(FString::Printf(TEXT("%s : %.2f echanges (modele %.1f), blesse fort %.1f %% (modele %.0f), graves %.1f %%, tue sur place %.2f %% (modele, tout compris : %.2f) ; fuite %.0f, reddition %.0f, a terre %.0f, epuises %.1f"),
+			C.Name, (double)M.Exchanges / M.Fights, C.Exchanges, 100.0 * M.StrongWounded / M.Fights, C.Strong, 100.0 * M.Grave / M.Fights, 100.0 * M.Killed / M.Fights, C.Dead,
+			100.0 * M.Fled / M.Fights, 100.0 * M.Yielded / M.Fights, 100.0 * M.Down / M.Fights, 100.0 * M.Spent / M.Fights));
+		TestTrue(FString::Printf(TEXT("%s : deux a quatre echanges"), C.Name), M.Exchanges >= 1.5 * M.Fights && M.Exchanges <= 4 * (int64)M.Fights);
+		if (C.Intent == EFightIntent::Brawl) { TestEqual(FString::Printf(TEXT("%s : une rixe ne tue personne sur place"), C.Name), M.Killed, 0); }
+		else { TestTrue(TEXT("tuer echoue le plus souvent"), M.Killed > 0 && 100 * M.Killed <= 30 * M.Fights); }
+	}
+	return true;
+}
+
+// ---------------- Montre ou non, le meme combat ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFightSameTest, "VoxelSim.Crime.FightIsSame", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFightSameTest::RunTest(const FString&)
+{
+	FCalculatedFight Resolver;
+	const FFightRules Rules;
+	int32 Different = 0;
+	TSet<uint32> Shapes;
+	for (uint32 Id = 1; Id <= 2000; ++Id)
+	{
+		FSimFight F;
+		F.Id = Id;
+		F.A.Value = 11;
+		F.B.Value = 22;
+		F.Intent = (uint8)(Id % 2 ? EFightIntent::Brawl : EFightIntent::Kill);
+		F.WeaponA = (uint8)(Id % (uint32)EFightWeapon::Count);
+		FSimFight Slow = F;
+		Slow.StartMinute = 987654;                               // une autre heure : cela ne doit rien changer
+		FFgtTestLog A, B;
+		Resolver.Run(Rules, F, A);
+		Resolver.StartFight(Rules, Slow, B);
+		for (;;)                                                 // echange par echange, sauvegarde entre chaque
+		{
+			if (!Resolver.Step(Rules, Slow, B)) { break; }
+			TArray<uint8> Bytes;
+			{ FMemoryWriter W(Bytes, true); W << Slow; }
+			FMemoryReader R(Bytes, true);
+			FSimFight Back;
+			R << Back;
+			Slow = Back;
+		}
+		Different += A.Lines != B.Lines ? 1 : 0;
+		if (A.Ends != 1 || B.Ends != 1) { AddError(TEXT("un combat finit une fois, et une seule")); return false; }
+		Shapes.Add(GetTypeHash(A.Lines.Num() * 100 + (int32)F.End));
+	}
+	TestEqual(TEXT("aucun combat ne change quand il est montre"), Different, 0);
+	TestTrue(TEXT("les combats ne se ressemblent pas tous"), Shapes.Num() > 8);
+	return true;
+}
+
+// ---------------- Une plaie : travail, marche, lit, fin ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimInjuryLifeTest, "VoxelSim.Crime.InjuryLife", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimInjuryLifeTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	FgtTestWorld(World, 911);
+	FNpcId A, B;
+	if (!TestTrue(TEXT("deux adultes"), FgtTestPair(World, A, B))) { return false; }
+	TestEqual(TEXT("indemne : il travaille"), InjuryWorkPerMille(World, A), 1000);
+	TestTrue(TEXT("bras blesse"), AddInjury(World, A, EFightPart::Arm, EWoundSeverity::Strong, EFightWeapon::Knife));
+	TestEqual(TEXT("bras blesse : 400"), InjuryWorkPerMille(World, A), 400);
+	TestEqual(TEXT("mais il marche"), InjuryWalkPerMille(World, A), 1000);
+	TestFalse(TEXT("et il est debout"), IsBedridden(World, A));
+	AddInjury(World, A, EFightPart::Leg, EWoundSeverity::Grave, EFightWeapon::Tool);
+	TestTrue(TEXT("jambe cassee : au lit"), IsBedridden(World, A));
+	AddInjury(World, A, EFightPart::Torso, EWoundSeverity::Light, EFightWeapon::Fists);
+	TestFalse(TEXT("une quatrieme egratignure ne compte pas"), AddInjury(World, A, EFightPart::Head, EWoundSeverity::Light, EFightWeapon::Fists));
+	TestTrue(TEXT("une plaie plus grave chasse l'egratignure"), AddInjury(World, A, EFightPart::Head, EWoundSeverity::Strong, EFightWeapon::Fists));
+	TestEqual(TEXT("trois au plus"), World.Injuries.Num(), 3);
+	FString Error;
+	TestTrue(TEXT("monde coherent"), CheckSimInvariants(World, Error));
+
+	// Beaucoup de blesses graves : combien meurent, combien gardent une marque ? Et la sauvegarde au milieu.
+	int32 Hurt = 0;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16 && R.Identity.Id != A) { Hurt += AddInjury(World, R.Identity.Id, (EFightPart)(Hurt % 4), EWoundSeverity::Grave, EFightWeapon::Knife) ? 1 : 0; } }
+	AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+	TArray<uint8> Bytes;
+	{ FMemoryWriter W(Bytes, true); SerializeSimWorld(W, World); }
+	FSimWorld Loaded;
+	FgtTestWorld(Loaded, 911);
+	{ FMemoryReader Reader(Bytes, true); TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, Loaded)); }
+	TestEqual(TEXT("les plaies sont sauvees"), Loaded.Injuries.Num(), World.Injuries.Num());
+	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+	AdvanceSimTo(Loaded, World.Now);
+	TestEqual(TEXT("meme empreinte soixante jours apres"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
+	TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), CheckSimInvariants(World, Error));
+	TestEqual(TEXT("plus aucune plaie ouverte"), World.Injuries.Num(), 0);
+	AddInfo(FString::Printf(TEXT("%d blesses graves ; %s"), Hurt, *DescribeInjuries(World)));
+	TestTrue(TEXT("des morts, mais pas la moitie"), World.InjuryStats.DiedOfWounds > 0 && 2 * World.InjuryStats.DiedOfWounds < Hurt);
+	TestTrue(TEXT("des marques"), World.InjuryStats.Marks > 0);
+	return true;
+}
+
+// ---------------- Un combat dans le monde ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFightWorldTest, "VoxelSim.Crime.FightInWorld", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFightWorldTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	FgtTestWorld(World, 912);
+	int32 Married = 0, Refused = 0;
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (!IsSimulatedNpc(R) || !R.State.Spouse.IsValid()) { continue; }
+		++Married;
+		const FNpcId Me = R.Identity.Id, Spouse = R.State.Spouse;
+		Refused += FightNow(World, Me, Spouse, FLocationId(), EFightIntent::Brawl, EFightWeapon::Fists, EFightWeapon::Fists, false) == EFightEnd::None ? 1 : 0;
+	}
+	TestTrue(TEXT("des couples"), Married > 0);
+	TestEqual(TEXT("jamais entre conjoints"), Refused, Married);
+	TestEqual(TEXT("aucune plaie"), World.Injuries.Num(), 0);
+
+	for (int32 k = 0; k < 40; ++k)
+	{
+		FNpcId A, B;
+		if (!FgtTestPair(World, A, B)) { break; }
+		FightNow(World, A, B, FLocationId(), EFightIntent::Kill, EFightWeapon::Knife, EFightWeapon::Fists, true);
+	}
+	AddInfo(DescribeInjuries(World));
+	TestTrue(TEXT("des morts sur place"), World.InjuryStats.KilledOnSpot > 0);
+	TestEqual(TEXT("et personne ne le sait encore"), (int64)World.HiddenDeaths.Num(), World.InjuryStats.KilledOnSpot);
+	FString Error;
+	const bool bOk = CheckSimInvariants(World, Error);
+	TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
+	return true;
+}
+
+// ---------------- Voler : les formules, les comptes, la verite fermee ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimSmallTheftTest, "VoxelSim.Crime.SmallTheftUnseen", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimSmallTheftTest::RunTest(const FString&)
+{
+	// Sur 400 kg : un rigoureux remarque 20 kg, un homme ordinaire 40, un negligent 60.
+	TestTrue(TEXT("rigoureux, 20 kg"), TheftNoticed(20, 400, 100));
+	TestFalse(TEXT("rigoureux, 19 kg"), TheftNoticed(19, 400, 100));
+	TestTrue(TEXT("ordinaire, 40 kg"), TheftNoticed(40, 400, 0));
+	TestFalse(TEXT("ordinaire, 39 kg"), TheftNoticed(39, 400, 0));
+	TestTrue(TEXT("negligent, 60 kg"), TheftNoticed(60, 400, -100));
+	TestFalse(TEXT("negligent, 59 kg"), TheftNoticed(59, 400, -100));
+	const FTheftRules T;
+	const int32 Calm = TheftMoral(T, 60, 60, 0, false, false);
+	TestEqual(TEXT("la faim divise le frein par deux"), TheftMoral(T, 60, 60, 0, true, false), Calm / 2);
+	TestEqual(TEXT("un enfant affame, par trois"), TheftMoral(T, 60, 60, 0, true, true), Calm / 3);
+	TestEqual(TEXT("l'habitude use, 40 % au plus"), TheftMoral(T, 60, 60, 100, false, false), Calm * 600 / 1000);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTheftMovesTest, "VoxelSim.Crime.TheftMovesNothingLost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTheftMovesTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	FgtTestWorld(World, 913);
+	const int64 Money = TotalMoney(World);
+	FString Error;
+	int32 Done = 0, Debts = 0;
+	for (int32 i = 0; i < World.Population.Num() && Done < 60; ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
+		const FNpcId Me = R.Identity.Id;
+		const FLocationId Mine = R.State.Home;
+		const FLocationId Other = World.Locations[(i * 7) % World.Locations.Num()].Id;
+		FSimLocation* Victim = SimStock::Find(World, Other);
+		if (Other == Mine || Victim->Kind != ELocationKind::House) { continue; }
+		if (Done % 5 == 0) { FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall); PayMoney(*Victim, *Hall, FMath::Max<int64>(0, Victim->Money) + 50); ++Debts; }   // une dette : il n'y a rien a prendre
+		const int64 Before = Victim->Money;
+		ExecuteStealEnd(World, Me, Other, false);
+		const int64 After = SimStock::Find(World, Other)->Money;
+		if (Before < 0) { TestEqual(TEXT("une dette ne se vole pas"), After, Before); }
+		++Done;
+		if (!CheckSimInvariants(World, Error)) { AddError(Error); return false; }
+	}
+	TestTrue(TEXT("des vols"), World.TheftStats.Done > 0 && Debts > 0);
+	TestEqual(TEXT("pas un denier cree ni perdu"), TotalMoney(World), Money);
+	AddInfo(DescribeTheft(World));
+
+	// Saccager, bruler : le compteur de chaque marchandise reste exact, et l'argent survit au feu.
+	FNpcId A, B;
+	if (!TestTrue(TEXT("deux adultes"), FgtTestPair(World, A, B))) { return false; }
+	for (int32 k = 0; k < 12; ++k) { AdvanceSimTo(World, World.Now + SimTime::Day); ExecuteSabotage(World, A, B); }
+	const FLocationId House = World.FindNpc(B)->State.Home;
+	const int64 Purse = SimStock::Find(World, House)->Money;
+	TestTrue(TEXT("le feu prend"), StartFire(World, House, true));
+	TestFalse(TEXT("une maison brulee ne brule pas deux fois"), StartFire(World, House, true));
+	TestEqual(TEXT("l'argent survit"), SimStock::Find(World, House)->Money, Purse);
+	TestTrue(TEXT("les betes sont comptees"), TotalMoney(World) == Money);
+	AddInfo(DescribeFires(World));
+	if (const FSimBurntHouse* H = FindBurntHouse(World, House); TestNotNull(TEXT("maison inutilisable"), H))
+	{
+		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home == House) { TestEqual(TEXT("il loge chez son hote"), EffectiveHome(World, R).Value, H->Host.Value); } }
+	}
+	if (!CheckSimInvariants(World, Error)) { AddError(Error); return false; }
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTruthLockedTest, "VoxelSim.Crime.TruthIsLocked", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTruthLockedTest::RunTest(const FString&)
+{
+	const FString Root = FPaths::Combine(FPaths::ProjectDir(), TEXT("Source"));
+	TArray<FString> Files;
+	IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.*"), true, false);
+	const TArray<FString> Allowed = { TEXT("SimCrimeTruth.cpp"), TEXT("SimTheft.cpp"), TEXT("SimPlot.cpp"), TEXT("NpcCrimeCommands.cpp") };   // l'acte et la sauvegarde ; les essais sont dans Test/
+	int32 Seen = 0;
+	for (const FString& F : Files)
+	{
+		if (!F.EndsWith(TEXT(".cpp")) && !F.EndsWith(TEXT(".h"))) { continue; }
+		FString Text;
+		if (!FFileHelper::LoadFileToString(Text, *F) || !Text.Contains(TEXT("#include \"Sim/SimCrimeTruth.h\""))) { continue; }
+		++Seen;
+		if (!F.Contains(TEXT("/Test/")) && !Allowed.Contains(FPaths::GetCleanFilename(F))) { AddError(FString::Printf(TEXT("%s lit la verite des crimes"), *F)); }
+	}
+	TestTrue(TEXT("l'essai a bien lu les sources"), Seen >= 2);
+	return true;
+}
+
+// ---------------- Affame et sans secours : il vole avant de manger ses semences ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHungryStealTest, "VoxelSim.Crime.HungryStealBeforeSeeds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimHungryStealTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	FgtTestWorld(World, 914);
+	World.Economy.AlmsFromPerMille = MAX_int32;
+	World.Bond.bServices = false;
+	const FLocationId HomeId = World.Parcels[0].Home;
+	FSimLocation& Home = *SimStock::Find(World, HomeId);
+	const FHomeFood Food = CountHomeFood(World, Home);
+	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { SimStock::Destroy(World, Home, World.Eco.Crop[c], Food.FreeKg[c]); }
+	for (const FGoodIndex Good : World.Eco.Foods) { SimStock::Destroy(World, Home, Good, MAX_int32); }
+	PayMoney(Home, *SimStock::Find(World, World.Eco.Hall), FMath::Max<int64>(0, Home.Money) + 2 * HomeCredit(World, Home.Mouths));
+	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
+	AddInfo(DescribeTheft(World));
+	TestTrue(TEXT("la faim fait voler"), World.TheftStats.ByHunger > 0);
+	FString Error;
+	const bool bOk = CheckSimInvariants(World, Error);
+	TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimHiddenDeathTest.cpp` (nouveau fichier)

Une mort cachée le reste, et se découvre une seule fois.

```diff
--- avant
+++ apres
@@ -0,0 +1,160 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// =====================================================================
+//  Phase 9, section 2.1 : mourir n'est pas etre su mort.
+// =====================================================================
+namespace
+{
+	void HidTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 7;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	// Un marie dont le conjoint vit, et qui a un enfant vivant.
+	FNpcId HidTestVictim(const FSimWorld& World)
+	{
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
+			if (!IsSimulatedNpc(R) || !S || !IsSimulatedNpc(*S) || S->State.Spouse != R.Identity.Id) { continue; }
+			const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value);
+			if (!Children) { continue; }
+			for (const uint32 C : *Children) { const FNpcRecord* Child = World.FindNpc(FNpcId(C)); if (Child && IsSimulatedNpc(*Child)) { return R.Identity.Id; } }
+		}
+		return FNpcId();
+	}
+
+	// Combien de carnets disent cette personne morte ?
+	int32 HidTestKnow(const FSimWorld& World, FNpcId Dead)
+	{
+		int32 Count = 0;
+		for (const FNpcRecord& R : World.Population) { Count += IsSimulatedNpc(R) && FindFact(World, R.Identity.Id, EFactType::Death, Dead) ? 1 : 0; }
+		return Count;
+	}
+
+	bool HidTestGrieves(const FSimWorld& World, FNpcId Who, FNpcId Dead)
+	{
+		for (const FSimMoodRecord& M : World.Moods)
+		{
+			if (M.Npc != Who) { continue; }
+			for (const FSimFeeling& F : M.Slots) { if (F.Peak > 0 && F.Type == EEmotion::Grief && F.CauseId == Dead.Value) { return true; } }
+		}
+		return false;
+	}
+
+	int32 HidTestDeathLines(const FSimWorld& World, FNpcId Dead)
+	{
+		int32 Count = 0;
+		for (const FChronicleEntry& E : World.Chronicle) { Count += E.A == Dead && E.Type == EChronicleType::Death ? 1 : 0; }
+		return Count;
+	}
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHiddenDeathTest, "VoxelSim.Crime.HiddenDeathStaysHidden", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimHiddenDeathTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	HidTestMakeWorld(World, 91, 25);
+	AdvanceSimTo(World, World.Now + 20 * SimTime::Day);
+	const FNpcId Dead = HidTestVictim(World);
+	if (!TestTrue(TEXT("une victime"), Dead.IsValid())) { return false; }
+	const FNpcId Spouse = World.FindNpc(Dead)->State.Spouse;
+	const FLocationId Home = World.FindNpc(Dead)->State.Home;
+	const int32 Heirs = World.Inheritances.Num(), Memories = World.Memories.Num();
+
+	TestTrue(TEXT("il meurt"), KillNpc(World, Dead, EChronicleType::Death, false));
+	TestFalse(TEXT("mort pour le monde"), World.FindNpc(Dead)->State.bAlive);
+	TestTrue(TEXT("vivant pour les autres"), IsBelievedAlive(World, *World.FindNpc(Dead)));
+	TestEqual(TEXT("aucun souvenir"), World.Memories.Num(), Memories);
+	TestFalse(TEXT("on ne meurt pas deux fois"), KillNpc(World, Dead));
+
+	// Onze mois : personne ne l'apprend, personne ne le pleure, le conjoint ne cherche personne.
+	for (int32 m = 0; m < 11; ++m)
+	{
+		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+		if (!TestEqual(TEXT("aucun carnet ne le dit"), HidTestKnow(World, Dead), 0)) { return false; }
+		TestFalse(TEXT("le conjoint ne pleure pas"), HidTestGrieves(World, Spouse, Dead));
+		TestEqual(TEXT("rien dans la chronique"), HidTestDeathLines(World, Dead), 0);
+	}
+	if (World.FindNpc(Spouse)->State.bAlive) { TestTrue(TEXT("toujours marie, a ses yeux"), World.FindNpc(Spouse)->State.Spouse == Dead); }
+	TestFalse(TEXT("pas d'heritage"), World.Inheritances.ContainsByPredicate([Dead](const FSimInheritance& I) { return I.Dead == Dead; }));
+	FString Error;
+	const bool bValid = CheckSimInvariants(World, Error);
+	TestTrue(*FString::Printf(TEXT("monde valide : %s"), *Error), bValid);
+
+	// Un an : declare mort, une seule fois.
+	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+	TestFalse(TEXT("plus personne ne le croit vivant"), IsBelievedAlive(World, *World.FindNpc(Dead)));
+	TestEqual(TEXT("une ligne de chronique"), HidTestDeathLines(World, Dead), 1);
+	AddInfo(FString::Printf(TEXT("MORT CACHEE | heritages avant %d, apres %d ; %d carnets le savent"), Heirs, World.Inheritances.Num(), HidTestKnow(World, Dead)));
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimRevealOnceTest, "VoxelSim.Crime.RevealOnce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimRevealOnceTest::RunTest(const FString&)
+{
+	// Deux mondes jumeaux : une mort connue tout de suite, et une mort cachee puis decouverte dans la meme minute. Meme suite.
+	FSimWorld Known, Hidden;
+	HidTestMakeWorld(Known, 92, 25);
+	HidTestMakeWorld(Hidden, 92, 25);
+	AdvanceSimTo(Known, Known.Now + 20 * SimTime::Day);
+	AdvanceSimTo(Hidden, Hidden.Now + 20 * SimTime::Day);
+	const FNpcId Dead = HidTestVictim(Known);
+	const FNpcId Spouse = Known.FindNpc(Dead)->State.Spouse;
+	KillNpc(Known, Dead);
+	KillNpc(Hidden, Dead, EChronicleType::Death, false);
+	TestTrue(TEXT("decouvert"), RevealDeath(Hidden, Dead));
+	TestFalse(TEXT("une seule fois"), RevealDeath(Hidden, Dead));
+	TestFalse(TEXT("un vivant ne se decouvre pas"), RevealDeath(Hidden, Spouse));
+	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Hidden), ComputeSimWorldFingerprint(Known));
+	AdvanceSimTo(Known, Known.Now + 60 * SimTime::Day);
+	AdvanceSimTo(Hidden, Hidden.Now + 60 * SimTime::Day);
+	TestEqual(TEXT("deux mois apres : meme empreinte"), ComputeSimWorldFingerprint(Hidden), ComputeSimWorldFingerprint(Known));
+	TestTrue(TEXT("le conjoint le sait"), !Known.FindNpc(Spouse)->State.bAlive || HidTestKnow(Known, Dead) > 0);
+
+	// Sauver pendant que la mort est cachee.
+	FSimWorld World;
+	HidTestMakeWorld(World, 93, 25);
+	AdvanceSimTo(World, World.Now + 20 * SimTime::Day);
+	const FNpcId Other = HidTestVictim(World);
+	KillNpc(World, Other, EChronicleType::Death, false);
+	AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+	TArray<uint8> Bytes;
+	{ FMemoryWriter Writer(Bytes, true); if (!TestTrue(TEXT("ecrit"), SerializeSimWorld(Writer, World))) { return false; } }
+	FSimWorld Loaded;
+	Loaded.Params = World.Params;
+	Loaded.Catalog = World.Catalog;
+	Loaded.DailyLife = World.DailyLife;
+	{ FMemoryReader Reader(Bytes, true); if (!TestTrue(TEXT("relu"), SerializeSimWorld(Reader, Loaded))) { return false; } }
+	TestTrue(TEXT("toujours cachee"), IsDeathHidden(Loaded, Other));
+	AdvanceSimTo(World, World.Now + 380 * SimTime::Day);
+	AdvanceSimTo(Loaded, Loaded.Now + 380 * SimTime::Day);
+	TestEqual(TEXT("un an apres : meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
+	TestFalse(TEXT("declaree"), IsDeathHidden(World, Other));
+
+	// Celui qui trouve le corps le sait de ses yeux.
+	const FNpcId Last = HidTestVictim(World);
+	FNpcId Finder;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 20 && R.State.Home != World.FindNpc(Last)->State.Home) { Finder = R.Identity.Id; break; } }
+	KillNpc(World, Last, EChronicleType::Death, false);
+	RevealDeath(World, Last, Finder);
+	const FSimFact* F = FindFact(World, Finder, EFactType::Death, Last);
+	TestTrue(TEXT("le passant l'a vu lui-meme"), F && F->Source == Finder);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimMindTest.cpp` (modifié)

**Test existant modifié** : 5 termes au plus par choix datait d'avant les émotions. Il vérifie maintenant qu'aucun terme n'est perdu.

```diff
--- avant
+++ apres
@@ -183,5 +183,5 @@
 	{
 		TestTrue(TEXT("score borne"), O.Score >= 0 && O.Score <= 2000);
-		TestTrue(TEXT("au plus 5 termes"), O.NumTerms <= 5);
+		TestTrue(TEXT("aucun terme perdu"), O.NumTerms <= FActivityOption::MaxTerms);   // phase 9 : 5 datait d'avant les emotions
 	}
 	return true;
```

### `Source/VoxelAISimulationModule/Private/Test/SimPlotTest.cpp` (nouveau fichier)

Les projets : la plupart s'arrêtent.

```diff
--- avant
+++ apres
@@ -0,0 +1,144 @@
+#include "Misc/AutomationTest.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimPlot.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimCrimeTruth.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimTalk.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 9A : le meurtre, de l'idee au corps retrouve. Noms prefixes "PltTest".
+namespace
+{
+	void PltTestWorld(FSimWorld& World, uint64 Seed)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 9;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		CreateSimWorld(World, P, FSimRules(), 60, Config);
+		EnableDailyLife(World);
+	}
+
+	// Un homme que rien ne retient, et sa cible.
+	bool PltTestPair(FSimWorld& World, FNpcId& A, FNpcId& B)
+	{
+		for (const FNpcRecord& X : World.Population) for (const FNpcRecord& Y : World.Population)
+		{
+			if (!IsSimulatedNpc(X) || !IsSimulatedNpc(Y) || X.State.Home == Y.State.Home) { continue; }
+			const int32 AX = X.GetAgeYears(World.Now), AY = Y.GetAgeYears(World.Now);
+			if (AX < 20 || AX > 45 || AY < 20 || AY > 45 || !IsAllowedTarget(World, X.Identity.Id, Y.Identity.Id, EViolenceKind::Kill)) { continue; }
+			A = X.Identity.Id; B = Y.Identity.Id;
+			FNpcRecord* R = World.FindNpc(A);
+			R->Identity.Personality[(int32)EPersonalityAxis::Aggressiveness] = 100;
+			R->Identity.Personality[(int32)EPersonalityAxis::Courage] = 100;
+			R->Identity.Personality[(int32)EPersonalityAxis::Loyalty] = -100;
+			R->Identity.Personality[(int32)EPersonalityAxis::Sociability] = 0;
+			R->Identity.Personality[(int32)EPersonalityAxis::Discipline] = -100;
+			DriftValue(World, A, ESimValue::Honour, -100);
+			DriftValue(World, A, ESimValue::Faith, -100);
+			World.Conflict.DependantMax = 0;
+			World.Conflict.Plot.NervePerMille = -1000;
+			return true;
+		}
+		return false;
+	}
+
+	// Fait tuer B par A, de bout en bout, par les vrais evenements. Faux s'il n'a pas pu.
+	bool PltTestMurder(FSimWorld& World, FNpcId A, FNpcId B)
+	{
+		AddGrievance(World, A, B, EGrievanceCause::KinKilled, 1000);
+		for (FSimGrievance& G : World.Grievances) { if (G.Holder == A && G.Target == B) { G.Stage = 5; } }
+		if (!StartPlot(World, A, B, (uint8)EGrievanceCause::KinKilled)) { return false; }
+		for (int32 d = 0; d < 40 && World.FindNpc(B)->State.bAlive && FindPlot(World, A); ++d)
+		{
+			for (FSimGrievance& G : World.Grievances) { if (G.Holder == A && G.Target == B) { G.Force = 1000; } }
+			AdvanceSimTo(World, World.Now + SimTime::Day);
+		}
+		return true;
+	}
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimMurderTest, "VoxelSim.Crime.UnseenStaysUnknown", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimMurderTest::RunTest(const FString&)
+{
+	int32 Attempts = 0, Dead = 0, Hidden = 0, Found = 0;
+	for (uint64 Seed = 921; Seed < 951 && Dead < 4; ++Seed)
+	{
+		FSimWorld World;
+		PltTestWorld(World, Seed);
+		FNpcId A, B;
+		if (!TestTrue(TEXT("deux adultes"), PltTestPair(World, A, B))) { return false; }
+		const int64 Money = TotalMoney(World);
+		World.Conflict.Plot.ConfessPerMille = 0;                 // sans aveu, personne ne peut savoir
+		World.Conflict.Plot.AskFriendPerMille = 0;
+		if (!TestTrue(TEXT("le projet commence"), PltTestMurder(World, A, B))) { return false; }
+		Attempts += (int32)World.PlotStats.Attempts;
+		if (const FSimGrievance* G = FindGrievance(World, A, B))
+		{
+			const FSimConflictChoice W = WeighConflict(World, *G);
+			AddInfo(FString::Printf(TEXT("PLOT %llu : acte %d essaye %d attrait %d morale %d peur %d siens %d calme %d ; mediateur %d eviter %d rien %d ; %s"), (unsigned long long)Seed, (int32)W.Act, (int32)W.Tried, W.Attraction, W.Morale, W.Fear, W.Dependants, W.Calm, W.Mediate, W.Avoid, W.Nothing, *DescribePlots(World)));
+		}
+		TestEqual(TEXT("l'argent ne bouge pas"), TotalMoney(World), Money);
+		FString Error;
+		if (!CheckSimInvariants(World, Error)) { AddError(Error); return false; }
+		const bool bCorpse = World.PlotStats.Murders > 0;
+		if (!bCorpse) { continue; }
+		++Dead;
+		Hidden += IsDeathHidden(World, B) ? 1 : 0;
+
+		// Sauvegarde au milieu : la suite est la meme.
+		TArray<uint8> Bytes;
+		{ FMemoryWriter Ar(Bytes, true); SerializeSimWorld(Ar, World); }
+		FSimWorld Again;
+		PltTestWorld(Again, Seed);
+		Again.Conflict = World.Conflict;
+		{ FMemoryReader Ar(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(Ar, Again)); }
+		TArray<uint8> Bytes2;
+		{ FMemoryWriter Ar(Bytes2, true); SerializeSimWorld(Ar, Again); }
+		TestTrue(TEXT("projets, corps et verite survivent a la sauvegarde"), Bytes == Bytes2);
+
+		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+		Found += (int32)World.PlotStats.Found;
+		for (const TArray<FSimFact>& Book : World.Facts) for (const FSimFact& F : Book)
+		{
+			if (F.Type == EFactType::Killed && F.Object == B.Value && F.Subject == A) { AddError(FString::Printf(TEXT("graine %llu : quelqu'un connait le coupable, sans temoin ni aveu"), (unsigned long long)Seed)); }
+		}
+		for (const FChronicleEntry& E : World.Chronicle) { if (E.Type == EChronicleType::Killing && (E.A == A || E.B == A)) { AddError(TEXT("la chronique nomme le tueur")); } }
+	}
+	AddInfo(FString::Printf(TEXT("Meurtre : %d tentatives, %d morts, %d d'abord caches, %d corps retrouves"), Attempts, Dead, Hidden, Found));
+	TestTrue(TEXT("des meurtres ont eu lieu"), Dead >= 2);
+	TestTrue(TEXT("des corps retrouves"), Found >= 1);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimPlotAbandonTest, "VoxelSim.Crime.MostGiveUp", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimPlotAbandonTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	PltTestWorld(World, 930);
+	FNpcId A, B;
+	if (!TestTrue(TEXT("deux adultes"), PltTestPair(World, A, B))) { return false; }
+	TestFalse(TEXT("jamais soi-meme"), StartPlot(World, A, A, 1));
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R)) { continue; }
+		if (R.GetAgeYears(World.Now) < 16) { TestFalse(TEXT("jamais un enfant"), StartPlot(World, A, R.Identity.Id, 1)); TestFalse(TEXT("jamais par un enfant"), StartPlot(World, R.Identity.Id, B, 1)); }
+		if (R.State.Spouse.IsValid()) { TestFalse(TEXT("jamais son conjoint"), StartPlot(World, R.Identity.Id, R.State.Spouse, 1)); }
+	}
+	// Le grief a disparu : au premier pas, il renonce.
+	TestTrue(TEXT("projet"), StartPlot(World, A, B, (uint8)EGrievanceCause::Theft));
+	TestFalse(TEXT("un seul projet a la fois"), StartPlot(World, A, B, (uint8)EGrievanceCause::Theft));
+	AdvanceSimTo(World, World.Now + 3 * SimTime::Day);
+	TestTrue(TEXT("sans grief, il renonce"), FindPlot(World, A) == nullptr && World.PlotStats.Abandoned >= 1);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h` (modifié)

L'activité « voler », à la fin.

```diff
--- avant
+++ apres
@@ -112,4 +112,5 @@
 	Play = 14,               // un enfant joue chez un camarade (phase 8)
 	Care = 15,               // au chevet d'un malade (phase 8)
+	Steal = 16,              // chez un autre, ou dans son champ (phase 9). Ne jamais l'envoyer tel quel a un client
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Des domaines de hasard à part.

```diff
--- avant
+++ apres
@@ -61,5 +61,7 @@
 	Health = 22,             // phase 8 : maladies, contagion, soins
 	Family = 23,             // phase 8 : naissances, metiers, heritage
+	Conflict = 25,           // phase 9 : griefs, actes, combats
 	Talk = 24,               // phase 8 : deformations, liaisons vues, coupables
+	Fight = 26,              // phase 9 : echanges d'un combat
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimConflict.h` (nouveau fichier)

Les données de 16 octets, les réglages, et le contrat de la porte.

```diff
--- avant
+++ apres
@@ -0,0 +1,180 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimFight.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimTheft.h"
+#include "Sim/SimFire.h"
+#include "Sim/SimPlot.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 9A : l'envie, les griefs, l'escalade.
+//
+//  Un GRIEF va d'une personne vers celle qu'elle CROIT responsable : elle peut hair un innocent.
+//  Une fois par mois, ceux qui en veulent assez a quelqu'un comparent : monter d'une etape, refaire la meme,
+//  chercher un mediateur, l'eviter, ne rien faire. Une etape de plus demande d'avoir essaye la precedente.
+//  Tout est rare : une ligne par paire concernee, aucun parcours chaque jour.
+//  Coupee (bEnabled = false) : la simulation est identique a la phase 8.
+// =====================================================================
+
+// Tout acte qui fait du mal a quelqu'un. Il n'y a PAS de valeur pour une violence sexuelle : elle n'existe pas dans ce jeu.
+enum class EViolenceKind : uint8
+{
+	Threat, Robbery, Assault, Kill,                    // entre habitants
+	Question, Imprison, Torture, Execute,              // par la justice (9B)
+	Count
+};
+
+/** LA porte de tout acte violent. Faux si l'un des deux a moins de 16 ans, si ce sont des conjoints (maries, ou qui se frequentent),
+ *  si c'est la meme personne, si l'un est mort, ou si un joueur devait etre emprisonne de force, torture ou execute.
+ *  Un complice passe par la meme porte, une fois comme auteur. */
+VOXELAISIMULATIONMODULE_API bool IsAllowedTarget(const FSimWorld& World, FNpcId Author, FNpcId Target, EViolenceKind Kind);
+
+// Pourquoi il lui en veut. Valeurs SAUVEGARDEES : ajouter a la fin. 31 au plus (cinq bits, voir GrievanceBit).
+enum class EGrievanceCause : uint8
+{
+	None = 0, Envy = 1, Land = 2, Theft = 3, Love = 4, Blows = 5, Sabotage = 6, KinKilled = 7, Threat = 8, Inheritance = 9, Command = 10,
+	Count
+};
+
+// Les actes que l'on compare chaque mois. Valeurs SAUVEGARDEES dans Stage (1 a 5).
+enum class EConflictAct : uint8 { None = 0, Slander = 1, Threaten = 2, Sabotage = 3, Assault = 4, Murder = 5, Mediate = 6, Avoid = 7, Count };
+
+namespace GrievanceBit
+{
+	constexpr uint8 CauseMask = 0x1F;
+	constexpr uint8 Next      = 0x20;                  // il est decide : l'etape suivante, a la prochaine occasion
+	constexpr uint8 Again     = 0x40;                  // il est decide : la meme etape, a la prochaine occasion
+	constexpr uint8 Avoids    = 0x80;                  // il l'evite
+	constexpr uint8 Pending   = Next | Again;
+}
+
+// Un grief. 16 octets. World.Grievances est trie par (Holder, Target).
+struct FSimGrievance
+{
+	FNpcId Holder;
+	FNpcId Target;                     // celui qu'il CROIT responsable
+	int32  LastDay = 0;                // jour du dernier acte
+	int16  Force = 0;                  // 0 a 1000
+	uint8  Stage = 0;                  // derniere etape essayee (EConflictAct, 0 a 5)
+	uint8  CauseBits = 0;              // EGrievanceCause + GrievanceBit
+
+	EGrievanceCause Cause() const { return (EGrievanceCause)(CauseBits & GrievanceBit::CauseMask); }
+	bool Has(uint8 Bit) const { return (CauseBits & Bit) != 0; }
+	void Set(uint8 Bit) { CauseBits = (uint8)(CauseBits | Bit); }
+	void Clear(uint8 Bit) { CauseBits = (uint8)(CauseBits & (0xFF ^ Bit)); }
+};
+static_assert(sizeof(FSimGrievance) == 16, "FSimGrievance : 16 octets");
+
+struct FConflictRules
+{
+	bool  bEnabled = true;             // toute la partie 9A
+	int32 MaxStage = 5;                // derniere etape permise (essais) ; 5 = tout
+
+	// --- L'envie ---
+	int32 EnvyHomes = 6;               // foyers compares au plus
+	int32 EnvyMin = 200;
+	int32 EnvyDays = 60;
+	int32 EnvyLoss = 400;              // perdre une terre ou un amour face a quelqu'un
+	int32 SpurWorkPerMille = 150;      // elan : travail +15 % a pleine envie
+	int32 SpurBias = 60;               // [P] neuf villages : 47 % d'elans sans lui. Les envieux ont moins recolte, donc souvent moins de zele
+	int32 SourPerMonth = 20;           // aigreur : le grief grandit
+	int32 SourOpinionCap = 12;         // et l'opinion baisse d'un point par mois, douze au plus
+
+	// --- Les griefs ---
+	int32 LandForce = 300, TheftForce = 250, LoveForce = 400, BlowsForce = 350, SabotageForce = 600, KinForce = 1000, ThreatForce = 150;
+	int32 FadePerMille = 50;           // par mois
+	int32 FadeAvoidPerMille = 100;     // par mois, quand il l'evite
+	int32 ForgetBelow = 10;            // doit rester SOUS SourPerMonth : a 20, un grief d'envie mourait le jour de sa naissance
+
+	// --- L'escalade ---
+	int32 StageForce[6] = { 0, 150, 300, 450, 600, 850 };
+	int32 StageGravity[6] = { 0, 50, 150, 350, 600, 1500 };
+	int32 StageRisk[6] = { 0, 100, 300, 300, 600, 500 };   // [P] risque cru sans rien savoir du lieu
+	int32 StageWaitDays = 30;
+	int32 ShockForce = 1200;           // chagrin + colere dus a cette personne : on saute des etapes
+	int32 FearOfPunishment = 300;      // [P] ce que chacun craint sans avoir jamais vu une peine
+	int32 DependantWeight = 100, DependantMax = 400;
+	int32 LandGainMax = 300;
+
+	// --- Ce qui arrete ---
+	int32 ConfidePerMille = 300;       // [P] par mois, il en parle a son meilleur ami
+	int32 CalmMin = 100, CalmMax = 250;
+	int32 StirPerMille = 100;          // un ami agressif attise
+	int32 FriendAggressive = 40;
+	int32 MediatorAge = 50, MediatorOpinion = 20;
+	int32 AvoidPlacePerMille = 700;    // poids d'une activite la ou se trouve celui qu'il evite
+
+	// --- Medire, menacer ---
+	int32 SlanderListeners = 2, SlanderOpinion = 3, SlanderCap = 15, SlanderDays = 365;
+	int32 ThreatFearMin = 200, ThreatFearMax = 500, ThreatFearDays = 20;
+	int32 ThreatYieldPerMille = 400;   // la cible cede : le grief baisse d'autant
+
+	FFightRules  Fight;                // se battre (SimFight.h)
+	FInjuryRules Injury;               // les plaies (SimInjury.h)
+	FTheftRules  Theft;                // voler, saccager (SimTheft.h)
+	FFireRules   Fire;                 // le feu (SimFire.h)
+	FPlotRules   Plot;                 // projets de meurtre, bagarres, corps (SimPlot.h)
+};
+
+// Pourquoi il a decide cela. Transitoire : pour la fiche, le banc et les tests.
+struct FSimConflictChoice
+{
+	FNpcId Holder, Target;
+	int32  Day = 0;
+	int32  Force = 0;
+	EConflictAct Act = EConflictAct::None;
+	EConflictAct Tried = EConflictAct::None;   // l'etape pesee, meme refusee
+	int32  Attraction = 0, Gain = 0, Morale = 0, Fear = 0, Dependants = 0, Calm = 0;
+	int32  Mediate = 0, Avoid = 0, Nothing = 0;
+	bool   bShock = false;
+};
+
+struct FConflictStats
+{
+	int64 EnvyRaised = 0, EnvySpur = 0, EnvySour = 0;
+	TSet<uint32> SpurPeople, SourPeople;   // les memes, par personne : un envieux revient chaque mois
+	int64 Raised[(int32)EGrievanceCause::Count] = {};
+	int64 Acts[(int32)EConflictAct::Count] = {};
+	int64 Lost = 0;                    // decides, jamais faits : pas d'occasion
+	int64 Refused = 0;                 // la porte IsAllowedTarget a dit non
+	int64 Calmed = 0, Stirred = 0, Mediated = 0, MediationFailed = 0;
+	int64 ThreatYield = 0, ThreatReply = 0, ThreatIgnored = 0;
+	TArray<FSimConflictChoice> Choices;   // les derniers, 4 000 au plus
+};
+
+VOXELAISIMULATIONMODULE_API bool ConflictOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const FSimGrievance* FindGrievance(const FSimWorld& World, FNpcId Holder, FNpcId Target);
+/** Ajoute Amount au grief (cree la ligne). La cause la plus forte reste. Sans effet entre conjoints, sur soi, ou si l'un est mort (a sa connaissance). */
+VOXELAISIMULATIONMODULE_API void AddGrievance(FSimWorld& World, FNpcId Holder, FNpcId Target, EGrievanceCause Cause, int32 Amount);
+
+/** Fonction pure : ce que l'envie retient d'un ecart. Ambition, loyaute et opinion de -100 a 100. */
+VOXELAISIMULATIONMODULE_API int32 EnvyFrom(int32 Theirs, int32 Mine, int32 Ambition, int32 Loyalty, int32 Opinion);
+/** Vrai : son envie le fait travailler. Faux : elle l'aigrit. Selon son caractere de maintenant. */
+VOXELAISIMULATIONMODULE_API bool  EnvySpurs(const int8* Personality, int32 Bias = 0);
+/** Poids sur le travail : 1000 sans envie ou s'il est aigri. */
+VOXELAISIMULATIONMODULE_API int32 EnvyZealPerMille(const FSimWorld& World, const int8* Personality, int32 EnvyLevel);
+
+/** La note d'un acte (section 5.2), sans rien changer au monde. */
+VOXELAISIMULATIONMODULE_API FSimConflictChoice WeighConflict(const FSimWorld& World, const FSimGrievance& Grievance);
+
+// --- Branchements ---
+VOXELAISIMULATIONMODULE_API void ConflictVillageDay(FSimWorld& World);                                  // agit le premier du mois
+VOXELAISIMULATIONMODULE_API void ConflictOnEncounter(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where);   // Where invalide : en chemin
+VOXELAISIMULATIONMODULE_API void ConflictOnLandLost(FSimWorld& World, FNpcId Loser, FNpcId Winner);
+VOXELAISIMULATIONMODULE_API void ConflictOnRival(FSimWorld& World, FNpcId Betrayed, FNpcId Rival);
+VOXELAISIMULATIONMODULE_API void ConflictOnMarriage(FSimWorld& World, FNpcId A, FNpcId B);
+VOXELAISIMULATIONMODULE_API void ConflictOnInheritance(FSimWorld& World, FNpcId Loser, FNpcId Winner);
+/** 1000, ou moins si la personne qu'il evite est a ce lieu en ce moment. */
+VOXELAISIMULATIONMODULE_API int32 ConflictPlacePerMille(const FSimWorld& World, FNpcId Id, FLocationId Where);
+
+VOXELAISIMULATIONMODULE_API bool    ValidateConflicts(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeConflicts(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatConflictSheet(const FSimWorld& World, FNpcId Id);
+VOXELAISIMULATIONMODULE_API const TCHAR* GrievanceCauseName(EGrievanceCause Cause);
+VOXELAISIMULATIONMODULE_API const TCHAR* ConflictActName(EConflictAct Act);
+
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimGrievance& G);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCrimeBook.h` (nouveau fichier)

Le côté « écrire » du livre, séparé du côté « lire ».

```diff
--- avant
+++ apres
@@ -0,0 +1,39 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Catalog/SimCatalog.h"
+
+// =====================================================================
+//  Phase 9 : le registre des crimes, FERME.
+//
+//  Tout le monde peut inclure ce fichier : il ne donne rien. Les lignes sont privees, et seul FCrimeTruth (SimCrimeTruth.h)
+//  sait les lire. Un enqueteur, un juge ou une conversation qui voudrait tricher ne compilerait pas.
+//  Qui a le droit d'inclure SimCrimeTruth.h : l'execution des actes, la sauvegarde, la fiche de debug, les essais (TruthIsLocked).
+// =====================================================================
+
+// Valeurs SAUVEGARDEES : ajouter avant Count.
+enum class ECrimeKind : uint8 { None = 0, Theft = 1, Sabotage = 2, Arson = 3, Assault = 4, Murder = 5, Count };
+
+struct FSimCrime
+{
+	uint32      Id = 0;
+	FNpcId      Author, Helper, Victim;   // Victim : le chef du foyer vole, ou la personne frappee
+	FLocationId Where;
+	int32       Minute = 0;
+	int32       Amount = 0;            // unites volees ou detruites, ou deniers si Good est vide
+	FName       Good;                  // nom de la marchandise : un indice change avec le catalogue
+	uint8       Kind = 0;              // ECrimeKind
+	uint8       Cause = 0;             // EGrievanceCause, ou None
+};
+
+struct FSimThiefHabit { FNpcId Npc; int32 LastDay = 0; int32 Count = 0; };   // vols reussis : le frein moral s'use
+
+class FSimCrimeBook
+{
+	friend struct FCrimeTruth;
+	TArray<FSimCrime>      Rows;       // par Id croissant
+	TArray<FSimThiefHabit> Habits;     // tries par Npc
+	uint32                 LastId = 0;
+};
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCrimeBook& Book);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCrimeTruth.h` (nouveau fichier)

Les fonctions pour LIRE la vérité. L'essai `TruthIsLocked` liste qui peut inclure ce fichier.

```diff
--- avant
+++ apres
@@ -0,0 +1,23 @@
+#pragma once
+
+#include "Sim/SimCrimeBook.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  LA VERITE. N'incluez ce fichier QUE pour executer un acte, sauvegarder, afficher la fiche de debug ou essayer.
+//  L'enquete, le juge, la vengeance et la conversation n'ont pas le droit : l'essai Crime.TruthIsLocked lit les sources
+//  et echoue si un autre fichier l'inclut.
+// =====================================================================
+struct VOXELAISIMULATIONMODULE_API FCrimeTruth
+{
+	static uint32 Record(FSimWorld& World, FSimCrime Crime);          // donne l'Id et la date
+	static const TArray<FSimCrime>& Rows(const FSimWorld& World);
+	static TArray<FSimCrime>& MutableRows(FSimWorld& World);          // essais seulement : echanger un coupable en secret
+	static int32 ThiefCount(const FSimWorld& World, FNpcId Npc);
+	static int32 ThiefLastDay(const FSimWorld& World, FNpcId Npc);    // tres ancien s'il n'a jamais vole
+	static void  ThiefSucceeded(FSimWorld& World, FNpcId Npc);
+	static void  Serialize(FArchive& Ar, FSimCrimeBook& Book);
+	static FString Describe(const FSimWorld& World, int32 MaxLines);
+};
+VOXELAISIMULATIONMODULE_API const TCHAR* CrimeKindName(ECrimeKind Kind);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h` (modifié)

Ces causes, ajoutées à la fin.

```diff
--- avant
+++ apres
@@ -30,5 +30,5 @@
 	Joy = 0, Pride = 1, Gratitude = 2, Affection = 3, Relief = 4, Hope = 5,
 	Grief = 6, Fear = 7, Anger = 8, Shame = 9, Guilt = 10, Loneliness = 11,
-	Envy = 12,        // inactive : sa cause arrive en phase 9
+	Envy = 12,        // phase 9 : un voisin reussit mieux, ou l'a emporte sur lui
 	Jealousy = 13,    // phase 8 : suit la croyance, pas la verite
 	Contempt = 14,    // phase 8
@@ -65,4 +65,9 @@
 	Betrayed = 32,       // phase 8 : il croit a une liaison de son conjoint
 	Despised = 33,       // phase 8 : il a appris un acte contraire a ses valeurs
+	Envied = 34,         // phase 9 : CauseId a mieux reussi
+	Threatened = 35,     // phase 9 : CauseId l'a menace
+	Wronged = 36,        // phase 9 : on l'a vole ou saccage. Sans CauseId : il ne sait pas qui
+	HouseBurnt = 37,     // phase 9 : sa maison a brule
+	TookLife = 38,       // phase 9 : il a tue CauseId
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

Les nouveaux événements et causes de mort.

```diff
--- avant
+++ apres
@@ -16,4 +16,10 @@
 	Encounter   = 7,       // phase 8 : Primary et Secondary se rencontrent pendant leur activite (SimBond.h)
 	IllnessEnd  = 8,       // phase 8 : la maladie de Primary finit (guerison ou mort). Relit l'etat : perime si elle a change.
+	FightStep   = 9,       // phase 9 : l'echange suivant d'un combat, pres d'un joueur seulement. Reserve.
+	InjuryEnd   = 10,      // phase 9 : une blessure de Primary finit (guerison, sequelle ou mort). Relit l'etat, comme IllnessEnd.
+	PlotStep    = 11,      // phase 9 : l'etape suivante du projet de Primary. Perime si World.Plots dit une autre minute.
+	CaseStep    = 12,      // phase 9B : l'etape suivante d'une affaire. Reserve.
+	CorpseFound = 13,      // phase 9 : Primary passe la ou git Secondary, et le voit
+	Brawl       = 14,      // phase 9 : une dispute tourne aux coups (hors de la decision en cours)
 	Count
 };
@@ -51,4 +57,7 @@
 	Illness         = 9,   // phase 8 : A = mort de maladie
 	Childbirth      = 10,  // phase 8 : A = morte en couches, ou nouveau-ne mort dans ses 28 premiers jours
+	Wounds          = 11,  // phase 9 : A = mort de ses blessures
+	Killing         = 12,  // phase 9 : A = trouve mort, tue. Par qui : la chronique ne le sait pas.
+	Fire            = 13,  // phase 9 : A = mort dans l'incendie de sa maison
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFight.h` (nouveau fichier)

L'interface de combat (chapitre 3).

```diff
--- avant
+++ apres
@@ -0,0 +1,116 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 9A, section 7 : se battre.
+//
+//  UNE SEULE PORTE : IFightResolver. Le crime, les blessures et la justice ne connaissent que ce que le combat leur dit :
+//  un coup (OnExchange) et une issue (EndFight). Ils ne savent pas COMMENT on s'est battu.
+//
+//  FCalculatedFight est la premiere version : un calcul, loin comme pres des joueurs. Le vrai systeme de combat sera ecrit
+//  plus tard par l'auteur du projet et prendra sa place, pres d'un joueur, avec la geometrie reelle des coups.
+//  ATTENTION, ce jour-la : loin des joueurs, on gardera ce calcul. Il faudra alors regler FFightRules pour qu'il donne les
+//  MEMES taux de blessures et de morts que le vrai combat, sinon un village observe et un village lointain vivront deux
+//  histoires differentes. MeasureFights donne ces taux : comparer les deux avec lui.
+//
+//  Les tirages ont une cle : (numero du combat, numero de l'echange, personne). JAMAIS l'heure : un combat etale sur
+//  quinze secondes devant un joueur donne la meme issue que le meme combat calcule d'un coup.
+// =====================================================================
+
+// Valeurs SAUVEGARDEES : ajouter a la fin de chaque liste.
+enum class EFightIntent : uint8 { Brawl = 0, Rob = 1, Kill = 2, Duel = 3, Arrest = 4, Count };
+enum class EFightWeapon : uint8 { Fists = 0, Stick = 1, Tool = 2, Knife = 3, Blade = 4, Bow = 5, Fire = 6, Count };   // Fire : une brulure, jamais une arme
+enum class EFightPart   : uint8 { Head = 0, Torso = 1, Arm = 2, Leg = 3, Count };
+enum class EWoundSeverity : uint8 { None = 0, Light = 1, Strong = 2, Grave = 3 };
+enum class EFightEnd : uint8
+{
+	None = 0,          // il dure encore
+	AFled = 1, BFled = 2,
+	AYielded = 3, BYielded = 4,
+	ADown = 5, BDown = 6,          // a terre, blesse grave
+	ADead = 7, BDead = 8,          // tue sur place : seulement avec l'intention Kill
+	Spent = 9,                     // dix echanges : ils n'en peuvent plus
+	Stopped = 10,                  // on les a separes
+	Count
+};
+
+struct FFightWeaponDef { const TCHAR* Name; int32 StrongPerMille; int32 GravePerMille; };
+VOXELAISIMULATIONMODULE_API const FFightWeaponDef& FightWeaponDef(EFightWeapon Weapon);
+
+// Reglages. Configuration : non sauvegardee.
+struct FFightRules
+{
+	int32 MaxExchanges = 10;
+	int32 HitBase = 450, HitPerWound = 60, HitEdgeMax = 150, HitSurprise = 250, HitMin = 100, HitMax = 850;
+	int32 GoOnBase = 800, GoOnPerCourage = 2, GoOnPerWound = 130, GoOnPerDealt = 60, GoOnMax = 950;
+	int32 FleePerMille = 500;          // celui qui arrete fuit une fois sur deux ; sinon il se rend
+	int32 DownDiesPerMille = 250;      // intention Kill : un vaincu a terre ou qui s'est rendu
+	int32 ExchangeSeconds = 20;        // loin des joueurs, en temps de jeu
+	int32 PartPerMille[(int32)EFightPart::Count] = { 200, 350, 300, 150 };   // [P]
+};
+
+// Un combat : tout ce que le calcul lit est fige ici au depart. 32 octets. World.Fights : ceux qui durent encore.
+struct FSimFight
+{
+	uint32 Id = 0;
+	FNpcId A, B;                       // A : celui qui commence
+	FLocationId Where;                 // invalide : en chemin
+	int32  StartMinute = 0;
+	int16  EdgeA = 0;                  // avantage de A en force et agilite, -150 a 150 (B a l'oppose)
+	int8   CourageA = 0, CourageB = 0;
+	uint8  Intent = 0;                 // EFightIntent
+	uint8  WeaponA = 0, WeaponB = 0;   // EFightWeapon
+	uint8  Index = 0;                  // echanges deja faits
+	uint8  WoundsA = 0, WoundsB = 0;   // blessures fortes ou graves RECUES dans ce combat
+	uint8  Surprise = 0;               // A frappe avant que B ait compris
+	uint8  End = 0;                    // EFightEnd
+};
+static_assert(sizeof(FSimFight) == 32, "FSimFight : 32 octets");
+
+/** Celui qui recoit les nouvelles d'un combat. La simulation en est une (SimInjury.cpp) ; un essai en est une autre. */
+class IFightListener
+{
+public:
+	virtual ~IFightListener() = default;
+	/** Author a touche l'autre. Severity : None = le coup n'a pas porte. */
+	virtual void OnExchange(uint32 FightId, int32 Index, FNpcId Author, EFightPart Part, EWoundSeverity Severity) = 0;
+	virtual void EndFight(uint32 FightId, EFightEnd End) = 0;
+};
+
+/** Celui qui decide ce qui se passe entre deux personnes qui se battent. A remplacer par le vrai combat.
+ *  Contrat : StartFight une fois ; puis autant d'OnExchange que l'on veut, Index croissant ; puis UN EndFight, toujours,
+ *  meme si l'un disparait (Stopped). Tout se passe sur le serveur. */
+class IFightResolver
+{
+public:
+	virtual ~IFightResolver() = default;
+	virtual void StartFight(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener) = 0;
+	/** Fait avancer le combat d'un echange. Faux : il est fini. */
+	virtual bool Step(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener) = 0;
+};
+
+/** Le combat calcule. Sans etat : tout est dans FSimFight. */
+class VOXELAISIMULATIONMODULE_API FCalculatedFight : public IFightResolver
+{
+public:
+	virtual void StartFight(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener) override;
+	virtual bool Step(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener) override;
+	/** Jusqu'au bout. */
+	void Run(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener);
+};
+
+// Fonctions pures : les deux formules du combat, en pour mille.
+VOXELAISIMULATIONMODULE_API int32 FightHitPerMille(const FFightRules& Rules, int32 AttackerWounds, int32 Edge, bool bSurprise);
+VOXELAISIMULATIONMODULE_API int32 FightGoOnPerMille(const FFightRules& Rules, int32 Courage, int32 WoundsTaken, int32 WoundsDealt);
+
+/** Les taux de N combats entre gens de force egale : la mesure a comparer quand le vrai combat existera. */
+struct FFightMeasure { int32 Fights = 0; int64 Exchanges = 0; int32 StrongWounded = 0; int32 Grave = 0; int32 Killed = 0; int32 Fled = 0, Yielded = 0, Down = 0, Spent = 0; };
+VOXELAISIMULATIONMODULE_API FFightMeasure MeasureFights(IFightResolver& Resolver, const FFightRules& Rules, EFightIntent Intent, EFightWeapon WeaponA, EFightWeapon WeaponB, bool bSurprise, int32 Count);
+
+VOXELAISIMULATIONMODULE_API const TCHAR* FightEndName(EFightEnd End);
+VOXELAISIMULATIONMODULE_API const TCHAR* FightPartName(EFightPart Part);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFight& F);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFire.h` (nouveau fichier)

Les données et les réglages du feu.

```diff
--- avant
+++ apres
@@ -0,0 +1,52 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 9A, section 5.6 : le feu. SIMULATION SEULEMENT : aucun voxel n'est modifie.
+//
+//  Une maison brulee est inutilisable un temps ; une part du stock est perdue (notee dans le Ledger) ; l'argent, en metal,
+//  survit. Le foyer dort et mange chez un hote, et mange donc le stock de son HOTE (comme une fuite de la phase 7).
+//  Les accidents existent : sans eux, tout feu serait un crime evident.
+//  Un incendie volontaire n'a lieu que dans une maison VIDE : personne, et surtout aucun enfant, n'en est la cible.
+//
+//  Pour le coeur voxel (Docs/PNJ_phase9_feu.md) : World.BurntHouses dit ou, depuis quand et jusqu'a quand.
+// =====================================================================
+
+struct FSimBurntHouse                  // World.BurntHouses, triees par Home
+{
+	FLocationId Home, Host;
+	int32       StartMinute = 0;
+	int32       UntilDay = 0;
+	int32       LossPerMille = 0;      // ce que le feu a pris, une fois les seaux passes
+};
+
+struct FFireRules
+{
+	bool  bAccidents = true;
+	int32 AccidentPerHouseYear = 1000; // [P] par million : une maison sur mille chaque annee
+	int32 MinDays = 30, MaxDays = 120;
+	int32 LossMin = 200, LossMax = 800;
+	int32 HelpMeters = 120, MaxHelpers = 10, HelpOpinion = -20;
+	int32 HelpPerMille = 60;           // [P] chaque paire de bras sauve 6 % de ce qui brulerait
+	int32 SpreadMeters = 12, SpreadPerMille = 150, MaxSpread = 3;
+	int32 BurnPerMille = 120, BurnFrailPerMille = 300;   // [P] endormi ; malade, alite ou moins de 7 ans
+	int32 KillFrailPerMille = 60;      // [P]
+	int32 ArsonPerMille = 80;          // [P] un sabotage sur douze, au plus, quand la maison est vide
+	int32 ArsonForce = 600;
+};
+
+struct FFireStats { int64 Accidents = 0, Arsons = 0, Spread = 0, Burnt = 0, Dead = 0, Helpers = 0, LostUnits = 0, HomelessDays = 0; };
+
+/** Met le feu. Renvoie faux si la maison brule deja ou n'en est pas une. */
+VOXELAISIMULATIONMODULE_API bool StartFire(FSimWorld& World, FLocationId Home, bool bPeopleInside);
+VOXELAISIMULATIONMODULE_API bool IsHouseEmpty(const FSimWorld& World, FLocationId Home);
+VOXELAISIMULATIONMODULE_API const FSimBurntHouse* FindBurntHouse(const FSimWorld& World, FLocationId Home);
+/** Chaque nuit : accidents, maisons reparees, hotes disparus. */
+VOXELAISIMULATIONMODULE_API void FireVillageDay(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateFires(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeFires(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBurntHouse& H);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimInjury.h` (nouveau fichier)

Une plaie de 16 octets et ses réglages.

```diff
--- avant
+++ apres
@@ -0,0 +1,88 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimFight.h"
+#include "Sim/SimMind.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 9A, section 8 : les blessures et ce qu'elles laissent.
+//
+//  Une blessure ne sait pas QUI l'a faite : FSimInjury ne porte aucun nom. Celui qui veut le savoir doit l'apprendre.
+//  Tout est rare : les tableaux sont creux, tries par habitant, et vides dans un village paisible.
+// =====================================================================
+
+// 16 octets. Trois par personne au plus. World.Injuries, triees par Npc (a egalite : ordre d'arrivee).
+struct FSimInjury
+{
+	FNpcId Npc;
+	uint8  Part = 0;                   // EFightPart
+	uint8  Severity = 0;               // EWoundSeverity
+	uint8  Weapon = 0;                 // EFightWeapon : ce que dit la plaie
+	uint8  Care = 0;                   // seances de soin recues
+	int32  StartMinute = 0;
+	int32  EndMinute = 0;
+};
+static_assert(sizeof(FSimInjury) == 16, "FSimInjury : 16 octets");
+
+// Ce qui reste sur le corps. Bits SAUVEGARDES : ne jamais renumeroter.
+namespace BodyMark
+{
+	enum : uint32
+	{
+		Limp = 1 << 0, WeakArm = 1 << 1, LostHand = 1 << 2, LostEye = 1 << 3,
+		ScarFace = 1 << 4, ScarArm = 1 << 5, JudicialBrand = 1 << 6, Reserved = 1 << 7,
+	};
+}
+struct FSimBodyMarks { FNpcId Npc; uint32 Bits = 0; };   // World.BodyMarks, triees par Npc
+
+struct FInjuryDef { int32 Days; int32 WorkPerMille; int32 WalkPerMille; bool bBed; };
+VOXELAISIMULATIONMODULE_API const FInjuryDef& InjuryDef(EFightPart Part, EWoundSeverity Severity);
+
+// Reglages. Configuration : non sauvegardee.
+struct FInjuryRules
+{
+	int32 MaxPerNpc = 3;
+	int32 LethalGrave = 250, LethalGraveCared = 120, LethalStrong = 20;   // pour mille
+	int32 LethalBladePerMille = 2500;  // [P] reglage 3 : une plaie profonde s'infecte. Couteau et epee : 50 pour mille (forte), 625 (grave)
+	int32 MarkGrave = 200, MarkStrong = 30;
+	int32 CareSessions = 3;            // [P] trois visites de deux heures : la plaie est soignee
+	int32 LimpWalk = 850, WeakArmWork = 850, LostHandWork = 600, LostEyeWork = 900;
+};
+
+struct FInjuryStats
+{
+	int64 Fights = 0, Exchanges = 0;
+	int64 ByEnd[(int32)EFightEnd::Count] = {};
+	int64 Wounds[4] = {};              // par gravite
+	int64 KilledOnSpot = 0, DiedOfWounds = 0, Healed = 0, Marks = 0, CareGiven = 0;
+};
+
+/** Blesse. Faux : il est mort, inconnu, ou deja blesse trois fois plus gravement. */
+VOXELAISIMULATIONMODULE_API bool AddInjury(FSimWorld& World, FNpcId Npc, EFightPart Part, EWoundSeverity Severity, EFightWeapon Weapon);
+/** ESimEventType::InjuryEnd : guerison, sequelle ou mort. Perime si aucune blessure ne finit a cette minute. */
+VOXELAISIMULATIONMODULE_API void ExecuteInjuryEnd(FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API void InjuryOnDeath(FSimWorld& World, FNpcId Npc);
+
+VOXELAISIMULATIONMODULE_API int32 InjuryWorkPerMille(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API int32 InjuryWalkPerMille(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API bool  IsBedridden(const FSimWorld& World, FNpcId Npc);
+/** Ce qu'un autre voit sur lui : BodyMark. En attendant le corps voxel, le jeu n'affiche que la boiterie. */
+VOXELAISIMULATIONMODULE_API uint32 GetVisibleMarks(const FSimWorld& World, FNpcId Npc);
+
+/** Au lit s'il est alite ; sinon, veiller un blesse (la meme activite Care que pour un malade). */
+VOXELAISIMULATIONMODULE_API void AddInjuryOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
+/** Fin d'une veille, quand la maison n'a pas de malade a soigner. */
+VOXELAISIMULATIONMODULE_API bool InjuryCareEnd(FSimWorld& World, FNpcId Carer, FLocationId Where);
+
+/** Un combat entier, tout de suite. None : la porte des actes interdits a refuse, ou l'un des deux ne peut pas se battre.
+ *  ATTENTION : l'un des deux peut etre mort au retour ; aucune reference vers Population ne doit survivre a cet appel. */
+VOXELAISIMULATIONMODULE_API EFightEnd FightNow(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where, EFightIntent Intent, EFightWeapon WeaponA, EFightWeapon WeaponB, bool bSurprise, int32 MaxExchanges = MAX_int32);   // MaxExchanges : on les separe apres
+
+VOXELAISIMULATIONMODULE_API bool ValidateInjuries(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeInjuries(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatInjurySheet(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimInjury& I);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBodyMarks& M);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h` (modifié)

Ces options, à la fin.

```diff
--- avant
+++ apres
@@ -34,4 +34,5 @@
 	Mourn, Binge, Quarrel, RunAway, Collapse,   // phase 7
 	Play, Care,                                 // phase 8
+	Steal,                                      // phase 9 : seulement avec un motif (SimTheft.h)
 	Count
 };
@@ -59,4 +60,6 @@
 	Grief,       // phase 7 : le chagrin d'une mort (cimetiere)
 	Bond,        // phase 8 : des proches a la taverne, un ami dont on aide le champ
+	Avoid,       // phase 9 : quelqu'un qu'il evite y est
+	Moral,       // phase 9 : ce que sa morale et sa peur laissent passer
 	Count
 };
@@ -154,5 +157,5 @@
 	EActivityOption    Option = EActivityOption::Idle;
 	int32              Score = 0;
-	static constexpr int32 MaxTerms = 10;      // phase 7 : 5 ne suffisaient plus (champ : 5 + emotion, phobie, inertie, habitude = 9) ; un terme perdu fausserait la fiche
+	static constexpr int32 MaxTerms = 11;      // phase 7 : 5 ne suffisaient plus (champ : 5 + emotion, phobie, inertie, habitude = 9) ; un terme perdu fausserait la fiche
 	FActivityTermValue Terms[MaxTerms];
 	int32              NumTerms = 0;
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlot.h` (nouveau fichier)

Ses données et ses réglages, avec les trois essais de réglage.

```diff
--- avant
+++ apres
@@ -0,0 +1,89 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimFight.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 9A, section 9 : tuer. Un projet, pas un coup de tete.
+//
+//  Observer, choisir l'heure, preparer, attendre, agir, cacher. A chaque etape il refait la note de l'acte (WeighConflict)
+//  et ses nerfs peuvent lacher : la plupart des projets sont abandonnes. Chaque etape est un evenement PlotStep.
+//  L'acte se passe TOUJOURS en chemin : la cible marche seule, personne d'autre dans la cellule.
+//  Le corps reste ou il est tombe. Personne ne sait rien avant qu'on le trouve ; et la chronique ne dit jamais qui.
+//  Tuer ne donne pas le champ : la terre suit l'heritage.
+// =====================================================================
+
+// Valeurs SAUVEGARDEES.
+enum class EPlotStage : uint8 { Observe = 0, Prepare = 1, Wait = 2, Count };
+
+struct FSimPlot                        // World.Plots, tries par Author : un projet par personne
+{
+	FNpcId    Author, Target, Helper;
+	int32     StartDay = 0;
+	uint8     Motive = 0;              // EGrievanceCause
+	uint8     Stage = 0;               // EPlotStage
+	uint8     Hour = 0;                // l'heure ou il CROIT le trouver en chemin
+	uint8     Sightings = 0;
+	int32     Tries = 0;
+	FSimTime  Next = 0;                // l'evenement PlotStep qui vaut encore
+};
+
+struct FSimCorpse                      // World.Corpses, par ordre de mort
+{
+	FNpcId    Npc;
+	FIntPoint Cell = FIntPoint::ZeroValue;   // cellule des trajets (TripsByCell)
+	FIntPoint CellMeters = FIntPoint::ZeroValue;
+	int32     Day = 0;
+	uint8     Hidden = 0;              // 0 : visible ; 1 : cache
+};
+
+struct FSimConfession { FNpcId Npc, Victim; int32 Day = 0; };   // il l'a DIT : tout le monde peut le lire
+
+struct FPlotRules
+{
+	int32 Sightings = 3, MaxDays = 60;
+	int32 NervePerMille = 150;         // [P] chaque jour, ses nerfs lachent ; plus s'il a de l'honneur, moins s'il est courageux
+	int32 WaitStepsPerDay = 12, WaitHours = 4;   // il guette : il attend que l'autre sorte, quatre heures au plus
+	int32 HidePerMille = 500;          // [P] il prend le temps de cacher
+	int32 FoundVisible = 900, FoundHidden = 60;         // par passage
+	int32 SearchDays = 3, SearchMax = 10, SearchVisible = 800, SearchHidden = 250;   // [P] par jour de recherche
+	int32 AskFriendPerMille = 300, AskOpinion = 60;
+	int32 ConfessGuilt = 800, ConfessValue = 60, ConfessPerMille = 100;   // [P] chance par jour
+	int32 GuiltDays = 730;
+	int32 BystanderStops = 150, MaxBystanders = 8;      // [P] chacun peut les separer, a chaque combat devant temoins
+	int32 QuarrelBlowsPerMille = 100;  // [P] une dispute qui tourne mal
+	int32 TavernBlowsPerMillion = 1000;  // [P] reglage 1 : a 60, 0,24 bagarre par village et par an ; par rencontre du soir a la taverne, entre deux caracteres moyens
+	int32 KnifePerMille = 300;         // [P] une rixe ou l'un sort son couteau
+	int32 KeepSmallCrimeDays = 730;
+};
+
+struct FPlotStats
+{
+	int64 Started = 0, Abandoned = 0, NoChance = 0, Attempts = 0, Murders = 0, Survived = 0;
+	int64 Helped = 0, Dissuaded = 0, Found = 0, FoundBySearch = 0, FoundLate = 0, Confessed = 0, Brawls = 0, Separated = 0, Tavern = 0, WoundDeaths = 0;
+	int64 MurdersByMotive[16] = {};
+};
+
+VOXELAISIMULATIONMODULE_API bool StartPlot(FSimWorld& World, FNpcId Author, FNpcId Target, uint8 Motive);
+VOXELAISIMULATIONMODULE_API void ExecutePlotStep(FSimWorld& World, FNpcId Author);
+VOXELAISIMULATIONMODULE_API const FSimPlot* FindPlot(const FSimWorld& World, FNpcId Author);
+/** Une bagarre : poings, baton ou outil ; ceux qui sont la voient, et separent parfois. */
+VOXELAISIMULATIONMODULE_API EFightEnd ExecuteBrawl(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where);
+/** Un soir a la taverne : le ton monte. Vrai si l'on s'est battu. */
+VOXELAISIMULATIONMODULE_API bool TavernBlows(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where);
+/** Il va mourir de ses plaies : il a dit aux siens qui l'a frappe. A appeler AVANT KillNpc. */
+VOXELAISIMULATIONMODULE_API void DyingOfWounds(FSimWorld& World, FNpcId Npc, int32 WoundDay);
+/** Une dispute : programme une bagarre dans la minute, si le tirage le veut et si la porte le permet. */
+VOXELAISIMULATIONMODULE_API void QuarrelMayTurnToBlows(FSimWorld& World, FNpcId A, FNpcId B);
+/** Un trajet traverse cette cellule : y verra-t-il un corps ? */
+VOXELAISIMULATIONMODULE_API void CorpsesOnTrip(FSimWorld& World, FNpcId Walker, FIntPoint Cell, FSimTime When);
+VOXELAISIMULATIONMODULE_API void ExecuteCorpseFound(FSimWorld& World, FNpcId Finder, FNpcId Dead);
+VOXELAISIMULATIONMODULE_API void PlotVillageDay(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidatePlots(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribePlots(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPlot& P);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCorpse& C);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimConfession& C);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSocial.h` (modifié)

Ces raisons, à la fin.

```diff
--- avant
+++ apres
@@ -34,4 +34,7 @@
 	Inheritance   = 16,  // phase 8 : "il a eu ma part"
 	Reputation    = 17,  // phase 8 : CALCULEE sur le carnet de celui qui juge (ReputationValue, SimTalk.h) ; jamais stockee
+	Envy          = 18,  // phase 9 : "il a tout, et moi rien"
+	Slander       = 19,  // phase 9 : "on m'en a dit du mal"
+	Blows         = 20,  // phase 9 : "il m'a frappe"
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTalk.h` (modifié)

Les nouveaux types de faits.

```diff
--- avant
+++ apres
@@ -40,4 +40,11 @@
 	HelpedVillage = 18,       // inactif : aucun acte de joueur n'est encore vu par la simulation (phase 12)
 	Killed = 19,              // Object : la victime. Inactif avant la phase 9, essaye a la main
+	// Phase 9. Object : la personne visee, sauf mention contraire.
+	Stole = 20, Threatened = 21, Sabotaged = 22, Struck = 23, SetFire = 24,
+	FalseWitness = 25,        // Object : celui qu'il a accuse a tort
+	PaidJudge = 26,           // Object : le prevot paye
+	JudgedGuilty = 27,        // Object : 0
+	Outlaw = 28,              // Object : 0
+	HelpsOutlaw = 29,         // Object : le hors-la-loi
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTheft.h` (nouveau fichier)

Le butin et ce qui manque, avec leurs réglages.

```diff
--- avant
+++ apres
@@ -0,0 +1,86 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Catalog/SimCatalog.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimEconomy.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 9A, sections 5.5 et 6 : voler et saccager.
+//
+//  Voler n'existe comme option QUE s'il y a un motif : la faim, l'appat du gain ou un grief. Elle est alors comparee au
+//  glanage, a l'aumone, a l'aide et au travail, comme tout le reste.
+//  Rien ne se cree : une chose volee passe d'une maison a l'autre (SimStock::Move, PayMoney), une chose detruite est notee
+//  perdue dans le Ledger. La victime ne sait que ce qu'elle constate : FSimMissing ne porte AUCUN nom.
+// =====================================================================
+
+// Ce que le voleur garde chez lui. World.Loot, trie par Holder. Le grain mange disparait, et sa trace aussi.
+struct FSimLoot
+{
+	FNpcId      Holder;
+	FLocationId From;
+	int32       Day = 0;
+	int32       Quantity = 0;
+	FName       Good;                  // le nom : un indice change avec le catalogue
+};
+
+// Un manque que le foyer va constater au matin. World.Missing : quelques lignes, videes chaque jour.
+struct FSimMissing
+{
+	FLocationId Home;
+	int32       Day = 0;
+	int32       Quantity = 0;
+	FName       Good;                  // vide : de l'argent
+	uint8       bBroken = 0;           // saccage, pas vol
+};
+
+struct FTheftRules
+{
+	int32 MinAge = 16;
+	int32 HungryBelowDays = 3;         // moins de trois jours de vivres
+	int32 HungerTakeDays = 4;          // [P] un affame prend quelques jours de nourriture
+	int32 GreedMoney = 70, GreedHonour = 30;
+	int32 GreedPerMille = 10;          // [P] chance par jour qu'un cupide y songe : quelques fois par an. La cupidite peut dominer la faim (decision de l'utilisateur)
+	int32 HabitPerTheft = 50, HabitMax = 400;   // le frein moral s'use
+	int32 FearPerMille = 150;          // [P] la peur d'etre pris, courage moyen
+	int32 Homes = 6;                   // maisons envisagees au plus
+	int32 Minutes = 30;
+	int32 WaitDays = 3;                // [P] il ne recommence pas le lendemain
+	int32 FieldMinKg = 20, FieldMaxKg = 60;
+	int32 WakePerMille = 150;          // [P] un dormeur se reveille
+	int32 CaughtFightPerMille = 200;   // [P] surpris, il se bat
+	int32 GreedMoneyPerMille = 100;    // [P] la part de la bourse qu'il ose prendre
+	int32 LootDays = 60;               // apres, le butin est mange, vendu ou confondu avec le reste
+	int32 SuspectOpinion = -15;        // [P] il n'accuse que quelqu'un qu'il n'aime pas ; sinon, ce sont les souris
+	int32 CropMin = 50, CropMax = 200, GrainMin = 100, GrainMax = 300;   // saccage, en pour mille
+};
+
+struct FTheftStats
+{
+	int64 Tried = 0, Done = 0, Empty = 0, Surprised = 0, Fights = 0;
+	int64 ByHunger = 0, ByGreed = 0, ByGrudge = 0;      // vols reussis, par motif
+	int64 Noticed = 0, Unnoticed = 0, Blamed = 0;
+	int64 GrainKg = 0, Portions = 0, Tools = 0, Money = 0;
+	int64 CropSpoiledKg = 0, GrainSpoiledKg = 0, ToolsBroken = 0;
+};
+
+/** Le foyer remarque-t-il ? Un petit vol peut rester inconnu pour toujours. Pur. */
+VOXELAISIMULATIONMODULE_API bool TheftNoticed(int32 Taken, int32 StockBefore, int32 Discipline);
+/** Le frein moral, 0 a 1000 : honneur et foi, uses par l'habitude, divises par la faim. Pur. */
+VOXELAISIMULATIONMODULE_API int32 TheftMoral(const FTheftRules& Rules, int32 Honour, int32 Faith, int32 PastThefts, bool bHungry, bool bChildHungry);
+
+VOXELAISIMULATIONMODULE_API void AddTheftOptions(const FSimWorld& World, const FNpcRecord& Record, const FHomeFood& Food, FActivityOptions& Options);
+/** Fin de l'activite Steal. bField : dans son champ (Via valide), sinon dans la maison. Renvoie ce qu'il emporte. */
+VOXELAISIMULATIONMODULE_API int32 ExecuteStealEnd(FSimWorld& World, FNpcId Thief, FLocationId Where, bool bField);
+/** Etape 3 d'un grief : recolte, grain ou outil, selon ce qu'il y a. Faux : rien a abimer. */
+VOXELAISIMULATIONMODULE_API bool ExecuteSabotage(FSimWorld& World, FNpcId Author, FNpcId Target);
+/** Chaque nuit : les foyers constatent, les vieux butins s'effacent. */
+VOXELAISIMULATIONMODULE_API void TheftVillageDay(FSimWorld& World);
+
+VOXELAISIMULATIONMODULE_API bool ValidateTheft(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeTheft(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLoot& L);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimMissing& M);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les tableaux sauvegardés.

```diff
--- avant
+++ apres
@@ -22,4 +22,6 @@
 #include "Sim/SimFamily.h"
 #include "Sim/SimTalk.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimCrimeBook.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -36,4 +38,5 @@
 	// Une maison sans champ vit d'un metier. Pour la comparer a une ferme, on dit qu'elle « vaut » un hectare.
 	int32 LandlessHomeM2 = 10000;
+	int32 AbsentDeadDays = 365;           // phase 9 : sans corps, un absent est declare mort apres ce delai
 };
 
@@ -63,4 +66,5 @@
 	FFamilyRules       Family;
 	FTalkRules         Talk;
+	FConflictRules     Conflict;
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
@@ -95,4 +99,14 @@
 	TMap<uint32, int32> Far;
 };
+
+// Phase 9 : une mort que personne ne connait encore. Les proches CROIENT cette personne vivante. 12 octets, rares, dans l'ordre des morts.
+struct FSimHiddenDeath
+{
+	FNpcId Npc;
+	int32  Day = 0;                       // jour de la mort
+	uint8  Cause = 0;                     // EChronicleType
+	uint8  Pad[3] = {};
+};
+static_assert(sizeof(FSimHiddenDeath) == 12, "FSimHiddenDeath : 12 octets");
 
 struct FSimWorld
@@ -120,4 +134,5 @@
 	FFamilyRules         Family;
 	FTalkRules           Talk;
+	FConflictRules       Conflict;
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
@@ -184,4 +199,17 @@
 	TArray<FSimTold>             Told;              // phase 8C : ce qui a deja ete dit a qui (soixante jours)
 
+	TArray<FSimHiddenDeath>      HiddenDeaths;      // phase 9 : morts pas encore decouvertes
+	TArray<FSimGrievance>        Grievances;        // phase 9 : qui en veut a qui, tries par (Holder, Target)
+	TArray<FSimInjury>           Injuries;          // phase 9 : les plaies ouvertes, triees par PNJ
+	TArray<FSimBodyMarks>        BodyMarks;         // phase 9 : cicatrices et sequelles, triees par PNJ (gardees apres la mort)
+	uint32                       LastFightNumber = 0;   // phase 9 : pour que chaque combat ait ses propres tirages
+	TArray<FSimLoot>             Loot;              // phase 9 : ce que les voleurs gardent chez eux, trie par voleur
+	TArray<FSimMissing>          Missing;           // phase 9 : ce que les foyers constateront au matin. Sans nom
+	TArray<FSimBurntHouse>       BurntHouses;       // phase 9 : maisons inutilisables, triees par maison
+	TArray<FSimPlot>             Plots;             // phase 9 : projets de meurtre, tries par auteur
+	TArray<FSimCorpse>           Corpses;           // phase 9 : corps pas encore trouves
+	TArray<FSimConfession>       Confessions;       // phase 9 : aveux faits de soi-meme
+	FSimCrimeBook                Crimes;            // phase 9 : la verite, fermee (SimCrimeTruth.h)
+
 	// ---------- Derive : jamais sauvegarde, reconstruit ----------
 	FSimIdIndex                  IndexById;         // Id -> position dans Population
@@ -237,4 +265,9 @@
 	FFamilyStats                 FamilyStats;
 	FTalkStats                   TalkStats;
+	FConflictStats               ConflictStats;
+	FInjuryStats                 InjuryStats;
+	FTheftStats                  TheftStats;
+	FFireStats                   FireStats;
+	FPlotStats                   PlotStats;
 	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
 	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
@@ -258,6 +291,15 @@
 /** Les noces elles-memes, pour l'histoire comme pour le present : liens, chronique, maison, naissances prevues, souvenirs. */
 VOXELAISIMULATIONMODULE_API void    MarryCouple(FSimWorld& World, FNpcId A, FNpcId B, FSimRandom& Rng);
-/** Le SEUL chemin vers la mort d'un PNJ : place liberee, chronique, souvenirs des proches. Faux s'il etait deja mort. */
-VOXELAISIMULATIONMODULE_API bool    KillNpc(FSimWorld& World, FNpcId Id, EChronicleType Cause = EChronicleType::Death);
+/** Le SEUL chemin vers la mort d'un PNJ : place liberee, chronique, souvenirs des proches. Faux s'il etait deja mort.
+ *  bKnown = false : personne n'est prevenu, jusqu'a RevealDeath. */
+VOXELAISIMULATIONMODULE_API bool    KillNpc(FSimWorld& World, FNpcId Id, EChronicleType Cause = EChronicleType::Death, bool bKnown = true);
+/** La mort est decouverte : souvenirs, chagrin, faits, veuvage, heritage. Une seule fois. Finder (peut etre invalide) l'a vu lui-meme. */
+VOXELAISIMULATIONMODULE_API bool    RevealDeath(FSimWorld& World, FNpcId Id, FNpcId Finder = FNpcId());
+/** Chaque nuit : un absent depuis plus d'un an est declare mort. */
+VOXELAISIMULATIONMODULE_API void    RevealLongAbsences(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool    IsDeathHidden(const FSimWorld& World, FNpcId Id);
+/** Ce que les AUTRES croient. Pour ce qui se passe vraiment, lire State.bAlive. */
+inline bool IsBelievedAlive(const FSimWorld& World, const FNpcRecord& R) { return R.State.bAlive || (World.HiddenDeaths.Num() > 0 && IsDeathHidden(World, R.Identity.Id)); }
+inline bool IsBelievedNpc(const FSimWorld& World, const FNpcRecord& R) { return R.Identity.Kind == ENpcKind::Npc && IsBelievedAlive(World, R); }
 VOXELAISIMULATIONMODULE_API bool    SerializeSimWorld(FArchive& Ar, FSimWorld& World);
 VOXELAISIMULATIONMODULE_API FString FormatChronicle(const FSimWorld& World, int32 MaxLines);
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-noconflict`, et les comptes de crimes en fin de banc.

```diff
--- avant
+++ apres
@@ -112,4 +112,5 @@
 	if (!Config.Bond.bEnabled) { Config.Health.bEnabled = Config.Family.bEnabled = false; }   // -nobond : toute la phase 8 coupee
 	Config.Talk.bEnabled = !FParse::Param(*Params, TEXT("notalk"));                // -notalk : la phase 8C coupee (doit refaire la 8B)
+	Config.Conflict.bEnabled = !FParse::Param(*Params, TEXT("noconflict"));        // -noconflict : la phase 9A coupee (doit refaire la 8D)
 	Config.Talk.bAffairs = !FParse::Param(*Params, TEXT("noaffair"));
 	Config.Talk.bLies = !FParse::Param(*Params, TEXT("nolie"));
@@ -236,4 +237,9 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFamily(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeTalk(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeConflicts(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeInjuries(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeTheft(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFires(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribePlots(World));
 		if (Config.Talk.bRecordTalks) { UE_LOG(LogSimBench, Display, TEXT("%s"), *ListRumours(World, 30)); }
 		int32 Counts[(int32)EChronicleType::Count] = {};                              // depuis le present : naissances, morts, mariages, morts de faim
```
