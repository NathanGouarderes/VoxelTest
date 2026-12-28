# Cours — phase 8C : savoir, parler, mentir

## 1. Le modèle mental, avec un exemple suivi

Une nuit, Denise voit quelqu'un près d'un trou.

1. **Voir.** `WitnessFact` écrit dans **son carnet** : « Eudes a creusé un trou », certitude 600, relais 0. Dans le noir, une
   fois sur dix, elle croit reconnaître un parent de la personne.
2. **En avoir envie.** Le lendemain elle croise Fulbert. `TlkGather` note chaque fait :
   `Envie = Importance x Fraîcheur x Intérêt pour l'auditeur`. Sous 250, elle n'en parle pas.
3. **Oser.** `TlkMaySay` compare sa confiance en Fulbert à la gravité du fait. Un secret demande un ami proche. Et l'on ne dit
   rien de quelqu'un à sa propre maison.
4. **Déformer.** À chaque relais, 12 % de chances qu'**un** détail change : la date, le lieu ou, plus rarement, la personne.
   L'acte, jamais.
5. **Croire.** Fulbert retient : `certitude dite x confiance x 950 ‰`. Pour un fait vu, dit par un ami à 60 :
   confiance 500 + 4 x 60 = 740, donc 1000 x 0,74 x 0,95 = 703, rangé 704 (le carnet compte par pas de 32).
6. **Juger.** L'opinion de Fulbert sur Eudes baisse. Ce chiffre n'est écrit nulle part : `ReputationValue` le recalcule à
   partir du carnet. Deux voisins peuvent donc juger Eudes à l'opposé, et la fiche dit pourquoi.

**Rien ne dit à personne qu'un fait est faux.** La vérité n'est pas dans le carnet. Seule la fiche de débogage la montre.

## 2. Un fait tient en 16 octets

`Trust` range la certitude (5 bits, 32 niveaux) et les relais (3 bits) dans un seul octet. `DayFromBirth` compte les jours
depuis **ma** naissance : 65 535 jours font 179 ans, assez pour une vie, dans deux octets au lieu de quatre.
Carnet plein : 24 x 16 = 384 octets par habitant.

## 3. L'écho : pourquoi une rumeur ne devient pas une certitude

Si Gilles et Hugues se répètent la même chose chaque soir, leur certitude ne doit pas monter. Cette ligne l'empêche :

```cpp
if (Said.Source == To || Mine.Source == From || Relays > Mine.Relays() || TlkSeen(Mine, To) || HeardNow() < T.ForgetUnder)
```

Dans l'ordre : c'est ma propre parole qui revient ; c'est la même bouche ; c'est une version plus lointaine que la mienne ; je
l'ai vu moi-même ; c'est trop faible. Sinon, c'est une **vraie** deuxième source : 704 devient 896, borné à 900. Seul celui qui a
vu atteint 1000.

## 4. Mentir, et se faire prendre

Celui qui parle de sa propre faute choisit : l'avouer, se taire ou mentir (embellir, accuser un ennemi, nier). Il ne lit
**pas** le carnet de l'autre : il estime ce que l'autre risque de savoir.

Deux versions qui se contredisent : si je l'ai vu, ou si j'en suis sûr à plus de 700, l'autre est un menteur à mes yeux et ma
confiance en lui perd 300. Une personne sincère mais trompée peut donc passer pour menteuse. C'est voulu.

## 5. Le secret

Une liaison n'est connue que des deux amants et des témoins de leurs rencontres. Aucune décision ne lit `World.Courtships`
pour savoir ce que quelqu'un « sait » : tout passe par le carnet. `Talk.SecretHolds` compare deux mondes identiques, l'un où un
ami loyal sait, l'autre où il ne sait pas : les choix du conjoint sont les mêmes jusqu'à la première conversation qui diffère.

Tout ce qui concerne le couple ne concerne que des adultes de 18 ans et plus (`check` au moment de créer la ligne), et rien
d'explicite n'est décrit ni affiché.

## 6. Régler les liaisons : l'histoire d'un seuil impossible

Le document demandait : opinion du conjoint sous 10, opinion mutuelle des amants à 50 ou plus, et 1 à 3 % des couples par an.
Mesure : **zéro liaison en 180 années de village**. J'ai alors compté où s'arrêtaient les gens, étape par étape :

- `GetOpinion` contient une ligne « c'est mon conjoint » de +40. L'opinion la plus basse mesurée entre époux est 25 : « sous 10 »
  n'arrive jamais. On lit donc l'affection **sans** cette ligne ;
- hors famille, l'estime mutuelle ne dépassait pas 47 dans les premiers bancs : « 50 » était vide.

Réglages retenus : affection sous 20, estime à 40, freins à 0. Résultat : 6 à 13 couples sur mille par an, un peu sous la cible.
**La leçon : avant de tourner un bouton, compter à quelle étape tout s'arrête.** L'entonnoir (`Tentations` dans le banc) est resté dans le code.

## 7. Le temps de calcul : de +28 % à +16,6 %

La première version coûtait +28 %, pour une limite de +15 % sur les trois parties. Un échantillonneur temporaire (un fil qui
note mille fois par seconde où en est le calcul) a montré les vrais coupables :

| Coupable | Remède, sans changer un seul résultat |
|---|---|
| ranger une nouvelle relisait les ancêtres de 24 personnes | la parenté *double* la note : inutile de la chercher si la note simple dépasse déjà la plus faible |
| `FindNpc` cherchait dans une table hachée | les numéros d'une ville tiennent dans une petite plage : une table directe |
| chaque opinion relisait un carnet et une liste de services | un filtre de 64 bits par habitant : un bit en trop coûte une lecture, un bit manquant serait une erreur |
| classer ses proches à chaque rencontre | inutile si la valeur n'a pas bougé |
| une division par émotion et par option, presque toujours sur un zéro | ne calculer que les émotions présentes |

**La limite n'est pas tenue de façon sûre** : trois séries de cinq paires donnent +14,0, +15,2 et +16,6 % (le journal les détaille).

Chaque remède a été vérifié de la même façon : les fichiers du banc doivent rester **identiques octet pour octet**.

## 8. Ce qui a échoué, et la correction

**Une partie rechargée ne suivait plus le même cours.** `Couple.SaveLoad` échouait 15 jours après un chargement, alors que tout
semblait sauvegardé. La liste des occupants d'un lieu garde des gens déjà partis, nettoyés seulement à la lecture. En cherchant
qui voit les amants, je vérifiais le lieu mais pas le type d'activité : quelqu'un resté sur place à faire autre chose était
témoin dans la partie continue, pas dans la partie rechargée. Le défaut dormait tant qu'il n'y avait aucune liaison à voir.
Correction : `IsSharingPlace`, la même règle que partout ailleurs, au lieu d'un filtre refait à la main.

| Autre problème | Cause | Correction |
|---|---|---|
| L'ami qui voulait prévenir ne disait rien (4 cas sur 6) | la nouvelle vieillissait avant l'occasion | ce que fait **son** conjoint reste une nouvelle pour lui (`SpouseFresh`) |
| Quatre versions du même trou dans un carnet | la tolérance de lieu (200 m) était plus petite que deux déformations | 400 m |

**Une rancune n'atteignait presque jamais le petit-enfant.** `Family.ThreeGenerations` passait, puis a échoué après la correction
ci-dessus, qui déplace le cours des villages. J'aurais pu prendre une autre graine. J'ai plutôt mesuré 18 villages de soixante
ans : un seul cas. Le premier succès était donc de la chance. La cause est encore un seuil impossible : un vieux grief avait une
fraîcheur de 200, soit une envie de `800 x 0,2 x 1,3 = 208` pour un seuil de 250. Un parent *moyen* se taisait toujours. À 250
(260), il parle tout juste, et un parent doux se tait encore. Résultat : 6 villages sur 18. Le test juge maintenant neuf villages,
aux graines choisies avant la mesure.

**La leçon : un test qui passe sur un seul village ne dit pas si l'évènement est fréquent ou si l'on a eu de la chance.**

## 9. Ce qui n'y est pas

- **Qui a creusé ?** L'évènement du terrain (`FVoxelBrushOp`) ne dit pas l'auteur, et je n'ai pas touché au cœur voxel. Les
  témoins accusent le joueur **visible** le plus proche du trou, à 60 m au plus : peut-être le mauvais.
- Aucun fait ne porte de quantité, donc aucune déformation de quantité.
- « A aidé le village » existe mais n'est jamais créé : la simulation ne voit encore aucun acte de joueur de ce genre (phase 12).
- « A tué » n'existe que dans un test, jusqu'à la phase 9.
- Le texte des paroles : c'est la 8D.

## 10. Vérifier soi-même

- `VoxelAI.Rumour` : les nouvelles les plus connues. `VoxelAI.Rumour <type> <sujet> <objet>` : l'arbre, porteur par porteur.
- `VoxelAI.Tell <a> <b>` : force une conversation. `VoxelAI.NpcSheet <id>` : le carnet, avec la vérité à côté.
- Banc : `-notalk`, `-noaffair`, `-nolie`, `-talklog`.
- Tests : `VoxelSim.Talk`.

## 11. Pour creuser

- Propagation des rumeurs : https://en.wikipedia.org/wiki/Rumor_spread_in_social_network
- Filtre de Bloom (l'idée des 64 bits) : https://en.wikipedia.org/wiki/Bloom_filter

## 12. Les fichiers, avec leur diff

Diff entre le commit de la 8B et celui de la 8C.

### `Source/VoxelAIModule/Private/NpcLandSubsystem.cpp` (modifié)

Les commandes, et l'accusation du joueur visible le plus proche d'un trou.

```diff
--- avant
+++ apres
@@ -9,8 +9,11 @@
 #include "Sim/SimNpcSheet.h"
 #include "Sim/SimEmotion.h"
+#include "Sim/SimPlayers.h"
+#include "Sim/SimTalk.h"
 #include "EngineUtils.h"
 #include "Engine/World.h"
 #include "GameFramework/Pawn.h"
 #include "GameFramework/PlayerController.h"
+#include "GameFramework/PlayerState.h"
 #include "HAL/IConsoleManager.h"
 #include "Tasks/Task.h"
@@ -308,4 +311,5 @@
 	FSimWorldConfig Config;
 	Config.DailyLife.bUseUtility = true;
+	Config.Talk.bRecordTalks = true;                         // les 20 000 dernieres paroles, pour VoxelAI.Rumour (borne, jamais sauvegarde)
 	Config.Town.OriginMeters = FIntVector(NpcLandToMeters(Site->CenterVox.X, VoxCm), NpcLandToMeters(Site->CenterVox.Y, VoxCm), NpcLandToMeters(Site->GroundZ, VoxCm));
 	Config.Town.HousePositionsMeters = Houses;
@@ -451,4 +455,35 @@
 		}
 	}
+	if (Op.MaterialId == 0) { AccuseDigger(FIntPoint((int32)((int64)Op.CenterVoxel.X * VoxCm / 100), (int32)((int64)Op.CenterVoxel.Y * VoxCm / 100))); }
+}
+
+// Phase 8C. L'evenement du terrain ne dit pas QUI a creuse : chaque habitant accuse le joueur qu'il voit le plus pres du
+// trou. Il peut se tromper. Creuser longtemps au meme endroit ne pose la question qu'une fois par minute de jeu.
+void UNpcLandSubsystem::AccuseDigger(FIntPoint HoleMeters)
+{
+	const int64 Minute = Village->Now / 60;
+	const FIntPoint Away = HoleMeters - LastHoleMeters;
+	if (!TalkOn(*Village) || (Minute == LastHoleMinute && FMath::Max(FMath::Abs(Away.X), FMath::Abs(Away.Y)) < 20)) { return; }
+	LastHoleMinute = Minute;
+	LastHoleMeters = HoleMeters;
+	TArray<FSimSeenPlayer> Players;
+	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
+	{
+		const APlayerController* PC = It->Get();
+		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+		const APlayerState* PS = PC ? PC->PlayerState.Get() : nullptr;
+		if (!Pawn || !PS) { continue; }
+		const FVector P = Pawn->GetActorLocation() / 100.0;
+		const FIntPoint Meters(FMath::FloorToInt(P.X), FMath::FloorToInt(P.Y));
+		const FIntPoint D = Meters - HoleMeters;
+		if (FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y)) > Village->Talk.HolePlayerMeters) { continue; }
+		// Le meme joueur garde le meme dossier : un UUID tire de son identifiant, qui n'est ecrit nulle part.
+		const FUniqueNetIdRepl& Net = PS->GetUniqueId();
+		const FString Key = Net.IsValid() ? Net->ToString() : FString::Printf(TEXT("local-%d"), PS->GetPlayerId());
+		const FNpcId Id = RegisterPlayerCharacter(*Village, FGuid::NewDeterministicGuid(Key), ENpcSex::Male);
+		if (Id.IsValid()) { Players.Add({ Id, Meters }); }
+	}
+	const int32 Accusers = Players.Num() > 0 ? TalkOnHole(*Village, HoleMeters, Players) : 0;
+	if (Accusers > 0) { UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | trou en (%d m, %d m) : %d habitants ont vu un joueur"), HoleMeters.X, HoleMeters.Y, Accusers); }
 }
 
@@ -631,4 +666,50 @@
 			const FNpcId Id((uint32)FCString::Strtoui64(*Args[0], nullptr, 10));
 			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatCoupleSheet(Village, Id));
+		});
+	}
+
+	void NpcLandRumourCommand(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
+		{
+			const FSimWorld& Village = *Land.GetVillage();
+			if (Args.Num() < 2) { UE_LOG(LogVoxelAI, Display, TEXT("%s\n%s"), *DescribeTalk(Village), *ListRumours(Village, 20)); return; }
+			const EFactType Type = (EFactType)FMath::Clamp(FCString::Atoi(*Args[0]), 0, (int32)EFactType::Count - 1);
+			const FNpcId Subject((uint32)FCString::Strtoui64(*Args[1], nullptr, 10));
+			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatRumour(Village, Type, Subject, Args.Num() > 2 ? (uint32)FCString::Strtoui64(*Args[2], nullptr, 10) : 0));
+		});
+	}
+
+	void NpcLandTellCommand(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
+		{
+			FSimWorld& Village = *Land.GetVillage();
+			if (Args.Num() < 2) { UE_LOG(LogVoxelAI, Display, TEXT("Usage : VoxelAI.Tell <id> <id>")); return; }
+			const FNpcId A((uint32)FCString::Strtoui64(*Args[0], nullptr, 10)), B((uint32)FCString::Strtoui64(*Args[1], nullptr, 10));
+			const int32 Said = Converse(Village, A, B, Village.Talk.MaxItems);
+			UE_LOG(LogVoxelAI, Display, TEXT("%u et %u : %d nouvelles echangees\n%u\n%s\n%u\n%s"), A.Value, B.Value, Said, A.Value, *FormatTalkSheet(Village, A), B.Value, *FormatTalkSheet(Village, B));
+			Land.NoteVillageChanged();
+		});
+	}
+
+	void NpcLandInfectCommand(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
+		{
+			FSimWorld& Village = *Land.GetVillage();
+			if (Args.Num() < 2)
+			{
+				FString Names;
+				for (int32 i = 0; i < Village.Health.Diseases.Num(); ++i) { Names += FString::Printf(TEXT(" %d=%s"), i, Village.Health.Diseases[i].Name); }
+				UE_LOG(LogVoxelAI, Display, TEXT("Usage : VoxelAI.Infect <id> <maladie> ;%s\n%s"), *Names, *DescribeHealth(Village));
+				return;
+			}
+			const FNpcId Id((uint32)FCString::Strtoui64(*Args[0], nullptr, 10));
+			const int32 Disease = FCString::Atoi(*Args[1]);
+			const FNpcRecord* R = Village.FindNpc(Id);
+			const bool bCaught = R && IsSimulatedNpc(*R) && Village.Health.Diseases.IsValidIndex(Disease) && CatchDisease(Village, Id, Disease);
+			UE_LOG(LogVoxelAI, Display, TEXT("%u : %s"), Id.Value, bCaught ? *FormatHealthSheet(Village, Id) : TEXT("rien (inconnu, immunise, ou deja plus gravement malade)"));
+			Land.NoteVillageChanged();
 		});
 	}
@@ -671,4 +752,13 @@
 		TEXT("Phase 8 : couple, frequentation, refus et services d'un habitant (serveur). Usage : VoxelAI.Family [id] ; sans id : tout le village."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandFamilyCommand));
+	FAutoConsoleCommandWithWorldAndArgs GNpcRumourCommand(TEXT("VoxelAI.Rumour"),
+		TEXT("Phase 8 : ce qui se raconte (serveur). Usage : VoxelAI.Rumour [type sujet objet] ; sans argument : les nouvelles les plus connues."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandRumourCommand));
+	FAutoConsoleCommandWithWorldAndArgs GNpcTellCommand(TEXT("VoxelAI.Tell"),
+		TEXT("Phase 8 : fait parler deux habitants tout de suite et montre leurs carnets (serveur). Usage : VoxelAI.Tell <id> <id>"),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandTellCommand));
+	FAutoConsoleCommandWithWorldAndArgs GNpcInfectCommand(TEXT("VoxelAI.Infect"),
+		TEXT("Phase 8 : rend un habitant malade (serveur). Usage : VoxelAI.Infect <id> <maladie> ; sans argument : la liste des maladies."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandInfectCommand));
 	FAutoConsoleCommandWithWorldAndArgs GNpcVillageCommand(TEXT("VoxelAI.Village"),
 		TEXT("Resume du village simule : habitants, terres, temps de calcul (serveur)."),
```

### `Source/VoxelAIModule/Public/NpcLandSubsystem.h` (modifié)

La fonction, et de quoi ne poser la question qu'une fois par minute de jeu.

```diff
--- avant
+++ apres
@@ -21,4 +21,5 @@
  *   VoxelAI.Fields [n]        les parcelles, de la meilleure a la pire
  *   VoxelAI.Village           resume et temps de calcul
+ *   VoxelAI.Rumour, .Tell, .Infect, .Bonds, .Family   phase 8 : rumeurs, conversations, maladies, liens, couples
  *
  * Deroulement : le plan des villes et l'horloge sont prets -> un thread calcule la grille de terres et cree la population
@@ -101,3 +102,7 @@
 	void HandleBrushOp(const FVoxelBrushOp& Op);
 	int32 ApplyOp(const FVoxelBrushOp& Op);
+	// Phase 8C : qui a creuse ce trou ? Les habitants accusent le joueur qu'ils voient.
+	void AccuseDigger(FIntPoint HoleMeters);
+	int64 LastHoleMinute = -1;
+	FIntPoint LastHoleMeters = FIntPoint::ZeroValue;
 };
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp` (modifié)

Une rencontre fait parler. Le reste est du temps de calcul gagné, sans changer un résultat. `IsSharingPlace` corrige le bug de sauvegarde (section 8).

```diff
--- avant
+++ apres
@@ -256,4 +256,5 @@
 		const FBondRules& R = World.Bond;
 		const FNpcActivity& A = Me.State.Activity;
+		if (A.Arrive <= A.Start || A.From == A.Location) { return; }   // il reste sur place : le cas de loin le plus courant
 		TArray<FBondStep, TInlineAllocator<8>> Steps;
 		BondTripSteps(World, A, Steps);
@@ -402,5 +403,5 @@
 	{
 		FOpinionModifier& M = World.Opinions[Existing];
-		const int32 New = FMath::Clamp(RoundedOpinionValue(M, Now) + Delta, -Cap, Cap);
+		const int32 New = FMath::Clamp(RoundedOpinionValue(M, Now) + Delta, -Cap, Cap), Old = M.BaseValue;
 		M.BaseValue = (int16)New;
 		M.Start = Now;
@@ -410,5 +411,5 @@
 			World.LinksOfIndex[HolderIndex].RemoveAll([Existing](const FSimLinkRef& L) { return L.Opinion == Existing; });   // stable
 		}
-		if (bLink) { BondRefreshClose(World, HolderIndex); }
+		if (bLink && (New != Old || New == 0)) { BondRefreshClose(World, HolderIndex); }   // le classement ne lit que BaseValue
 		return;
 	}
@@ -511,4 +512,6 @@
 //  Branchements
 // =====================================================================
+bool IsSharingPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now) { return BondIsThere(R, Location, Now); }
+
 void RebuildBondLinks(FSimWorld& World)
 {
@@ -638,5 +641,5 @@
 		// Seulement une indication : la lecture verifie l'activite (une interruption ne passe pas par ici).
 		const bool bRelax = A.Type == ENpcActivity::Relax && A.Location == World.RelaxLocation;
-		World.RelaxUntil[MyIndex] = bRelax ? A.End : 0;
+		if (bRelax || World.RelaxUntil[MyIndex] != 0) { World.RelaxUntil[MyIndex] = bRelax ? A.End : 0; }
 		if (bRelax) { World.RelaxMaxEnd = FMath::Max(World.RelaxMaxEnd, A.End); }
 	}
@@ -705,4 +708,5 @@
 		BondMeet(World, Event.Primary, Event.Secondary, World.Bond.GainCrossing);
 		HealthOnEncounter(World, Event.Primary, Event.Secondary);
+		TalkOnEncounter(World, Event.Primary, Event.Secondary, FLocationId());   // en chemin : une nouvelle au plus
 		++World.EncountersMet;
 		++World.CrossingsMet;
@@ -716,4 +720,5 @@
 	BondMeet(World, Event.Primary, Event.Secondary, Gain);
 	HealthOnEncounter(World, Event.Primary, Event.Secondary);
+	TalkOnEncounter(World, Event.Primary, Event.Secondary, Where);
 	++World.EncountersMet;
 }
@@ -749,4 +754,5 @@
 		const FNpcId Theirs = Adults[N][(int32)Rng.RangeInt(0, Adults[N].Num() - 1)];
 		BondMeet(World, Mine, Theirs, World.Bond.GainNeighbour);
+		Converse(World, Mine, Theirs, World.Talk.MaxItems);
 		++World.NeighbourGreetings;
 	}
@@ -761,4 +767,5 @@
 		while (Pair >= N - 1 - First) { Pair -= N - 1 - First; ++First; }
 		BondMeet(World, Adults[h][First], Adults[h][First + 1 + Pair], World.Bond.GainMeal);
+		Converse(World, Adults[h][First], Adults[h][First + 1 + Pair], World.Talk.MaxItems, Adults[h]);   // toute la table entend
 		++World.FamilyMeals;
 	}
@@ -817,5 +824,5 @@
 	}
 	const FBondRules& R = World.Bond;
-	return FMath::Clamp(1000 + R.HelpPerOpinion * Best, R.HelpMin, R.HelpMax);
+	return FMath::Clamp((1000 + R.HelpPerOpinion * Best) * ContemptPerMille(World, Me, OwnerHome) / 1000, R.HelpMin, R.HelpMax);
 }
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCouple.cpp` (modifié)

Les liaisons, et les faits que créent un mariage, un refus ou un départ.

```diff
--- avant
+++ apres
@@ -198,4 +198,6 @@
 			{
 				MergeOpinion(World, Deciders[i], Pair[i], EOpinionReason::Defiance, Rules.DefianceValue, FMath::Abs(Rules.DefianceValue), (FSimTime)Rules.DefianceYears * SimTime::Year);
+				const FLocationId Homes[2] = { Old[i], World.FindNpc(Pair[i])->State.Home };
+				for (const FLocationId& H : Homes) { WitnessHome(World, H, EFactType::DefiedFamily, Pair[i], Deciders[i].Value); }
 			}
 		}
@@ -205,4 +207,6 @@
 			MergeOpinion(World, Heads[0], Heads[1], EOpinionReason::FamilyAlliance, Rules.AllianceValue, Rules.AllianceValue, Long);
 			MergeOpinion(World, Heads[1], Heads[0], EOpinionReason::FamilyAlliance, Rules.AllianceValue, Rules.AllianceValue, Long);
+			Forgive(World, Heads[0], Heads[1], World.Talk.ForgiveAlliance);   // phase 8C : les noces effacent une part des vieilles rancunes
+			Forgive(World, Heads[1], Heads[0], World.Talk.ForgiveAlliance);
 		}
 		++World.CoupleStats.Married;
@@ -280,6 +284,91 @@
 	}
 
+	// ---------- Liaisons (phase 8C) : rares, par choix, et secretes ----------
+	void CplReviewAffair(FSimWorld& World, int32 Index)
+	{
+		const FSimCourtship C = World.Courtships[Index];
+		const FNpcRecord* A = World.FindNpc(C.A);
+		const FNpcRecord* B = World.FindNpc(C.B);
+		const bool bGone = !A || !B || !IsSimulatedNpc(*A) || !IsSimulatedNpc(*B);
+		if (!bGone && !CplHasLivingSpouse(World, *A) && !CplHasLivingSpouse(World, *B))
+		{
+			World.Courtships[Index].Kind = (uint8)ECourtshipKind::Courting;   // libres tous les deux : ils se frequentent au grand jour
+			World.Courtships[Index].StartDay = CplToday(World);
+			return;
+		}
+		const int32 End = World.Talk.AffairEndOpinion;
+		if (bGone || GetOpinion(World, C.A, C.B, World.Now) < End || GetOpinion(World, C.B, C.A, World.Now) < End)
+		{
+			++World.TalkStats.AffairsEnded;
+			CplEnd(World, Index, bGone ? 0 : World.Couple.LoveLostGrief, bGone ? 0 : World.Couple.LoveLostGrief);
+		}
+	}
+
+	// Ce qu'il pense de son conjoint SANS la ligne « c'est mon conjoint » : le lien du mariage n'est pas de l'affection.
+	// Avec cette ligne, l'opinion la plus basse entre epoux est de 25 en vingt ans : le seuil de 10 n'arriverait jamais.
+	int32 CplAffection(const FSimWorld& World, const FNpcRecord& R)
+	{
+		return GetOpinionExcept(World, R.Identity.Id, R.State.Spouse, World.Now, EOpinionReason::Spouse);
+	}
+
+	// Ce qui retient : loyaute, honneur, famille, foi, affection pour le conjoint, risque d'etre vu.
+	int32 CplAffairScore(const FSimWorld& World, const FNpcRecord& R, FNpcId Lover)
+	{
+		const int32 Spouse = R.State.Spouse.IsValid() && CplHasLivingSpouse(World, R) ? CplAffection(World, R) : 0;
+		const FSimLocation* Home = FindLocation(World, R.State.Home);
+		return 10 * (GetOpinion(World, R.Identity.Id, Lover, World.Now) - Spouse) - 3 * PersonalityAt(World, R, EPersonalityAxis::Loyalty)
+			- 3 * (ValueAt(World, R, ESimValue::Honour) - 50) - 3 * (ValueAt(World, R, ESimValue::Family) - 50) - 3 * (ValueAt(World, R, ESimValue::Faith) - 50)
+			- 20 * (Home ? Home->Mouths : 0);
+	}
+
+	void CplSeekAffairs(FSimWorld& World)
+	{
+		const FTalkRules& T = World.Talk;
+		if (!TalkOn(World) || !T.bAffairs) { return; }
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			if (!IsSimulatedNpc(R) || !CplHasLivingSpouse(World, R)) { continue; }
+			World.TalkStats.CoupleMonths += R.Identity.Id.Value < R.State.Spouse.Value ? 1 : 0;
+			const FNpcId Me = R.Identity.Id;
+			if (R.GetAgeYears(World.Now) < 18 || !World.LinksOfIndex.IsValidIndex(i) || CplAffection(World, R) >= T.AffairSpouseOpinion || FindCourtship(World, Me)) { continue; }
+			++World.TalkStats.Temptation[0];
+			bool bDrawn = false, bEsteem = false;
+			FNpcId Best;
+			int32 BestScore = T.AffairScore - 1;
+			for (const FSimLinkRef& L : World.LinksOfIndex[i])       // seulement ceux qu'il frequente
+			{
+				if (!World.Population.IsValidIndex(L.Target)) { continue; }
+				const FNpcRecord& O = World.Population[L.Target];
+				const FNpcId Id = O.Identity.Id;
+				if (!IsSimulatedNpc(O) || Id == R.State.Spouse || O.GetAgeYears(World.Now) < 18 || O.State.Home == R.State.Home || !AreAttracted(World, R, O) || AreNearKin(World, R, O) || FindCourtship(World, Id)) { continue; }
+				bDrawn = true;
+				const int32 Mutual = FMath::Min(GetOpinion(World, Me, Id, World.Now), GetOpinion(World, Id, Me, World.Now));
+				World.TalkStats.TemptationBest = FMath::Max(World.TalkStats.TemptationBest, Mutual);
+				if (Mutual < T.AffairOpinion) { continue; }
+				bEsteem = true;
+				const int32 Mine = CplAffairScore(World, R, Id), Theirs = CplAffairScore(World, O, Me);
+				if (Theirs >= T.AffairScore && (Mine > BestScore || (Mine == BestScore && Best.IsValid() && Id.Value < Best.Value))) { Best = Id; BestScore = Mine; }
+			}
+			World.TalkStats.Temptation[1] += bDrawn ? 1 : 0;
+			World.TalkStats.Temptation[2] += bEsteem ? 1 : 0;
+			World.TalkStats.Temptation[3] += Best.IsValid() ? 1 : 0;
+			if (!Best.IsValid()) { continue; }
+			check(World.FindNpc(Best)->GetAgeYears(World.Now) >= 18);   // regle absolue
+			FSimCourtship C;
+			C.A = Me;
+			C.B = Best;
+			C.StartDay = CplToday(World);
+			C.Kind = (uint8)ECourtshipKind::Affair;
+			World.Courtships.Insert(C, Algo::LowerBoundBy(World.Courtships, Me.Value, [](const FSimCourtship& X) { return X.A.Value; }));
+			++World.TalkStats.Affairs;
+			WitnessFact(World, Me, EFactType::Affair, Me, Best.Value);   // eux deux le savent, et personne d'autre
+			WitnessFact(World, Best, EFactType::Affair, Me, Best.Value);
+		}
+	}
+
 	void CplReviewCourtship(FSimWorld& World, int32 Index, int64 Median)
 	{
+		if (World.Courtships[Index].Kind == (uint8)ECourtshipKind::Affair) { CplReviewAffair(World, Index); return; }
 		const FCoupleRules& Rules = World.Couple;
 		const FSimCourtship C = World.Courtships[Index];
@@ -311,4 +400,6 @@
 			World.Courtships[Index].Kind = (uint8)ECourtshipKind::Unrecognised;   // un couple, sans mariage
 			++World.CoupleStats.Unrecognised;
+			WitnessFact(World, C.A, EFactType::UnrecognisedCouple, C.A, C.B.Value);
+			WitnessFact(World, C.B, EFactType::UnrecognisedCouple, C.A, C.B.Value);
 			return;
 		}
@@ -453,4 +544,6 @@
 	return IsDrawnToSameSex(World.Couple, World.WorldSeed, A) == bSame && IsDrawnToSameSex(World.Couple, World.WorldSeed, B) == bSame;
 }
+
+void NearAncestors(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<7>>& Out) { CplAncestors(World, R, Out); }
 
 bool AreNearKin(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
@@ -564,5 +657,5 @@
 	if (!CoupleOn(World) || World.Courtships.Num() == 0) { return FLocationId(); }
 	const FSimCourtship* C = FindCourtship(World, R.Identity.Id);
-	if (!C) { return FLocationId(); }
+	if (!C || C->Kind == (uint8)ECourtshipKind::Affair) { return FLocationId(); }   // une liaison ne se montre pas a la porte
 	const bool bFirst = C->A == R.Identity.Id;
 	const int32 Every = FMath::Max(2, World.Couple.VisitEveryDays);
@@ -630,6 +723,6 @@
 		const FNpcRecord* S = World.FindNpc(B);
 		if (!S || !IsSimulatedNpc(*S) || S->State.Home != R.State.Home) { continue; }
-		const bool bA = EmotionLevel(World, R, EEmotion::Anger) > Rules.QuarrelAnger && GetOpinion(World, A, B, World.Now) < 0;
-		const bool bB = EmotionLevel(World, *S, EEmotion::Anger) > Rules.QuarrelAnger && GetOpinion(World, B, A, World.Now) < 0;
+		const bool bA = (EmotionLevel(World, R, EEmotion::Anger) > Rules.QuarrelAnger && GetOpinion(World, A, B, World.Now) < 0) || EmotionLevel(World, R, EEmotion::Jealousy) > Rules.QuarrelAnger;
+		const bool bB = (EmotionLevel(World, *S, EEmotion::Anger) > Rules.QuarrelAnger && GetOpinion(World, B, A, World.Now) < 0) || EmotionLevel(World, *S, EEmotion::Jealousy) > Rules.QuarrelAnger;
 		if (!bA && !bB) { continue; }
 		const FSimTime Long = (FSimTime)World.Emotion.QuarrelOpinionDays * SimTime::Day;
@@ -651,4 +744,5 @@
 		if (At != INDEX_NONE) { CplReviewCourtship(World, At, Median); }
 	}
+	CplSeekAffairs(World);
 	CplReviewStrains(World);
 	const int32 Oldest = CplToday(World) - 10 * SimCalendar::DaysPerYear;
@@ -776,5 +870,5 @@
 	}
 	// Comment les epoux s'entendent : sans cela, on ne sait pas si l'absence de separations est normale.
-	TArray<int32> Between;
+	TArray<int32> Between, Affection;
 	int32 Below = 0, Angry = 0;
 	for (const FNpcRecord& R : World.Population)
@@ -782,9 +876,13 @@
 		if (!IsSimulatedNpc(R) || !CplHasLivingSpouse(World, R)) { continue; }
 		Between.Add(GetOpinion(World, R.Identity.Id, R.State.Spouse, World.Now));
+		Affection.Add(CplAffection(World, R));
 		Below += Between.Last() < 0 ? 1 : 0;
 		Angry += EmotionLevel(World, R, EEmotion::Anger) > World.Couple.QuarrelAnger ? 1 : 0;
 	}
 	Between.Sort();
-	FString Text = FString::Printf(TEXT("Entre epoux : opinion la plus basse %d, mediane %d, %d sous 0 ; %d en colere\n"),
+	Affection.Sort();
+	const auto Rank = [&Affection](int32 PerMille) { return Affection.Num() ? Affection[(int64)(Affection.Num() - 1) * PerMille / 1000] : 0; };
+	FString Text = FString::Printf(TEXT("Affection entre epoux, sans le lien du mariage : plus basse %d, un sur cent %d, un sur dix %d, mediane %d\n"), Rank(0), Rank(10), Rank(100), Rank(500));
+	Text += FString::Printf(TEXT("Entre epoux : opinion la plus basse %d, mediane %d, %d sous 0 ; %d en colere\n"),
 		Between.Num() > 0 ? Between[0] : 0, Between.Num() > 0 ? Between[Between.Num() / 2] : 0, Below, Angry);
 	Text += FString::Printf(TEXT("Couples : %d maries et %d libres (18-50 ans) ; %d frequentations en cours, dont %d couples non reconnus ; %d couples vont mal ou vivent separes\n"),
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

`IsSimulatedNpc` passe dans le `.h` pour ne plus coûter un appel ; les carnets sont validés.

```diff
--- avant
+++ apres
@@ -178,9 +178,4 @@
 //  Qui est concerne
 // =====================================================================
-bool IsSimulatedNpc(const FNpcRecord& Record)
-{
-	return Record.State.bAlive && Record.Identity.Kind == ENpcKind::Npc;
-}
-
 bool IsInWorld(const FNpcRecord& Record)
 {
@@ -875,5 +870,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError)) { return false; }
+	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError)) { return false; }
 
 	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp` (modifié)

Jalousie et mépris deviennent actifs. Une émotion reçue en parlant ne se retransmet jamais, sinon elle ferait une boucle.

```diff
--- avant
+++ apres
@@ -257,4 +257,7 @@
 		case EFeelingCause::Play:             return 1;
 		case EFeelingCause::DreamRefused:     return World.Family.PassionGriefDays;
