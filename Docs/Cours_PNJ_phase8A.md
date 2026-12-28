# Cours — phase 8A (noyau) : se rencontrer, se fréquenter, devenir amis

Ce cours explique ce qui a été écrit cette nuit pour la partie 8A, dans l'ordre où le code s'exécute. Le journal
(`Docs/PNJ_phase8_journal.md`) donne les mesures, les choix faits sans pouvoir demander, et la liste de ce qui reste.

## 1. L'idée

Avant cette phase, deux villageois qui boivent ensemble à la taverne tous les soirs pendant dix ans ne pensent rien
l'un de l'autre de plus que deux inconnus : leur opinion ne vient que de la famille, du caractère et de quelques
évènements (mariage, dispute, hébergement).

La phase 8A ajoute **le temps partagé** : chaque vraie rencontre ajoute un peu d'opinion, qui s'efface si l'on ne se
voit plus. L'amitié n'est pas une case cochée quelque part : elle se **déduit** des opinions des deux côtés.

Le principe du brief est respecté : aucune règle « s'il a un ami à la taverne, il y va ». Les proches présents rendent
la taverne un peu plus attirante (terme `Bond`), et la personne compare avec le reste.

## 2. Se rencontrer : `BondOnActivityStart` puis `ExecuteEncounter`

1. Quand quelqu'un commence une activité partagée (taverne, visite, atelier, champ), `StartActivity` appelle
   `BondOnActivityStart`.
2. La liste des occupants du lieu (`OccupantsOfLocation`) est d'abord **nettoyée** : on retire ceux qui n'y sont plus.
   On ne retire jamais personne ailleurs : c'est plus simple et le résultat est le même que si le monde venait d'être
   chargé (la liste est reconstruite au chargement à partir de ce que fait chacun).
3. On lit au plus 8 occupants à partir d'une position tirée au hasard (flux à clé `ESeedDomain::Bond`, la personne et
   la date), on en tire au plus 2 en préférant ceux qu'on connaît déjà (poids `1000 + 10 × lien`).
4. Un évènement `Encounter` est programmé 10 minutes après la seconde arrivée, si les deux restent encore 10 minutes.
   Pourquoi pendant l'activité et pas à la fin ? À la fin, ils se séparent : un joueur ne verrait jamais la scène.
5. Quand l'évènement arrive, `ExecuteEncounter` vérifie que les deux sont toujours là, puis ajoute le temps partagé.

Plafonds : 3 rencontres programmées par personne et par jour, une seule par paire. Ces compteurs sont **sauvegardés**
(version 10) : sans eux, une partie chargée à 20 h programmerait des rencontres qu'une partie continue avait refusées.

## 3. Les voisins : `BondVillageDay`

Chaque nuit à 3 h, chaque foyer salue un de ses 6 voisins (le numéro `(Jour + IdMaison) % 6`), un adulte de chaque
côté, tiré à clé. Les 6 voisins sont calculés avec une grille de cases de 64 m : on cherche anneau par anneau jusqu'à
être sûr qu'aucune maison plus loin ne peut être plus proche. Aucune comparaison de toutes les maisons entre elles.

## 4. Fusionner, pas empiler : `MergeOpinion`

`AddOpinion` ajoute une ligne à chaque appel : une rencontre par jour pendant 20 ans ferait 7 000 lignes par paire.
`MergeOpinion` cherche la ligne existante de la paire et la met à jour : valeur actuelle + gain, bornée à 30, puis
elle repart de maintenant pour 2 ans.

**Le piège de l'arrondi.** La valeur baisse en ligne droite. Avec une division qui tronque, 10 devient 9 dès le
lendemain : un gain de +1 par jour ne ferait jamais monter la valeur. `RoundedOpinionValue` arrondit au plus proche :
`(|Base| × Reste + Durée / 2) / Durée`. Le test `MergeRounding` le vérifie (+1 par jour atteint 30 en 30 jours).

Au-delà de 16 liens, le plus faible sort. Sa ligne est seulement **marquée** (valeur 0, expirée) : le ménage annuel
l'enlèvera. Ainsi aucune position dans le tableau des opinions ne bouge entre deux ménages, et les index dérivés
restent valides.

## 5. L'amitié se déduit : `FriendCandidates`, `AreFriends`

- Ma liste : parmi mes liens, ceux pour qui mon opinion vaut au moins 40, hors foyer, conjoint, parents et enfants,
  triés par opinion puis par Id, tronqués à `MaxFriendsFor(sociabilité)`.
- Amis : chacun est dans la liste de l'autre.
- `MaxFriendsFor(S) = Clamp(5 + S × |S| × 5 / 10000, 2, 10)` : 5 pour la plupart, 9 ou 10 seulement pour les très sociables.

Le temps partagé plafonne à 30 : il faut aussi que les caractères s'accordent (jusqu'à +20) pour atteindre 40. Les
services rendus (section 5.4 du document), qui devaient être la troisième source, ne sont pas encore écrits : les amitiés
sont donc plus rares que prévu (voir les mesures).

## 6. Ce que les liens changent : `EScoreTerm::Bond`

- **Taverne** : +100 ‰ par proche déjà sur place, au plus +300 ‰. « Proche » : un de ses 4 liens les plus forts, qui vaut
  encore au moins 15. Pour aller vite, un tableau `RelaxUntil` (la fin de la soirée de chacun) sert de filtre, et l'on
  confirme sur l'activité elle-même : une soirée interrompue ne compte jamais.
- **Aider au champ d'un autre foyer** : `× (1000 + 8 × lien)` avec le lien le plus fort vers quelqu'un de ce foyer,
  borné à 300…1800 ‰.

## 7. Le départ : `BondOnDailyLifeEnabled`

Pendant l'histoire qui précède la partie, il n'y a ni activité ni taverne, donc aucune rencontre. Au passage au
présent, chaque adulte reçoit 2 ou 3 liens (+10 dans les deux sens) parmi les adultes de ses 6 maisons voisines et ses
collègues d'atelier. Sans cela, le village commencerait sans un seul lien.

## 8. Couper la phase

`FBondRules::bEnabled = false` (banc : `-nobond`) : aucune rencontre, aucun lien, aucun terme. Les 9 bancs de 20 ans
sont alors identiques ligne à ligne à la phase 7.

## 9. Ce qui a échoué en route

| Problème | Cause | Correction |
|---|---|---|
| Phase 7 : un test de lecture de sauvegarde de version 8 échouait | il retirait les 32 derniers octets ; la version 10 en ajoute 8 | il en retire 40 |
| Bancs +20 % de temps | `GetOpinion` créait un tableau à chaque appel ; la taverne relisait 16 liens par décision ; les recherches par Id | `GetOpinionExcept` sans allocation ; 4 proches dans un tableau contigu ; positions dans la population gardées dans les index |

## 10. Les fichiers

Les diffs complets suivent, fichier par fichier.
### `Source/VoxelAISimulationModule/Public/Sim/SimBond.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimBond.h b/Source/VoxelAISimulationModule/Public/Sim/SimBond.h
new file mode 100644
index 0000000..13898ff
--- /dev/null
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimBond.h
@@ -0,0 +1,134 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimSocial.h"
+
+struct FSimWorld;
+struct FSimEvent;
+
+// =====================================================================
+//  Phase 8A : se rencontrer, se frequenter, devenir amis.
+//
+//  Une rencontre (ESimEventType::Encounter) a lieu PENDANT une activite partagee (taverne, visite, atelier, champ) :
+//  au depart, on tire au plus deux personnes deja sur place, et la rencontre arrive dix minutes apres la seconde arrivee.
+//  Elle ajoute du « temps partage » (EOpinionReason::SharedTime), une ligne d'opinion FUSIONNEE (MergeOpinion), jamais empilee.
+//  Chaque nuit, chaque foyer salue aussi un de ses six voisins. Au passage histoire -> present, chaque adulte recoit
+//  deux ou trois liens parmi ses voisins et ses collegues : sinon le village commencerait sans un ami.
+//
+//  L'amitie n'est PAS stockee : elle se deduit des opinions (AreFriends).
+//  Tout est en entiers ; aucun parcours de TMap ; les flux de hasard sont a cle (ESeedDomain::Bond).
+//  Coupee (bEnabled = false) : la simulation est identique a la phase 7.
+// =====================================================================
+
+// Reglages. Configuration : non sauvegardee.
+struct FBondRules
+{
+	bool  bEnabled = true;
+
+	// --- Rencontres au meme lieu ---
+	int32 EncounterDelayMinutes = 10;      // [P] la rencontre arrive 10 min apres la seconde arrivee, si les deux restent encore 10 min
+	int32 MaxEncountersPerDay = 3;         // [P] rencontres programmees par personne et par jour (de 3 h a 3 h)
+	int32 MaxPicks = 2;                    // [P] personnes tirees au depart d'une activite
+	int32 MaxScan = 8;                     // [P] occupants lus au plus
+	int32 WeightPerOpinion = 10;           // poids d'un occupant : 1000 + 10 x lien (on va vers ses amis)
+
+	// --- Ce que vaut une rencontre (temps partage) ---
+	int32 GainVisit = 3;                   // [P] visite
+	int32 GainRelax = 2;                   // [P] taverne
+	int32 GainField = 2;                   // [P] travail aux champs (moisson, aide)
+	int32 GainWork = 1;                    // [P] atelier
+	int32 GainNeighbour = 1;               // [P] voisin salue
+	int32 SharedTimeCap = 30;              // le temps partage seul plafonne a +30
+	int32 SharedTimeDays = 730;            // [P] il s'efface en ligne droite sur 2 ans
+
+	// --- Liens et amis ---
+	int32 MaxLinks = 16;                   // [P] liens de frequentation par personne ; au-dela, le plus faible sort
+	int32 FriendOpinion = 40;              // [P] opinion mutuelle minimale d'une amitie
+	int32 AdultAgeYears = 16;
+
+	// --- Amorcage (histoire -> present) ---
+	int32 SeedLinksMin = 2;
+	int32 SeedLinksMax = 3;
+	int32 SeedLinkValue = 10;              // [P] un lien de depart vaut +10 de temps partage, dans les deux sens
+
+	// --- Voisins ---
+	int32 NeighbourCount = 6;
+	int32 NeighbourCellMeters = 64;        // grille de recherche des voisins
+
+	// --- Ce que les liens changent (EScoreTerm::Bond) ---
+	int32 TavernFriendBonus = 100;         // [P] +100 pour mille par proche deja a la taverne
+	int32 TavernFriendMax = 300;           // [P] au plus +300
+	int32 TavernFriendLink = 15;           // [P] un « proche » a la taverne : temps partage >= 15 (voir le journal)
+	int32 HelpPerOpinion = 8;              // [P] aider un foyer : x (1000 + 8 x lien), borne 300..1800
+	int32 HelpMin = 300;
+	int32 HelpMax = 1800;
+};
+
+// Derive : un lien (position dans Opinions) et la position de la personne visee dans Population (lue sans recherche).
+struct FSimLinkRef
+{
+	int32 Opinion = INDEX_NONE;
+	int32 Target = INDEX_NONE;
+};
+
+// Derive, PARALLELE a Population : ses 4 liens les plus forts (valeur a la derniere rencontre, puis plus petit Id).
+// Une decision ne lit que ceux-la (« ses proches ») : un tableau contigu, sans recherche.
+struct FSimCloseLinks
+{
+	static constexpr int32 Max = 4;
+	FSimLinkRef Link[Max];
+};
+
+// Derive : quelqu'un inscrit a un lieu, avec sa position dans Population.
+struct FSimOccupant
+{
+	FNpcId Id;
+	int32  Index = INDEX_NONE;
+};
+
+// Rencontres deja programmees aujourd'hui pour une personne. SAUVEGARDE (le plafond doit survivre au chargement).
+struct FSimEncounterCount
+{
+	FNpcId Npc;
+	uint8  Count = 0;
+};
+
+// --- Opinions fusionnees ---
+/** Ajoute Delta a la ligne (Holder, Target, Reason) : la valeur actuelle, ARRONDIE au plus proche, plus Delta, bornee a +-Cap,
+ *  repart de maintenant pour Duration. Cree la ligne si elle n'existe pas (et fait sortir le lien le plus faible au-dela de MaxLinks). */
+VOXELAISIMULATIONMODULE_API void  MergeOpinion(FSimWorld& World, FNpcId Holder, FNpcId Target, EOpinionReason Reason, int32 Delta, int32 Cap, FSimTime Duration);
+/** La valeur d'une ligne stockee, arrondie au plus proche (et non tronquee comme ValueAt). */
+VOXELAISIMULATIONMODULE_API int32 RoundedOpinionValue(const FOpinionModifier& Modifier, FSimTime Now);
+/** Le temps partage de Holder envers Target (0 s'il n'y en a pas), tel que GetOpinion le lit. */
+VOXELAISIMULATIONMODULE_API int32 SharedTimeOf(const FSimWorld& World, FNpcId Holder, FNpcId Target);
+/** Nombre de liens de frequentation de quelqu'un. */
+VOXELAISIMULATIONMODULE_API int32 CountLinks(const FSimWorld& World, FNpcId Holder);
+
+// --- Amitie (deduite) ---
+/** 5 + S x |S| x 5 / 10000, borne a 2..10 : 9 et 10 sont rares sans regle speciale. */
+VOXELAISIMULATIONMODULE_API int32 MaxFriendsFor(int32 Sociability);
+/** Ses meilleurs (opinion >= FriendOpinion, hors foyer, conjoint, parents et enfants), tries par opinion puis par Id, tronques. */
+VOXELAISIMULATIONMODULE_API void  FriendCandidates(const FSimWorld& World, FNpcId Id, TArray<FNpcId>& Out);
+/** Vrai si chacun est dans la liste de l'autre (donc opinion mutuelle >= FriendOpinion). */
+VOXELAISIMULATIONMODULE_API bool  AreFriends(const FSimWorld& World, FNpcId A, FNpcId B);
+/** Ses amis : ceux de sa liste qui l'ont aussi dans la leur. */
+VOXELAISIMULATIONMODULE_API void  FriendsOf(const FSimWorld& World, FNpcId Id, TArray<FNpcId>& Out);
+
+// --- Branchements dans la simulation ---
+VOXELAISIMULATIONMODULE_API void  RebuildBondDerived(FSimWorld& World);            // chargement, creation, apres le menage des opinions
+VOXELAISIMULATIONMODULE_API void  RebuildBondLinks(FSimWorld& World);              // seulement les liens (apres CompactSocial)
+VOXELAISIMULATIONMODULE_API void  BondOnDailyLifeEnabled(FSimWorld& World);        // amorcage des liens, une seule fois
+VOXELAISIMULATIONMODULE_API void  BondOnActivityStart(FSimWorld& World, FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API void  ExecuteEncounter(FSimWorld& World, const FSimEvent& Event);
+VOXELAISIMULATIONMODULE_API void  BondVillageDay(FSimWorld& World);                // compteurs du jour, voisins salues
+
+// --- Ce que les liens changent dans les choix (1000 = neutre) ---
+VOXELAISIMULATIONMODULE_API int32 BondRelaxPerMille(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API int32 BondHelpPerMille(const FSimWorld& World, const FNpcRecord& Record, FLocationId OwnerHome);
+
+// --- Debug ---
+VOXELAISIMULATIONMODULE_API FString DescribeBonds(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatBondSheet(const FSimWorld& World, FNpcId Id);
+
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimEncounterCount& Count);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp
new file mode 100644
index 0000000..66ba06c
--- /dev/null
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp
@@ -0,0 +1,741 @@
+#include "Sim/SimBond.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimArchive.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogSimBond, Log, All);
+
+namespace
+{
+	constexpr FSimTime BondMinute = 60;
+
+	bool BondOn(const FSimWorld& World) { return World.Bond.bEnabled && World.bDailyLifeEnabled; }
+
+	// Position dans Population : par l'adresse si le dossier en fait partie, sinon par l'index des Id.
+	int32 BondPopIndex(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FNpcRecord* Base = World.Population.GetData();
+		if (&R >= Base && &R < Base + World.Population.Num()) { return (int32)(&R - Base); }
+		const int32* Found = World.IndexById.Find(R.Identity.Id.Value);
+		return Found ? *Found : INDEX_NONE;
+	}
+
+	int32 BondPopIndexOf(const FSimWorld& World, FNpcId Id)
+	{
+		const int32* Found = World.IndexById.Find(Id.Value);
+		return Found ? *Found : INDEX_NONE;
+	}
+
+	const TArray<FSimLinkRef>* BondLinksOf(const FSimWorld& World, int32 PopIndex)
+	{
+		return World.LinksOfIndex.IsValidIndex(PopIndex) ? &World.LinksOfIndex[PopIndex] : nullptr;
+	}
+
+	bool BondIsLink(const FOpinionModifier& M) { return M.Reason == EOpinionReason::SharedTime && M.BaseValue != 0; }
+
+	// Une activite ou l'on peut se rencontrer, et ce que la rencontre y vaut.
+	bool BondShareable(ENpcActivity Type)
+	{
+		return Type == ENpcActivity::Relax || Type == ENpcActivity::Visit || Type == ENpcActivity::Work;
+	}
+
+	bool BondIsField(const FSimWorld& World, FLocationId Location)
+	{
+		const int32 L = (int32)Location.Value - 1;
+		const FSimLocation* Loc = World.Locations.IsValidIndex(L) ? &World.Locations[L] : nullptr;
+		return Loc && Loc->Kind == ELocationKind::Workplace && World.ParcelByLocation.IsValidIndex(L) && World.ParcelByLocation[L] != INDEX_NONE;
+	}
+
+	int32 BondGain(const FSimWorld& World, ENpcActivity TypeA, ENpcActivity TypeB, FLocationId Location)
+	{
+		const FBondRules& B = World.Bond;
+		if (TypeA == ENpcActivity::Visit || TypeB == ENpcActivity::Visit) { return B.GainVisit; }
+		if (TypeA == ENpcActivity::Relax || TypeB == ENpcActivity::Relax) { return B.GainRelax; }
+		return BondIsField(World, Location) ? B.GainField : B.GainWork;
+	}
+
+	// Il est en train de faire, a ce lieu, une activite ou l'on se rencontre.
+	bool BondIsThere(const FNpcRecord& R, FLocationId Location, FSimTime Now)
+	{
+		const FNpcActivity& A = R.State.Activity;
+		return IsSimulatedNpc(R) && A.Location == Location && BondShareable(A.Type) && A.End > Now;
+	}
+
+	uint64 BondPairKey(FNpcId A, FNpcId B)
+	{
+		return A.Value < B.Value ? MakeOpinionPairKey(A, B) : MakeOpinionPairKey(B, A);
+	}
+
+	FSimRandom BondRng(const FSimWorld& World, uint64 A, uint64 B, uint64 C)
+	{
+		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Bond), A);
+		return FSimRandom(SimSeed::Combine(SimSeed::Combine(Key, B), C));
+	}
+
+	// --- Compteurs du jour (sauvegardes, tries) ---
+	int32 BondCountToday(const FSimWorld& World, FNpcId Id)
+	{
+		const int32 At = Algo::LowerBoundBy(World.EncountersToday, Id.Value, [](const FSimEncounterCount& C) { return C.Npc.Value; });
+		return World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id ? World.EncountersToday[At].Count : 0;
+	}
+
+	void BondCountUp(FSimWorld& World, FNpcId Id)
+	{
+		const int32 At = Algo::LowerBoundBy(World.EncountersToday, Id.Value, [](const FSimEncounterCount& C) { return C.Npc.Value; });
+		if (World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id) { ++World.EncountersToday[At].Count; return; }
+		FSimEncounterCount C;
+		C.Npc = Id;
+		C.Count = 1;
+		World.EncountersToday.Insert(C, At);
+	}
+
+	bool BondMetToday(const FSimWorld& World, FNpcId A, FNpcId B)
+	{
+		const uint64 Key = BondPairKey(A, B);
+		const int32 At = Algo::LowerBound(World.PairsMetToday, Key);
+		return World.PairsMetToday.IsValidIndex(At) && World.PairsMetToday[At] == Key;
+	}
+
+	void BondMarkMet(FSimWorld& World, FNpcId A, FNpcId B)
+	{
+		const uint64 Key = BondPairKey(A, B);
+		const int32 At = Algo::LowerBound(World.PairsMetToday, Key);
+		if (!(World.PairsMetToday.IsValidIndex(At) && World.PairsMetToday[At] == Key)) { World.PairsMetToday.Insert(Key, At); }
+	}
+
+	// --- Occupants d'un lieu : derive, trie par Id, nettoye a la lecture ---
+	// Le nettoyage garde exactement ceux qui y sont encore : la liste lue ne depend donc pas d'un chargement entre-temps.
+	TArray<FSimOccupant>* BondOccupants(FSimWorld& World, FLocationId Location)
+	{
+		const int32 L = (int32)Location.Value - 1;
+		if (L < 0) { return nullptr; }
+		if (World.OccupantsOfLocation.Num() < World.Locations.Num()) { World.OccupantsOfLocation.SetNum(World.Locations.Num()); }
+		return World.OccupantsOfLocation.IsValidIndex(L) ? &World.OccupantsOfLocation[L] : nullptr;
+	}
+
+	void BondPrune(FSimWorld& World, TArray<FSimOccupant>& List, FLocationId Location)
+	{
+		const FSimTime Now = World.Now;
+		List.RemoveAll([&World, Location, Now](const FSimOccupant& O)
+			{
+				return !World.Population.IsValidIndex(O.Index) || !BondIsThere(World.Population[O.Index], Location, Now);
+			});
+	}
+
+	void BondInsertSorted(TArray<FSimOccupant>& List, FNpcId Id, int32 Index)
+	{
+		const int32 At = Algo::LowerBoundBy(List, Id.Value, [](const FSimOccupant& X) { return X.Id.Value; });
+		if (!(List.IsValidIndex(At) && List[At].Id == Id)) { List.Insert({ Id, Index }, At); }
+	}
+
+	// Le lien stocke de Holder vers Target (position dans Opinions), ou INDEX_NONE.
+	int32 BondFindLink(const FSimWorld& World, int32 HolderIndex, FNpcId Target)
+	{
+		if (const TArray<FSimLinkRef>* Links = BondLinksOf(World, HolderIndex))
+		{
+			for (const FSimLinkRef& L : *Links)
+			{
+				if (World.Opinions[L.Opinion].Target == Target) { return L.Opinion; }
+			}
+		}
+		return INDEX_NONE;
+	}
+
+	// Ses 4 liens les plus forts : valeur stockee a la derniere rencontre (donc la meme apres un chargement), puis plus petit Id.
+	void BondRefreshClose(FSimWorld& World, int32 HolderIndex)
+	{
+		if (HolderIndex < 0) { return; }
+		if (World.CloseOfIndex.Num() <= HolderIndex) { World.CloseOfIndex.SetNum(World.Population.Num()); }
+		if (!World.CloseOfIndex.IsValidIndex(HolderIndex)) { return; }
+		FSimCloseLinks& Close = World.CloseOfIndex[HolderIndex];
+		Close = FSimCloseLinks();
+		const TArray<FSimLinkRef>* Links = BondLinksOf(World, HolderIndex);
+		if (!Links) { return; }
+		int32 Num = 0;
+		for (const FSimLinkRef& L : *Links)
+		{
+			const FOpinionModifier& M = World.Opinions[L.Opinion];
+			// Insertion dans les 4 premiers, tries par (valeur decroissante, Id croissant).
+			int32 At = Num;
+			while (At > 0)
+			{
+				const FOpinionModifier& P = World.Opinions[Close.Link[At - 1].Opinion];
+				const bool bBefore = M.BaseValue > P.BaseValue || (M.BaseValue == P.BaseValue && M.Target.Value < P.Target.Value);
+				if (!bBefore) { break; }
+				--At;
+			}
+			if (At >= FSimCloseLinks::Max) { continue; }
+			for (int32 k = FMath::Min(Num, FSimCloseLinks::Max - 1); k > At; --k) { Close.Link[k] = Close.Link[k - 1]; }
+			Close.Link[At] = L;
+			Num = FMath::Min(Num + 1, FSimCloseLinks::Max);
+		}
+	}
+
+	bool BondSameFamily(const FNpcRecord& A, const FNpcRecord& B)
+	{
+		const FNpcId IdA = A.Identity.Id, IdB = B.Identity.Id;
+		return A.State.Home == B.State.Home || A.State.Spouse == IdB || B.State.Spouse == IdA
+			|| A.Identity.Father == IdB || A.Identity.Mother == IdB || B.Identity.Father == IdA || B.Identity.Mother == IdA;
+	}
+
+	bool BondIsAdult(const FSimWorld& World, const FNpcRecord& R)
+	{
+		return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= World.Bond.AdultAgeYears;
+	}
+
+	// Gain d'une rencontre, divise par deux si les deux se detestent deja (hors temps partage) : se croiser ne reconcilie pas.
+	int32 BondAdjustedGain(const FSimWorld& World, FNpcId A, FNpcId B, int32 Gain)
+	{
+		const int32 Mutual = GetOpinionExcept(World, A, B, World.Now, EOpinionReason::SharedTime)
+			+ GetOpinionExcept(World, B, A, World.Now, EOpinionReason::SharedTime);
+		return Mutual < 0 ? Gain / 2 : Gain;
+	}
+
+	void BondMeet(FSimWorld& World, FNpcId A, FNpcId B, int32 Gain)
+	{
+		const FBondRules& R = World.Bond;
+		const int32 G = BondAdjustedGain(World, A, B, Gain);
+		if (G <= 0) { return; }
+		const FSimTime Duration = (FSimTime)R.SharedTimeDays * SimTime::Day;
+		MergeOpinion(World, A, B, EOpinionReason::SharedTime, G, R.SharedTimeCap, Duration);
+		MergeOpinion(World, B, A, EOpinionReason::SharedTime, G, R.SharedTimeCap, Duration);
+	}
+
+	// --- Voisins : les 6 maisons les plus proches, par une grille ---
+	void BondBuildNeighbours(FSimWorld& World)
+	{
+		const FBondRules& R = World.Bond;
+		const int32 Cell = FMath::Max(8, R.NeighbourCellMeters);
+		World.NeighboursOfLocation.Reset();
+		World.NeighboursOfLocation.SetNum(World.Locations.Num());
+		World.NeighboursBuiltFor = World.Locations.Num();
+		TMap<FIntPoint, TArray<int32>> Grid;                       // recherches seulement, jamais parcouru
+		auto CellOf = [Cell](const FIntVector& P) { return FIntPoint(FMath::FloorToInt((float)P.X / Cell), FMath::FloorToInt((float)P.Y / Cell)); };
+		for (int32 i = 0; i < World.Locations.Num(); ++i)
+		{
+			if (World.Locations[i].Kind == ELocationKind::House) { Grid.FindOrAdd(CellOf(World.Locations[i].PositionMeters)).Add(i); }
+		}
+		struct FCand { int64 D2; uint32 Id; int32 Index; };
+		TArray<FCand> Cands;
+		for (int32 i = 0; i < World.Locations.Num(); ++i)
+		{
+			const FSimLocation& H = World.Locations[i];
+			if (H.Kind != ELocationKind::House) { continue; }
+			const FIntPoint C = CellOf(H.PositionMeters);
+			Cands.Reset();
+			for (int32 Ring = 0; Ring < 64; ++Ring)
+			{
+				for (int32 dy = -Ring; dy <= Ring; ++dy)
+				{
+					for (int32 dx = -Ring; dx <= Ring; ++dx)
+					{
+						if (FMath::Max(FMath::Abs(dx), FMath::Abs(dy)) != Ring) { continue; }
+						const TArray<int32>* In = Grid.Find(FIntPoint(C.X + dx, C.Y + dy));
+						if (!In) { continue; }
+						for (const int32 j : *In)
+						{
+							if (j == i) { continue; }
+							const FIntVector D = World.Locations[j].PositionMeters - H.PositionMeters;
+							Cands.Add({ (int64)D.X * D.X + (int64)D.Y * D.Y, World.Locations[j].Id.Value, j });
+						}
+					}
+				}
+				if (Cands.Num() >= R.NeighbourCount)
+				{
+					Cands.Sort([](const FCand& A, const FCand& B) { return A.D2 != B.D2 ? A.D2 < B.D2 : A.Id < B.Id; });
+					const int64 Reach = (int64)Ring * Cell;              // tout ce qui reste est au moins a cette distance
+					if (Cands[R.NeighbourCount - 1].D2 <= Reach * Reach) { break; }
+				}
+			}
+			Cands.Sort([](const FCand& A, const FCand& B) { return A.D2 != B.D2 ? A.D2 < B.D2 : A.Id < B.Id; });
+			TArray<int32>& Out = World.NeighboursOfLocation[i];
+			for (int32 k = 0; k < FMath::Min(R.NeighbourCount, Cands.Num()); ++k) { Out.Add(Cands[k].Index); }
+		}
+	}
+
+	// Adultes simules de chaque maison (position de lieu -> Id), dans l'ordre de Population.
+	void BondAdultsByHouse(const FSimWorld& World, TArray<TArray<FNpcId>>& Out)
+	{
+		Out.Reset();
+		Out.SetNum(World.Locations.Num());
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 L = (int32)R.State.Home.Value - 1;
+			if (Out.IsValidIndex(L) && BondIsAdult(World, R)) { Out[L].Add(R.Identity.Id); }
+		}
+	}
+}
+
+// =====================================================================
+//  Opinions fusionnees
+// =====================================================================
+int32 RoundedOpinionValue(const FOpinionModifier& M, FSimTime Now)
+{
+	if (M.Duration == 0) { return M.BaseValue; }
+	const FSimTime Elapsed = Now - M.Start;
+	if (Elapsed < 0 || Elapsed >= M.Duration) { return 0; }
+	// Arrondi au plus proche : avec une troncature, 10 devient 9 des le lendemain et +1 par jour ne progresserait jamais.
+	const int64 Abs = FMath::Abs((int64)M.BaseValue);
+	const int64 V = (Abs * (M.Duration - Elapsed) + M.Duration / 2) / M.Duration;
+	return (int32)(M.BaseValue < 0 ? -V : V);
+}
+
+int32 SharedTimeOf(const FSimWorld& World, FNpcId Holder, FNpcId Target)
+{
+	const int32 P = BondFindLink(World, BondPopIndexOf(World, Holder), Target);
+	return P != INDEX_NONE && !World.Opinions[P].IsExpired(World.Now) ? World.Opinions[P].ValueAt(World.Now) : 0;
+}
+
+int32 CountLinks(const FSimWorld& World, FNpcId Holder)
+{
+	const TArray<FSimLinkRef>* Links = BondLinksOf(World, BondPopIndexOf(World, Holder));
+	return Links ? Links->Num() : 0;
+}
+
+void MergeOpinion(FSimWorld& World, FNpcId Holder, FNpcId Target, EOpinionReason Reason, int32 Delta, int32 Cap, FSimTime Duration)
+{
+	if (!Holder.IsValid() || !Target.IsValid() || Holder == Target) { return; }
+	const FSimTime Now = World.Now;
+	const bool bLink = Reason == EOpinionReason::SharedTime;
+	const int32 HolderIndex = BondPopIndexOf(World, Holder);
+
+	// 1. La ligne existante (meme paire, meme raison) : on la met a jour sur place.
+	int32 Existing = INDEX_NONE;
+	if (bLink) { Existing = BondFindLink(World, HolderIndex, Target); }
+	else if (const TArray<int32>* Positions = World.OpinionsByPair.Find(MakeOpinionPairKey(Holder, Target)))
+	{
+		for (const int32 P : *Positions) { if (World.Opinions.IsValidIndex(P) && World.Opinions[P].Reason == Reason) { Existing = P; } }
+	}
+	if (Existing != INDEX_NONE)
+	{
+		FOpinionModifier& M = World.Opinions[Existing];
+		const int32 New = FMath::Clamp(RoundedOpinionValue(M, Now) + Delta, -Cap, Cap);
+		M.BaseValue = (int16)New;
+		M.Start = Now;
+		M.Duration = FMath::Max<FSimTime>(0, Duration);
+		if (bLink && New == 0 && World.LinksOfIndex.IsValidIndex(HolderIndex))
+		{
+			World.LinksOfIndex[HolderIndex].RemoveAll([Existing](const FSimLinkRef& L) { return L.Opinion == Existing; });   // stable
+		}
+		if (bLink) { BondRefreshClose(World, HolderIndex); }
+		return;
+	}
+	const int32 Value = FMath::Clamp(Delta, -Cap, Cap);
+	if (Value == 0) { return; }
+
+	// 2. Un nouveau lien : au-dela du plafond, le plus faible sort (a egalite, le plus grand Id).
+	if (bLink && HolderIndex != INDEX_NONE)
+	{
+		if (World.LinksOfIndex.Num() <= HolderIndex) { World.LinksOfIndex.SetNum(World.Population.Num()); }
+		TArray<FSimLinkRef>& Links = World.LinksOfIndex[HolderIndex];
+		if (Links.Num() >= World.Bond.MaxLinks)
+		{
+			int32 Weakest = INDEX_NONE, WeakValue = MAX_int32;
+			uint32 WeakId = 0;
+			for (int32 k = 0; k < Links.Num(); ++k)
+			{
+				const FOpinionModifier& M = World.Opinions[Links[k].Opinion];
+				const int32 V = RoundedOpinionValue(M, Now);
+				if (V < WeakValue || (V == WeakValue && M.Target.Value > WeakId)) { Weakest = k; WeakValue = V; WeakId = M.Target.Value; }
+			}
+			if (Weakest == INDEX_NONE || Value < WeakValue || (Value == WeakValue && Target.Value > WeakId)) { return; }   // le nouveau est le plus faible
+			FOpinionModifier& Out = World.Opinions[Links[Weakest].Opinion];
+			Out.BaseValue = 0;                                      // marque : expire, le menage annuel l'enlevera
+			Out.Start = 0;
+			Out.Duration = 1;
+			Links.RemoveAt(Weakest);
+		}
+	}
+	FOpinionModifier M;
+	M.Holder = Holder;
+	M.Target = Target;
+	M.Reason = Reason;
+	M.BaseValue = (int16)Value;
+	M.Start = Now;
+	M.Duration = FMath::Max<FSimTime>(0, Duration);
+	const int32 Position = World.Opinions.Add(M);
+	World.OpinionsByPair.FindOrAdd(MakeOpinionPairKey(Holder, Target)).Add(Position);
+	if (bLink && World.LinksOfIndex.IsValidIndex(HolderIndex))
+	{
+		World.LinksOfIndex[HolderIndex].Add({ Position, BondPopIndexOf(World, Target) });
+		BondRefreshClose(World, HolderIndex);
+	}
+}
+
+// =====================================================================
+//  Amitie
+// =====================================================================
+int32 MaxFriendsFor(int32 S)
+{
+	S = FMath::Clamp(S, -100, 100);
+	return FMath::Clamp(5 + S * FMath::Abs(S) * 5 / 10000, 2, 10);
+}
+
+void FriendCandidates(const FSimWorld& World, FNpcId Id, TArray<FNpcId>& Out)
+{
+	Out.Reset();
+	const int32 Index = BondPopIndexOf(World, Id);
+	const TArray<FSimLinkRef>* Links = BondLinksOf(World, Index);
+	if (!Links || Links->Num() == 0) { return; }
+	const FNpcRecord& Me = World.Population[Index];
+	struct FC { int32 Opinion; uint32 Id; };
+	TArray<FC, TInlineAllocator<16>> C;
+	for (const FSimLinkRef& L : *Links)
+	{
+		const FNpcId T = World.Opinions[L.Opinion].Target;
+		const FNpcRecord* Other = World.Population.IsValidIndex(L.Target) ? &World.Population[L.Target] : nullptr;
+		if (!Other || !IsSimulatedNpc(*Other) || BondSameFamily(Me, *Other)) { continue; }
+		const int32 Op = GetOpinion(World, Id, T, World.Now);
+		if (Op >= World.Bond.FriendOpinion) { C.Add({ Op, T.Value }); }
+	}
+	C.Sort([](const FC& A, const FC& B) { return A.Opinion != B.Opinion ? A.Opinion > B.Opinion : A.Id < B.Id; });
+	const int32 Max = MaxFriendsFor(PersonalityAt(World, Me, EPersonalityAxis::Sociability));
+	for (int32 k = 0; k < FMath::Min(Max, C.Num()); ++k) { Out.Add(FNpcId(C[k].Id)); }
+}
+
+bool AreFriends(const FSimWorld& World, FNpcId A, FNpcId B)
+{
+	if (A == B) { return false; }
+	TArray<FNpcId> ListA, ListB;
+	FriendCandidates(World, A, ListA);
+	if (!ListA.Contains(B)) { return false; }
+	FriendCandidates(World, B, ListB);
+	return ListB.Contains(A);
+}
+
+void FriendsOf(const FSimWorld& World, FNpcId Id, TArray<FNpcId>& Out)
+{
+	TArray<FNpcId> Mine, Theirs;
+	FriendCandidates(World, Id, Mine);
+	Out.Reset();
+	for (const FNpcId Other : Mine)
+	{
+		FriendCandidates(World, Other, Theirs);
+		if (Theirs.Contains(Id)) { Out.Add(Other); }
+	}
+}
+
+// =====================================================================
+//  Branchements
+// =====================================================================
+void RebuildBondLinks(FSimWorld& World)
+{
+	World.LinksOfIndex.Reset();
+	World.LinksOfIndex.SetNum(World.Population.Num());
+	for (int32 P = 0; P < World.Opinions.Num(); ++P)                // ordre du tableau = ordre des ajouts
+	{
+		const FOpinionModifier& M = World.Opinions[P];
+		if (!BondIsLink(M)) { continue; }
+		const int32 Index = BondPopIndexOf(World, M.Holder);
+		if (World.LinksOfIndex.IsValidIndex(Index)) { World.LinksOfIndex[Index].Add({ P, BondPopIndexOf(World, M.Target) }); }
+	}
+	World.CloseOfIndex.Reset();
+	World.CloseOfIndex.SetNum(World.Population.Num());
+	for (int32 i = 0; i < World.Population.Num(); ++i) { BondRefreshClose(World, i); }
+}
+
+void RebuildBondDerived(FSimWorld& World)
+{
+	RebuildBondLinks(World);
+	World.OccupantsOfLocation.Reset();
+	World.OccupantsOfLocation.SetNum(World.Locations.Num());
+	World.RelaxUntil.Reset();
+	World.RelaxUntil.SetNumZeroed(World.Population.Num());
+	World.RelaxMaxEnd = 0;
+	for (int32 i = 0; i < World.Population.Num(); ++i)              // ordre de Population, puis tri par Id
+	{
+		const FNpcRecord& R = World.Population[i];
+		const FNpcActivity& A = R.State.Activity;
+		const int32 L = (int32)A.Location.Value - 1;
+		if (World.OccupantsOfLocation.IsValidIndex(L) && BondIsThere(R, A.Location, World.Now)) { World.OccupantsOfLocation[L].Add({ R.Identity.Id, i }); }
+		if (A.Type == ENpcActivity::Relax && A.Location == World.RelaxLocation) { World.RelaxUntil[i] = A.End; World.RelaxMaxEnd = FMath::Max(World.RelaxMaxEnd, A.End); }
+	}
+	for (TArray<FSimOccupant>& List : World.OccupantsOfLocation) { List.Sort([](const FSimOccupant& A, const FSimOccupant& B) { return A.Id.Value < B.Id.Value; }); }
+	BondBuildNeighbours(World);
+}
+
+void BondOnDailyLifeEnabled(FSimWorld& World)
+{
+	if (!BondOn(World)) { return; }
+	RebuildBondDerived(World);
+	const FBondRules& R = World.Bond;
+
+	// Collegues : par lieu de travail (hors champs : on y travaille en famille, et les voisins suffisent).
+	TArray<FLocationId> WorkplaceOfJob;
+	for (const FSimLocation& L : World.Locations)
+	{
+		const int32 J = (int32)L.Job.Value;
+		if (L.Kind != ELocationKind::Workplace || J <= 0) { continue; }
+		if (WorkplaceOfJob.Num() <= J) { WorkplaceOfJob.SetNum(J + 1); }
+		if (!WorkplaceOfJob[J].IsValid()) { WorkplaceOfJob[J] = L.Id; }
+	}
+	TArray<TArray<FNpcId>> Workers;
+	Workers.SetNum(World.Locations.Num());
+	TArray<int32> WorkIndexOf;
+	WorkIndexOf.Init(INDEX_NONE, World.Population.Num());
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& P = World.Population[i];
+		const int32 J = (int32)P.State.Job.Value;
+		if (!BondIsAdult(World, P) || !WorkplaceOfJob.IsValidIndex(J) || !WorkplaceOfJob[J].IsValid()) { continue; }
+		const int32 L = (int32)WorkplaceOfJob[J].Value - 1;
+		if (BondIsField(World, WorkplaceOfJob[J])) { continue; }
+		Workers[L].Add(P.Identity.Id);
+		WorkIndexOf[i] = L;
+	}
+	TArray<TArray<FNpcId>> Adults;
+	BondAdultsByHouse(World, Adults);
+
+	const FSimTime Duration = (FSimTime)R.SharedTimeDays * SimTime::Day;
+	TArray<FNpcId> Cands;
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& P = World.Population[i];
+		if (!BondIsAdult(World, P)) { continue; }
+		const FNpcId Me = P.Identity.Id;
+		Cands.Reset();
+		const int32 H = (int32)P.State.Home.Value - 1;
+		if (World.NeighboursOfLocation.IsValidIndex(H))
+		{
+			for (const int32 N : World.NeighboursOfLocation[H]) { Cands.Append(Adults[N]); }
+		}
+		if (WorkIndexOf[i] != INDEX_NONE)
+		{
+			for (const FNpcId W : Workers[WorkIndexOf[i]])
+			{
+				const FNpcRecord* O = World.FindNpc(W);
+				if (W != Me && O && O->State.Home != P.State.Home) { Cands.Add(W); }
+			}
+		}
+		Cands.Sort([](FNpcId A, FNpcId B) { return A.Value < B.Value; });
+		for (int32 k = Cands.Num() - 1; k > 0; --k) { if (Cands[k] == Cands[k - 1]) { Cands.RemoveAt(k); } }
+		if (Cands.Num() == 0) { continue; }
+		FSimRandom Rng = BondRng(World, 1, Me.Value, (uint64)World.Now);
+		const int32 Want = FMath::Min(Cands.Num(), (int32)Rng.RangeInt(R.SeedLinksMin, R.SeedLinksMax));
+		for (int32 k = 0; k < Want; ++k)                             // tirage sans remise
+		{
+			const int32 Pick = k + (int32)Rng.RangeInt(0, Cands.Num() - 1 - k);
+			Cands.Swap(k, Pick);
+			if (SharedTimeOf(World, Me, Cands[k]) > 0) { continue; }   // deja lie par l'autre : on ne double pas
+			MergeOpinion(World, Me, Cands[k], EOpinionReason::SharedTime, R.SeedLinkValue, R.SharedTimeCap, Duration);
+			MergeOpinion(World, Cands[k], Me, EOpinionReason::SharedTime, R.SeedLinkValue, R.SharedTimeCap, Duration);
+		}
+	}
+}
+
+void BondOnActivityStart(FSimWorld& World, FNpcRecord& Me)
+{
+	if (!BondOn(World)) { return; }
+	const FNpcActivity& A = Me.State.Activity;
+	const int32 MyIndex = BondPopIndex(World, Me);
+	if (World.RelaxUntil.Num() < World.Population.Num()) { World.RelaxUntil.SetNumZeroed(World.Population.Num()); }
+	if (World.RelaxUntil.IsValidIndex(MyIndex))
+	{
+		// Seulement une indication : la lecture verifie l'activite (une interruption ne passe pas par ici).
+		const bool bRelax = A.Type == ENpcActivity::Relax && A.Location == World.RelaxLocation;
+		World.RelaxUntil[MyIndex] = bRelax ? A.End : 0;
+		if (bRelax) { World.RelaxMaxEnd = FMath::Max(World.RelaxMaxEnd, A.End); }
+	}
+	if (!BondShareable(A.Type) || !A.Location.IsValid() || World.Bond.MaxScan <= 0) { return; }
+	// Cuisiner chez soi : on n'y croise que les siens (exclus) ; inutile de tenir la liste des occupants d'une maison.
+	if (A.Type == ENpcActivity::Work && A.Location == Me.State.Home) { return; }
+	TArray<FSimOccupant>* List = BondOccupants(World, A.Location);
+	if (!List) { return; }
+	BondPrune(World, *List, A.Location);
+	const FBondRules& R = World.Bond;
+	const FNpcId MyId = Me.Identity.Id;
+	const int32 Num = List->Num();                                  // ceux qui y sont deja (lui pas encore inscrit)
+	BondInsertSorted(*List, MyId, MyIndex);
+	if (Num == 0 || BondCountToday(World, MyId) >= R.MaxEncountersPerDay) { return; }
+
+	// Lire au plus MaxScan occupants, a partir d'une position tiree a cle, en boucle.
+	FSimRandom Rng = BondRng(World, 2, MyId.Value, (uint64)World.Now);
+	const int32 Start = (int32)Rng.RangeInt(0, FMath::Max(0, List->Num() - 1));
+	const FSimTime Delay = (FSimTime)R.EncounterDelayMinutes * BondMinute;
+	struct FPick { FNpcId Id; FSimTime When; int32 Weight; };
+	TArray<FPick, TInlineAllocator<8>> Picks;
+	for (int32 k = 0; k < FMath::Min(R.MaxScan, List->Num()); ++k)
+	{
+		const FSimOccupant& Occ = (*List)[(Start + k) % List->Num()];
+		const FNpcId Other = Occ.Id;
+		if (Other == MyId) { continue; }
+		const FNpcRecord* O = World.Population.IsValidIndex(Occ.Index) ? &World.Population[Occ.Index] : nullptr;
+		if (!O || O->State.Home == Me.State.Home || BondMetToday(World, MyId, Other) || BondCountToday(World, Other) >= R.MaxEncountersPerDay) { continue; }
+		const FSimTime When = FMath::Max(A.Arrive, O->State.Activity.Arrive) + Delay;
+		if (A.End < When + Delay || O->State.Activity.End < When + Delay) { continue; }
+		const int32 P = BondFindLink(World, MyIndex, Other);
+		const int32 Link = P != INDEX_NONE ? FMath::Max(0, RoundedOpinionValue(World.Opinions[P], World.Now)) : 0;
+		Picks.Add({ Other, When, 1000 + R.WeightPerOpinion * Link });
+	}
+	for (int32 n = 0; n < R.MaxPicks && Picks.Num() > 0 && BondCountToday(World, MyId) < R.MaxEncountersPerDay; ++n)
+	{
+		int64 Total = 0;
+		for (const FPick& P : Picks) { Total += P.Weight; }
+		int64 Roll = Rng.RangeInt(0, Total - 1);
+		int32 Chosen = 0;
+		for (; Chosen < Picks.Num() - 1; ++Chosen) { Roll -= Picks[Chosen].Weight; if (Roll < 0) { break; } }
+		const FPick P = Picks[Chosen];
+		Picks.RemoveAt(Chosen);
+		ScheduleEvent(World, P.When, ESimEventType::Encounter, MyId, P.Id);
+		BondCountUp(World, MyId);
+		BondCountUp(World, P.Id);
+		BondMarkMet(World, MyId, P.Id);
+		++World.EncountersScheduled;
+	}
+}
+
+void ExecuteEncounter(FSimWorld& World, const FSimEvent& Event)
+{
+	if (!BondOn(World)) { return; }
+	const FNpcRecord* A = World.FindNpc(Event.Primary);
+	const FNpcRecord* B = World.FindNpc(Event.Secondary);
+	if (!A || !B) { return; }
+	const FLocationId Where = A->State.Activity.Location;
+	// Ils doivent y etre encore, arrives, et l'activite ne doit pas avoir ete interrompue.
+	if (!BondIsThere(*A, Where, World.Now) || !BondIsThere(*B, Where, World.Now)) { return; }
+	if (A->State.Activity.Arrive > World.Now || B->State.Activity.Arrive > World.Now) { return; }
+	const int32 Gain = BondGain(World, A->State.Activity.Type, B->State.Activity.Type, Where);
+	BondMeet(World, Event.Primary, Event.Secondary, Gain);
+	++World.EncountersMet;
+}
+
+void BondVillageDay(FSimWorld& World)
+{
+	World.EncountersToday.Reset();
+	World.PairsMetToday.Reset();
+	if (!BondOn(World)) { return; }
+	if (World.NeighboursBuiltFor != World.Locations.Num()) { BondBuildNeighbours(World); }
+	if (World.Bond.GainNeighbour <= 0) { return; }
+
+	// Chaque foyer salue UN voisin : le numero (Jour + IdMaison) % 6. Un adulte de chaque cote, tire a cle.
+	TArray<TArray<FNpcId>> Adults;
+	BondAdultsByHouse(World, Adults);
+	const int64 Day = World.Now / SimTime::Day;
+	for (int32 h = 0; h < World.Locations.Num(); ++h)
+	{
+		if (Adults[h].Num() == 0 || !World.NeighboursOfLocation.IsValidIndex(h) || World.NeighboursOfLocation[h].Num() == 0) { continue; }
+		const TArray<int32>& Near = World.NeighboursOfLocation[h];
+		const int32 N = Near[(int32)((Day + World.Locations[h].Id.Value) % Near.Num())];
+		if (Adults[N].Num() == 0) { continue; }
+		FSimRandom Rng = BondRng(World, 3, World.Locations[h].Id.Value, (uint64)Day);
+		const FNpcId Mine = Adults[h][(int32)Rng.RangeInt(0, Adults[h].Num() - 1)];
+		const FNpcId Theirs = Adults[N][(int32)Rng.RangeInt(0, Adults[N].Num() - 1)];
+		BondMeet(World, Mine, Theirs, World.Bond.GainNeighbour);
+		++World.NeighbourGreetings;
+	}
+}
+
+// =====================================================================
+//  Ce que les liens changent dans les choix
+// =====================================================================
+int32 BondRelaxPerMille(const FSimWorld& World, const FNpcRecord& Me)
+{
+	if (!BondOn(World) || !World.RelaxLocation.IsValid() || World.Bond.TavernFriendBonus <= 0) { return 1000; }
+	const int32 L = (int32)World.RelaxLocation.Value - 1;
+	// Filtre rapide, jamais faux dans le mauvais sens : apres la plus tardive des fins de soiree, personne n'y boit.
+	if (World.RelaxMaxEnd <= World.Now || !World.Locations.IsValidIndex(L) || World.Locations[L].Occupants <= 0) { return 1000; }
+	const int32 MyIndex = BondPopIndex(World, Me);
+	if (!World.CloseOfIndex.IsValidIndex(MyIndex)) { return 1000; }
+	const FSimCloseLinks& Close = World.CloseOfIndex[MyIndex];
+	const FBondRules& R = World.Bond;
+	const FSimTime Now = World.Now;
+	int32 Bonus = 0;
+	for (const FSimLinkRef& Link : Close.Link)
+	{
+		if (Link.Opinion == INDEX_NONE) { break; }
+		// RelaxUntil n'est qu'un filtre rapide : on confirme sur l'activite elle-meme.
+		if (!World.RelaxUntil.IsValidIndex(Link.Target) || World.RelaxUntil[Link.Target] <= Now) { continue; }
+		const FNpcRecord& O = World.Population[Link.Target];
+		if (O.State.Activity.Type != ENpcActivity::Relax || !BondIsThere(O, World.RelaxLocation, Now)) { continue; }
+		if (World.Opinions[Link.Opinion].ValueAt(Now) < R.TavernFriendLink) { continue; }
+		Bonus = FMath::Min(R.TavernFriendMax, Bonus + R.TavernFriendBonus);
+	}
+	return 1000 + Bonus;
+}
+
+int32 BondHelpPerMille(const FSimWorld& World, const FNpcRecord& Me, FLocationId OwnerHome)
+{
+	if (!BondOn(World) || !OwnerHome.IsValid()) { return 1000; }
+	const TArray<FSimLinkRef>* Links = BondLinksOf(World, BondPopIndex(World, Me));
+	if (!Links) { return 1000; }
+	// Le lien le plus fort avec quelqu'un de ce foyer (le temps partage : la famille a deja ses propres raisons d'aider).
+	int32 Best = 0;
+	for (const FSimLinkRef& Link : *Links)
+	{
+		if (World.Population.IsValidIndex(Link.Target) && World.Population[Link.Target].State.Home == OwnerHome)
+		{
+			Best = FMath::Max(Best, World.Opinions[Link.Opinion].ValueAt(World.Now));
+		}
+	}
+	const FBondRules& R = World.Bond;
+	return FMath::Clamp(1000 + R.HelpPerOpinion * Best, R.HelpMin, R.HelpMax);
+}
+
+// =====================================================================
+//  Debug
+// =====================================================================
+FString DescribeBonds(const FSimWorld& World)
+{
+	int32 Adults = 0, Links = 0, WithLink = 0, Live = 0;
+	int32 MaxHist[11] = {}, FriendHist[11] = {};
+	int32 FriendPairs = 0;
+	TArray<FNpcId> Friends;
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (!BondIsAdult(World, R)) { continue; }
+		++Adults;
+		const TArray<FSimLinkRef>* L = BondLinksOf(World, i);
+		const int32 N = L ? L->Num() : 0;
+		Links += N;
+		WithLink += N > 0 ? 1 : 0;
+		if (L) { for (const FSimLinkRef& K : *L) { Live += World.Opinions[K.Opinion].IsExpired(World.Now) ? 0 : 1; } }
+		++MaxHist[MaxFriendsFor(PersonalityAt(World, R, EPersonalityAxis::Sociability))];
+		FriendsOf(World, R.Identity.Id, Friends);
+		++FriendHist[FMath::Min(10, Friends.Num())];
+		FriendPairs += Friends.Num();
+	}
+	int64 Index = 0;
+	for (const TArray<FSimLinkRef>& L : World.LinksOfIndex) { Index += 16 + (int64)L.Max() * sizeof(FSimLinkRef); }
+	for (const TArray<FSimOccupant>& L : World.OccupantsOfLocation) { Index += 16 + (int64)L.Max() * sizeof(FSimOccupant); }
+	Index += (int64)World.RelaxUntil.Max() * sizeof(FSimTime);
+	Index += (int64)World.CloseOfIndex.Max() * sizeof(FSimCloseLinks);
+	for (const TArray<int32>& L : World.NeighboursOfLocation) { Index += 16 + (int64)L.Max() * sizeof(int32); }
+	FString Text = FString::Printf(TEXT("Liens : %d adultes, %d avec au moins un lien, %d liens (%d encore vivants), %.1f par adulte ; %d amities (paires)\n"),
+		Adults, WithLink, Links, Live, Adults > 0 ? (double)Links / Adults : 0.0, FriendPairs / 2);
+	Text += TEXT("  Amis au plus (selon la sociabilite) :");
+	for (int32 k = 2; k <= 10; ++k) { Text += FString::Printf(TEXT(" %d:%d"), k, MaxHist[k]); }
+	Text += TEXT("\n  Amis reels :");
+	for (int32 k = 0; k <= 10; ++k) { Text += FString::Printf(TEXT(" %d:%d"), k, FriendHist[k]); }
+	Text += FString::Printf(TEXT("\n  Rencontres : %lld programmees, %lld faites, %lld voisins salues ; aujourd'hui %d compteurs, %d paires"),
+		(long long)World.EncountersScheduled, (long long)World.EncountersMet, (long long)World.NeighbourGreetings, World.EncountersToday.Num(), World.PairsMetToday.Num());
+	Text += FString::Printf(TEXT("\n  Octets : opinions %d x %d ; index derives %lld (%.1f par adulte)"),
+		World.Opinions.Num(), (int32)sizeof(FOpinionModifier), Index, Adults > 0 ? (double)Index / Adults : 0.0);
+	return Text;
+}
+
+FString FormatBondSheet(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R) { return TEXT("  Liens : inconnu"); }
+	FString Text = FString::Printf(TEXT("  Liens (amis au plus %d) :"), MaxFriendsFor(PersonalityAt(World, *R, EPersonalityAxis::Sociability)));
+	if (const TArray<FSimLinkRef>* Links = BondLinksOf(World, BondPopIndexOf(World, Id)))
+	{
+		for (const FSimLinkRef& L : *Links)
+		{
+			const FOpinionModifier& M = World.Opinions[L.Opinion];
+			Text += FString::Printf(TEXT(" %u (temps %d, opinion %+d%s)"), M.Target.Value, M.ValueAt(World.Now), GetOpinion(World, Id, M.Target, World.Now),
+				AreFriends(World, Id, M.Target) ? TEXT(", ami") : TEXT(""));
+		}
+	}
+	return Text;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimEncounterCount& C)
+{
+	Ar << C.Npc;
+	Ar << C.Count;
+	return Ar;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp
index df3dbfe..f2e70e9 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp
@@ -1,5 +1,6 @@
 #include "Sim/SimDailyLife.h"
 #include "Sim/SimEmotion.h"
+#include "Sim/SimBond.h"
 #include "Sim/SimWorld.h"
 #include "Sim/SimUtility.h"
 #include "Sim/SimMind.h"
@@ -127,6 +128,7 @@ namespace
 		}
 
 		A.EndEventSeq = ScheduleEvent(W, A.End, ESimEventType::ActivityEnd, R.Identity.Id);
