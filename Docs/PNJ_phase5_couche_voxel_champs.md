# PNJ, phase 5 : la couche voxel des champs — spécification

Cette spécification est le travail que tu écris toi-même. C'est le cœur voxel : streaming, génération des chunks, remaillage, journal répliqué et sauvegarde. Tout le reste de la phase 5 est déjà fait et branché :

- la vue compacte des champs, côté simulation ;
- sa réplication ;
- un affichage provisoire en maillages ;
- les corps des paysans.

Ce document dit quoi ajouter, où, et pourquoi. Il dit aussi comment l'affichage provisoire s'efface ensuite.

## 1. Ce qui existe déjà (phase 5, écrit)

| Élément | Où | Rôle |
|---|---|---|
| `FSimFieldView` | `VoxelAISimulationModule/Public/Sim/SimFieldView.h` | Vue compacte : une entrée par parcelle (88 o) avec ses 3 soles (24 o chacune). Elle donne l'étape en cours, l'aspect avant et après le passage, le travail fait en millionièmes de la sole à l'instant `Since`, la culture et la pousse. |
| `UpdateFieldView` | `SimFieldView.cpp` | Serveur : remet la vue à jour depuis le monde simulé. Une sole n'y recule jamais (test `VoxelSim.FieldView.NeverBack`). |
| `FieldView::SoleRows`, `Frontier`, `RowPoint` | `SimFieldView.h` | Géométrie des sillons. Elle donne le sens des rangs (le long du grand côté), les rangs de 1 m, les allers-retours en serpentin, le rang en cours et le mètre atteint dans ce rang. |
| `ANpcFieldViewActor` | `VoxelAIModule` | Réplique la vue (toujours pertinent, 2 Hz) et la donne à la vie des villes sur chaque machine qui a un écran. |
| `TownFieldsSim.cpp`, `TownCrowdSim.cpp` | `VoxelTownLifeModule` | **Affichage provisoire** : sol, billons, plantes et gerbes en instances, par carreaux de 20 m sur 20 rangs, plus les paysans au bon rang. |

Le terrain lui-même ne change pas encore. C'est l'objet de cette spécification.

## 2. API existantes à réutiliser