+		case EFeelingCause::Talk:             return World.Talk.PassEmotionDays;
+		case EFeelingCause::Betrayed:         return World.Talk.JealousyDays;
+		case EFeelingCause::Despised:         return World.Talk.ContemptDays;
 		case EFeelingCause::Contagion:
 			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
@@ -311,6 +314,6 @@
 		/* Loneliness */ {    0,   100,   250,   500,     0,     0,     0 },
 		/* Envy */       {    0,     0,     0,     0,     0,     0,     0 },
-		/* Jealousy */   {    0,     0,     0,     0,     0,     0,     0 },
-		/* Contempt */   {    0,     0,     0,     0,     0,     0,     0 },
+		/* Jealousy */   { -200,  -200,   200,  -200,     0,   200,     0 },
+		/* Contempt */   {    0,     0,     0,     0,     0,     0,     0 },   // ne touche que la personne meprisee : ContemptPerMille
 	};
 
@@ -863,5 +866,5 @@
 	AddFeeling(World, Id, Emotion, Amount, Cause, CauseId);
 	const bool bContagious = Emotion == EEmotion::Fear || Emotion == EEmotion::Grief || Emotion == EEmotion::Anger || Emotion == EEmotion::Joy;
-	if (!bContagious || Cause == EFeelingCause::Contagion) { return; }   // une emotion recue d'un proche ne se retransmet jamais
+	if (!bContagious || Cause == EFeelingCause::Contagion || Cause == EFeelingCause::Talk) { return; }   // une emotion recue d'un proche ne se retransmet jamais
 	const FNpcRecord* R = World.FindNpc(Id);
 	if (!R) { return; }
@@ -1115,5 +1118,9 @@
 	{
 	case EChronicleType::LandTaken:       AddFeeling(World, A, EEmotion::Hope, E.LandHope, EFeelingCause::LandGained, 0); break;
-	case EChronicleType::LandArbitration: AddFeelingAndSpread(World, B, EEmotion::Anger, E.LandAnger, EFeelingCause::LandRefused, A.Value); break;
+	case EChronicleType::LandArbitration: AddFeelingAndSpread(World, B, EEmotion::Anger, E.LandAnger, EFeelingCause::LandRefused, A.Value);
+		// Phase 8 : les deux maisons savent qui a eu la terre, et qui la voulait.
+		if (const FNpcRecord* Winner = World.FindNpc(A)) { WitnessHome(World, Winner->State.Home, EFactType::TookLand, A, B.Value); }
+		if (const FNpcRecord* Loser = World.FindNpc(B)) { WitnessHome(World, Loser->State.Home, EFactType::TookLand, A, B.Value); }
+		break;
 	case EChronicleType::LandCleared:     AddFeeling(World, A, EEmotion::Pride, E.ClearedPride, EFeelingCause::Cleared, 0); break;
 	default: break;
@@ -1205,4 +1212,6 @@
 		DriftValue(World, Id, ESimValue::Family, -1);
 	}
+	const FLocationId SeedHome = Key.Home;
+	WitnessHome(World, SeedHome, EFactType::AteSeeds, Cook, SeedHome.Value);   // phase 8 : la maison le sait
 }
 
@@ -1252,4 +1261,5 @@
 		EmoHousemates(World, *R, Mates);
 		bool bLeft = false;
+		FNpcId Child;
 		for (const FNpcId M : Mates)
 		{
@@ -1258,7 +1268,8 @@
 			const bool bInZone = EmoDistSq(NpcPositionMeters(World, *C, World.Now), Center) <= ZoneSq || Fled.Contains(M);
 			// Le petit etait dans la zone et n'est pas parti avec lui (pas vers le meme abri) : il l'a laisse.
-			if (bInZone && !(Fled.Contains(M) && C->State.Activity.Location == MyShelter)) { bLeft = true; break; }
+			if (bInZone && !(Fled.Contains(M) && C->State.Activity.Location == MyShelter)) { bLeft = true; Child = M; break; }
 		}
 		if (!bLeft) { continue; }
+		WitnessHome(World, World.FindNpc(Id)->State.Home, EFactType::FledFamily, Id, Child.Value);   // phase 8
 		AddFeeling(World, Id, EEmotion::Guilt, E.BetrayFlee * ValueAt(World, *World.FindNpc(Id), ESimValue::Family) / 100, EFeelingCause::FledFamily, 0);
 		DriftValue(World, Id, ESimValue::Family, -1);
@@ -1385,5 +1396,5 @@
 		const int32* L = View.Levels;
 		int64 Sum = 0;
-		for (int32 e = 0; e < (int32)EEmotion::Count; ++e) { Sum += (int64)EmoEffect[e][(int32)Col] * L[e] / EmoOne; }
+		for (int32 e = 0; e < (int32)EEmotion::Count; ++e) { if (L[e] != 0) { Sum += (int64)EmoEffect[e][(int32)Col] * L[e] / EmoOne; } }   // presque toutes sont a zero : autant de divisions evitees
 		int32 W = FMath::Clamp<int32>((int32)(EmoOne + Sum), 300, 1800);   // le plancher : une emotion n'interdit rien, seule une rupture le peut
 		if (Col == EEmoColumn::Sleep) { W = FMath::Max(W, EmoOne); }        // dormir peut etre augmente, jamais reduit
@@ -1836,5 +1847,6 @@
 		TEXT("bonne recolte"), TEXT("mauvaise recolte"), TEXT("terre obtenue"), TEXT("terre refusee"), TEXT("defrichement fini"), TEXT("reveil le ventre vide"),
 		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
-		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation"), TEXT("le jeu"), TEXT("un metier refuse") };
+		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation"), TEXT("le jeu"), TEXT("un metier refuse"),
+		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
 	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFamily.cpp` (modifié)

Un héritage disputé devient un fait que les deux maisons racontent. Le reste est du calcul évité.

```diff
--- avant
+++ apres
@@ -395,4 +395,5 @@
 		const int32 No = 300 + (Wife && Wife->State.bAlive ? 300 + 2 * GetOpinion(World, IdF, F->State.Spouse, World.Now) : 0);
 		FamilyRecognise(World, IdChild, IdF, Yes >= No);
+		if (Yes < No) { WitnessHome(World, M->State.Home, EFactType::UnrecognisedChild, IdF, IdChild.Value); }
 	}
 	if (!M || !IsSimulatedNpc(*M)) { return; }
@@ -575,6 +576,7 @@
 			const FIntVector D = L->PositionMeters - Home->PositionMeters;
 			const int32 Meters = FMath::Abs(D.X) + FMath::Abs(D.Y);
+			if (Meters > 600 || 10 * 100 - Meters / 2 <= BestScore) { continue; }      // meme adore, il ne passerait pas devant
 			const int32 Score = 10 * GetOpinion(World, R.Identity.Id, O.Identity.Id, World.Now) - Meters / 2;
-			if (Meters <= 600 && Score > BestScore) { BestScore = Score; Where = O.State.Home; }
+			if (Score > BestScore) { BestScore = Score; Where = O.State.Home; }
 		}
 	}
@@ -605,5 +607,6 @@
 		{
 			const FNpcRecord& O = World.Population[(*List)[n]];
-			if (!IsSimulatedNpc(O) || O.State.Home != Where || O.Identity.Id == Child || FMath::Abs(O.GetAgeYears(World.Now) - Age) > World.Family.PlayAgeGap) { continue; }
+			if (Best >= 100) { break; }                             // personne ne peut faire mieux : inutile de lire les autres
+			if (O.State.Home != Where || !IsSimulatedNpc(O) || O.Identity.Id == Child || FMath::Abs(O.GetAgeYears(World.Now) - Age) > World.Family.PlayAgeGap) { continue; }
 			const int32 Opinion = GetOpinion(World, Child, O.Identity.Id, World.Now);
 			if (Opinion > Best) { Best = Opinion; Friend = O.Identity.Id; }
@@ -842,4 +845,8 @@
 			bWins = ArbitrateHeirs(World, (int32)(Land - World.Parcels.GetData()), World.FindNpc(Heirs[LandHeir])->State.Home, Heirs[LandHeir], H.State.Home, Heirs[i]);
 		}
+		// Phase 8C : les deux maisons parleront de cette dispute. Subject : celui qui a la terre ; Object : celui qui conteste.
+		const FNpcId Has = bWins ? Heirs[i] : Rival, Wants = bWins ? Rival : Heirs[i];
+		WitnessHome(World, World.FindNpc(Has)->State.Home, EFactType::HeirQuarrel, Has, Wants.Value);
+		WitnessHome(World, World.FindNpc(Wants)->State.Home, EFactType::HeirQuarrel, Has, Wants.Value);
 		if (bWins) { MergeOpinion(World, Rival, Heirs[i], EOpinionReason::Inheritance, World.Family.HeirGrudge, FMath::Abs(World.Family.HeirGrudge), Long); LandHeir = i; break; }
 		MergeOpinion(World, Heirs[i], Rival, EOpinionReason::Inheritance, World.Family.HeirGrudge, FMath::Abs(World.Family.HeirGrudge), Long);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

Chaque nuit, le village oublie et pardonne.

```diff
--- avant
+++ apres
@@ -716,4 +716,5 @@
 	FamilyVillageDay(World);                                   // phase 8 : orphelins, gardiens du jour
 	HealthVillageDay(World);                                   // phase 8 : contagion a la maison, voyageurs malades
+	TalkVillageDay(World);                                     // phase 8 : malades vus a la maison ; le premier du mois, oubli
 	EmptyDeadHomes(World);
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHealth.cpp` (modifié)

On ne va veiller que le malade dont on **sait** qu'il est malade.

```diff
--- avant
+++ apres
@@ -332,4 +332,5 @@
 		const FNpcRecord* S = World.FindNpc(I.Npc);
 		if (!S || I.Npc == R.Identity.Id || I.CareToday >= H.CareHoursPerDay || !HeaVisible(World, I) || I.Severity == (uint8)EIllnessSeverity::Light) { continue; }
+		if (TalkOn(World) && S->State.Home != R.State.Home && !KnowsSick(World, R.Identity.Id, I.Npc)) { continue; }   // phase 8C : on ne soigne que ce que l'on sait
 		const FSimLocation* At = FindLocation(World, S->State.Home);
 		const int32 Opinion = GetOpinion(World, R.Identity.Id, I.Npc, World.Now);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp` (modifié)

La fiche montre le carnet, avec la vérité à côté.

```diff
--- avant
+++ apres
@@ -166,4 +166,5 @@
 	if (FamilyOn(World)) { Text += FormatFamilySheet(World, Id) + TEXT("\n"); }
 	if (HealthOn(World)) { Text += FormatHealthSheet(World, Id) + TEXT("\n"); }
+	if (TalkOn(World)) { Text += FormatTalkSheet(World, Id) + TEXT("\n"); }
 	SheetAppendHousehold(World, *R, Text);
 	SheetAppendLand(World, *R, Text);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimService.cpp` (modifié)

Un refus d'aide devient un fait. Un filtre de 64 bits évite presque toutes les recherches.

```diff
--- avant
+++ apres
@@ -116,4 +116,6 @@
 				++World.CoupleStats.FoodRefused;
 				MergeOpinion(World, Request.Asker, G.Head, EOpinionReason::RefusedHelp, S.RefusedValue, S.RefusedCap, (FSimTime)S.RefusedYears * SimTime::Year);
+				const FLocationId Homes2[2] = { Request.Place, G.Home };
+				for (const FLocationId& H : Homes2) { WitnessHome(World, H, EFactType::RefusedHelp, G.Head, Request.Asker.Value); }
 				return;                                           // une demande par foyer et par nuit
 			}
@@ -138,7 +140,18 @@
 int32 ServiceImportance(const FSimService& S, FSimTime Now) { return (int32)S.Weight * 4 * ServLeftPerMille(S, Now) / 1000; }
 
+static uint64 ServBit(FNpcId Id) { return 1ull << ((Id.Value * 0x9E3779B1u) >> 26); }
+static void ServMark(FSimWorld& World, const FSimService& S)
+{
+	const int32* At = World.IndexById.Find(S.Owner.Value);
+	if (!At) { return; }
+	if (World.ServiceMask.Num() < World.Population.Num()) { World.ServiceMask.SetNumZeroed(World.Population.Num()); }
+	World.ServiceMask[*At] |= ServBit(S.Helper);
+}
+
 int32 HelpedValue(const FSimWorld& World, FNpcId Owner, FNpcId Helper, FSimTime Now)
 {
 	if (World.Services.Num() == 0) { return 0; }
+	const int32* At = World.IndexById.Find(Owner.Value);
+	if (!At || !World.ServiceMask.IsValidIndex(*At) || !(World.ServiceMask[*At] & ServBit(Helper))) { return 0; }   // presque toujours
 	const TArray<int32>* Mine = World.ServicesByOwner.Find(Owner.Value);
 	if (!Mine) { return 0; }
@@ -226,5 +239,7 @@
 	const int32 Position = World.Services.Add(New);
 	World.ServicesByOwner.FindOrAdd(Owner.Value).Add(Position);
+	ServMark(World, New);
 	++World.CoupleStats.Services;
+	TalkOnService(World, Owner, Helper, Weight);                 // phase 8C : on pardonne un peu, et un grand service fait parler
 }
 
@@ -232,7 +247,8 @@
 {
 	World.ServicesByOwner.Reset();
+	World.ServiceMask.Reset();
 	for (int32 P = 0; P < World.Services.Num(); ++P)
 	{
-		if (World.Services[P].Weight > 0) { World.ServicesByOwner.FindOrAdd(World.Services[P].Owner.Value).Add(P); }
+		if (World.Services[P].Weight > 0) { World.ServicesByOwner.FindOrAdd(World.Services[P].Owner.Value).Add(P); ServMark(World, World.Services[P]); }
 	}
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp` (modifié)

La raison « réputation », et une somme calculée sans écrire de liste.

```diff
--- avant
+++ apres
@@ -77,4 +77,5 @@
 		case EOpinionReason::Defiance:      return TEXT("Defiance");
 		case EOpinionReason::Inheritance:   return TEXT("Inheritance");
+		case EOpinionReason::Reputation:    return TEXT("Reputation");
 		case EOpinionReason::Separation:    return TEXT("Separation");
 		case EOpinionReason::FamilyAlliance: return TEXT("FamilyAlliance");
@@ -94,6 +95,10 @@
 
 	// Les raisons CALCULEES de l'opinion de A sur B, dans un ordre FIXE.
-	template <typename TAlloc>
-	void ComputeOpinionLines(const FSimWorld& World, FNpcId A, FNpcId B, FSimTime Now, TArray<FOpinionLine, TAlloc>& Out)
+	// La somme seule, sans ecrire de lignes : GetOpinion est appelee des dizaines de millions de fois en vingt ans.
+	struct FSocialSum { int32 Total = 0; EOpinionReason Skip = EOpinionReason::Count; };
+	void AddComputedLine(FSocialSum& Out, EOpinionReason Reason, int32 Value) { Out.Total += Reason != Out.Skip ? Value : 0; }
+
+	template <typename TOut>
+	void ComputeOpinionLines(const FSimWorld& World, FNpcId A, FNpcId B, FSimTime Now, TOut& Out)
 	{
 		const FNpcRecord* RecordA = World.FindNpc(A);
@@ -139,4 +144,5 @@
 		// ---------- Services recus (phase 8) ----------
 		if (const int32 Helped = HelpedValue(World, A, B, Now)) { AddComputedLine(Out, EOpinionReason::Helped, Helped); }
+		if (const int32 Reputation = ReputationValue(World, *RecordA, B, Now)) { AddComputedLine(Out, EOpinionReason::Reputation, Reputation); }
 
 		// ---------- Compatibilite ----------
@@ -253,8 +259,8 @@
 {
 	// Les memes lignes qu'ExplainOpinion, sans allocation (appele des millions de fois) ; Skip = Count : toutes.
-	TArray<FOpinionLine, TInlineAllocator<16>> Lines;
-	ComputeOpinionLines(World, Holder, Target, Now, Lines);
-	int32 Total = 0;
-	for (const FOpinionLine& Line : Lines) { Total += Line.Reason != Skip ? Line.Value : 0; }
+	FSocialSum Sum;
+	Sum.Skip = Skip;
+	ComputeOpinionLines(World, Holder, Target, Now, Sum);
+	int32 Total = Sum.Total;
 	if (const TArray<int32>* Positions = World.OpinionsByPair.Find(MakeOpinionPairKey(Holder, Target)))
 	{
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTalk.cpp` (nouveau fichier)