+		BondOnActivityStart(W, R);                             // phase 8 : qui est deja la (rencontres)
 		++W.DailyActions[(int32)A.Type];
 		DLLog(W, ESimLogKind::Start, R, 0);
 		NoteActivityStart(W, R.Identity.Id, A.Type);           // l'habitude de son heure (SimMind.h)
@@ -602,6 +604,7 @@ void EnableDailyLife(FSimWorld& World)
 		ScheduleEvent(World, NextTimeOfDay(World.Now, 3 * SimTime::Hour), ESimEventType::VillageDay, FNpcId());
 	}
 	World.bDailyLifeEnabled = true;
+	BondOnDailyLifeEnabled(World);                             // phase 8 : liens de depart, AVANT les premieres activites
 	// Ordre du TABLEAU ; un flux par PNJ, derive de son Id : ajouter un PNJ ne change pas les autres.
 	for (int32 i = 0; i < World.Population.Num(); ++i)
 	{
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp
index 0f8a7cb..d9bb09e 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp
@@ -1,6 +1,7 @@
 #include "Sim/SimFarm.h"
 #include "Sim/SimWorld.h"
 #include "Sim/SimTenure.h"
+#include "Sim/SimBond.h"
 #include "Sim/SimArchive.h"
 #include "Sim/SimCalendar.h"
 #include "ProfilingDebugging/CpuProfilerTrace.h"
@@ -244,6 +245,7 @@ namespace
 			Best.Minutes = FMath::Clamp(Left, 60, Session);
 			Best.Urgency = Urgency;
 			Best.bHelp = !bOwner;
+			Best.Owner = P.Home;
 		};
 
 		if (P.PrepMinutesLeft > 0)
@@ -669,6 +671,7 @@ void ExecuteVillageDay(FSimWorld& World)
 	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_VillageDay);
 	const FFarmRules& Rules = World.Farm;
 	const FSimDate Date = SimCalendar::ToDate(World.Now);
+	BondVillageDay(World);                                     // phase 8 : compteurs de rencontres du jour, voisins salues
 	CountMouths(World);
 	ExpirePausedWork(World);                                   // un travail laisse en plan trop longtemps est abandonne
 	CompactMoods(World);                                       // phase 7 : les dossiers d'humeur vides s'en vont
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp
index c32bfe3..02ebf24 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp
@@ -386,7 +386,7 @@ const TCHAR* ScoreTermName(EScoreTerm Term)
 {
 	static const TCHAR* Names[] = { TEXT("-"), TEXT("capable"), TEXT("zele"), TEXT("gout"), TEXT("urgence"), TEXT("vivres"), TEXT("faim"),
 		TEXT("fatigue"), TEXT("nuit"), TEXT("stress"), TEXT("soir"), TEXT("place"), TEXT("elan"), TEXT("habitude"), TEXT("projet"),
-		TEXT("sociable"), TEXT("famille"), TEXT("danger"), TEXT("emotion"), TEXT("phobie"), TEXT("rupture"), TEXT("chagrin") };
+		TEXT("sociable"), TEXT("famille"), TEXT("danger"), TEXT("emotion"), TEXT("phobie"), TEXT("rupture"), TEXT("chagrin"), TEXT("amitie") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EScoreTerm::Count, "un nom par terme");
 	return (int32)Term < (int32)EScoreTerm::Count ? Names[(int32)Term] : TEXT("?");
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp
index 7033c7c..b46443d 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp
@@ -2,6 +2,7 @@
 #include "Sim/SimWorld.h"
 #include "Sim/SimArchive.h"
 #include "Npc/NpcRecord.h"
+#include "Sim/SimBond.h"
 
 DEFINE_LOG_CATEGORY_STATIC(LogSimSocial, Log, All);
 
@@ -69,12 +70,14 @@ namespace
 		case EOpinionReason::LandDispute:   return TEXT("LandDispute");
 		case EOpinionReason::Quarrel:       return TEXT("Quarrel");
 		case EOpinionReason::Hosting:       return TEXT("Hosting");
+		case EOpinionReason::SharedTime:    return TEXT("SharedTime");
 		case EOpinionReason::Count:         break;
 		}
 		return TEXT("?");
 	}
 
-	void AddComputedLine(TArray<FOpinionLine>& Out, EOpinionReason Reason, int32 Value)
+	template <typename TAlloc>
+	void AddComputedLine(TArray<FOpinionLine, TAlloc>& Out, EOpinionReason Reason, int32 Value)
 	{
 		FOpinionLine Line;
 		Line.Reason = Reason;
@@ -83,7 +86,8 @@ namespace
 	}
 
 	// Les raisons CALCULEES de l'opinion de A sur B, dans un ordre FIXE.
-	void ComputeOpinionLines(const FSimWorld& World, FNpcId A, FNpcId B, TArray<FOpinionLine>& Out)
+	template <typename TAlloc>
+	void ComputeOpinionLines(const FSimWorld& World, FNpcId A, FNpcId B, TArray<FOpinionLine, TAlloc>& Out)
 	{
 		const FNpcRecord* RecordA = World.FindNpc(A);
 		const FNpcRecord* RecordB = World.FindNpc(B);
@@ -234,16 +238,31 @@ TArray<FOpinionLine> ExplainOpinion(const FSimWorld& World, FNpcId Holder, FNpcI
 	return Lines;
 }
 
-int32 GetOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now)
+int32 GetOpinionExcept(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now, EOpinionReason Skip)
 {
+	// Les memes lignes qu'ExplainOpinion, sans allocation (appele des millions de fois) ; Skip = Count : toutes.
+	TArray<FOpinionLine, TInlineAllocator<16>> Lines;
+	ComputeOpinionLines(World, Holder, Target, Lines);
 	int32 Total = 0;
-	for (const FOpinionLine& Line : ExplainOpinion(World, Holder, Target, Now))   // UNE seule source de verite
+	for (const FOpinionLine& Line : Lines) { Total += Line.Reason != Skip ? Line.Value : 0; }
+	if (const TArray<int32>* Positions = World.OpinionsByPair.Find(MakeOpinionPairKey(Holder, Target)))
 	{
-		Total += Line.Value;
+		for (const int32 Position : *Positions)
+		{
+			if (!World.Opinions.IsValidIndex(Position)) { continue; }
+			const FOpinionModifier& Modifier = World.Opinions[Position];
+			if (Modifier.Reason == Skip || Modifier.IsExpired(Now)) { continue; }
+			Total += Modifier.ValueAt(Now);
+		}
 	}
 	return FMath::Clamp(Total, -100, 100);
 }
 
+int32 GetOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now)
+{
+	return GetOpinionExcept(World, Holder, Target, Now, EOpinionReason::Count);   // meme somme qu'ExplainOpinion, bornee
+}
+
 FString FormatOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now)
 {
 	const TArray<FOpinionLine> Lines = ExplainOpinion(World, Holder, Target, Now);
@@ -448,6 +467,7 @@ void CompactSocial(FSimWorld& World)
 		});
 
 	RebuildSocialIndex(World);                                  // les positions ont change : index a refaire
+	RebuildBondLinks(World);                                    // phase 8 : les liens pointent aussi dans Opinions
 }
 
 // =====================================================================
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp
index c1daea5..37a9ae3 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp
@@ -2,6 +2,7 @@
 #include "Sim/SimWorld.h"
 #include "Sim/SimMind.h"
 #include "Sim/SimEmotion.h"
+#include "Sim/SimBond.h"
 
 // =====================================================================
 //  Courbes et combinaison
@@ -157,6 +158,7 @@ void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& R, FActivity
 			UtilApply(O, EScoreTerm::Interest, UtilInterest(R, EInterest::Nature));
 			UtilApply(O, EScoreTerm::Urgency, 600 + Task.Urgency * 6 / 10);
 			UtilApply(O, EScoreTerm::Project, UtilProject(World, Mind, EProjectType::ReserveGrain, +1) * UtilProject(World, Mind, EProjectType::Rest, -1) / One);
+			if (Task.bHelp) { UtilApply(O, EScoreTerm::Bond, BondHelpPerMille(World, R, Task.Owner)); }   // phase 8 : on aide plus volontiers un proche
 		}
 	}
 
@@ -262,6 +264,7 @@ void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& R, FActivity
 		UtilApply(O, EScoreTerm::Sociability, PersonalityWeight(P[(int32)EPersonalityAxis::Sociability]));
 		UtilApply(O, EScoreTerm::Interest, UtilInterest(R, EInterest::Festivity));
 		UtilApply(O, EScoreTerm::Project, UtilProject(World, Mind, EProjectType::SaveMoney, -1));   // la biere coute
+		UtilApply(O, EScoreTerm::Bond, BondRelaxPerMille(World, R));   // phase 8 : des proches y sont deja
 	}
 
 	// --- Rendre visite a la famille : le temps libre d'un sociable. Seulement si le projet est actif ---
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp
index dd97f24..ffbfebd 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp
@@ -2,6 +2,7 @@
 #include "Sim/SimSocial.h"
 #include "Sim/SimPlaces.h"
 #include "Sim/SimEmotion.h"
+#include "Sim/SimBond.h"
 #include "Random/SimSeed.h"
 #include "Sim/SimArchive.h"
 #include "Serialization/CustomVersion.h"
@@ -31,6 +32,7 @@ namespace
 		SimWorldBelief = 7,                                   // + croyances des foyers sur la terre, clients de la taverne
 		SimWorldMind = 8,                                     // + habitudes et projets (esprits), travaux laisses en plan
 		SimWorldEmotion = 9,                                  // + emotions, marques de vie, phobies, ruptures, cimetiere
+		SimWorldBond = 10,                                    // + rencontres du jour (plafond par personne, paires deja vues)
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
 		SimWorldLatest = SimWorldLatestPlusOne - 1
