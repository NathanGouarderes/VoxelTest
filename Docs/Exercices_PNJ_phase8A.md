# Exercices — phase 8A

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple
`Private/Test/MesExercicesTest.cpp`, avec un nom qui commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les
exercices 4 à 6 modifient la simulation. Les solutions sont dans `Docs/Solutions_PNJ_phase8A.md`.

## 1. Prédire (à la main)

Fonction : `int32 FamilyAccord(int32 OnSuitor, int32 OnHead, int64 Mine, int64 Theirs, int64 Median)` (`Private/Sim/SimCouple.cpp`).

Le chef de famille pense +40 du prétendant et +20 du chef de l'autre famille. Sa fortune vaut 1000 deniers, celle d'en face 400,
la médiane du village 1000. Calcule l'accord sur papier. La famille accepte-t-elle ?

**Réussi si** un test `TestEqual(TEXT("accord"), FamilyAccord(40, 20, 1000, 400, 1000), TonResultat)` passe.

## 2. Expliquer une ligne

Dans `RoundedOpinionValue` (`SimBond.cpp`), la valeur est `(|Base| x Reste + Durée / 2) / Durée`, et non `|Base| x Reste / Durée`.

Que deviendrait un lien qui gagne +1 chaque jour, sans ce `+ Durée / 2` ? Donne les valeurs des trois premiers jours.

**Réussi si** tu expliques pourquoi la valeur resterait bloquée, et si tu nommes le test qui le verrait.

## 3. Trouver le bug

Cet extrait de `AddService` a été modifié. Une ligne est fausse.

```cpp
for (const int32 P : *Mine)
{
	FSimService& S = World.Services[P];
	if (S.Weight > 0 && S.Helper == Helper && Today - S.Day <= Rules.MergeDays)
	{
		S.Weight = (uint8)FMath::Min(100, S.Weight + Weight);
		S.Day = Today;
		return;
	}
}
```

**Réussi si** tu décris un cas concret où la fiche d'un habitant raconterait quelque chose de faux.

## 4. Ajouter une ligne de données

Ajoute un service « apprentissage » : `EServiceKind::Teaching = 8` (`Public/Sim/SimCouple.h`), et son nom dans `ServiceKindName`
(`Private/Sim/SimService.cpp`). Pourquoi 8, et pas 3 en décalant les autres ?

**Réussi si** `ServiceKindName(EServiceKind::Teaching)` renvoie `apprentissage`. Oublie le nom exprès : que dit le compilateur ?

## 5. Un test qui échoue, puis qui passe

Écris `int32 DaysSinceService(const FSimWorld& World, FNpcId Owner, FNpcId Helper)` : le nombre de **jours** depuis le dernier
service que `Helper` a rendu à `Owner`, ou -1 s'il n'y en a aucun en mémoire. Lis `World.ServicesByOwner` (l'index), pas toute la liste.

Écris le test **d'abord**, avec une fonction qui renvoie toujours -1, et regarde-le échouer.

**Réussi si** : aucun service → -1 ; juste après `AddService` → 0 ; douze jours plus tard → 12 ; dans l'autre sens → -1.

## 6. Un petit mécanisme complet

Deux habitants du même métier s'estiment un peu plus : +5. Ajoute la raison `EOpinionReason::SameTrade = 18`, **calculée**, jamais
stockée. Métier : `FNpcState::Job` (`Job.IsValid()`). Les deux doivent être vivants.

Quatre endroits à toucher : l'enum et `IsComputedReason` (`Public/Sim/SimSocial.h`), la valeur dans les réglages de la même page,
le nom et le calcul (`Private/Sim/SimSocial.cpp`).

**Réussi si** l'opinion de A sur B monte d'exactement 5 quand B prend le métier de A, et si `IsComputedReason(SameTrade)` est vrai.