Le carnet, les témoins, la conversation, la déformation, l'écho, le mensonge, la réputation, le pardon.

```diff
--- avant
+++ apres
@@ -0,0 +1,1228 @@
+#include "Sim/SimTalk.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
+#include "Sim/SimHealth.h"
+#include "Sim/SimBelief.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimUtility.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimCalendar.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 8C : les faits et les conversations. Noms prefixes "Tlk" : uniques dans le build unity.
+namespace
+{
+	constexpr int32 TlkOne = 1000;
+	constexpr int32 TlkCellMeters = 20;
+
+	const FFactDef TlkDefs[(int32)EFactType::Count] =
+	{
+		//  nom                            opin. sensib. import. memoire  valeur               a deux  famille  un auteur
+		{ TEXT("rien"),                       0,    0,    0,     1, ESimValue::Count,  false, false, false },
+		{ TEXT("a aide"),                    12,  100,  450,  1825, ESimValue::Count,  false, false, false },
+		{ TEXT("a refuse son aide a"),      -10,  200,  500,  1095, ESimValue::Faith,  false, false, false },
+		{ TEXT("a mange ses semences"),     -10,  400,  500,  1095, ESimValue::Family, false, false, true  },
+		{ TEXT("a fui en laissant"),        -25,  400,  800,  3650, ESimValue::Family, false, false, true  },
+		{ TEXT("a pris la terre que voulait"), -15, 100, 800, 14600, ESimValue::Count, false, true,  true  },
+		{ TEXT("a dispute l'heritage de"),  -15,  200,  800, 14600, ESimValue::Count,  false, true,  true  },
+		{ TEXT("s'est marie contre l'avis de"), -8, 100, 500, 1825, ESimValue::Family, false, false, false },
+		{ TEXT("a une liaison avec"),       -25,  900,  900,  3650, ESimValue::Family, true,  false, false },
+		{ TEXT("vit en couple avec"),       -10,  900,  700,  3650, ESimValue::Faith,  true,  false, false },
+		{ TEXT("n'a pas reconnu l'enfant"), -20,  600,  800,  3650, ESimValue::Honour, false, false, true  },
+		{ TEXT("a menti"),                  -20,  200,  600,  1095, ESimValue::Honour, false, false, false },
+		{ TEXT("est malade"),                 0,    0,  600,    30, ESimValue::Count,  false, false, false },
+		{ TEXT("a apporte la maladie"),     -30,  200,  800,   730, ESimValue::Count,  false, false, true  },
+		{ TEXT("est ne de"),                  0,    0,  450,   365, ESimValue::Count,  false, false, false },
+		{ TEXT("a epouse"),                   0,    0,  550,   365, ESimValue::Count,  true,  false, false },
+		{ TEXT("est mort"),                   0,    0,  700,   365, ESimValue::Count,  false, false, false },
+		{ TEXT("a creuse un trou en"),      -10,    0,  800,  1825, ESimValue::Count,  false, false, true  },
+		{ TEXT("a aide le village"),         25,    0,  800,  1825, ESimValue::Count,  false, false, false },
+		{ TEXT("a tue"),                    -60,  500, 1000, 43800, ESimValue::Count,  false, false, true  },
+	};
+	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");
+
+	int32 TlkToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 TlkBirthDay(const FNpcRecord& R) { return (int32)FMath::FloorToInt64((double)R.Identity.BirthTime / (double)SimTime::Day); }
+	int32 TlkIndex(const FSimWorld& World, const FNpcRecord& R) { return (int32)(&R - World.Population.GetData()); }
+	bool  TlkSeen(const FSimFact& F, FNpcId Owner) { return F.Source == Owner && F.Relays() == 0; }
+
+	int32 TlkDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, uint64 C, int32 Max)
+	{
+		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Talk), Use);
+		Key = SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Key, A), B), C);
+		FSimRandom Rng(Key);
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	TArray<FSimFact>& TlkBook(FSimWorld& World, const FNpcRecord& R)
+	{
+		const int32 At = TlkIndex(World, R);
+		if (World.Facts.Num() <= At) { World.Facts.SetNum(World.Population.Num()); }
+		return World.Facts[At];
+	}
+
+	// Une personne a fait l'acte.
+	bool TlkDid(const FSimFact& F, FNpcId Id) { return F.Subject == Id || (FactDef(F.Type).bBoth && F.Object == Id.Value); }
+
+	// Un acte a deux s'ecrit toujours dans le meme ordre : la meme nouvelle, dite par deux bouches, reste la meme.
+	void TlkCanon(FSimFact& F)
+	{
+		if (FactDef(F.Type).bBoth && F.Object != 0 && F.Object < F.Subject.Value) { const uint32 S = F.Subject.Value; F.Subject.Value = F.Object; F.Object = S; }
+	}
+
+	bool TlkSameObject(EFactType Type, uint32 A, uint32 B)
+	{
+		if (A == B) { return true; }
+		if (Type != EFactType::DugHole) { return false; }
+		const FIntPoint D = UnpackFactCell(A) - UnpackFactCell(B);
+		return FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y)) <= 20 * TlkCellMeters;   // deux deformations du lieu de suite : 400 m. Sinon chacun portait quatre versions du meme trou
+	}
+
+	bool TlkNear(const FSimWorld& World, int32 DayA, int32 DayB, bool bBeforeBirth) { return bBeforeBirth || FMath::Abs(DayA - DayB) <= World.Talk.PeriodDays; }
+
+	bool TlkSameAct(const FSimFact& A, const FSimFact& B) { return A.Type == B.Type && A.Subject == B.Subject && TlkSameObject(A.Type, A.Object, B.Object); }
+
+	// Deux versions qui ne peuvent pas etre vraies toutes les deux.
+	bool TlkConflict(const FSimFact& A, const FSimFact& B)
+	{
+		const bool bAid = (A.Type == EFactType::Helped && B.Type == EFactType::RefusedHelp) || (A.Type == EFactType::RefusedHelp && B.Type == EFactType::Helped);
+		if (bAid) { return A.Subject == B.Subject && A.Object == B.Object; }
+		if (A.Type != B.Type) { return false; }
+		if (FactDef(A.Type).bOneAuthor) { return A.Subject != B.Subject && A.Object != 0 && TlkSameObject(A.Type, A.Object, B.Object); }
+		if (A.Type == EFactType::Affair)
+		{
+			const int32 Shared = (A.Subject == B.Subject || A.Subject.Value == B.Object ? 1 : 0) + (A.Object == B.Object || A.Object == B.Subject.Value ? 1 : 0);
+			return Shared == 1;                                    // « avec lui » ou « avec un autre » ?
+		}
+		return false;
+	}
+
+	bool TlkIsKin(const FSimWorld& World, const FNpcRecord& A, uint32 Other)
+	{
+		if (Other == A.Identity.Id.Value) { return true; }
+		const FNpcRecord* B = World.FindNpc(FNpcId(Other));
+		return B && (A.State.Spouse.Value == Other || AreNearKin(World, A, *B));
+	}
+
+	// La meme reponse que TlkIsKin, pour UNE personne comparee a beaucoup d'autres : ses ancetres ne sont lus qu'une fois, et seulement s'il le faut.
+	struct FTlkKin
+	{
+		const FSimWorld& World;
+		const FNpcRecord& Me;
+		TArray<FNpcId, TInlineAllocator<7>> Mine;
+		bool Is(uint32 Other)
+		{
+			if (Other == Me.Identity.Id.Value || (Other != 0 && Me.State.Spouse.Value == Other && World.FindNpc(FNpcId(Other)))) { return true; }
+			const FNpcRecord* B = World.FindNpc(FNpcId(Other));
+			if (!B) { return false; }
+			if (Mine.Num() == 0) { NearAncestors(World, Me, Mine); }
+			TArray<FNpcId, TInlineAllocator<7>> Theirs;
+			NearAncestors(World, *B, Theirs);
+			for (const FNpcId& X : Mine) { if (Theirs.Contains(X)) { return true; } }
+			return false;
+		}
+	};
+
+	// L'acte touche-t-il ma famille ou ma maison ? Un enfant eleve ailleurs partage les griefs de CETTE maison.
+	bool TlkTouchesMe(const FSimWorld& World, const FNpcRecord& Me, const FSimFact& F)
+	{
+		if (TlkIsKin(World, Me, F.Object)) { return true; }
+		const FNpcRecord* S = F.Source != Me.Identity.Id ? World.FindNpc(F.Source) : nullptr;
+		return S && S->State.Home == Me.State.Home;
+	}
+
+	void TlkRecord(FSimWorld& World, FNpcId From, FNpcId To, const FSimFact& Said, int32 SaidDay, const FSimFact& Heard, int32 HeardDay,
+		int32 SaidCertainty, int32 HeardCertainty, int32 Relays, EDistortion Distortion, ETalkOutcome Outcome, bool bLie)
+	{
+		if (!World.Talk.bRecordTalks) { return; }
+		if (World.TalkLog.Num() >= FMath::Max(2, World.Talk.RecordMax)) { World.TalkLog.RemoveAt(0, World.TalkLog.Num() / 2); }
+		FSimTalkRecord& L = World.TalkLog.AddDefaulted_GetRef();
+		L.Minute = (int32)(World.Now / 60);
+		L.From = From;
+		L.To = To;
+		L.SaidType = Said.Type;
+		L.Type = Heard.Type;
+		L.SaidSubject = Said.Subject;
+		L.SaidObject = Said.Object;
+		L.SaidDay = SaidDay;
+		L.HeardSubject = Heard.Subject;
+		L.HeardObject = Heard.Object;
+		L.HeardDay = HeardDay;
+		L.SaidCertainty = (int16)SaidCertainty;
+		L.HeardCertainty = (int16)HeardCertainty;
+		L.Relays = (uint8)Relays;
+		L.Distortion = Distortion;
+		L.Outcome = Outcome;
+		L.bLie = bLie;
+	}
+
+	int32 TlkLeftPerMille(const FNpcRecord& Owner, const FSimFact& F, int32 Today)
+	{
+		const int32 Total = FMath::Max<int32>(1, FactDef(F.Type).MemoryDays);
+		return (int32)((int64)FMath::Clamp(Total - (Today - FactDay(Owner, F)), 0, Total) * TlkOne / Total);
+	}
+
+	// Marquant = importance x certitude x ce qu'il en reste, double pour un proche.
+	int64 TlkMark(const FNpcRecord& Owner, const FSimFact& F, int32 Today)
+	{
+		return (int64)FactDef(F.Type).Importance * F.Certainty() * TlkLeftPerMille(Owner, F, Today);
+	}
+
+	uint64 TlkPardonKey(const FSimPardon& P) { return MakeOpinionPairKey(P.Holder, P.Target); }
+	int32 TlkPardonIndex(const FSimWorld& World, FNpcId Holder, FNpcId Target)
+	{
+		if (World.Pardons.Num() == 0) { return INDEX_NONE; }
+		const uint64 Key = MakeOpinionPairKey(Holder, Target);
+		const int32 At = Algo::LowerBoundBy(World.Pardons, Key, TlkPardonKey);
+		return World.Pardons.IsValidIndex(At) && TlkPardonKey(World.Pardons[At]) == Key ? At : INDEX_NONE;
+	}
+	FSimPardon& TlkPardonRow(FSimWorld& World, FNpcId Holder, FNpcId Target)
+	{
+		const int32 Found = TlkPardonIndex(World, Holder, Target);
+		if (Found != INDEX_NONE) { return World.Pardons[Found]; }
+		FSimPardon P;
+		P.Holder = Holder;
+		P.Target = Target;
+		const int32 At = Algo::LowerBoundBy(World.Pardons, TlkPardonKey(P), TlkPardonKey);
+		World.Pardons.Insert(P, At);
+		return World.Pardons[At];
+	}
+
+	void TlkReact(FSimWorld& World, FNpcId Owner, const FSimFact& F, FNpcId From);
+
+	uint64 TlkMaskBit(uint32 Id) { return 1ull << ((Id * 0x9E3779B1u) >> 26); }
+	// Un filtre, jamais une reponse : un bit en trop coute une lecture, un bit manquant changerait le resultat. Refait a chaque ajout ;
+	// les retraits peuvent laisser un bit en trop.
+	void TlkRefreshMask(FSimWorld& World, int32 At)
+	{
+		if (World.FactMask.Num() < World.Facts.Num()) { World.FactMask.SetNumZeroed(World.Facts.Num()); }
+		uint64 Mask = 0;
+		for (const FSimFact& F : World.Facts[At])
+		{
+			const FFactDef& D = FactDef(F.Type);
+			if (D.Opinion != 0) { Mask |= TlkMaskBit(F.Subject.Value) | (D.bBoth ? TlkMaskBit(F.Object) : 0); }
+		}
+		World.FactMask[At] = Mask;
+	}
+
+	// Ecrit un fait NEUF dans un carnet plein ou non, puis laisse son proprietaire reagir.
+	bool TlkStore(FSimWorld& World, const FNpcRecord& Owner, const FSimFact& F)
+	{
+		const int32 Today = TlkToday(World);
+		const FNpcId Id = Owner.Identity.Id;
+		TArray<FSimFact>& Book = TlkBook(World, Owner);
+		Book.RemoveAll([&](const FSimFact& X) { return TlkLeftPerMille(Owner, X, Today) == 0; });   // stable
+		if (Book.Num() >= World.Talk.MaxFacts)
+		{
+			int32 Worst = 0;
+			int64 WorstMark = MAX_int64;
+			FTlkKin Kin{ World, Owner };
+			for (int32 i = 0; i < Book.Num(); ++i)
+			{
+				// La parente DOUBLE la note : si la note simple depasse deja la plus faible, inutile de la chercher.
+				// Sans ce raccourci, ranger une nouvelle lisait les ancetres de 24 personnes : la moitie du temps de la phase 8C.
+				int64 M = TlkMark(Owner, Book[i], Today);
+				if (M > WorstMark) { continue; }
+				if (M > 0 && Kin.Is(Book[i].Subject.Value)) { M *= 2; }
+				const FSimFact& W = Book[Worst];
+				const bool bOlder = Book[i].DayFromBirth != W.DayFromBirth ? Book[i].DayFromBirth < W.DayFromBirth : Book[i].Type < W.Type;
+				if (M < WorstMark || (M == WorstMark && bOlder)) { Worst = i; WorstMark = M; }
+			}
+			const int64 New = TlkMark(Owner, F, Today);
+			if (New < WorstMark && (2 * New < WorstMark || !Kin.Is(F.Subject.Value))) { return false; }
+			Book.RemoveAt(Worst);
+		}
+		Book.Add(F);
+		TlkRefreshMask(World, TlkIndex(World, Owner));
+		if (FactDef(F.Type).Opinion < 0)
+		{
+			const int32 P = TlkPardonIndex(World, Id, F.Subject);
+			if (P != INDEX_NONE) { World.Pardons.RemoveAt(P); }        // un nouvel acte ravive tout
+		}
+		return true;
+	}
+
+	uint64 TlkToldKey(FNpcId From, FNpcId To, EFactType Type, uint32 Subject, uint32 Object)
+	{
+		return SimSeed::Combine(SimSeed::Combine(MakeOpinionPairKey(From, To), ((uint64)Subject << 32) | Object), (uint64)Type);
+	}
+	bool TlkMarkTold(FSimWorld& World, uint64 Key)
+	{
+		bool bAlready = false;
+		World.ToldKeys.Add(Key, &bAlready);
+		if (bAlready) { return false; }
+		FSimTold T;
+		T.Key = Key;
+		T.Day = TlkToday(World);
+		World.Told.Add(T);
+		return true;
+	}
+
+	// Un parent du meme nom : celui avec qui l'on confond.
+	FNpcId TlkLookalike(const FSimWorld& World, FNpcId Who, FNpcId From, FNpcId To, uint32 Object, int32 Draw)
+	{
+		const FNpcRecord* R = World.FindNpc(Who);
+		if (!R || R->Identity.Kind != ENpcKind::Npc) { return FNpcId(); }
+		TArray<FNpcId, TInlineAllocator<16>> Pool;
+		auto Add = [&](FNpcId Id)
+		{
+			const FNpcRecord* O = Id.IsValid() ? World.FindNpc(Id) : nullptr;
+			if (O && IsSimulatedNpc(*O) && Id != Who && Id != From && Id != To && Id.Value != Object && O->Identity.FamilyNameIndex == R->Identity.FamilyNameIndex
+				&& O->GetAgeYears(World.Now) >= 18) { Pool.AddUnique(Id); }
+		};
+		const FNpcId Parents[2] = { R->Identity.Father, R->Identity.Mother };
+		for (const FNpcId& P : Parents)
+		{
+			Add(P);
+			if (const TArray<uint32>* Kids = P.IsValid() ? World.ChildrenByParent.Find(P.Value) : nullptr) { for (const uint32 K : *Kids) { Add(FNpcId(K)); } }
+		}
+		if (const TArray<uint32>* Kids = World.ChildrenByParent.Find(Who.Value)) { for (const uint32 K : *Kids) { Add(FNpcId(K)); } }
+		return Pool.Num() > 0 ? Pool[Draw % Pool.Num()] : FNpcId();
+	}
+
+	// A chaque relais, un detail au plus change. L'acte, jamais.
+	EDistortion TlkDistort(const FSimWorld& World, FNpcId From, FNpcId To, FSimFact& F, int32& Day)
+	{
+		const FTalkRules& T = World.Talk;
+		const uint64 Pair = MakeOpinionPairKey(From, To);
+		const uint64 When = SimSeed::Combine((uint64)TlkToday(World), (uint64)F.Type);
+		if (TlkDraw(World, 1, Pair, When, F.Subject.Value, 999) >= T.DistortPerMille) { return EDistortion::None; }
+		const bool bPlace = F.Type == EFactType::DugHole;
+		const int32 Total = T.DistortPersonWeight + T.DistortOtherWeight * (bPlace ? 2 : 1);
+		int32 Pick = TlkDraw(World, 2, Pair, When, F.Subject.Value, FMath::Max(1, Total) - 1);
+		const int32 Detail = TlkDraw(World, 3, Pair, When, F.Subject.Value, 9999);
+		if (Pick < T.DistortPersonWeight)
+		{
+			const FNpcId Other = TlkLookalike(World, F.Subject, From, To, F.Object, Detail);
+			if (!Other.IsValid()) { return EDistortion::None; }
+			F.Subject = Other;
+			TlkCanon(F);
+			return EDistortion::Person;
+		}
+		Pick -= T.DistortPersonWeight;
+		if (bPlace && Pick < T.DistortOtherWeight)
+		{
+			static const FIntPoint Dirs[] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
+			F.Object = PackFactCell(UnpackFactCell(F.Object) + Dirs[Detail % 4] * (TlkCellMeters * (1 + Detail / 4 % 10)));
+			return EDistortion::Place;
+		}
+		const int32 Today = TlkToday(World), Shift = FMath::Max(1, (Today - Day) / 10);
+		const int32 New = FMath::Min(Today, Day + (Detail % 2 == 0 ? -Shift : Shift));
+		if (New == Day) { return EDistortion::None; }
+		Day = New;
+		return EDistortion::Date;
+	}
+
+	void TlkLearnLiar(FSimWorld& World, FNpcId Owner, FNpcId Liar, int32 Certainty)
+	{
+		const FNpcRecord* R = World.FindNpc(Owner);
+		if (!R || Owner == Liar || FindFact(World, Owner, EFactType::Lied, Liar)) { return; }
+		FSimFact F;
+		F.Type = EFactType::Lied;
+		F.Subject = Liar;
+		F.Source = Owner;
+		F.DayFromBirth = (uint16)FMath::Clamp(TlkToday(World) - TlkBirthDay(*R), 0, 65535);
+		F.SetTrust(Certainty, 0);
+		if (!TlkStore(World, *R, F)) { return; }
+		++World.TalkStats.LiarsFound;
+		++World.TalkStats.BornByType[(int32)EFactType::Lied];
+		TlkRecord(World, Owner, Owner, F, TlkToday(World), F, TlkToday(World), Certainty, Certainty, 0, EDistortion::None, ETalkOutcome::Witnessed, false);
+		TlkReact(World, Owner, F, Liar);
+	}
+
+	// Trois malades en dix jours : certains cherchent un coupable. Une croyance faible, souvent fausse.
+	void TlkSeekCulprit(FSimWorld& World, FNpcId Owner, uint32 Disease)
+	{
+		const FTalkRules& T = World.Talk;
+		const FNpcRecord& R = *World.FindNpc(Owner);
+		const int32 Today = TlkToday(World);
+		int32 Known = 0, FirstDay = MAX_int32, Worst = -20;
+		FNpcId First, Enemy;
+		for (const FSimFact& F : FactsOf(World, Owner))
+		{
+			if (F.Type == EFactType::BroughtSickness) { return; }      // il a deja son coupable
+			if (F.Subject == Owner || TlkIsKin(World, R, F.Subject.Value)) { continue; }
+			const int32 Day = FactDay(R, F);
+			if (F.Type == EFactType::Sick && Today - Day <= T.CulpritDays)
+			{
+				++Known;
+				if (Day < FirstDay || (Day == FirstDay && F.Subject.Value < First.Value)) { First = F.Subject; FirstDay = Day; }
+			}
+			else if (FactDef(F.Type).Opinion < 0)
+			{
+				const int32 O = GetOpinion(World, Owner, F.Subject, World.Now);
+				if (O < Worst) { Worst = O; Enemy = F.Subject; }
+			}
+		}
+		if (Known < T.CulpritSick) { return; }
+		const int32 Chance = T.CulpritPerMille + EmotionLevel(World, R, EEmotion::Fear) / 2 - 2 * PersonalityAt(World, R, EPersonalityAxis::Curiosity);
+		if (TlkDraw(World, 6, Owner.Value, (uint64)Today, 0, 999) >= Chance) { return; }
+		const FNpcId Culprit = Enemy.IsValid() && PersonalityAt(World, R, EPersonalityAxis::Aggressiveness) > 0 ? Enemy : First;
+		FSimFact F;
+		F.Type = EFactType::BroughtSickness;
+		F.Subject = Culprit;
+		F.Object = Disease;
+		F.Source = Owner;
+		F.DayFromBirth = (uint16)FMath::Clamp(Today - TlkBirthDay(R), 0, 65535);
+		F.SetTrust(T.CulpritCertainty, 1);                              // un relais : il le suppose, il ne l'a pas vu
+		if (!TlkStore(World, R, F)) { return; }
+		++World.TalkStats.Culprits;
+		++World.TalkStats.BornByType[(int32)F.Type];
+		TlkRecord(World, Owner, Owner, F, Today, F, Today, T.CulpritCertainty, T.CulpritCertainty, 1, EDistortion::None, ETalkOutcome::Witnessed, false);
+	}
+
+	// Ce que l'on ressent en apprenant. On reagit a ce que l'on CROIT.
+	void TlkReact(FSimWorld& World, FNpcId Owner, const FSimFact& F, FNpcId From)
+	{
+		const FTalkRules& T = World.Talk;
+		const FNpcRecord* R = World.FindNpc(Owner);
+		const FFactDef& D = FactDef(F.Type);
+		if (!R || TlkDid(F, Owner)) { return; }
+		if (F.Type == EFactType::Sick) { TlkSeekCulprit(World, Owner, F.Object); return; }
+		const FNpcId Spouse = R->State.Spouse;
+		if (F.Type == EFactType::Affair && Spouse.IsValid() && TlkDid(F, Spouse))
+		{
+			++World.TalkStats.SpousesTold;
+			const FSimCourtship* C = FindCourtship(World, Spouse);     // statistique seulement : aucune decision ne lit la verite
+			World.TalkStats.FalseJealousy += C && C->Kind == (uint8)ECourtshipKind::Affair ? 0 : 1;
+			AddFeeling(World, Owner, EEmotion::Jealousy, T.JealousyForce * F.Certainty() / TlkOne, EFeelingCause::Betrayed, Spouse.Value);
+			return;
+		}
+		if (D.Opinion < 0 && D.Value != ESimValue::Count && ValueAt(World, *R, D.Value) >= T.ContemptValue && GetOpinion(World, Owner, F.Subject, World.Now) <= 0)
+		{
+			AddFeeling(World, Owner, EEmotion::Contempt, T.ContemptForce * F.Certainty() / TlkOne, EFeelingCause::Despised, F.Subject.Value);
+		}
+	}
+
+	// To entend un fait. Day : jour absolu, deja deforme.
+	bool TlkHear(FSimWorld& World, FNpcId From, FNpcId To, FSimFact F, int32 Day, int32 SaidCertainty, const FSimFact& Said, int32 SaidDay, EDistortion Distortion, bool bLie)
+	{
+		const FTalkRules& T = World.Talk;
+		const FNpcRecord* R = World.FindNpc(To);
+		if (!R || !IsSimulatedNpc(*R)) { return false; }
+		// La confiance demande une opinion entiere : on ne la calcule que si un cas la lit. Un tiers des nouvelles sont des echos.
+		int32 HeardOnce = -1;
+		auto HeardNow = [&]() { if (HeardOnce < 0) { HeardOnce = (int32)((int64)SaidCertainty * TrustPerMille(World, To, From) / TlkOne * T.RelayPerMille / TlkOne); } return HeardOnce; };
+		const int32 Relays = FMath::Min(7, Said.Relays() + 1);
+		auto Note = [&](ETalkOutcome O, int32 Certainty) { TlkRecord(World, From, To, Said, SaidDay, F, Day, SaidCertainty, Certainty, Relays, Distortion, O, bLie); };
+
+		TArray<FSimFact>& Book = TlkBook(World, *R);
+		for (int32 i = 0; i < Book.Num(); ++i)
+		{
+			FSimFact& Mine = Book[i];
+			if (!TlkNear(World, FactDay(*R, Mine), Day, Mine.DayFromBirth == 0 && Day <= TlkBirthDay(*R))) { continue; }
+			if (TlkSameAct(Mine, F))
+			{
+				// L'echo : ma propre parole qui revient, la meme bouche, ou une version plus lointaine que la mienne.
+				if (Said.Source == To || Mine.Source == From || Relays > Mine.Relays() || TlkSeen(Mine, To) || HeardNow() < T.ForgetUnder)
+				{
+					++World.TalkStats.Echoes;
+					Note(ETalkOutcome::Echo, Mine.Certainty());
+					return false;
+				}
+				const int32 C1 = Mine.Certainty(), Heard = HeardNow();
+				Mine.SetTrust(FMath::Max(C1, FMath::Min(T.ConfirmCap, C1 + Heard * (TlkOne - C1) / TlkOne)), Mine.Relays());
+				++World.TalkStats.Confirmed;
+				Note(ETalkOutcome::Confirmed, Mine.Certainty());
+				return true;
+			}
+			if (!TlkConflict(Mine, F)) { continue; }
+			const int32 C = Mine.Certainty(), Heard = HeardNow();
+			if (Heard > C && !TlkSeen(Mine, To))
+			{
+				Mine.SetTrust(C * (TlkOne - T.LoserPerMille) / TlkOne, Mine.Relays());
+				if (Mine.Certainty() < T.ForgetUnder) { Book.RemoveAt(i--); }
+				continue;
+			}
+			// Ma version tient. Si je l'ai vue, ou si j'en suis sur, l'autre ment : sincere ou pas, je ne peux pas le savoir.
+			const bool bLiar = TlkSeen(Mine, To) || C > T.SureOver;
+			if (bLiar) { Note(ETalkOutcome::LiarFound, C); TlkLearnLiar(World, To, From, C); return false; }
+			const int32 Kept = Heard * (TlkOne - T.LoserPerMille) / TlkOne;
+			if (Kept < T.ForgetUnder) { Note(ETalkOutcome::Lost, 0); return false; }
+			F.Source = From;
+			F.DayFromBirth = (uint16)FMath::Clamp(Day - TlkBirthDay(*R), 0, 65535);
+			F.SetTrust(Kept, Relays);
+			const bool bKept = TlkStore(World, *R, F);
+			Note(bKept ? ETalkOutcome::Doubted : ETalkOutcome::Lost, Kept);
+			return bKept;
+		}
+		const int32 Heard = HeardNow();
+		if (Heard < T.ForgetUnder) { Note(ETalkOutcome::Weak, Heard); return false; }
+		F.Source = From;
+		F.DayFromBirth = (uint16)FMath::Clamp(Day - TlkBirthDay(*R), 0, 65535);
+		F.SetTrust(Heard, Relays);
+		if (!TlkStore(World, *R, F)) { Note(ETalkOutcome::Weak, 0); return false; }
+		Note(ETalkOutcome::Learned, Heard);
+		if (FactDef(F.Type).bFamilyOnly && TlkTouchesMe(World, *R, F)) { ++World.TalkStats.Grudges; }
+		TlkReact(World, To, F, From);
+		return true;
+	}
+
+	// Un ennemi a qui faire porter la faute : quelqu'un dont il a deja du mal a dire, et qu'il n'aime pas.
+	FNpcId TlkEnemy(const FSimWorld& World, FNpcId Me, FNpcId NotHim, uint32 NorObject)
+	{
+		FNpcId Best;
+		int32 Worst = -19;
+		for (const FSimFact& F : FactsOf(World, Me))
+		{
+			if (FactDef(F.Type).Opinion >= 0 || F.Subject == Me || F.Subject == NotHim || F.Subject.Value == NorObject) { continue; }
+			const int32 O = GetOpinion(World, Me, F.Subject, World.Now);
+			if (O < Worst || (O == Worst && F.Subject.Value < Best.Value)) { Worst = O; Best = F.Subject; }
+		}
+		return Best;
+	}
+
+	enum class ETlkWay : uint8 { Truth, Silent, Lie };
+	// Sa propre faute : dire vrai, se taire ou mentir. Il ne lit PAS le carnet de l'autre : il estime ce qu'il risque de savoir.
+	ETlkWay TlkOwnFault(const FSimWorld& World, const FNpcRecord& Me, const FNpcRecord& To, const FSimFact& F, int32 Age, int32& OutKnown)
+	{
+		const FNpcRecord* Victim = World.FindNpc(FNpcId(F.Object));
+		OutKnown = To.Identity.Id.Value == F.Object || (Victim && Victim->State.Home == To.State.Home) || To.State.Home == Me.State.Home ? 800 : FMath::Min(700, Age * 20);
+		const int32 Honesty = PersonalityAt(World, Me, EPersonalityAxis::Honesty), Honour = ValueAt(World, Me, ESimValue::Honour) - 50;
+		const int32 Truth = 300 + 3 * Honesty + 3 * Honour + EmotionLevel(World, Me, EEmotion::Guilt) / 3 + 3 * GetOpinion(World, Me.Identity.Id, To.Identity.Id, World.Now)
+			- FactDef(F.Type).Sensitivity / 4;
+		const int32 Silent = 550 + 2 * PersonalityAt(World, Me, EPersonalityAxis::Discipline);
+		const int32 Lie = World.Talk.bLies ? 250 - 4 * Honesty - 2 * Honour - 10 * FactDef(F.Type).Opinion + EmotionLevel(World, Me, EEmotion::Fear) / 4 + (OutKnown - 400) / 2 : -1;
+		return Lie > Silent && Lie > Truth ? ETlkWay::Lie : Truth > Silent ? ETlkWay::Truth : ETlkWay::Silent;
+	}
+
+	struct FTlkItem { int32 Desire = 0; bool bFromA = true; FSimFact Fact; };
+
+	void TlkGather(FSimWorld& World, const FNpcRecord& From, const FNpcRecord& To, bool bFromA, TArray<FTlkItem, TInlineAllocator<16>>& Out)
+	{
+		const int32 At = TlkIndex(World, From);
+		if (!World.Facts.IsValidIndex(At) || World.Facts[At].Num() == 0) { return; }
+		const FTalkRules& T = World.Talk;
+		const int32 Today = TlkToday(World);
+		const FNpcId IdFrom = From.Identity.Id, IdTo = To.Identity.Id;
+		const bool bMyChild = To.Identity.Father == IdFrom || To.Identity.Mother == IdFrom || (From.State.Home == To.State.Home && From.GetAgeYears(World.Now) >= To.GetAgeYears(World.Now) + 16);
+		int32 Contempt = -1;
+		FTlkKin Kin{ World, To };
+		for (const FSimFact& F : World.Facts[At])
+		{
+			const FFactDef& D = FactDef(F.Type);
+			const int32 Age = Today - FactDay(From, F);
+			if (Age >= T.FreshDays && (D.Opinion >= 0 || (!bMyChild && !To.State.Spouse.IsValid()))) { continue; }   // trop vieux, et ni grief pour son enfant, ni affaire de conjoint
+			int32 Fresh = FMath::Clamp(TlkOne - TlkOne * Age / T.FreshDays, 0, TlkOne);
+			// Le filtre rapide : presque tous les faits d'un carnet sont trop vieux pour qu'on en parle encore.
+			// Ce que fait SON conjoint ne vieillit pas pour lui : celui qui veut le prevenir attend l'occasion, il n'oublie pas de le faire.
+			if (D.Opinion < 0 && To.State.Spouse.IsValid() && TlkDid(F, To.State.Spouse) && TlkLeftPerMille(From, F, Today) > 0) { Fresh = FMath::Max(Fresh, T.SpouseFresh); }
+			const bool bMayGrudge = bMyChild && D.Opinion < 0 && Fresh < T.GrudgeFresh;
+			if (!bMayGrudge && D.Importance * Fresh / TlkOne * 2 < T.DesireMin) { continue; }
+			if (F.Source == IdTo || TlkDid(F, IdTo)) { continue; }
+			if (World.ToldKeys.Contains(TlkToldKey(IdFrom, IdTo, F.Type, F.Subject.Value, F.Object))) { continue; }   // d'abord : c'est le cas le plus courant
+			int64 Mood = TlkOne;
+			if (bMayGrudge)
+			{
+				if (TlkLeftPerMille(From, F, Today) == 0 || !TlkTouchesMe(World, From, F) || TlkDid(F, IdFrom)) { continue; }
+				Fresh = T.GrudgeFresh;
+				// Un parent rancunier en parle au repas, un autre se tait. Le pardon fait taire aussi.
+				Mood = FMath::Clamp(TlkOne + 4 * PersonalityAt(World, From, EPersonalityAxis::Aggressiveness) + 4 * (ValueAt(World, From, ESimValue::Honour) - 50), 200, 1800);
+				Mood = Mood * (TlkOne - PardonOf(World, IdFrom, F.Subject)) / TlkOne;
+			}
+			const FNpcRecord* S = World.FindNpc(F.Subject);
+			int32 Interest = T.InterestBase;
+			if (S && (S->State.Home == To.State.Home || World.OpinionsByPair.Contains(MakeOpinionPairKey(IdTo, F.Subject)))) { Interest += T.InterestKnows; }
+			if (S && S->State.Job.IsValid() && S->State.Job == To.State.Job) { Interest += T.InterestTrade; }
+			if (F.Type == EFactType::Sick || F.Type == EFactType::DugHole || F.Type == EFactType::BroughtSickness) { Interest += T.InterestDanger; }
+			if (Kin.Is(F.Subject.Value) || (F.Object != 0 && F.Type != EFactType::DugHole && F.Type != EFactType::Sick && Kin.Is(F.Object))) { Interest += T.InterestFamily; }
+			int32 Desire = (int32)((int64)D.Importance * Fresh / TlkOne * Interest / TlkOne * Mood / TlkOne);
+			if (D.Opinion < 0)
+			{
+				if (Contempt < 0) { Contempt = EmotionLevel(World, From, EEmotion::Contempt); }
+				if (Contempt > 0) { Desire += T.ContemptDesire * Contempt / FMath::Max(1, T.ContemptForce); }
+			}
+			if (Desire < T.DesireMin) { continue; }
+			FTlkItem& I = Out.AddDefaulted_GetRef();
+			I.Desire = Desire;
+			I.bFromA = bFromA;
+			I.Fact = F;
+		}
+	}
+
+	// Peut-il le dire a cette personne ? Le coupable et sa maison n'entendent rien, sauf si on les prefere nettement a lui.
+	bool TlkMaySay(const FSimWorld& World, const FNpcRecord& From, FNpcId Listener, const FSimFact& F, int32* Trust = nullptr)
+	{
+		const FTalkRules& T = World.Talk;
+		const FFactDef& D = FactDef(F.Type);
+		const FNpcRecord* L = World.FindNpc(Listener);
+		if (!L) { return false; }
+		if (D.Sensitivity > 0 && TlkDid(F, Listener)) { return false; }
+		const int32 Mine = Trust && *Trust >= 0 ? *Trust : TrustPerMille(World, From.Identity.Id, Listener);
+		if (Trust) { *Trust = Mine; }
+		if (Mine < T.SpeakBase + D.Sensitivity * T.SpeakPerSensitivity / TlkOne) { return false; }
+		if (D.Opinion >= 0) { return true; }
+		const uint32 Guilty[2] = { F.Subject.Value, D.bBoth ? F.Object : 0 };
+		for (const uint32 G : Guilty)
+		{
+			const FNpcRecord* C = G != 0 ? World.FindNpc(FNpcId(G)) : nullptr;
+			if (!C || C->State.Home != L->State.Home || !C->State.Home.IsValid()) { continue; }
+			if (C->Identity.Id == From.Identity.Id) { return false; }     // sa propre faute, chez lui : il se tait
+			if (GetOpinion(World, From.Identity.Id, Listener, World.Now) < GetOpinion(World, From.Identity.Id, C->Identity.Id, World.Now) + T.PreferListener) { return false; }
+		}
+		return true;
+	}
+
+	void TlkPassEmotion(FSimWorld& World, FNpcId From, FNpcId To)
+	{
+		const FTalkRules& T = World.Talk;
+		const FNpcRecord* R = World.FindNpc(From);
+		if (!R || !FindMood(World, From)) { return; }
+		const FSimMood M = GetMood(World, From);
+		if (M.Emotion == EEmotion::Count || M.Cause == EFeelingCause::Talk || M.Cause == EFeelingCause::Contagion) { return; }   // jamais plus loin
+		const int32 Pass = M.Intensity * T.PassEmotionPerMille / TlkOne;
+		if (Pass < T.PassEmotionMin || GetOpinion(World, To, From, World.Now) < T.PassEmotionOpinion) { return; }
+		// On monte jusqu'a cette force, pas au-dela : le meme ami triste vu dix jours de suite ne rend pas dix fois plus triste.
+		const FNpcRecord* L = World.FindNpc(To);
+		int32 Have = 0;
+		if (const FSimMoodRecord* Mood = FindMood(World, To))
+		{
+			for (const FSimFeeling& F : Mood->Slots) { if (F.Type == M.Emotion && F.Cause == EFeelingCause::Talk) { Have = FeelingIntensity(World, *L, F, World.Now); } }
+		}
+		if (Have < Pass) { AddFeeling(World, To, M.Emotion, (Pass - Have) * TlkOne / (TlkOne - Have), EFeelingCause::Talk, From.Value); }
+	}
+
+	// Demander pardon a sa victime : une fois. Elle peut refuser.
+	void TlkApologise(FSimWorld& World, FNpcId From, FNpcId To)
+	{
+		const FNpcRecord& Me = *World.FindNpc(From);
+		bool bFault = false;
+		for (const FSimFact& F : FactsOf(World, From))
+		{
+			bFault |= F.Subject == From && F.Object == To.Value && FactDef(F.Type).Opinion < 0 && !FactDef(F.Type).bBoth;
+		}
+		if (!bFault) { return; }
+		const int32 Row = TlkPardonIndex(World, To, From);
+		if (Row != INDEX_NONE && World.Pardons[Row].bApologised) { return; }
+		const int32 Want = 300 + EmotionLevel(World, Me, EEmotion::Guilt) / 2 + 3 * (ValueAt(World, Me, ESimValue::Honour) - 50) + 2 * PersonalityAt(World, Me, EPersonalityAxis::Loyalty)
+			- 3 * PersonalityAt(World, Me, EPersonalityAxis::Aggressiveness) + 2 * GetOpinion(World, From, To, World.Now);
+		if (Want < 500) { return; }
+		const FNpcRecord& Victim = *World.FindNpc(To);
+		TlkPardonRow(World, To, From).bApologised = 1;
+		++World.TalkStats.Apologies;
+		const int32 Accept = 500 + 5 * GetOpinion(World, To, From, World.Now) + 3 * (ValueAt(World, Victim, ESimValue::Faith) - 50) - 3 * PersonalityAt(World, Victim, EPersonalityAxis::Aggressiveness);
+		if (Accept < 400) { return; }
+		++World.TalkStats.Accepted;
+		Forgive(World, To, From, World.Talk.ForgiveApology);
+	}
+}
+
+const FFactDef& FactDef(EFactType Type) { return TlkDefs[(int32)Type < (int32)EFactType::Count ? (int32)Type : 0]; }
+
+bool TalkOn(const FSimWorld& World) { return World.Talk.bEnabled && World.Bond.bEnabled && World.bDailyLifeEnabled; }
+
+uint32 PackFactCell(FIntPoint M)
+{
+	const int32 X = FMath::FloorToInt32((double)M.X / TlkCellMeters), Y = FMath::FloorToInt32((double)M.Y / TlkCellMeters);
+	return ((uint32)(uint16)(int16)X << 16) | (uint32)(uint16)(int16)Y;
+}
+
+FIntPoint UnpackFactCell(uint32 Cell) { return FIntPoint((int32)(int16)(Cell >> 16) * TlkCellMeters, (int32)(int16)(Cell & 0xFFFF) * TlkCellMeters); }
+
+// =====================================================================
+//  Lire
+// =====================================================================
+TConstArrayView<FSimFact> FactsOf(const FSimWorld& World, FNpcId Id)
+{
+	const int32* At = World.IndexById.Find(Id.Value);
+	return At && World.Facts.IsValidIndex(*At) ? TConstArrayView<FSimFact>(World.Facts[*At]) : TConstArrayView<FSimFact>();
+}
+
+const FSimFact* FindFact(const FSimWorld& World, FNpcId Holder, EFactType Type, FNpcId Subject, uint32 Object)
+{
+	for (const FSimFact& F : FactsOf(World, Holder))
+	{
+		if (F.Type != Type) { continue; }
+		const bool bDirect = F.Subject == Subject && (Object == 0 || TlkSameObject(Type, F.Object, Object));
+		const bool bSwapped = FactDef(Type).bBoth && F.Object == Subject.Value && (Object == 0 || F.Subject.Value == Object);
+		if (bDirect || bSwapped) { return &F; }
+	}
+	return nullptr;
+}
+
+int32 FactDay(const FNpcRecord& Holder, const FSimFact& F) { return TlkBirthDay(Holder) + F.DayFromBirth; }
+
+int32 ReputationValue(const FSimWorld& World, const FNpcRecord& Holder, FNpcId Target, FSimTime Now)
+{
+	const int32 At = TlkIndex(World, Holder);
+	if (!World.FactMask.IsValidIndex(At) || !(World.FactMask[At] & TlkMaskBit(Target.Value)) || !TalkOn(World)) { return 0; }   // appele des dizaines de millions de fois
+	const FTalkRules& T = World.Talk;
+	const FNpcId Me = Holder.Identity.Id;
+	const int32 Today = (int32)(Now / SimTime::Day);
+	int64 Good = 0, Bad = 0;                                        // en milliemes de point
+	for (const FSimFact& F : World.Facts[At])                       // 24 lignes contigues au plus
+	{
+		if (F.Subject != Target && F.Object != Target.Value) { continue; }
+		if (!TlkDid(F, Target)) { continue; }
+		const FFactDef& D = FactDef(F.Type);
+		// Ce qui M'est arrive a deja sa raison stockee (service recu, rancune de terre, refus) : ne pas le compter deux fois.
+		if (D.Opinion == 0 || (F.Object == Me.Value && F.Type != EFactType::DugHole)) { continue; }
+		if (D.bFamilyOnly && !TlkTouchesMe(World, Holder, F)) { continue; }
+		int64 V = (int64)D.Opinion * F.Certainty() * (TlkOne - T.RelayLoss * F.Relays()) / TlkOne * TlkLeftPerMille(Holder, F, Today) / TlkOne;
+		if (D.Value != ESimValue::Count) { V = V * ValueAt(World, Holder, D.Value) / 50; }
+		if (F.Type == EFactType::DugHole)
+		{
+			// Dans son champ, c'est bien pire.
+			const FSimParcel* P = FindParcel(World, Holder.State.Home);
+			const FSimLocation* Field = P ? FindLocation(World, P->Place) : nullptr;
+			const FIntPoint C = UnpackFactCell(F.Object);
+			if (Field && FMath::Max(FMath::Abs(Field->PositionMeters.X - C.X), FMath::Abs(Field->PositionMeters.Y - C.Y)) <= 100) { V *= T.HoleMyLandFactor; }
+		}
+		(V > 0 ? Good : Bad) += V;
+	}
+	if (Good == 0 && Bad == 0) { return 0; }
+	if (Bad < 0) { Bad = Bad * (TlkOne - PardonOf(World, Me, Target)) / TlkOne; }
+	return FMath::Clamp((int32)((Good + Bad) / TlkOne), T.ReputationMin, T.ReputationMax);
+}
+
+int32 TrustPerMille(const FSimWorld& World, FNpcId Listener, FNpcId Speaker)
+{
+	const FTalkRules& T = World.Talk;
+	const int32 Liar = FindFact(World, Listener, EFactType::Lied, Speaker) ? T.LiarPenalty : 0;
+	return FMath::Clamp(T.TrustBase + T.TrustPerOpinion * GetOpinion(World, Listener, Speaker, World.Now) - Liar, T.TrustMin, T.TrustMax);
+}
+
+bool KnowsSick(const FSimWorld& World, FNpcId Holder, FNpcId Patient)
+{
+	const FNpcRecord* R = World.FindNpc(Holder);
+	const FSimFact* F = R ? FindFact(World, Holder, EFactType::Sick, Patient) : nullptr;
+	return F && TlkToday(World) - FactDay(*R, *F) <= World.Talk.SickKnownDays;
+}
+
+bool KnowsSickHome(const FSimWorld& World, const FNpcRecord& Holder, FLocationId Home)
+{
+	const int32 Today = TlkToday(World);
+	for (const FSimFact& F : FactsOf(World, Holder.Identity.Id))
+	{
+		if (F.Type != EFactType::Sick || Today - FactDay(Holder, F) > World.Talk.SickKnownDays) { continue; }
+		const FNpcRecord* S = World.FindNpc(F.Subject);
+		if (S && S->State.bAlive && S->State.Home == Home) { return true; }
+	}
+	return false;
+}
+
+int32 ContemptPerMille(const FSimWorld& World, const FNpcRecord& Me, FLocationId Home)
+{
+	const FSimMoodRecord* M = TalkOn(World) ? FindMood(World, Me.Identity.Id) : nullptr;
+	if (!M) { return TlkOne; }
+	for (const FSimFeeling& F : M->Slots)
+	{
+		if (F.Peak == 0 || F.Type != EEmotion::Contempt) { continue; }
+		const FNpcRecord* O = World.FindNpc(FNpcId(F.CauseId));
+		if (O && O->State.Home == Home) { return TlkOne - 400 * FeelingIntensity(World, Me, F, World.Now) / TlkOne; }
+	}
+	return TlkOne;
+}
+
+// =====================================================================
+//  Voir
+// =====================================================================
+void WitnessFact(FSimWorld& World, FNpcId Witness, EFactType Type, FNpcId Subject, uint32 Object, int32 Certainty)
+{
+	const FNpcRecord* R = TalkOn(World) ? World.FindNpc(Witness) : nullptr;
+	if (!R || !IsSimulatedNpc(*R) || !Subject.IsValid() || Certainty < World.Talk.ForgetUnder) { return; }
+	const int32 Today = TlkToday(World);
+	FSimFact F;
+	F.Type = Type;
+	F.Subject = Subject;
+	F.Object = Object;
+	F.Source = Witness;
+	F.DayFromBirth = (uint16)FMath::Clamp(Today - TlkBirthDay(*R), 0, 65535);
+	F.SetTrust(Certainty, 0);
+	TlkCanon(F);
+	// Il en avait entendu parler, ou l'a deja vu : maintenant il l'a vu.
+	TArray<FSimFact>& Book = TlkBook(World, *R);
+	for (int32 i = Book.Num() - 1; i >= 0; --i)
+	{
+		if (!TlkNear(World, FactDay(*R, Book[i]), Today, false)) { continue; }
+		if (TlkSameAct(Book[i], F))
+		{
+			// Deja vu de ses yeux : au mieux il en est plus sur. La nouvelle reste LA MEME, il ne la raconte pas deux fois.
+			if (TlkSeen(Book[i], Witness)) { if (F.Certainty() > Book[i].Certainty()) { Book[i].SetTrust(F.Certainty(), 0); } return; }
+			Book.RemoveAt(i);
+		}
+		else if (TlkConflict(Book[i], F) && Certainty > Book[i].Certainty())
+		{
+			const FNpcId Teller = Book[i].Source;
+			Book.RemoveAt(i);
+			if (Teller != Witness) { TlkLearnLiar(World, Witness, Teller, Certainty); return WitnessFact(World, Witness, Type, Subject, Object, Certainty); }
+		}
+	}
+	if (!TlkStore(World, *R, F)) { return; }
+	++World.TalkStats.BornByType[(int32)Type];
+	TlkRecord(World, Witness, Witness, F, Today, F, Today, F.Certainty(), F.Certainty(), 0, EDistortion::None, ETalkOutcome::Witnessed, false);
+	TlkReact(World, Witness, F, Witness);
+}
+
+void WitnessHome(FSimWorld& World, FLocationId Home, EFactType Type, FNpcId Subject, uint32 Object, int32 Certainty)
+{
+	if (!TalkOn(World) || !Home.IsValid()) { return; }
+	for (int32 i = 0; i < World.Population.Num(); ++i)              // rare : quelques fois par jour
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (IsSimulatedNpc(R) && R.State.Home == Home && R.GetAgeYears(World.Now) >= 10) { WitnessFact(World, R.Identity.Id, Type, Subject, Object, Certainty); }
+	}
+}
+
+void TalkOnService(FSimWorld& World, FNpcId Owner, FNpcId Helper, int32 Weight)
+{
+	if (!TalkOn(World)) { return; }
+	Forgive(World, Owner, Helper, World.Talk.ForgiveService);
+	if (Weight < World.Talk.NotableService) { return; }
+	const FNpcRecord* O = World.FindNpc(Owner);
+	const FNpcRecord* H = World.FindNpc(Helper);
+	if (!O || !H) { return; }
+	const FLocationId Homes[2] = { O->State.Home, H->State.Home };
+	WitnessHome(World, Homes[0], EFactType::Helped, Helper, Owner.Value);
+	if (Homes[1] != Homes[0]) { WitnessHome(World, Homes[1], EFactType::Helped, Helper, Owner.Value); }
+}
+
+static void TlkTellKin(FSimWorld& World, FNpcId Of, EFactType Type, FNpcId Subject, uint32 Object)
+{
+	const FNpcRecord* R = World.FindNpc(Of);
+	if (!R) { return; }
+	const FNpcId Parents[2] = { R->Identity.Father, R->Identity.Mother };
+	const FLocationId Home = R->State.Home;
+	WitnessHome(World, Home, Type, Subject, Object);
+	for (const FNpcId& P : Parents) { if (P.IsValid()) { WitnessFact(World, P, Type, Subject, Object); } }
+	if (const TArray<uint32>* Kids = World.ChildrenByParent.Find(Of.Value))
+	{
+		const TArray<uint32> Copy = *Kids;
+		for (const uint32 K : Copy) { WitnessFact(World, FNpcId(K), Type, Subject, Object); }
+	}
+}
+
+void TalkOnMarriage(FSimWorld& World, FNpcId A, FNpcId B)
+{
+	if (!TalkOn(World)) { return; }
+	TlkTellKin(World, A, EFactType::Marriage, A, B.Value);
+	TlkTellKin(World, B, EFactType::Marriage, A, B.Value);
+}
+
+void TalkOnBirth(FSimWorld& World, FNpcId Child, FNpcId Mother, FNpcId Father)
+{
+	if (!TalkOn(World)) { return; }
+	TlkTellKin(World, Mother, EFactType::Birth, Child, Mother.Value);
+	TlkTellKin(World, Father, EFactType::Birth, Child, Mother.Value);
+}
+
+void TalkOnDeath(FSimWorld& World, FNpcId Dead)
+{
+	const int32* At = World.IndexById.Find(Dead.Value);
+	if (!TalkOn(World) || !At) { return; }
+	TlkTellKin(World, Dead, EFactType::Death, Dead, 0);
+	if (World.Facts.IsValidIndex(*At)) { World.Facts[*At].Empty(); }   // il emporte ses secrets
+}
+
+int32 TalkOnHole(FSimWorld& World, FIntPoint Center, TConstArrayView<FSimSeenPlayer> Players)
+{
+	if (!TalkOn(World)) { return 0; }
+	const FTalkRules& T = World.Talk;
+	auto Dist = [](FIntPoint A, FIntPoint B) { return (int32)FMath::Sqrt((double)(((int64)A.X - B.X) * ((int64)A.X - B.X) + ((int64)A.Y - B.Y) * ((int64)A.Y - B.Y))); };
+	const int32 Light = FMath::Max(200, SimUtility::Daylight(World.Now % SimTime::Day));
+	const int32 Sight = T.HoleSightMeters * Light / TlkOne;
+	int32 Accusers = 0;
+	const int32 Num = World.Population.Num();
+	for (int32 i = 0; i < Num; ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (!IsSimulatedNpc(R) || R.State.Activity.Type == ENpcActivity::Sleep || R.GetAgeYears(World.Now) < 5) { continue; }
+		const FIntPoint Me = NpcPositionMeters(World, R, World.Now);
+		FNpcId Who;
+		int32 Nearest = T.HolePlayerMeters + 1, Seen = 0;
+		for (const FSimSeenPlayer& P : Players)
+		{
+			const int32 ToHole = Dist(P.Meters, Center), ToMe = Dist(P.Meters, Me);
+			if (ToMe > Sight || ToHole >= Nearest) { continue; }         // il accuse celui qu'il VOIT le plus pres du trou : peut-etre le mauvais
+			Nearest = ToHole;
+			Who = P.Npc;
+			Seen = ToMe;
+		}
+		if (!Who.IsValid()) { continue; }
+		WitnessFact(World, R.Identity.Id, EFactType::DugHole, Who, PackFactCell(Center), (TlkOne - 600 * Seen / FMath::Max(1, Sight)) * (500 + Light / 2) / TlkOne);
+		++Accusers;
+	}
+	return Accusers;
+}
+
+// =====================================================================
+//  Dire
+// =====================================================================
+bool TellFact(FSimWorld& World, FNpcId From, FNpcId To, const FSimFact& Fact, bool bLie)
+{
+	const FNpcRecord* R = TalkOn(World) ? World.FindNpc(From) : nullptr;
+	if (!R || From == To) { return false; }
+	const int32 SaidDay = FactDay(*R, Fact);
+	FSimFact F = Fact;
+	int32 Day = SaidDay;
+	const EDistortion Distortion = TlkDistort(World, From, To, F, Day);
+	World.TalkStats.Distorted += Distortion != EDistortion::None ? 1 : 0;
+	++World.TalkStats.Told;
+	++World.TalkStats.ToldByType[(int32)F.Type];
+	return TlkHear(World, From, To, F, Day, Fact.Certainty(), Fact, SaidDay, Distortion, bLie);
+}
+
+int32 Converse(FSimWorld& World, FNpcId A, FNpcId B, int32 MaxItems, TConstArrayView<FNpcId> Hearers)
+{
+	const FNpcRecord* RA = TalkOn(World) ? World.FindNpc(A) : nullptr;
+	const FNpcRecord* RB = RA ? World.FindNpc(B) : nullptr;
+	if (!RB || A == B || !IsSimulatedNpc(*RA) || !IsSimulatedNpc(*RB)) { return 0; }
+	const FTalkRules& T = World.Talk;
+	++World.TalkStats.Talks;
+	TArray<FTlkItem, TInlineAllocator<16>> Items;
+	TlkGather(World, *RA, *RB, true, Items);
+	TlkGather(World, *RB, *RA, false, Items);
+	Items.Sort([](const FTlkItem& X, const FTlkItem& Y)
+	{
+		return X.Desire != Y.Desire ? X.Desire > Y.Desire : X.Fact.Type != Y.Fact.Type ? X.Fact.Type < Y.Fact.Type
+			: X.Fact.Subject != Y.Fact.Subject ? X.Fact.Subject.Value < Y.Fact.Subject.Value : X.Fact.Object != Y.Fact.Object ? X.Fact.Object < Y.Fact.Object : X.bFromA && !Y.bFromA;
+	});
+	int32 Said = 0;
+	int32 Rely[2] = { -1, -1 };                                     // A vers B, B vers A ; oublies des que quelqu'un apprend quelque chose
+	for (const FTlkItem& I : Items)
+	{
+		if (Said >= MaxItems) { break; }
+		const FNpcId From = I.bFromA ? A : B, To = I.bFromA ? B : A;
+		const FNpcRecord& Me = *World.FindNpc(From);
+		const FNpcRecord& Other = *World.FindNpc(To);
+		FSimFact F = I.Fact;
+		const uint64 Key = TlkToldKey(From, To, F.Type, F.Subject.Value, F.Object);
+		const FFactDef& D = FactDef(F.Type);
+		if (D.Opinion < 0 && TlkDid(F, From))
+		{
+			Rely[0] = Rely[1] = -1;                               // un mensonge ou un aveu peut tout changer
+			// Une fois qu'il a choisi quoi dire de SA faute a cette personne, il s'y tient.
+			int32 Known = 0;
+			const ETlkWay Way = TlkOwnFault(World, Me, Other, F, TlkToday(World) - FactDay(Me, F), Known);
+			if (Way == ETlkWay::Silent) { ++World.TalkStats.Silences; TlkMarkTold(World, Key); continue; }
+			if (Way == ETlkWay::Lie)
+			{
+				TlkMarkTold(World, Key);
+				const FNpcId Enemy = D.bOneAuthor ? TlkEnemy(World, From, To, F.Object) : FNpcId();
+				if (F.Type == EFactType::RefusedHelp) { F.Type = EFactType::Helped; ++World.TalkStats.Embellished; }        // embellir : « je l'ai aide »
+				else if (Enemy.IsValid()) { F.Subject = Enemy; ++World.TalkStats.Accused; }                                    // accuser
+				else if (Known >= 500)
+				{
+					// Nier : il n'y a rien a retenir pour qui ne savait rien. Qui savait compare les deux versions.
+					++World.TalkStats.Denied;
+					++World.TalkStats.Lies;
+					++Said;
+					TArray<FSimFact>& Book = TlkBook(World, Other);
+					const int32 Trust = TrustPerMille(World, To, From);
+					for (FSimFact& M : Book)
+					{
+						if (!TlkSameAct(M, F)) { continue; }
+						const int32 C = M.Certainty();
+						TlkRecord(World, From, To, F, FactDay(Me, F), M, FactDay(Other, M), TlkOne, C, 1, EDistortion::None, ETalkOutcome::Denied, true);
+						if (TlkSeen(M, To) || C > T.SureOver) { TlkLearnLiar(World, To, From, C); }
+						else if (Trust * T.RelayPerMille / TlkOne > C) { M.SetTrust(C * (TlkOne - T.LoserPerMille) / TlkOne, M.Relays()); }
+						break;
+					}
+					continue;
+				}
+				else { ++World.TalkStats.Silences; continue; }
+				++World.TalkStats.Lies;
+				++Said;
+				F.SetTrust(TlkOne, 0);
+				TellFact(World, From, To, F, true);
+				continue;
+			}
+			++World.TalkStats.Truths;
+		}
+		bool bMay = TlkMaySay(World, Me, To, F, &Rely[I.bFromA ? 0 : 1]);
+		// Les oreilles autour : le seuil doit etre passe pour chacune.
+		for (int32 h = 0; h < Hearers.Num() && bMay && D.Sensitivity > 0; ++h) { bMay = Hearers[h] == A || Hearers[h] == B || TlkMaySay(World, Me, Hearers[h], F); }
+		if (!bMay) { ++World.TalkStats.Withheld; continue; }
+		TlkMarkTold(World, Key);
+		++Said;
+		TellFact(World, From, To, F);
+		Rely[0] = Rely[1] = -1;
+	}
+	// La terre : la croyance reste dans FSimHouseBelief. On n'en parle que l'annee ou il s'est passe quelque chose.
+	if (Said < MaxItems && RA->State.Home != RB->State.Home)
+	{
+		const FSimHouseBelief* BA = FindBelief(World, RA->State.Home);
+		const FSimHouseBelief* BB = FindBelief(World, RB->State.Home);
+		if (((BA && BA->YearFlags) || (BB && BB->YearFlags))
+			&& TlkMarkTold(World, TlkToldKey(FNpcId(FMath::Min(A.Value, B.Value)), FNpcId(FMath::Max(A.Value, B.Value)), EFactType::None, (uint32)(World.Now / SimTime::Year), 0)))
+		{
+			BeliefTalk(World, A, B);
+			++Said;
+		}
+	}
+	TlkApologise(World, A, B);
+	TlkApologise(World, B, A);
+	TlkPassEmotion(World, A, B);
+	TlkPassEmotion(World, B, A);
+	return Said;
+}
+
+void TalkOnEncounter(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
+{
+	if (!TalkOn(World)) { return; }
+	const FTalkRules& T = World.Talk;
+	const int32 L = (int32)Where.Value - 1;
+	TArray<FNpcId, TInlineAllocator<8>> Around;
+	if (Where.IsValid() && World.OccupantsOfLocation.IsValidIndex(L))
+	{
+		for (const FSimOccupant& O : World.OccupantsOfLocation[L])
+		{
+			if (O.Id == A || O.Id == B || !World.Population.IsValidIndex(O.Index)) { continue; }
+			const FNpcRecord& X = World.Population[O.Index];
+			// Le type d'activite compte : sans lui, celui qui reste sur place a faire autre chose etait temoin, sauf apres un chargement.
+			if (IsSharingPlace(X, Where, World.Now) && X.State.Activity.Arrive <= World.Now) { Around.Add(O.Id); }
+			if (Around.Num() >= World.Bond.MaxScan) { break; }
+		}
+	}
+	const FSimCourtship* C = World.Courtships.Num() > 0 ? FindCourtship(World, A) : nullptr;
+	if (C && (C->A == B || C->B == B) && C->Kind != (uint8)ECourtshipKind::Courting)
+	{
+		const EFactType Type = C->Kind == (uint8)ECourtshipKind::Affair ? EFactType::Affair : EFactType::UnrecognisedCouple;
+		const bool bNight = SimUtility::Daylight(World.Now % SimTime::Day) < 300;
+		for (const FNpcId& W : Around)
+		{
+			if (TlkDraw(World, 4, W.Value, MakeOpinionPairKey(A, B), (uint64)World.Now, 999) >= T.AffairSeenPerMille) { continue; }
+			FNpcId Who = A;
+			if (bNight && TlkDraw(World, 5, W.Value, MakeOpinionPairKey(A, B), (uint64)World.Now, 999) < T.NightMistakePerMille)
+			{
+				const FNpcId Other = TlkLookalike(World, A, W, FNpcId(), B.Value, (int32)(World.Now % 997));
+				if (Other.IsValid()) { Who = Other; }
+			}
+			++World.TalkStats.AffairsSeen;
+			WitnessFact(World, W, Type, Who, B.Value, bNight ? T.NightCertainty : 900);
+		}
+	}
+	// On voit que l'autre est malade.
+	if (World.Illnesses.Num() > 0)
+	{
+		const FNpcId Pair[2] = { A, B };
+		for (int32 i = 0; i < 2; ++i)
+		{
+			if (const FSimIllness* I = FindVisibleIllness(World, Pair[i])) { const uint32 Disease = I->Disease + 1u; WitnessFact(World, Pair[1 - i], EFactType::Sick, Pair[i], Disease); }
+		}
+	}
+	Converse(World, A, B, Where.IsValid() ? T.MaxItems : T.MaxItemsCrossing, Around);
+}
+
+void TalkVillageDay(FSimWorld& World)
+{
+	if (!TalkOn(World)) { return; }
+	const int32 Today = TlkToday(World);
+	// Une maladie qui vient de se declarer : la maison le voit.
+	const TArray<FSimIllness> Sick = World.Illnesses;
+	for (const FSimIllness& I : Sick)
+	{
+		const FNpcRecord* R = World.FindNpc(I.Npc);
+		const int32 Shown = I.StartMinute + World.Health.Diseases[I.Disease].IncubationDays * 24 * 60, Now = (int32)(World.Now / 60);
+		if (R && Now >= Shown && Now - Shown < 24 * 60) { WitnessHome(World, R->State.Home, EFactType::Sick, I.Npc, I.Disease + 1u); }
+	}
+	if (SimCalendar::ToDate(World.Now).DayOfMonth != 1) { return; }
+	World.Told.RemoveAll([&World, Today](const FSimTold& X) { return Today - X.Day > World.Talk.ToldDays; });
+	World.Pardons.RemoveAll([&World](const FSimPardon& P)
+	{
+		const FNpcRecord* H = World.FindNpc(P.Holder);
+		const FNpcRecord* X = World.FindNpc(P.Target);
+		return !H || !X || !H->State.bAlive || !X->State.bAlive;
+	});
+	RebuildTalkDerived(World);
+}
+
+// =====================================================================
+//  Pardonner
+// =====================================================================
+int32 PardonOf(const FSimWorld& World, FNpcId Holder, FNpcId Target)
+{
+	const int32 At = TlkPardonIndex(World, Holder, Target);
+	return At != INDEX_NONE ? World.Pardons[At].PerMille : 0;
+}
+
+void Forgive(FSimWorld& World, FNpcId Holder, FNpcId Target, int32 PerMille)
+{
+	if (!TalkOn(World) || PerMille <= 0 || Holder == Target) { return; }
+	bool bGrudge = false, bMurder = false;
+	for (const FSimFact& F : FactsOf(World, Holder))
+	{
+		if (FactDef(F.Type).Opinion < 0 && TlkDid(F, Target)) { bGrudge = true; bMurder |= F.Type == EFactType::Killed; }
+	}
+	const TArray<int32>* Lines = World.OpinionsByPair.Find(MakeOpinionPairKey(Holder, Target));
+	if (Lines) { for (const int32 P : *Lines) { bGrudge |= World.Opinions[P].BaseValue < 0 && !World.Opinions[P].IsExpired(World.Now); } }
+	if (!bGrudge) { return; }
+	if (bMurder) { PerMille /= FMath::Max(1, World.Talk.ForgiveMurderDivisor); }
+	if (Lines)
+	{
+		for (const int32 P : *Lines)
+		{
+			FOpinionModifier& M = World.Opinions[P];
+			if (M.BaseValue < 0) { M.BaseValue = (int16)(M.BaseValue - M.BaseValue * PerMille / TlkOne); }
+		}
+	}
+	FSimPardon& Row = TlkPardonRow(World, Holder, Target);
+	Row.PerMille = (uint16)FMath::Min(TlkOne, Row.PerMille + (TlkOne - Row.PerMille) * PerMille / TlkOne);
+	++World.TalkStats.Forgiven;
+}
+
+// =====================================================================
+//  Derive, verification, debug, sauvegarde
+// =====================================================================
+void RebuildTalkDerived(FSimWorld& World)
+{
+	World.ToldKeys.Reset();
+	for (const FSimTold& T : World.Told) { World.ToldKeys.Add(T.Key); }
+	World.FactMask.Reset();
+	for (int32 i = 0; i < World.Facts.Num(); ++i) { TlkRefreshMask(World, i); }
+}
+
+bool ValidateTalk(const FSimWorld& World, FString& OutError)
+{
+	if (World.Facts.Num() > World.Population.Num()) { OutError = TEXT("Plus de carnets que d'habitants"); return false; }
+	for (int32 i = 0; i < World.Facts.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (World.Facts[i].Num() > World.Talk.MaxFacts) { OutError = FString::Printf(TEXT("Carnet de %u : %d faits"), R.Identity.Id.Value, World.Facts[i].Num()); return false; }
+		for (const FSimFact& F : World.Facts[i])
+		{
+			const bool bSelf = F.Source == R.Identity.Id;
+			if (F.Type == EFactType::None || (int32)F.Type >= (int32)EFactType::Count || !World.FindNpc(F.Subject) || !World.FindNpc(F.Source) || F.Certainty() == 0
+				|| (!bSelf && F.Relays() == 0) || FactDay(R, F) > TlkToday(World) + 1)
+			{
+				OutError = FString::Printf(TEXT("Carnet de %u : fait %d sans sens (sujet %u, source %u, certitude %d, relais %d)"), R.Identity.Id.Value, (int32)F.Type, F.Subject.Value, F.Source.Value, F.Certainty(), F.Relays());
+				return false;
+			}
+		}
+	}
+	for (int32 i = 1; i < World.Pardons.Num(); ++i) { if (TlkPardonKey(World.Pardons[i - 1]) >= TlkPardonKey(World.Pardons[i])) { OutError = TEXT("Pardons mal tries"); return false; } }
+	return true;
+}
+
+FString DescribeTalk(const FSimWorld& World)
+{
+	const FTalkStats& S = World.TalkStats;
+	int64 Facts = 0;
+	int32 Full = 0, Holders = 0;
+	for (const TArray<FSimFact>& B : World.Facts) { Facts += B.Num(); Holders += B.Num() > 0 ? 1 : 0; Full += B.Num() >= World.Talk.MaxFacts ? 1 : 0; }
+	FString Text = FString::Printf(TEXT("Paroles : %lld conversations, %lld nouvelles dites, %lld tues ; deformees %lld, confirmees %lld, echos %lld ; %lld faits chez %d habitants (%d carnets pleins), %d octets par habitant"),
+		(long long)S.Talks, (long long)S.Told, (long long)S.Withheld, (long long)S.Distorted, (long long)S.Confirmed, (long long)S.Echoes, (long long)Facts, Holders, Full,
+		Holders > 0 ? (int32)(Facts * sizeof(FSimFact) / Holders) : 0);
+	for (int32 t = 1; t < (int32)EFactType::Count; ++t)
+	{
+		if (S.BornByType[t] > 0) { Text += FString::Printf(TEXT("\n  %s : vu %lld, dit %lld"), TlkDefs[t].Name, (long long)S.BornByType[t], (long long)S.ToldByType[t]); }
+	}
+	Text += FString::Printf(TEXT("\n  Sa propre faute : avouee %d, tue %d, mensonges %d (embellir %d, accuser %d, nier %d) ; menteurs decouverts %d"),
+		S.Truths, S.Silences, S.Lies, S.Embellished, S.Accused, S.Denied, S.LiarsFound);
+	Text += FString::Printf(TEXT("\n  Liaisons : %d commencees, %d finies (%lld pour mille des couples par an), vues %d fois ; conjoints au courant %d, dont a tort %d"),
+		S.Affairs, S.AffairsEnded, S.CoupleMonths > 0 ? (long long)(12000 * (int64)S.Affairs / S.CoupleMonths) : 0ll, S.AffairsSeen, S.SpousesTold, S.FalseJealousy);
+	Text += FString::Printf(TEXT("\n  Tentations (personnes x mois) : %lld mal maries, %lld attires, %lld estimes en retour, %lld passent les freins ; meilleure estime mutuelle %d"),
+		(long long)S.Temptation[0], (long long)S.Temptation[1], (long long)S.Temptation[2], (long long)S.Temptation[3], S.TemptationBest);
+	Text += FString::Printf(TEXT("\n  Rancunes de famille apprises %d ; pardons %d ; excuses %d, acceptees %d ; coupables designes de la maladie %d"), S.Grudges, S.Forgiven, S.Apologies, S.Accepted, S.Culprits);
+	return Text;
+}
+
+// La verite a cote, quand la simulation la connait : pour la fiche de debug SEULEMENT.
+static FString TlkTruth(const FSimWorld& World, const FSimFact& F)
+{
+	if (F.Type == EFactType::Affair || F.Type == EFactType::UnrecognisedCouple)
+	{
+		const FSimCourtship* C = FindCourtship(World, F.Subject);
+		return C && (C->A.Value == F.Object || C->B.Value == F.Object) && C->Kind != (uint8)ECourtshipKind::Courting ? TEXT("vrai en ce moment") : TEXT("rien de tel en ce moment");
+	}
+	if (F.Type == EFactType::Sick) { return FindVisibleIllness(World, F.Subject) ? TEXT("vrai") : TEXT("gueri, mort ou faux"); }
+	if (F.Type == EFactType::Death) { const FNpcRecord* R = World.FindNpc(F.Subject); return R && R->State.bAlive ? TEXT("FAUX, il vit") : TEXT("vrai"); }
+	if (F.Type == EFactType::Marriage)
+	{
+		const FNpcRecord* R = World.FindNpc(F.Subject);
+		return R && R->State.Spouse.Value == F.Object ? TEXT("vrai") : TEXT("plus maries, ou FAUX");
+	}
+	if (F.Type == EFactType::BroughtSickness) { return TEXT("une croyance"); }
+	const FSimFact* Own = FindFact(World, F.Subject, F.Type, F.Subject, F.Object);
+	return Own && Own->Source == F.Subject ? TEXT("vrai, il le sait lui-meme") : TEXT("aucune trace chez lui");
+}
+
+FString FormatFact(const FSimWorld& World, const FNpcRecord& Holder, const FSimFact& F)
+{
+	const int32 Day = FactDay(Holder, F);
+	FString What = F.Type == EFactType::DugHole ? FString::Printf(TEXT(" (%d m, %d m)"), UnpackFactCell(F.Object).X, UnpackFactCell(F.Object).Y)
+		: F.Type == EFactType::Sick || F.Type == EFactType::BroughtSickness ? FString::Printf(TEXT(" (%s)"), World.Health.Diseases.IsValidIndex((int32)F.Object - 1) ? World.Health.Diseases[F.Object - 1].Name : TEXT("?"))
+		: F.Object != 0 && F.Type != EFactType::AteSeeds ? FString::Printf(TEXT(" %u"), F.Object) : FString();
+	return FString::Printf(TEXT("%u %s%s, an %d jour %d ; %s ; certitude %d, relais %d ; %s"), F.Subject.Value, FactDef(F.Type).Name, *What,
+		Day / SimCalendar::DaysPerYear, Day % SimCalendar::DaysPerYear, TlkSeen(F, Holder.Identity.Id) ? TEXT("il l'a vu") : F.Source == Holder.Identity.Id ? TEXT("il le suppose") : *FString::Printf(TEXT("dit par %u"), F.Source.Value),
+		F.Certainty(), F.Relays(), *TlkTruth(World, F));
+}
+
+FString FormatTalkSheet(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	const TConstArrayView<FSimFact> Book = FactsOf(World, Id);
+	FString Text = FString::Printf(TEXT("  Ce qu'il sait : %d faits"), Book.Num());
+	if (R) { for (const FSimFact& F : Book) { Text += TEXT("\n    ") + FormatFact(World, *R, F); } }
+	return Text;
+}
+
+FString FormatRumour(const FSimWorld& World, EFactType Type, FNpcId Subject, uint32 Object)
+{
+	FString Text = FString::Printf(TEXT("Rumeur : %u %s %u"), Subject.Value, FactDef(Type).Name, Object);
+	TArray<const FNpcRecord*> Holders;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && FindFact(World, R.Identity.Id, Type, Subject, Object)) { Holders.Add(&R); } }
+	TSet<uint32> Done;
+	// Parcours en profondeur depuis les temoins ; un porteur dont la source a oublie part d'une racine.
+	TFunction<void(const FNpcRecord&, int32)> Print = [&](const FNpcRecord& R, int32 Depth)
+	{
+		if (Done.Contains(R.Identity.Id.Value)) { return; }
+		Done.Add(R.Identity.Id.Value);
+		Text += TEXT("\n  ") + FString::ChrN(2 * FMath::Min(Depth, 20), TEXT(' ')) + FString::Printf(TEXT("%u : "), R.Identity.Id.Value) + FormatFact(World, R, *FindFact(World, R.Identity.Id, Type, Subject, Object));
+		for (const FNpcRecord* O : Holders) { if (FindFact(World, O->Identity.Id, Type, Subject, Object)->Source == R.Identity.Id) { Print(*O, Depth + 1); } }
+	};
+	for (const FNpcRecord* R : Holders) { if (FindFact(World, R->Identity.Id, Type, Subject, Object)->Source == R->Identity.Id) { Print(*R, 0); } }
+	for (const FNpcRecord* R : Holders) { Print(*R, 0); }
+	int32 Shown = 0;
+	for (const FSimTalkRecord& L : World.TalkLog)
+	{
+		if (L.Type != Type || L.Distortion == EDistortion::None || (L.SaidSubject != Subject && L.HeardSubject != Subject) || ++Shown > 20) { continue; }
+		Text += FString::Printf(TEXT("\n  deforme par %u en parlant a %u : (%u, %u, jour %d) devient (%u, %u, jour %d)"), L.From.Value, L.To.Value, L.SaidSubject.Value, L.SaidObject, L.SaidDay, L.HeardSubject.Value, L.HeardObject, L.HeardDay);
+	}
+	return Text + FString::Printf(TEXT("\n  %d porteurs"), Holders.Num());
+}
+
+FString ListRumours(const FSimWorld& World, int32 Max)
+{
+	struct FRow { EFactType Type; uint32 Subject; uint32 Object; int32 Count; int32 Relays; };
+	TArray<FRow> Rows;
+	TMap<uint64, int32> At;                                          // recherche seulement
+	for (int32 i = 0; i < World.Facts.Num(); ++i)
+	{
+		for (const FSimFact& F : World.Facts[i])
+		{
+			const uint64 Key = SimSeed::Combine(((uint64)F.Subject.Value << 32) | F.Object, (uint64)F.Type);
+			int32* Found = At.Find(Key);
+			if (!Found) { Found = &At.Add(Key, Rows.Add({ F.Type, F.Subject.Value, F.Object, 0, 0 })); }
+			++Rows[*Found].Count;
+			Rows[*Found].Relays = FMath::Max(Rows[*Found].Relays, F.Relays());
+		}
+	}
+	Rows.StableSort([](const FRow& A, const FRow& B) { return A.Count > B.Count; });
+	FString Text = TEXT("Ce qui se raconte (VoxelAI.Rumour type sujet objet pour l'arbre) :");
+	for (int32 i = 0; i < FMath::Min(Max, Rows.Num()); ++i)
+	{
+		Text += FString::Printf(TEXT("\n  %d %u %u : « %s », %d porteurs, jusqu'a %d relais"), (int32)Rows[i].Type, Rows[i].Subject, Rows[i].Object, FactDef(Rows[i].Type).Name, Rows[i].Count, Rows[i].Relays);
+	}
+	return Text;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimFact& F)
+{
+	Ar << F.Subject; Ar << F.Object; Ar << F.Source; Ar << F.DayFromBirth; Ar << F.Type; Ar << F.Trust;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimPardon& P)
+{
+	Ar << P.Holder; Ar << P.Target; Ar << P.PerMille; Ar << P.bApologised;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimTold& T)
+{
+	Ar << T.Key; Ar << T.Day;
+	return Ar;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

On évite la maison dont on **sait** qu'elle est malade, et la personne que l'on méprise.

```diff
--- avant
+++ apres
@@ -272,5 +272,5 @@
 	const FSimProject* Court = Mind ? FindProject(*Mind, EProjectType::Courtship) : nullptr;   // phase 8 : la personne qu'il frequente passe d'abord
 	if (const FSimProject* Visit = Court ? Court : Mind ? FindProject(*Mind, EProjectType::VisitFamily) : nullptr;
-		Visit && !IsSickHome(World, Visit->Target))       // phase 8 : on evite la maison d'un malade
+		Visit && !(TalkOn(World) ? KnowsSickHome(World, R, Visit->Target) : IsSickHome(World, Visit->Target)))       // phase 8 : on evite la maison d'un malade
 	{
 		const int32 C[] = {
@@ -291,4 +291,5 @@
 		UtilApply(O, EScoreTerm::Sociability, PersonalityWeight(P[(int32)EPersonalityAxis::Sociability]));
 		if (Court) { UtilApply(O, EScoreTerm::Bond, One + World.Couple.VisitBonus); }
+		if (const int32 W = ContemptPerMille(World, R, Visit->Target); W != One) { UtilApply(O, EScoreTerm::Emotion, W); }
 	}
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

Version 13. Naissances et morts deviennent des nouvelles.

```diff
--- avant
+++ apres
@@ -37,4 +37,5 @@
 		SimWorldCouple = 11,                                  // + services, frequentations, dots, couples en difficulte, choix
 		SimWorldFamily = 12,                                  // + maladies, immunites, naissances repoussees, filiations, gardiens, apprentis, heritages
+		SimWorldTalk = 13,                                    // + carnets de faits, pardons, ce qui a ete dit
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -202,4 +203,5 @@
 			}
 		}
+		TalkOnDeath(W, DeadId);                                   // phase 8 : la maison et la famille le savent ; il emporte ses secrets
 		CoupleOnDeath(W, DeadId, SpouseId);                       // phase 8 : fin d'une frequentation, veuvage
 		HealthOnDeath(W, DeadId);
@@ -308,4 +310,5 @@
 		}
 		EmotionOnBirth(W, Id);                                     // apres tout le reste : une rupture d'un parent ne touche plus Population
+		TalkOnBirth(W, Id, MotherId, FatherId);                    // phase 8 : la nouvelle
 		FamilyAfterBirth(W, Id);                                   // phase 8 : filiation, risque de la mere
 	}
@@ -328,16 +331,4 @@
 //  API
 // =====================================================================
-FNpcRecord* FSimWorld::FindNpc(FNpcId Id)
-{
-	const int32* Index = IndexById.Find(Id.Value);
-	return Index ? &Population[*Index] : nullptr;                  // pointeur DANS le tableau : invalide apres un Add
-}
-
-const FNpcRecord* FSimWorld::FindNpc(FNpcId Id) const
-{
-	const int32* Index = IndexById.Find(Id.Value);
-	return Index ? &Population[*Index] : nullptr;
-}
-
 void RebuildIndex(FSimWorld& World)
 {
@@ -387,4 +378,5 @@
 	World.Health = Config.Health;
 	World.Family = Config.Family;
+	World.Talk = Config.Talk;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
@@ -482,4 +474,5 @@
 	AddMemory(W, PartnerId, MarriageEntry, EMemoryRelation::Self, S.MarriageImportance, SimYears(S.MarriageFadeYears));
 	EmotionOnMarriage(W, SeekerId, PartnerId);
+	TalkOnMarriage(W, SeekerId, PartnerId);
 }
 
@@ -769,4 +762,18 @@
 		World.OrphansAlone.Empty();
 		World.Inheritances.Empty();
+	}
+
+	// --- Version 13 : ce que l'on sait. Plus ancien : des carnets vides, qui se rempliront. ---
+	if (Version >= SimWorldTalk)
+	{
+		Ar << World.Facts;
+		Ar << World.Pardons;
+		Ar << World.Told;
+	}
+	else if (Ar.IsLoading())
+	{
+		World.Facts.Empty();
+		World.Pardons.Empty();
+		World.Told.Empty();
 	}
 
@@ -825,4 +832,5 @@
 		RebuildBondDerived(World);                                 // phase 8 : liens, occupants des lieux, voisins, trajets
 		RebuildCoupleDerived(World);                               // phase 8 : services par proprietaire, index des ages
+		RebuildTalkDerived(World);                                 // phase 8 : ce qui a deja ete dit
 		if (Version < SimWorldSocial)
 		{
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

**Test existant modifié.** Les octets vides de la partie.

```diff
--- avant
+++ apres
@@ -685,5 +685,5 @@
 	// Une sauvegarde de version 8 (phase 6). L'archive impose la derniere version a l'ecriture : on la fabrique a la main.
 	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls), puis les