@@ -386,6 +388,7 @@ void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params, const
 	World.Belief = Config.Belief;
 	World.Mind = Config.Mind;
 	World.Emotion = Config.Emotion;
+	World.Bond = Config.Bond;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
 	World.Weather = Config.Weather.IsValid() ? Config.Weather : MakeShared<FSimSimpleWeather>(World.WorldSeed);
@@ -416,6 +419,7 @@ void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params, const
 	}
 	World.InitialMoneyTotal = TotalMoney(World);                   // reference de l'invariant "argent constant", bourses comprises
 	RebuildEmotionDerived(World);                                  // valeurs de naissance de tout le village
+	RebuildBondDerived(World);                                     // phase 8 : voisins (aucun lien encore : l'histoire n'en cree pas)
 
 	// Nombre d'enfants par mere, en UN seul parcours. Le TMap ne sert qu'a des recherches,
 	// jamais a un parcours : son ordre n'influence donc aucune decision.
@@ -483,6 +487,7 @@ int32 AdvanceSimTo(FSimWorld& World, FSimTime Target)
 		case ESimEventType::ActivityEnd:     ExecuteActivityEnd(World, Event, Rng);     break;
 		case ESimEventType::VillageDay:      ExecuteVillageDay(World);                  break;
 		case ESimEventType::Shock:           ExecuteShock(World);                       break;
+		case ESimEventType::Encounter:       ExecuteEncounter(World, Event);            break;
 		default:                             checkNoEntry();                            break;
 		}
 		++Executed;
@@ -680,6 +685,18 @@ bool SerializeSimWorld(FArchive& Ar, FSimWorld& World)
 		World.Cemetery = FLocationId();
 	}
 
+	// --- Version 10 : rencontres du jour. Plus ancien : personne n'a encore rencontre personne aujourd'hui. ---
+	if (Version >= SimWorldBond)
+	{
+		Ar << World.EncountersToday;
+		Ar << World.PairsMetToday;
+	}
+	else if (Ar.IsLoading())
+	{
+		World.EncountersToday.Empty();
+		World.PairsMetToday.Empty();
+	}
+
 	if (Ar.IsLoading() && !Ar.IsError())
 	{
 		RebuildIndex(World);                                       // donnees derivees : recalculees, jamais sauvegardees
@@ -732,6 +749,7 @@ bool SerializeSimWorld(FArchive& Ar, FSimWorld& World)
 		}
 		RebuildSocialIndex(World);
 		RebuildEmotionDerived(World);                              // index des dossiers, valeurs de naissance, cellule du cimetiere
+		RebuildBondDerived(World);                                 // phase 8 : liens, occupants des lieux, voisins
 		if (Version < SimWorldSocial)
 		{
 			// Une sauvegarde de version 0 n'a pas de menage dans sa file : on en programme un.
```

### `Source/VoxelAISimulationModule/Private/Test/SimBondTest.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Test/SimBondTest.cpp b/Source/VoxelAISimulationModule/Private/Test/SimBondTest.cpp
new file mode 100644
index 0000000..d12f2a3
--- /dev/null
+++ b/Source/VoxelAISimulationModule/Private/Test/SimBondTest.cpp
@@ -0,0 +1,243 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryWriter.h"
+#include "Serialization/MemoryReader.h"
+#include "Catalog/SimCatalog.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimDailyLife.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// =====================================================================
+//  Tests de la phase 8A (rencontres, temps partage, amitie) : la fusion arrondit, le plafond tient, les amis se deduisent,
+//  les rencontres ont lieu et se sauvegardent, coupee la phase ne laisse aucune trace.
+// =====================================================================
+namespace
+{
+	// Noms prefixes "BondTest" : uniques dans le build unity.
+	void BondTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bBond = true)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 7;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Bond.bEnabled = bBond;
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	// Les deux premiers adultes simules de maisons differentes.
+	bool BondTestTwoAdults(const FSimWorld& World, FNpcId& A, FNpcId& B)
+	{
+		const FNpcRecord* First = nullptr;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
+			if (!First) { First = &R; continue; }
+			if (R.State.Home != First->State.Home && R.State.Spouse != First->Identity.Id)
+			{
+				A = First->Identity.Id;
+				B = R.Identity.Id;
+				return true;
+			}
+		}
+		return false;
+	}
+
+	int32 BondTestLinesFor(const FSimWorld& World, FNpcId Holder, FNpcId Target, EOpinionReason Reason)
+	{
+		int32 N = 0;
+		for (const FOpinionModifier& M : World.Opinions) { N += M.Holder == Holder && M.Target == Target && M.Reason == Reason && M.BaseValue != 0 ? 1 : 0; }
+		return N;
+	}
+}
+
+// ---------------- Le nombre maximal d'amis suit la table du document ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondMaxFriendsTest, "VoxelSim.Bond.MaxFriends",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimBondMaxFriendsTest::RunTest(const FString& Parameters)
+{
+	const int32 S[] = { -100, -50, 0, 50, 80, 90, 100 };
+	const int32 Want[] = { 2, 4, 5, 6, 8, 9, 10 };
+	for (int32 i = 0; i < UE_ARRAY_COUNT(S); ++i)
+	{
+		TestEqual(*FString::Printf(TEXT("sociabilite %d"), S[i]), MaxFriendsFor(S[i]), Want[i]);
+	}
+	return true;
+}
+
+// ---------------- Fusion : une ligne par paire, +1 par jour progresse grace a l'arrondi, plafond 30 ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondMergeTest, "VoxelSim.Bond.MergeRounding",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimBondMergeTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	BondTestMakeWorld(World, 31, 10, false);                      // coupee : aucune rencontre ne s'en mele, on fusionne a la main
+	FNpcId A, B;
+	if (!TestTrue(TEXT("deux adultes"), BondTestTwoAdults(World, A, B))) { return false; }
+	World.LinksOfIndex.SetNum(World.Population.Num());
+	const FSimTime Duration = 730 * SimTime::Day;
+	const FSimTime T0 = World.Now;
+	for (int32 d = 0; d < 40; ++d)
+	{
+		World.Now = T0 + d * SimTime::Day;
+		MergeOpinion(World, A, B, EOpinionReason::SharedTime, 1, 30, Duration);
+	}
+	TestEqual(TEXT("une seule ligne"), BondTestLinesFor(World, A, B, EOpinionReason::SharedTime), 1);
+	TestEqual(TEXT("un seul lien"), CountLinks(World, A), 1);
+	const int32 V = SharedTimeOf(World, A, B);
+	TestTrue(*FString::Printf(TEXT("+1 par jour pendant 40 jours : plafond atteint (%d)"), V), V == 30);
+	World.Now += 365 * SimTime::Day;
+	const int32 Half = SharedTimeOf(World, A, B);
+	TestTrue(*FString::Printf(TEXT("un an sans se voir : a peu pres la moitie (%d)"), Half), Half >= 14 && Half <= 15);
+	World.Now += 400 * SimTime::Day;
+	TestEqual(TEXT("deux ans sans se voir : plus rien"), SharedTimeOf(World, A, B), 0);
+
+	// Troncature : la meme suite avec AddOpinion empilerait 40 lignes.
+	TestEqual(TEXT("valeur arrondie : 10 reste 10 le lendemain"),
+		[&]() { FOpinionModifier M; M.BaseValue = 10; M.Start = 0; M.Duration = Duration; return RoundedOpinionValue(M, SimTime::Day); }(), 10);
+	return true;
+}
+
+// ---------------- Plafond : 16 liens, le plus faible sort, a egalite le plus grand Id ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondCapTest, "VoxelSim.Bond.LinkCap",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimBondCapTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	BondTestMakeWorld(World, 32, 30, false);
+	World.LinksOfIndex.SetNum(World.Population.Num());
+	FNpcId Holder;
+	TArray<FNpcId> Others;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R)) { continue; }
+		if (!Holder.IsValid()) { Holder = R.Identity.Id; continue; }
+		if (Others.Num() < 20) { Others.Add(R.Identity.Id); }
+	}
+	if (!TestEqual(TEXT("vingt autres"), Others.Num(), 20)) { return false; }
+	const FSimTime Duration = 730 * SimTime::Day;
+	// Valeurs 5,5,6,6,...,14,14 : les quatre plus faibles sont 5,5,6,6.
+	for (int32 i = 0; i < 20; ++i) { MergeOpinion(World, Holder, Others[i], EOpinionReason::SharedTime, 5 + i / 2, 30, Duration); }
+	TestEqual(TEXT("16 liens au plus"), CountLinks(World, Holder), 16);
+	TestEqual(TEXT("le plus faible est sorti"), SharedTimeOf(World, Holder, Others[0]), 0);
+	TestEqual(TEXT("son egal aussi"), SharedTimeOf(World, Holder, Others[1]), 0);
+	TestEqual(TEXT("les deux suivants aussi"), SharedTimeOf(World, Holder, Others[2]) + SharedTimeOf(World, Holder, Others[3]), 0);
+	TestTrue(TEXT("les forts restent"), SharedTimeOf(World, Holder, Others[19]) > 0 && SharedTimeOf(World, Holder, Others[4]) > 0);
+	// A egalite avec le plus faible, un nouveau d'Id plus grand n'entre pas.
+	MergeOpinion(World, Holder, Others[0], EOpinionReason::SharedTime, 7, 30, Duration);
+	const bool bEntered = SharedTimeOf(World, Holder, Others[0]) > 0;
+	const bool bSmallerId = Others[0].Value < FMath::Max(Others[4].Value, Others[5].Value);
+	TestEqual(TEXT("egalite : le plus grand Id sort"), bEntered, bSmallerId);
+	TestEqual(TEXT("toujours 16"), CountLinks(World, Holder), 16);
+	// Le menage annuel retire les lignes sorties, et les liens restent justes.
+	CompactSocial(World);
+	TestEqual(TEXT("apres le menage : 16"), CountLinks(World, Holder), 16);
+	TestEqual(TEXT("apres le menage : meme valeur"), SharedTimeOf(World, Holder, Others[19]), 14);
+	return true;
+}
+
+// ---------------- Un an de village : des rencontres, des amis, et aucune amitie de famille ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondVillageTest, "VoxelSim.Bond.Village",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimBondVillageTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	BondTestMakeWorld(World, 33, 40);
+	int32 Adults = 0, Seeded = 0;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
+		++Adults;
+		Seeded += CountLinks(World, R.Identity.Id) >= 2 ? 1 : 0;
+	}
+	TestTrue(*FString::Printf(TEXT("amorcage : presque tous les adultes ont 2 liens (%d / %d)"), Seeded, Adults), Seeded * 10 >= Adults * 9);
+
+	AdvanceSimTo(World, World.Now + SimTime::Year);
+	AddInfo(DescribeBonds(World));
+	TestTrue(TEXT("des rencontres"), World.EncountersMet > 1000);
+	TestTrue(TEXT("des voisins salues"), World.NeighbourGreetings > 1000);
+	int32 OverDay = 0;
+	for (const FSimEncounterCount& C : World.EncountersToday) { OverDay += C.Count > World.Bond.MaxEncountersPerDay ? 1 : 0; }
+	TestEqual(TEXT("plafond par jour"), OverDay, 0);
+
+	int32 Pairs = 0, Bad = 0, Asym = 0, Over = 0;
+	TArray<FNpcId> Friends, Back;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R)) { continue; }
+		FriendsOf(World, R.Identity.Id, Friends);
+		Over += Friends.Num() > MaxFriendsFor(PersonalityAt(World, R, EPersonalityAxis::Sociability)) ? 1 : 0;
+		Over += CountLinks(World, R.Identity.Id) > World.Bond.MaxLinks ? 1 : 0;
+		for (const FNpcId F : Friends)
+		{
+			++Pairs;
+			const FNpcRecord* O = World.FindNpc(F);
+			Bad += !O || O->State.Home == R.State.Home || O->State.Spouse == R.Identity.Id || R.Identity.Father == F || R.Identity.Mother == F
+				|| O->Identity.Father == R.Identity.Id || O->Identity.Mother == R.Identity.Id ? 1 : 0;
+			Bad += GetOpinion(World, R.Identity.Id, F, World.Now) < World.Bond.FriendOpinion ? 1 : 0;
+			Asym += AreFriends(World, F, R.Identity.Id) ? 0 : 1;
+		}
+	}
+	TestTrue(*FString::Printf(TEXT("des amities (%d)"), Pairs / 2), Pairs >= 20);
+	TestEqual(TEXT("aucune amitie de famille ni sous 40"), Bad, 0);
+	TestEqual(TEXT("l'amitie est reciproque"), Asym, 0);
+	TestEqual(TEXT("ni trop d'amis ni trop de liens"), Over, 0);
+
+	// Les occupants inscrits : ceux qui n'y sont plus partent a la prochaine lecture du lieu, la liste ne grossit pas sans fin.
+	int32 Alive = 0, Listed = 0;
+	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
+	for (const TArray<FSimOccupant>& L : World.OccupantsOfLocation) { Listed += L.Num(); }
+	AddInfo(FString::Printf(TEXT("occupants inscrits : %d pour %d vivants"), Listed, Alive));
+	TestTrue(TEXT("occupants inscrits bornes"), Listed <= Alive);
+	return true;
+}
+
+// ---------------- Sauvegarde au milieu : meme suite ; coupee, aucune trace ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondSaveTest, "VoxelSim.Bond.SaveLoad",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimBondSaveTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	BondTestMakeWorld(World, 34, 25);
+	AdvanceSimTo(World, World.Now + 40 * SimTime::Day + 19 * SimTime::Hour);   // le soir : des rencontres programmees en attente
+	TestTrue(TEXT("des rencontres aujourd'hui"), World.EncountersToday.Num() > 0);
+	TArray<uint8> Bytes;
+	{
+		FMemoryWriter Writer(Bytes, true);
+		if (!TestTrue(TEXT("ecrit"), SerializeSimWorld(Writer, World))) { return false; }
+	}
+	FSimWorld Loaded;
+	Loaded.Params = World.Params;
+	Loaded.Catalog = World.Catalog;
+	Loaded.DailyLife = World.DailyLife;
+	Loaded.Bond = World.Bond;
+	{
+		FMemoryReader Reader(Bytes, true);
+		if (!TestTrue(TEXT("relu"), SerializeSimWorld(Reader, Loaded))) { return false; }
+		TestEqual(TEXT("lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
+	}
+	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
+	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+	AdvanceSimTo(Loaded, Loaded.Now + 60 * SimTime::Day);
+	TestEqual(TEXT("deux mois plus tard : meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
+	TestEqual(TEXT("memes rencontres faites depuis le chargement"), World.Opinions.Num(), Loaded.Opinions.Num());
+
+	// Coupee : aucun lien, aucune rencontre, rien dans les compteurs.
+	FSimWorld Off;
+	BondTestMakeWorld(Off, 34, 25, false);
+	AdvanceSimTo(Off, Off.Now + 40 * SimTime::Day);
+	int32 Links = 0;
+	for (const FOpinionModifier& M : Off.Opinions) { Links += M.Reason == EOpinionReason::SharedTime ? 1 : 0; }
+	TestEqual(TEXT("coupee : aucun temps partage"), Links, 0);
+	TestEqual(TEXT("coupee : aucune rencontre"), Off.EncountersScheduled + Off.NeighbourGreetings, (int64)0);
+	TestEqual(TEXT("coupee : aucun compteur"), Off.EncountersToday.Num() + Off.PairsMetToday.Num(), 0);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp b/Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp
index 50d4de8..dd2e423 100644
--- a/Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp
+++ b/Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp
@@ -32,6 +32,7 @@ namespace
 		Config.Catalog = LoadDefaultSimCatalog();
 		Config.DailyLife.bUseUtility = true;
 		Config.Emotion.bEnabled = bEmotion;
+		Config.Bond.bEnabled = false;                                  // la phase 7 seule : les rencontres de la phase 8 changeraient les choix mesures ici
 		if (Tune) { Tune(Config.Emotion); }
 		CreateSimWorld(World, P, FSimRules(), Households, Config);
 		EnableDailyLife(World);
@@ -132,6 +133,7 @@ namespace
 		Loaded.DailyLife = World.DailyLife;
 		Loaded.Emotion = World.Emotion;
 		Loaded.Mind = World.Mind;
+		Loaded.Bond = World.Bond;
 		FMemoryReader Reader(Bytes, true);
 		const bool bOk = SerializeSimWorld(Reader, Loaded);
 		Test.TestEqual(TEXT("lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
@@ -680,8 +682,8 @@ bool FSimEmotionSaveTest::RunTest(const FString& Parameters)
 	TestEqual(TEXT("un an plus tard : meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
 
 	// Une sauvegarde de version 8 (phase 6). L'archive impose la derniere version a l'ecriture : on la fabrique a la main.
-	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls) : on les retire
-	// et on ecrit 8 a la place du numero de version (juste apres le nombre magique).
+	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls), puis les deux
+	// tableaux vides de la phase 8 (8 octets) : on retire les 40 et on ecrit 8 a la place du numero de version (apres le nombre magique).
 	FSimWorld P6;
 	EmoTestMakeWorld(P6, 82, 20, false);
 	AdvanceSimTo(P6, P6.Now + 5 * SimTime::Day);
@@ -691,9 +693,9 @@ bool FSimEmotionSaveTest::RunTest(const FString& Parameters)
 		TestTrue(TEXT("sauvegarde phase 6"), SerializeSimWorld(Writer, P6));
 	}
 	bool bZeros = Bytes.Num() > 40;
-	for (int32 i = Bytes.Num() - 32; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
-	if (!TestTrue(TEXT("le bloc de la phase 7 est vide et a la fin"), bZeros)) { return false; }
-	Bytes.SetNum(Bytes.Num() - 32);
+	for (int32 i = Bytes.Num() - 40; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
+	if (!TestTrue(TEXT("les blocs des phases 7 et 8 sont vides et a la fin"), bZeros)) { return false; }
+	Bytes.SetNum(Bytes.Num() - 40);
 	const int32 V8 = 8;
 	FMemory::Memcpy(Bytes.GetData() + 4, &V8, sizeof(int32));
 	FSimWorld Old;
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Random/SimSeed.h b/Source/VoxelAISimulationModule/Public/Random/SimSeed.h
index bd44edd..bbfb2cc 100644
--- a/Source/VoxelAISimulationModule/Public/Random/SimSeed.h
+++ b/Source/VoxelAISimulationModule/Public/Random/SimSeed.h
@@ -56,6 +56,7 @@ enum class ESeedDomain : uint64
 	Rumor = 17,              // avec qui l'on parle a la taverne, ce que l'on retient d'un voisin
 	Values = 18,             // phase 7 : valeurs de naissance (honneur, foi, famille, argent), par habitant
 	Emotion = 19,            // phase 7 : hasard des emotions (duree d'une fuite...), par personne et par date
+	Bond = 20,               // phase 8 : rencontres, voisins salues, liens de depart
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimEvent.h b/Source/VoxelAISimulationModule/Public/Sim/SimEvent.h
index 203e8d1..93d7dff 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimEvent.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimEvent.h
@@ -13,6 +13,7 @@ enum class ESimEventType : uint8
 	ActivityEnd = 4,       // Primary = le PNJ. Valide seulement si Seq == State.Activity.EndEventSeq.
 	VillageDay  = 5,       // chaque nuit a 3 h : meteo, champs, greniers, gages. Aucun personnage.
 	Shock       = 6,       // phase 7 : emotions d'un trou de joueur, distribuees par paquets (World.PendingShocks). Aucun personnage.
+	Encounter   = 7,       // phase 8 : Primary et Secondary se rencontrent pendant leur activite (SimBond.h)
 	Count
 };
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFarm.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimFarm.h b/Source/VoxelAISimulationModule/Public/Sim/SimFarm.h
index ec4e6be..afc30aa 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimFarm.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimFarm.h
@@ -230,6 +230,7 @@ struct FFarmTask
 	int32        Minutes = 0;
 	int32        Urgency = 0;            // 0 a 1000 : part du temps restant que ce travail va manger
 	bool         bHelp = false;          // chez un autre foyer
+	FLocationId  Owner;                  // phase 8 : la maison du foyer a qui est le champ
 };
 
 // ---------- Les champs ----------
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimMind.h b/Source/VoxelAISimulationModule/Public/Sim/SimMind.h
index 6914504..a7b831b 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimMind.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimMind.h
@@ -56,6 +56,7 @@ enum class EScoreTerm : uint8
 	Phobia,      // phase 7 : le lieu lui fait peur
 	Breakdown,   // phase 7 : en rupture, ou au lendemain d'une beuverie
 	Grief,       // phase 7 : le chagrin d'une mort (cimetiere)
+	Bond,        // phase 8 : des proches a la taverne, un ami dont on aide le champ
 	Count
 };
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSocial.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimSocial.h b/Source/VoxelAISimulationModule/Public/Sim/SimSocial.h
index 97b874e..b9528b0 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimSocial.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimSocial.h
@@ -25,6 +25,7 @@ enum class EOpinionReason : uint8
 	LandDispute   = 7,   // "le village lui a donne la terre que je voulais" : rancune
 	Quarrel       = 8,   // phase 7 : "on s'est disputes"
 	Hosting       = 9,   // phase 7 : "il est reste chez moi et a mange mon pain"
+	SharedTime    = 10,  // phase 8 : le temps passe ensemble, FUSIONNE en une ligne par paire (MergeOpinion, SimBond.h)
 	Count
 };
 
@@ -118,6 +119,8 @@ inline uint64 MakeOpinionPairKey(FNpcId Holder, FNpcId Target)
 // ---------- Opinions ----------
 VOXELAISIMULATIONMODULE_API void  AddOpinion(FSimWorld& World, FNpcId Holder, FNpcId Target,
 	EOpinionReason Reason, int32 BaseValue, FSimTime Duration);
+// L'opinion sans une raison (Count : toutes, comme GetOpinion), bornee a +-100. Sans allocation.
+VOXELAISIMULATIONMODULE_API int32 GetOpinionExcept(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now, EOpinionReason Skip);
 VOXELAISIMULATIONMODULE_API int32 GetOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now);
 VOXELAISIMULATIONMODULE_API TArray<FOpinionLine> ExplainOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now);
 VOXELAISIMULATIONMODULE_API FString FormatOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimWorld.h b/Source/VoxelAISimulationModule/Public/Sim/SimWorld.h
index 6d98964..bfa68d3 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimWorld.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimWorld.h
@@ -16,6 +16,7 @@
 #include "Sim/SimBelief.h"
 #include "Sim/SimMind.h"
 #include "Sim/SimEmotion.h"
+#include "Sim/SimBond.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
 struct FSimRules
@@ -51,6 +52,7 @@ struct FSimWorldConfig
 	FBeliefRules       Belief;
 	FMindRules         Mind;
 	FEmotionRules      Emotion;
+	FBondRules         Bond;
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
 };
@@ -73,6 +75,7 @@ struct FSimWorld
 	FBeliefRules         Belief;
 	FMindRules           Mind;
 	FEmotionRules        Emotion;
+	FBondRules           Bond;
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
 	// ---------- Etat : sauvegarde ----------
@@ -117,6 +120,8 @@ struct FSimWorld
 	TArray<FSimSeedGuilt>        SeedGuilt;         // phase 7 : foyers qui ont entame leurs semences cette saison, tries par maison
 	TArray<FLocationId>          HelpedToday;       // phase 7 : foyers deja reconnaissants aujourd'hui, tries
 	FLocationId                  Cemetery;          // phase 7 : le cimetiere (invalide si la phase est coupee)
+	TArray<FSimEncounterCount>   EncountersToday;   // phase 8 : rencontres programmees aujourd'hui, triees par PNJ
+	TArray<uint64>               PairsMetToday;     // phase 8 : paires deja programmees aujourd'hui (cle du plus petit Id d'abord), triees
 
 	// ---------- Derive : jamais sauvegarde, reconstruit ----------
 	TMap<uint32, int32>          IndexById;         // Id -> position dans Population
@@ -136,6 +141,13 @@ struct FSimWorld
 	TArray<int32>                MarksOfIndex;      // phase 7 : derive, idem pour LifeMarks (une decision les lit sans recherche)
 	TArray<uint32>               BirthValues;       // phase 7 : valeurs de naissance, 4 x 8 bits, PARALLELE a Population
 	TArray<int32>                ParcelByLocation;  // position d'un lieu (maison OU champ) -> position dans Parcels, INDEX_NONE sinon
+	TArray<TArray<FSimLinkRef>>  LinksOfIndex;      // phase 8 : PARALLELE a Population : ses liens (SharedTime) dans Opinions
+	TArray<FSimCloseLinks>       CloseOfIndex;      // phase 8 : PARALLELE a Population : ses 4 liens les plus forts
+	TArray<FSimTime>             RelaxUntil;        // phase 8 : PARALLELE a Population : fin de sa soiree a la taverne (verifiee a la lecture)
+	FSimTime                     RelaxMaxEnd = 0;   // phase 8 : la plus tardive de ces fins : avant, personne n'est a la taverne (filtre rapide)
+	TArray<TArray<FSimOccupant>> OccupantsOfLocation; // phase 8 : PARALLELE a Locations : qui y fait une activite partagee, trie par Id (nettoye a la lecture)
+	TArray<TArray<int32>>        NeighboursOfLocation; // phase 8 : PARALLELE a Locations : les 6 maisons les plus proches d'une maison
+	int32                        NeighboursBuiltFor = -1; // phase 8 : nombre de lieux quand les voisins ont ete calcules
 
 	// ---------- Statistiques et journal : transitoires, ni sauvegardes ni dans l'empreinte ----------
 	int32                        DailyActions[(int32)ENpcActivity::Count] = {};   // activites demarrees aujourd'hui
@@ -146,6 +158,9 @@ struct FSimWorld
 	TArray<FString>              DecisionLog;       // phase B : pourquoi tel choix (scores), pour le debug
 	FNpcId                       EmotionHoldNpc;    // phase 7 : celui dont on est en train de finir ou choisir l'activite (rupture differee)
 	int32                        LastErrandAlmsKg = 0;   // phase 7 : l'aumone recue par la derniere course (lue tout de suite apres)
+	int64                        EncountersScheduled = 0;   // phase 8 : statistiques du banc
+	int64                        EncountersMet = 0;
+	int64                        NeighbourGreetings = 0;
 
 	VOXELAISIMULATIONMODULE_API FNpcRecord* FindNpc(FNpcId Id);
 	VOXELAISIMULATIONMODULE_API const FNpcRecord* FindNpc(FNpcId Id) const;
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp`

```diff
diff --git a/Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp b/Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp
index 7a14b23..d4d2d97 100644
--- a/Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp
+++ b/Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp
@@ -5,6 +5,7 @@
 #include "Sim/SimDailyLife.h"
 #include "Sim/SimNpcSheet.h"
 #include "Sim/SimEmotion.h"
+#include "Sim/SimBond.h"
 #include "Sim/SimCalendar.h"
 #include "Misc/FileHelper.h"
 #include "Misc/Paths.h"
@@ -98,6 +99,7 @@ int32 USimBenchCommandlet::Main(const FString& Params)
 	FParse::Value(*Params, TEXT("learn="), Learn);                                   // 0 : personne n'apprend rien (mesurer ce que coute l'apprentissage)
 	Config.Belief.bLearn = Learn != 0;
 	Config.Emotion.bEnabled = !FParse::Param(*Params, TEXT("noemotion"));          // -noemotion : la phase 7 coupee (doit refaire la phase 6)
+	Config.Bond.bEnabled = !FParse::Param(*Params, TEXT("nobond"));                // -nobond : la phase 8A coupee (doit refaire la phase 7)
 	if (LandKind != TEXT("none"))
 	{
 		FSimUniformLand Terrain;
@@ -204,6 +206,15 @@ int32 USimBenchCommandlet::Main(const FString& Params)
 			const FNpcRecord* R = World.FindNpc(M.Npc);
 			if (R && EmotionLevel(World, *R, EEmotion::Grief) > 0) { UE_LOG(LogSimBench, Display, TEXT("Un deuil :\n%s"), *FormatEmotionSheet(World, M.Npc)); break; }
 		}
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeBonds(World));
+		// Phase 8 : un adulte qui a des amis, et ses liens.
+		for (const FNpcRecord& R : World.Population)
+		{
+			TArray<FNpcId> Friends;
+			if (!IsSimulatedNpc(R)) { continue; }
+			FriendsOf(World, R.Identity.Id, Friends);
+			if (Friends.Num() >= 2) { UE_LOG(LogSimBench, Display, TEXT("Un ami de %d personnes (%u) :\n%s"), Friends.Num(), R.Identity.Id.Value, *FormatBondSheet(World, R.Identity.Id)); break; }
+		}
 		UE_LOG(LogSimBench, Display, TEXT("Fiche d'un PNJ :\n%s"), *BuildNpcSheet(World, FindSheetSubject(World)));
 	}
 
```

---

# Deuxième partie de la 8A : services, croisements, repas, couple

Les sections 1 à 10 ci-dessus décrivent le noyau (commit `c4c3d39`). Celles-ci décrivent la suite. Les phrases du noyau
qui disaient « pas encore écrit » (services, croisements, repas, couple) ne sont donc plus vraies.

## 11. Le modèle mental, avec un exemple suivi

Aveline et Bertrand habitent à 200 m l'un de l'autre.

1. **Ils se croisent.** Deux trajets passent dans la même case de 64 m au même moment. `BondCrossings` programme une
   rencontre, et chacun gagne un peu de *temps partagé*.
2. **Il l'aide.** Bertrand moissonne deux heures chez elle. `ServiceFieldHelp` note un *service* : 10 points de poids,
   40 si la maison avait moins de 3 jours de vivres.
3. **Elle le cherche.** À 18 ans, l'évènement `MarriageAttempt` ne marie plus : il appelle `CoupleSeek`, qui compare ceux
   qu'elle fréquente déjà et au plus 12 célibataires de son âge.
4. **Ils se fréquentent.** Une ligne `FSimCourtship` naît. Un jour sur trois, chacun va plutôt chez l'autre (+400 ‰ sur la
   visite, une envie et non un ordre).
5. **Au bout de 60 jours, si les deux opinions valent au moins 35, ils demandent.** Chaque famille calcule `FamilyAccord`.
6. **Un refus ouvre un choix** : renoncer, attendre, insister par un ami commun, passer outre. Les quatre notes sont gardées
   dans `FSimCoupleChoice`, donc la fiche peut dire *pourquoi*.
7. **Les noces** donnent la dot (une avance sur l'héritage) et une alliance entre les deux chefs de famille.

À aucun moment une règle n'écrit « ils s'aiment ». On lit des opinions, et on choisit.

## 12. L'accord des familles : `FamilyAccord`

```
Enjeu = borne(500 x MaFortune / FortuneMediane, 0, 1000)
Ecart = borne((MaFortune - SaFortune) x 1000 / MaFortune, 0, 1000)
Accord = 200 + 5 x OpinionDuPretendant + 3 x OpinionDuChefDeSaFamille - 600 x Enjeu x Ecart / 1 000 000
```

Accord si le résultat est positif. L'écart de fortune est **multiplié** par l'enjeu : une famille pauvre n'a rien à
protéger, elle ne refuse presque jamais pour l'argent. C'est la fonction la plus facile à vérifier à la main (exercice 1).

## 13. Les services, et pourquoi ils ne sont pas des souvenirs

La chronique du village (phase 3) ne se compacte jamais : y écrire chaque journée d'aide ferait des dizaines de milliers de
lignes éternelles. Un service est donc une donnée à part de 16 octets, qui s'efface en 5 ans et disparaît au ménage annuel.
Mais une tête n'a que **30 places** : souvenirs et services se les partagent, et le moins important des deux sort.

`Helped` est une raison d'opinion **calculée**, jamais stockée. Avant la 8A, « calculée » se testait par « numéro ≤ 5 ».
`Helped` vaut 11 : ce test aurait été faux. D'où `IsComputedReason`, qui nomme les raisons au lieu de comparer des numéros.

## 14. Ce qui a été écarté

| Idée | Pourquoi non |
|---|---|
| Marier d'office si l'accord est là | on perd le choix ; or c'est le refus qui crée des histoires |
| Un plafond « au plus N mariages par an » | un plafond caché ; les limites doivent sortir des causes |
| Chercher un conjoint dans tout le village | coût en habitants² ; on lit l'index par âge, au plus 64 cases |
| Garder les trajets croisés dans la sauvegarde | on les refait au chargement depuis l'activité en cours |

## 15. Ce qui a échoué, et la correction

| Problème | Cause | Correction |
|---|---|---|
| Moins de naissances | la fréquentation retarde les noces de plusieurs mois | `LeadDays = 365` : la recherche commence un an plus tôt, jamais avant 18 ans |
| `Land.PlainVsSlope` plantait | le test comptait sur un mariage qui n'avait plus lieu | mariages coupés **dans ce test**, qui compare des terres |
| `Farm.SeedsEaten` | une famille affamée reçoit maintenant à manger | le test isole la règle des semences |

## 16. Vérifier soi-même

Dans l'éditeur, en jeu : `VoxelAI.Bonds`, `VoxelAI.Bonds <id>`, `VoxelAI.Family <id>`, `VoxelAI.NpcSheet <id>`.

En ligne de commande : le banc accepte `-nobond` (toute la phase 8 coupée), `-nocouple`, `-noservice`, `-nocrossing`, `-nomeal`.
Attendu avec `-nobond` : un `summary.csv` identique à celui de la phase 7, ligne à ligne.

Tests : `VoxelSim.Bond`, `VoxelSim.Couple`.

## 17. Pour creuser

- Division entière et arrondis : https://en.cppreference.com/w/cpp/language/operator_arithmetic
- IA par utilité (l'idée de la phase 6, reprise ici) : https://en.wikipedia.org/wiki/Utility_system

## 18. Les fichiers de la deuxième partie, avec leur diff

Diff entre le commit du noyau (`c4c3d39`) et ce commit.

### `Source/VoxelAIModule/Private/NpcLandSubsystem.cpp` (modifié)

Les commandes `VoxelAI.Bonds` et `VoxelAI.Family`. Elles lisent le village, elles ne changent rien.

```diff
--- avant
+++ apres
@@ -611,4 +611,27 @@
 	}
 