- `AChunckManager::ApplyBrushOpToWorld(const FVoxelBrushOp&)` et `ApplyBrushOp(...)` : opérations de pinceau. Seule la sphère est vraiment appliquée ; le cône et le laser sont déclarés mais vides.
- `FVoxelEditJournal` (FastArray) : journal **en ajout seul**. `PostReplicatedAdd` applique les nouvelles lignes. `MaxReplicatedOpsPerFrame = 16`.
- `OnBrushOpCommitted` : prévient les sous-systèmes (eau, PNJ) d'un cratère ou d'un ajout de matière.
- `FindVoxelGroundZ` / `FindVoxelGroundZCached` : sol réel en voxels, utilisé par l'affichage provisoire.
- `FSettlementPlan::FillFieldSurfaces` : terre nue des lopins du plan, posée par `MaterialIdAt` sur les 4 premiers échantillons sous la surface, sans changer l'altitude. Elle passe **avant** les rues.
- Sauvegarde `WorldJournalSave.cpp` : sections étiquetées (`BRSH`, `EDIT`, `SETL`, `TERR`), chacune versionnée. Une section inconnue est **sautée** par un jeu plus ancien (ligne « section d'un jeu plus recent : on la saute »).

## 3. Pourquoi pas des pinceaux sphériques

- Une sole fait 1,44 ha : 120 rangs de 120 m.
- Un billon dessiné par des sphères de 20 cm demande une sphère tous les 20 cm, soit 600 par rang et environ **72 000 opérations par sole et par passage**.
- À 16 opérations répliquées par image, il faut 75 s par sole et par passage, sans rien d'autre.
- Le journal ne fait que grossir. Un an compte environ 8 passages, sur 3 soles et 110 parcelles : environ **190 millions de lignes par an**.
- Une sphère creuse ou ajoute de la matière, mais elle ne change pas la matière de surface sans changer la forme.

Conclusion : il faut une **couche à part**, à **une entrée par sole, remplacée** et jamais ajoutée. C'est ce que tu as proposé : garder le dernier cycle seulement, et supprimer l'ancien quand un nouveau cycle commence.

## 4. Structure : une entrée par sole, 32 octets

Nouveau fichier `VoxelModule/Public/Structs/FVoxelFieldLayer.h` :

```cpp
USTRUCT()
struct FVoxelFieldSole : public FFastArraySerializerItem
{
	GENERATED_BODY()
	UPROPERTY() uint32 Key = 0;          // champ (FLocationId) << 2 | sole : unique, jamais reutilise pour un autre champ
	UPROPERTY() int32  OriginX = 0;      // coin sud-ouest de la sole, en voxels LOD0
	UPROPERTY() int32  OriginY = 0;
	UPROPERTY() uint16 SizeX = 0;        // en voxels (1200 = 120 m a 10 cm)
	UPROPERTY() uint16 SizeY = 0;
	UPROPERTY() uint8  RowsAlongX = 1;   // 1 : rangs paralleles a X ; 0 : a Y
	UPROPERTY() uint8  Step = 0;         // EFarmStep
	UPROPERTY() uint8  Before = 0;       // EFieldLook la ou l'etape n'est pas passee
	UPROPERTY() uint8  After = 0;        // EFieldLook la ou elle est passee
	UPROPERTY() uint16 FullPasses = 0;   // passages entiers faits (un passage = un rang aller ou retour)
	UPROPERTY() uint16 PartialDm = 0;    // decimetres faits dans le passage en cours (serpentin : FieldView::IsReturnPass)
	UPROPERTY() uint8  Crop = 0;         // ECrop : couleur du chaume, presence de gerbes
	UPROPERTY() uint8  Growth = 0;       // pousse 0..250 (Growth/4) : hauteur des plantes si un jour elles deviennent voxels
	UPROPERTY() uint8  PassRows = 1;     // rangs par passage (FieldView::PassRows : semis 6, herse 3...)
	UPROPERTY() uint8  Pad = 0;
	UPROPERTY() uint32 Revision = 0;     // +1 a chaque remplacement : le client sait ce qui a change
};
// 4 + 8 + 4 + 4 + 4 + 4 + 4 = 32 octets (sans l'en-tete FastArray)

USTRUCT()
struct FVoxelFieldLayer : public FFastArraySerializer
{
	GENERATED_BODY()
	UPROPERTY() TArray<FVoxelFieldSole> Items;   // trie par Key (recherche binaire ; jamais d'iteration de TMap)
	UPROPERTY(NotReplicated) TObjectPtr<AChunckManager> LocalChunkManager = nullptr;
	void PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize);
	void PostReplicatedChange(const TArrayView<int32> ChangedIndices, int32 FinalSize);
	void PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize);
	bool NetDeltaSerialize(FNetDeltaSerializeInfo& P) { return FFastArraySerializer::FastArrayDeltaSerialize<FVoxelFieldSole, FVoxelFieldLayer>(Items, P, *this); }
};
// + TStructOpsTypeTraits<FVoxelFieldLayer> { WithNetDeltaSerializer = true }, comme FVoxelEditJournal.
```

Dans `AChunckManager` :

- `UPROPERTY(Replicated) FVoxelFieldLayer FieldLayer;`
- serveur seulement : `void SetFieldSole(const FVoxelFieldSole& Entry);` remplace l'entrée de même `Key` (`MarkItemDirty`) ou l'ajoute (`MarkItemDirty` + `MarkArrayDirty`) ;
- `void RemoveFieldSole(uint32 Key);` pour un champ abandonné devenu friche ;
- `const FVoxelFieldSole* FindFieldSole(uint32 Key) const;`.

**Remplacée, jamais ajoutée.** Une sole a une seule ligne. Un nouveau cycle (l'étape suivante, l'année suivante) **écrase** l'ancien. Le nombre de lignes reste égal au nombre de soles (330 pour le village de 110 parcelles), quelle que soit la durée de la partie.

### Correspondance avec la vue (c'est mon code, je l'écris quand l'API existe)

Le serveur, dans `UNpcLandSubsystem::RefreshFieldView`, remplit l'entrée pour chaque parcelle `P` et chaque sole `s` :

- `Key = P.Place << 2 | s`.
- Le rectangle vient de `SoleCells` × 20 m × `VoxPerM`, plus l'origine du site. C'est la même conversion que `TownFieldsSim.cpp`.
- `RowsAlongX` vient de `FieldView::SoleRows(P, s).Along`.
- `Step`, `Before`, `After` et `Crop` sont copiés de `P.Soles[s]`.
- `FullPasses` et `PartialDm` viennent de `FieldView::Frontier(SoleRows, DoneAt(View, p, s, Now))`, **quantifiés à 2 m** (voir § 6).
- `SetFieldSole` n'est appelé que si l'entrée quantifiée a changé.

## 5. Application aux voxels : une fonction pure

`static void ApplyFieldSoles(TArray<FVoxelDataStructure>& Voxels, FIntVector ChunkCoord, int32 LOD, int32 ChunkSize, TConstArrayView<FVoxelFieldSole> Soles, const FChunkEditLayer* Edits);`

### Ordre dans la génération d'un chunk (sur toutes les machines, à chaque génération)

1. terrain de base ;
2. plan des villes (`ApplyToChunk`, `FillFieldSurfaces`, rues) ;
3. **couche des champs** (nouveau) ;
4. couche d'édition des joueurs : `BrushOps` puis `Edits`.

Le résultat ne dépend que du terrain et des entrées.

- **S'éloigner puis revenir** régénère exactement le même champ. Il n'y a pas de doublon, car rien n'est ajouté, et pas de retour en arrière, car l'entrée ne recule jamais : la vue est monotone, testée par `NeverBack`.
- Un client qui arrive reçoit les 330 entrées et voit **le rang en cours au mètre près** : 2 m en voxels, le reste (le geste, la position exacte) par les corps.

### Dans une colonne du rectangle

- La position le long des rangs donne le rang `r` et la distance `d` sur ce rang. Le passage est `r / PassRows`. Le serpentin s'inverse sur un passage sur deux.
- La colonne est **faite** si son passage est inférieur à `FullPasses`. Si c'est le passage en cours, elle est faite si `d` est inférieur à `PartialDm` en décimètres, compté depuis le bon bout.
- L'aspect est `After` si la colonne est faite, sinon `Before`.
- **Matière** : sur les 4 premiers échantillons sous la surface, comme `FillFieldSurfaces`, la matière de l'aspect :

  | Aspect | Matière |
  |---|---|
  | `Grass` | rien, on garde le terrain |
  | `Dunged` | terre sombre, ou `Earth` |
  | `Ploughed`, `Harrowed`, `Sown` | `Earth` |
  | `Stubble`, `Reaped`, `Sheaves` | une « paille » si tu l'ajoutes, sinon `Earth` |
  | `Crop`, `CropWeedy` | `Earth` |

- **Forme** (LOD0 et LOD1 seulement) : billons de 1 m, avec **±1 voxel** (10 cm) au milieu du billon et au fond de la raie, seulement pour `Ploughed` et `Sown`. Au-delà du LOD1, la matière seule.
- `Harrowed` aplanit : aucun relief.

### Les cratères et les constructions des joueurs ne sont jamais effacés

- L'étape 4 passe **après** : un cratère creusé dans un champ reste creusé, et une construction reste debout.
- On ne pose **ni relief ni matière** dans une colonne qui contient une édition (`Edits` de la colonne non vide) ou qui touche la boîte d'une `BrushOp` du chunk. Sans cette règle, le billon de +1 voxel boucherait le fond d'un cratère peu profond, ou changerait la couleur d'un sol de joueur.
- Le plan des villes (rues, bâtiments) garde aussi la priorité : on ne pose rien là où `StreetCellAt` n'est pas nul.

Le coût est en O(colonnes du chunk × entrées qui le touchent). Un chunk est rarement sur plus de 2 ou 3 soles. Il faut trier les entrées par boîte, ou les filtrer par boîte avant la boucle.

## 6. Regrouper : remaillage, navmesh, réseau

- **Quantification** : `PartialDm` est arrondi aux 2 m inférieurs pour la couche voxel. Un rang de 120 m change donc 60 fois. À 6 laboureurs dans tout le village, cela fait environ 1 remplacement par seconde de jeu, au pire. Les gestes entre deux crans sont montrés par les corps, qui suivent la vue exacte.
- **Remaillage** : quand une entrée change, le client compare l'ancienne et la nouvelle, et ne marque sale que la **bande de colonnes réellement passée** : en général 2 m sur 1 à 6 rangs. Seuls les chunks **chargés à moins de 150 m d'un joueur** passent dans la file existante, au plus 2 par image (réglable).
  - Plus loin, rien n'est fait : le chunk prend le bon état à sa prochaine génération, puisque la fonction est pure.
  - Un saut d'étape (fin d'un labour, début du hersage) rend toute la sole sale. Ses chunks s'étalent sur plusieurs images, du plus proche au plus loin.