-	// quinze tableaux vides de la phase 8 (60 octets) : on retire les 92 et on ecrit 8 a la place du numero de version (apres le nombre magique).
+	// dix-huit tableaux vides de la phase 8 (72 octets) : on retire les 104 et on ecrit 8 a la place du numero de version (apres le nombre magique).
 	FSimWorld P6;
 	EmoTestMakeWorld(P6, 82, 20, false);
@@ -694,8 +694,8 @@
 		TestTrue(TEXT("sauvegarde phase 6"), SerializeSimWorld(Writer, P6));
 	}
-	bool bZeros = Bytes.Num() > 92;
-	for (int32 i = Bytes.Num() - 92; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
+	bool bZeros = Bytes.Num() > 104;
+	for (int32 i = Bytes.Num() - 104; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
 	if (!TestTrue(TEXT("les blocs des phases 7 et 8 sont vides et a la fin"), bZeros)) { return false; }
-	Bytes.SetNum(Bytes.Num() - 92);
+	Bytes.SetNum(Bytes.Num() - 104);
 	const int32 V8 = 8;
 	FMemory::Memcpy(Bytes.GetData() + 4, &V8, sizeof(int32));
```

### `Source/VoxelAISimulationModule/Private/Test/SimFamilyTest.cpp` (modifié)

Le test des trois générations suit maintenant une rancune transmise, sur neuf villages au lieu de trois (section 8).

```diff
--- avant
+++ apres
@@ -9,4 +9,5 @@
 #include "Sim/SimHealth.h"
 #include "Sim/SimBond.h"
+#include "Sim/SimTalk.h"
 
 #if WITH_DEV_AUTOMATION_TESTS
@@ -191,13 +192,18 @@
 bool FSimFamilyGenerationsTest::RunTest(const FString& Parameters)
 {
-	for (int32 Custom = 0; Custom < 3; ++Custom)
-	{
+	// Une rancune qui traverse trois generations est rare, et depend de qui herite de quoi : environ un village sur trois en
+	// soixante ans (mesure sur les graines 60 a 65). Trois graines fixees d'avance, trois coutumes : neuf villages.
+	int32 Grudges = 0;
+	for (int32 Run = 0; Run < 9; ++Run)
+	{
+		const uint64 Seed = 60 + Run / 3;
+		const int32 Custom = Run % 3;
 		FSimWorld World;
-		FamTestMakeWorld(World, 60, 25, [Custom](FSimWorldConfig& C) { C.Family.Custom = Custom; });
+		FamTestMakeWorld(World, Seed, 25, [Custom](FSimWorldConfig& C) { C.Family.Custom = Custom; C.Talk.bRecordTalks = true; C.Talk.RecordMax = 20000000; });
 		const FSimTime Start = World.Now;
 		for (int32 Year = 0; Year < 60; ++Year)
 		{
 			AdvanceSimTo(World, World.Now + SimTime::Year);
-			if (!FamTestSound(*this, World, *FString::Printf(TEXT("coutume %d, an %d"), Custom, Year + 1))) { return false; }
+			if (!FamTestSound(*this, World, *FString::Printf(TEXT("graine %d, coutume %d, an %d"), (int32)Seed, Custom, Year + 1))) { return false; }
 		}
 		int32 Weddings = 0;
@@ -216,5 +222,29 @@
 		TestTrue(TEXT("le village vit encore"), FamTestLiving(World) > 40);
 		TestTrue(TEXT("des noces, des heritages"), Weddings > 10 && World.FamilyStats.Inheritances > 5);
-	}
+		// Phase 8C : une rancune de famille, du grand-parent au parent, puis du parent a l'enfant. Rien n'est plante a la main.
+		auto IsParent = [&World](FNpcId Parent, FNpcId Child) { const FNpcRecord* R = World.FindNpc(Child); return R && (R->Identity.Father == Parent || R->Identity.Mother == Parent); };
+		TArray<const FSimTalkRecord*> FromParent;
+		int32 Here = 0;
+		for (const FSimTalkRecord& L : World.TalkLog)
+		{
+			if (!FactDef(L.Type).bFamilyOnly || L.Outcome != ETalkOutcome::Learned || !IsParent(L.From, L.To) || L.HeardObject == L.To.Value) { continue; }
+			for (const FSimTalkRecord* Before : FromParent)
+			{
+				if (Before->To != L.From || Before->Type != L.Type || Before->HeardSubject != L.SaidSubject || Before->HeardObject != L.SaidObject) { continue; }
+				// Le parent a pu en avoir confirmation ailleurs entre-temps : on compare ce qu'il DIT a ce que l'enfant retient.
+				if (L.HeardCertainty >= L.SaidCertainty) { AddError(TEXT("la rancune grandit en passant")); return false; }
+				if (++Here == 1)
+				{
+					AddInfo(FString::Printf(TEXT("Rancune de trois generations : %u (grand-parent) dit a %u (%d pour mille), qui dit a %u (%d pour mille), %d ans plus tard : « %u %s %u »"),
+						Before->From.Value, Before->To.Value, (int32)Before->HeardCertainty, L.To.Value, (int32)L.HeardCertainty, (L.Minute - Before->Minute) / (365 * 24 * 60), L.HeardSubject.Value, FactDef(L.Type).Name, L.HeardObject));
+				}
+				break;
+			}
+			FromParent.Add(&L);
+		}
+		AddInfo(FString::Printf(TEXT("Coutume %d : %d rancunes dites par un parent, %d arrivees jusqu'au petit-enfant\n%s"), Custom, FromParent.Num(), Here, *DescribeTalk(World)));
+		Grudges += Here;
+	}
+	TestTrue(TEXT("une rancune se retrouve chez un petit-enfant"), Grudges > 0);
 	return true;
 }
```

### `Source/VoxelAISimulationModule/Private/Test/SimTalkTest.cpp` (nouveau fichier)

Les tests de la partie.

```diff
--- avant
+++ apres
@@ -0,0 +1,549 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryWriter.h"
+#include "Serialization/MemoryReader.h"
+#include "Catalog/SimCatalog.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimPlayers.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// =====================================================================
+//  Tests de la phase 8C : ce que l'on sait, ce que l'on dit.
+// =====================================================================
+namespace
+{
+	// Noms prefixes "TlkTest" : uniques dans le build unity.
+	void TlkTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 12;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 40 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Health.bPlagueArrives = false;
+		Config.Talk.bRecordTalks = true;
+		Config.Talk.RecordMax = 5000000;
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	bool TlkTestAdult(const FSimWorld& World, const FNpcRecord& R) { return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 18; }
+
+	// Les N premiers adultes de maisons differentes, sans parente.
+	TArray<FNpcId> TlkTestStrangers(const FSimWorld& World, int32 N)
+	{
+		TArray<FNpcId> Out;
+		TArray<uint32> Homes;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (Out.Num() >= N || !TlkTestAdult(World, R) || Homes.Contains(R.State.Home.Value)) { continue; }
+			bool bFar = true;
+			for (const FNpcId& O : Out) { bFar &= !AreNearKin(World, R, *World.FindNpc(O)); }
+			if (!bFar) { continue; }
+			Homes.Add(R.State.Home.Value);
+			Out.Add(R.Identity.Id);
+		}
+		return Out;
+	}
+
+	void TlkTestLike(FSimWorld& World, FNpcId A, FNpcId B, int32 Value)
+	{
+		const int32 Delta = Value - GetOpinion(World, A, B, World.Now);
+		MergeOpinion(World, A, B, EOpinionReason::FamilyAlliance, Delta, Delta, 200 * SimTime::Year);
+	}
+
+	bool TlkTestSound(FAutomationTestBase& Test, const FSimWorld& World, const TCHAR* When)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		if (!bOk) { Test.AddError(FString::Printf(TEXT("%s : %s"), When, *Error)); }
+		return bOk;
+	}
+
+	FSimFact TlkTestFact(const FSimWorld& World, FNpcId Holder, EFactType Type, FNpcId Subject, uint32 Object)
+	{
+		const FSimFact* F = FindFact(World, Holder, Type, Subject, Object);
+		return F ? *F : FSimFact();
+	}
+}
+
+// ---------------- BLOQUANT : le trajet d'une rumeur ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkRumourTest, "VoxelSim.Talk.RumourPath",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkRumourTest::RunTest(const FString& Parameters)
+{
+	int32 Relayed = 0, Changed = 0;
+	for (uint64 Seed = 1; Seed <= 5; ++Seed)
+	{
+		FSimWorld World;
+		TlkTestMakeWorld(World, Seed, 60);
+		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+		// Un seul temoin voit un trou, creuse par un habitant.
+		const TArray<FNpcId> S = TlkTestStrangers(World, 2);
+		if (!TestEqual(TEXT("deux inconnus"), S.Num(), 2)) { return false; }
+		const FNpcId Witness = S[0], Digger = S[1];
+		const uint32 Cell = PackFactCell(FIntPoint(100, -340));
+		World.TalkLog.Reset();
+		const int32 Start = (int32)(World.Now / 60);
+		WitnessFact(World, Witness, EFactType::DugHole, Digger, Cell);
+		int32 Adults = 0, HalfDay = -1;
+		for (const FNpcRecord& R : World.Population) { Adults += TlkTestAdult(World, R) ? 1 : 0; }
+		for (int32 Day = 1; Day <= 60; ++Day)
+		{
+			AdvanceSimTo(World, World.Now + SimTime::Day);
+			int32 Know = 0;
+			for (const FNpcRecord& R : World.Population)
+			{
+				bool bKnows = false;
+				for (const FSimFact& F : FactsOf(World, R.Identity.Id)) { bKnows |= F.Type == EFactType::DugHole; }
+				Know += bKnows && TlkTestAdult(World, R) ? 1 : 0;
+			}
+			if (HalfDay < 0 && Know * 2 >= Adults) { HalfDay = Day; }
+		}
+
+		// Tout se verifie sur le journal : qui savait quoi, et depuis quand.
+		TMap<uint32, int32> Since;                                   // porteur -> minute ou il l'a su
+		int32 Roots = 0, Holders = 0;
+		for (const FSimTalkRecord& L : World.TalkLog)
+		{
+			if (L.SaidType != L.Type) { AddError(TEXT("l'acte a change")); return false; }
+			if (L.Type != EFactType::DugHole) { continue; }
+			if (L.Outcome == ETalkOutcome::Witnessed) { ++Roots; Since.Add(L.To.Value, L.Minute); continue; }
+			++Relayed;
+			const int32* From = Since.Find(L.From.Value);
+			if (!From || *From > L.Minute) { AddError(FString::Printf(TEXT("%u en parle sans l'avoir su"), L.From.Value)); return false; }
+			const int32 Diff = (L.SaidSubject != L.HeardSubject ? 1 : 0) + (L.SaidObject != L.HeardObject ? 1 : 0) + (L.SaidDay != L.HeardDay ? 1 : 0);
+			if (Diff != (L.Distortion == EDistortion::None ? 0 : 1)) { AddError(FString::Printf(TEXT("%d details changes, deformation %d"), Diff, (int32)L.Distortion)); return false; }
+			Changed += Diff;
+			if (L.Outcome == ETalkOutcome::Learned || L.Outcome == ETalkOutcome::Doubted)
+			{
+				if (L.HeardCertainty > L.SaidCertainty) { AddError(TEXT("la certitude monte par un simple relais")); return false; }
+				if (!Since.Contains(L.To.Value)) { Since.Add(L.To.Value, L.Minute); }
+			}
+		}
+		TestEqual(TEXT("un seul temoin"), Roots, 1);
+		// Chaque porteur remonte au temoin, sans boucle.
+		for (const FNpcRecord& R : World.Population)
+		{
+			for (const FSimFact& F : FactsOf(World, R.Identity.Id))
+			{
+				if (F.Type != EFactType::DugHole) { continue; }
+				++Holders;
+				FNpcId At = R.Identity.Id;
+				int32 Time = MAX_int32, Hops = 0;
+				while (At != Witness && Hops <= World.Population.Num())
+				{
+					// La premiere fois qu'il l'a su : de quelqu'un qui le savait avant lui.
+					const FSimTalkRecord* First = World.TalkLog.FindByPredicate([At](const FSimTalkRecord& L)
+						{ return L.To == At && L.Type == EFactType::DugHole && (L.Outcome == ETalkOutcome::Learned || L.Outcome == ETalkOutcome::Doubted); });
+					if (!First || First->Minute > Time || First->Minute < Start) { AddError(FString::Printf(TEXT("%u : chaine rompue"), At.Value)); return false; }
+					Time = First->Minute;
+					At = First->From;
+					++Hops;
+				}
+				if (At != Witness) { AddError(TEXT("une boucle")); return false; }
+			}
+		}
+		AddInfo(FString::Printf(TEXT("Graine %llu : %d adultes, %d faits portes apres 60 jours, la moitie du village au jour %d"), Seed, Adults, Holders, HalfDay));
+		TestTrue(TEXT("la nouvelle circule"), Holders > 5);
+		if (!TlkTestSound(*this, World, TEXT("apres la rumeur"))) { return false; }
+	}
+	AddInfo(FString::Printf(TEXT("%d relais, %d details changes (%d pour mille)"), Relayed, Changed, Changed * 1000 / FMath::Max(1, Relayed)));
+	TestTrue(TEXT("des details changent, pas trop"), Changed > 0 && Changed * 1000 / FMath::Max(1, Relayed) < 200);
+	return true;
+}
+
+// ---------------- BLOQUANT : le secret tient ----------------
+namespace
+{
+	struct FTlkTestSecret { FNpcId Cheater, Spouse, Lover, Friend; };
+
+	bool TlkTestSecretWorld(FSimWorld& World, uint64 Seed, bool bFriendKnows, bool bLoyal, FTlkTestSecret& Out)
+	{
+		TlkTestMakeWorld(World, Seed, 30);
+		World.Talk.AffairSeenPerMille = 0;                           // personne d'autre ne les verra
+		World.Talk.bAffairs = false;                                 // et aucune autre liaison ne commence
+		World.bRecordActionLog = true;
+		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
+			if (!S || !TlkTestAdult(World, R) || !TlkTestAdult(World, *S) || FindCourtship(World, R.Identity.Id)) { continue; }
+			Out.Cheater = R.Identity.Id;
+			Out.Spouse = S->Identity.Id;
+			break;
+		}
+		const FNpcRecord* C = World.FindNpc(Out.Cheater);
+		const FNpcRecord* S = World.FindNpc(Out.Spouse);
+		if (!C || !S) { return false; }
+		const TArray<int32>& Near = World.NeighboursOfLocation[(int32)C->State.Home.Value - 1];
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!TlkTestAdult(World, R) || R.State.Home == C->State.Home || AreNearKin(World, R, *C) || AreNearKin(World, R, *S) || FindCourtship(World, R.Identity.Id)) { continue; }
+			// L'ami : un voisin direct du couple. Il les croise souvent. L'amant : quelqu'un d'une autre maison.
+			if (!Out.Friend.IsValid() && Near.Contains((int32)R.State.Home.Value - 1)) { Out.Friend = R.Identity.Id; continue; }
+			if (!Out.Lover.IsValid() && R.Identity.Sex != C->Identity.Sex && !Near.Contains((int32)R.State.Home.Value - 1)) { Out.Lover = R.Identity.Id; }
+		}
+		if (!Out.Lover.IsValid() || !Out.Friend.IsValid()) { return false; }
+		TlkTestLike(World, Out.Cheater, Out.Lover, 80);
+		TlkTestLike(World, Out.Lover, Out.Cheater, 80);
+		TlkTestLike(World, Out.Friend, Out.Cheater, bLoyal ? 90 : -20);
+		TlkTestLike(World, Out.Friend, Out.Spouse, bLoyal ? 20 : 95);
+		TlkTestLike(World, Out.Spouse, Out.Friend, 60);
+		FSimCourtship Affair;
+		Affair.A = Out.Cheater;
+		Affair.B = Out.Lover;
+		Affair.StartDay = (int32)(World.Now / SimTime::Day);
+		Affair.Kind = (uint8)ECourtshipKind::Affair;
+		int32 At = 0;
+		while (At < World.Courtships.Num() && World.Courtships[At].A.Value < Affair.A.Value) { ++At; }
+		World.Courtships.Insert(Affair, At);
+		World.TalkLog.Reset();
+		World.ActionLog.Reset();
+		if (bFriendKnows) { WitnessFact(World, Out.Friend, EFactType::Affair, Out.Cheater, Out.Lover.Value); World.TalkLog.Reset(); }
+		return true;
+	}
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkSecretTest, "VoxelSim.Talk.SecretHolds",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkSecretTest::RunTest(const FString& Parameters)
+{
+	int32 Tried = 0, ToldByFriend = 0, Tellers = 0;
+	for (uint64 Seed = 1; Seed <= 6; ++Seed)
+	{
+		FTlkTestSecret S, S2, S3;
+		FSimWorld Loyal, Blank, Teller;
+		if (!TlkTestSecretWorld(Loyal, Seed, true, true, S) || !TlkTestSecretWorld(Blank, Seed, false, true, S2)) { continue; }
+		++Tried;
+		const FSimTime From = Loyal.Now;
+		TestTrue(TEXT("les deux mondes ont les memes acteurs"), S.Friend == S2.Friend && S.Spouse == S2.Spouse);
+		AdvanceSimTo(Loyal, From + SimTime::Year);
+		AdvanceSimTo(Blank, From + SimTime::Year);
+		TestTrue(TEXT("un ami loyal : le conjoint ne sait rien apres un an"), FindFact(Loyal, S.Spouse, EFactType::Affair, S.Cheater) == nullptr);
+		for (const FSimTalkRecord& L : Loyal.TalkLog) { if (L.To == S.Spouse && L.Type == EFactType::Affair) { AddError(FString::Printf(TEXT("graine %llu : %u en a parle au conjoint"), Seed, L.From.Value)); } }
+
+		// Avant le premier geste de l'ami, ou la premiere conversation, qui differe, tout le village fait les memes choix.
+		int32 Split = 0;
+		const int32 N = FMath::Min(Loyal.ActionLog.Num(), Blank.ActionLog.Num());
+		while (Split < N && Loyal.ActionLog[Split].Npc == Blank.ActionLog[Split].Npc && Loyal.ActionLog[Split].Activity == Blank.ActionLog[Split].Activity
+			&& Loyal.ActionLog[Split].Time == Blank.ActionLog[Split].Time) { ++Split; }
+		FSimTime TalkSplit = MAX_int64;
+		for (int32 i = 0; i < FMath::Min(Loyal.TalkLog.Num(), Blank.TalkLog.Num()); ++i)
+		{
+			const FSimTalkRecord& A = Loyal.TalkLog[i];
+			const FSimTalkRecord& B = Blank.TalkLog[i];
+			if (A.From != B.From || A.To != B.To || A.Type != B.Type || A.Minute != B.Minute || A.HeardCertainty != B.HeardCertainty) { TalkSplit = (FSimTime)FMath::Min(A.Minute, B.Minute) * 60; break; }
+		}
+		if (Split < N)
+		{
+			const FSimActionLogEntry& E = Loyal.ActionLog[Split];
+			const FSimActionLogEntry& G = Blank.ActionLog[Split];
+			const FSimTime When = FMath::Min(E.Time, G.Time);
+			AddInfo(FString::Printf(TEXT("Graine %llu : premier choix different par %u ou %u (ami %u, conjoint %u), %.1f jours apres ; premiere conversation differente : %.1f"), Seed, E.Npc.Value, G.Npc.Value,
+				S.Friend.Value, S.Spouse.Value, (double)(When - From) / SimTime::Day, TalkSplit == MAX_int64 ? -1.0 : (double)(TalkSplit - From) / SimTime::Day));
+			TestTrue(TEXT("rien ne change avant que l'ami agisse ou parle"), E.Npc == S.Friend || G.Npc == S.Friend || TalkSplit <= When);
+		}
+
+		// L'ami qui prefere nettement le conjoint finit par le lui dire.
+		if (!TlkTestSecretWorld(Teller, Seed, true, false, S3)) { continue; }
+		++Tellers;
+		// Il finit par le dire : on attend l'occasion, un an au plus.
+		const FSimTime Known = Teller.Now;
+		while (Teller.Now < Known + SimTime::Year && !FindFact(Teller, S3.Spouse, EFactType::Affair, S3.Cheater)) { AdvanceSimTo(Teller, Teller.Now + SimTime::Day); }
+		const FSimTalkRecord* Told = Teller.TalkLog.FindByPredicate([&S3](const FSimTalkRecord& L) { return L.To == S3.Spouse && L.Type == EFactType::Affair && L.Outcome == ETalkOutcome::Learned; });
+		if (Told)
+		{
+			TestTrue(TEXT("la source est cet ami"), Told->From == S3.Friend);
+			TestTrue(TEXT("le conjoint est jaloux"), EmotionLevel(Teller, *Teller.FindNpc(S3.Spouse), EEmotion::Jealousy) > 0);
+			AddInfo(FString::Printf(TEXT("Graine %llu : le conjoint l'apprend au jour %d, certitude %d"), Seed, (int32)((Teller.Now - Known) / SimTime::Day), (int32)Told->HeardCertainty));
+			++ToldByFriend;
+		}
+		else { AddInfo(FString::Printf(TEXT("Graine %llu : l'ami n'a rien dit en un an"), Seed)); }
+	}
+	AddInfo(FString::Printf(TEXT("%d villages essayes ; l'ami qui prefere le conjoint le lui dit dans %d cas sur %d"), Tried, ToldByFriend, Tellers));
+	TestTrue(TEXT("assez de villages"), Tried >= 4);
+	TestTrue(TEXT("l'ami du conjoint finit en general par parler"), ToldByFriend * 2 > Tellers);
+	return true;
+}
+
+// ---------------- Deux voisins ne font pas une certitude ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkEchoTest, "VoxelSim.Talk.NoEcho",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkEchoTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	TlkTestMakeWorld(World, 21, 30);
+	World.Talk.DistortPerMille = 0;
+	const TArray<FNpcId> P = TlkTestStrangers(World, 5);
+	if (!TestEqual(TEXT("cinq inconnus"), P.Num(), 5)) { return false; }
+	for (const FNpcId& A : P) { for (const FNpcId& B : P) { if (A != B) { TlkTestLike(World, A, B, 60); } } }
+	const EFactType Type = EFactType::RefusedHelp;
+	auto Pass = [&World, Type, &P](int32 From, int32 To) { const FSimFact F = TlkTestFact(World, P[From], Type, P[4], 0); return F.Type != EFactType::None && TellFact(World, P[From], P[To], F); };
+
+	const uint32 Asker = World.FindNpc(P[4])->State.Spouse.IsValid() ? World.FindNpc(P[4])->State.Spouse.Value : P[4].Value;
+	WitnessFact(World, P[0], Type, P[4], Asker);
+	TestTrue(TEXT("A le dit a B"), Pass(0, 1));
+	const int32 First = TlkTestFact(World, P[1], Type, P[4], 0).Certainty();
+	AddInfo(FString::Printf(TEXT("un fait vu, dit par un ami a 60 : certitude %d (le document donne 703)"), First));
+	TestTrue(TEXT("la formule : environ 703"), FMath::Abs(First - 703) <= 32);
+	for (int32 k = 0; k < 20; ++k) { Pass(1, 0); Pass(0, 1); Pass(1, 2); Pass(2, 1); Pass(2, 0); }
+	TestEqual(TEXT("B n'est pas plus sur apres vingt aller-retour"), TlkTestFact(World, P[1], Type, P[4], 0).Certainty(), First);
+	TestEqual(TEXT("A l'a vu : toujours 1000"), TlkTestFact(World, P[0], Type, P[4], 0).Certainty(), 1000);
+	const int32 Lone = TlkTestFact(World, P[2], Type, P[4], 0).Certainty();
+	TestTrue(TEXT("C, au deuxieme relais, est moins sur que B"), Lone > 0 && Lone < First);
+	// Une DEUXIEME source, elle, confirme. Sans jamais depasser 900.
+	WitnessFact(World, P[3], Type, P[4], Asker);
+	Pass(3, 1);
+	const int32 Two = TlkTestFact(World, P[1], Type, P[4], 0).Certainty();
+	AddInfo(FString::Printf(TEXT("deux sources : %d puis %d"), First, Two));
+	TestTrue(TEXT("deux sources se renforcent, 900 au plus"), Two > First && Two <= 912);
+	return true;
+}
+
+// ---------------- Un menteur decouvert perd la confiance ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkLiarTest, "VoxelSim.Talk.LiarLosesTrust",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkLiarTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	TlkTestMakeWorld(World, 22, 30);
+	World.Talk.DistortPerMille = 0;
+	const TArray<FNpcId> P = TlkTestStrangers(World, 4);
+	if (!TestEqual(TEXT("quatre inconnus"), P.Num(), 4)) { return false; }
+	const FNpcId Liar = P[0], Saw = P[1], Naive = P[2], Victim = P[3];
+	TlkTestLike(World, Saw, Liar, 40);
+	TlkTestLike(World, Naive, Liar, 40);
+	WitnessFact(World, Saw, EFactType::RefusedHelp, Liar, Victim.Value);
+	WitnessFact(World, Liar, EFactType::RefusedHelp, Liar, Victim.Value);
+	FSimFact Lie = TlkTestFact(World, Liar, EFactType::RefusedHelp, Liar, 0);
+	Lie.Type = EFactType::Helped;                                    // « moi ? je l'ai aide ! »
+	const int32 SawBefore = TrustPerMille(World, Saw, Liar), NaiveBefore = TrustPerMille(World, Naive, Liar);
+	TestTrue(TEXT("celui qui ne savait rien le croit"), TellFact(World, Liar, Naive, Lie, true) && FindFact(World, Naive, EFactType::Helped, Liar) != nullptr);
+	TestFalse(TEXT("celui qui a vu ne le croit pas"), TellFact(World, Liar, Saw, Lie, true));
+	TestTrue(TEXT("il sait maintenant que l'autre ment"), FindFact(World, Saw, EFactType::Lied, Liar) != nullptr);
+	TestTrue(TEXT("sa parole pese moins"), TrustPerMille(World, Saw, Liar) <= FMath::Max(World.Talk.TrustMin, SawBefore - World.Talk.LiarPenalty));
+	TestTrue(TEXT("rien ne dit au naif que c'est faux"), FindFact(World, Naive, EFactType::Lied, Liar) == nullptr && TrustPerMille(World, Naive, Liar) >= NaiveBefore);
+	// Et cela se sait : « il a menti » circule comme le reste.
+	TlkTestLike(World, Naive, Saw, 80);
+	TestTrue(TEXT("le temoin previent le naif"), TellFact(World, Saw, Naive, TlkTestFact(World, Saw, EFactType::Lied, Liar, 0)));
+	TestTrue(TEXT("le naif se mefie a son tour"), TrustPerMille(World, Naive, Liar) < NaiveBefore);
+	return TlkTestSound(*this, World, TEXT("apres le mensonge"));
+}
+
+// ---------------- Une fausse rumeur suffit a la jalousie ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkJealousyTest, "VoxelSim.Talk.FalseJealousy",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkJealousyTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	TlkTestMakeWorld(World, 23, 30);
+	World.Talk.DistortPerMille = 0;
+	FNpcId Spouse, Accused;
+	for (const FNpcRecord& R : World.Population)
+	{
+		const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
+		if (S && TlkTestAdult(World, R) && TlkTestAdult(World, *S)) { Spouse = R.Identity.Id; Accused = S->Identity.Id; break; }
+	}
+	if (!TestTrue(TEXT("un couple"), Spouse.IsValid())) { return false; }
+	FNpcId Other, Gossip;
+	for (const FNpcId& P : TlkTestStrangers(World, 8))
+	{
+		if (World.FindNpc(P)->State.Home == World.FindNpc(Spouse)->State.Home) { continue; }
+		if (!Other.IsValid()) { Other = P; } else if (!Gossip.IsValid()) { Gossip = P; }
+	}
+	if (!TestTrue(TEXT("les acteurs"), Gossip.IsValid())) { return false; }
+	TestTrue(TEXT("aucune liaison en verite"), FindCourtship(World, Accused) == nullptr);
+	TlkTestLike(World, Spouse, Gossip, 60);
+	const int32 Before = GetOpinion(World, Spouse, Accused, World.Now);
+	TestEqual(TEXT("pas jaloux"), EmotionLevel(World, *World.FindNpc(Spouse), EEmotion::Jealousy), 0);
+	WitnessFact(World, Gossip, EFactType::Affair, Accused, Other.Value, 600);   // il s'est trompe, la nuit
+	TellFact(World, Gossip, Spouse, TlkTestFact(World, Gossip, EFactType::Affair, Accused, 0));
+	const int32 Jealousy = EmotionLevel(World, *World.FindNpc(Spouse), EEmotion::Jealousy);
+	AddInfo(FString::Printf(TEXT("une fausse rumeur : jalousie %d, opinion %d -> %d"), Jealousy, Before, GetOpinion(World, Spouse, Accused, World.Now)));
+	TestTrue(TEXT("jaloux d'une chose fausse"), Jealousy > 200);
+	TestTrue(TEXT("et il en veut a son conjoint"), GetOpinion(World, Spouse, Accused, World.Now) < Before);
+	TestEqual(TEXT("compte comme une erreur"), World.TalkStats.FalseJealousy, 1);
+	return TlkTestSound(*this, World, TEXT("apres la rumeur"));
+}
+
+// ---------------- Une emotion recue ne repart jamais ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkEmotionTest, "VoxelSim.Talk.EmotionDoesNotLoop",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkEmotionTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	TlkTestMakeWorld(World, 24, 30);
+	const TArray<FNpcId> P = TlkTestStrangers(World, 3);
+	if (!TestEqual(TEXT("trois inconnus"), P.Num(), 3)) { return false; }
+	for (const FNpcId& A : P) { for (const FNpcId& B : P) { if (A != B) { TlkTestLike(World, A, B, 60); } } }
+	auto Level = [&World](FNpcId Id) { return EmotionLevel(World, *World.FindNpc(Id), EEmotion::Grief); };
+	AddFeeling(World, P[0], EEmotion::Grief, 900, EFeelingCause::Command, 0);
+	const int32 Sad = Level(P[0]);
+	Converse(World, P[0], P[1], 5);
+	const int32 Passed = Level(P[1]);
+	AddInfo(FString::Printf(TEXT("chagrin %d, l'ami qui ecoute : %d"), Sad, Passed));
+	TestTrue(TEXT("un cinquieme passe"), Passed > 0 && Passed <= Sad * World.Talk.PassEmotionPerMille / 1000 + 5);
+	for (int32 k = 0; k < 10; ++k) { Converse(World, P[0], P[1], 5); Converse(World, P[1], P[2], 5); Converse(World, P[2], P[0], 5); }
+	TestTrue(TEXT("dix conversations n'ajoutent rien a B"), Level(P[1]) <= Passed + 5);
+	TestTrue(TEXT("A n'est pas plus triste d'avoir parle"), Level(P[0]) <= Sad);
+	const FSimMoodRecord* C = FindMood(World, P[2]);
+	int32 FromB = 0;
+	if (C) { for (const FSimFeeling& F : C->Slots) { FromB += F.Peak > 0 && F.Cause == EFeelingCause::Talk && F.CauseId == P[1].Value ? 1 : 0; } }
+	TestEqual(TEXT("B ne retransmet rien a C"), FromB, 0);
+	return true;
+}
+
+// ---------------- Une rancune sur trois generations, pour une terre et pour un meurtre ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkGrudgeTest, "VoxelSim.Talk.Grudges",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkGrudgeTest::RunTest(const FString& Parameters)
+{
+	int32 Found = 0;
+	for (uint64 Seed = 1; Seed <= 12 && Found < 3; ++Seed)
+	{
+		FSimWorld World;
+		TlkTestMakeWorld(World, Seed, 40);
+		World.Talk.DistortPerMille = 0;
+		FNpcId Old, Parent, Child, Enemy;
+		for (const FNpcRecord& G : World.Population)
+		{
+			if (!IsSimulatedNpc(G) || G.GetAgeYears(World.Now) < 14 || Child.IsValid()) { continue; }
+			const FNpcId Parents[2] = { G.Identity.Father, G.Identity.Mother };
+			for (const FNpcId& P : Parents)
+			{
+				const FNpcRecord* RP = P.IsValid() ? World.FindNpc(P) : nullptr;
+				if (!RP || !IsSimulatedNpc(*RP)) { continue; }
+				const FNpcId Grand[2] = { RP->Identity.Father, RP->Identity.Mother };
+				for (const FNpcId& O : Grand)
+				{
+					const FNpcRecord* RO = O.IsValid() ? World.FindNpc(O) : nullptr;
+					if (RO && IsSimulatedNpc(*RO) && !Child.IsValid()) { Child = G.Identity.Id; Parent = P; Old = O; }
+				}
+			}
+		}
+		if (!Child.IsValid()) { continue; }
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (TlkTestAdult(World, R) && !Enemy.IsValid() && R.State.Home != World.FindNpc(Child)->State.Home && !AreNearKin(World, R, *World.FindNpc(Old))
+				&& !AreNearKin(World, R, *World.FindNpc(Parent)) && !AreNearKin(World, R, *World.FindNpc(Child))) { Enemy = R.Identity.Id; }
+		}
+		if (!Enemy.IsValid()) { continue; }
+		++Found;
+		FNpcId Victim;                                                // le meurtre, simule a la main
+		for (const FNpcRecord& R : World.Population) { if (!R.State.bAlive && !Victim.IsValid()) { Victim = R.Identity.Id; } }
+		const EFactType Acts[2] = { EFactType::TookLand, EFactType::Killed };
+		for (const EFactType Act : Acts)
+		{
+			const uint32 Object = Act == EFactType::Killed && Victim.IsValid() ? Victim.Value : Old.Value;
+			WitnessFact(World, Old, Act, Enemy, Object);
+			TellFact(World, Old, Parent, TlkTestFact(World, Old, Act, Enemy, 0));
+			TellFact(World, Parent, Child, TlkTestFact(World, Parent, Act, Enemy, 0));
+			const FSimFact FP = TlkTestFact(World, Parent, Act, Enemy, 0), FC = TlkTestFact(World, Child, Act, Enemy, 0);
+			const int32 RP = ReputationValue(World, *World.FindNpc(Parent), Enemy, World.Now), RC = ReputationValue(World, *World.FindNpc(Child), Enemy, World.Now);
+			AddInfo(FString::Printf(TEXT("Graine %llu, « %s » : certitude 1000, %d, %d ; reputation chez le parent %d, chez le petit-enfant %d (la seconde ligne compte les deux actes)"),
+				Seed, FactDef(Act).Name, FP.Certainty(), FC.Certainty(), RP, RC));
+			TestTrue(TEXT("elle passe"), FC.Type == Act);
+			TestTrue(TEXT("avec son trajet"), FP.Source == Old && FC.Source == Parent && FC.Relays() == 2);
+			TestTrue(TEXT("de plus en plus faible"), FP.Certainty() < 1000 && FC.Certainty() < FP.Certainty());
+			TestTrue(TEXT("le petit-enfant lui en veut, moins que le parent"), RC < 0 && RC >= RP);
+		}
+		// Pardonner : une part, jamais tout. Un meurtre trois fois moins vite.
+		const int32 Was = ReputationValue(World, *World.FindNpc(Parent), Enemy, World.Now);
+		Forgive(World, Parent, Enemy, World.Talk.ForgiveAlliance);
+		TestEqual(TEXT("un meurtre : 40 % / 3"), PardonOf(World, Parent, Enemy), World.Talk.ForgiveAlliance / 3);
+		TestTrue(TEXT("la rancune baisse"), ReputationValue(World, *World.FindNpc(Parent), Enemy, World.Now) >= Was);
+		WitnessFact(World, Parent, EFactType::AteSeeds, Enemy, World.FindNpc(Enemy)->State.Home.Value);
+		TestEqual(TEXT("un nouvel acte ravive tout"), PardonOf(World, Parent, Enemy), 0);
+		if (!TlkTestSound(*this, World, TEXT("apres les rancunes"))) { return false; }
+	}
+	TestTrue(TEXT("des familles de trois generations"), Found > 0);
+	return true;
+}
+
+// ---------------- Le trou d'un joueur : on accuse celui que l'on voit ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkHoleTest, "VoxelSim.Talk.PlayerHole",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkHoleTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	TlkTestMakeWorld(World, 25, 30);
+	AdvanceSimTo(World, World.Now + SimTime::Day - World.Now % SimTime::Day + 12 * SimTime::Hour);   // midi
+	const FNpcId Digger = RegisterPlayerCharacter(World, FGuid(1, 2, 3, 4), ENpcSex::Male);
+	const FNpcId Passer = RegisterPlayerCharacter(World, FGuid(5, 6, 7, 8), ENpcSex::Female);
+	FNpcId Witness;
+	for (const FNpcRecord& R : World.Population) { if (TlkTestAdult(World, R) && R.State.Activity.Type != ENpcActivity::Sleep && !Witness.IsValid()) { Witness = R.Identity.Id; } }
+	if (!TestTrue(TEXT("quelqu'un d'eveille"), Witness.IsValid())) { return false; }
+	const FIntPoint Me = NpcPositionMeters(World, *World.FindNpc(Witness), World.Now);
+	const FIntPoint Hole = Me + FIntPoint(30, 0);
+	TArray<FSimSeenPlayer> Players;
+	Players.Add({ Digger, Hole + FIntPoint(0, 70) });
+	TestEqual(TEXT("un joueur trop loin du trou : personne n'est accuse"), TalkOnHole(World, Hole, Players), 0);
+	Players[0].Meters = Hole + FIntPoint(3, 0);
+	Players.Add({ Passer, Hole + FIntPoint(-20, 0) });
+	const int32 Liked = GetOpinion(World, Witness, Digger, World.Now);
+	TestTrue(TEXT("on accuse"), TalkOnHole(World, Hole, Players) > 0);
+	const FSimFact F = TlkTestFact(World, Witness, EFactType::DugHole, Digger, PackFactCell(Hole));
+	TestTrue(TEXT("le plus proche du trou"), F.Type == EFactType::DugHole && FindFact(World, Witness, EFactType::DugHole, Passer) == nullptr);
+	TestTrue(TEXT("moins sur de loin"), F.Certainty() > 300 && F.Certainty() < 1000);
+	TestTrue(TEXT("son opinion du joueur baisse"), GetOpinion(World, Witness, Digger, World.Now) < Liked);
+	// Le vrai creuseur est parti : c'est le passant que l'on voit. Erreur voulue.
+	const FIntPoint Second = Me + FIntPoint(-60, 400);
+	Players.Reset();
+	Players.Add({ Passer, Second + FIntPoint(10, -30) });
+	World.Talk.HoleSightMeters = 1000;
+	TalkOnHole(World, Second, Players);
+	TestTrue(TEXT("on accuse le mauvais joueur"), FindFact(World, Witness, EFactType::DugHole, Passer) != nullptr);
+	return TlkTestSound(*this, World, TEXT("apres les trous"));
+}
+
+// ---------------- Eteinte, la 8C ne laisse aucune trace ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkOffTest, "VoxelSim.Talk.Off",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkOffTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	TlkTestMakeWorld(World, 26, 30);
+	World.Talk.bEnabled = false;
+	AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
+	int32 Facts = 0;
+	for (const TArray<FSimFact>& B : World.Facts) { Facts += B.Num(); }
+	TestTrue(TEXT("rien"), Facts == 0 && World.Pardons.Num() == 0 && World.Told.Num() == 0 && World.TalkLog.Num() == 0);
+	return true;
+}
+
+// ---------------- Sauvegarder au milieu d'une rumeur ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkSaveTest, "VoxelSim.Talk.SaveLoad",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimTalkSaveTest::RunTest(const FString& Parameters)
+{
+	FSimWorld A;
+	TlkTestMakeWorld(A, 27, 40);
+	AdvanceSimTo(A, A.Now + 400 * SimTime::Day);
+	const TArray<FNpcId> P = TlkTestStrangers(A, 2);
+	WitnessFact(A, P[0], EFactType::DugHole, P[1], PackFactCell(FIntPoint(50, 50)));
+	Forgive(A, P[0], P[1], 200);
+	AdvanceSimTo(A, A.Now + 6 * SimTime::Day);
+	int32 Facts = 0;
+	for (const TArray<FSimFact>& B : A.Facts) { Facts += B.Num(); }
+	TestTrue(TEXT("des carnets, des nouvelles deja dites"), Facts > 100 && A.Told.Num() > 0);
+	TArray<uint8> Bytes;
+	{ FMemoryWriter Writer(Bytes, true); if (!TestTrue(TEXT("sauvegarde"), SerializeSimWorld(Writer, A))) { return false; } }
+	FSimWorld B;
+	B.Params = A.Params; B.Rules = A.Rules; B.Catalog = A.Catalog; B.DailyLife = A.DailyLife; B.Health = A.Health; B.Family = A.Family; B.Talk = A.Talk;
+	{ FMemoryReader Reader(Bytes, true); if (!TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, B))) { return false; } }
+	TestTrue(TEXT("meme empreinte au chargement"), ComputeSimWorldFingerprint(A) == ComputeSimWorldFingerprint(B));
+	AdvanceSimTo(A, A.Now + 60 * SimTime::Day);
+	AdvanceSimTo(B, B.Now + 60 * SimTime::Day);
+	TestTrue(TEXT("meme empreinte soixante jours plus tard"), ComputeSimWorldFingerprint(A) == ComputeSimWorldFingerprint(B));
+	return TlkTestSound(*this, B, TEXT("apres chargement"));
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Un domaine de hasard à part.