+	// Phase 8 : les liens et la famille d'un habitant, ou le resume du village sans identifiant.
+	void NpcLandBondsCommand(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
+		{
+			const FSimWorld& Village = *Land.GetVillage();
+			if (Args.Num() == 0) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *DescribeBonds(Village)); return; }
+			const FNpcId Id((uint32)FCString::Strtoui64(*Args[0], nullptr, 10));
+			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatBondSheet(Village, Id));
+		});
+	}
+
+	void NpcLandFamilyCommand(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
+		{
+			const FSimWorld& Village = *Land.GetVillage();
+			if (Args.Num() == 0) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *DescribeCouples(Village)); return; }
+			const FNpcId Id((uint32)FCString::Strtoui64(*Args[0], nullptr, 10));
+			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatCoupleSheet(Village, Id));
+		});
+	}
+
 	void NpcLandMoodsCommand(const TArray<FString>& Args, UWorld* World)
 	{
@@ -642,4 +665,10 @@
 		TEXT("Phase 7 : les humeurs du village simule, ruptures, phobies, memoire (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandMoodsCommand));
+	FAutoConsoleCommandWithWorldAndArgs GNpcBondsCommand(TEXT("VoxelAI.Bonds"),
+		TEXT("Phase 8 : liens et amis d'un habitant (serveur). Usage : VoxelAI.Bonds [id] ; sans id : tout le village."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandBondsCommand));
+	FAutoConsoleCommandWithWorldAndArgs GNpcFamilyCommand(TEXT("VoxelAI.Family"),
+		TEXT("Phase 8 : couple, frequentation, refus et services d'un habitant (serveur). Usage : VoxelAI.Family [id] ; sans id : tout le village."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandFamilyCommand));
 	FAutoConsoleCommandWithWorldAndArgs GNpcVillageCommand(TEXT("VoxelAI.Village"),
 		TEXT("Resume du village simule : habitants, terres, temps de calcul (serveur)."),
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp` (modifié)

Les trajets par case, les croisements, le repas en famille. Le compteur du jour range deux nombres dans un octet : rencontres (4 bits bas) et croisements (4 bits hauts), sans grossir la sauvegarde.

```diff
--- avant
+++ apres
@@ -79,14 +79,21 @@
 	{
 		const int32 At = Algo::LowerBoundBy(World.EncountersToday, Id.Value, [](const FSimEncounterCount& C) { return C.Npc.Value; });
-		return World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id ? World.EncountersToday[At].Count : 0;
-	}
-
-	void BondCountUp(FSimWorld& World, FNpcId Id)
+		return World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id ? World.EncountersToday[At].All() : 0;
+	}
+
+	int32 BondCrossingsToday(const FSimWorld& World, FNpcId Id)
 	{
 		const int32 At = Algo::LowerBoundBy(World.EncountersToday, Id.Value, [](const FSimEncounterCount& C) { return C.Npc.Value; });
-		if (World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id) { ++World.EncountersToday[At].Count; return; }
+		return World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id ? World.EncountersToday[At].Crossings() : 0;
+	}
+
+	void BondCountUp(FSimWorld& World, FNpcId Id, bool bCrossing = false)
+	{
+		const uint8 One = bCrossing ? 17 : 1;
+		const int32 At = Algo::LowerBoundBy(World.EncountersToday, Id.Value, [](const FSimEncounterCount& C) { return C.Npc.Value; });
+		if (World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id) { World.EncountersToday[At].Count += One; return; }
 		FSimEncounterCount C;
 		C.Npc = Id;
-		C.Count = 1;
+		C.Count = One;
 		World.EncountersToday.Insert(C, At);
 	}
@@ -202,4 +209,87 @@
 		MergeOpinion(World, A, B, EOpinionReason::SharedTime, G, R.SharedTimeCap, Duration);
 		MergeOpinion(World, B, A, EOpinionReason::SharedTime, G, R.SharedTimeCap, Duration);
+	}
+
+	// --- Trajets en cours, par cellule ---
+	struct FBondStep { FIntPoint Cell; FSimTime In; FSimTime Out; };
+	// Le segment droit, coupe en pas de la taille d'une cellule ; les TripMaxCells premiers seulement.
+	void BondTripSteps(const FSimWorld& World, const FNpcActivity& A, TArray<FBondStep, TInlineAllocator<8>>& Out)
+	{
+		const FSimLocation* From = FindLocation(World, A.From);
+		const FSimLocation* To = FindLocation(World, A.Location);
+		if (!From || !To || From == To || A.Arrive <= A.Start) { return; }
+		const int32 Cell = FMath::Max(8, World.Bond.TripCellMeters);
+		const int64 DX = To->PositionMeters.X - From->PositionMeters.X, DY = To->PositionMeters.Y - From->PositionMeters.Y;
+		const int64 N = FMath::Max<int64>(1, FMath::DivideAndRoundUp<int64>(FMath::Max(FMath::Abs(DX), FMath::Abs(DY)), Cell));
+		const FSimTime Total = A.Arrive - A.Start;
+		auto Floor = [Cell](int64 V) { return (int32)(V >= 0 ? V / Cell : -((-V + Cell - 1) / Cell)); };
+		for (int64 k = 0; k < FMath::Min<int64>(N, World.Bond.TripMaxCells); ++k)
+		{
+			// Le milieu du pas dit dans quelle cellule on est.
+			Out.Add({ FIntPoint(Floor(From->PositionMeters.X + DX * (2 * k + 1) / (2 * N)), Floor(From->PositionMeters.Y + DY * (2 * k + 1) / (2 * N))),
+				A.Start + Total * k / N, A.Start + Total * (k + 1) / N });
+		}
+	}
+
+	bool BondTripAlive(const FSimWorld& World, const FSimTrip& T)
+	{
+		if (!World.Population.IsValidIndex(T.Index)) { return false; }
+		const FNpcRecord& R = World.Population[T.Index];
+		return IsSimulatedNpc(R) && R.State.Activity.Start == T.Start && R.State.Activity.Arrive > World.Now && R.State.Activity.Type != ENpcActivity::None;
+	}
+
+	void BondPruneTrips(const FSimWorld& World, TArray<FSimTrip>& List)
+	{
+		List.RemoveAll([&World](const FSimTrip& T) { return !BondTripAlive(World, T); });   // stable
+	}
+
+	void BondAddTrip(TArray<FSimTrip>& List, const FSimTrip& T)
+	{
+		int32 At = Algo::LowerBoundBy(List, T.Id.Value, [](const FSimTrip& X) { return X.Id.Value; });
+		while (List.IsValidIndex(At) && List[At].Id == T.Id && List[At].In < T.In) { ++At; }
+		List.Insert(T, At);
+	}
+
+	// Il part : qui croisera-t-il ? Un seul, celui qu'il connait le mieux, puis le plus petit Id.
+	void BondCrossings(FSimWorld& World, const FNpcRecord& Me, int32 MyIndex)
+	{
+		const FBondRules& R = World.Bond;
+		const FNpcActivity& A = Me.State.Activity;
+		TArray<FBondStep, TInlineAllocator<8>> Steps;
+		BondTripSteps(World, A, Steps);
+		if (Steps.Num() == 0 || MyIndex == INDEX_NONE) { return; }
+		const FNpcId MyId = Me.Identity.Id;
+		const bool bLook = BondCountToday(World, MyId) < R.MaxEncountersPerDay && BondCrossingsToday(World, MyId) < R.MaxCrossingsPerDay;
+		FNpcId Best;
+		FSimTime BestWhen = 0;
+		int32 BestLink = -1;
+		FSimRandom Rng = BondRng(World, 4, MyId.Value, (uint64)World.Now);
+		for (const FBondStep& S : Steps)
+		{
+			TArray<FSimTrip>& List = World.TripsByCell.FindOrAdd(S.Cell);
+			BondPruneTrips(World, List);
+			if (bLook && List.Num() > 0)
+			{
+				const int32 From = (int32)Rng.RangeInt(0, List.Num() - 1);
+				for (int32 k = 0; k < FMath::Min(R.TripMaxReads, List.Num()); ++k)
+				{
+					const FSimTrip& T = List[(From + k) % List.Num()];
+					const FSimTime When = FMath::Max(S.In, T.In);
+					if (T.Id == MyId || When >= FMath::Min(S.Out, T.Out) || When < World.Now) { continue; }
+					if (World.Population[T.Index].State.Home == Me.State.Home || BondMetToday(World, MyId, T.Id)
+						|| BondCountToday(World, T.Id) >= R.MaxEncountersPerDay || BondCrossingsToday(World, T.Id) >= R.MaxCrossingsPerDay) { continue; }
+					const int32 P = BondFindLink(World, MyIndex, T.Id);
+					const int32 Link = P != INDEX_NONE ? FMath::Max(0, RoundedOpinionValue(World.Opinions[P], World.Now)) : 0;
+					if (Link > BestLink || (Link == BestLink && T.Id.Value < Best.Value)) { Best = T.Id; BestWhen = When; BestLink = Link; }
+				}
+			}
+			BondAddTrip(List, { MyId, MyIndex, A.Start, S.In, S.Out });
+		}
+		if (!Best.IsValid()) { return; }
+		ScheduleEvent(World, BestWhen, ESimEventType::Encounter, MyId, Best);
+		BondCountUp(World, MyId, true);
+		BondCountUp(World, Best, true);
+		BondMarkMet(World, MyId, Best);
+		++World.EncountersScheduled;
 	}
 
@@ -454,4 +544,16 @@
 	}
 	for (TArray<FSimOccupant>& List : World.OccupantsOfLocation) { List.Sort([](const FSimOccupant& A, const FSimOccupant& B) { return A.Id.Value < B.Id.Value; }); }
+	World.TripsByCell.Reset();
+	if (World.Bond.bCrossings && BondOn(World))
+	{
+		for (int32 i = 0; i < World.Population.Num(); ++i)          // les trajets en cours : la meme liste triee qu'avant la sauvegarde
+		{
+			const FNpcRecord& R = World.Population[i];
+			if (!IsSimulatedNpc(R) || R.State.Activity.Type == ENpcActivity::None || R.State.Activity.Arrive <= World.Now) { continue; }
+			TArray<FBondStep, TInlineAllocator<8>> Steps;
+			BondTripSteps(World, R.State.Activity, Steps);
+			for (const FBondStep& S : Steps) { BondAddTrip(World.TripsByCell.FindOrAdd(S.Cell), { R.Identity.Id, i, R.State.Activity.Start, S.In, S.Out }); }
+		}
+	}
 	BondBuildNeighbours(World);
 }
@@ -539,4 +641,5 @@
 		if (bRelax) { World.RelaxMaxEnd = FMath::Max(World.RelaxMaxEnd, A.End); }
 	}
+	if (World.Bond.bCrossings) { BondCrossings(World, Me, MyIndex); }
 	if (!BondShareable(A.Type) || !A.Location.IsValid() || World.Bond.MaxScan <= 0) { return; }
 	// Cuisiner chez soi : on n'y croise que les siens (exclus) ; inutile de tenir la liste des occupants d'une maison.
@@ -594,4 +697,14 @@
 	if (!A || !B) { return; }
 	const FLocationId Where = A->State.Activity.Location;
+	if (World.Bond.bCrossings && IsSimulatedNpc(*A) && IsSimulatedNpc(*B) && A->State.Activity.Arrive > World.Now && B->State.Activity.Arrive > World.Now)
+	{
+		// En chemin tous les deux : encore pres l'un de l'autre ? (une interruption a pu les envoyer ailleurs)
+		const FIntPoint D = NpcPositionMeters(World, *A, World.Now) - NpcPositionMeters(World, *B, World.Now);
+		if (FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y)) > 2 * World.Bond.TripCellMeters) { return; }
+		BondMeet(World, Event.Primary, Event.Secondary, World.Bond.GainCrossing);
+		++World.EncountersMet;
+		++World.CrossingsMet;
+		return;
+	}
 	// Ils doivent y etre encore, arrives, et l'activite ne doit pas avoir ete interrompue.
 	if (!BondIsThere(*A, Where, World.Now) || !BondIsThere(*B, Where, World.Now)) { return; }
@@ -608,4 +721,12 @@
 	if (!BondOn(World)) { return; }
 	if (World.NeighboursBuiltFor != World.Locations.Num()) { BondBuildNeighbours(World); }
+	// Les trajets finis sortent de toutes leurs cellules. Le parcours du TMap ne decide de rien : il ne fait qu'enlever.
+	World.TripsLastNight = 0;
+	for (auto It = World.TripsByCell.CreateIterator(); It; ++It)
+	{
+		BondPruneTrips(World, It.Value());
+		World.TripsLastNight += It.Value().Num();
+		if (It.Value().Num() == 0) { It.RemoveCurrent(); }
+	}
 	if (World.Bond.GainNeighbour <= 0) { return; }
 
@@ -626,4 +747,25 @@
 		++World.NeighbourGreetings;
 	}
+	if (!World.Bond.bMeals) { return; }
+	// Le repas du soir : une paire du foyer se parle, a tour de role.
+	for (int32 h = 0; h < World.Locations.Num(); ++h)
+	{
+		const int32 N = Adults[h].Num();
+		if (N < 2) { continue; }
+		int32 Pair = (int32)((Day + World.Locations[h].Id.Value) % (N * (N - 1) / 2));
+		int32 First = 0;
+		while (Pair >= N - 1 - First) { Pair -= N - 1 - First; ++First; }
+		BondMeet(World, Adults[h][First], Adults[h][First + 1 + Pair], World.Bond.GainMeal);
+		++World.FamilyMeals;
+	}
+}
+
+void BondShareTime(FSimWorld& World, FNpcId A, FNpcId B, int32 Gain) { if (BondOn(World)) { BondMeet(World, A, B, Gain); } }
+
+int32 CountTrips(const FSimWorld& World)
+{
+	int32 N = 0;
+	for (const TPair<FIntPoint, TArray<FSimTrip>>& Cell : World.TripsByCell) { N += Cell.Value.Num(); }   // une somme : l'ordre ne compte pas
+	return N;
 }
 
@@ -712,4 +854,6 @@
 	Text += FString::Printf(TEXT("\n  Rencontres : %lld programmees, %lld faites, %lld voisins salues ; aujourd'hui %d compteurs, %d paires"),
 		(long long)World.EncountersScheduled, (long long)World.EncountersMet, (long long)World.NeighbourGreetings, World.EncountersToday.Num(), World.PairsMetToday.Num());
