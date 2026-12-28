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