```diff
--- avant
+++ apres
@@ -61,4 +61,5 @@
 	Health = 22,             // phase 8 : maladies, contagion, soins
 	Family = 23,             // phase 8 : naissances, metiers, heritage
+	Talk = 24,               // phase 8 : deformations, liaisons vues, coupables
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimBond.h` (modifié)

`IsSharingPlace` devient publique.

```diff
--- avant
+++ apres
@@ -140,4 +140,6 @@
 
 // --- Branchements dans la simulation ---
+/** Il fait a ce lieu une activite ou l'on se rencontre. OccupantsOfLocation peut contenir des gens partis : filtrer avec ceci, jamais a la main. */
+VOXELAISIMULATIONMODULE_API bool IsSharingPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now);
 VOXELAISIMULATIONMODULE_API void  RebuildBondDerived(FSimWorld& World);            // chargement, creation, apres le menage des opinions
 VOXELAISIMULATIONMODULE_API void  RebuildBondLinks(FSimWorld& World);              // seulement les liens (apres CompactSocial)
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCouple.h` (modifié)

`NearAncestors`, pour comparer une personne à beaucoup d'autres sans tout relire.

```diff
--- avant
+++ apres
@@ -212,4 +212,6 @@
 VOXELAISIMULATIONMODULE_API bool  AreAttracted(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B);
 /** Parents, enfants, freres et soeurs, oncles, tantes, neveux, nieces, cousins germains. */
+/** Lui-meme, ses parents et ses grands-parents. A garder quand on compare UNE personne a beaucoup d'autres. */
+VOXELAISIMULATIONMODULE_API void NearAncestors(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<7>>& Out);
 VOXELAISIMULATIONMODULE_API bool  AreNearKin(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B);
 VOXELAISIMULATIONMODULE_API const FSimCourtship* FindCourtship(const FSimWorld& World, FNpcId Id);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimDailyLife.h` (modifié)