+	Text += FString::Printf(TEXT("\n  Dont %lld croisements en chemin ; %lld repas en famille ; %d trajets encore inscrits cette nuit, dans %d cellules"),
+		(long long)World.CrossingsMet, (long long)World.FamilyMeals, World.TripsLastNight, World.TripsByCell.Num());
 	Text += FString::Printf(TEXT("\n  Octets : opinions %d x %d ; index derives %lld (%.1f par adulte)"),
 		World.Opinions.Num(), (int32)sizeof(FOpinionModifier), Index, Adults > 0 ? (double)Index / Adults : 0.0);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCouple.cpp` (nouveau fichier)

Tout le couple : attirance, recherche, fréquentation, accord des familles, choix après un refus, dot, disputes, départ, annulation.

```diff
--- avant
+++ apres
@@ -0,0 +1,864 @@
+#include "Sim/SimCouple.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimCalendar.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// =====================================================================
+//  Phase 8A : le couple. Que des adultes de 18 ans et plus.
+//  Noms prefixes "Couple" ou "Cpl" : uniques dans le build unity.
+// =====================================================================
+namespace
+{
+	int32 CplToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	FSimRandom CplRng(const FSimWorld& World, uint64 Use, uint64 A, uint64 B)
+	{
+		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Couple), Use);
+		return FSimRandom(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+	}
+
+	int32 CplPerMille(uint64 Seed) { FSimRandom Rng(Seed); return (int32)Rng.RangeInt(0, 999); }
+
+	bool CplHasLivingSpouse(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
+		return S && S->State.bAlive;
+	}
+
+	int32 CplCourtshipIndex(const FSimWorld& World, FNpcId Id)
+	{
+		// Quelques dizaines de lignes au plus : une recherche simple suffit.
+		return World.Courtships.IndexOfByPredicate([Id](const FSimCourtship& C) { return C.A == Id || C.B == Id; });
+	}
+
+	int32 CplStrainIndex(const FSimWorld& World, FNpcId Id)
+	{
+		const int32 At = Algo::LowerBoundBy(World.Strains, Id.Value, [](const FSimCoupleStrain& S) { return S.Npc.Value; });
+		return World.Strains.IsValidIndex(At) && World.Strains[At].Npc == Id ? At : INDEX_NONE;
+	}
+
+	void CplRemoveStrain(FSimWorld& World, FNpcId Id)
+	{
+		const int32 At = CplStrainIndex(World, Id);
+		if (At != INDEX_NONE) { World.Strains.RemoveAt(At); }
+	}
+
+	void CplAddStrain(FSimWorld& World, FNpcId Id, FNpcId Other, EStrainStage Stage)
+	{
+		CplRemoveStrain(World, Id);
+		FSimCoupleStrain S;
+		S.Npc = Id;
+		S.Other = Other;
+		S.SinceDay = CplToday(World);
+		S.Stage = (uint8)Stage;
+		World.Strains.Insert(S, Algo::LowerBoundBy(World.Strains, Id.Value, [](const FSimCoupleStrain& X) { return X.Npc.Value; }));
+	}
+
+	// Une recherche deja dans la file ? Le parcours ne rend qu'un oui ou un non : l'ordre du tas ne compte pas.
+	bool CplHasAttempt(const FSimWorld& World, FNpcId Id)
+	{
+		return World.EventHeap.ContainsByPredicate([Id](const FSimEvent& E) { return E.Type == ESimEventType::MarriageAttempt && E.Primary == Id; });
+	}
+
+	bool CplAgeOk(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const int32 Age = R.GetAgeYears(World.Now);
+		return Age >= FMath::Max(18, World.Rules.MinMarriageAgeYears) && Age <= World.Rules.MaxMarriageAgeYears;
+	}
+
+	void CplScheduleSeek(FSimWorld& World, FNpcId Id, int32 MinDays, int32 MaxDays)
+	{
+		const FNpcRecord* R = World.FindNpc(Id);
+		if (!R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) > World.Rules.MaxMarriageAgeYears || CplHasLivingSpouse(World, *R) || CplHasAttempt(World, Id)) { return; }
+		FSimRandom Rng = CplRng(World, 1, Id.Value, (uint64)World.Now);
+		ScheduleEvent(World, World.Now + (FSimTime)Rng.RangeInt(MinDays, FMath::Max(MinDays, MaxDays)) * SimTime::Day, ESimEventType::MarriageAttempt, Id);
+	}
+
+	// Fin d'une frequentation. Grief : le chagrin de chacun (0 = c'est lui qui a choisi).
+	void CplEnd(FSimWorld& World, int32 Index, int32 GriefA, int32 GriefB)
+	{
+		const FSimCourtship C = World.Courtships[Index];
+		World.Courtships.RemoveAt(Index);
+		++World.CoupleStats.Ended;
+		CplScheduleSeek(World, C.A, World.Rules.RetryMinDays, World.Rules.RetryMaxDays);
+		CplScheduleSeek(World, C.B, World.Rules.RetryMinDays, World.Rules.RetryMaxDays);
+		AddFeeling(World, C.A, EEmotion::Grief, GriefA, EFeelingCause::LoveLost, C.B.Value);   // en dernier : peut declencher une rupture
+		AddFeeling(World, C.B, EEmotion::Grief, GriefB, EFeelingCause::LoveLost, C.A.Value);
+	}
+
+	// Ce que possede un foyer, en deniers : sa bourse et son grain. Mesure simple : la terre n'est pas a lui, il la tient.
+	int64 CplWealth(const FSimWorld& World, FLocationId Home)
+	{
+		const FSimLocation* L = FindLocation(World, Home);
+		if (!L) { return 0; }
+		int64 Wealth = FMath::Max<int64>(0, L->Money);
+		if (World.Eco.IsReady())
+		{
+			const int64 Price = HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]);
+			for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Wealth += SimStock::Count(*L, World.Eco.Crop[c]) * Price; }
+		}
+		return Wealth;
+	}
+
+	int64 CplMedianWealth(const FSimWorld& World)
+	{
+		TArray<int64> All;
+		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { All.Add(CplWealth(World, L.Id)); } }
+		if (All.Num() == 0) { return 0; }
+		All.Sort();
+		return All[All.Num() / 2];
+	}
+
+	int32 CplBandKey(const FNpcRecord& R, int32 BandOffset, ENpcSex Sex)
+	{
+		return ((int32)(R.Identity.BirthTime / (5 * SimTime::Year)) + BandOffset) * 2 + (Sex == ENpcSex::Male ? 0 : 1);
+	}
+
+	void CplAncestors(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<7>>& Out)
+	{
+		Out.Add(R.Identity.Id);
+		const FNpcId Parents[2] = { R.Identity.Father, R.Identity.Mother };
+		for (const FNpcId& P : Parents)
+		{
+			if (!P.IsValid()) { continue; }
+			Out.Add(P);
+			const FNpcRecord* PR = World.FindNpc(P);
+			if (!PR) { continue; }
+			if (PR->Identity.Father.IsValid()) { Out.Add(PR->Identity.Father); }
+			if (PR->Identity.Mother.IsValid()) { Out.Add(PR->Identity.Mother); }
+		}
+	}
+
+	// L'accord d'un cote : celui qui decide pour X, sur le pretendant S.
+	int32 CplAccordFor(const FSimWorld& World, const FNpcRecord& X, const FNpcRecord& S, int64 Median, FNpcId& OutDecider)
+	{
+		OutDecider = FamilyDecider(World, X.Identity.Id);
+		if (!OutDecider.IsValid() || OutDecider == S.Identity.Id) { OutDecider = FNpcId(); return 1000; }   // il decide pour lui-meme
+		const int32 OnSuitor = GetOpinion(World, OutDecider, S.Identity.Id, World.Now);
+		const FNpcId Head = HouseholdHead(World, S.State.Home);
+		const int32 OnHead = Head == OutDecider ? 100 : (!Head.IsValid() || Head == S.Identity.Id) ? OnSuitor : GetOpinion(World, OutDecider, Head, World.Now);
+		return FamilyAccord(OnSuitor, OnHead, CplWealth(World, X.State.Home), CplWealth(World, S.State.Home), Median);
+	}
+
+	// La dot : 10 % de la bourse et du grain au-dela de la prochaine moisson, jamais les semences. Une avance sur l'heritage.
+	void CplDowry(FSimWorld& World, FNpcId Id, FLocationId OldHome)
+	{
+		const FNpcRecord* R = World.FindNpc(Id);
+		FSimLocation* From = SimStock::Find(World, OldHome);
+		FSimLocation* To = R ? SimStock::Find(World, R->State.Home) : nullptr;
+		if (!From || !To || From == To || From->Mouths == 0) { return; }
+		const int32 Share = World.Couple.DowryPerMille;
+		const int64 Money = FMath::Max<int64>(0, From->Money) * Share / 1000;
+		PayMoney(*From, *To, Money);
+		int32 Kg = 0;
+		if (World.Eco.IsReady())
+		{
+			const FHomeFood Food = CountHomeFood(World, *From);
+			const int64 Need = (int64)Food.Mouths * World.Economy.FoodGramsPerDay * DaysToNewGrain(World.Farm, World.Now) / 1000;
+			const int64 Gift = FMath::Max<int64>(0, Food.TotalFreeKg - Need) * Share / 1000;
+			for (int32 c = 1; c < (int32)ECrop::Count && Food.TotalFreeKg > 0; ++c)
+			{
+				Kg += SimStock::Move(World, *From, *To, World.Eco.Crop[c], (int32)(Gift * Food.FreeKg[c] / Food.TotalFreeKg));
+			}
+		}
+		if (Money == 0 && Kg == 0) { return; }
+		World.CoupleStats.DowryMoney += Money;
+		World.CoupleStats.DowryKg += Kg;
+		const int32 At = Algo::LowerBoundBy(World.Advances, Id.Value, [](const FSimAdvance& A) { return A.Npc.Value; });
+		if (!(World.Advances.IsValidIndex(At) && World.Advances[At].Npc == Id))
+		{
+			FSimAdvance A;
+			A.Npc = Id;
+			World.Advances.Insert(A, At);
+		}
+		World.Advances[At].Money = (int32)FMath::Min<int64>(MAX_int32, World.Advances[At].Money + Money);
+		World.Advances[At].GrainKg += Kg;
+	}
+
+	// Les noces. bRefused : la famille de A, de B, a dit non (ils passent outre).
+	void CplMarry(FSimWorld& World, const FSimCourtship C, const bool (&bRefused)[2], const FNpcId (&Deciders)[2])
+	{
+		const FNpcId Pair[2] = { C.A, C.B };
+		const FCoupleRules& Rules = World.Couple;
+		const int32 Row = CplCourtshipIndex(World, C.A);
+		if (Row != INDEX_NONE) { World.Courtships.RemoveAt(Row); }
+		const FLocationId Old[2] = { World.FindNpc(C.A)->State.Home, World.FindNpc(C.B)->State.Home };
+		const FNpcId Heads[2] = { HouseholdHead(World, Old[0]), HouseholdHead(World, Old[1]) };
+
+		FSimRandom Rng = CplRng(World, 2, SimSeed::Combine(C.A.Value, C.B.Value), (uint64)World.Now);
+		MarryCouple(World, C.A, C.B, Rng);
+		for (int32 i = 0; i < 2; ++i)
+		{
+			if (!bRefused[i]) { CplDowry(World, Pair[i], Old[i]); continue; }
+			if (Deciders[i].IsValid())
+			{
+				MergeOpinion(World, Deciders[i], Pair[i], EOpinionReason::Defiance, Rules.DefianceValue, FMath::Abs(Rules.DefianceValue), (FSimTime)Rules.DefianceYears * SimTime::Year);
+			}
+		}
+		if (!bRefused[0] && !bRefused[1] && Heads[0].IsValid() && Heads[1].IsValid() && Heads[0] != Heads[1])
+		{
+			const FSimTime Long = (FSimTime)Rules.AllianceYears * SimTime::Year;
+			MergeOpinion(World, Heads[0], Heads[1], EOpinionReason::FamilyAlliance, Rules.AllianceValue, Rules.AllianceValue, Long);
+			MergeOpinion(World, Heads[1], Heads[0], EOpinionReason::FamilyAlliance, Rules.AllianceValue, Rules.AllianceValue, Long);
+		}
+		++World.CoupleStats.Married;
+		World.CoupleStats.Defied += bRefused[0] || bRefused[1] ? 1 : 0;
+		World.CoupleStats.CourtDays.Add(CplToday(World) - C.StartDay);
+	}
+
+	// La demande est refusee : les amoureux comparent quatre options. Me est celui dont la famille a dit non.
+	void CplAfterRefusal(FSimWorld& World, int32 Index, const bool (&bRefused)[2], const FNpcId (&Deciders)[2], const int32 (&Accord)[2])
+	{
+		const FCoupleRules& Rules = World.Couple;
+		const FSimCourtship C = World.Courtships[Index];
+		const int32 Side = bRefused[0] ? 0 : 1;
+		const FNpcId Me = Side == 0 ? C.A : C.B, Other = Side == 0 ? C.B : C.A, Decider = Deciders[Side];
+		const FNpcRecord& R = *World.FindNpc(Me);
+		const int32 Loyalty = PersonalityAt(World, R, EPersonalityAxis::Loyalty), Family = ValueAt(World, R, ESimValue::Family) - 50;
+		const int32 Love = GetOpinion(World, Me, Other, World.Now);
+
+		// L'ami qui parlera : un ami de l'un des deux, celui que le parent estime le plus.
+		FNpcId Friend;
+		int32 FriendOpinion = MIN_int32;
+		TArray<FNpcId> Friends, More;
+		FriendsOf(World, C.A, Friends);
+		FriendsOf(World, C.B, More);
+		Friends.Append(More);
+		for (const FNpcId& F : Friends)
+		{
+			if (F == Decider || F == C.A || F == C.B) { continue; }
+			const int32 O = GetOpinion(World, Decider, F, World.Now);
+			if (O > FriendOpinion || (O == FriendOpinion && F.Value < Friend.Value)) { Friend = F; FriendOpinion = O; }
+		}
+
+		FSimCoupleChoice Why;
+		Why.Npc = Me;
+		Why.Other = Other;
+		Why.Day = CplToday(World);
+		Why.Accord = (int16)FMath::Clamp(Accord[Side], -32000, 32000);
+		const bool bCanInsist = Friend.IsValid() && C.Stage != (uint8)ECourtshipStage::Insisted && !(bRefused[0] && bRefused[1]);
+		Why.Scores[(int32)ECoupleOption::GiveUp] = (int16)FMath::Max(0, 300 + 2 * Loyalty + 2 * Family + 100 * C.Refusals);
+		Why.Scores[(int32)ECoupleOption::Wait] = (int16)FMath::Max(0, 600 + 2 * PersonalityAt(World, R, EPersonalityAxis::Discipline) - 200 * C.Refusals);
+		Why.Scores[(int32)ECoupleOption::Insist] = (int16)(bCanInsist ? FMath::Max(0, 650 + 2 * PersonalityAt(World, R, EPersonalityAxis::Sociability)) : -1);
+		Why.Scores[(int32)ECoupleOption::Defy] = (int16)FMath::Max(0, 200 + 6 * Love + 3 * PersonalityAt(World, R, EPersonalityAxis::Courage)
+			- 3 * Family - 2 * Loyalty - 2 * GetOpinion(World, Me, Decider, World.Now) + 100 * C.Refusals);
+		int32 Best = 0;
+		for (int32 o = 1; o < (int32)ECoupleOption::Count; ++o) { if (Why.Scores[o] > Why.Scores[Best]) { Best = o; } }   // a egalite, l'ordre de l'enum
+		Why.Option = (uint8)Best;
+		World.CoupleChoices.Add(Why);
+		++World.CoupleStats.Options[Best];
+
+		FSimCourtship& Row = World.Courtships[Index];
+		Row.Refusals = (uint8)FMath::Min(255, Row.Refusals + 1);
+		switch ((ECoupleOption)Best)
+		{
+		case ECoupleOption::GiveUp:
+			CplEnd(World, Index, Rules.GiveUpGrief, Rules.GiveUpGrief);
+			break;
+		case ECoupleOption::Wait:
+			if (Row.Stage == (uint8)ECourtshipStage::Courting) { Row.Stage = (uint8)ECourtshipStage::Waiting; }
+			Row.Wait = (uint8)Rules.WaitMonths;
+			break;
+		case ECoupleOption::Insist:
+			Row.Stage = (uint8)ECourtshipStage::Insisted;
+			AddService(World, Me, Friend, EServiceKind::Mediation, 30);
+			if (Accord[Side] + FMath::Clamp(100 + FriendOpinion / 2, 50, 150) >= 0)
+			{
+				const bool bNone[2] = { false, false };
+				CplMarry(World, C, bNone, Deciders);
+			}
+			else { World.Courtships[Index].Wait = (uint8)Rules.WaitMonths; }
+			break;
+		default:
+			CplMarry(World, C, bRefused, Deciders);
+			break;
+		}
+	}
+
+	void CplReviewCourtship(FSimWorld& World, int32 Index, int64 Median)
+	{
+		const FCoupleRules& Rules = World.Couple;
+		const FSimCourtship C = World.Courtships[Index];
+		const FNpcRecord* A = World.FindNpc(C.A);
+		const FNpcRecord* B = World.FindNpc(C.B);
+		if (!A || !B || !IsSimulatedNpc(*A) || !IsSimulatedNpc(*B) || CplHasLivingSpouse(World, *A) || CplHasLivingSpouse(World, *B))
+		{
+			CplEnd(World, Index, 0, 0);
+			return;
+		}
+		const int32 OpA = GetOpinion(World, C.A, C.B, World.Now), OpB = GetOpinion(World, C.B, C.A, World.Now);
+		if (OpA < 0 || OpB < 0)                                 // l'un des deux n'en veut plus
+		{
+			CplEnd(World, Index, OpA < 0 ? 0 : Rules.LoveLostGrief, OpB < 0 ? 0 : Rules.LoveLostGrief);
+			return;
+		}
+		if (C.Kind == (uint8)ECourtshipKind::Unrecognised) { return; }
+		if (C.Wait > 0) { --World.Courtships[Index].Wait; return; }
+		const int32 Days = CplToday(World) - C.StartDay;
+		if (Days < Rules.MinCourtDays) { return; }
+		if (OpA < Rules.AskOpinion || OpB < Rules.AskOpinion)
+		{
+			// Trop longtemps sans se decider : le moins epris s'en va.
+			if (Days > Rules.MaxCourtDays) { const bool bA = OpA <= OpB; CplEnd(World, Index, bA ? 0 : Rules.LoveLostGrief, bA ? Rules.LoveLostGrief : 0); }
+			return;
+		}
+		if (A->Identity.Sex == B->Identity.Sex && !SameSexMarriageAllowed(Rules, World.WorldSeed))
+		{
+			World.Courtships[Index].Kind = (uint8)ECourtshipKind::Unrecognised;   // un couple, sans mariage
+			++World.CoupleStats.Unrecognised;
+			return;
+		}
+		++World.CoupleStats.Asked;
+		FNpcId Deciders[2];
+		const int32 Accord[2] = { CplAccordFor(World, *A, *B, Median, Deciders[0]), CplAccordFor(World, *B, *A, Median, Deciders[1]) };
+		const bool bRefused[2] = { Accord[0] < 0, Accord[1] < 0 };
+		if (!bRefused[0] && !bRefused[1]) { CplMarry(World, C, bRefused, Deciders); return; }
+		++World.CoupleStats.Refused;
+		CplAfterRefusal(World, Index, bRefused, Deciders, Accord);
+	}
+
+	// Ou aller si l'on part : chez un parent, sinon chez un ami ; le plus aime, puis le plus petit Id.
+	FLocationId CplHostFor(const FSimWorld& World, const FNpcRecord& R)
+	{
+		TArray<FNpcId> People;
+		FriendsOf(World, R.Identity.Id, People);
+		if (R.Identity.Father.IsValid()) { People.Add(R.Identity.Father); }
+		if (R.Identity.Mother.IsValid()) { People.Add(R.Identity.Mother); }
+		FLocationId Best;
+		int32 BestOpinion = MIN_int32;
+		uint32 BestId = 0;
+		for (const FNpcId& Id : People)
+		{
+			const FNpcRecord* O = World.FindNpc(Id);
+			if (!O || !IsSimulatedNpc(*O) || !O->State.Home.IsValid() || O->State.Home == R.State.Home) { continue; }
+			const int32 Op = GetOpinion(World, R.Identity.Id, Id, World.Now);
+			if (Op > BestOpinion || (Op == BestOpinion && Id.Value < BestId)) { Best = O->State.Home; BestOpinion = Op; BestId = Id.Value; }
+		}
+		return Best;
+	}
+
+	void CplTryLeave(FSimWorld& World, FNpcId Id, FNpcId Other)
+	{
+		const FCoupleRules& Rules = World.Couple;
+		const FNpcRecord& R = *World.FindNpc(Id);
+		const FLocationId Home = R.State.Home, Host = CplHostFor(World, R);
+		if (!Host.IsValid()) { return; }                         // personne pour l'accueillir : il reste
+		TArray<FNpcId> Young;
+		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(Id.Value))
+		{
+			for (const uint32 V : *Children)
+			{
+				const FNpcRecord* K = World.FindNpc(FNpcId(V));
+				if (K && IsSimulatedNpc(*K) && K->State.Home == Home && K->GetAgeYears(World.Now) < 14) { Young.Add(FNpcId(V)); }
+			}
+		}
+		const int32 Opinion = GetOpinion(World, Id, Other, World.Now);
+		const int32 Leave = 300 + 4 * (Rules.StrainOpinion - Opinion) + 2 * PersonalityAt(World, R, EPersonalityAxis::Courage);
+		const int32 Stay = 300 + 100 * FMath::Min(3, Young.Num()) + 2 * PersonalityAt(World, R, EPersonalityAxis::Loyalty) + 3 * (ValueAt(World, R, ESimValue::Family) - 50);
+		if (Leave <= Stay || !LeaveVillage(World, Id, Host)) { return; }
+		// Les enfants restent, sauf si celui qui part les nourrira mieux ET qu'ils le preferent.
+		const FSimLocation* From = FindLocation(World, Home);
+		const FSimLocation* To = FindLocation(World, Host);
+		if (World.Eco.IsReady() && From && To && CountHomeFood(World, *To).DaysLeft > CountHomeFood(World, *From).DaysLeft)
+		{
+			for (const FNpcId& K : Young)
+			{
+				if (GetOpinion(World, K, Id, World.Now) > GetOpinion(World, K, Other, World.Now)) { SetHome(World, *World.FindNpc(K), Host); }
+			}
+		}
+		CplRemoveStrain(World, Other);
+		CplAddStrain(World, Id, Other, EStrainStage::Left);
+		++World.CoupleStats.Left;
+		MergeOpinion(World, Other, Id, EOpinionReason::Separation, Rules.SeparationValue, FMath::Abs(Rules.SeparationValue), (FSimTime)Rules.SeparationYears * SimTime::Year);
+		AddFeeling(World, Other, EEmotion::Loneliness, Rules.SeparationGrief, EFeelingCause::Separated, Id.Value);
+		AddFeeling(World, Other, EEmotion::Grief, Rules.SeparationGrief, EFeelingCause::Separated, Id.Value);
+	}
+
+	void CplReviewStrains(FSimWorld& World)
+	{
+		const FCoupleRules& Rules = World.Couple;
+		const int32 Today = CplToday(World);
+		// 1) Ceux qui n'en peuvent plus, ceux a qui c'est passe.
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			if (!IsSimulatedNpc(R) || !CplHasLivingSpouse(World, R)) { continue; }
+			if (World.FindNpc(R.State.Spouse)->State.Home != R.State.Home) { continue; }
+			const FNpcId Id = R.Identity.Id;
+			const int32 At = CplStrainIndex(World, Id);
+			const bool bBad = GetOpinion(World, Id, R.State.Spouse, World.Now) < Rules.StrainOpinion;
+			if (bBad && At == INDEX_NONE) { CplAddStrain(World, Id, R.State.Spouse, EStrainStage::Strained); }
+			else if (!bBad && At != INDEX_NONE && World.Strains[At].Stage == (uint8)EStrainStage::Strained) { World.Strains.RemoveAt(At); }
+		}
+		// 2) Partir, revenir, demander l'annulation. Copie : la liste change.
+		const TArray<FSimCoupleStrain> All = World.Strains;
+		for (const FSimCoupleStrain& S : All)
+		{
+			if (CplStrainIndex(World, S.Npc) == INDEX_NONE) { continue; }
+			const FNpcRecord* R = World.FindNpc(S.Npc);
+			const FNpcRecord* O = World.FindNpc(S.Other);
+			if (!R || !O || !IsSimulatedNpc(*R) || !IsSimulatedNpc(*O) || R->State.Spouse != S.Other) { CplRemoveStrain(World, S.Npc); continue; }
+			if (S.Stage == (uint8)EStrainStage::Strained)
+			{
+				if (Today - S.SinceDay >= Rules.StrainDays) { CplTryLeave(World, S.Npc, S.Other); }
+				continue;
+			}
+			const int32 Mine = GetOpinion(World, S.Npc, S.Other, World.Now), Theirs = GetOpinion(World, S.Other, S.Npc, World.Now);
+			if (R->State.Home == O->State.Home || (Mine >= 0 && Theirs >= 0))
+			{
+				if (R->State.Home != O->State.Home) { SetHome(World, *World.FindNpc(S.Npc), O->State.Home); }
+				CplRemoveStrain(World, S.Npc);
+				++World.CoupleStats.Returned;
+				continue;
+			}
+			// Celui qui RESTE peut aller voir l'autorite (EAuthority::Mayor) : une option, pas un automatisme.
+			if (S.Stage == (uint8)EStrainStage::Left)
+			{
+				if (Today - S.SinceDay >= Rules.AnnulAfterDays && Theirs < 0) { CplAddStrain(World, S.Npc, S.Other, EStrainStage::Asked); }
+			}
+			else { AnnulMarriage(World, S.Npc, S.Other); }          // la reponse, le mois suivant : l'autre n'est pas revenu
+		}
+	}
+}
+
+// =====================================================================
+//  Attirance et parente
+// =====================================================================
+bool CoupleOn(const FSimWorld& World) { return World.Bond.bEnabled && World.Couple.bEnabled && World.bDailyLifeEnabled; }
+
+int32 SameSexRatePerMille(const FCoupleRules& Rules, uint64 RegionSeed)
+{
+	// Rien d'autre que la graine de la region : ni le culte, ni la loi locale n'entrent dans ce calcul.
+	FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(RegionSeed, (uint64)ESeedDomain::Couple), 100));
+	return FMath::Clamp(Rules.SameSexPerMille + (int32)Rng.RangeInt(-Rules.SameSexSpread, Rules.SameSexSpread), 0, Rules.SameSexMax);
+}
+
+bool IsDrawnToSameSex(const FCoupleRules& Rules, uint64 RegionSeed, const FNpcRecord& R)
+{
+	return CplPerMille(SimSeed::Combine(SimSeed::Combine(R.Identity.Seed, (uint64)ESeedDomain::Couple), 101)) < SameSexRatePerMille(Rules, RegionSeed);
+}
+
+bool SameSexMarriageAllowed(const FCoupleRules& Rules, uint64 RegionSeed)
+{
+	return CplPerMille(SimSeed::Combine(SimSeed::Combine(RegionSeed, (uint64)ESeedDomain::Couple), 102)) < Rules.SameSexMarriagePerMille;
+}
+
+bool AreAttracted(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
+{
+	const bool bSame = A.Identity.Sex == B.Identity.Sex;
+	return IsDrawnToSameSex(World.Couple, World.WorldSeed, A) == bSame && IsDrawnToSameSex(World.Couple, World.WorldSeed, B) == bSame;
+}
+
+bool AreNearKin(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
+{
+	// Un ancetre commun jusqu'aux grands-parents (soi compris) : freres, oncles et nieces, cousins germains.
+	TArray<FNpcId, TInlineAllocator<7>> Of[2];
+	CplAncestors(World, A, Of[0]);
+	CplAncestors(World, B, Of[1]);
+	for (const FNpcId& X : Of[0]) { if (Of[1].Contains(X)) { return true; } }
+	return false;
+}
+
+const FSimCourtship* FindCourtship(const FSimWorld& World, FNpcId Id)
+{
+	const int32 At = CplCourtshipIndex(World, Id);
+	return At != INDEX_NONE ? &World.Courtships[At] : nullptr;
+}
+
+bool CanCourt(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
+{
+	if (A.Identity.Id == B.Identity.Id || !IsSimulatedNpc(A) || !IsSimulatedNpc(B)) { return false; }
+	if (!CplAgeOk(World, A) || !CplAgeOk(World, B)) { return false; }
+	if (FMath::Abs(A.Identity.BirthTime - B.Identity.BirthTime) > (FSimTime)World.Couple.MaxAgeGapYears * SimTime::Year) { return false; }
+	if (CplHasLivingSpouse(World, A) || CplHasLivingSpouse(World, B)) { return false; }
+	if (FindCourtship(World, A.Identity.Id) || FindCourtship(World, B.Identity.Id)) { return false; }
+	return AreAttracted(World, A, B) && !AreNearKin(World, A, B);
+}
+
+// =====================================================================
+//  Chercher et frequenter
+// =====================================================================
+bool CoupleStart(FSimWorld& World, FNpcId IdA, FNpcId IdB)
+{
+	const FNpcRecord* A = World.FindNpc(IdA);
+	const FNpcRecord* B = World.FindNpc(IdB);
+	if (!A || !B || !CanCourt(World, *A, *B)) { return false; }
+	check(A->GetAgeYears(World.Now) >= 18 && B->GetAgeYears(World.Now) >= 18);   // regle absolue
+	FSimCourtship C;
+	C.A = IdA;
+	C.B = IdB;
+	C.StartDay = CplToday(World);
+	World.Courtships.Insert(C, Algo::LowerBoundBy(World.Courtships, IdA.Value, [](const FSimCourtship& X) { return X.A.Value; }));
+	++World.CoupleStats.Started;
+	return true;
+}
+
+void CoupleSeek(FSimWorld& World, FNpcId Seeker, FSimRandom& Rng)
+{
+	const FCoupleRules& Rules = World.Couple;
+	const int32* Found = World.IndexById.Find(Seeker.Value);
+	if (!Found) { return; }
+	const int32 MyIndex = *Found;
+	const FNpcRecord& Me = World.Population[MyIndex];
+	if (!IsSimulatedNpc(Me) || !CplAgeOk(World, Me) || CplHasLivingSpouse(World, Me) || FindCourtship(World, Seeker)) { return; }   // caduc ; CplEnd reprogramme
+	int32 MinDays = World.Rules.RetryMinDays, MaxDays = World.Rules.RetryMaxDays;
+	if (EmotionLevel(World, Me, EEmotion::Grief) >= Rules.WidowGrief) { MinDays = MaxDays = 30; }   // encore en deuil
+	else
+	{
+		TArray<int32> Candidates;
+		// 1) Ceux qu'il frequente deja (les voisins salues en font partie).
+		if (World.LinksOfIndex.IsValidIndex(MyIndex))
+		{
+			for (const FSimLinkRef& L : World.LinksOfIndex[MyIndex]) { if (L.Target != INDEX_NONE) { Candidates.AddUnique(L.Target); } }
+		}
+		// 2) Au plus 12 celibataires de son age, lus dans l'index par sexe et tranche de cinq ans. Jamais toute la population.
+		const bool bSame = IsDrawnToSameSex(Rules, World.WorldSeed, Me);
+		const ENpcSex Wanted = (Me.Identity.Sex == ENpcSex::Male) == bSame ? ENpcSex::Male : ENpcSex::Female;
+		const int32 Offsets[] = { 0, 1, -1, 2, -2 };
+		int32 Strangers = 0;
+		for (const int32 Offset : Offsets)
+		{
+			const TArray<int32>* Band = World.PeopleByBirth.Find(CplBandKey(Me, Offset, Wanted));
+			if (!Band || Band->Num() == 0) { continue; }
+			const int32 Start = (int32)Rng.RangeInt(0, Band->Num() - 1);
+			const int32 Reads = FMath::Min(Band->Num(), Rules.MaxStrangerReads / (int32)UE_ARRAY_COUNT(Offsets));
+			for (int32 k = 0; k < Reads && Strangers < Rules.MaxStrangers; ++k)
+			{
+				const int32 P = (*Band)[(Start + k) % Band->Num()];
+				if (Candidates.Contains(P) || !CanCourt(World, Me, World.Population[P])) { continue; }
+				Candidates.Add(P);
+				++Strangers;
+			}
+		}
+		const FSimLocation* MyHome = FindLocation(World, Me.State.Home);
+		FNpcId Best;
+		int32 BestScore = MIN_int32;
+		for (const int32 P : Candidates)
+		{
+			const FNpcRecord& O = World.Population[P];
+			if (!CanCourt(World, Me, O)) { continue; }
+			const int32 Opinion = GetOpinion(World, Seeker, O.Identity.Id, World.Now);
+			if (Opinion < 0 || GetOpinion(World, O.Identity.Id, Seeker, World.Now) < 0) { continue; }
+			int32 Score = 10 * Opinion + (int32)FMath::Min<int64>(200, CplWealth(World, O.State.Home) / 50);
+			if (const FSimLocation* Home = MyHome ? FindLocation(World, O.State.Home) : nullptr)
+			{
+				const FIntVector D = Home->PositionMeters - MyHome->PositionMeters;
+				Score -= FMath::Min(Rules.DistanceMax, Rules.DistanceWeight * (FMath::Abs(D.X) + FMath::Abs(D.Y)));
+			}
+			if (Score > BestScore || (Score == BestScore && O.Identity.Id.Value < Best.Value)) { Best = O.Identity.Id; BestScore = Score; }
+		}
+		if (Best.IsValid() && CoupleStart(World, Seeker, Best)) { return; }
+		// Un foyer sans autre adulte manque de bras : il cherche plus souvent.
+		const FSimLocation* Home = FindLocation(World, Me.State.Home);
+		if (Home && Home->Mouths <= 1) { MaxDays = FMath::Max(MinDays, MaxDays * 1000 / (1000 + Rules.LoneHomePerMille)); }
+	}
+	ScheduleEvent(World, World.Now + (FSimTime)Rng.RangeInt(MinDays, MaxDays) * SimTime::Day, ESimEventType::MarriageAttempt, Seeker);
+}
+
+FLocationId CourtshipVisitTarget(const FSimWorld& World, const FNpcRecord& R)
+{
+	if (!CoupleOn(World) || World.Courtships.Num() == 0) { return FLocationId(); }
+	const FSimCourtship* C = FindCourtship(World, R.Identity.Id);
+	if (!C) { return FLocationId(); }
+	const bool bFirst = C->A == R.Identity.Id;
+	const int32 Every = FMath::Max(2, World.Couple.VisitEveryDays);
+	if ((CplToday(World) + (int32)(C->A.Value % 97)) % Every != (bFirst ? 0 : 1)) { return FLocationId(); }   // chacun son jour
+	const FNpcRecord* O = World.FindNpc(bFirst ? C->B : C->A);
+	return O && IsSimulatedNpc(*O) && O->State.Home != R.State.Home ? O->State.Home : FLocationId();
+}
+
+void CoupleVisitEnd(FSimWorld& World, FNpcId Visitor, FLocationId Where)
+{
+	const FSimCourtship* C = CoupleOn(World) ? FindCourtship(World, Visitor) : nullptr;
+	if (!C) { return; }
+	const FNpcId Other = C->A == Visitor ? C->B : C->A;
+	const FNpcRecord* O = World.FindNpc(Other);
+	if (!O || !IsSimulatedNpc(*O) || O->State.Activity.Location != Where || World.Now < O->State.Activity.Arrive) { return; }   // absent : visite pour rien
+	BondShareTime(World, Visitor, Other, World.Bond.GainVisit);
+}
+
+// =====================================================================
+//  Les familles
+// =====================================================================
+int32 FamilyAccord(int32 OnSuitor, int32 OnHead, int64 Mine, int64 Theirs, int64 Median)
+{
+	Mine = FMath::Max<int64>(0, Mine);
+	Theirs = FMath::Max<int64>(0, Theirs);
+	const int64 Stake = FMath::Clamp<int64>(500 * Mine / FMath::Max<int64>(1, Median), 0, 1000);
+	const int64 Gap = FMath::Clamp<int64>((Mine - Theirs) * 1000 / FMath::Max<int64>(1, Mine), 0, 1000);
+	return (int32)(200 + 5 * (int64)OnSuitor + 3 * (int64)OnHead - 600 * Stake * Gap / 1000000);
+}
+
+FNpcId FamilyDecider(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R) { return FNpcId(); }
+	// Un parent vivant : celui de la maison d'abord, puis le plus age.
+	const FNpcId Parents[2] = { R->Identity.Father, R->Identity.Mother };
+	const FNpcRecord* Best = nullptr;
+	for (const FNpcId& P : Parents)
+	{
+		const FNpcRecord* O = P.IsValid() ? World.FindNpc(P) : nullptr;
+		if (!O || !IsSimulatedNpc(*O)) { continue; }
+		const bool bHere = O->State.Home == R->State.Home, bBestHere = Best && Best->State.Home == R->State.Home;
+		if (!Best || (bHere != bBestHere ? bHere : O->Identity.BirthTime < Best->Identity.BirthTime)) { Best = O; }
+	}
+	if (Best) { return Best->Identity.Id; }
+	const FNpcId Head = HouseholdHead(World, R->State.Home);
+	return Head == Id ? FNpcId() : Head;
+}
+
+// =====================================================================
+//  Branchements
+// =====================================================================
+void CoupleVillageDay(FSimWorld& World)
+{
+	if (!CoupleOn(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Couple);
+	const FCoupleRules& Rules = World.Couple;
+	const int32 Today = CplToday(World);
+	// Disputes de couple, sans rupture : une par semaine au plus, si l'opinion est negative et la colere forte.
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		const FNpcId A = R.Identity.Id, B = R.State.Spouse;
+		if (!B.IsValid() || B.Value < A.Value || (Today + (int32)(A.Value % 7)) % 7 != 0 || !IsSimulatedNpc(R)) { continue; }
+		const FNpcRecord* S = World.FindNpc(B);
+		if (!S || !IsSimulatedNpc(*S) || S->State.Home != R.State.Home) { continue; }
+		const bool bA = EmotionLevel(World, R, EEmotion::Anger) > Rules.QuarrelAnger && GetOpinion(World, A, B, World.Now) < 0;
+		const bool bB = EmotionLevel(World, *S, EEmotion::Anger) > Rules.QuarrelAnger && GetOpinion(World, B, A, World.Now) < 0;
+		if (!bA && !bB) { continue; }
+		const FSimTime Long = (FSimTime)World.Emotion.QuarrelOpinionDays * SimTime::Day;
+		AddOpinion(World, A, B, EOpinionReason::Quarrel, Rules.QuarrelOpinion, Long);
+		AddOpinion(World, B, A, EOpinionReason::Quarrel, Rules.QuarrelOpinion, Long);
+		++World.CoupleStats.Quarrels;
+	}
+	if (SimCalendar::ToDate(World.Now).DayOfMonth == 1) { CoupleMonthly(World); }
+}
+
+void CoupleMonthly(FSimWorld& World)
+{
+	const int64 Median = CplMedianWealth(World);
+	TArray<FNpcId> Firsts;
+	for (const FSimCourtship& C : World.Courtships) { Firsts.Add(C.A); }
+	for (const FNpcId& A : Firsts)
+	{
+		const int32 At = CplCourtshipIndex(World, A);            // un mariage ou une fin a pu changer la liste
+		if (At != INDEX_NONE) { CplReviewCourtship(World, At, Median); }
+	}
+	CplReviewStrains(World);
+	const int32 Oldest = CplToday(World) - 10 * SimCalendar::DaysPerYear;
+	World.CoupleChoices.RemoveAll([Oldest](const FSimCoupleChoice& C) { return C.Day < Oldest; });
+}
+
+void CoupleOnDailyLifeEnabled(FSimWorld& World)
+{
+	RebuildCoupleDerived(World);
+	if (!CoupleOn(World)) { return; }
+	// La frequentation retarde les noces : les recherches deja prevues par l'histoire avancent d'autant, jamais avant 18 ans.
+	for (FSimEvent& E : World.EventHeap)
+	{
+		if (E.Type != ESimEventType::MarriageAttempt) { continue; }
+		const FNpcRecord* R = World.FindNpc(E.Primary);
+		if (!R) { continue; }
+		const FSimTime Adult = R->Identity.BirthTime + (FSimTime)World.Rules.MinMarriageAgeYears * SimTime::Year;
+		E.Time = FMath::Min(E.Time, FMath::Max3(World.Now, Adult, E.Time - (FSimTime)World.Couple.LeadDays * SimTime::Day));
+	}
+	World.EventHeap.Heapify(FSimEventEarlier());
+	// Les veufs et les celibataires que l'histoire a oublies cherchent de nouveau, dans l'annee.
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (IsSimulatedNpc(R) && CplAgeOk(World, R)) { CplScheduleSeek(World, R.Identity.Id, 1, 365); }
+	}
+}
+
+void CoupleOnDeath(FSimWorld& World, FNpcId Dead, FNpcId Spouse)
+{
+	if (!CoupleOn(World)) { return; }
+	const int32 At = CplCourtshipIndex(World, Dead);
+	if (At != INDEX_NONE)
+	{
+		const bool bA = World.Courtships[At].A == Dead;
+		CplEnd(World, At, bA ? 0 : World.Couple.GiveUpGrief, bA ? World.Couple.GiveUpGrief : 0);
+	}
+	CplRemoveStrain(World, Dead);
+	if (Spouse.IsValid()) { CplRemoveStrain(World, Spouse); CplScheduleSeek(World, Spouse, 30, 90); }
+}
+
+bool CoupleMayHaveChild(const FSimWorld& World, const FNpcRecord& Mother, const FNpcRecord& Father)
+{
+	return !CoupleOn(World) || (Mother.State.Spouse == Father.Identity.Id && Father.State.Spouse == Mother.Identity.Id && Mother.State.Home == Father.State.Home);
+}
+
+bool AnnulMarriage(FSimWorld& World, FNpcId IdA, FNpcId IdB)
+{
+	FNpcRecord* A = World.FindNpc(IdA);
+	FNpcRecord* B = World.FindNpc(IdB);
+	if (!A || !B || A->State.Spouse != IdB || B->State.Spouse != IdA) { return false; }
+	// Une annulation n'est pas un veuvage : plus aucun lien, d'aucun cote. FormerSpouse ne s'en deduit donc pas.
+	A->State.Spouse = FNpcId();
+	B->State.Spouse = FNpcId();
+	CplRemoveStrain(World, IdA);
+	CplRemoveStrain(World, IdB);
+	FChronicleEntry Entry;
+	Entry.Time = World.Now;
+	Entry.Type = EChronicleType::Annulment;
+	Entry.A = IdA;
+	Entry.B = IdB;
+	World.Chronicle.Add(Entry);
+	++World.CoupleStats.Annulled;
+	if (CoupleOn(World))
+	{
+		CplScheduleSeek(World, IdA, World.Rules.RetryMinDays, World.Rules.RetryMaxDays);
+		CplScheduleSeek(World, IdB, World.Rules.RetryMinDays, World.Rules.RetryMaxDays);
+	}
+	return true;
+}
+
+void CoupleNoteBorn(FSimWorld& World, int32 PopIndex)
+{
+	const FNpcRecord& R = World.Population[PopIndex];
+	if (R.Identity.Kind == ENpcKind::Npc) { World.PeopleByBirth.FindOrAdd(CplBandKey(R, 0, R.Identity.Sex)).Add(PopIndex); }
+}
+
+void RebuildCoupleDerived(FSimWorld& World)
+{
+	RebuildServiceIndex(World);
+	World.PeopleByBirth.Reset();
+	for (int32 i = 0; i < World.Population.Num(); ++i) { CoupleNoteBorn(World, i); }   // ordre de Population = ordre des naissances
+}
+
+bool ValidateCouples(const FSimWorld& World, FString& OutError)
+{
+	TSet<uint32> Seen;
+	for (int32 i = 0; i < World.Courtships.Num(); ++i)
+	{
+		const FSimCourtship& C = World.Courtships[i];
+		const FNpcRecord* A = World.FindNpc(C.A);
+		const FNpcRecord* B = World.FindNpc(C.B);
+		const bool bTwice = Seen.Contains(C.A.Value) || Seen.Contains(C.B.Value) || C.A == C.B;
+		Seen.Add(C.A.Value);
+		Seen.Add(C.B.Value);
+		const FSimTime Start = ((FSimTime)C.StartDay + 1) * SimTime::Day;   // le jour ou elle a commence
+		if (!A || !B || bTwice || (i > 0 && World.Courtships[i - 1].A.Value >= C.A.Value) || A->GetAgeYears(Start) < 18 || B->GetAgeYears(Start) < 18)
+		{
+			OutError = FString::Printf(TEXT("Frequentation %d (%u, %u) : inconnu, en double, mal triee ou mineur"), i, C.A.Value, C.B.Value);
+			return false;
+		}
+	}
+	for (int32 i = 1; i < World.Strains.Num(); ++i)
+	{
+		if (World.Strains[i - 1].Npc.Value >= World.Strains[i].Npc.Value) { OutError = TEXT("Couples en difficulte : liste mal triee"); return false; }
+	}
+	return true;
+}
+
+// =====================================================================
+//  Debug et sauvegarde
+// =====================================================================
+FString DescribeCouples(const FSimWorld& World)
+{
+	const FCoupleStats& S = World.CoupleStats;
+	int32 Unrecognised = 0;
+	for (const FSimCourtship& C : World.Courtships) { Unrecognised += C.Kind == (uint8)ECourtshipKind::Unrecognised ? 1 : 0; }
+	TArray<int32> Days = S.CourtDays;
+	Days.Sort();
+	int32 Free = 0, Married = 0;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || !CplAgeOk(World, R)) { continue; }
+		(CplHasLivingSpouse(World, R) ? Married : Free) += 1;
+	}
+	// Comment les epoux s'entendent : sans cela, on ne sait pas si l'absence de separations est normale.
+	TArray<int32> Between;
+	int32 Below = 0, Angry = 0;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || !CplHasLivingSpouse(World, R)) { continue; }
+		Between.Add(GetOpinion(World, R.Identity.Id, R.State.Spouse, World.Now));
+		Below += Between.Last() < 0 ? 1 : 0;
+		Angry += EmotionLevel(World, R, EEmotion::Anger) > World.Couple.QuarrelAnger ? 1 : 0;
+	}
+	Between.Sort();
+	FString Text = FString::Printf(TEXT("Entre epoux : opinion la plus basse %d, mediane %d, %d sous 0 ; %d en colere\n"),
+		Between.Num() > 0 ? Between[0] : 0, Between.Num() > 0 ? Between[Between.Num() / 2] : 0, Below, Angry);
+	Text += FString::Printf(TEXT("Couples : %d maries et %d libres (18-50 ans) ; %d frequentations en cours, dont %d couples non reconnus ; %d couples vont mal ou vivent separes\n"),
+		Married, Free, World.Courtships.Num(), Unrecognised, World.Strains.Num());
+	Text += FString::Printf(TEXT("  Depuis le debut : %d frequentations, %d finies sans noces, %d demandes, %d refus des familles, %d mariages (duree mediane %d jours), %d contre l'avis\n"),
+		S.Started, S.Ended, S.Asked, S.Refused, S.Married, Days.Num() > 0 ? Days[Days.Num() / 2] : 0, S.Defied);
+	Text += FString::Printf(TEXT("  Apres un refus : renoncer %d, attendre %d, insister %d, passer outre %d ; dots %lld deniers et %lld kg\n"),
+		S.Options[0], S.Options[1], S.Options[2], S.Options[3], (long long)S.DowryMoney, (long long)S.DowryKg);
+	Text += FString::Printf(TEXT("  Disputes %d, departs %d, retours %d, annulations %d ; meme sexe : %d pour mille, mariage %s\n"),
+		S.Quarrels, S.Left, S.Returned, S.Annulled, SameSexRatePerMille(World.Couple, World.WorldSeed), SameSexMarriageAllowed(World.Couple, World.WorldSeed) ? TEXT("reconnu") : TEXT("non reconnu"));
+	Text += FString::Printf(TEXT("Services : %d notes, %d en memoire (%d octets chacun) ; nourriture : %d demandes, %d dons (%lld kg), %d refus ; demandes d'aide ce matin : %d"),
+		S.Services, World.Services.Num(), (int32)sizeof(FSimService), S.FoodAsked, S.FoodGiven, (long long)S.FoodKg, S.FoodRefused, World.HelpRequests.Num());
+	return Text;
+}
+
+FString FormatCoupleSheet(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R) { return TEXT("  Couple : inconnu"); }
+	FString Text = TEXT("  Couple : ");
+	if (CplHasLivingSpouse(World, *R))
+	{
+		Text += FString::Printf(TEXT("marie a %u (opinion %+d)%s"), R->State.Spouse.Value, GetOpinion(World, Id, R->State.Spouse, World.Now),
+			World.FindNpc(R->State.Spouse)->State.Home != R->State.Home ? TEXT(", ils vivent separes") : TEXT(""));
+	}
+	else if (const FSimCourtship* C = FindCourtship(World, Id))
+	{
+		const FNpcId Other = C->A == Id ? C->B : C->A;
+		Text += FString::Printf(TEXT("%s %u depuis %d jours (opinion %+d, %d refus)"), C->Kind == (uint8)ECourtshipKind::Unrecognised ? TEXT("en couple avec") : TEXT("frequente"),
+			Other.Value, CplToday(World) - C->StartDay, GetOpinion(World, Id, Other, World.Now), (int32)C->Refusals);
+	}
+	else { Text += R->State.Spouse.IsValid() ? TEXT("veuf ou veuve") : TEXT("personne"); }
+	static const TCHAR* const Options[] = { TEXT("renonce"), TEXT("attend"), TEXT("insiste"), TEXT("passe outre") };
+	for (const FSimCoupleChoice& C : World.CoupleChoices)
+	{
+		if (C.Npc != Id) { continue; }
+		Text += FString::Printf(TEXT("\n    jour %d, pour %u : la famille refuse (accord %d) ; choix : %s (renoncer %d, attendre %d, insister %d, passer outre %d)"),
+			C.Day, C.Other.Value, (int32)C.Accord, Options[FMath::Min<int32>(C.Option, 3)], (int32)C.Scores[0], (int32)C.Scores[1], (int32)C.Scores[2], (int32)C.Scores[3]);
+	}
+	Text += TEXT("\n  Services recus :");
+	int32 Shown = 0;
+	if (const TArray<int32>* Mine = World.ServicesByOwner.Find(Id.Value))
+	{
+		for (int32 k = Mine->Num() - 1; k >= 0 && Shown < 8; --k, ++Shown)
+		{
+			const FSimService& S = World.Services[(*Mine)[k]];
+			Text += FString::Printf(TEXT(" %s de %u (jour %d, poids %d)"), ServiceKindName((EServiceKind)S.Kind), S.Helper.Value, S.Day, (int32)S.Weight);
+		}
+	}
+	return Text + (Shown == 0 ? TEXT(" aucun") : TEXT(""));
+}
+
+FArchive& operator<<(FArchive& Ar, FSimCourtship& C)
+{
+	Ar << C.A; Ar << C.B; Ar << C.StartDay; Ar << C.Kind; Ar << C.Stage; Ar << C.Refusals; Ar << C.Wait;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimAdvance& A)
+{
+	Ar << A.Npc; Ar << A.Money; Ar << A.GrainKg;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimCoupleStrain& S)
+{
+	Ar << S.Npc; Ar << S.Other; Ar << S.SinceDay; Ar << S.Stage;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimCoupleChoice& C)
+{
+	Ar << C.Npc; Ar << C.Other; Ar << C.Day; Ar << C.Accord;
+	for (int16& S : C.Scores) { Ar << S; }
+	Ar << C.Option;
+	return Ar;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

À la fin d'une journée au champ d'un voisin, le service est noté. Une visite « de cour » terminée ne compte pas comme une visite à la famille.

```diff
--- avant
+++ apres
@@ -394,5 +394,9 @@
 				Detail = ApplyFarmWork(World, *R, A.RecipeIndex, Minutes) ? 1 : 0;
 				World.DailyRecipes += Detail;
-				if (Detail && FieldHome.IsValid() && FieldHome != R->State.Home) { EmotionHelped(World, FieldHome, Event.Primary); }   // il a aide un voisin
+				if (Detail && FieldHome.IsValid() && FieldHome != R->State.Home) 
+				{
+					EmotionHelped(World, FieldHome, Event.Primary);   // il a aide un voisin
+					ServiceFieldHelp(World, FieldHome, Event.Primary, Minutes);   // phase 8 : le voisin s'en souviendra
+				}
 				R = World.FindNpc(Event.Primary);
 				break;
@@ -459,4 +463,13 @@
 		Stress.SetValue(Stress.ValueAt(World.Now) - World.Mind.VisitStressRelief, World.Now);
 		FSimMind& Mind = MindOf(World, Event.Primary);
+		if (const FSimProject* Court = FindProject(Mind, EProjectType::Courtship); Court && Court->Target == FinishedAt)
+		{
+			// Phase 8 : il est alle voir la personne qu'il frequente, pas sa famille.
+			for (FSimProject& P : Mind.Projects) { if (P.Type == EProjectType::Courtship) { P = FSimProject(); } }
+			CoupleVisitEnd(World, Event.Primary, FinishedAt);
+			R = World.FindNpc(Event.Primary);
+			Detail = 2;
+			break;
+		}
 		Mind.LastVisitDay = (int32)(World.Now / SimTime::Day);
 		for (FSimProject& P : Mind.Projects) { if (P.Type == EProjectType::VisitFamily) { P = FSimProject(); } }
@@ -606,4 +619,5 @@
 	World.bDailyLifeEnabled = true;
 	BondOnDailyLifeEnabled(World);                             // phase 8 : liens de depart, AVANT les premieres activites
+	CoupleOnDailyLifeEnabled(World);                           // phase 8 : les recherches de conjoint avancent
 	// Ordre du TABLEAU ; un flux par PNJ, derive de son Id : ajouter un PNJ ne change pas les autres.
 	for (int32 i = 0; i < World.Population.Num(); ++i)
@@ -844,4 +858,6 @@
 		return false;
 	}
+
+	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
 
 	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp` (modifié)

Deux causes de chagrin nouvelles (amour fini, conjoint parti), et l'hébergement devient un service.

```diff
--- avant
+++ apres
@@ -253,4 +253,6 @@
 		case EFeelingCause::RefusedHelp:      return E.GuiltDays;
 		case EFeelingCause::Quarrel:          return E.QuarrelAngerDays;
+		case EFeelingCause::LoveLost:         return World.Couple.LoveLostDays;
+		case EFeelingCause::Separated:        return World.Couple.SeparationGriefDays;
 		case EFeelingCause::Contagion:
 			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
@@ -526,4 +528,5 @@
 			const int32 Days = FMath::Max(0, (EmoNowMinute(World) - (M.LastBreakdownDay * EmoDayMinutes)) / EmoDayMinutes);
 			AddFeeling(World, Id, EEmotion::Gratitude, E.GratitudeForce, EFeelingCause::HelpReceived, HostHead.Value);
+			AddService(World, Id, HostHead, EServiceKind::Hosting, 10 + 10 * Days);   // phase 8 : il s'en souviendra
 			if (HostHead.IsValid() && Days > 2)
 			{
@@ -1831,5 +1834,5 @@
 		TEXT("bonne recolte"), TEXT("mauvaise recolte"), TEXT("terre obtenue"), TEXT("terre refusee"), TEXT("defrichement fini"), TEXT("reveil le ventre vide"),
 		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
-		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande") };
+		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
 	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

Chaque nuit, le village traite les demandes d'aide puis les couples.

```diff
--- avant
+++ apres
@@ -710,4 +710,6 @@
 	ExecuteTownDues(World);
 	if (Date.DayOfMonth == 1) { JoinKin(World); }
+	ServicesVillageDay(World);                                 // phase 8 : demandes d'aide, dons de nourriture
+	CoupleVillageDay(World);                                   // phase 8 : disputes ; le premier du mois, demandes et noces
 	EmptyDeadHomes(World);
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp` (modifié)

Un projet de réveil : aller voir la personne que l'on fréquente.

```diff
--- avant
+++ apres
@@ -223,4 +223,6 @@
 		const int32 Grave = VisitGraveStrength(World, *R);
 		if (Grave > 0) { Wake.Add({ EProjectType::VisitGrave, Grave, World.Cemetery }); }
+		const FLocationId Beloved = CourtshipVisitTarget(World, *R);   // phase 8
+		if (Beloved.IsValid()) { Wake.Add({ EProjectType::Courtship, 255, Beloved }); }
 	}
 	{
@@ -394,5 +396,5 @@
 const TCHAR* ProjectName(EProjectType Type)
 {
-	static const TCHAR* Names[] = { TEXT("aucun"), TEXT("faire des reserves"), TEXT("epargner"), TEXT("voir la famille"), TEXT("se reposer"), TEXT("aller sur la tombe") };
+	static const TCHAR* Names[] = { TEXT("aucun"), TEXT("faire des reserves"), TEXT("epargner"), TEXT("voir la famille"), TEXT("se reposer"), TEXT("aller sur la tombe"), TEXT("faire sa cour") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EProjectType::Count, "un nom par projet");
 	return (int32)Type < (int32)EProjectType::Count ? Names[(int32)Type] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp` (modifié)

La fiche montre les liens et le couple.

```diff
--- avant
+++ apres
@@ -163,4 +163,5 @@
 	Text += FString::Printf(TEXT("  En ce moment : %s%s\n"), *FormatActivity(World, Id), R->State.Activity.Arrive > Now ? TEXT(", en chemin") : TEXT(""));
 	Text += FormatEmotionSheet(World, Id);                     // phase 7 : emotions, valeurs, ecarts de caractere, phobies, ruptures
+	if (World.Bond.bEnabled) { Text += FormatBondSheet(World, Id) + TEXT("\n") + FormatCoupleSheet(World, Id) + TEXT("\n"); }   // phase 8
 	SheetAppendHousehold(World, *R, Text);
 	SheetAppendLand(World, *R, Text);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimService.cpp` (nouveau fichier)

Les services reçus, la mémoire partagée de 30 places, les demandes d'aide et les dons de nourriture.

```diff
--- avant
+++ apres
@@ -0,0 +1,316 @@
+#include "Sim/SimCouple.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimCalendar.h"
+
+// =====================================================================
+//  Phase 8A : les services rendus, et les demandes d'aide du village.
+//  Noms prefixes "Serv" : uniques dans le build unity.
+// =====================================================================
+namespace
+{
+	int32 ServToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	// Ce qui reste d'un service, en pour mille : ligne droite sur Fade annees.
+	int32 ServLeftPerMille(const FSimService& S, FSimTime Now)
+	{
+		const int32 Total = FMath::Max(1, (int32)S.Fade * SimCalendar::DaysPerYear);
+		const int32 Left = Total - ((int32)(Now / SimTime::Day) - S.Day);
+		return S.Weight == 0 ? 0 : (int32)((int64)FMath::Clamp(Left, 0, Total) * 1000 / Total);
+	}
+
+	// Les chefs de foyer, trouves au plus une fois par passage : chaque recherche parcourt la population.
+	struct FServHeads
+	{
+		const FSimWorld& World;
+		TMap<uint32, FNpcId> Known;                            // recherches seulement
+		explicit FServHeads(const FSimWorld& InWorld) : World(InWorld) {}
+		FNpcId Of(FLocationId Home)
+		{
+			if (const FNpcId* Found = Known.Find(Home.Value)) { return *Found; }
+			const FNpcId Head = HouseholdHead(World, Home);
+			Known.Add(Home.Value, Head);
+			return Head;
+		}
+	};
+
+	// Les maisons a qui l'on peut demander : famille, amis, six voisins. Rien d'autre : on ne voit pas tout le village.
+	void ServHomesToAsk(const FSimWorld& World, const FNpcRecord& Asker, TArray<FLocationId>& Out)
+	{
+		Out.Reset();
+		const FLocationId Mine = Asker.State.Home;
+		auto AddPerson = [&](FNpcId Id)
+		{
+			const FNpcRecord* O = Id.IsValid() ? World.FindNpc(Id) : nullptr;
+			if (O && IsSimulatedNpc(*O) && O->State.Home.IsValid() && O->State.Home != Mine) { Out.AddUnique(O->State.Home); }
+		};
+		AddPerson(Asker.Identity.Father);
+		AddPerson(Asker.Identity.Mother);
+		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(Asker.Identity.Id.Value)) { for (const uint32 C : *Children) { AddPerson(FNpcId(C)); } }
+		if (const TArray<uint32>* Siblings = Asker.Identity.Mother.IsValid() ? World.ChildrenByParent.Find(Asker.Identity.Mother.Value) : nullptr)
+		{
+			for (const uint32 C : *Siblings) { AddPerson(FNpcId(C)); }
+		}
+		TArray<FNpcId> Friends;
+		FriendsOf(World, Asker.Identity.Id, Friends);
+		for (const FNpcId F : Friends) { AddPerson(F); }
+		const int32 L = (int32)Mine.Value - 1;
+		if (World.NeighboursOfLocation.IsValidIndex(L))
+		{
+			for (const int32 N : World.NeighboursOfLocation[L]) { Out.AddUnique(World.Locations[N].Id); }
+		}
+	}
+
+	// Refus recent : on ne redemande pas tout de suite a la meme personne.
+	bool ServRefusedLately(const FSimWorld& World, FNpcId Asker, FNpcId Giver)
+	{
+		const TArray<int32>* Positions = World.OpinionsByPair.Find(MakeOpinionPairKey(Asker, Giver));
+		if (!Positions) { return false; }
+		for (const int32 P : *Positions)
+		{
+			const FOpinionModifier& M = World.Opinions[P];
+			if (M.Reason == EOpinionReason::RefusedHelp && !M.IsExpired(World.Now)
+				&& World.Now - M.Start < (FSimTime)World.Service.AskAgainDays * SimTime::Day) { return true; }
+		}
+		return false;
+	}
+
+	void ServAskFood(FSimWorld& World, const FSimHelpRequest& Request, FServHeads& Heads)
+	{
+		const FServiceRules& S = World.Service;
+		const FNpcRecord* Asker = World.FindNpc(Request.Asker);
+		if (!Asker) { return; }
+		TArray<FLocationId> Homes;
+		ServHomesToAsk(World, *Asker, Homes);
+		struct FGiver { FNpcId Head; FLocationId Home; int32 Opinion; };
+		TArray<FGiver> Givers;
+		for (const FLocationId Home : Homes)
+		{
+			const FNpcId Head = Heads.Of(Home);
+			if (!Head.IsValid() || Head == Request.Asker || ServRefusedLately(World, Request.Asker, Head)) { continue; }
+			Givers.Add({ Head, Home, GetOpinion(World, Request.Asker, Head, World.Now) });
+		}
+		// On va d'abord chez ceux que l'on aime ; a egalite, le plus petit Id.
+		Givers.Sort([](const FGiver& A, const FGiver& B) { return A.Opinion != B.Opinion ? A.Opinion > B.Opinion : A.Head.Value < B.Head.Value; });
+		for (const FGiver& G : Givers)
+		{
+			const FNpcRecord* Head = World.FindNpc(G.Head);
+			FSimLocation* From = SimStock::Find(World, G.Home);
+			FSimLocation* To = SimStock::Find(World, Request.Place);
+			if (!Head || !From || !To) { continue; }
+			const FHomeFood Food = CountHomeFood(World, *From);
+			const int32 Want = S.GiftKgPerMouth * FMath::Max<int32>(1, To->Mouths);
+			// Un refus ne compte que si l'aide etait possible : de quoi donner, ni affame, ni en plein deuil. Sinon, on passe au suivant.
+			const int32 KeepKg = (int32)((int64)Food.Mouths * World.Economy.FoodGramsPerDay * S.GiverKeepsDays / 1000);
+			const bool bPossible = Food.TotalFreeKg - Want >= KeepKg && Head->Needs[(int32)ENeed::Hunger].ValueAt(World.Now) < 800
+				&& EmotionLevel(World, *Head, EEmotion::Grief) < 500;
+			if (!bPossible) { continue; }
+			++World.CoupleStats.FoodAsked;
+			const int32 Will = 500 + 8 * GetOpinion(World, G.Head, Request.Asker, World.Now)
+				+ 3 * PersonalityAt(World, *Head, EPersonalityAxis::Loyalty)
+				+ 3 * (ValueAt(World, *Head, ESimValue::Faith) - 50) - 4 * (ValueAt(World, *Head, ESimValue::Money) - 50);
+			if (Will < 500)
+			{
+				++World.CoupleStats.FoodRefused;
+				MergeOpinion(World, Request.Asker, G.Head, EOpinionReason::RefusedHelp, S.RefusedValue, S.RefusedCap, (FSimTime)S.RefusedYears * SimTime::Year);
+				return;                                           // une demande par foyer et par nuit
+			}
+			int32 Given = 0;
+			for (int32 c = 1; c < (int32)ECrop::Count && Given < Want; ++c)
+			{
+				Given += SimStock::Move(World, *From, *To, World.Eco.Crop[c], FMath::Min(Want - Given, Food.FreeKg[c]));
+			}
+			if (Given <= 0) { continue; }
+			++World.CoupleStats.FoodGiven;
+			World.CoupleStats.FoodKg += Given;
+			const FLocationId Place = Request.Place;
+			AddService(World, Request.Asker, G.Head, EServiceKind::Food, Given / 2 + (Request.Urgency >= 500 ? S.DangerWeight : 0));
+			EmotionHelped(World, Place, G.Head);
+			return;
+		}
+	}
+}
+
+bool ServicesOn(const FSimWorld& World) { return World.Bond.bEnabled && World.Bond.bServices && World.bDailyLifeEnabled; }
+
+int32 ServiceImportance(const FSimService& S, FSimTime Now) { return (int32)S.Weight * 4 * ServLeftPerMille(S, Now) / 1000; }
+
+int32 HelpedValue(const FSimWorld& World, FNpcId Owner, FNpcId Helper, FSimTime Now)
+{
+	if (World.Services.Num() == 0) { return 0; }
+	const TArray<int32>* Mine = World.ServicesByOwner.Find(Owner.Value);
+	if (!Mine) { return 0; }
+	int32 Sum = 0;                                             // en milliemes de point
+	for (const int32 P : *Mine)
+	{
+		const FSimService& S = World.Services[P];
+		if (S.Helper == Helper) { Sum += (int32)S.Weight * 300 * ServLeftPerMille(S, Now) / 1000; }
+	}
+	return FMath::Min(World.Service.HelpedMax, Sum / 1000);
+}
+
+int32 CountServices(const FSimWorld& World, FNpcId Owner, int32& OutWeakest, int32& OutImportance)
+{
+	OutWeakest = INDEX_NONE;
+	OutImportance = 0;
+	int32 Count = 0;
+	const TArray<int32>* Mine = World.ServicesByOwner.Find(Owner.Value);
+	if (!Mine) { return 0; }
+	for (const int32 P : *Mine)                                // ordre des ajouts : a egalite, le plus ancien sort
+	{
+		if (World.Services[P].Weight == 0) { continue; }
+		++Count;
+		const int32 I = ServiceImportance(World.Services[P], World.Now);
+		if (OutWeakest == INDEX_NONE || I < OutImportance) { OutWeakest = P; OutImportance = I; }
+	}
+	return Count;
+}
+
+void ForgetService(FSimWorld& World, int32 Position)
+{
+	if (!World.Services.IsValidIndex(Position)) { return; }
+	World.Services[Position].Weight = 0;
+	if (TArray<int32>* Mine = World.ServicesByOwner.Find(World.Services[Position].Owner.Value)) { Mine->Remove(Position); }   // stable
+}
+
+void AddService(FSimWorld& World, FNpcId Owner, FNpcId Helper, EServiceKind Kind, int32 Weight)
+{
+	Weight = FMath::Clamp(Weight, 0, 100);
+	if (!ServicesOn(World) || !Owner.IsValid() || !Helper.IsValid() || Owner == Helper || Weight == 0) { return; }
+	const FServiceRules& Rules = World.Service;
+	const int32 Today = ServToday(World);
+	if (const TArray<int32>* Mine = World.ServicesByOwner.Find(Owner.Value))
+	{
+		for (const int32 P : *Mine)
+		{
+			FSimService& S = World.Services[P];
+			if (S.Weight > 0 && S.Helper == Helper && S.Kind == (uint8)Kind && Today - S.Day <= Rules.MergeDays)
+			{
+				S.Weight = (uint8)FMath::Min(100, S.Weight + Weight);   // la meme moisson : un seul souvenir, plus fort
+				S.Day = Today;
+				return;
+			}
+		}
+	}
+	FSimService New;
+	New.Owner = Owner;
+	New.Helper = Helper;
+	New.Day = Today;
+	New.Kind = (uint8)Kind;
+	New.Weight = (uint8)Weight;
+	New.Fade = (uint8)FMath::Clamp(Rules.FadeYears, 1, 255);
+
+	// Les places sont communes aux souvenirs : le plus faible des deux sort.
+	int32 WeakService = INDEX_NONE, ServiceI = 0;
+	int32 Count = CountServices(World, Owner, WeakService, ServiceI);
+	int32 WeakMemory = INDEX_NONE, MemoryI = 0;
+	if (const TArray<int32>* Memories = World.MemoriesByOwner.Find(Owner.Value))
+	{
+		for (const int32 P : *Memories)
+		{
+			if (World.Memories[P].bForgotten) { continue; }
+			++Count;
+			const int32 I = World.Memories[P].ImportanceAt(World.Now);
+			if (WeakMemory == INDEX_NONE || I < MemoryI) { WeakMemory = P; MemoryI = I; }
+		}
+	}
+	if (Count >= Rules.MemoryCapacity)
+	{
+		const bool bService = WeakService != INDEX_NONE && (WeakMemory == INDEX_NONE || ServiceI <= MemoryI);
+		if (ServiceImportance(New, World.Now) < (bService ? ServiceI : MemoryI)) { return; }
+		if (bService) { ForgetService(World, WeakService); }
+		else if (WeakMemory != INDEX_NONE) { World.Memories[WeakMemory].bForgotten = true; }
+	}
+	const int32 Position = World.Services.Add(New);
+	World.ServicesByOwner.FindOrAdd(Owner.Value).Add(Position);
+	++World.CoupleStats.Services;
+}
+
+void RebuildServiceIndex(FSimWorld& World)
+{
+	World.ServicesByOwner.Reset();
+	for (int32 P = 0; P < World.Services.Num(); ++P)
+	{
+		if (World.Services[P].Weight > 0) { World.ServicesByOwner.FindOrAdd(World.Services[P].Owner.Value).Add(P); }
+	}
+}
+
+void CompactServices(FSimWorld& World)
+{
+	const FSimTime Now = World.Now;
+	World.Services.RemoveAll([&World, Now](const FSimService& S)     // stable
+		{
+			const FNpcRecord* Owner = World.FindNpc(S.Owner);
+			return ServLeftPerMille(S, Now) == 0 || !Owner || !Owner->State.bAlive;
+		});
+	RebuildServiceIndex(World);
+}
+
+void ServiceFieldHelp(FSimWorld& World, FLocationId FieldHome, FNpcId Helper, int32 Minutes)
+{
+	if (!ServicesOn(World) || Minutes <= 0) { return; }
+	const FSimLocation* Home = FindLocation(World, FieldHome);
+	const FNpcId Head = HouseholdHead(World, FieldHome);
+	if (!Home || !Head.IsValid()) { return; }
+	const bool bDanger = World.Eco.IsReady() && CountHomeFood(World, *Home).DaysLeft < World.Service.DangerFoodDays;
+	AddService(World, Head, Helper, EServiceKind::Harvest, FMath::Max(1, Minutes * World.Service.WeightPerHour / 60) + (bDanger ? World.Service.DangerWeight : 0));
+}
+
+void ServicesVillageDay(FSimWorld& World)
+{
+	World.HelpRequests.Reset();
+	if (!ServicesOn(World) || !World.Eco.IsReady()) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Services);
+	const FServiceRules& S = World.Service;
+	FServHeads Heads(World);
+	const int64 GrainPrice = HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]);
+	for (const FSimLocation& L : World.Locations)
+	{
+		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
+		const int32 Want = S.GiftKgPerMouth * L.Mouths;
+		if (L.Money >= Want * GrainPrice) { continue; }          // il peut acheter : il n'est pas dans le besoin
+		const FHomeFood Food = CountHomeFood(World, L);
+		if (Food.DaysLeft >= S.FoodRequestDays) { continue; }
+		FSimHelpRequest R;
+		R.Kind = EServiceKind::Food;
+		R.Asker = Heads.Of(L.Id);
+		R.Place = L.Id;
+		R.Urgency = 1000 * (S.FoodRequestDays - Food.DaysLeft) / FMath::Max(1, S.FoodRequestDays);
+		if (R.Asker.IsValid()) { World.HelpRequests.Add(R); }
+	}
+	// Les moissons en retard : le choix d'aider reste celui de FindFarmTask et de BondHelpPerMille ; la liste sert a les voir.
+	const int32 Day = SimCalendar::ToDate(World.Now).DayOfYear;
+	for (const FSimParcel& P : World.Parcels)
+	{
+		const FSimLocation* L = FindLocation(World, P.Home);
+		if (!L || L->Mouths == 0 || FarmSoleFor(World, P, EFarmStep::Harvest, Day) == INDEX_NONE) { continue; }
+		FSimHelpRequest R;
+		R.Kind = EServiceKind::Harvest;
+		R.Asker = Heads.Of(P.Home);
+		R.Place = P.Place;
+		R.Urgency = 500;
+		if (R.Asker.IsValid()) { World.HelpRequests.Add(R); }
+	}
+	World.HelpRequests.Sort([](const FSimHelpRequest& A, const FSimHelpRequest& B)
+		{
+			return A.Kind != B.Kind ? A.Kind < B.Kind : A.Asker.Value != B.Asker.Value ? A.Asker.Value < B.Asker.Value : A.Place.Value < B.Place.Value;
+		});
+	const TArray<FSimHelpRequest> Requests = World.HelpRequests;   // copie : donner change le monde
+	for (const FSimHelpRequest& R : Requests) { if (R.Kind == EServiceKind::Food) { ServAskFood(World, R, Heads); } }
+}
+
+const TCHAR* ServiceKindName(EServiceKind Kind)
+{
+	static const TCHAR* Names[] = { TEXT("moisson"), TEXT("nourriture"), TEXT("soin"), TEXT("hebergement"), TEXT("mediation"),
+		TEXT("garde d'enfant"), TEXT("defense"), TEXT("recherche") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EServiceKind::Count, "un nom par service");
+	return (int32)Kind < (int32)EServiceKind::Count ? Names[(int32)Kind] : TEXT("?");
+}
+
+FArchive& operator<<(FArchive& Ar, FSimService& S)
+{
+	Ar << S.Owner; Ar << S.Helper; Ar << S.Day; Ar << S.Kind; Ar << S.Weight; Ar << S.Fade;
+	return Ar;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp` (modifié)

Les nouvelles raisons d'opinion. `Now` devient un paramètre, car un service s'efface avec le temps.

```diff
--- avant
+++ apres
@@ -4,4 +4,5 @@
 #include "Npc/NpcRecord.h"
 #include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
 
 DEFINE_LOG_CATEGORY_STATIC(LogSimSocial, Log, All);
@@ -72,4 +73,9 @@
 		case EOpinionReason::Hosting:       return TEXT("Hosting");
 		case EOpinionReason::SharedTime:    return TEXT("SharedTime");
+		case EOpinionReason::Helped:        return TEXT("Helped");
+		case EOpinionReason::RefusedHelp:   return TEXT("RefusedHelp");
+		case EOpinionReason::Defiance:      return TEXT("Defiance");
+		case EOpinionReason::Separation:    return TEXT("Separation");
+		case EOpinionReason::FamilyAlliance: return TEXT("FamilyAlliance");
 		case EOpinionReason::Count:         break;
 		}