- **Navmesh** : un relief de ±10 cm est sous la hauteur de marche. **Ne pas** salir la navmesh pour la couche des champs. Seuls le défrichage (arbres enlevés) et les constructions la salissent, et ils le font déjà.
- **Réseau** : FastArray. Il ne passe que les entrées changées (32 o, plus l'en-tête). Il faut 330 × 32 o ≈ 10,5 Kio à l'arrivée d'un client, puis environ 1 entrée par seconde. La vue `ANpcFieldViewActor` (88 o par parcelle, 40 o par séance) reste, pour les corps et les plantes.

## 7. Sauvegarde

Je recommande de **ne pas** sauvegarder la couche. Elle se **déduit** de la simulation, qui sauvegarde déjà chaque sole et son travail fait (sauvegarde PNJ, version 6) : au chargement, `RefreshFieldView` la reconstruit entière avant la première image. Il n'y a pas de double source de vérité, donc pas de divergence possible.

Si tu veux pouvoir afficher un champ sans la simulation (monde chargé sans le village simulé), ajoute une section `FELD` en version 1 dans `WorldJournalSave.cpp` :

- contenu : le nombre d'entrées, puis chaque champ écrit **un par un**, comme `SerializeBrushOp` ;
- un jeu plus ancien saute la section, ce qui marche déjà ;
- au chargement, la simulation **remplace** ces entrées dès sa première vue.

## 8. Quand la couche existe : ce que je retire de l'affichage provisoire

- `TownFieldsSim.cpp` ne dessine plus le sol de près (grille de terre) ni les billons. Une variable `TownLife.SimFieldsGround 0` le permet, puis le code sera supprimé.
- Il garde les instances qui ne sont pas des voxels : épis, chaume haut, gerbes, mauvaises herbes. De loin, la bande de couvert reste.
- `TownCrowdSim.cpp` ne change pas.
- `RefreshFieldView` appelle `SetFieldSole` (correspondance du § 4).

## 9. Tests à écrire avec la couche

1. **Pureté** : générer un chunk, le décharger, le régénérer après un remplacement d'entrée puis un retour à l'entrée d'origine. Les voxels doivent être identiques octet par octet.
2. **Priorité** : un cratère (`BrushOp` sphère) dans une sole labourée, puis 10 remplacements. Le cratère doit être identique et aucune colonne éditée ne doit être touchée.
3. **Réseau** : serveur dédié et deux clients, `VoxelAI.FieldViewLog 1` sur les trois. Les couples version → somme doivent être identiques. Une commande « somme de la couche » (CRC des 330 entrées) doit être égale sur les trois.
4. **Coût** : une sole entière salie d'un coup ne doit pas dépasser 2 ms de remaillage par image. Il faut la compter sur `stat VoxelTest`.