La même fonction, `inline`.

```diff
--- avant
+++ apres
@@ -102,5 +102,5 @@
 
 // ---------- Qui est concerne ----------
-VOXELAISIMULATIONMODULE_API bool IsSimulatedNpc(const FNpcRecord& Record);   // vivant ET PNJ
+inline bool IsSimulatedNpc(const FNpcRecord& Record) { return Record.State.bAlive && Record.Identity.Kind == ENpcKind::Npc; }   // vivant ET PNJ
 VOXELAISIMULATIONMODULE_API bool IsInWorld(const FNpcRecord& Record);        // vivant ET (PNJ ou joueur connecte)
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h` (modifié)

Trois causes, à la fin.

```diff
--- avant
+++ apres
@@ -31,6 +31,6 @@
 	Grief = 6, Fear = 7, Anger = 8, Shame = 9, Guilt = 10, Loneliness = 11,
 	Envy = 12,        // inactive : sa cause arrive en phase 9
-	Jealousy = 13,    // inactive : phase 8
-	Contempt = 14,    // inactive : phase 8
+	Jealousy = 13,    // phase 8 : suit la croyance, pas la verite
+	Contempt = 14,    // phase 8
 	Count
 };
@@ -62,4 +62,7 @@
 	Play = 29,           // phase 8 : une heure de jeu
 	DreamRefused = 30,   // phase 8 : aucun maitre pour le metier de sa passion
+	Talk = 31,           // phase 8 : recue en parlant : ne se retransmet JAMAIS
+	Betrayed = 32,       // phase 8 : il croit a une liaison de son conjoint
+	Despised = 33,       // phase 8 : il a appris un acte contraire a ses valeurs
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSocial.h` (modifié)