@@ -88,5 +94,5 @@
 	// Les raisons CALCULEES de l'opinion de A sur B, dans un ordre FIXE.
 	template <typename TAlloc>
-	void ComputeOpinionLines(const FSimWorld& World, FNpcId A, FNpcId B, TArray<FOpinionLine, TAlloc>& Out)
+	void ComputeOpinionLines(const FSimWorld& World, FNpcId A, FNpcId B, FSimTime Now, TArray<FOpinionLine, TAlloc>& Out)
 	{
 		const FNpcRecord* RecordA = World.FindNpc(A);
@@ -130,4 +136,7 @@
 		}
 
+		// ---------- Services recus (phase 8) ----------
+		if (const int32 Helped = HelpedValue(World, A, B, Now)) { AddComputedLine(Out, EOpinionReason::Helped, Helped); }
+
 		// ---------- Compatibilite ----------
 		// Le caractere de NAISSANCE (phase 7, choix ecrit) : l'opinion est recalculee a la lecture, et un ecart de quelques points
@@ -191,4 +200,5 @@
 	}
 
+	checkf(!IsComputedReason(Reason), TEXT("AddOpinion : la raison %d se calcule, elle ne se stocke pas"), (int32)Reason);
 	FOpinionModifier Opinion;
 	Opinion.Holder = Holder;
@@ -205,5 +215,5 @@
 {
 	TArray<FOpinionLine> Lines;
-	ComputeOpinionLines(World, Holder, Target, Lines);
+	ComputeOpinionLines(World, Holder, Target, Now, Lines);
 
 	const TArray<int32>* Positions = World.OpinionsByPair.Find(MakeOpinionPairKey(Holder, Target));
@@ -243,5 +253,5 @@
 	// Les memes lignes qu'ExplainOpinion, sans allocation (appele des millions de fois) ; Skip = Count : toutes.
 	TArray<FOpinionLine, TInlineAllocator<16>> Lines;
-	ComputeOpinionLines(World, Holder, Target, Lines);
+	ComputeOpinionLines(World, Holder, Target, Now, Lines);
 	int32 Total = 0;
 	for (const FOpinionLine& Line : Lines) { Total += Line.Reason != Skip ? Line.Value : 0; }
@@ -320,5 +330,6 @@
 		return;
 	}
-	const int32 Capacity = World.Social.MemoryCapacity;
+	// Phase 8 : trente places, communes aux souvenirs et aux services. L'histoire, elle, garde ses seize souvenirs.
+	const int32 Capacity = ServicesOn(World) ? World.Service.MemoryCapacity : World.Social.MemoryCapacity;
 	if (Capacity <= 0)
 	{
@@ -367,5 +378,14 @@
 	}
 
+	int32 WeakService = INDEX_NONE, ServiceI = 0;
+	if (ServicesOn(World)) { LivingCount += CountServices(World, Owner, WeakService, ServiceI); }
+
 	// 4) Decider.
+	if (LivingCount >= Capacity && WeakService != INDEX_NONE && (WeakestPosition == INDEX_NONE || ServiceI <= WeakestImportance))
+	{
+		if (Memory.BaseImportance < ServiceI) { return; }
+		ForgetService(World, WeakService);                       // un service banal s'oublie avant un deuil
+		--LivingCount;
+	}
 	if (LivingCount >= Capacity && WeakestPosition != INDEX_NONE)
 	{
@@ -468,4 +488,5 @@
 
 	RebuildSocialIndex(World);                                  // les positions ont change : index a refaire
+	CompactServices(World);                                     // phase 8 : services oublies ou de proprietaire mort
 	RebuildBondLinks(World);                                    // phase 8 : les liens pointent aussi dans Opinions
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

La visite à la personne fréquentée passe avant celle à la famille, avec son bonus.

```diff
--- avant
+++ apres
@@ -269,5 +269,6 @@
 
 	// --- Rendre visite a la famille : le temps libre d'un sociable. Seulement si le projet est actif ---
-	if (const FSimProject* Visit = Mind ? FindProject(*Mind, EProjectType::VisitFamily) : nullptr)
+	const FSimProject* Court = Mind ? FindProject(*Mind, EProjectType::Courtship) : nullptr;   // phase 8 : la personne qu'il frequente passe d'abord
+	if (const FSimProject* Visit = Court ? Court : Mind ? FindProject(*Mind, EProjectType::VisitFamily) : nullptr)
 	{
 		const int32 C[] = {
@@ -287,4 +288,5 @@
 		O.AddTerm(EScoreTerm::Fatigue, C[2]);
 		UtilApply(O, EScoreTerm::Sociability, PersonalityWeight(P[(int32)EPersonalityAxis::Sociability]));
+		if (Court) { UtilApply(O, EScoreTerm::Bond, One + World.Couple.VisitBonus); }
 	}
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

Version 11. `MarriageAttempt` cherche quelqu'un au lieu de marier, mais seulement au présent : l'histoire marie comme avant.

```diff
--- avant
+++ apres
@@ -4,4 +4,5 @@
 #include "Sim/SimEmotion.h"
 #include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
 #include "Random/SimSeed.h"
 #include "Sim/SimArchive.h"
@@ -34,4 +35,5 @@
 		SimWorldEmotion = 9,                                  // + emotions, marques de vie, phobies, ruptures, cimetiere
 		SimWorldBond = 10,                                    // + rencontres du jour (plafond par personne, paires deja vues)
+		SimWorldCouple = 11,                                  // + services, frequentations, dots, couples en difficulte, choix
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -119,5 +121,7 @@
 			return;                                                // trop age pour chercher : rien a programmer
 		}
-		ScheduleEvent(W, When, ESimEventType::MarriageAttempt, R.Identity.Id);
+		// Phase 8 : la frequentation retarde les noces, la recherche commence donc plus tot (jamais avant 18 ans).
+		const FSimTime Start = CoupleOn(W) ? FMath::Max3(W.Now, Adult, When - SimDays(W.Couple.LeadDays)) : When;
+		ScheduleEvent(W, Start, ESimEventType::MarriageAttempt, R.Identity.Id);
 	}
 
@@ -197,8 +201,10 @@
 			}
 		}
+		CoupleOnDeath(W, DeadId, SpouseId);                       // phase 8 : fin d'une frequentation, veuvage
 	}
 
 	void ExecuteMarriageAttempt(FSimWorld& W, const FSimEvent& E, FSimRandom& Rng)
 	{
+		if (CoupleOn(W)) { CoupleSeek(W, E.Primary, Rng); return; }   // phase 8, au present : il cherche quelqu'un a frequenter
 		FNpcRecord* Seeker = W.FindNpc(E.Primary);
 		if (!Seeker || !Seeker->State.bAlive || Seeker->Identity.Kind != ENpcKind::Npc || HasLivingSpouse(W, *Seeker))
@@ -234,27 +240,6 @@
 		}
 
-		FNpcRecord& Partner = W.Population[Candidates[(int32)Rng.RangeInt(0, Candidates.Num() - 1)]];
-		Seeker->State.Spouse = Partner.Identity.Id;               // dans les deux sens
-		Partner.State.Spouse = Seeker->Identity.Id;
-		const FNpcId SeekerId = Seeker->Identity.Id;
-		const FNpcId PartnerId = Partner.Identity.Id;
-		const int32 MarriageEntry = AddChronicle(W, EChronicleType::Marriage, SeekerId, PartnerId);
-
-		// Aucun Add dans Population jusqu'a la fin : Husband et Wife restent valides.
-		FNpcRecord& Husband = (Seeker->Identity.Sex == ENpcSex::Male) ? *Seeker : Partner;
-		FNpcRecord& Wife = (Seeker->Identity.Sex == ENpcSex::Male) ? Partner : *Seeker;
-
-		SettleCouple(W, Husband, Wife);
-
-		ScheduleCoupleBirths(W, Husband, Wife, W.Now + SimDays(W.Rules.FirstBirthDelayDays), 0, Rng);
-		// La recherche deja programmee du partenaire s'annulera seule : il est marie.
-
-		// Opinions et souvenirs : sans hasard, donc sans effet sur le flux Rng ci-dessus.
-		const FSocialRules& S = W.Social;
-		AddOpinion(W, SeekerId, PartnerId, EOpinionReason::Married, S.MarriedValue, SimYears(S.MarriedDurationYears));
-		AddOpinion(W, PartnerId, SeekerId, EOpinionReason::Married, S.MarriedValue, SimYears(S.MarriedDurationYears));
-		AddMemory(W, SeekerId, MarriageEntry, EMemoryRelation::Self, S.MarriageImportance, SimYears(S.MarriageFadeYears));
-		AddMemory(W, PartnerId, MarriageEntry, EMemoryRelation::Self, S.MarriageImportance, SimYears(S.MarriageFadeYears));
-		EmotionOnMarriage(W, SeekerId, PartnerId);
+		const FNpcId PartnerId = W.Population[Candidates[(int32)Rng.RangeInt(0, Candidates.Num() - 1)]].Identity.Id;
+		MarryCouple(W, E.Primary, PartnerId, Rng);
 	}
 
@@ -267,4 +252,5 @@
 			return;                                                // un parent est mort : la naissance n'a pas lieu
 		}
+		if (!CoupleMayHaveChild(W, *Mother, *Father)) { return; }  // phase 8 : ils vivent separes, ou leur mariage est annule
 
 		// Allocation de l'Id : foyers "virtuels" au-dela des foyers generes, 32 membres chacun.
@@ -296,4 +282,5 @@
 		Father = nullptr;
 		W.IndexById.Add(Id.Value, Index);
+		CoupleNoteBorn(W, Index);                                  // phase 8 : index des ages
 		W.ChildrenByParent.FindOrAdd(MotherId.Value).Add(Id.Value);   // meme ordre que RebuildSocialIndex
 		W.ChildrenByParent.FindOrAdd(FatherId.Value).Add(Id.Value);
@@ -390,4 +377,6 @@
 	World.Emotion = Config.Emotion;
 	World.Bond = Config.Bond;
+	World.Service = Config.Service;
+	World.Couple = Config.Couple;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
@@ -421,4 +410,5 @@
 	RebuildEmotionDerived(World);                                  // valeurs de naissance de tout le village
 	RebuildBondDerived(World);                                     // phase 8 : voisins (aucun lien encore : l'histoire n'en cree pas)
+	RebuildCoupleDerived(World);                                   // phase 8 : index des ages
 
 	// Nombre d'enfants par mere, en UN seul parcours. Le TMap ne sert qu'a des recherches,
@@ -457,4 +447,31 @@
 	// initiaux ne changent pas.
 	ScheduleEvent(World, SimNextNewYear(World.Now), ESimEventType::Housekeeping, FNpcId());
+}
+
+void MarryCouple(FSimWorld& W, FNpcId SeekerId, FNpcId PartnerId, FSimRandom& Rng)
+{
+	FNpcRecord* Seeker = W.FindNpc(SeekerId);
+	FNpcRecord* Partner = W.FindNpc(PartnerId);
+	if (!Seeker || !Partner || Seeker == Partner) { return; }
+	check(AgeYearsAt(*Seeker, W.Now) >= 18 && AgeYearsAt(*Partner, W.Now) >= 18);   // regle absolue : des adultes
+	Seeker->State.Spouse = PartnerId;                              // dans les deux sens
+	Partner->State.Spouse = SeekerId;
+	const int32 MarriageEntry = AddChronicle(W, EChronicleType::Marriage, SeekerId, PartnerId);
+
+	// Aucun Add dans Population jusqu'a la fin : Husband et Wife restent valides.
+	const bool bSameSex = Seeker->Identity.Sex == Partner->Identity.Sex;
+	FNpcRecord& Husband = (bSameSex || Seeker->Identity.Sex == ENpcSex::Male) ? *Seeker : *Partner;
+	FNpcRecord& Wife = (&Husband == Seeker) ? *Partner : *Seeker;
+	SettleCouple(W, Husband, Wife);
+	if (!bSameSex) { ScheduleCoupleBirths(W, Husband, Wife, W.Now + SimDays(W.Rules.FirstBirthDelayDays), 0, Rng); }
+	// La recherche deja programmee du partenaire s'annulera seule : il est marie.
+
+	// Opinions et souvenirs : sans hasard, donc sans effet sur le flux Rng ci-dessus.
+	const FSocialRules& S = W.Social;
+	AddOpinion(W, SeekerId, PartnerId, EOpinionReason::Married, S.MarriedValue, SimYears(S.MarriedDurationYears));
+	AddOpinion(W, PartnerId, SeekerId, EOpinionReason::Married, S.MarriedValue, SimYears(S.MarriedDurationYears));
+	AddMemory(W, SeekerId, MarriageEntry, EMemoryRelation::Self, S.MarriageImportance, SimYears(S.MarriageFadeYears));
+	AddMemory(W, PartnerId, MarriageEntry, EMemoryRelation::Self, S.MarriageImportance, SimYears(S.MarriageFadeYears));
+	EmotionOnMarriage(W, SeekerId, PartnerId);
 }
 
@@ -696,4 +713,22 @@
 		World.EncountersToday.Empty();
 		World.PairsMetToday.Empty();
+	}
+
+	// --- Version 11 : services et couples. Plus ancien : aucun service en memoire, personne ne se frequente encore. ---
+	if (Version >= SimWorldCouple)
+	{
+		Ar << World.Services;
+		Ar << World.Courtships;
+		Ar << World.Advances;
+		Ar << World.Strains;
+		Ar << World.CoupleChoices;
+	}
+	else if (Ar.IsLoading())
+	{
+		World.Services.Empty();
+		World.Courtships.Empty();
+		World.Advances.Empty();
+		World.Strains.Empty();
+		World.CoupleChoices.Empty();
 	}
 
@@ -750,5 +785,6 @@
 		RebuildSocialIndex(World);
 		RebuildEmotionDerived(World);                              // index des dossiers, valeurs de naissance, cellule du cimetiere