`Reputation` rejoint les raisons calculées.

```diff
--- avant
+++ apres
@@ -33,4 +33,5 @@
 	FamilyAlliance = 15, // phase 8 : nos familles sont liees par un mariage
 	Inheritance   = 16,  // phase 8 : "il a eu ma part"
+	Reputation    = 17,  // phase 8 : CALCULEE sur le carnet de celui qui juge (ReputationValue, SimTalk.h) ; jamais stockee
 	Count
 };
@@ -39,5 +40,5 @@
 inline bool IsComputedReason(EOpinionReason Reason)
 {
-	return Reason <= EOpinionReason::Compatibility || Reason == EOpinionReason::Helped;
+	return Reason <= EOpinionReason::Compatibility || Reason == EOpinionReason::Helped || Reason == EOpinionReason::Reputation;
 }
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTalk.h` (nouveau fichier)

Le fait de 16 octets, la table des types et les réglages.

```diff
--- avant
+++ apres
@@ -0,0 +1,270 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimEmotion.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 8C : ce que l'on sait, ce que l'on dit.
+//
+//  Chaque habitant tient un CARNET de 24 faits au plus. Un fait nait chez ses temoins, puis passe de bouche a oreille :
+//  a chaque relais la certitude baisse, un detail peut changer, l'acte lui-meme jamais. Rien ne dit a personne qu'un fait
+//  est faux : la verite n'est ecrite nulle part dans le carnet.
+//  La REPUTATION n'est pas stockee : c'est une raison d'opinion, calculee sur le carnet de celui qui juge.
+//  Coupee (bEnabled = false) : la simulation est identique a la phase 8B.
+// =====================================================================
+
+// Les actes. Valeurs SAUVEGARDEES : ajouter a la fin, juste avant Count, avec une ligne dans le tableau de SimTalk.cpp.
+enum class EFactType : uint8
+{
+	None = 0,
+	Helped = 1,               // Object : celui qui a ete aide
+	RefusedHelp = 2,          // Object : celui qui demandait
+	AteSeeds = 3,             // Object : la maison
+	FledFamily = 4,           // Object : l'enfant laisse
+	TookLand = 5,             // Object : celui qui la voulait
+	HeirQuarrel = 6,          // Object : l'heritier qui conteste
+	DefiedFamily = 7,         // Object : celui qui avait dit non
+	Affair = 8,               // Subject et Object : les deux (plus petit Id d'abord)
+	UnrecognisedCouple = 9,   // idem
+	UnrecognisedChild = 10,   // Object : l'enfant
+	Lied = 11,
+	Sick = 12,                // Object : la maladie + 1
+	BroughtSickness = 13,     // Object : la maladie + 1. Une croyance, souvent fausse
+	Birth = 14,               // Object : la mere
+	Marriage = 15,            // Subject et Object : les maries
+	Death = 16,
+	DugHole = 17,             // Object : la cellule (PackFactCell)
+	HelpedVillage = 18,       // inactif : aucun acte de joueur n'est encore vu par la simulation (phase 12)
+	Killed = 19,              // Object : la victime. Inactif avant la phase 9, essaye a la main
+	Count
+};
+
+// Ce que vaut chaque type. Donnees : une ligne par type, aucun code a ajouter pour un acte simple.
+struct FFactDef
+{
+	const TCHAR* Name;
+	int16 Opinion;            // sur Subject, a pleine certitude
+	int16 Sensitivity;        // 0..1000 : confiance demandee pour en parler
+	int16 Importance;         // 0..1000 : envie d'en parler
+	uint16 MemoryDays;        // apres ce temps, il n'y pense plus
+	ESimValue Value;          // la valeur que l'acte blesse (Count : aucune). L'opinion est multipliee par valeur / 50
+	bool bBoth;               // Subject et Object ont fait l'acte ensemble
+	bool bFamilyOnly;         // ne compte que si l'acte touche ma famille ou ma maison
+	bool bOneAuthor;          // un seul auteur possible pour cet Object : deux noms differents se contredisent
+};
+VOXELAISIMULATIONMODULE_API const FFactDef& FactDef(EFactType Type);
+
+// Un fait dans un carnet : 16 octets.
+struct FSimFact
+{
+	FNpcId    Subject;            // de qui on parle
+	uint32    Object = 0;         // selon le type
+	FNpcId    Source;             // qui me l'a dit ; moi-meme si je l'ai vu
+	uint16    DayFromBirth = 0;   // jour du fait, compte depuis MA naissance ; 0 s'il est plus ancien que moi
+	EFactType Type = EFactType::None;
+	uint8     Trust = 0;          // 5 bits hauts : certitude ; 3 bits bas : relais
+
+	int32 Certainty() const { const int32 C = Trust >> 3; return C >= 31 ? 1000 : C * 32; }
+	int32 Relays() const { return Trust & 7; }
+	void  SetTrust(int32 InCertainty, int32 InRelays) { Trust = (uint8)((FMath::Clamp((InCertainty + 16) / 32, 0, 31) << 3) | FMath::Clamp(InRelays, 0, 7)); }
+};
+static_assert(sizeof(FSimFact) == 16, "FSimFact : 16 octets");
+
+// Une rancune adoucie. Triee par (Holder, Target). Seulement pour ceux qui ont pardonne quelque chose.
+struct FSimPardon
+{
+	FNpcId Holder;
+	FNpcId Target;
+	uint16 PerMille = 0;      // part de la rancune effacee
+	uint8  bApologised = 0;   // il s'est deja excuse : une seule fois
+};
+
+// « Je te l'ai deja dit » : une nouvelle n'est racontee qu'une fois a la meme personne. Oublie apres TalkRules.ToldDays.
+struct FSimTold
+{
+	uint64 Key = 0;
+	int32  Day = 0;
+};
+
+struct FTalkRules
+{
+	bool  bEnabled = true;
+	bool  bAffairs = true;
+	bool  bLies = true;
+	bool  bRecordTalks = false;       // journal transitoire (tests, VoxelAI.Rumour)
+	int32 RecordMax = 20000;
+
+	int32 MaxFacts = 24;
+	int32 MaxItems = 5;               // un plafond, pas un objectif : le frein est DesireMin
+	int32 MaxItemsCrossing = 1;
+	int32 DesireMin = 250;            // [P]
+	int32 FreshDays = 30;
+	int32 GrudgeFresh = 250;          // un vieux grief reste frais avec ses propres enfants. 800 x 250 / 1000 x 1,3 = 260 : un parent moyen passe
+	                                  // juste DesireMin, un parent doux se tait. A 200 (208 au mieux), seuls les plus agressifs parlaient.
+	int32 SpouseFresh = 500;          // [P] ce que fait son conjoint reste une nouvelle pour lui
+	int32 InterestBase = 600;
+	int32 InterestKnows = 400;        // il connait le sujet
+	int32 InterestTrade = 200;        // meme metier
+	int32 InterestDanger = 300;       // maladie, trou
+	int32 InterestFamily = 300;       // sa famille est touchee
+	int32 ContemptDesire = 200;
+
+	int32 SpeakBase = 400;
+	int32 SpeakPerSensitivity = 400;
+	int32 PreferListener = 30;        // il previent un proche du coupable s'il le prefere d'autant de points
+	int32 TrustBase = 500;
+	int32 TrustPerOpinion = 4;
+	int32 LiarPenalty = 300;
+	int32 TrustMin = 50;
+	int32 TrustMax = 950;
+	int32 RelayPerMille = 950;
+	int32 ForgetUnder = 100;
+	int32 ConfirmCap = 900;
+	int32 SureOver = 700;             // au-dela, une version contraire fait un menteur
+	int32 LoserPerMille = 300;        // la version la moins credible perd 30 %
+	int32 PeriodDays = 15;
+	int32 RelayLoss = 100;            // reputation : 1000 - 100 x relais
+
+	int32 DistortPerMille = 120;      // [P]
+	int32 DistortPersonWeight = 1;    // trois fois plus rare que la date ou le lieu
+	int32 DistortOtherWeight = 3;
+
+	int32 ReputationMin = -60;
+	int32 ReputationMax = 40;
+	int32 NotableService = 30;        // un service moins lourd ne fait pas parler
+
+	int32 PassEmotionPerMille = 200;  // [P]
+	int32 PassEmotionOpinion = 20;
+	int32 PassEmotionMin = 40;
+	int32 PassEmotionDays = 5;
+	int32 JealousyForce = 900;
+	int32 JealousyDays = 60;
+	int32 ContemptForce = 400;
+	int32 ContemptDays = 90;
+	int32 ContemptValue = 60;
+
+	int32 ForgiveService = 150;       // [P] rancune -15 %
+	int32 ForgiveAlliance = 400;
+	int32 ForgiveApology = 250;
+	int32 ForgiveMurderDivisor = 3;
+	int32 ToldDays = 60;
+
+	int32 SickKnownDays = 14;
+	int32 CulpritSick = 3;            // malades connus en CulpritDays jours : certains cherchent un coupable
+	int32 CulpritDays = 10;
+	int32 CulpritPerMille = 200;
+	int32 CulpritCertainty = 350;
+
+	int32 AffairSpouseOpinion = 20;     // [P] affection SANS la ligne « conjoint » (+40) : le 10 du document, bonus compris, n'arrive jamais
+	int32 AffairOpinion = 40;           // [P] hors famille, l'estime mutuelle ne depasse guere 47 : 50 donnait zero liaison en vingt ans
+	int32 AffairScore = 0;              // [P] mesure : 6 a 14 pour mille des couples par an
+	int32 AffairEndOpinion = 20;
+	int32 AffairSeenPerMille = 30;    // [P] par occupant et par rencontre des amants
+	int32 NightCertainty = 600;
+	int32 NightMistakePerMille = 100; // la nuit, il croit reconnaitre un parent
+
+	int32 HoleSightMeters = 100;
+	int32 HolePlayerMeters = 60;
+	int32 HoleMyLandFactor = 4;
+};
+
+// Le journal des conversations : transitoire, ni sauvegarde ni dans l'empreinte. Seulement si bRecordTalks.
+enum class ETalkOutcome : uint8 { Witnessed, Learned, Confirmed, Echo, Weak, Lost, Doubted, LiarFound, Denied, Count };
+enum class EDistortion : uint8 { None, Date, Place, Person, Count };
+struct FSimTalkRecord
+{
+	int32     Minute = 0;
+	FNpcId    From;               // = To pour un temoin
+	FNpcId    To;
+	EFactType SaidType = EFactType::None;
+	EFactType Type = EFactType::None;
+	FNpcId    SaidSubject;        // la version de celui qui parle
+	uint32    SaidObject = 0;
+	int32     SaidDay = 0;
+	FNpcId    HeardSubject;       // ce que l'autre a compris
+	uint32    HeardObject = 0;
+	int32     HeardDay = 0;
+	int16     SaidCertainty = 0;
+	int16     HeardCertainty = 0;
+	uint8     Relays = 0;
+	EDistortion Distortion = EDistortion::None;
+	ETalkOutcome Outcome = ETalkOutcome::Learned;
+	bool      bLie = false;
+};
+
+struct FTalkStats
+{
+	int64 Talks = 0, Told = 0, Withheld = 0, Distorted = 0, Confirmed = 0, Echoes = 0;
+	int64 ToldByType[(int32)EFactType::Count] = {};
+	int64 BornByType[(int32)EFactType::Count] = {};
+	int32 Truths = 0, Silences = 0, Lies = 0, Embellished = 0, Accused = 0, Denied = 0, LiarsFound = 0;
+	int32 Affairs = 0, AffairsEnded = 0, AffairsSeen = 0, SpousesTold = 0, FalseJealousy = 0;
+	int32 Apologies = 0, Accepted = 0, Forgiven = 0, Culprits = 0, Grudges = 0;
+	int64 CoupleMonths = 0;
+	// Ou s'arretent les tentations, en personnes x mois : mal marie, attirance permise, estime des deux cotes, freins passes chez les deux.
+	int64 Temptation[4] = {};
+	int32 TemptationBest = -100;     // la plus forte estime mutuelle vue chez un mal marie
+};
+
+// Un joueur vu pres d'un trou.
+struct FSimSeenPlayer { FNpcId Npc; FIntPoint Meters = FIntPoint::ZeroValue; };
+
+VOXELAISIMULATIONMODULE_API bool TalkOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API uint32 PackFactCell(FIntPoint Meters);
+VOXELAISIMULATIONMODULE_API FIntPoint UnpackFactCell(uint32 Cell);
+
+// ---------- Lire son carnet ----------
+VOXELAISIMULATIONMODULE_API TConstArrayView<FSimFact> FactsOf(const FSimWorld& World, FNpcId Id);
+/** Il connait cet acte (Object 0 : n'importe lequel). Pour un acte a deux, l'ordre ne compte pas. */
+VOXELAISIMULATIONMODULE_API const FSimFact* FindFact(const FSimWorld& World, FNpcId Holder, EFactType Type, FNpcId Subject, uint32 Object = 0);
+/** Le jour absolu d'un fait de ce carnet. */
+VOXELAISIMULATIONMODULE_API int32 FactDay(const FNpcRecord& Holder, const FSimFact& Fact);
+/** La raison d'opinion « Reputation » : ce que Holder a appris de Target. */
+VOXELAISIMULATIONMODULE_API int32 ReputationValue(const FSimWorld& World, const FNpcRecord& Holder, FNpcId Target, FSimTime Now);
+/** Confiance de Listener dans la parole de Speaker, 50..950. */
+VOXELAISIMULATIONMODULE_API int32 TrustPerMille(const FSimWorld& World, FNpcId Listener, FNpcId Speaker);
+VOXELAISIMULATIONMODULE_API bool KnowsSick(const FSimWorld& World, FNpcId Holder, FNpcId Patient);
+VOXELAISIMULATIONMODULE_API bool KnowsSickHome(const FSimWorld& World, const FNpcRecord& Holder, FLocationId Home);
+/** 1000 = neutre ; moins s'il meprise quelqu'un de cette maison. */
+VOXELAISIMULATIONMODULE_API int32 ContemptPerMille(const FSimWorld& World, const FNpcRecord& Me, FLocationId Home);
+
+// ---------- Voir ----------
+VOXELAISIMULATIONMODULE_API void WitnessFact(FSimWorld& World, FNpcId Witness, EFactType Type, FNpcId Subject, uint32 Object, int32 Certainty = 1000);
+/** Tous ceux de cette maison (10 ans et plus) l'ont vu. */
+VOXELAISIMULATIONMODULE_API void WitnessHome(FSimWorld& World, FLocationId Home, EFactType Type, FNpcId Subject, uint32 Object, int32 Certainty = 1000);
+VOXELAISIMULATIONMODULE_API void TalkOnService(FSimWorld& World, FNpcId Owner, FNpcId Helper, int32 Weight);
+VOXELAISIMULATIONMODULE_API void TalkOnMarriage(FSimWorld& World, FNpcId A, FNpcId B);
+VOXELAISIMULATIONMODULE_API void TalkOnBirth(FSimWorld& World, FNpcId Child, FNpcId Mother, FNpcId Father);
+VOXELAISIMULATIONMODULE_API void TalkOnDeath(FSimWorld& World, FNpcId Dead);
+/** Un trou de joueur. L'evenement du terrain ne dit pas QUI : on accuse le joueur visible le plus proche du trou. */
+VOXELAISIMULATIONMODULE_API int32 TalkOnHole(FSimWorld& World, FIntPoint CenterMeters, TConstArrayView<FSimSeenPlayer> Players);
+
+// ---------- Dire ----------
+/** Une conversation, dans les deux sens. Hearers : les autres personnes a portee de voix. */
+VOXELAISIMULATIONMODULE_API int32 Converse(FSimWorld& World, FNpcId A, FNpcId B, int32 MaxItems, TConstArrayView<FNpcId> Hearers = TConstArrayView<FNpcId>());
+/** Une rencontre au meme lieu (invalide : en chemin) : les amants peuvent etre vus, puis on parle. */
+VOXELAISIMULATIONMODULE_API void TalkOnEncounter(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where);
+/** From dit ce fait a To, sans se demander s'il en a envie. Vrai si To en retient quelque chose. */
+VOXELAISIMULATIONMODULE_API bool TellFact(FSimWorld& World, FNpcId From, FNpcId To, const FSimFact& Fact, bool bLie = false);
+VOXELAISIMULATIONMODULE_API void TalkVillageDay(FSimWorld& World);
+
+// ---------- Pardonner ----------
+VOXELAISIMULATIONMODULE_API void Forgive(FSimWorld& World, FNpcId Holder, FNpcId Target, int32 PerMille);
+VOXELAISIMULATIONMODULE_API int32 PardonOf(const FSimWorld& World, FNpcId Holder, FNpcId Target);
+
+VOXELAISIMULATIONMODULE_API void    RebuildTalkDerived(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool    ValidateTalk(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeTalk(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatFact(const FSimWorld& World, const FNpcRecord& Holder, const FSimFact& Fact);
+VOXELAISIMULATIONMODULE_API FString FormatTalkSheet(const FSimWorld& World, FNpcId Id);
+/** L'arbre d'une rumeur, porteur par porteur. */
+VOXELAISIMULATIONMODULE_API FString FormatRumour(const FSimWorld& World, EFactType Type, FNpcId Subject, uint32 Object);
+/** Les faits les plus connus du village, pour choisir lequel suivre. */
+VOXELAISIMULATIONMODULE_API FString ListRumours(const FSimWorld& World, int32 Max);
+
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFact& F);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPardon& P);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimTold& T);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les carnets sauvegardés, les filtres reconstruits, et `FSimIdIndex`, la table directe des numéros.

```diff
--- avant
+++ apres
@@ -21,4 +21,5 @@
 #include "Sim/SimHealth.h"
 #include "Sim/SimFamily.h"