-		RebuildBondDerived(World);                                 // phase 8 : liens, occupants des lieux, voisins
+		RebuildBondDerived(World);                                 // phase 8 : liens, occupants des lieux, voisins, trajets
+		RebuildCoupleDerived(World);                               // phase 8 : services par proprietaire, index des ages
 		if (Version < SimWorldSocial)
 		{
@@ -800,4 +836,7 @@
 			Text += FString::Printf(TEXT("An %lld, jour %lld : le foyer de %u a fini de preparer sa terre\n"), Year, Day, E.A.Value);
 			break;
+		case EChronicleType::Annulment:
+			Text += FString::Printf(TEXT("An %lld, jour %lld : le mariage de %u et %u est annule\n"), Year, Day, E.A.Value, E.B.Value);
+			break;
 		default:
 			break;
```

### `Source/VoxelAISimulationModule/Private/Test/SimBeliefTest.cpp` (modifié)

**Test existant modifié.** La scène d'inondation jugeait un seul village, où « tout le monde part » arrive par hasard. Elle est jugée sur six graines fixées d'avance.

```diff
--- avant
+++ apres
@@ -236,7 +236,26 @@
 	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
 
+namespace
+{
+	// La scene pour une graine. bTwins : les quatre villages jumeaux et le recit ; sinon le seul village inonde qui apprend.
+	bool BeliefTestFloodScene(FAutomationTestBase& Test, uint64 Seed, bool bTwins, int32& OutMoved, int32& OutStayed);
+}
+
 bool FSimBeliefFloodSceneTest::RunTest(const FString& Parameters)
 {
-	constexpr uint64 Seed = 30;
+	// Partir ou rester est un choix de chaque foyer. Dans UN village de trente foyers, il arrive que tous partent (phase 7 : trois
+	// graines sur six ; phase 8 : quatre sur six). La question se pose donc sur six villages, choisis d'avance : 30 a 35.
+	int32 Moved = 0, Stayed = 0;
+	for (uint64 Seed = 30; Seed <= 35; ++Seed) { if (!BeliefTestFloodScene(*this, Seed, Seed == 30, Moved, Stayed)) { return false; } }
+	AddInfo(FString::Printf(TEXT("Six villages : %d foyers noyes sont partis, %d sont restes"), Moved, Stayed));
+	TestTrue(TEXT("Parmi les noyes, certains partent et d'autres restent"), Moved > 0 && Stayed > 0);
+	return true;
+}
+
+namespace
+{
+bool BeliefTestFloodScene(FAutomationTestBase& Test, uint64 Seed, bool bTwins, int32& OutMoved, int32& OutStayed)
+{
+	const int32 NumScenes = bTwins ? 4 : 1;
 	constexpr int32 Years = 10;
 	const int64 FirstDay = 1000 * (int64)SimCalendar::DaysPerYear;
@@ -268,5 +287,5 @@
 	FBeliefScene Scenes[4];
 	const TCHAR* Names[4] = { TEXT("crue, apprend"), TEXT("sans crue, apprend"), TEXT("crue, n'apprend rien"), TEXT("sans crue, n'apprend rien") };
-	for (int32 k = 0; k < 4; ++k)
+	for (int32 k = 0; k < NumScenes; ++k)
 	{
 		const bool bFlood = k == 0 || k == 2;
@@ -282,12 +301,12 @@
 		Scenes[k].Layouts.Add(BeliefTestLayout(W));
 	}
-	AddInfo(FString::Printf(TEXT("Village au centre (%d, %d) m ; riviere en x = %d m ; limon de %d a %d m ; crue le jour %lld"),
+	Test.AddInfo(FString::Printf(TEXT("Village au centre (%d, %d) m ; riviere en x = %d m ; limon de %d a %d m ; crue le jour %lld"),
 		Center.X, Center.Y, RiverX, PlainCellX * SimLand::CellMeters, Valley.EastSoilFromM, FloodDay));
-	AddInfo(TEXT("Premiers choix :\n") + DescribeLandChoices(Scenes[0].World) + TEXT("\n") + DescribeBeliefs(Scenes[0].World));
-	TestTrue(TEXT("Des champs des deux cotes : plaine et coteau"), [&]()
+	Test.AddInfo(TEXT("Premiers choix :\n") + DescribeLandChoices(Scenes[0].World) + TEXT("\n") + DescribeBeliefs(Scenes[0].World));
+	Test.TestTrue(TEXT("Des champs des deux cotes : plaine et coteau"), [&]()
 	{
 		int32 Plain = 0, Hill = 0;
 		for (const FSimParcel& P : Scenes[0].World.Parcels) { (P.CellX * SimLand::CellMeters < Valley.EastSoilFromM ? Plain : Hill) += 1; }
-		AddInfo(FString::Printf(TEXT("Au depart : %d champs en plaine, %d sur le coteau"), Plain, Hill));
+		Test.AddInfo(FString::Printf(TEXT("Au depart : %d champs en plaine, %d sur le coteau"), Plain, Hill));
 		return Plain > 0 && Hill > 0;
 	}());
@@ -298,10 +317,10 @@
 	for (int32 Step = 0; Step * 7 < Years * SimCalendar::DaysPerYear; ++Step)
 	{
-		for (int32 k = 0; k < 4; ++k)
+		for (int32 k = 0; k < NumScenes; ++k)
 		{
 			FBeliefScene& S = Scenes[k];
 			AdvanceSimTo(S.World, S.World.Now + 7 * SimTime::Day);
 			FString Error;
-			if (!CheckSimInvariants(S.World, Error)) { AddError(FString::Printf(TEXT("%s, %s : %s"), Names[k], *SimCalendar::FormatDate(S.World.Now), *Error)); return false; }
+			if (!CheckSimInvariants(S.World, Error)) { Test.AddError(FString::Printf(TEXT("%s, %s : %s"), Names[k], *SimCalendar::FormatDate(S.World.Now), *Error)); return false; }
 			S.Layouts.Add(BeliefTestLayout(S.World));
 			const FSimDate Date = SimCalendar::ToDate(S.World.Now);
@@ -322,4 +341,5 @@
 		{
 			// Avant la crue, rien ne distingue les jumeaux : la meme sauvegarde, octet pour octet.
+			if (!bTwins) { continue; }
 			bSameBefore &= ComputeSimWorldFingerprint(Scenes[0].World) == ComputeSimWorldFingerprint(Scenes[1].World);
 			bSameBefore &= ComputeSimWorldFingerprint(Scenes[2].World) == ComputeSimWorldFingerprint(Scenes[3].World);
@@ -327,6 +347,6 @@
 		else if (FloodStep == INDEX_NONE) { FloodStep = Step; }
 	}
-	TestTrue(TEXT("Avant la crue, chaque paire de jumeaux est identique"), bSameBefore);
-	if (!TestTrue(TEXT("La crue a eu lieu pendant les dix ans"), FloodStep != INDEX_NONE)) { return false; }
+	Test.TestTrue(TEXT("Avant la crue, chaque paire de jumeaux est identique"), bSameBefore);
+	if (!Test.TestTrue(TEXT("La crue a eu lieu pendant les dix ans"), FloodStep != INDEX_NONE)) { return false; }
 
 	// Les changements de champ AVANT et APRES la crue (le releve FloodStep est le premier apres elle).
@@ -334,5 +354,5 @@
 	TArray<uint32> Movers[4];
 	const int32 HillCellX = Valley.EastSoilFromM / SimLand::CellMeters;
-	for (int32 k = 0; k < 4; ++k)
+	for (int32 k = 0; k < NumScenes; ++k)
 	{
 		const TArray<TArray<FIntVector>>& L = Scenes[k].Layouts;
@@ -342,11 +362,14 @@
 				s > FloodStep ? &Movers[k] : nullptr);
 		}
-		AddInfo(FString::Printf(TEXT("%s : %d changements de champ avant la crue (%d de la plaine au coteau), %d apres (%d de la plaine au coteau, %d foyers) ; %d habitants a la fin"),
+		Test.AddInfo(FString::Printf(TEXT("%s : %d changements de champ avant la crue (%d de la plaine au coteau), %d apres (%d de la plaine au coteau, %d foyers) ; %d habitants a la fin"),
 			Names[k], MovesBefore[k], LeftBefore[k], MovesAfter[k], LeftAfter[k], Movers[k].Num(), Scenes[k].World.MouthsTotal));
 	}
 	const FSimWorld& A = Scenes[0].World;
-	TestTrue(TEXT("Apres la crue, le village qui apprend change plus de champs que son jumeau sans crue"), MovesAfter[0] > MovesAfter[1]);
-	TestTrue(TEXT("Apres la crue, le village qui apprend quitte la plaine plus que son jumeau sans crue"), LeftAfter[0] > LeftAfter[1]);
-	TestTrue(TEXT("Sans croyances, la crue seule ne fait pas quitter la plaine"), LeftAfter[2] <= LeftAfter[3]);
+	if (bTwins)
+	{
+	Test.TestTrue(TEXT("Apres la crue, le village qui apprend change plus de champs que son jumeau sans crue"), MovesAfter[0] > MovesAfter[1]);
+	Test.TestTrue(TEXT("Apres la crue, le village qui apprend quitte la plaine plus que son jumeau sans crue"), LeftAfter[0] > LeftAfter[1]);
+	Test.TestTrue(TEXT("Sans croyances, la crue seule ne fait pas quitter la plaine"), LeftAfter[2] <= LeftAfter[3]);
+	}
 
 	// Tous ne reagissent pas pareil : parmi ceux qui ont vu l'eau dans leur champ, certains partent, d'autres restent.
@@ -361,4 +384,7 @@
 		if (!bMoved && !Example[1]) { Example[1] = B.Home.Value; }
 	}
+	OutMoved += FloodedMoved;
+	OutStayed += FloodedStayed;
+	if (!bTwins) { return true; }
 	for (const uint32 Home : Movers[0])
 	{
@@ -374,12 +400,11 @@
 		if (!Example[2] && BeliefOf(A, Id).FloodLived == 0 && Home != Example[0] && Home != Example[1]) { Example[2] = Home; }
 	}
-	AddInfo(FString::Printf(TEXT("Noyes par la crue : %d sont partis, %d sont restes ; %d departs sur %d ont leurs raisons gardees"),
+	Test.AddInfo(FString::Printf(TEXT("Noyes par la crue : %d sont partis, %d sont restes ; %d departs sur %d ont leurs raisons gardees"),
 		FloodedMoved, FloodedStayed, Readable, Movers[0].Num()));
-	TestTrue(TEXT("Parmi les noyes, certains partent et d'autres restent"), FloodedMoved > 0 && FloodedStayed > 0);
-	TestEqual(TEXT("Chaque depart a ses raisons"), Readable, Movers[0].Num());
+	Test.TestEqual(TEXT("Chaque depart a ses raisons"), Readable, Movers[0].Num());
 
 	// La chronique des dix ans et la vie de trois foyers : un noye parti, un noye reste, un foyer que l'eau n'a pas touche.
 	FString Report = FString::Printf(TEXT("PREMIERE SCENE : 30 foyers, une plaine inondable, un coteau, dix ans (graine %llu, crue de %d dm le jour %lld)\n\n"), Seed, FloodDm, FloodDay);
-	for (int32 k = 0; k < 4; ++k)
+	for (int32 k = 0; k < NumScenes; ++k)
 	{
 		Report += FString::Printf(TEXT("%s : %d changements de champ avant la crue (%d de la plaine au coteau), %d apres (%d de la plaine au coteau)\n"),
@@ -406,7 +431,8 @@
 	const FString Path = FPaths::ProjectSavedDir() / TEXT("SimScenes") / TEXT("crue_10ans.txt");
 	FFileHelper::SaveStringToFile(Report, *Path, FFileHelper::EEncodingOptions::ForceUTF8);
-	AddInfo(FString::Printf(TEXT("Chronique et vies ecrites dans %s"), *Path));
+	Test.AddInfo(FString::Printf(TEXT("Chronique et vies ecrites dans %s"), *Path));
 	return true;
 }
+}
 
 #endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimBondTest.cpp` (modifié)

Les croisements ont leur propre plafond : le test vérifie les deux.

```diff
--- avant
+++ apres
@@ -164,5 +164,5 @@
 	TestTrue(TEXT("des voisins salues"), World.NeighbourGreetings > 1000);
 	int32 OverDay = 0;
-	for (const FSimEncounterCount& C : World.EncountersToday) { OverDay += C.Count > World.Bond.MaxEncountersPerDay ? 1 : 0; }
+	for (const FSimEncounterCount& C : World.EncountersToday) { OverDay += C.All() > World.Bond.MaxEncountersPerDay || C.Crossings() > World.Bond.MaxCrossingsPerDay ? 1 : 0; }
 	TestEqual(TEXT("plafond par jour"), OverDay, 0);
 
```

### `Source/VoxelAISimulationModule/Private/Test/SimCoupleTest.cpp` (nouveau fichier)

Les tests de la partie.

```diff
--- avant
+++ apres
@@ -0,0 +1,286 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryWriter.h"
+#include "Serialization/MemoryReader.h"
+#include "Catalog/SimCatalog.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimDailyLife.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// =====================================================================
+//  Tests de la phase 8A (suite) : services, croisements, familles, couples.
+// =====================================================================
+namespace
+{
+	// Noms prefixes "CoupleTest" : uniques dans le build unity.
+	void CoupleTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bCouple = true)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 9;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 40 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Couple.bEnabled = bCouple;
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	// Un couple marie qui vit ensemble.
+	bool CoupleTestFindMarried(const FSimWorld& World, FNpcId& A, FNpcId& B)
+	{
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FNpcRecord* S = IsSimulatedNpc(R) && R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
+			if (S && IsSimulatedNpc(*S) && S->State.Spouse == R.Identity.Id && S->State.Home == R.State.Home) { A = R.Identity.Id; B = S->Identity.Id; return true; }
+		}
+		return false;
+	}
+
+	// Un parent vivant et son enfant adulte.
+	bool CoupleTestFindParent(const FSimWorld& World, FNpcId& Parent, FNpcId& Child)
+	{
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FNpcRecord* P = IsSimulatedNpc(R) ? World.FindNpc(R.Identity.Mother) : nullptr;
+			if (P && IsSimulatedNpc(*P)) { Parent = P->Identity.Id; Child = R.Identity.Id; return true; }
+		}
+		return false;
+	}
+}
+
+// ---------------- L'accord des familles : la table du document ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleVetoTest, "VoxelSim.Couple.FamilyVeto",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCoupleVetoTest::RunTest(const FString& Parameters)
+{
+	TestEqual(TEXT("riche, pretendant sans rien, inconnu"), FamilyAccord(0, 0, 2000, 0, 1000), -400);
+	TestEqual(TEXT("meme cas, tres aime"), FamilyAccord(80, 0, 2000, 0, 1000), 0);
+	TestEqual(TEXT("moyenne, sans rien, opinions 20 et 10"), FamilyAccord(20, 10, 1000, 0, 1000), 30);
+	TestEqual(TEXT("pauvre, pretendant deteste"), FamilyAccord(-41, 0, 0, 0, 1000), -5);
+	TestEqual(TEXT("mediane nulle : pas de division par zero"), FamilyAccord(0, 0, 0, 0, 0), 200);
+	TestEqual(TEXT("fortunes immenses : pas de debordement"), FamilyAccord(0, 0, 1000000000000LL, 0, 1), -400);
+	return true;
+}
+
+// ---------------- L'attirance : environ 5 %, jamais plus de 10 %, et rien d'autre que la graine ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleAttractionTest, "VoxelSim.Couple.AttractionShare",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCoupleAttractionTest::RunTest(const FString& Parameters)
+{
+	FCoupleRules Rules;
+	int32 Sum = 0, Allowed = 0;
+	bool bRange = true;
+	for (uint64 Seed = 1; Seed <= 200; ++Seed)
+	{
+		const int32 Rate = SameSexRatePerMille(Rules, Seed);
+		bRange &= Rate >= 30 && Rate <= 70;
+		Sum += Rate;
+		Allowed += SameSexMarriageAllowed(Rules, Seed) ? 1 : 0;
+		// La loi locale n'entre pas dans le calcul : la changer ne change pas le taux.
+		FCoupleRules Other = Rules;
+		Other.SameSexMarriagePerMille = 1000 - Rules.SameSexMarriagePerMille;
+		bRange &= SameSexRatePerMille(Other, Seed) == Rate;
+	}
+	TestTrue(TEXT("entre 3 % et 7 % dans chaque region"), bRange);
+	TestTrue(*FString::Printf(TEXT("moyenne pres de 5 %% (%d pour mille)"), Sum / 200), Sum / 200 >= 45 && Sum / 200 <= 55);
+	TestTrue(*FString::Printf(TEXT("des regions des deux sortes (%d sur 200)"), Allowed), Allowed > 60 && Allowed < 140);
+	// 100 000 graines sur 50 regions : la part reelle, region par region.
+	int32 Total = 0, WorstRegion = 0;
+	FNpcRecord R;
+	for (uint64 Region = 1; Region <= 50; ++Region)
+	{
+		int32 Drawn = 0;
+		for (int32 i = 0; i < 2000; ++i)
+		{
+			R.Identity.Seed = SimSeed::Combine(SimSeed::Combine(77, Region), (uint64)i);
+			Drawn += IsDrawnToSameSex(Rules, Region, R) ? 1 : 0;
+		}
+		Total += Drawn;
+		WorstRegion = FMath::Max(WorstRegion, Drawn);
+	}
+	TestTrue(*FString::Printf(TEXT("environ 5 %% (%d sur 100 000)"), Total), Total > 4300 && Total < 5700);
+	TestTrue(*FString::Printf(TEXT("aucune region au-dessus de 10 %% (pire : %d sur 2 000)"), WorstRegion), WorstRegion <= 200);
+	return true;
+}
+
+// ---------------- Services : la somme, l'oubli, et un service banal ne chasse jamais un deuil ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleServiceTest, "VoxelSim.Couple.Services",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCoupleServiceTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	CoupleTestMakeWorld(World, 41, 40);
+	FNpcId Parent, Child;
+	if (!TestTrue(TEXT("un parent et son enfant"), CoupleTestFindParent(World, Parent, Child))) { return false; }
+	TArray<FNpcId> Helpers;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.Identity.Id != Parent && R.Identity.Id != Child) { Helpers.Add(R.Identity.Id); } }
+	if (!TestTrue(TEXT("assez de monde"), Helpers.Num() > 80)) { return false; }
+
+	const FNpcId Friend = Helpers[0];
+	const int32 Before = GetOpinion(World, Child, Friend, World.Now);
+	AddService(World, Child, Friend, EServiceKind::Harvest, 40);
+	TestEqual(TEXT("poids 40 : +12"), HelpedValue(World, Child, Friend, World.Now), 12);
+	AddService(World, Child, Friend, EServiceKind::Harvest, 40);
+	TestEqual(TEXT("la meme moisson : une seule ligne"), World.Services.Num(), 1);
+	TestEqual(TEXT("poids 80 : +24"), HelpedValue(World, Child, Friend, World.Now), 24);
+	TestEqual(TEXT("l'opinion suit"), GetOpinion(World, Child, Friend, World.Now), FMath::Min(100, Before + 24));
+	TestEqual(TEXT("a sens unique"), HelpedValue(World, Friend, Child, World.Now), 0);
+	AddService(World, Child, Friend, EServiceKind::Food, 90);
+	TestEqual(TEXT("30 au plus"), HelpedValue(World, Child, Friend, World.Now), 30);
+	TestEqual(TEXT("cinq ans plus tard : oublie"), HelpedValue(World, Child, Friend, World.Now + 6 * SimTime::Year), 0);
+
+	// Le deuil d'un parent, puis vingt ans de petits services : le deuil reste.
+	KillNpc(World, Parent);
+	int32 Mourning = INDEX_NONE;
+	for (int32 i = 0; i < World.Memories.Num(); ++i) { if (World.Memories[i].Owner == Child && World.Memories[i].Relation == EMemoryRelation::Parent) { Mourning = i; } }
+	if (!TestTrue(TEXT("il s'en souvient"), Mourning != INDEX_NONE)) { return false; }
+	const FSimTime T0 = World.Now;
+	int32 Max = 0;
+	for (int32 k = 0; k < 400; ++k)
+	{
+		World.Now = T0 + (FSimTime)k * 18 * SimTime::Day;             // vingt ans
+		AddService(World, Child, Helpers[1 + k % (Helpers.Num() - 1)], EServiceKind::Harvest, 10 + k % 11);
+		int32 W = INDEX_NONE, I = 0, Kept = CountServices(World, Child, W, I);
+		for (const FMemoryEntry& M : World.Memories) { Kept += M.Owner == Child && !M.bForgotten ? 1 : 0; }
+		Max = FMath::Max(Max, Kept);
+	}
+	TestTrue(*FString::Printf(TEXT("30 places en tout (%d)"), Max), Max <= 30);
+	TestFalse(TEXT("un service banal n'a pas chasse le deuil"), World.Memories[Mourning].bForgotten);
+	World.Now = T0;
+	return true;
+}
+
+// ---------------- Annulation : plus aucun lien, ni veuvage, ni naissance ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleAnnulmentTest, "VoxelSim.Couple.Annulment",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCoupleAnnulmentTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	CoupleTestMakeWorld(World, 42, 30);
+	FNpcId A, B;
+	if (!TestTrue(TEXT("un couple"), CoupleTestFindMarried(World, A, B))) { return false; }
+	TestTrue(TEXT("maries : ils peuvent avoir un enfant"), CoupleMayHaveChild(World, *World.FindNpc(A), *World.FindNpc(B)));
+	const int32 Lines = World.Chronicle.Num();
+	TestTrue(TEXT("annule"), AnnulMarriage(World, A, B));
+	TestFalse(TEXT("pas deux fois"), AnnulMarriage(World, A, B));
+	TestTrue(TEXT("plus de conjoint, des deux cotes"), !World.FindNpc(A)->State.Spouse.IsValid() && !World.FindNpc(B)->State.Spouse.IsValid());
+	TestTrue(TEXT("dans la chronique"), World.Chronicle.Num() == Lines + 1 && World.Chronicle.Last().Type == EChronicleType::Annulment);
+	bool bFormer = false;
+	for (const FOpinionLine& L : ExplainOpinion(World, A, B, World.Now)) { bFormer |= L.Reason == EOpinionReason::FormerSpouse || L.Reason == EOpinionReason::Spouse; }
+	TestFalse(TEXT("ni conjoint ni veuf"), bFormer);
+	TestFalse(TEXT("encore maries avec personne : aucun n'est tenu"), FindCourtship(World, A) || FindCourtship(World, B));
+	const FNpcRecord& RA = *World.FindNpc(A);
+	const FNpcRecord& RB = *World.FindNpc(B);
+	if (AreAttracted(World, RA, RB) && RA.GetAgeYears(World.Now) <= 50 && RB.GetAgeYears(World.Now) <= 50)
+	{
+		TestTrue(TEXT("libres : ils peuvent de nouveau etre courtises"), CanCourt(World, RA, RB));
+	}
+	TestFalse(TEXT("plus de naissance"), CoupleMayHaveChild(World, *World.FindNpc(A), *World.FindNpc(B)));
+	FString Error;
+	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+	TestTrue(*FString::Printf(TEXT("invariants : %s"), *Error), CheckSimInvariants(World, Error));
+	return true;
+}
+
+// ---------------- L'amitie demande deux causes : le temps partage seul s'arrete a +30 ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleTwoCausesTest, "VoxelSim.Couple.FriendshipNeedsTwoCauses",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCoupleTwoCausesTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	CoupleTestMakeWorld(World, 45, 20);
+	FNpcId A, B;
+	if (!TestTrue(TEXT("un couple"), CoupleTestFindMarried(World, A, B))) { return false; }
+	for (int32 i = 0; i < 500; ++i) { BondShareTime(World, A, B, 3); }
+	int32 Shared = 0;
+	for (const FOpinionLine& L : ExplainOpinion(World, A, B, World.Now)) { Shared += L.Reason == EOpinionReason::SharedTime ? L.Value : 0; }
+	TestEqual(TEXT("500 rencontres : +30, pas plus"), Shared, World.Bond.SharedTimeCap);
+	TestTrue(TEXT("sous le seuil de l'amitie a lui seul"), World.Bond.SharedTimeCap < World.Bond.FriendOpinion);
+	return true;
+}
+
+// ---------------- Cinq ans de village : que des adultes, des noces, des dots, des croisements, et aucune fuite ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleVillageTest, "VoxelSim.Couple.Village",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCoupleVillageTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	CoupleTestMakeWorld(World, 43, 60);
+	const FSimTime Start = World.Now;
+	int32 Minors = 0, Kin = 0, MaxTrips = 0;
+	FString Error;
+	bool bOk = true;
+	for (int32 Month = 0; Month < 60; ++Month)
+	{
+		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+		bOk &= CheckSimInvariants(World, Error);
+		MaxTrips = FMath::Max(MaxTrips, World.TripsLastNight);
+		for (const FSimCourtship& C : World.Courtships)
+		{
+			const FNpcRecord& A = *World.FindNpc(C.A);
+			const FNpcRecord& B = *World.FindNpc(C.B);
+			Minors += A.GetAgeYears(World.Now) < 18 || B.GetAgeYears(World.Now) < 18 ? 1 : 0;
+			Kin += AreNearKin(World, A, B) ? 1 : 0;
+		}
+	}
+	for (const FChronicleEntry& E : World.Chronicle)
+	{
+		if (E.Type != EChronicleType::Marriage || E.Time <= Start) { continue; }
+		Minors += World.FindNpc(E.A)->GetAgeYears(E.Time) < 18 || World.FindNpc(E.B)->GetAgeYears(E.Time) < 18 ? 1 : 0;
+	}
+	AddInfo(DescribeBonds(World));
+	AddInfo(DescribeCouples(World));
+	TestTrue(*FString::Printf(TEXT("invariants : %s"), *Error), bOk);
+	TestEqual(TEXT("jamais un mineur"), Minors, 0);
+	TestEqual(TEXT("jamais un proche parent"), Kin, 0);
+	TestTrue(TEXT("des noces"), World.CoupleStats.Married > 0);
+	TestTrue(TEXT("des croisements"), World.CrossingsMet > 100);
+	TestTrue(TEXT("des repas"), World.FamilyMeals > 1000);
+	TestTrue(TEXT("des services"), World.CoupleStats.Services > 0);
+	int32 Alive = 0;
+	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
+	TestTrue(*FString::Printf(TEXT("trajets rendus chaque nuit (au plus %d pour %d habitants)"), MaxTrips, Alive), MaxTrips <= Alive);
+	return true;
+}
+
+// ---------------- Sauvegarde au milieu : meme suite ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleSaveTest, "VoxelSim.Couple.SaveLoad",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCoupleSaveTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	CoupleTestMakeWorld(World, 44, 40);
+	AdvanceSimTo(World, World.Now + 400 * SimTime::Day + 8 * SimTime::Hour + 7 * 60);   // le matin : des gens en chemin
+	AddInfo(FString::Printf(TEXT("%d trajets, %d frequentations, %d services au moment de sauver"), CountTrips(World), World.Courtships.Num(), World.Services.Num()));
+	TestTrue(TEXT("des frequentations a sauver"), World.Courtships.Num() > 0);
+	TArray<uint8> Bytes;
+	{
+		FMemoryWriter Writer(Bytes, true);
+		if (!TestTrue(TEXT("ecrit"), SerializeSimWorld(Writer, World))) { return false; }
+	}
+	FSimWorld Loaded;
+	Loaded.Params = World.Params;
+	Loaded.Catalog = World.Catalog;
+	Loaded.DailyLife = World.DailyLife;
+	{
+		FMemoryReader Reader(Bytes, true);
+		if (!TestTrue(TEXT("relu"), SerializeSimWorld(Reader, Loaded))) { return false; }
+		TestEqual(TEXT("lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
+	}
+	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
+	for (int32 k = 0; k < 12; ++k)
+	{
+		AdvanceSimTo(World, World.Now + 15 * SimTime::Day);
+		AdvanceSimTo(Loaded, Loaded.Now + 15 * SimTime::Day);
+		if (!TestEqual(*FString::Printf(TEXT("%d jours plus tard : meme empreinte"), 15 * (k + 1)), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World))) { return false; }
+	}
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

**Test existant modifié.** Le test de lecture d'une vieille sauvegarde retire les octets des nouveaux tableaux vides.

```diff
--- avant
+++ apres
@@ -683,6 +683,6 @@
 
 	// Une sauvegarde de version 8 (phase 6). L'archive impose la derniere version a l'ecriture : on la fabrique a la main.
-	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls), puis les deux
-	// tableaux vides de la phase 8 (8 octets) : on retire les 40 et on ecrit 8 a la place du numero de version (apres le nombre magique).
+	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls), puis les
+	// sept tableaux vides de la phase 8 (28 octets) : on retire les 60 et on ecrit 8 a la place du numero de version (apres le nombre magique).
 	FSimWorld P6;
 	EmoTestMakeWorld(P6, 82, 20, false);
@@ -693,8 +693,8 @@
 		TestTrue(TEXT("sauvegarde phase 6"), SerializeSimWorld(Writer, P6));
 	}
-	bool bZeros = Bytes.Num() > 40;
-	for (int32 i = Bytes.Num() - 40; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
+	bool bZeros = Bytes.Num() > 60;
+	for (int32 i = Bytes.Num() - 60; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
 	if (!TestTrue(TEXT("les blocs des phases 7 et 8 sont vides et a la fin"), bZeros)) { return false; }
-	Bytes.SetNum(Bytes.Num() - 40);
+	Bytes.SetNum(Bytes.Num() - 60);
 	const int32 V8 = 8;
 	FMemory::Memcpy(Bytes.GetData() + 4, &V8, sizeof(int32));
```

### `Source/VoxelAISimulationModule/Private/Test/SimFarmTest.cpp` (modifié)

**Test existant modifié.** Un voisin donne maintenant à manger : le foyer témoin est isolé, et un quatrième village vérifie le don.

```diff
--- avant
+++ apres
@@ -125,13 +125,16 @@
 bool FSimFarmSeedsEatenTest::RunTest(const FString& Parameters)
 {
-	// Trois villages jumeaux, meteo douce. Dans B et C, un seul foyer perd tout sauf ses semences, et n'a plus ni argent ni credit.
-	// La halle de B ne donne rien a personne ; celle de C fait l'aumone.
-	FSimWorld A, B, C;
+	// Quatre villages jumeaux, meteo douce. Dans B, C et D, un seul foyer perd tout sauf ses semences, et n'a plus ni argent ni credit.
+	// B est seul au monde : ni aumone de la halle, ni don des voisins (phase 8). La halle de C fait l'aumone. D n'a que ses voisins.
+	FSimWorld A, B, C, D;
 	FarmTestMakeWorld(A, 2026, 20, true);
 	FarmTestMakeWorld(B, 2026, 20, true);
 	FarmTestMakeWorld(C, 2026, 20, true);
+	FarmTestMakeWorld(D, 2026, 20, true);
 	B.Economy.AlmsFromPerMille = MAX_int32;
+	D.Economy.AlmsFromPerMille = MAX_int32;
+	B.Bond.bServices = false;
 	const FLocationId HomeId = A.Parcels[0].Home;
-	for (FSimWorld* W : { &B, &C })
+	for (FSimWorld* W : { &B, &C, &D })
 	{
 		FSimLocation& Home = *SimStock::Find(*W, HomeId);
@@ -145,5 +148,5 @@
 	TestTrue(TEXT("Halle pleine : l'aumone"), AlmsKg(C, *SimStock::Find(C, HomeId), CountHomeFood(C, *SimStock::Find(C, HomeId))) > 0);
 
-	if (!FarmTestRun(*this, A, 300, 5) || !FarmTestRun(*this, B, 300, 5) || !FarmTestRun(*this, C, 300, 5)) { return false; }   // apres les deux moissons
+	if (!FarmTestRun(*this, A, 300, 5) || !FarmTestRun(*this, B, 300, 5) || !FarmTestRun(*this, C, 300, 5) || !FarmTestRun(*this, D, 300, 5)) { return false; }   // apres les deux moissons
 	AddInfo(DescribeFarmYears(B, 2));
 	for (const FNpcRecord& R : B.Population) { if (IsSimulatedNpc(R) && R.State.Home == HomeId) { AddInfo(BuildNpcSheet(B, R.Identity.Id)); break; } }
@@ -155,4 +158,7 @@
 	TestTrue(TEXT("Affame et sans un sou, il a mange ses semences"), Eaten > 0);
 	TestTrue(TEXT("Sa moisson suivante est plus petite"), PB->YearHarvest < PA->YearHarvest * 9 / 10);
+	const int32 EatenD = D.FarmYears[0].SeedEatenKg - A.FarmYears[0].SeedEatenKg;
+	AddInfo(FString::Printf(TEXT("Avec ses voisins seulement : %d kg de semences mangees, %d dons"), EatenD, D.CoupleStats.FoodGiven));
+	TestTrue(TEXT("Nourri par ses voisins, il en mange bien moins"), D.CoupleStats.FoodGiven > 0 && EatenD < Eaten / 2);
 	TestEqual(TEXT("Nourri par la halle, il garde ses semences"), C.FarmYears[0].SeedEatenKg, A.FarmYears[0].SeedEatenKg);
 	return true;
```

### `Source/VoxelAISimulationModule/Private/Test/SimLandTest.cpp` (modifié)

**Test existant modifié.** Les mariages y sont coupés : le fermier comparé pouvait quitter sa terre pour se marier.

```diff
--- avant
+++ apres
@@ -146,4 +146,5 @@
 	LandTestMakeWorld(A, 2026, 20, LandTestMap(Plain), true, Near);
 	LandTestMakeWorld(B, 2026, 20, LandTestMap(Slope), true, Near);
+	A.Rules.MaxMarriageAgeYears = B.Rules.MaxMarriageAgeYears = 0;   // ni les noces : depuis la phase 8, le fermier pourrait quitter sa terre dans l'annee
 	// Le nombre de parcelles peut differer : sur la pente, une terre trop raide ne vaut pas d'etre prise. Ce qui compte : le meme fermier en a une des deux cotes.
 	AddInfo(FString::Printf(TEXT("Parcelles : plaine %d, pente %d"), A.Parcels.Num(), B.Parcels.Num()));
@@ -165,6 +166,9 @@
 	// 2) Une annee vecue : chacun mange, dort, travaille selon ses besoins.
 	if (!LandTestRun(*this, A, 364) || !LandTestRun(*this, B, 364)) { return false; }
-	const int32 YearA = FindParcel(A, A.FindNpc(Farmer)->State.Home)->YearHarvest;
-	const int32 YearB = FindParcel(B, B.FindNpc(Farmer)->State.Home)->YearHarvest;
+	const FSimParcel* EndA = FindParcel(A, A.FindNpc(Farmer)->State.Home);
+	const FSimParcel* EndB = FindParcel(B, B.FindNpc(Farmer)->State.Home);
+	if (!TestTrue(TEXT("Un an plus tard, il a toujours sa terre"), EndA && EndB)) { return false; }
+	const int32 YearA = EndA->YearHarvest;
+	const int32 YearB = EndB->YearHarvest;
 	AddInfo(FString::Printf(TEXT("Fermier %u : plaine %d de ble en un an (qualite %d), forte pente %d (qualite %d)"),
 		Farmer.Value, YearA, (int32)PA.QualityPerMille, YearB, (int32)PB.QualityPerMille));
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Un domaine de hasard à part : ajouter un tirage ici ne décale aucun autre système.

```diff
--- avant
+++ apres
@@ -58,4 +58,5 @@
 	Emotion = 19,            // phase 7 : hasard des emotions (duree d'une fuite...), par personne et par date
 	Bond = 20,               // phase 8 : rencontres, voisins salues, liens de depart
+	Couple = 21,             // phase 8 : attirance, recherche, frequentation
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimBond.h` (modifié)

Les interrupteurs et les réglages des croisements, des repas et des services.

```diff
--- avant
+++ apres
@@ -25,5 +25,8 @@
 struct FBondRules
 {
-	bool  bEnabled = true;
+	bool  bEnabled = true;                 // toute la partie 8A
+	bool  bCrossings = true;               // se croiser en chemin
+	bool  bMeals = true;                   // le repas en famille
+	bool  bServices = true;                // services rendus et demandes d'aide (FServiceRules)
 
 	// --- Rencontres au meme lieu ---
@@ -40,5 +43,13 @@
 	int32 GainWork = 1;                    // [P] atelier
 	int32 GainNeighbour = 1;               // [P] voisin salue
+	int32 GainCrossing = 1;                // [P] croisement en chemin
+	int32 GainMeal = 1;                    // [P] repas en famille
 	int32 SharedTimeCap = 30;              // le temps partage seul plafonne a +30
+
+	// --- En se croisant ---
+	int32 TripCellMeters = 40;             // [P]
+	int32 TripMaxCells = 8;                // cellules inscrites et lues par trajet
+	int32 TripMaxReads = 4;                // trajets lus par cellule : 32 comparaisons au plus
+	int32 MaxCrossingsPerDay = 1;          // [P] par personne, compris dans les 3 rencontres
 	int32 SharedTimeDays = 730;            // [P] il s'efface en ligne droite sur 2 ans
 
@@ -88,9 +99,21 @@
 };
 
+// Derive : un trajet en cours, inscrit dans une cellule qu'il traverse entre In et Out.
+struct FSimTrip
+{
+	FNpcId   Id;
+	int32    Index = INDEX_NONE;            // position dans Population
+	FSimTime Start = 0;                    // depart : reconnait le trajet (une interruption en commence un autre)
+	FSimTime In = 0;
+	FSimTime Out = 0;
+};
+
 // Rencontres deja programmees aujourd'hui pour une personne. SAUVEGARDE (le plafond doit survivre au chargement).
 struct FSimEncounterCount
 {
 	FNpcId Npc;
-	uint8  Count = 0;
+	uint8  Count = 0;                      // 4 bits bas : toutes les rencontres ; 4 bits hauts : dont croisements
+	int32  All() const { return Count & 15; }
+	int32  Crossings() const { return Count >> 4; }
 };
 
@@ -122,5 +145,9 @@
 VOXELAISIMULATIONMODULE_API void  BondOnActivityStart(FSimWorld& World, FNpcRecord& Record);
 VOXELAISIMULATIONMODULE_API void  ExecuteEncounter(FSimWorld& World, const FSimEvent& Event);
-VOXELAISIMULATIONMODULE_API void  BondVillageDay(FSimWorld& World);                // compteurs du jour, voisins salues
+VOXELAISIMULATIONMODULE_API void  BondVillageDay(FSimWorld& World);                // compteurs du jour, voisins salues, repas en famille
+/** Du temps passe ensemble, dans les deux sens (divise par deux si les deux se detestent). */
+VOXELAISIMULATIONMODULE_API void  BondShareTime(FSimWorld& World, FNpcId A, FNpcId B, int32 Gain);
+/** Trajets encore inscrits, toutes cellules confondues (test de fuite). */
+VOXELAISIMULATIONMODULE_API int32 CountTrips(const FSimWorld& World);
 
 // --- Ce que les liens changent dans les choix (1000 = neutre) ---
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCouple.h` (nouveau fichier)

Les données (16 octets par ligne), les réglages et les fonctions des services et du couple.

```diff
--- avant
+++ apres
@@ -0,0 +1,250 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+struct FSimLocation;
+struct FSimRandom;
+
+// =====================================================================
+//  Phase 8A (suite) : les services, les demandes d'aide, et le couple.
+//
+//  SERVICES : « il a rentre mon ble l'annee de la grele ». Une donnee a part (FSimService, 16 octets), jamais la chronique,
+//  qui ne se compacte pas. L'opinion Helped s'en deduit (HelpedValue) ; souvenirs et services partagent les 30 memes places.
+//
+//  COUPLE : en regime present, l'evenement MarriageAttempt ne marie plus, il cherche quelqu'un a frequenter. Une fois par mois,
+//  chaque frequentation continue, demande ou s'arrete ; les familles peuvent refuser ; les amoureux choisissent alors entre
+//  renoncer, attendre, insister et passer outre. Puis dot, disputes, depart, annulation.
+//  REGLE ABSOLUE : tout ce qui concerne le couple ne concerne que des adultes de 18 ans et plus (check dans CoupleStart).
+//
+//  L'histoire (bDailyLifeEnabled = false) n'appelle rien de ce fichier : elle marie comme avant.
+//  Tout est en entiers, sans hasard cache ; les tableaux sauvegardes sont tries ou dans l'ordre des evenements.
+// =====================================================================
+
+// ---------- Services ----------
+// Valeurs SAUVEGARDEES : ajouter a la fin.
+enum class EServiceKind : uint8
+{
+	Harvest = 0, Food = 1, Care = 2, Hosting = 3, Mediation = 4, ChildCare = 5,
+	Defence = 6,         // inactive jusqu'a la phase 9 : aucun combat n'existe
+	Search = 7,          // inactive : aucun objet ne peut se perdre
+	Count
+};
+
+struct FSimService
+{
+	FNpcId Owner;        // celui qui se souvient (il a recu)
+	FNpcId Helper;
+	int32  Day = 0;      // la grele de cette annee-la se retrouve par FarmYears
+	uint8  Kind = 0;     // EServiceKind
+	uint8  Weight = 0;   // effort, 0..100 ; 0 = oublie (enleve au menage annuel)
+	uint8  Fade = 5;     // duree, en annees
+	uint8  Pad = 0;
+};
+static_assert(sizeof(FSimService) == 16, "FSimService : 16 octets");
+
+// Une demande d'aide vue ce matin. Derivee : refaite chaque nuit, jamais sauvegardee.
+struct FSimHelpRequest
+{
+	EServiceKind Kind = EServiceKind::Food;
+	FNpcId       Asker;
+	FLocationId  Place;
+	int32        Urgency = 0;   // 0..1000
+};
+
+// ---------- Couple ----------
+// Valeurs SAUVEGARDEES.
+enum class ECourtshipKind : uint8 { Courting = 0, Unrecognised = 1, Affair = 2, Count };   // Affair : phase 8C
+enum class ECourtshipStage : uint8 { Courting = 0, Waiting = 1, Insisted = 2, Count };     // Insisted : l'ami commun a deja parle
+enum class ECoupleOption : uint8 { GiveUp = 0, Wait = 1, Insist = 2, Defy = 3, Count };
+enum class EStrainStage : uint8 { Strained = 0, Left = 1, Asked = 2, Count };
+enum class EAuthority : uint8 { Mayor = 0, Church = 1, Count };                             // l'eglise : phase 11
+
+// Trie par A. A est celui qui a commence. Une personne n'est que dans une seule ligne.
+struct FSimCourtship
+{
+	FNpcId A;
+	FNpcId B;
+	int32  StartDay = 0;
+	uint8  Kind = 0;
+	uint8  Stage = 0;
+	uint8  Refusals = 0;
+	uint8  Wait = 0;       // mois a attendre avant la prochaine demande
+};
+static_assert(sizeof(FSimCourtship) == 16, "FSimCourtship : 16 octets");
+
+// La dot est une avance sur l'heritage (8B la deduit). Trie par Npc.
+struct FSimAdvance
+{
+	FNpcId Npc;
+	int32  Money = 0;
+	int32  GrainKg = 0;
+};
+
+// Un couple qui va mal. Npc = celui qui souffre, puis celui qui est parti. Trie par Npc.
+struct FSimCoupleStrain
+{
+	FNpcId Npc;
+	FNpcId Other;
+	int32  SinceDay = 0;   // debut de l'etape
+	uint8  Stage = 0;      // EStrainStage
+};
+
+// Pourquoi ce choix apres un refus : les quatre notes, gardees comme pour tous les grands choix.
+struct FSimCoupleChoice
+{
+	FNpcId Npc;
+	FNpcId Other;
+	int32  Day = 0;
+	int16  Accord = 0;
+	int16  Scores[(int32)ECoupleOption::Count] = {};   // -1 = impossible
+	uint8  Option = 0;
+};
+
+// Reglages. Configuration : non sauvegardee.
+struct FCoupleRules
+{
+	bool  bEnabled = true;
+
+	// --- Attirance ---
+	int32 SameSexPerMille = 50;            // part de la population, plus ou moins 20 selon la region
+	int32 SameSexSpread = 20;
+	int32 SameSexMax = 100;                // jamais plus de 10 %
+	int32 SameSexMarriagePerMille = 500;   // [P] part des regions qui reconnaissent ce mariage ; la phase 11 (cultes) le remplacera
+
+	// --- Chercher ---
+	int32 MaxStrangers = 12;               // celibataires tires de l'index par sexe et age
+	int32 MaxStrangerReads = 64;           // cases lues au plus pour les trouver
+	int32 MaxAgeGapYears = 10;
+	int32 DistanceWeight = 2;              // -2 par metre entre les maisons...
+	int32 DistanceMax = 300;               // ...au plus -300
+	int32 LeadDays = 365;                  // la recherche commence plus tot : la frequentation retarde les noces (mesure)
+	int32 WidowGrief = 200;                // au-dessus de ce chagrin, un veuf ne cherche pas
+	int32 LoneHomePerMille = 300;          // foyer sans autre adulte : il cherche 30 % plus souvent
+
+	// --- Frequenter ---
+	int32 VisitEveryDays = 3;              // chacun va chez l'autre un jour sur trois
+	int32 VisitBonus = 400;                // [P] +400 pour mille a la visite
+	int32 MinCourtDays = 60;               // [P]
+	int32 MaxCourtDays = 300;
+	int32 AskOpinion = 35;
+	int32 LoveLostGrief = 200;
+	int32 GiveUpGrief = 400;
+	int32 LoveLostDays = 40;
+
+	// --- Refus ---
+	int32 WaitMonths = 3;
+	int32 DefianceValue = -40;
+	int32 DefianceYears = 15;
+	int32 AllianceValue = 15;
+	int32 AllianceYears = 20;
+
+	// --- Dot ---
+	int32 DowryPerMille = 100;             // [P] 10 % de la bourse, et du grain au-dela de la prochaine moisson
+
+	// --- Disputes et depart ---
+	int32 QuarrelAnger = 300;
+	int32 QuarrelOpinion = -10;
+	int32 StrainOpinion = -30;
+	int32 StrainDays = 180;
+	int32 SeparationValue = -30;
+	int32 SeparationYears = 10;
+	int32 SeparationGrief = 400;
+	int32 SeparationGriefDays = 90;
+	int32 AnnulAfterDays = 90;             // [P]
+};
+
+// Reglages des services et des demandes d'aide (FBondRules::bServices les coupe).
+struct FServiceRules
+{
+	int32 MemoryCapacity = 30;             // places communes : souvenirs + services
+	int32 WeightPerHour = 5;
+	int32 DangerWeight = 30;               // le beneficiaire avait faim ou etait gravement malade
+	int32 FadeYears = 5;
+	int32 MergeDays = 30;                  // plusieurs journees de la meme moisson : un seul souvenir
+	int32 HelpedMax = 30;
+	int32 DangerFoodDays = 3;
+	// --- Donner a manger ---
+	int32 FoodRequestDays = 5;             // moins de 5 jours de vivres, et pas de quoi acheter : on demande
+	int32 GiftKgPerMouth = 5;
+	int32 GiverKeepsDays = 60;             // on ne donne que si l'on garde deux mois
+	int32 AskAgainDays = 30;               // on ne redemande pas avant un mois a qui a refuse
+	int32 RefusedValue = -8;
+	int32 RefusedCap = 24;
+	int32 RefusedYears = 3;
+};
+
+// Compteurs du banc : transitoires, ni sauvegardes ni dans l'empreinte.
+struct FCoupleStats
+{
+	int32 Started = 0, Ended = 0, Asked = 0, Refused = 0, Married = 0, Defied = 0, Quarrels = 0, Left = 0, Returned = 0, Annulled = 0, Unrecognised = 0;
+	int32 Options[(int32)ECoupleOption::Count] = {};
+	int64 DowryMoney = 0, DowryKg = 0;
+	int32 Services = 0, FoodAsked = 0, FoodGiven = 0, FoodRefused = 0;
+	int64 FoodKg = 0;
+	TArray<int32> CourtDays;                // duree de chaque frequentation qui a mene a un mariage
+};
+
+// ---------- Services ----------
+VOXELAISIMULATIONMODULE_API bool  ServicesOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  AddService(FSimWorld& World, FNpcId Owner, FNpcId Helper, EServiceKind Kind, int32 Weight);
+/** Ce que valent dans l'opinion les services recus : somme des Poids x 3 / 10, chacun s'effacant en 5 ans, 30 au plus. */
+VOXELAISIMULATIONMODULE_API int32 HelpedValue(const FSimWorld& World, FNpcId Owner, FNpcId Helper, FSimTime Now);
+/** Importance d'un service parmi les souvenirs : Poids x 4 au depart. */
+VOXELAISIMULATIONMODULE_API int32 ServiceImportance(const FSimService& Service, FSimTime Now);
+/** Nombre de services dont il se souvient, et le plus faible (position dans World.Services, INDEX_NONE sinon). */
+VOXELAISIMULATIONMODULE_API int32 CountServices(const FSimWorld& World, FNpcId Owner, int32& OutWeakest, int32& OutImportance);
+VOXELAISIMULATIONMODULE_API void  ForgetService(FSimWorld& World, int32 Position);
+VOXELAISIMULATIONMODULE_API void  CompactServices(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  RebuildServiceIndex(FSimWorld& World);
+/** Il a travaille Minutes au champ de ce foyer : son chef s'en souviendra. */
+VOXELAISIMULATIONMODULE_API void  ServiceFieldHelp(FSimWorld& World, FLocationId FieldHome, FNpcId Helper, int32 Minutes);
+/** Chaque nuit : les demandes d'aide du village, et les dons de nourriture. */
+VOXELAISIMULATIONMODULE_API void  ServicesVillageDay(FSimWorld& World);
+
+// ---------- Couple ----------
+VOXELAISIMULATIONMODULE_API bool  CoupleOn(const FSimWorld& World);
+/** Part, pour mille, des gens attires par le meme sexe dans cette region : ne depend QUE de la graine de la region. */
+VOXELAISIMULATIONMODULE_API int32 SameSexRatePerMille(const FCoupleRules& Rules, uint64 RegionSeed);
+VOXELAISIMULATIONMODULE_API bool  IsDrawnToSameSex(const FCoupleRules& Rules, uint64 RegionSeed, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API bool  SameSexMarriageAllowed(const FCoupleRules& Rules, uint64 RegionSeed);
+VOXELAISIMULATIONMODULE_API bool  AreAttracted(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B);
+/** Parents, enfants, freres et soeurs, oncles, tantes, neveux, nieces, cousins germains. */
+VOXELAISIMULATIONMODULE_API bool  AreNearKin(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B);
+VOXELAISIMULATIONMODULE_API const FSimCourtship* FindCourtship(const FSimWorld& World, FNpcId Id);
+VOXELAISIMULATIONMODULE_API bool  CanCourt(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B);
+VOXELAISIMULATIONMODULE_API bool  CoupleStart(FSimWorld& World, FNpcId A, FNpcId B);
+/** L'evenement MarriageAttempt en regime present. */
+VOXELAISIMULATIONMODULE_API void  CoupleSeek(FSimWorld& World, FNpcId Seeker, FSimRandom& Rng);
+/** 200 + 5 x opinion sur le pretendant + 3 x opinion sur son chef de foyer - 600 x enjeu x ecart. Refus si < 0. */
+VOXELAISIMULATIONMODULE_API int32 FamilyAccord(int32 OpinionOnSuitor, int32 OpinionOnHead, int64 MyWealth, int64 TheirWealth, int64 MedianWealth);
+/** Celui qui peut refuser : un parent vivant, sinon le chef du foyer ; invalide s'il decide pour lui-meme. */
+VOXELAISIMULATIONMODULE_API FNpcId FamilyDecider(const FSimWorld& World, FNpcId Id);
+/** Chaque nuit : disputes, revue mensuelle des frequentations et des couples qui vont mal. */
+VOXELAISIMULATIONMODULE_API void  CoupleVillageDay(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  CoupleMonthly(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  CoupleOnDailyLifeEnabled(FSimWorld& World);
+/** La maison ou aller faire sa cour aujourd'hui, invalide sinon. */
+VOXELAISIMULATIONMODULE_API FLocationId CourtshipVisitTarget(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API void  CoupleVisitEnd(FSimWorld& World, FNpcId Visitor, FLocationId Where);
+/** Faux si ce couple vit separe ou n'existe plus : la naissance prevue n'a pas lieu. */
+VOXELAISIMULATIONMODULE_API bool  CoupleMayHaveChild(const FSimWorld& World, const FNpcRecord& Mother, const FNpcRecord& Father);
+/** Une mort : sa frequentation s'arrete, son veuf ou sa veuve pourra chercher de nouveau. */
+VOXELAISIMULATIONMODULE_API void  CoupleOnDeath(FSimWorld& World, FNpcId Dead, FNpcId Spouse);
+/** Fin d'un mariage par l'autorite : Spouse redevient invalide DES DEUX COTES. */
+VOXELAISIMULATIONMODULE_API bool  AnnulMarriage(FSimWorld& World, FNpcId A, FNpcId B);
+VOXELAISIMULATIONMODULE_API void  RebuildCoupleDerived(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  CoupleNoteBorn(FSimWorld& World, int32 PopIndex);
+VOXELAISIMULATIONMODULE_API bool  ValidateCouples(const FSimWorld& World, FString& OutError);
+
+// ---------- Debug ----------
+VOXELAISIMULATIONMODULE_API const TCHAR* ServiceKindName(EServiceKind Kind);
+VOXELAISIMULATIONMODULE_API FString DescribeCouples(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatCoupleSheet(const FSimWorld& World, FNpcId Id);
+
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimService& S);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCourtship& C);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimAdvance& A);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCoupleStrain& S);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCoupleChoice& C);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h` (modifié)

Les deux causes, ajoutées à la fin : elles sont sauvegardées.

```diff
--- avant
+++ apres
@@ -58,4 +58,6 @@
 	Contagion = 25,      // recue d'un proche de la maison : ne se retransmet JAMAIS
 	Command = 26,        // VoxelAI.Feel : pour essayer a la main
+	LoveLost = 27,       // phase 8 : une frequentation finie
+	Separated = 28,      // phase 8 : son conjoint a quitte la maison
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

L'annulation entre dans la chronique.

```diff
--- avant
+++ apres
@@ -47,4 +47,5 @@
 	LandArbitration = 6,   // A = celui a qui le village la donne, B = le deboute
 	LandCleared     = 7,   // A = chef du foyer qui a fini de defricher ou de batir ses terrasses
+	Annulment       = 8,   // phase 8 : A = celui qui etait parti, B = celui qui restait ; leur mariage n'existe plus
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h` (modifié)

Le numéro de ce projet.

```diff
--- avant
+++ apres
@@ -70,4 +70,5 @@
 	Rest = 4,            // fatigue accumulee : dormir plus, travailler moins
 	VisitGrave = 5,      // phase 7 : un chagrin ne d'une mort, un jour sur trois : aller sur la tombe
+	Courtship = 6,       // phase 8 : aller voir la personne qu'il frequente, un jour sur trois
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSocial.h` (modifié)

`IsComputedReason` remplace la comparaison de numéros (section 13).

```diff
--- avant
+++ apres
@@ -27,6 +27,17 @@
 	Hosting       = 9,   // phase 7 : "il est reste chez moi et a mange mon pain"
 	SharedTime    = 10,  // phase 8 : le temps passe ensemble, FUSIONNE en une ligne par paire (MergeOpinion, SimBond.h)
+	Helped        = 11,  // phase 8 : CALCULEE depuis les services recus (HelpedValue, SimCouple.h) ; jamais stockee
+	RefusedHelp   = 12,  // phase 8 : "il pouvait m'aider, il a dit non"
+	Defiance      = 13,  // phase 8 : "il s'est marie contre mon avis"
+	Separation    = 14,  // phase 8 : "il a quitte la maison"
+	FamilyAlliance = 15, // phase 8 : nos familles sont liees par un mariage
 	Count
 };
+
+// Calculee a la lecture, donc jamais stockee. A utiliser au lieu de comparer les numeros : Helped est apres des raisons stockees.
+inline bool IsComputedReason(EOpinionReason Reason)
+{
+	return Reason <= EOpinionReason::Compatibility || Reason == EOpinionReason::Helped;
+}
 
 // Lien du proprietaire d'un souvenir avec le sujet de l'evenement.
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les tableaux sauvegardés, et les index reconstruits au chargement.

```diff
--- avant
+++ apres
@@ -18,4 +18,5 @@
 #include "Sim/SimEmotion.h"
 #include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -54,4 +55,6 @@
 	FEmotionRules      Emotion;
 	FBondRules         Bond;
+	FServiceRules      Service;
+	FCoupleRules       Couple;
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
@@ -77,4 +80,6 @@
 	FEmotionRules        Emotion;
 	FBondRules           Bond;
+	FServiceRules        Service;
+	FCoupleRules         Couple;
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
@@ -124,4 +129,10 @@
 	TArray<uint64>               PairsMetToday;     // phase 8 : paires deja programmees aujourd'hui (cle du plus petit Id d'abord), triees
 
+	TArray<FSimService>          Services;          // phase 8 : services recus, dans l'ordre d'arrivee
+	TArray<FSimCourtship>        Courtships;        // phase 8 : frequentations, triees par A
+	TArray<FSimAdvance>          Advances;          // phase 8 : dots deja recues (avance sur l'heritage), triees par PNJ
+	TArray<FSimCoupleStrain>     Strains;           // phase 8 : couples qui vont mal ou vivent separes, tries par PNJ
+	TArray<FSimCoupleChoice>     CoupleChoices;     // phase 8 : pourquoi, apres un refus des familles (dix ans)
+
 	// ---------- Derive : jamais sauvegarde, reconstruit ----------
 	TMap<uint32, int32>          IndexById;         // Id -> position dans Population
@@ -150,4 +161,9 @@
 	int32                        NeighboursBuiltFor = -1; // phase 8 : nombre de lieux quand les voisins ont ete calcules
 
+	TMap<FIntPoint, TArray<FSimTrip>> TripsByCell;  // phase 8 : trajets en cours par cellule, tries par Id (nettoyes a la lecture et chaque nuit)
+	TMap<uint32, TArray<int32>>  ServicesByOwner;   // phase 8 : Id -> positions dans Services
+	TMap<int32, TArray<int32>>   PeopleByBirth;     // phase 8 : (tranche de cinq ans de naissance, sexe) -> positions dans Population
+	TArray<FSimHelpRequest>      HelpRequests;      // phase 8 : demandes d'aide de ce matin, triees (type, demandeur)
+
 	// ---------- Statistiques et journal : transitoires, ni sauvegardes ni dans l'empreinte ----------
 	int32                        DailyActions[(int32)ENpcActivity::Count] = {};   // activites demarrees aujourd'hui
@@ -162,4 +178,8 @@
 	int64                        EncountersMet = 0;
 	int64                        NeighbourGreetings = 0;
+	int64                        CrossingsMet = 0;
+	int64                        FamilyMeals = 0;
+	int32                        TripsLastNight = 0;        // trajets encore inscrits apres le nettoyage de la nuit
+	FCoupleStats                 CoupleStats;
 
 	VOXELAISIMULATIONMODULE_API FNpcRecord* FindNpc(FNpcId Id);
@@ -175,4 +195,6 @@
 	FNpcId Primary, FNpcId Secondary = FNpcId());
 VOXELAISIMULATIONMODULE_API int32   AdvanceSimTo(FSimWorld& World, FSimTime Target);
+/** Les noces elles-memes, pour l'histoire comme pour le present : liens, chronique, maison, naissances prevues, souvenirs. */
+VOXELAISIMULATIONMODULE_API void    MarryCouple(FSimWorld& World, FNpcId A, FNpcId B, FSimRandom& Rng);
 /** Le SEUL chemin vers la mort d'un PNJ : place liberee, chronique, souvenirs des proches. Faux s'il etait deja mort. */
 VOXELAISIMULATIONMODULE_API bool    KillNpc(FSimWorld& World, FNpcId Id, EChronicleType Cause = EChronicleType::Death);
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

Les options pour couper chaque morceau, et l'état civil en fin de banc.

```diff
--- avant
+++ apres
@@ -101,4 +101,8 @@
 	Config.Emotion.bEnabled = !FParse::Param(*Params, TEXT("noemotion"));          // -noemotion : la phase 7 coupee (doit refaire la phase 6)
 	Config.Bond.bEnabled = !FParse::Param(*Params, TEXT("nobond"));                // -nobond : la phase 8A coupee (doit refaire la phase 7)
+	Config.Bond.bCrossings = !FParse::Param(*Params, TEXT("nocrossing"));
+	Config.Bond.bMeals = !FParse::Param(*Params, TEXT("nomeal"));
+	Config.Bond.bServices = !FParse::Param(*Params, TEXT("noservice"));
+	Config.Couple.bEnabled = !FParse::Param(*Params, TEXT("nocouple"));
 	if (LandKind != TEXT("none"))
 	{
@@ -116,4 +120,5 @@
 	CreateSimWorld(World, P, FSimRules(), (uint32)FMath::Max(1, Households), Config);
 	EnableDailyLife(World);
+	const FSimTime PresentStart = World.Now;
 	World.bRecordActionLog = bJournal;
 	const double CreateSeconds = FPlatformTime::Seconds() - CreateStart;
@@ -208,4 +213,9 @@
 		}
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeBonds(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeCouples(World));
+		int32 Counts[4] = {};                              // depuis le present : naissances, morts, mariages, morts de faim
+		for (const FChronicleEntry& E : World.Chronicle) { if (E.Time > PresentStart && (int32)E.Type < 4) { ++Counts[(int32)E.Type]; } }
+		UE_LOG(LogSimBench, Display, TEXT("Etat civil : %d naissances, %d morts, %d mariages, %d morts de faim"), Counts[0], Counts[1], Counts[2], Counts[3]);
+		if (World.CoupleChoices.Num() > 0) { UE_LOG(LogSimBench, Display, TEXT("Un refus de famille (%u) :\n%s"), World.CoupleChoices.Last().Npc.Value, *FormatCoupleSheet(World, World.CoupleChoices.Last().Npc)); }
 		// Phase 8 : un adulte qui a des amis, et ses liens.
 		for (const FNpcRecord& R : World.Population)
```