+#include "Sim/SimTalk.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -61,6 +62,36 @@
 	FHealthRules       Health;
 	FFamilyRules       Family;
+	FTalkRules         Talk;
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
+};
+
+// Id -> position dans Population. Les Id d'une ville tiennent dans une petite plage (foyer x 32 + rang) : une table directe
+// remplace la recherche hachee, lue des centaines de millions de fois en vingt ans. Hors plage (joueurs, autre ville) : la TMap.
+struct FSimIdIndex
+{
+	const int32* Find(uint32 Id) const
+	{
+		const uint32 K = Id - Base;
+		if (K < (uint32)Direct.Num()) { return Direct[K] != INDEX_NONE ? &Direct[K] : nullptr; }
+		return Far.Find(Id);
+	}
+	bool Contains(uint32 Id) const { return Find(Id) != nullptr; }
+	void Add(uint32 Id, int32 Index)
+	{
+		if (Direct.Num() == 0 && Far.Num() == 0) { Base = Id & ~31u; }
+		const uint32 K = Id - Base;
+		if (K >= MaxDirect) { Far.Add(Id, Index); return; }
+		while ((uint32)Direct.Num() <= K) { Direct.Add(INDEX_NONE); }
+		Direct[K] = Index;
+	}
+	void Reset() { Direct.Reset(); Far.Reset(); Base = 0; }
+	void Reserve(int32 Num) { Direct.Reserve(Num); }
+
+private:
+	static constexpr uint32 MaxDirect = 1u << 18;   // 1 Mo au plus
+	uint32 Base = 0;
+	TArray<int32> Direct;
+	TMap<uint32, int32> Far;
 };
 
@@ -88,4 +119,5 @@
 	FHealthRules         Health;
 	FFamilyRules         Family;
+	FTalkRules           Talk;
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
@@ -148,7 +180,10 @@
 	TArray<FNpcId>               OrphansAlone;      // phase 8B : enfants sans aucun grand chez eux
 	TArray<FSimInheritance>      Inheritances;      // phase 8B : les heritages et leurs raisons (vingt ans)
+	TArray<TArray<FSimFact>>     Facts;             // phase 8C : les carnets, PARALLELE a Population (peut etre plus court) ; 24 lignes contigues au plus
+	TArray<FSimPardon>           Pardons;           // phase 8C : rancunes adoucies, triees par (qui, envers qui)
+	TArray<FSimTold>             Told;              // phase 8C : ce qui a deja ete dit a qui (soixante jours)
 
 	// ---------- Derive : jamais sauvegarde, reconstruit ----------
-	TMap<uint32, int32>          IndexById;         // Id -> position dans Population
+	FSimIdIndex                  IndexById;         // Id -> position dans Population
 	TMap<uint64, TArray<int32>>  OpinionsByPair;    // cle de paire -> positions dans Opinions
 	TMap<uint32, TArray<int32>>  MemoriesByOwner;   // Id -> positions dans Memories
@@ -177,5 +212,8 @@
 	TMap<FIntPoint, TArray<FSimTrip>> TripsByCell;  // phase 8 : trajets en cours par cellule, tries par Id (nettoyes a la lecture et chaque nuit)
 	TMap<uint32, TArray<int32>>  ServicesByOwner;   // phase 8 : Id -> positions dans Services
+	TArray<uint64>               ServiceMask;       // derive, parallele a Population : un bit par bienfaiteur possible (un bit en trop ne coute qu'une lecture)
 	TMap<int32, TArray<int32>>   PeopleByBirth;     // phase 8 : (tranche de cinq ans de naissance, sexe) -> positions dans Population
+	TSet<uint64>                 ToldKeys;          // phase 8C : les cles de Told (recherche seulement)
+	TArray<uint64>               FactMask;          // phase 8C, derive : parallele a Facts. Un bit par coupable possible ; 0 : rien a lire
 	TArray<FSimHelpRequest>      HelpRequests;      // phase 8 : demandes d'aide de ce matin, triees (type, demandeur)
 
@@ -198,7 +236,10 @@
 	FHealthStats                 HealthStats;
 	FFamilyStats                 FamilyStats;
-
-	VOXELAISIMULATIONMODULE_API FNpcRecord* FindNpc(FNpcId Id);
-	VOXELAISIMULATIONMODULE_API const FNpcRecord* FindNpc(FNpcId Id) const;
+	FTalkStats                   TalkStats;
+	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
+
+	// Pointeur DANS le tableau : invalide apres un Add.
+	FNpcRecord* FindNpc(FNpcId Id) { const int32* Index = IndexById.Find(Id.Value); return Index ? &Population[*Index] : nullptr; }
+	const FNpcRecord* FindNpc(FNpcId Id) const { const int32* Index = IndexById.Find(Id.Value); return Index ? &Population[*Index] : nullptr; }
 };
 
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

Les options et le résumé des paroles.

```diff
--- avant
+++ apres
@@ -111,4 +111,12 @@
 	Config.Family.bInheritance = !FParse::Param(*Params, TEXT("noinherit"));
 	if (!Config.Bond.bEnabled) { Config.Health.bEnabled = Config.Family.bEnabled = false; }   // -nobond : toute la phase 8 coupee
+	Config.Talk.bEnabled = !FParse::Param(*Params, TEXT("notalk"));                // -notalk : la phase 8C coupee (doit refaire la 8B)
+	Config.Talk.bAffairs = !FParse::Param(*Params, TEXT("noaffair"));
+	Config.Talk.bLies = !FParse::Param(*Params, TEXT("nolie"));
+	Config.Talk.bRecordTalks = FParse::Param(*Params, TEXT("talklog"));
+	FParse::Value(*Params, TEXT("desire="), Config.Talk.DesireMin);
+	FParse::Value(*Params, TEXT("affairspouse="), Config.Talk.AffairSpouseOpinion);
+	FParse::Value(*Params, TEXT("affairscore="), Config.Talk.AffairScore);
+	FParse::Value(*Params, TEXT("affairopinion="), Config.Talk.AffairOpinion);
 	int32 Without = INDEX_NONE;                                                    // -without=2 : la variole n'arrive pas
 	if (FParse::Value(*Params, TEXT("without="), Without) && Config.Health.Diseases.IsValidIndex(Without)) { Config.Health.Diseases[Without].ArrivalEveryDays = 0; }
@@ -227,4 +235,6 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeHealth(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFamily(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeTalk(World));
+		if (Config.Talk.bRecordTalks) { UE_LOG(LogSimBench, Display, TEXT("%s"), *ListRumours(World, 30)); }
 		int32 Counts[(int32)EChronicleType::Count] = {};                              // depuis le present : naissances, morts, mariages, morts de faim
 		for (const FChronicleEntry& E : World.Chronicle) { if (E.Time > PresentStart && (int32)E.Type < (int32)EChronicleType::Count) { ++Counts[(int32)E.Type]; } }
```
