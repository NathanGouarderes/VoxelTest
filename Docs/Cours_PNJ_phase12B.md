# Cours — phase 12B : l'effondrement

## 1. Le modèle mental, avec un exemple suivi

Un trou de 5,5 m s'ouvre au pied d'une petite maison. Que se passe-t-il, dans l'ordre ?

1. **Le trou** ôte des voxels, comme avant.
2. **La photo.** Le jeu note l'état du monde, et la donne à un autre fil. Le jeu continue.
3. **La décision.** Ce fil compare avant et après. Il trouve ce qui ne tient plus, et calcule **déjà** où seront les gravats.
4. **Le village.** La simulation apprend quelle maison est tombée, et qui était dessous.
5. **L'écriture.** Une seule ligne entre dans le journal du monde.
6. **L'image.** Quelques gros blocs tombent, dans la poussière. Quand elle retombe, les vrais gravats sont là.

Dans l'essai filmé, 37 881 voxels sont tombés et 37 881 ont été posés. La recherche a pris 0,3 seconde, hors du jeu.

L'idée à garder : **l'image suit la décision, jamais l'inverse.** Si les blocs animés décidaient où est le sol, chaque joueur aurait un autre monde, parce que la physique n'arrondit pas pareil partout.

## 2. Ce qui tombe : deux questions

**Est-ce encore relié au sol ?** Relié veut dire : un chemin de voxels pleins, face contre face.

**Est-ce assez porté ?** Un clocher tenu par un seul voxel est relié. Il ne doit pourtant pas flotter.

`Tient si Section × Résistance ≥ Volume au-dessus`

La résistance est une hauteur : « combien de mètres de matière un mètre carré peut-il porter ». Pierre 60, bois 40, terre 12, gravats 6.

Un seul balayage répond aux deux. On descend tranche par tranche. À chaque tranche, on connaît les groupes de matière reliés **par le haut**, et leur volume. Aucun appui : le groupe est détaché. Trop peu : il cède. La première question est donc un cas particulier de la seconde.

**Ce que cette règle ne voit pas.** Elle ignore les **bras de levier**. Un long balcon tenu d'un seul côté pèse, pour elle, autant qu'une tour du même volume. Une vraie poutre casserait. C'est une approximation choisie, pas un oubli.

## 3. Relier vite : l'arbre des représentants

Chaque groupe a un représentant. Pour savoir si deux cellules sont ensemble, on remonte de parent en parent, et on compare les représentants. Pour réunir deux groupes, on donne un représentant à l'autre.

Deux astuces rendent cela presque gratuit : le plus gros groupe garde sa place, et l'on raccourcit le chemin en passant. On appelle cette structure *union-find*. Une maison se juge en une douzaine de millisecondes, un cube plein de 12,8 m en moins de cent.

## 4. Une erreur qui a fait tomber un tiers de la ville

Première version : l'appui d'un mur prenait la plus faible des deux résistances, celle du mur et celle du sol dessous. Cela semblait prudent.

Le contrôle sur les vraies villes a répondu : **1 074 maisons sur 3 600 cédaient, sans que personne ne les touche.** Un mur de pierre posé sur la terre était jugé avec 12 au lieu de 60. Or la terre, elle, porte bien ce mur : elle est bien plus large.

La correction tient en une phrase : **chaque tranche se juge avec sa propre matière.** La terre sera jugée à son tour, une tranche plus bas, avec toute sa largeur.

La leçon : les essais sur de petites maisons inventées passaient. Seul un contrôle sur le vrai monde pouvait le voir.

## 5. Seulement ce que ce trou vient de détacher

Une enseigne peut flotter depuis toujours, à cause d'un détail du générateur. Sans précaution, la première attaque ferait pleuvoir le décor.

On fait donc le calcul **deux fois**, avant et après, et l'on ne garde que la différence. Le calcul d'avant n'est fait que si quelque chose cède : la plupart des trous n'en ont pas besoin.

## 6. À quelle finesse regarder

Un voxel fait 10 cm. Une falaise de 60 m en contient des centaines de millions. On change donc de loupe : 10 cm pour une maison ou un petit trou, 50 cm au-delà de 5 m, 2 m au-delà de 30 m, et alors seulement dans une bande autour du bord. Au plus quatre millions de cellules par recherche.

**Ce qui touche le bord de la boîte est tenu.** Une montagne creusée peut donc rester en l'air. Entre un oubli et un jeu gelé, on choisit l'oubli.

## 7. Les gravats

Chaque voxel tombe droit, puis le tas s'étale : une pente de plus de 35° glisse vers la case la plus basse. Tout est en entiers, dans un ordre fixe. **Un voxel tombé donne un voxel posé.** En vrai, des gravats prennent plus de place que le mur dont ils viennent ; on l'ignore.

Donner **la moitié** de l'excès à la voisine, pas tout : sinon deux cases se renverraient le même tas sans fin.

## 8. Une ligne, pas mille

Un effondrement entre dans le même journal que les trous, avec le même compteur : « résoudre à partir d'ici ». La ligne contient le numéro du premier trou, celui du dernier, le bâtiment, la version du calcul et une somme de contrôle.

- **Au réseau**, on envoie cette ligne seulement. Chaque joueur refait le calcul. Si sa somme diffère, le serveur lui envoie les voxels.
- **Dans la sauvegarde**, on garde aussi les voxels. Le jour où tu changeras l'algorithme, les vieux mondes ne bougeront pas.

Pourquoi garder les deux ? Le réseau veut être petit. La sauvegarde veut être vraie longtemps. Ce ne sont pas les mêmes besoins.

## 9. Qui est dessous

La simulation le calcule : son étage, la part couverte, la hauteur au-dessus de lui. **Jamais** le contact d'un bloc animé, sinon ta place dans la pièce dépendrait de la fluidité de ton écran.

Une maison qui tient encore un peu craque parfois, deux à six secondes avant de céder. Ceux qui sont éveillés et près de la porte sortent. Ceux qui dorment n'ont pas cette chance. Une maison sans plus aucun appui ne prévient pas : elle ne peut pas rester en l'air pendant qu'elle craque.

Un détail qui comptait : des gravats posés sur un plancher **qui a tenu** ne recouvrent pas celui qui est en dessous.

## 10. Cent bâtiments d'un coup

La recherche se fait sur d'autres fils. Le jeu, lui, n'a que 2 ms par image pour écrire. Il pose donc les bâtiments un par un, sur plusieurs images. Au-delà de 64 blocs en mouvement, ou à plus de 300 m, il pose les gravats directement, sous un nuage.

L'ordre d'affichage ne change rien au monde : les gravats sont déjà décidés, et chaque ligne écrit des valeurs absolues.

## 11. Ce qui a été vérifié

| Essai | Ce qu'il montre |
|---|---|
| `WhatStands` | une maison posée tient, un cube en l'air cède, ce qui touche le bord est tenu |
| `TooLittleSupport` | le seuil de la seconde règle, exact, sur quatre poteaux |
| `OnlyNewlyDetachedFalls` | une enseigne qui flottait déjà reste en place |
| `NothingLost` | autant de voxels posés que tombés, aucun gravat en l'air |
| `RubbleSpreads` | aucune pente de plus de 35° |
| `CollapseSameOnClients` | l'ordre des trous ne change rien, la somme est la même |
| `AFewBigPieces` | un à huit blocs, sans rien oublier |
| `HowDeep` | la hauteur au-dessus de quelqu'un, et le plafond qui a tenu |
| `Speed` | le temps d'une maison et d'un cube plein |
| `SaveKeepsVoxels` | la sauvegarde garde les voxels, et relit les anciens mondes |
| `CollapseStates` | intact, dangereux, inhabitable : les seuils exacts |
| `CollapseOrderFree` | douze maisons dans un sens ou dans l'autre : le même village vingt jours plus tard |
| `CollapseWhoIsUnder` | rien n'est tombé, personne n'est pris ; tout est couvert, tous le sont |
| `CrackingLetsSomeOut` | les craquements sauvent des gens le soir, presque personne la nuit |
| `RainFinishesWeakHouses` | la pluie achève une maison dangereuse |
| `SaveLoadInCollapse` | sauver en pleine chute donne la même suite |
| `CollapseChildHasNoWound` | aucun enfant mort ne porte de blessure |
| `AttackLeavesTheFallToVoxels` | personne n'est enseveli deux fois |
| `CollapseOffChangesNothing` | coupée, la partie ne change pas un octet |

Les neuf premiers tournent deux fois : sur ma version et sur la tienne.

**Mesures**, sans limite d'images par seconde

| Mesure | Résultat | Limite |
|---|---|---|
| Le monde d'origine | 27 495 bâtiments de 39 sites et 100 km² de relief : **rien ne tombe tout seul** | rien |
| Cent maisons : durée moyenne d'une image | +2,40 ms et +3,98 ms, dans deux villages | +4 ms |
| Cent maisons : écrire une chute | 1,58 ms au pire | 2 ms |
| Cent maisons : une image | **57 et 61 ms au pire** | 33 ms, **dépassée** |
| Trou de 200 m de rayon dans un champ | +1,08 ms, 38,5 ms au pire | aucun à-coup visible |

**Pourquoi la limite de 33 ms est dépassée.** Sur ce banc sans écran, une image dure déjà 28 à 31 ms sans aucune destruction : c'est le temps du fil de rendu, qui dessine le monde. Il ne reste que 2 à 5 ms de marge. Dans les quarante pires images, le fil du jeu, où tourne cette partie, passe de 10 à 18 ms ; le rendu monte à 40 ms.

**Ce que ces essais ne montrent pas.** Le réseau n'a pas encore été essayé avec deux machines éloignées. Les bras de levier sont ignorés. Aucun arbre n'est posé dans le jeu aujourd'hui : leur chute n'est donc pas faite.

### `Source/VoxelAIModule/Private/NpcLandSubsystem.cpp` (modifié)

Une chute dans le monde devient une chute dans le village : quels lieux, qui est dessous.

```diff
--- avant
+++ apres
@@ -7,4 +7,6 @@
 #include "Components/InstancedStaticMeshComponent.h"   // ChunckManager.h le nomme sans le declarer
 #include "ChunckManager.h"
+#include "Collapse/VoxelCollapseSubsystem.h"
+#include "NpcInside.h"
 #include "Clock/WorldClockSubsystem.h"
 #include "Settlement/FSettlementPlan.h"
@@ -385,4 +387,10 @@
 	// meme trou ne change rien, donc aucun risque a tout relire.
 	BrushHandle = M->OnBrushOpCommitted.AddUObject(this, &UNpcLandSubsystem::HandleBrushOp);
+	if (UVoxelCollapseSubsystem* Collapse = UVoxelCollapseSubsystem::Get(this))
+	{
+		Collapse->Manager();
+		CollapseHandle = Collapse->OnDecided.AddUObject(this, &UNpcLandSubsystem::HandleCollapse);
+	}
+	Village->Disaster.bVoxelsTell = CollapsesAreTold();
 	int32 Touched = 0;
 	for (const FVoxelEditEntry& Entry : M->EditJournal.Items) { Touched += ApplyOp(Entry.Op); }
@@ -413,4 +421,21 @@
 	if (!Clock || !Clock->IsReady()) { return; }
 	const FSimTime Target = Clock->GetSimTime();
+	// Phase 12B : un trou vient d'etre fait. La mort et l'etat des maisons sont a l'heure du trou, donc le temps attend la reponse.
+	Village->Disaster.bVoxelsTell = CollapsesAreTold();
+	if (UVoxelCollapseSubsystem* Collapse = Village->Disaster.bVoxelsTell ? UVoxelCollapseSubsystem::Get(this) : nullptr)
+	{
+		if (Village->YieldAsked.Num() > 0)
+		{
+			const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
+			for (const FLocationId L : Village->YieldAsked) { if (const int32 B = Inside ? Inside->BuildingOf(L) : INDEX_NONE; B > 0) { Collapse->Yield(B); } }
+			Village->YieldAsked.Reset();
+		}
+		if (!Collapse->IsDeciding()) { WaitSince = 0.0; }
+		else
+		{
+			if (WaitSince == 0.0) { WaitSince = FPlatformTime::Seconds(); }
+			if (FPlatformTime::Seconds() - WaitSince < 10.0) { return; }      // jamais plus de dix secondes : quelqu'un creuse sans cesse
+		}
+	}
 	if (Target <= Village->Now) { return; }                  // horloge reculee a la main : le village attend qu'elle le rejoigne
 
@@ -458,4 +483,5 @@
 	TArray<TPair<FLocationId, int32>> Missing;                   // les trous sont dans l'ordre : la derniere mesure d'un lieu est la plus grande
 	for (const FVoxelEditEntry& Entry : M->EditJournal.Items) { Trade->NoteHole(*this, Entry.Op, &Missing); }
+	AskOldStates();                                              // phase 12B
 	int32 Hurt = 0;
 	for (int32 k = Missing.Num() - 1; k >= 0; --k) { Hurt += NoteOldDamage(*Village, Missing[k].Key, Missing[k].Value) ? 1 : 0; }
@@ -465,4 +491,88 @@
 		UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %d batiments deja abimes par d'anciens trous"), Hurt);
 	}
+}
+
+bool UNpcLandSubsystem::CollapsesAreTold() const
+{
+	const UVoxelCollapseSubsystem* Collapse = UVoxelCollapseSubsystem::Get(this);
+	return Collapse && Collapse->IsOn();
+}
+
+// Phase 12B. Un batiment en voxels peut abriter plusieurs lieux de la simulation : une boutique et un logement.
+void UNpcLandSubsystem::PlacesOf(TConstArrayView<FCollapsePart> Parts, TArray<FSimFallen>& Out) const
+{
+	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
+	if (!Inside || !Village.IsValid()) { return; }
+	TMultiMap<int32, FLocationId> Places;
+	for (const FSimLocation& L : Village->Locations) { if (const int32 B = Inside->BuildingOf(L.Id); B > 0) { Places.Add(B, L.Id); } }
+	for (const FCollapsePart& P : Parts)
+	{
+		if (P.Ticket.Part == 0) { continue; }
+		TArray<FLocationId> Here;
+		Places.MultiFind(P.Ticket.Part, Here);
+		for (const FLocationId L : Here)
+		{
+			FSimFallen& F = Out.AddDefaulted_GetRef();
+			F.Place = L;
+			F.Missing = P.MissingPerMille;
+			F.Margin = P.MarginPerMille;
+			F.Roof = P.RoofPerMille;
+			F.bFell = P.Fallen > 0 ? 1 : 0;
+			F.Floors = (uint8)FMath::Clamp(P.Floors, 1, 4);
+			F.WarnSeconds = (uint8)P.WarnSeconds;
+			for (int32 k = 0; k < 4; ++k) { F.Under[k] = (int16)P.UnderPerMille[k]; F.DepthCm[k] = (int16)FMath::Min(P.DepthCm[k], 30000); }
+		}
+	}
+	Out.StableSort([](const FSimFallen& A, const FSimFallen& B) { return A.Place.Value < B.Place.Value; });
+}
+
+void UNpcLandSubsystem::HandleCollapse(const FCollapseNews& News)
+{
+	if (!Village.IsValid() || !DisasterOn(*Village)) { return; }
+	TArray<FSimFallen> Fallen;
+	PlacesOf(News.Parts, Fallen);
+	const FNpcId Author = News.bYield ? FNpcId() : LastStriker;
+	if (!News.bYield) { LastStriker = FNpcId(); }
+	if (Fallen.Num() == 0) { return; }
+	const double Start = FPlatformTime::Seconds();
+	const FAttackResult Hit = ApplyCollapse(*Village, Fallen, Author, News.bYield);
+	ReactionBatch = 0;
+	NoteVillageChanged();
+	UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %s : %d lieux changes, %d ensevelis, %d tues net, %d foyers sans toit, %d personnes sorties a temps depuis le debut (%.2f ms)"),
+		News.bYield ? TEXT("un batiment dangereux a cede") : TEXT("chutes apres un trou"), Hit.Buildings, Hit.Buried, Hit.Dead, Hit.Homes, Village->DisasterStats.GotOut, (FPlatformTime::Seconds() - Start) * 1000.0);
+}
+
+// Phase 12B. Les chutes d'une partie precedente sont dans les voxels, pas dans le village refait : on relit l'etat vrai des maisons.
+void UNpcLandSubsystem::AskOldStates()
+{
+	AChunckManager* M = Manager.Get();
+	UVoxelCollapseSubsystem* Collapse = UVoxelCollapseSubsystem::Get(this);
+	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
+	if (!M || !Collapse || !Collapse->IsOn() || !Inside || !M->SettlementPlan.IsValid()) { return; }
+	TSet<int32> Ours;
+	for (const FSimLocation& L : Village->Locations) { if (const int32 B = Inside->BuildingOf(L.Id); B > 0) { Ours.Add(B); } }
+	TArray<int32> Ids;
+	for (const FBuildingDesc& B : M->SettlementPlan->Buildings)
+	{
+		if (!Ours.Contains(B.Id)) { continue; }
+		const FIntPoint C = BuildingCenterXY(B);
+		const double Half = FVector2D(B.SizeXY).Size() * 0.5 + 10.0;
+		for (const FVoxelEditEntry& E : M->EditJournal.Items)
+		{
+			if (E.Op.MaterialId != 0 && E.Op.Type != EVoxelBrushType::Patch) { continue; }
+			if (FVector2D::Distance(FVector2D(E.Op.CenterVoxel.X, E.Op.CenterVoxel.Y), FVector2D(C)) <= E.Op.RadiusVoxels + Half) { Ids.Add(B.Id); break; }
+		}
+	}
+	Collapse->AskStates(MoveTemp(Ids), [Weak = TWeakObjectPtr<UNpcLandSubsystem>(this)](const TArray<FCollapsePart>& Parts)
+	{
+		UNpcLandSubsystem* Me = Weak.Get();
+		if (!Me || !Me->Village.IsValid()) { return; }
+		TArray<FSimFallen> States;
+		Me->PlacesOf(Parts, States);
+		int32 Hurt = 0;
+		for (const FSimFallen& F : States) { Hurt += NoteOldDamage(*Me->Village, F.Place, F.Missing, StateFromVoxels(Me->Village->Disaster, F.Margin, F.Roof)) ? 1 : 0; }
+		if (Hurt > 0) { Me->NoteVillageChanged(); }
+		UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %d batiments relus dans les voxels, %d etats corriges"), Parts.Num(), Hurt);
+	});
 }
 
@@ -542,5 +652,6 @@
 	A.RadiusCm = Op.RadiusVoxels * VoxCm;
 	A.Missing = MoveTemp(Missing);
-	A.Flags |= AttackFlag::Measured;                             // NoteHole a lu la forme exacte des batiments
+	A.Flags |= AttackFlag::Measured | (CollapsesAreTold() ? AttackFlag::Collapses : 0);
+	//                            // NoteHole a lu la forme exacte des batiments
 	if (const UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(GetWorld())) { Gather->WhereTheyStand(A.Gathered); }   // la ou on les voit, pas ailleurs
 	const FIntPoint Center(FMath::FloorToInt32(A.CenterCm.X / 100.0), FMath::FloorToInt32(A.CenterCm.Y / 100.0));
@@ -571,4 +682,5 @@
 	const FAttackResult Hit = ApplyAttack(*Village, A);
 	Village->PlayersNear = MoveTemp(Before);
+	if (A.Author.IsValid() && Hit.Dead == 0 && Hit.Homes == 0) { LastStriker = A.Author; }   // phase 12B : la chute dira s'il y a crime
 	ReactionBatch = 0;
 	NoteVillageChanged();
```

### `Source/VoxelAIModule/Public/NpcLandSubsystem.h` (modifié)

Ses déclarations.

```diff
--- avant
+++ apres
@@ -116,4 +116,12 @@
 	// Pose par Attack pendant qu'il creuse : l'evenement du terrain ne dit ni qui, ni avec quoi.
 	const FSimAttack* Striking = nullptr;
+	// Phase 12B : ce que les voxels disent d'une chute, traduit pour la simulation.
+	void HandleCollapse(const struct FCollapseNews& News);
+	void AskOldStates();
+	void PlacesOf(TConstArrayView<struct FCollapsePart> Parts, TArray<struct FSimFallen>& Out) const;
+	bool CollapsesAreTold() const;
+	FDelegateHandle CollapseHandle;
+	FNpcId LastStriker;                                          // l'auteur du lot en cours, si son crime n'est pas deja dans le registre
+	double WaitSince = 0.0;
 	int32 ReactionBatch = 0;                                 // tant qu'il reste des gens a faire choisir, l'heure du village attend
 	int32 ApplyOp(const FVoxelBrushOp& Op);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDisaster.cpp` (modifié)

`ApplyCollapse`, et l'attaque qui laisse la chute aux voxels.

```diff
--- avant
+++ apres
@@ -456,5 +456,5 @@
 
 	// ---------- Les batiments ----------
-	void DisHit(FSimWorld& World, int32 Index, FAttackResult& Out, int32 Known = -1, bool bOld = false)
+	void DisHit(FSimWorld& World, int32 Index, FAttackResult& Out, int32 Known = -1, bool bOld = false, EBuildState AtLeast = EBuildState::Intact)
 	{
 		const FDisasterRules& X = World.Disaster;
@@ -464,10 +464,11 @@
 		const int32 Old = bHad ? World.BuildStates[At].Missing : 0;
 		const int32 Missing = Known >= 0 ? FMath::Min(DisOne, Known) : MissingPerMille(World, World.Locations[Index], bHad ? World.BuildStates[At].Repaired : 0);
-		if (Missing <= Old) { return; }
+		const uint8 OldState = bHad ? World.BuildStates[At].State : 0;
+		if (Missing <= Old && (uint8)AtLeast <= OldState) { return; }
 		if (!bHad) { FSimBuildState New; New.Place = Id; World.BuildStates.Insert(New, At); }
 		FSimBuildState& B = World.BuildStates[At];
-		const EBuildState Now = BuildStateOf(X, Missing);
+		const EBuildState Now = (EBuildState)FMath::Max3((uint8)BuildStateOf(X, Missing), (uint8)AtLeast, OldState);
 		const bool bWasUsable = B.State < (uint8)EBuildState::Uninhabitable;
-		B.Missing = (uint16)Missing;
+		B.Missing = (uint16)FMath::Max(Missing, Old);
 		B.State = (uint8)Now;
 		B.ReadyDay = Now >= EBuildState::Damaged ? DisToday(World) + X.RepairDays + Missing * X.RepairDaysPerMille / DisOne : 0;
@@ -475,5 +476,5 @@
 		++Out.Buildings;
 		// Ce qui etait dedans : la part de ce qui tenait encore debout. L'argent, en metal, reste sous les pierres.
-		if (!bOld) { BreakStock(World, Id, (Missing - Old) * DisOne / FMath::Max(1, DisOne - Old)); }   // un vieux trou a deja casse ce qu'il devait casser
+		if (!bOld && Missing > Old) { BreakStock(World, Id, (Missing - Old) * DisOne / FMath::Max(1, DisOne - Old)); }   // un vieux trou a deja casse ce qu'il devait casser
 		if (Now >= EBuildState::Uninhabitable && World.Locations[Index].Kind == ELocationKind::House)
 		{
@@ -483,5 +484,5 @@
 	}
 
-	void DisBury(FSimWorld& World, FNpcId Npc, FLocationId Building, bool bDead, EWoundSeverity Severity, uint32 Crater)
+	void DisBury(FSimWorld& World, FNpcId Npc, FLocationId Building, bool bDead, EWoundSeverity Severity, uint32 Crater, int32 Depth = 0)
 	{
 		const FDisasterRules& X = World.Disaster;
@@ -492,5 +493,5 @@
 		B.Building = Building;
 		B.SinceMinute = DisMinute(World);
-		B.DepthCm = (uint16)(X.DepthMinCm + DisDraw(World, 5, Npc.Value, Crater, X.DepthMaxCm - X.DepthMinCm));
+		B.DepthCm = (uint16)(Depth > 0 ? FMath::Clamp(Depth, X.DepthMinCm / 2, 1000) : X.DepthMinCm + DisDraw(World, 5, Npc.Value, Crater, X.DepthMaxCm - X.DepthMinCm));
 		B.NeedLitres = (int32)B.DepthCm * X.LitresPerMetre / 100;
 		B.Severity = (uint8)Severity;
@@ -654,10 +655,15 @@
 }
 
-bool NoteOldDamage(FSimWorld& World, FLocationId Place, int32 MissingPerMille)
+EBuildState StateFromVoxels(const FDisasterRules& X, int32 Margin, int32 Roof)
+{
+	return Roof >= X.RoofOpenFrom ? EBuildState::Uninhabitable : Margin < X.DangerousMargin ? EBuildState::Dangerous : EBuildState::Intact;
+}
+
+bool NoteOldDamage(FSimWorld& World, FLocationId Place, int32 MissingPerMille, EBuildState AtLeast)
 {
 	const int32 Index = World.Locations.IndexOfByPredicate([Place](const FSimLocation& L) { return L.Id == Place; });
-	if (!DisasterOn(World) || !World.Locations.IsValidIndex(Index) || !DisIsBuilding(World, World.Locations[Index]) || MissingPerMille <= 0) { return false; }
+	if (!DisasterOn(World) || !World.Locations.IsValidIndex(Index) || !DisIsBuilding(World, World.Locations[Index]) || (MissingPerMille <= 0 && AtLeast == EBuildState::Intact)) { return false; }
 	FAttackResult Out;
-	DisHit(World, Index, Out, MissingPerMille, true);
+	DisHit(World, Index, Out, MissingPerMille, true, AtLeast);
 	return Out.Buildings > 0;
 }
@@ -828,5 +834,5 @@
 		const FSimBuildState* B = V.Building.IsValid() ? FindBuildState(World, V.Building) : nullptr;
 		const bool bFell = B && B->State >= (uint8)EBuildState::Uninhabitable;
-		const bool bUnder = bFell && DisDraw(World, 4, V.Npc.Value, Key) < (int32)B->Missing * X.BuryPerMille / DisOne;
+		const bool bUnder = bFell && !(A.Flags & AttackFlag::Collapses) && DisDraw(World, 4, V.Npc.Value, Key) < (int32)B->Missing * X.BuryPerMille / DisOne;
 		const bool bDead = V.Row == 0 || (V.Row == 1 && DisDraw(World, 2, V.Npc.Value, Key) < X.GraveDies);
 		const EWoundSeverity Severity = V.Row == 1 ? EWoundSeverity::Grave
@@ -883,4 +889,93 @@
 		const FNpcRecord* R = World.FindNpc(Q.Npc);
 		if (R && R->State.bAlive && !FindBuried(World, Q.Npc)) { World.PendingReactions.Add(Q); ++Out.Reacting; }
+	}
+	return Out;
+}
+
+// Phase 12B. L'heure est celle de l'attaque : le jeu retient le village pendant la recherche.
+FAttackResult ApplyCollapse(FSimWorld& World, TConstArrayView<FSimFallen> Fallen, FNpcId Author, bool bAlarm)
+{
+	FAttackResult Out;
+	if (!DisasterOn(World)) { return Out; }
+	const FDisasterRules& X = World.Disaster;
+	TArray<const FSimFallen*> Sorted;                            // l'ordre des morceaux ne change rien
+	for (const FSimFallen& F : Fallen) { Sorted.Add(&F); }
+	Sorted.StableSort([](const FSimFallen& A, const FSimFallen& B) { return A.Place.Value < B.Place.Value; });
+	FNpcId FirstDead;
+	FLocationId Where;
+	for (const FSimFallen* F : Sorted)
+	{
+		const int32 Index = (int32)F->Place.Value - 1;
+		if (!World.Locations.IsValidIndex(Index) || !DisIsBuilding(World, World.Locations[Index])) { continue; }
+		if (!Where.IsValid()) { Where = F->Place; }
+		// Qui est la ? Avant de changer l'etat : apres, ils auront deja un autre toit.
+		TArray<FNpcId> In;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FSimLocation* L = IsSimulatedNpc(R) && !FindBuried(World, R.Identity.Id) ? DisInside(World, R) : nullptr;
+			if (L && L->Id == F->Place) { In.Add(R.Identity.Id); }
+		}
+		DisHit(World, Index, Out, F->Missing, false, StateFromVoxels(X, F->Margin, F->Roof));
+		if (!F->bFell) { continue; }
+		const uint32 Key = (uint32)SimSeed::Combine((uint64)World.Now, (uint64)F->Place.Value);
+		for (const FNpcId Id : In)
+		{
+			const FNpcRecord* R = World.FindNpc(Id);
+			if (!R || !R->State.bAlive) { continue; }
+			// L'etage : en haut pour dormir, sinon ou il veut.
+			const int32 Floors = FMath::Clamp<int32>(F->Floors, 1, 4);
+			const bool bSleeps = R->State.Activity.Type == ENpcActivity::Sleep;
+			const int32 Floor = Floors == 1 ? 0 : bSleeps ? Floors - 1 : DisDraw(World, 30, Id.Value, Key, Floors - 1);
+			if (F->WarnSeconds > 0 && !bSleeps)
+			{
+				const int32 Age = R->GetAgeYears(World.Now), Pace = Age < 8 || Age > 65 ? X.StepCmPerSecond / 2 : X.StepCmPerSecond;
+				if (DisDraw(World, 31, Id.Value, Key, X.ExitCm) + Floor * X.StairsCm <= F->WarnSeconds * Pace) { ++World.DisasterStats.GotOut; continue; }
+			}
+			if (DisDraw(World, 32, Id.Value, Key) >= F->Under[Floor]) { continue; }
+			const int32 Depth = FMath::Max<int32>(1, F->DepthCm[Floor]);
+			// Sous plus d'un metre, une fois sur dix, c'est fini tout de suite ; trois fois sur dix sous trois metres.
+			const bool bDead = DisDraw(World, 33, Id.Value, Key) < FMath::Clamp(Depth, 0, 300);
+			const EWoundSeverity Severity = DisDraw(World, 34, Id.Value, Key) < 400 ? EWoundSeverity::Strong : EWoundSeverity::None;
+			if (bDead)
+			{
+				if (!FirstDead.IsValid()) { FirstDead = Id; }
+				++Out.Dead;
+				KillNpc(World, Id, EChronicleType::Disaster, false);
+				DisBury(World, Id, F->Place, true, EWoundSeverity::None, Key, Depth);
+				continue;
+			}
+			++Out.Buried;
+			DisBury(World, Id, F->Place, false, Severity, Key, Depth);
+		}
+		if (!bAlarm) { continue; }
+		// Personne ne l'attendait : ceux qui sont pres ont peur, comme d'un petit trou.
+		const FIntPoint Center = DisAt(World.Locations[Index]);
+		const int32 Zone = 15 + X.SightMeters;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R) || FindBuried(World, R.Identity.Id)) { continue; }
+			const int64 Sq = DisSq(NpcPositionMeters(World, R, World.Now), Center);
+			if (Sq > (int64)Zone * Zone) { continue; }
+			FSimPendingReaction Q;
+			Q.Npc = R.Identity.Id;
+			Q.X = Center.X; Q.Y = Center.Y;
+			Q.RadiusM = 5;
+			Q.Fear = FMath::Clamp((int32)(1100 - 850 * DisISqrt(Sq) / Zone), 200, 1100);
+			Q.Author = Author;
+			World.PendingReactions.Add(Q);
+			++Out.Reacting;
+		}
+	}
+	World.DisasterStats.Dead += Out.Dead;
+	World.DisasterStats.Buried += Out.Buried;
+	if (Author.IsValid() && (Out.Dead > 0 || Out.Homes > 0))
+	{
+		FSimCrime Crime;
+		Crime.Author = Author;
+		Crime.Victim = FirstDead;
+		Crime.Amount = Out.Dead;
+		Crime.Kind = (uint8)ECrimeKind::Disaster;
+		Crime.Where = Where;
+		FCrimeTruth::Record(World, Crime);
 	}
 	return Out;
@@ -1159,4 +1254,24 @@
 	}
 
+	// Phase 12B. La pluie et les crues achevent un batiment dangereux. Avec des voxels, le jeu dira ce qui tombe ; sinon, on l'estime.
+	if (World.Weather.IsValid() && (World.Weather->DayAt(Today).RainMm >= X.YieldRainMm || World.Weather->DayAt(Today).FloodDm > 0))
+	{
+		TArray<FSimFallen> Yield;
+		for (const FSimBuildState& B : World.BuildStates)
+		{
+			if (B.State != (uint8)EBuildState::Dangerous || DisDraw(World, 35, B.Place.Value, (uint64)Today) >= X.YieldPerMille) { continue; }
+			++World.DisasterStats.Yielded;
+			if (X.bVoxelsTell) { World.YieldAsked.AddUnique(B.Place); continue; }
+			FSimFallen& F = Yield.AddDefaulted_GetRef();
+			F.Place = B.Place;
+			F.Missing = FMath::Max<int32>(B.Missing, X.YieldMissing);
+			F.bFell = 1;
+			F.WarnSeconds = (uint8)(DisDraw(World, 36, B.Place.Value, (uint64)Today) < 400 ? 2 + DisDraw(World, 37, B.Place.Value, (uint64)Today, 4) : 0);
+			F.Under[0] = (int16)FMath::Min(1000, F.Missing * X.BuryPerMille / DisOne);
+			F.DepthCm[0] = (int16)((X.DepthMinCm + X.DepthMaxCm) / 2);
+		}
+		if (Yield.Num() > 0) { ApplyCollapse(World, Yield, FNpcId(), true); }
+	}
+
 	// Plus de blesses que de soins : le guerisseur choisit, et ce choix se voit.
 	const bool bBlasted = World.Injuries.ContainsByPredicate([](const FSimInjury& I) { return I.Weapon == (uint8)EFightWeapon::Blast || I.Weapon == (uint8)EFightWeapon::Rubble; });
@@ -1260,5 +1375,5 @@
 	int32 States[(int32)EBuildState::Count] = {};
 	for (const FSimBuildState& B : World.BuildStates) { ++States[B.State]; }
-	Text += FString::Printf(TEXT("\n  Trous : %d. Batiments : %d abimes, %d dangereux, %d inhabitables, %d detruits."), World.Craters.Num(), States[1], States[2], States[3], States[4]);
+	Text += FString::Printf(TEXT("\n  Trous : %d. Batiments : %d abimes, %d dangereux, %d inhabitables, %d detruits ; %d ont cede sous la pluie, %d personnes sorties pendant les craquements."), World.Craters.Num(), States[1], States[2], States[3], States[4], S.Yielded, S.GotOut);
 	for (const FString* Story : { &S.Parent, &S.False, &S.Freeing }) { if (!Story->IsEmpty()) { Text += TEXT("\n  ") + *Story; } }
 	return Text;
```

### `Source/VoxelAISimulationModule/Private/Test/SimCollapseTest.cpp` (nouveau fichier)

Les dix essais côté village.

```diff
--- avant
+++ apres
@@ -0,0 +1,257 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimTown.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 12B, cote village : ce que la chute d'un batiment fait aux gens. Noms prefixes "FalTest".
+namespace
+{
+	void FalTestWorld(FSimWorld& World, uint64 Seed, bool bOn = true)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
+		Config.Realm.bCourts = false;
+		Config.Disaster.bEnabled = bOn;
+		CreateSimWorld(World, P, FSimRules(), 143, Config);
+		EnableDailyLife(World);
+		AdvanceSimTo(World, World.Now + 5 * SimTime::Day);
+	}
+	void FalTestHour(FSimWorld& World, int32 Hour) { AdvanceSimTo(World, NextTimeOfDay(World.Now, Hour * SimTime::Hour)); }
+	TArray<uint8> FalTestSave(const FSimWorld& World) { TArray<uint8> Out; FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); return Out; }
+	bool FalTestOk(FAutomationTestBase& T, const FSimWorld& World, const TCHAR* When)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		return T.TestTrue(FString::Printf(TEXT("%s : monde coherent %s"), When, *Error), bOk);
+	}
+	/** Les premieres maisons habitees. */
+	TArray<FLocationId> FalTestHouses(const FSimWorld& World, int32 Max)
+	{
+		TArray<FLocationId> Out;
+		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0 && Out.Num() < Max) { Out.Add(L.Id); } }
+		return Out;
+	}
+	FSimFallen FalTestFall(FLocationId Place, int32 Under, int32 DepthCm, int32 Warn = 0)
+	{
+		FSimFallen F;
+		F.Place = Place;
+		F.Missing = 900;
+		F.bFell = 1;
+		F.Floors = 2;
+		F.WarnSeconds = (uint8)Warn;
+		for (int32 k = 0; k < 4; ++k) { F.Under[k] = (int16)Under; F.DepthCm[k] = (int16)DepthCm; }
+		return F;
+	}
+	int32 FalTestAlive(const FSimWorld& World) { int32 N = 0; for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; } return N; }
+}
+
+#define FAL_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Disaster." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+
+FAL_TEST(FFalTestStates, "CollapseStates")
+bool FFalTestStates::RunTest(const FString&)
+{
+	const FDisasterRules X;
+	TestTrue(TEXT("bien tenu, toit ferme : rien"), StateFromVoxels(X, 5000, 0) == EBuildState::Intact);
+	TestTrue(TEXT("juste a la limite : rien"), StateFromVoxels(X, X.DangerousMargin, 0) == EBuildState::Intact);
+	TestTrue(TEXT("a peine tenu : dangereux"), StateFromVoxels(X, X.DangerousMargin - 1, 0) == EBuildState::Dangerous);
+	TestTrue(TEXT("toit ouvert : inhabitable"), StateFromVoxels(X, 5000, X.RoofOpenFrom) == EBuildState::Uninhabitable);
+	TestTrue(TEXT("les deux : le pire des deux"), StateFromVoxels(X, 1000, X.RoofOpenFrom) == EBuildState::Uninhabitable);
+	return true;
+}
+
+FAL_TEST(FFalTestOrder, "CollapseOrderFree")
+bool FFalTestOrder::RunTest(const FString&)
+{
+	TArray<uint8> Saves[2];
+	for (int32 Way = 0; Way < 2; ++Way)
+	{
+		FSimWorld World;
+		FalTestWorld(World, 7601);
+		FalTestHour(World, 23);
+		TArray<FSimFallen> Falls;
+		for (const FLocationId Id : FalTestHouses(World, 12)) { Falls.Add(FalTestFall(Id, 600, 150, Id.Value % 3 == 0 ? 4 : 0)); }
+		if (Way == 1) { Algo::Reverse(Falls); }
+		const FAttackResult R = ApplyCollapse(World, Falls, FNpcId(), true);
+		TestTrue(TEXT("l'essai a bien enseveli du monde"), R.Buried > 0);
+		AdvanceSimTo(World, World.Now + 20 * SimTime::Day);
+		Saves[Way] = FalTestSave(World);
+	}
+	TestTrue(TEXT("douze chutes, dans un sens ou dans l'autre : le meme village vingt jours plus tard"), Saves[0] == Saves[1]);
+	return true;
+}
+
+FAL_TEST(FFalTestUnder, "CollapseWhoIsUnder")
+bool FFalTestUnder::RunTest(const FString&)
+{
+	// Rien n'est tombe : l'etat change, personne n'est touche.
+	FSimWorld World;
+	FalTestWorld(World, 7602);
+	FalTestHour(World, 23);
+	const TArray<FLocationId> Houses = FalTestHouses(World, 10);
+	const int32 Before = FalTestAlive(World);
+	TArray<FSimFallen> Falls;
+	for (const FLocationId Id : Houses) { Falls.Add(FalTestFall(Id, 1000, 100)); Falls.Last().bFell = 0; }
+	FAttackResult R = ApplyCollapse(World, Falls, FNpcId(), false);
+	TestEqual(TEXT("rien n'est tombe : personne dessous"), R.Buried + R.Dead, 0);
+	TestEqual(TEXT("ni mort"), FalTestAlive(World), Before);
+
+	// Aucun gravat la ou ils sont : personne non plus.
+	FSimWorld Dry;
+	FalTestWorld(Dry, 7602);
+	FalTestHour(Dry, 23);
+	for (FSimFallen& F : Falls) { F.bFell = 1; for (int32 k = 0; k < 4; ++k) { F.Under[k] = 0; } }
+	R = ApplyCollapse(Dry, Falls, FNpcId(), false);
+	TestEqual(TEXT("tombe a cote : personne dessous"), R.Buried + R.Dead, 0);
+
+	// Tout est couvert : tous ceux qui dorment la sont dessous. Plus c'est haut, plus on en meurt.
+	int32 Dead[2] = {}, All[2] = {};
+	for (int32 Way = 0; Way < 2; ++Way)
+	{
+		FSimWorld Full;
+		FalTestWorld(Full, 7602);
+		FalTestHour(Full, 23);
+		TArray<FSimFallen> F2;
+		for (const FLocationId Id : FalTestHouses(Full, 60)) { F2.Add(FalTestFall(Id, 1000, Way == 0 ? 40 : 300)); }
+		R = ApplyCollapse(Full, F2, FNpcId(), false);
+		Dead[Way] = R.Dead;
+		All[Way] = R.Dead + R.Buried;
+		TestEqual(TEXT("chacun est mort ou enseveli, jamais les deux ni aucun"), Full.BuriedPeople.Num(), All[Way]);
+		FalTestOk(*this, Full, TEXT("soixante maisons"));
+	}
+	TestEqual(TEXT("les memes gens dessous dans les deux cas"), All[0], All[1]);
+	TestTrue(FString::Printf(TEXT("40 cm : %d morts net sur %d ; 300 cm : %d"), Dead[0], All[0], Dead[1]), Dead[1] > Dead[0] && Dead[1] < All[1]);
+	return true;
+}
+
+FAL_TEST(FFalTestWarn, "CrackingLetsSomeOut")
+bool FFalTestWarn::RunTest(const FString&)
+{
+	int32 Out[2] = {}, Asleep = 0;
+	for (int32 Way = 0; Way < 2; ++Way)
+	{
+		FSimWorld World;
+		FalTestWorld(World, 7603);
+		FalTestHour(World, Way == 0 ? 19 : 2);                    // a table, puis au lit
+		TArray<FSimFallen> Falls;
+		for (const FLocationId Id : FalTestHouses(World, 80)) { Falls.Add(FalTestFall(Id, 1000, 120, 6)); }
+		const FAttackResult R = ApplyCollapse(World, Falls, FNpcId(), false);
+		Out[Way] = World.DisasterStats.GotOut;
+		if (Way == 0) { TestTrue(FString::Printf(TEXT("eveilles : %d sortis, %d dessous"), Out[0], R.Buried + R.Dead), Out[0] > 0 && R.Buried + R.Dead > 0); }
+		else { for (const FNpcRecord& N : World.Population) { Asleep += IsSimulatedNpc(N) && N.State.Activity.Type == ENpcActivity::Sleep ? 1 : 0; } }
+	}
+	TestTrue(FString::Printf(TEXT("la nuit, presque personne n'entend craquer : %d sortis"), Out[1]), Out[1] < Out[0]);
+	return true;
+}
+
+FAL_TEST(FFalTestRain, "RainFinishesWeakHouses")
+bool FFalTestRain::RunTest(const FString&)
+{
+	for (const bool bVoxels : { false, true })
+	{
+		FSimWorld World;
+		FalTestWorld(World, 7604);
+		World.Disaster.bVoxelsTell = bVoxels;
+		World.Disaster.YieldPerMille = 100;                        // dix fois plus vite : l'essai dure moins longtemps
+		TArray<FSimFallen> Weak;
+		for (const FLocationId Id : FalTestHouses(World, 40)) { FSimFallen& F = Weak.AddDefaulted_GetRef(); F.Place = Id; F.Missing = 100; F.Margin = 1200; }
+		ApplyCollapse(World, Weak, FNpcId(), false);
+		int32 Dangerous = 0;
+		for (const FSimBuildState& B : World.BuildStates) { Dangerous += B.State == (uint8)EBuildState::Dangerous; }
+		TestEqual(TEXT("quarante maisons a peine tenues"), Dangerous, 40);
+		AdvanceSimTo(World, World.Now + 15 * SimTime::Day);
+		if (bVoxels) { TestEqual(TEXT("avec des voxels : on demande, on n'invente pas"), World.YieldAsked.Num() > 0, World.DisasterStats.Yielded > 0); TestEqual(TEXT("et personne n'est enseveli d'avance"), World.DisasterStats.Buried + World.DisasterStats.Dead, 0); }
+		TestTrue(FString::Printf(TEXT("%s : %d ont cede"), bVoxels ? TEXT("voxels") : TEXT("sans voxels"), World.DisasterStats.Yielded), World.DisasterStats.Yielded > 0);
+		FalTestOk(*this, World, TEXT("apres la pluie"));
+	}
+	return true;
+}
+
+FAL_TEST(FFalTestSave, "SaveLoadInCollapse")
+bool FFalTestSave::RunTest(const FString&)
+{
+	FSimWorld World, Back;
+	FalTestWorld(World, 7605);
+	FalTestHour(World, 22);
+	TArray<FSimFallen> Falls;
+	for (const FLocationId Id : FalTestHouses(World, 15)) { Falls.Add(FalTestFall(Id, 700, 160, 3)); }
+	ApplyCollapse(World, Falls, FNpcId(), true);
+	TestTrue(TEXT("des gens dessous, et des gens qui n'ont pas encore choisi"), World.BuriedPeople.Num() > 0 && World.PendingReactions.Num() > 0);
+	const TArray<uint8> Mid = FalTestSave(World);
+	FalTestWorld(Back, 7605);
+	{ FMemoryReader R(Mid, true); if (!TestTrue(TEXT("charger"), SerializeSimWorld(R, Back))) { return false; } }
+	TestTrue(TEXT("relu, c'est le meme"), Mid == FalTestSave(Back));
+	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
+	AdvanceSimTo(Back, Back.Now + 40 * SimTime::Day);
+	TestTrue(TEXT("quarante jours plus tard aussi"), FalTestSave(World) == FalTestSave(Back));
+	return FalTestOk(*this, World, TEXT("apres"));
+}
+
+FAL_TEST(FFalTestChild, "CollapseChildHasNoWound")
+bool FFalTestChild::RunTest(const FString&)
+{
+	FSimWorld World;
+	FalTestWorld(World, 7606);
+	FalTestHour(World, 23);
+	TArray<FSimFallen> Falls;
+	for (const FLocationId Id : FalTestHouses(World, 143)) { Falls.Add(FalTestFall(Id, 1000, 300)); }
+	ApplyCollapse(World, Falls, FNpcId(), false);
+	int32 Children = 0;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (R.State.bAlive || R.State.DeathTime != World.Now || R.GetAgeYears(R.State.DeathTime) >= 16) { continue; }
+		++Children;
+		TestFalse(TEXT("un enfant mort n'a aucune blessure"), World.Injuries.ContainsByPredicate([&R](const FSimInjury& I) { return I.Npc == R.Identity.Id; }));
+	}
+	TestTrue(TEXT("l'essai a bien vu ce cas"), Children > 0);
+	return FalTestOk(*this, World, TEXT("apres"));
+}
+
+FAL_TEST(FFalTestOff, "CollapseOffChangesNothing")
+bool FFalTestOff::RunTest(const FString&)
+{
+	FSimWorld World;
+	FalTestWorld(World, 7607, false);
+	const TArray<uint8> Before = FalTestSave(World);
+	TArray<FSimFallen> Falls;
+	for (const FLocationId Id : FalTestHouses(World, 10)) { Falls.Add(FalTestFall(Id, 1000, 200)); }
+	ApplyCollapse(World, Falls, FNpcId(), true);
+	TestTrue(TEXT("partie coupee : pas un octet"), Before == FalTestSave(World));
+	return true;
+}
+
+FAL_TEST(FFalTestDoor, "AttackLeavesTheFallToVoxels")
+bool FFalTestDoor::RunTest(const FString&)
+{
+	// Avec des voxels, l'attaque tue ce qu'elle touche, et n'ensevelit personne : la chute le dira, une seule fois.
+	int32 Buried[2] = {}, Dead[2] = {};
+	for (int32 Way = 0; Way < 2; ++Way)
+	{
+		FSimWorld World;
+		FalTestWorld(World, 7608);
+		FalTestHour(World, 23);
+		const FSimLocation& L = World.Locations[(int32)FalTestHouses(World, 30).Last().Value - 1];
+		FSimAttack A;
+		A.CenterCm = FInt64Vector((int64)L.PositionMeters.X * 100, (int64)L.PositionMeters.Y * 100, (int64)L.PositionMeters.Z * 100 + 100);
+		A.RadiusCm = 2500;
+		if (Way == 1) { A.Flags = AttackFlag::Collapses; }
+		const FAttackResult R = ApplyAttack(World, A);
+		Buried[Way] = R.Buried;
+		Dead[Way] = R.Dead;
+	}
+	TestTrue(TEXT("sans voxels, l'attaque ensevelit"), Buried[0] > 0);
+	TestEqual(TEXT("avec, elle attend la chute"), Buried[1], 0);
+	TestTrue(TEXT("les victimes directes restent"), Dead[1] > 0);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Sim/SimDisaster.h` (modifié)

Craquements, chute mesurée, état lu dans les voxels.

```diff
--- avant
+++ apres
@@ -43,5 +43,20 @@
 	TArray<TPair<FLocationId, FIntPoint>> Gathered;
 };
-namespace AttackFlag { enum : uint8 { Masked = 1, OnlyHole = 2, Measured = 4 }; }   // OnlyHole : la terre seule, personne n'est touche. Measured : voir FSimAttack::Missing
+namespace AttackFlag { enum : uint8 { Masked = 1, OnlyHole = 2, Measured = 4, Collapses = 8 }; }   // Collapses : la chute sera dite par ApplyCollapse, on n'ensevelit personne ici   // OnlyHole : la terre seule, personne n'est touche. Measured : voir FSimAttack::Missing
+
+// ---------- Phase 12B : ce qui est tombe ----------
+/** Un batiment apres une chute, lu dans les voxels par le jeu. Quatre etages au plus. Des entiers seulement. */
+struct FSimFallen
+{
+	FLocationId Place;
+	int32 Missing = 0;                   // pour mille, trou et chute ensemble
+	int32 Margin = MAX_int32;            // appui / besoin du point le plus faible encore debout
+	int32 Roof = 0;                      // pour mille du toit parti
+	uint8 Floors = 1;
+	uint8 WarnSeconds = 0;               // il a craque avant de ceder : 0, ou 2 a 6
+	uint8 bFell = 0;                     // quelque chose est tombe ; sinon, seulement un etat
+	int16 Under[4] = {};                 // par etage : part de la surface couverte, pour mille
+	int16 DepthCm[4] = {};               // et hauteur moyenne de gravats au-dessus de celui qui s'y trouve
+};
 
 struct FAttackResult
@@ -130,4 +145,12 @@
 	int32 WorkHalfCm[3] = { 600, 500, 600 };
 	int32 DamagedFrom = 20, UninhabitableFrom = 300, DestroyedFrom = 700;
+	int32 DangerousMargin = 1500;        // phase 12B : moins de 1,5 fois l'appui necessaire
+	int32 RoofOpenFrom = 150;            // un toit ouvert : inhabitable
+	int32 YieldPerMille = 10;            // par jour de pluie ou de crue, un batiment dangereux cede
+	int32 YieldRainMm = 5;
+	int32 YieldMissing = 500;            // sans voxels pour le dire (banc, village jamais visite)
+	bool  bVoxelsTell = false;           // le jeu le met : c'est lui qui dit ce qui tombe
+	int32 StepCmPerSecond = 150;         // pour sortir pendant les craquements
+	int32 ExitCm = 900, StairsCm = 450;  // le plus long chemin jusqu'a la porte, et par etage
 	int32 RepairDays = 20, RepairDaysPerMille = 250;   // avant la phase 12D : un batiment se repare avec le temps
 	// ---------- Ensevelis ----------
@@ -157,4 +180,5 @@
 {
 	int32 Attacks = 0, Dead = 0, Buried = 0, Freed = 0, DiedUnder = 0, Missing = 0, Contagion = 0, Calmed = 0;
+	int32 Yielded = 0, GotOut = 0;       // phase 12B
 	int32 FalseAlarms = 0, FalseFled = 0, Recognised = 0, Wrong = 0, WrongPlace = 0, Untreated = 0, Trampled = 0;
 	int32 Reactions[(int32)EReaction::Count] = {}, FreeingHours = 0;
@@ -175,6 +199,11 @@
 /** LA porte. Ordre : trou, victimes, batiments, ensevelis, temoins, peur. Une seule transaction. */
 VOXELAISIMULATIONMODULE_API FAttackResult ApplyAttack(FSimWorld& World, const FSimAttack& Attack);
+/** Phase 12B. Ce qui vient de tomber : l'etat des batiments, et qui est dessous. Jamais par le contact d'un morceau anime.
+ *  bAlarm : personne n'avait encore eu peur (un batiment qui cede tout seul). */
+VOXELAISIMULATIONMODULE_API FAttackResult ApplyCollapse(FSimWorld& World, TConstArrayView<FSimFallen> Fallen, FNpcId Author, bool bAlarm);
 /** Un degat ancien, d'avant ce village : le batiment prend son etat, ceux qui y vivaient ont deja un hote. Ni victime, ni perte, ni peur. Vrai si l'etat change. */
-VOXELAISIMULATIONMODULE_API bool NoteOldDamage(FSimWorld& World, FLocationId Place, int32 MissingPerMille);
+VOXELAISIMULATIONMODULE_API bool NoteOldDamage(FSimWorld& World, FLocationId Place, int32 MissingPerMille, EBuildState AtLeast = EBuildState::Intact);
+/** Ce que vaut un batiment lu dans les voxels, au-dela de la matiere qui manque : toit ouvert, appui trop faible. */
+VOXELAISIMULATIONMODULE_API EBuildState StateFromVoxels(const FDisasterRules& Rules, int32 Margin, int32 Roof);
 /** Fait choisir au plus Max personnes. AdvanceSimTo les fait toutes choisir d'abord : etaler ne change aucun resultat. Rend ce qui reste. */
 VOXELAISIMULATIONMODULE_API int32 PumpReactions(FSimWorld& World, int32 Max = MAX_int32);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Une donnée de passage, jamais sauvée.

```diff
--- avant
+++ apres
@@ -402,4 +402,5 @@
 	uint32                       LastCrater = 0;
 	TArray<FSimBuildState>       BuildStates;       // tries par lieu ; intacts jamais touches : absents
+	TArray<FLocationId>          YieldAsked;        // jamais sauvegarde : phase 12B, le jeu doit dire ce qui tombe
 	TArray<FSimBuried>           BuriedPeople;      // tries par personne
 	TArray<FSimBody>             Bodies;
```

### `Source/VoxelModule/Private/Collapse/ChunckManagerCollapse.cpp` (nouveau fichier)

Les nouvelles fonctions du gestionnaire, dans un fichier à part.

```diff
--- avant
+++ apres
@@ -0,0 +1,88 @@
+#include "ChunckManager.h"
+#include "VoxelWorld.h"
+#include "Collapse/CollapseResolve.h"
+
+static_assert(sizeof(FVoxelMaterial) == 1, "ApplyColumn ecrit un octet par voxel");
+
+bool AChunckManager::ApplyPatchOp(TArray<FVoxelDataStructure>& Voxels, FIntVector ChunkCoord, int32 LOD, int32 ChunkSize, const FVoxelBrushOp& Op)
+{
+	const int32 Step = 1 << LOD, Sub = ChunkSize >> LOD;
+	if (!Op.Patch.IsValid() || Voxels.Num() != Sub * Sub * Sub) { return false; }
+	const FVoxelPatch& P = *Op.Patch;
+	const FIntVector O = ChunkCoord * ChunkSize;
+	if (P.Min.X > O.X + ChunkSize - 1 || P.Min.Y > O.Y + ChunkSize - 1 || P.Min.Z > O.Z + ChunkSize - 1 || P.Max.X < O.X || P.Max.Y < O.Y || P.Max.Z < O.Z) { return false; }
+	bool bModified = false;
+	const int32 Width = P.Width();
+	for (int32 y = 0; y < Sub; ++y)
+	{
+		for (int32 x = 0; x < Sub; ++x)
+		{
+			const int32 WX = O.X + x * Step, WY = O.Y + y * Step;
+			if (WX < P.Min.X || WY < P.Min.Y || WX > P.Max.X || WY > P.Max.Y) { continue; }
+			// Seulement les voxels ecrits par la chute : sur le fil du jeu, relire toute la colonne coutait cinq fois plus.
+			const int32 C = (WX - P.Min.X) + (WY - P.Min.Y) * Width;
+			for (int32 r = P.First[C]; r < P.First[C + 1]; ++r)
+			{
+				const FVoxelRun& R = P.Runs[r];
+				const int32 Lo = FMath::Max(0, FMath::DivideAndRoundUp(FMath::Max(0, R.Z - O.Z), Step)), Hi = R.Z + R.Count - 1 - O.Z < 0 ? -1 : FMath::Min(Sub - 1, (R.Z + R.Count - 1 - O.Z) / Step);
+				for (int32 z = Lo; z <= Hi; ++z)
+				{
+					uint8& M = Voxels[x + y * Sub + z * Sub * Sub].Material.Id;
+					if (M != R.Material) { M = R.Material; bModified = true; }
+				}
+			}
+		}
+	}
+	return bModified;
+}
+
+int32 AChunckManager::CommitPatch(FVoxelBrushOp Op)
+{
+	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_CommitPatch);
+	if (!HasAuthority() || !IsValid(VoxelWorld) || !Op.Patch.IsValid() || Op.Patch->IsEmpty()) { return INDEX_NONE; }
+	Op.Type = EVoxelBrushType::Patch;
+	Op.MaterialId = 1;                                  // pas 0 : ceux qui cherchent des trous n'en voient pas un
+	const FIntVector Size = Op.Patch->Max - Op.Patch->Min;
+	Op.CenterVoxel = Op.Patch->Min + Size / 2;
+	Op.RadiusVoxels = FMath::CeilToInt(FMath::Sqrt((double)Size.X * Size.X + (double)Size.Y * Size.Y + (double)Size.Z * Size.Z) * 0.5) + 2;
+	Op.PatchCheck = Op.Patch->Checksum();
+	Op.Seq = NextBrushSeq++;
+	ApplyBrushOpToWorld(Op);
+	PublishBrushOpToNetJournal(Op);
+	OnPatchCommitted.Broadcast(Op);
+	return Op.Seq;
+}
+
+void AChunckManager::SnapshotForCollapse(const FIntVector& MinVox, const FIntVector& MaxVox, FCollapseWorld& Out) const
+{
+	Out.Terrain = TerrainConfig;
+	Out.Plan = SettlementPlan;
+	Out.Brushes = BrushIndex;                           // copie-sur-ecriture : cet instantane ne bougera plus
+	Out.ChunkSize = ChunkSize;
+	Out.VoxelCm = (int32)VoxelSize;
+	Out.Edits.Reset();
+	if (!IsValid(VoxelWorld)) { return; }
+	const FIntVector A(FloorDivInt(MinVox.X, ChunkSize), FloorDivInt(MinVox.Y, ChunkSize), FloorDivInt(MinVox.Z, ChunkSize));
+	const FIntVector B(FloorDivInt(MaxVox.X, ChunkSize), FloorDivInt(MaxVox.Y, ChunkSize), FloorDivInt(MaxVox.Z, ChunkSize));
+	FScopeLock Lock(&VoxelWorld->ChunckMutex);
+	for (const TPair<FIntVector, FChunkEditLayer>& P : VoxelWorld->EditLayers)
+	{
+		const FIntVector& C = P.Key;
+		if (P.Value.Edits.Num() == 0 || C.X < A.X || C.Y < A.Y || C.Z < A.Z || C.X > B.X || C.Y > B.Y || C.Z > B.Z) { continue; }
+		Out.Edits.Add(C, P.Value.Edits);
+	}
+}
+
+bool AChunckManager::IsNextPatchReady()
+{
+	const FVoxelBrushOp* Next = PendingReplicatedOps.Find(NextSeqToApply);
+	if (!Next || Next->Type != EVoxelBrushType::Patch || Next->Patch.IsValid()) { return true; }
+	OnPatchNeeded.Broadcast(*Next);
+	Next = PendingReplicatedOps.Find(NextSeqToApply);   // l'ecouteur a pu poser le contenu tout de suite
+	return Next && Next->Patch.IsValid();
+}
+
+void AChunckManager::SetPendingPatch(int32 Seq, const TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe>& Patch)
+{
+	if (FVoxelBrushOp* Op = PendingReplicatedOps.Find(Seq)) { Op->Patch = Patch; }
+}
```

### `Source/VoxelModule/Private/Collapse/CollapseMine.cpp` (nouveau fichier)

Chaque fonction renvoie à la mienne tant que tu ne l'as pas écrite.

```diff
--- avant
+++ apres
@@ -0,0 +1,29 @@
+#include "Collapse/CollapseMine.h"
+
+// Ta version. Chaque fonction renvoie a la reference : remplace-les une par une.
+// Guide : Docs/Reecriture_Effondrement.md. Essai en jeu : Voxel.Collapse.Impl 1. Tests : VoxelSim.Collapse.Mine
+
+void FCollapseMine::BuildSupport(const FCollapseGrid& Grid, const FCollapseRules& Rules, FCollapseSupport& Out) const
+{
+	VoxelCollapse::Reference().BuildSupport(Grid, Rules, Out);
+}
+
+int32 FCollapseMine::FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const
+{
+	return VoxelCollapse::Reference().FindFalling(Before, After, Rules, OutFalls);
+}
+
+void FCollapseMine::SplitPieces(const FCollapseGrid& Grid, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const
+{
+	VoxelCollapse::Reference().SplitPieces(Grid, Falls, CutsZ, Rules, Out);
+}
+
+int32 FCollapseMine::PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const
+{
+	return VoxelCollapse::Reference().PlaceRubble(Falling, Rules, Floor, Out);
+}
+
+int32 FCollapseMine::BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const
+{
+	return VoxelCollapse::Reference().BuriedDepth(Patch, Feet);
+}
```

### `Source/VoxelModule/Private/Collapse/CollapseReference.cpp` (nouveau fichier)

Le graphe des cellules, l'appui, les gravats.

```diff
--- avant
+++ apres
@@ -0,0 +1,466 @@
+#include "Collapse/CollapseReference.h"
+
+namespace
+{
+	int32 ColRoot(TArray<int32>& Parent, int32 I)
+	{
+		while (Parent[I] != I) { Parent[I] = Parent[Parent[I]]; I = Parent[I]; }
+		return I;
+	}
+}
+
+// Du haut vers le bas. A la tranche Z, chaque groupe de cellules reliees situees en Z ou plus haut est un bloc.
+// Son appui = ses cellules de la tranche Z qui ont du plein dessous, chacune avec la resistance de sa matiere. Appui nul : detache. Appui trop faible : il cede.
+void FCollapseReference::BuildSupport(const FCollapseGrid& G, const FCollapseRules& Rules, FCollapseSupport& Out) const
+{
+	const int32 N = (int32)G.Num(), SX = G.Size.X, SY = G.Size.Y, SZ = G.Size.Z, Layer = SX * SY;
+	Out.Falls.Reset();
+	Out.Falls.SetNumZeroed(N);
+	Out.Fallen = 0;
+	Out.MarginPerMille = MAX_int32;
+	if (N == 0) { return; }
+
+	TArray<int32> Parent, Count;            // Count : au representant, nombre de cellules du bloc
+	TArray<uint8> State;                    // au representant : 1 = tenu par le bord, 2 = a cede
+	Parent.SetNumUninitialized(N);
+	Count.SetNumUninitialized(N);
+	State.SetNumZeroed(N);
+	TArray<int64> Hold;                     // appui de la tranche, range par numero de groupe local
+	TArray<int32> Roots;                    // representants vus dans la tranche
+	TMap<int32, int32> Slot;
+
+	int32 Resist[256];
+	for (int32 i = 0; i < 256; ++i) { Resist[i] = Rules.ResistanceM((uint8)i); }
+	const int64 CellCm = (int64)G.CellVox * G.VoxelCm;
+	const bool bClosed = G.Closed.Num() == Layer;
+
+	auto Join = [&](int32 A, int32 B)
+	{
+		A = ColRoot(Parent, A);
+		B = ColRoot(Parent, B);
+		if (A == B) { return; }
+		if (Count[A] < Count[B]) { Swap(A, B); }
+		Parent[B] = A;
+		Count[A] += Count[B];
+		State[A] |= State[B];
+	};
+
+	for (int32 Z = SZ - 1; Z >= 0; --Z)
+	{
+		const int32 Base = Z * Layer;
+		for (int32 Y = 0; Y < SY; ++Y)
+		{
+			for (int32 X = 0; X < SX; ++X)
+			{
+				const int32 C = X + Y * SX, I = Base + C;
+				if (G.Mat[I] == 0) { continue; }
+				Parent[I] = I;
+				Count[I] = 1;
+				const bool bEdge = X == 0 || Y == 0 || X == SX - 1 || Y == SY - 1 || Z == 0 || Z == SZ - 1 || (bClosed && G.Closed[C]);
+				State[I] = bEdge ? 1 : 0;
+				if (X > 0 && G.Mat[I - 1] != 0) { Join(I, I - 1); }
+				if (Y > 0 && G.Mat[I - SX] != 0) { Join(I, I - SX); }
+				if (Z < SZ - 1 && G.Mat[I + Layer] != 0)
+				{
+					const int32 Up = ColRoot(Parent, I + Layer);
+					if (State[Up] != 2) { Join(I, Up); }        // ce qui a deja cede ne pese plus
+				}
+			}
+		}
+		if (Z == 0) { break; }
+
+		Roots.Reset();
+		Hold.Reset();
+		Slot.Reset();
+		int32 LastRoot = INDEX_NONE, LastSlot = 0;
+		for (int32 C = 0; C < Layer; ++C)
+		{
+			const int32 I = Base + C;
+			if (G.Mat[I] == 0) { continue; }
+			const int32 R = ColRoot(Parent, I);
+			if (State[R] == 1) { continue; }
+			if (R != LastRoot)
+			{
+				if (const int32* S = Slot.Find(R)) { LastSlot = *S; }
+				else { LastSlot = Roots.Add(R); Hold.Add(0); Slot.Add(R, LastSlot); }
+				LastRoot = R;
+			}
+			const uint8 Below = G.Mat[I - Layer];
+			if (Below != 0) { Hold[LastSlot] += Resist[G.Mat[I]]; }      // la matiere de la tranche ; celle du dessous aura son tour
+		}
+		for (int32 S = 0; S < Roots.Num(); ++S)
+		{
+			// Section x Resistance >= Volume  <=>  appui x 100 >= cellules x cote en cm
+			const int64 Have = Hold[S] * 100, Need = (int64)Count[Roots[S]] * CellCm;
+			if (Have < Need) { State[Roots[S]] = 2; }
+			else { Out.MarginPerMille = (int32)FMath::Min<int64>(Out.MarginPerMille, Have * 1000 / Need); }
+		}
+	}
+	for (int32 I = 0; I < N; ++I)
+	{
+		if (G.Mat[I] != 0 && State[ColRoot(Parent, I)] == 2) { Out.Falls[I] = 1; ++Out.Fallen; }
+	}
+}
+
+int32 FCollapseReference::FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const
+{
+	FCollapseSupport Now;
+	BuildSupport(After, Rules, Now);
+	OutFalls = MoveTemp(Now.Falls);
+	if (Now.Fallen == 0) { return 0; }                  // le cas courant : une seule passe
+	FCollapseSupport Then;
+	BuildSupport(Before, Rules, Then);
+	int32 N = 0;
+	for (int32 I = 0; I < OutFalls.Num(); ++I)
+	{
+		if (OutFalls[I] && Then.Falls[I]) { OutFalls[I] = 0; }     // flottait deja : ce trou n'y est pour rien
+		N += OutFalls[I];
+	}
+	return N;
+}
+
+void FCollapseReference::SplitPieces(const FCollapseGrid& G, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const
+{
+	Out.Reset();
+	const int32 N = (int32)G.Num(), SX = G.Size.X, Layer = G.Size.X * G.Size.Y;
+	const int32 CellVolume = G.CellVox * G.CellVox * G.CellVox;
+	auto FloorOf = [&](int32 I)
+	{
+		const int32 Z = G.MinVoxel.Z + (I / Layer) * G.CellVox;
+		int32 F = 0;
+		for (const int32 Cut : CutsZ) { F += Z >= Cut ? 1 : 0; }
+		return F;
+	};
+	auto PosOf = [&](int32 I) { return FIntVector(I % SX, (I / SX) % G.Size.Y, I / Layer); };
+
+	// 1) Groupes relies, coupes aux etages.
+	TArray<uint8> Seen;
+	Seen.SetNumZeroed(N);
+	TArray<TArray<int32>> Groups;
+	TArray<int32> Stack;
+	for (int32 I = 0; I < N; ++I)
+	{
+		if (!Falls[I] || Seen[I]) { continue; }
+		TArray<int32>& Cells = Groups.AddDefaulted_GetRef();
+		const int32 F = FloorOf(I);
+		Stack.Reset();
+		Stack.Add(I);
+		Seen[I] = 1;
+		while (Stack.Num() > 0)
+		{
+			const int32 C = Stack.Pop(EAllowShrinking::No);
+			Cells.Add(C);
+			const FIntVector P = PosOf(C);
+			const int32 Next[6] = { P.X > 0 ? C - 1 : -1, P.X < SX - 1 ? C + 1 : -1, P.Y > 0 ? C - SX : -1,
+				P.Y < G.Size.Y - 1 ? C + SX : -1, P.Z > 0 ? C - Layer : -1, P.Z < G.Size.Z - 1 ? C + Layer : -1 };
+			for (const int32 M : Next)
+			{
+				if (M >= 0 && Falls[M] && !Seen[M] && FloorOf(M) == F) { Seen[M] = 1; Stack.Add(M); }
+			}
+		}
+		Cells.Sort();
+	}
+	auto Order = [](const TArray<int32>& A, const TArray<int32>& B) { return A.Num() != B.Num() ? A.Num() > B.Num() : A[0] < B[0]; };
+	Groups.Sort(Order);
+
+	// 2) Trop gros : coupe en deux sur le grand axe, la ou il y a le moins de matiere (une ouverture).
+	for (int32 i = 0; i < Groups.Num() && Groups.Num() < Rules.MaxPiecesPerPart; )
+	{
+		if ((int64)Groups[i].Num() * CellVolume <= Rules.SplitPieceVox) { ++i; continue; }
+		FIntVector Lo(MAX_int32, MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32, MIN_int32);
+		for (const int32 C : Groups[i])
+		{
+			const FIntVector P = PosOf(C);
+			for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Min(Lo[A], P[A]); Hi[A] = FMath::Max(Hi[A], P[A]); }
+		}
+		int32 Axis = 0;
+		for (int32 A = 1; A < 3; ++A) { if (Hi[A] - Lo[A] > Hi[Axis] - Lo[Axis]) { Axis = A; } }
+		const int32 Len = Hi[Axis] - Lo[Axis] + 1;
+		if (Len < 2) { ++i; continue; }
+		TArray<int32> Slice;
+		Slice.SetNumZeroed(Len);
+		for (const int32 C : Groups[i]) { ++Slice[PosOf(C)[Axis] - Lo[Axis]]; }
+		int32 Best = FMath::Max(1, Len / 2);
+		for (int32 K = FMath::Max(1, Len / 4); K <= Len * 3 / 4 && K < Len; ++K)
+		{
+			if (Slice[K] < Slice[Best] || (Slice[K] == Slice[Best] && FMath::Abs(K - Len / 2) < FMath::Abs(Best - Len / 2))) { Best = K; }
+		}
+		TArray<int32> A, B;
+		for (const int32 C : Groups[i]) { (PosOf(C)[Axis] - Lo[Axis] < Best ? A : B).Add(C); }
+		if (A.Num() == 0 || B.Num() == 0) { ++i; continue; }
+		Groups[i] = MoveTemp(A);
+		Groups.Add(MoveTemp(B));
+		Groups.Sort(Order);
+		i = 0;
+	}
+
+	// 3) Trop de miettes : chacune rejoint le gros morceau le plus proche.
+	auto Mid = [&](const TArray<int32>& Cells)
+	{
+		int64 S[3] = { 0, 0, 0 };
+		for (const int32 C : Cells) { const FIntVector P = PosOf(C); S[0] += P.X; S[1] += P.Y; S[2] += P.Z; }
+		return FIntVector((int32)(S[0] / Cells.Num()), (int32)(S[1] / Cells.Num()), (int32)(S[2] / Cells.Num()));
+	};
+	const int32 Keep = FMath::Min(Groups.Num(), FMath::Max(1, Rules.MaxPiecesPerPart));
+	TArray<FIntVector> Mids;
+	for (int32 i = 0; i < Keep; ++i) { Mids.Add(Mid(Groups[i])); }
+	for (int32 i = Keep; i < Groups.Num(); ++i)
+	{
+		const FIntVector P = PosOf(Groups[i][0]);
+		int32 Best = 0;
+		int64 BestD = MAX_int64;
+		for (int32 k = 0; k < Keep; ++k)
+		{
+			const FIntVector D = P - Mids[k];
+			const int64 L = (int64)D.X * D.X + (int64)D.Y * D.Y + (int64)D.Z * D.Z;
+			if (L < BestD) { BestD = L; Best = k; }
+		}
+		Groups[Best].Append(Groups[i]);
+	}
+	for (int32 i = 0; i < Keep; ++i)
+	{
+		FCollapsePiece& P = Out.AddDefaulted_GetRef();
+		int32 ByMat[256] = {};
+		FIntVector Lo(MAX_int32, MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32, MIN_int32);
+		for (const int32 C : Groups[i])
+		{
+			const FIntVector Q = PosOf(C);
+			for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Min(Lo[A], Q[A]); Hi[A] = FMath::Max(Hi[A], Q[A]); }
+			++ByMat[G.Mat[C]];
+		}
+		for (int32 m = 1; m < 256; ++m) { if (ByMat[m] > ByMat[P.Material]) { P.Material = (uint8)m; } }
+		P.Min = G.MinVoxel + Lo * G.CellVox;
+		P.Max = G.MinVoxel + Hi * G.CellVox + FIntVector(G.CellVox - 1);
+		P.Voxels = Groups[i].Num() * CellVolume;
+		P.Cells = MoveTemp(Groups[i]);
+	}
+}
+
+// Chute droite dans chaque colonne, puis etalement sur des cases de 5 x 5 colonnes (50 cm) : tant qu'une case depasse
+// sa voisine la plus basse de plus de la pente permise, elle lui donne la moitie de l'exces. Ordre fixe, entiers.
+int32 FCollapseReference::PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const
+{
+	constexpr int32 S = 5;
+	const uint8 Kinds[3] = { 3, 2, 7 };                 // du bas vers le haut : terre, pierre, bois
+	const int32 W = Floor.Size.X, H = Floor.Size.Y;
+	const int32 CW = (W + S - 1) / S, CH = (H + S - 1) / S;
+	struct FCase { int32 Have[3] = { 0, 0, 0 }; int64 Base = 0; int64 Room = 0; int32 Cols = 0; int32 Sum() const { return Have[0] + Have[1] + Have[2]; } };
+	TArray<FCase> Cases;
+	Cases.SetNum(CW * CH);
+	auto Open = [&](int32 C) { return Floor.Top[C] != MIN_int32 && Floor.Ceil[C] > Floor.Top[C]; };
+	for (int32 Y = 0; Y < H; ++Y)
+	{
+		for (int32 X = 0; X < W; ++X)
+		{
+			const int32 C = Floor.At(X, Y);
+			if (!Open(C)) { continue; }
+			FCase& K = Cases[X / S + (Y / S) * CW];
+			++K.Cols;
+			K.Base += Floor.Top[C];
+			K.Room += FMath::Min<int64>((int64)Floor.Ceil[C] - Floor.Top[C], 100000);
+		}
+	}
+	int32 Lost = 0;
+	for (int32 Y = Falling.Min.Y; Y <= Falling.Max.Y; ++Y)
+	{
+		for (int32 X = Falling.Min.X; X <= Falling.Max.X; ++X)
+		{
+			const int32 C = (X - Falling.Min.X) + (Y - Falling.Min.Y) * Falling.Width();
+			for (int32 i = Falling.First[C]; i < Falling.First[C + 1]; ++i)
+			{
+				const FVoxelRun& R = Falling.Runs[i];
+				if (R.Material == 0) { continue; }
+				const int32 FX = X - Floor.Min.X, FY = Y - Floor.Min.Y;
+				if (FX < 0 || FY < 0 || FX >= W || FY >= H) { Lost += R.Count; continue; }
+				const uint8 Kind = FCollapseRules::RubbleOf(R.Material);
+				Cases[FX / S + (FY / S) * CW].Have[Kind == 3 ? 0 : (Kind == 2 ? 1 : 2)] += R.Count;
+			}
+		}
+	}
+
+	// Hauteur moyenne d'une case, en milliemes de voxel. Une case fermee est infiniment haute.
+	auto Height = [&](const FCase& K) { return K.Cols == 0 ? MAX_int64 / 4 : (K.Base + K.Sum()) * 1000 / K.Cols; };
+	const int64 Slope = (int64)S * 1000 * Rules.SlopeNum / FMath::Max(1, Rules.SlopeDen);
+	auto Give = [](FCase& From, FCase& To, int32 Amount)
+	{
+		while (Amount > 0)
+		{
+			int32 k = 0;
+			for (int32 j = 1; j < 3; ++j) { if (From.Have[j] > From.Have[k]) { k = j; } }
+			const int32 M = FMath::Min(Amount, FMath::Max(1, From.Have[k] / 2));
+			if (From.Have[k] == 0) { break; }
+			From.Have[k] -= M;
+			To.Have[k] += M;
+			Amount -= M;
+		}
+	};
+	for (int32 Pass = 0; Pass < 4096; ++Pass)
+	{
+		bool bMoved = false;
+		for (int32 Y = 0; Y < CH; ++Y)
+		{
+			for (int32 X = 0; X < CW; ++X)
+			{
+				FCase& K = Cases[X + Y * CW];
+				const int32 Sum = K.Sum();
+				if (Sum == 0) { continue; }
+				const int32 Around[4] = { X > 0 ? X - 1 + Y * CW : -1, X < CW - 1 ? X + 1 + Y * CW : -1, Y > 0 ? X + (Y - 1) * CW : -1, Y < CH - 1 ? X + (Y + 1) * CW : -1 };
+				int32 Low = INDEX_NONE;
+				for (const int32 A : Around)
+				{
+					if (A < 0 || Cases[A].Cols == 0 || Cases[A].Sum() >= Cases[A].Room) { continue; }
+					if (Low == INDEX_NONE || Height(Cases[A]) < Height(Cases[Low])) { Low = A; }
+				}
+				if (Low == INDEX_NONE) { continue; }
+				FCase& T = Cases[Low];
+				const int64 Free = T.Room - T.Sum();
+				int64 Move = 0;
+				if (K.Cols == 0 || Sum > K.Room) { Move = K.Cols == 0 ? Sum : Sum - K.Room; }      // rien ne tient ici : tout sort
+				else
+				{
+					const int64 Over = Height(K) - Height(T) - Slope;
+					if (Over > 0) { Move = Over * K.Cols * T.Cols / ((K.Cols + T.Cols) * 1000); }
+				}
+				Move = FMath::Min3<int64>(Move, Free, Sum);
+				if (Move <= 0) { continue; }
+				Give(K, T, (int32)Move);
+				bMoved = true;
+			}
+		}
+		if (!bMoved) { break; }
+	}
+
+	// Pose : dans une case, la colonne la plus basse d'abord.
+	TArray<int32> Add;
+	Add.SetNumZeroed(W * H);
+	TArray<TPair<int32, FVoxelRun>> Rubble;             // (colonne de Floor, suite)
+	for (int32 K = 0; K < Cases.Num(); ++K)
+	{
+		FCase& Case = Cases[K];
+		int32 Left = Case.Sum();
+		if (Left == 0) { continue; }
+		TArray<int32, TInlineAllocator<S * S>> Cols;
+		for (int32 Y = (K / CW) * S; Y < FMath::Min(H, (K / CW) * S + S); ++Y)
+		{
+			for (int32 X = (K % CW) * S; X < FMath::Min(W, (K % CW) * S + S); ++X) { if (Open(Floor.At(X, Y))) { Cols.Add(Floor.At(X, Y)); } }
+		}
+		while (Left > 0)
+		{
+			int32 Low = MAX_int32, Next = MAX_int32, NumLow = 0;
+			for (const int32 C : Cols)
+			{
+				const int32 T = Floor.Top[C] + Add[C];
+				if (T >= Floor.Ceil[C]) { continue; }
+				if (T < Low) { Next = Low; Low = T; NumLow = 1; }
+				else if (T == Low) { ++NumLow; }
+				else { Next = FMath::Min(Next, T); }
+				Next = FMath::Min(Next, Floor.Ceil[C]);
+			}
+			if (NumLow == 0) { Lost += Left; break; }
+			const int32 Rise = FMath::Max(1, FMath::Min(Next - Low, Left / NumLow));
+			for (const int32 C : Cols)
+			{
+				const int32 T = Floor.Top[C] + Add[C];
+				if (T != Low || T >= Floor.Ceil[C] || Left == 0) { continue; }
+				const int32 M = FMath::Min3(Rise, Left, Floor.Ceil[C] - T);
+				Add[C] += M;
+				Left -= M;
+			}
+		}
+		// Matieres : tranche par tranche, du bas vers le haut.
+		int32 Lo = MAX_int32, Hi = MIN_int32, Kind = 0;
+		for (const int32 C : Cols) { if (Add[C] > 0) { Lo = FMath::Min(Lo, Floor.Top[C]); Hi = FMath::Max(Hi, Floor.Top[C] + Add[C]); } }
+		TMap<int32, int32> LastRun;
+		for (int32 Z = Lo; Z < Hi; ++Z)
+		{
+			for (const int32 C : Cols)
+			{
+				if (Z < Floor.Top[C] || Z >= Floor.Top[C] + Add[C]) { continue; }
+				while (Kind < 2 && Case.Have[Kind] == 0) { ++Kind; }
+				--Case.Have[Kind];
+				int32* L = LastRun.Find(C);
+				if (L && Rubble[*L].Value.Material == Kinds[Kind] && Rubble[*L].Value.Z + Rubble[*L].Value.Count == Z) { ++Rubble[*L].Value.Count; continue; }
+				FVoxelRun R;
+				R.Z = Z;
+				R.Count = 1;
+				R.Material = Kinds[Kind];
+				LastRun.Add(C, Rubble.Emplace(C, R));
+			}
+		}
+	}
+
+	// Resultat : l'air laisse par la chute, puis les gravats (qui l'emportent).
+	TMap<int32, TArray<FVoxelRun>> Columns;
+	for (int32 Y = Falling.Min.Y; Y <= Falling.Max.Y; ++Y)
+	{
+		for (int32 X = Falling.Min.X; X <= Falling.Max.X; ++X)
+		{
+			const int32 FX = X - Floor.Min.X, FY = Y - Floor.Min.Y;
+			if (FX < 0 || FY < 0 || FX >= W || FY >= H) { continue; }
+			const int32 C = (X - Falling.Min.X) + (Y - Falling.Min.Y) * Falling.Width();
+			for (int32 i = Falling.First[C]; i < Falling.First[C + 1]; ++i)
+			{
+				FVoxelRun R = Falling.Runs[i];
+				if (R.Material == 0) { continue; }
+				R.Material = 0;
+				Columns.FindOrAdd(Floor.At(FX, FY)).Add(R);
+			}
+		}
+	}
+	for (const TPair<int32, FVoxelRun>& P : Rubble) { Columns.FindOrAdd(P.Key).Add(P.Value); }
+	TArray<int32> Keys;
+	Columns.GetKeys(Keys);
+	Keys.Sort();
+	FIntVector Lo(MAX_int32, MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32, MIN_int32);
+	TArray<TPair<int32, FVoxelRun>> Flat;
+	for (const int32 C : Keys)
+	{
+		// Les gravats forment un seul tas continu [T, T + n[ : l'air est rogne autour.
+		const int32 T = Floor.Top[C], E = T + Add[C];
+		TArray<FVoxelRun> Line;
+		for (const FVoxelRun& R : Columns[C])
+		{
+			if (R.Material != 0 || Add[C] == 0) { Line.Add(R); continue; }
+			FVoxelRun Low = R, High = R;
+			Low.Count = FMath::Min(R.Z + R.Count, T) - R.Z;
+			High.Z = FMath::Max(R.Z, E);
+			High.Count = R.Z + R.Count - High.Z;
+			if (Low.Count > 0) { Line.Add(Low); }
+			if (High.Count > 0) { Line.Add(High); }
+		}
+		Line.Sort([](const FVoxelRun& A, const FVoxelRun& B) { return A.Z < B.Z; });
+		const int32 X = Floor.Min.X + C % W, Y = Floor.Min.Y + C / W;
+		for (const FVoxelRun& R : Line)
+		{
+			if (Flat.Num() > 0 && Flat.Last().Key == C && Flat.Last().Value.Material == R.Material && Flat.Last().Value.Z + Flat.Last().Value.Count == R.Z)
+			{
+				Flat.Last().Value.Count += R.Count;
+			}
+			else { Flat.Emplace(C, R); }
+			Lo = FIntVector(FMath::Min(Lo.X, X), FMath::Min(Lo.Y, Y), FMath::Min(Lo.Z, R.Z));
+			Hi = FIntVector(FMath::Max(Hi.X, X), FMath::Max(Hi.Y, Y), FMath::Max(Hi.Z, R.Z + R.Count - 1));
+		}
+		Floor.Top[C] += Add[C];
+	}
+	Out = FVoxelPatch();
+	if (Flat.Num() == 0) { return Lost; }
+	for (TPair<int32, FVoxelRun>& P : Flat) { P.Key = (Floor.Min.X + P.Key % W - Lo.X) + (Floor.Min.Y + P.Key / W - Lo.Y) * (Hi.X - Lo.X + 1); }
+	Out.Build(Lo, Hi, Flat);
+	return Lost;
+}
+
+int32 FCollapseReference::BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const
+{
+	if (Patch.First.Num() == 0 || Feet.X < Patch.Min.X || Feet.Y < Patch.Min.Y || Feet.X > Patch.Max.X || Feet.Y > Patch.Max.Y) { return 0; }
+	const int32 C = (Feet.X - Patch.Min.X) + (Feet.Y - Patch.Min.Y) * Patch.Width();
+	// Un tas pose plus haut que sa tete est sur un plancher qui a tenu : il ne le recouvre pas.
+	int32 Depth = 0, Reach = Feet.Z + VoxelCollapse::PersonVox;
+	for (int32 i = Patch.First[C]; i < Patch.First[C + 1]; ++i)
+	{
+		const FVoxelRun& R = Patch.Runs[i];
+		if (R.Material == 0 || R.Z > Reach) { continue; }
+		Depth += FMath::Max(0, R.Z + R.Count - FMath::Max(R.Z, Feet.Z));
+		Reach = FMath::Max(Reach, R.Z + R.Count);
+	}
+	return Depth;
+}
```

### `Source/VoxelModule/Private/Collapse/CollapseResolve.cpp` (nouveau fichier)

Lecture des voxels, étude, résultat. Ne touche jamais au monde.

```diff
--- avant
+++ apres
@@ -0,0 +1,678 @@
+#include "Collapse/CollapseResolve.h"
+#include "Async/ParallelFor.h"
+#include "Structs/FVoxelColumnQuery.h"
+
+namespace
+{
+	/** Avec une resistance sans fin, seul ce qui ne touche rien « cede » : c'est ce qui flottait deja. */
+	FCollapseRules ClpEndless(FCollapseRules R) { R.StoneM = R.EarthM = R.WoodM = R.RubbleM = 1000000; return R; }
+
+	enum : uint8 { ReadPlan = 1, ReadBrushes = 2, SkipHoles = 4, Thin = 8 };
+
+	int32 ClpDiv(int32 A, int32 B) { return A >= 0 ? A / B : -((-A + B - 1) / B); }
+
+	/** Lit des colonnes du monde. Les pinceaux utiles sont cherches une fois pour toute la boite. */
+	class FClpReader
+	{
+	public:
+		FClpReader(const FCollapseWorld& InWorld, const FCollapseTicket& T, uint8 InFlags, const TArray<const FVoxelPatch*>& InExtra, const FIntVector& Min, const FIntVector& Max)
+			: World(InWorld), Extra(InExtra), Flags(InFlags)
+		{
+			Generator.SetConfig(World.Terrain);
+			if ((Flags & ReadPlan) && World.Plan.IsValid() && World.Plan->IntersectsBox(Min, Max)) { bPlan = true; }
+			if ((Flags & ReadBrushes) && World.Brushes.IsValid())
+			{
+				const int64 A[3] = { Min.X, Min.Y, Min.Z }, B[3] = { Max.X, Max.Y, Max.Z };
+				TArray<int32> All;
+				World.Brushes->QueryBox(A, B, All);
+				for (const int32 i : All)
+				{
+					const FVoxelBrushOp& Op = World.Brushes->GetOp(i);
+					if (Op.Seq > T.ToSeq) { continue; }
+					if ((Flags & SkipHoles) && Op.Seq >= T.FromSeq && Op.MaterialId == 0) { continue; }    // « avant » : sans ces trous
+					Ops.Add(i);
+				}
+			}
+		}
+
+		/** Colonne (X, Y), voxels ZMin + k * Step. */
+		void Read(int32 X, int32 Y, int32 ZMin, int32 Step, int32 Count, uint8* Out)
+		{
+			if (X != HX || Y != HY)
+			{
+				HX = X;
+				HY = Y;
+				if (Generator.IsReady())
+				{
+					Height = Generator.ComputeHeight((float)X, (float)Y);
+					Geology = Generator.ComputeColumnGeology((float)X, (float)Y);
+				}
+			}
+			for (int32 k = 0; k < Count; ++k)
+			{
+				const int32 Z = ZMin + k * Step;
+				Out[k] = Generator.IsReady() && (float)Z < Height + 1.f ? Generator.MaterialIdAt(Geology, Height, X, Y, Z, 0) : 0;
+				uint8 M = 0;
+				if (bPlan && World.Plan->MaterialAt(FIntVector(X, Y, Z), 0, M)) { Out[k] = M; }
+			}
+			Edit(X, Y, ZMin, Step, Count, Out);
+		}
+
+		bool HasEdits() const { return Ops.Num() > 0 || World.Edits.Num() > 0 || Extra.Num() > 0; }
+
+		/** Ce qui a ete change depuis la naissance du monde : trous, chutes, editions. */
+		void Edit(int32 X, int32 Y, int32 ZMin, int32 Step, int32 Count, uint8* Out)
+		{
+			if (Ops.Num() > 0)
+			{
+				if (Step == 1) { VoxelColumn::ApplyBrushOps(*World.Brushes, Ops, X, Y, ZMin, Count, Out); }
+				else { for (int32 k = 0; k < Count; ++k) { VoxelColumn::ApplyBrushOps(*World.Brushes, Ops, X, Y, ZMin + k * Step, 1, Out + k); } }
+			}
+			if ((Flags & ReadBrushes) && World.Edits.Num() > 0)
+			{
+				const int32 CS = World.ChunkSize, CX = ClpDiv(X, CS), CY = ClpDiv(Y, CS);
+				for (int32 k = 0; k < Count; ++k)
+				{
+					const int32 Z = ZMin + k * Step, CZ = ClpDiv(Z, CS);
+					if (const TMap<int32, FVoxelDataStructure>* L = World.Edits.Find(FIntVector(CX, CY, CZ)))
+					{
+						if (const FVoxelDataStructure* E = L->Find((X - CX * CS) + (Y - CY * CS) * CS + (Z - CZ * CS) * CS * CS)) { Out[k] = E->Material.Id; }
+					}
+				}
+			}
+			for (const FVoxelPatch* P : Extra) { P->ApplyColumn(X, Y, ZMin, Step, Count, Out); }
+		}
+
+	private:
+		const FCollapseWorld& World;
+		const TArray<const FVoxelPatch*>& Extra;
+		uint8 Flags;
+		bool bPlan = false;
+		TArray<int32> Ops;
+		FTerrainGenerator Generator;
+		FTerrainColumnGeology Geology;
+		float Height = 0.f;
+		int32 HX = MIN_int32, HY = MIN_int32;
+	};
+
+	const TArray<const FVoxelPatch*>& ClpNothing() { static const TArray<const FVoxelPatch*> Nothing; return Nothing; }
+
+	FIntVector ClpMax(const FCollapseGrid& G) { return G.MinVoxel + G.Size * G.CellVox - FIntVector(1); }
+
+	/** Remplit la grille. Une cellule de plus d'un voxel est lue en 8 points : pleine si plus de la moitie l'est. */
+	void ClpFill(FCollapseGrid& G, const FCollapseWorld& World, const FCollapseTicket& T, uint8 Flags, const TArray<const FVoxelPatch*>& Extra)
+	{
+		const int32 SX = G.Size.X, SY = G.Size.Y, SZ = G.Size.Z, C = G.CellVox;
+		if (C == 1 && (Flags & ReadPlan) && World.Plan.IsValid())
+		{
+			// A l'echelle du voxel, les batiments sont ecrits par blocs, comme dans un troncon : bien plus rapide que voxel par voxel.
+			ClpFill(G, World, T, Flags & Thin, ClpNothing());                                  // le terrain seul
+			constexpr int32 B = 32;
+			const int32 NX = FMath::DivideAndRoundUp(SX, B), NY = FMath::DivideAndRoundUp(SY, B), NZ = FMath::DivideAndRoundUp(SZ, B);
+			ParallelFor(TEXT("Voxel.Collapse.Buildings"), NX * NY * NZ, 1, [&](int32 k)
+			{
+				const FIntVector O((k % NX) * B, ((k / NX) % NY) * B, (k / (NX * NY)) * B);
+				TArray<FVoxelDataStructure> Block;
+				Block.SetNumZeroed(B * B * B);
+				const FIntVector E(FMath::Min(B, SX - O.X), FMath::Min(B, SY - O.Y), FMath::Min(B, SZ - O.Z));
+				for (int32 z = 0; z < E.Z; ++z) { for (int32 y = 0; y < E.Y; ++y) { for (int32 x = 0; x < E.X; ++x) { Block[x + B * (y + B * z)].Material.Id = G.Mat[G.At(O.X + x, O.Y + y, O.Z + z)]; } } }
+				World.Plan->ApplyToVolume(Block, B, G.MinVoxel + O, 1, 0);
+				for (int32 z = 0; z < E.Z; ++z) { for (int32 y = 0; y < E.Y; ++y) { for (int32 x = 0; x < E.X; ++x) { G.Mat[G.At(O.X + x, O.Y + y, O.Z + z)] = Block[x + B * (y + B * z)].Material.Id; } } }
+			}, EParallelForFlags::Unbalanced);
+			if ((Flags & ReadBrushes) == 0 && Extra.Num() == 0) { return; }
+			ParallelFor(TEXT("Voxel.Collapse.Holes"), SY, 8, [&](int32 Y)
+			{
+				FClpReader R(World, T, Flags & ~ReadPlan, Extra, FIntVector(G.MinVoxel.X, G.MinVoxel.Y + Y, G.MinVoxel.Z), FIntVector(ClpMax(G).X, G.MinVoxel.Y + Y, ClpMax(G).Z));
+				if (!R.HasEdits()) { return; }
+				TArray<uint8> Col;
+				Col.SetNumUninitialized(SZ);
+				for (int32 X = 0; X < SX; ++X)
+				{
+					for (int32 Z = 0; Z < SZ; ++Z) { Col[Z] = G.Mat[G.At(X, Y, Z)]; }
+					R.Edit(G.MinVoxel.X + X, G.MinVoxel.Y + Y, G.MinVoxel.Z, 1, SZ, Col.GetData());
+					for (int32 Z = 0; Z < SZ; ++Z) { G.Mat[G.At(X, Y, Z)] = Col[Z]; }
+				}
+			}, EParallelForFlags::Unbalanced);
+			return;
+		}
+		ParallelFor(TEXT("Voxel.Collapse.Fill"), SY, 8, [&](int32 Y)
+		{
+			FClpReader R(World, T, Flags, Extra, FIntVector(G.MinVoxel.X, G.MinVoxel.Y + Y * C, G.MinVoxel.Z), FIntVector(ClpMax(G).X, G.MinVoxel.Y + Y * C + C - 1, ClpMax(G).Z));
+			TArray<uint8> Col;
+			Col.SetNumUninitialized(SZ);
+			TArray<uint8> Many;
+			Many.SetNumUninitialized(SZ * 8);
+			const int32 O[2] = { C / 4, C - 1 - C / 4 };
+			for (int32 X = 0; X < SX; ++X)
+			{
+				if (G.Closed.Num() > 0 && G.Closed[X + Y * SX]) { continue; }
+				const int32 WX = G.MinVoxel.X + X * C, WY = G.MinVoxel.Y + Y * C;
+				if (C == 1)
+				{
+					R.Read(WX, WY, G.MinVoxel.Z, 1, SZ, Col.GetData());
+					for (int32 Z = 0; Z < SZ; ++Z) { G.Mat[G.At(X, Y, Z)] = Col[Z]; }
+					continue;
+				}
+				for (int32 i = 0; i < 8; ++i)
+				{
+					R.Read(WX + O[i & 1], WY + O[(i >> 1) & 1], G.MinVoxel.Z + O[i >> 2], C, SZ, Many.GetData() + i * SZ);
+				}
+				for (int32 Z = 0; Z < SZ; ++Z)
+				{
+					int32 Full = 0;
+					uint8 M = 0;
+					for (int32 i = 0; i < 8; ++i) { const uint8 V = Many[i * SZ + Z]; if (V) { ++Full; M = FMath::Max(M, V); } }
+					if (Full > ((Flags & Thin) ? 1 : 4)) { G.Mat[G.At(X, Y, Z)] = M; }     // batiment : un mur mince reste un mur
+				}
+			}
+		}, EParallelForFlags::Unbalanced);
+	}
+
+	/** La plus petite cellule qui tient dans la limite. */
+	void ClpFit(FCollapseGrid& G, const FIntVector& Min, const FIntVector& Max, int32 CellVox, int32 VoxelCm, int32 MaxCells)
+	{
+		for (int32 C = FMath::Max(1, CellVox); ; ++C)
+		{
+			const FIntVector S((Max.X - Min.X) / C + 1, (Max.Y - Min.Y) / C + 1, (Max.Z - Min.Z) / C + 1);
+			if ((int64)S.X * S.Y * S.Z <= MaxCells) { G.Init(Min, S, C, VoxelCm); return; }
+		}
+	}
+
+	const FBuildingDesc* ClpBuilding(const FCollapseWorld& World, int32 Id)
+	{
+		const int32 i = World.Plan.IsValid() ? World.Plan->FindBuildingIndex(Id) : INDEX_NONE;
+		return i == INDEX_NONE ? nullptr : &World.Plan->Buildings[i];
+	}
+
+	void ClpBuildingBox(const FBuildingDesc& B, FIntVector& Min, FIntVector& Max)
+	{
+		FIntPoint A, C;
+		BuildingBoundsXY(B, A, C);
+		Min = FIntVector(A.X - 3, A.Y - 3, B.FoundationZ - 4);
+		Max = FIntVector(C.X + 3, C.Y + 3, FSettlementPlan::GetTopZ(B) + 4);
+	}
+
+	/** Boite du sol : autour des trous, a l'echelle de leur taille. */
+	void ClpGroundGrid(FCollapseGrid& G, const TArray<VoxelCollapse::FHole>& Holes, const FCollapseRules& Rules, int32 VoxelCm)
+	{
+		int32 R = 0;
+		FIntVector Lo(MAX_int32, MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32, MIN_int32);
+		for (const VoxelCollapse::FHole& H : Holes)
+		{
+			R = FMath::Max(R, H.Radius);
+			for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Min(Lo[A], H.Center[A] - H.Radius); Hi[A] = FMath::Max(Hi[A], H.Center[A] + H.Radius); }
+		}
+		const int32 Cell = R <= Rules.SmallHoleVox ? 1 : (R <= Rules.MediumHoleVox ? 5 : 20);
+		const int32 Margin = R <= Rules.SmallHoleVox ? 28 : (R <= Rules.MediumHoleVox ? 90 : 240);
+		ClpFit(G, Lo - FIntVector(Margin), Hi + FIntVector(Margin), Cell, VoxelCm, Rules.MaxCells);
+		if (R <= Rules.MediumHoleVox) { return; }
+		// Grand trou : seulement une bande autour de chaque bord. Ailleurs, tenu.
+		G.Closed.SetNumZeroed(G.Size.X * G.Size.Y);
+		for (int32 Y = 0; Y < G.Size.Y; ++Y)
+		{
+			for (int32 X = 0; X < G.Size.X; ++X)
+			{
+				const int64 WX = G.MinVoxel.X + X * G.CellVox, WY = G.MinVoxel.Y + Y * G.CellVox;
+				bool bNear = false;
+				for (const VoxelCollapse::FHole& H : Holes)
+				{
+					const int64 DX = WX - H.Center.X, DY = WY - H.Center.Y, D2 = DX * DX + DY * DY;
+					const int64 In = FMath::Max(0, H.Radius - Margin), Ex = H.Radius + Margin;
+					bNear |= D2 >= In * In && D2 <= Ex * Ex;
+				}
+				G.Closed[X + Y * G.Size.X] = bNear ? 0 : 1;
+			}
+		}
+	}
+
+	/** Ce qui tombe, en voxels. Grosse cellule : tout son plein, plus le mince reste accroche autour d'elle. */
+	void ClpFalling(const FCollapseGrid& G, const TArray<uint8>& Falls, const FCollapseWorld& World, const FCollapseTicket& T, uint8 Flags, const TArray<const FVoxelPatch*>& Extra, FVoxelPatch& Out)
+	{
+		const int32 C = G.CellVox;
+		FIntVector Lo = G.Size, Hi(-1, -1, -1);
+		for (int32 i = 0; i < Falls.Num(); ++i)
+		{
+			if (!Falls[i]) { continue; }
+			const FIntVector P(i % G.Size.X, (i / G.Size.X) % G.Size.Y, i / (G.Size.X * G.Size.Y));
+			for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Min(Lo[A], P[A]); Hi[A] = FMath::Max(Hi[A], P[A]); }
+		}
+		if (C > 1) { for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Max(0, Lo[A] - 1); Hi[A] = FMath::Min(G.Size[A] - 1, Hi[A] + 1); } }
+		auto Goes = [&](int32 X, int32 Y, int32 Z)
+		{
+			const int32 I = G.At(X, Y, Z);
+			if (Falls[I]) { return true; }
+			if (C == 1 || G.Mat[I] != 0) { return false; }
+			bool bBy = false;
+			for (int32 k = 0; k < 6; ++k)
+			{
+				const int32 QX = X + (k == 0) - (k == 1), QY = Y + (k == 2) - (k == 3), QZ = Z + (k == 4) - (k == 5);
+				if (!G.Inside(QX, QY, QZ)) { continue; }
+				const int32 Q = G.At(QX, QY, QZ);
+				if (Falls[Q]) { bBy = true; }
+				else if (G.Mat[Q] != 0) { return false; }       // encore accroche a quelque chose qui tient
+			}
+			return bBy;
+		};
+		const FIntVector Min = G.MinVoxel + Lo * C, Max = G.MinVoxel + Hi * C + FIntVector(C - 1);
+		const int32 W = Max.X - Min.X + 1, H = Max.Y - Min.Y + 1, D = Max.Z - Min.Z + 1;
+		TArray<TArray<TPair<int32, FVoxelRun>>> Rows;
+		Rows.SetNum(H);
+		ParallelFor(TEXT("Voxel.Collapse.Falling"), H, 16, [&](int32 Y)
+		{
+			FClpReader R(World, T, Flags, Extra, FIntVector(Min.X, Min.Y + Y, Min.Z), FIntVector(Max.X, Min.Y + Y, Max.Z));
+			TArray<uint8> Col;
+			Col.SetNumUninitialized(D);
+			for (int32 X = 0; X < W; ++X)
+			{
+				const int32 GX = Lo.X + X / C, GY = Lo.Y + Y / C;
+				bool bAny = false, bRead = C == 1;
+				for (int32 GZ = Lo.Z; GZ <= Hi.Z; ++GZ)
+				{
+					if (!Goes(GX, GY, GZ)) { bAny = false; continue; }
+					if (!bRead) { R.Read(Min.X + X, Min.Y + Y, Min.Z, 1, D, Col.GetData()); bRead = true; }
+					for (int32 k = 0; k < C; ++k)
+					{
+						const int32 Z = (GZ - Lo.Z) * C + k;
+						const uint8 M = C == 1 ? G.Mat[G.At(GX, GY, GZ)] : Col[Z];
+						if (M == 0) { bAny = false; continue; }
+						if (bAny && Rows[Y].Last().Value.Material == M) { ++Rows[Y].Last().Value.Count; continue; }
+						FVoxelRun Run;
+						Run.Z = Min.Z + Z;
+						Run.Count = 1;
+						Run.Material = M;
+						Rows[Y].Emplace(X + Y * W, Run);
+						bAny = true;
+					}
+				}
+			}
+		}, EParallelForFlags::Unbalanced);
+		TArray<TPair<int32, FVoxelRun>> Flat;
+		for (TArray<TPair<int32, FVoxelRun>>& Row : Rows) { Flat.Append(Row); }
+		Out.Build(Min, Max, Flat);
+	}
+
+	/** Le sol sous la chute, avec tout ce qui est deja decide et sans ce qui tombe. */
+	void ClpFloor(const FVoxelPatch& Falling, const FCollapseWorld& World, const FCollapseTicket& T, const TArray<const FVoxelPatch*>& Extra, FCollapseFloor& Out)
+	{
+		const int32 Margin = FMath::Clamp((Falling.Max.Z - Falling.Min.Z) / 2, 20, 80);
+		Out.Min = FIntPoint(Falling.Min.X - Margin, Falling.Min.Y - Margin);
+		Out.Size = FIntPoint(Falling.Width() + 2 * Margin, Falling.Max.Y - Falling.Min.Y + 1 + 2 * Margin);
+		Out.Top.Init(MIN_int32, Out.Size.X * Out.Size.Y);
+		Out.Ceil.Init(MAX_int32, Out.Size.X * Out.Size.Y);
+		constexpr int32 Slab = 64, Deep = 4096;             // au plus 400 m de chute
+		ParallelFor(TEXT("Voxel.Collapse.Floor"), Out.Size.Y, 16, [&](int32 Y)
+		{
+			const int32 WY = Out.Min.Y + Y;
+			FClpReader R(World, T, ReadPlan | ReadBrushes, Extra, FIntVector(Out.Min.X, WY, Falling.Min.Z - Deep), FIntVector(Out.Min.X + Out.Size.X - 1, WY, Falling.Max.Z + Slab));
+			uint8 Col[Slab];
+			for (int32 X = 0; X < Out.Size.X; ++X)
+			{
+				const int32 WX = Out.Min.X + X, C = Out.At(X, Y);
+				const FVoxelRun* Runs = nullptr;
+				int32 NumRuns = 0;
+				if (WX >= Falling.Min.X && WX <= Falling.Max.X && WY >= Falling.Min.Y && WY <= Falling.Max.Y)
+				{
+					const int32 F = (WX - Falling.Min.X) + (WY - Falling.Min.Y) * Falling.Width();
+					Runs = Falling.Runs.GetData() + Falling.First[F];
+					NumRuns = Falling.First[F + 1] - Falling.First[F];
+				}
+				auto Falls = [&](int32 Z) { for (int32 i = 0; i < NumRuns; ++i) { if (Z >= Runs[i].Z && Z < Runs[i].Z + Runs[i].Count) { return true; } } return false; };
+				const int32 Start = NumRuns > 0 ? Runs[NumRuns - 1].Z + Runs[NumRuns - 1].Count - 1 : Falling.Max.Z;
+				for (int32 Hi = Start; Hi > Start - Deep && Out.Top[C] == MIN_int32; Hi -= Slab)
+				{
+					R.Read(WX, WY, Hi - Slab + 1, 1, Slab, Col);
+					for (int32 k = Slab - 1; k >= 0; --k)
+					{
+						const int32 Z = Hi - Slab + 1 + k;
+						if (Col[k] != 0 && !Falls(Z)) { Out.Top[C] = Z + 1; break; }
+					}
+				}
+				if (NumRuns > 0)
+				{
+					if (Out.Top[C] == MIN_int32) { Out.Top[C] = Start - Deep; }
+					R.Read(WX, WY, Start + 1, 1, Slab, Col);
+					for (int32 k = 0; k < Slab; ++k) { if (Col[k] != 0) { Out.Ceil[C] = Start + 1 + k; break; } }
+				}
+				else if (Out.Top[C] > Falling.Max.Z) { Out.Top[C] = MIN_int32; }       // un mur debout plus haut que la chute
+			}
+		}, EParallelForFlags::Unbalanced);
+	}
+}
+
+void VoxelCollapse::HolesOf(const FCollapseWorld& World, const FCollapseTicket& Ticket, TArray<FHole>& Out)
+{
+	Out.Reset();
+	if (!World.Brushes.IsValid()) { return; }
+	TArray<TPair<int32, FHole>> Found;
+	for (int32 i = 0; i < World.Brushes->Num(); ++i)
+	{
+		const FVoxelBrushOp& Op = World.Brushes->GetOp(i);
+		if (Op.Seq < Ticket.FromSeq || Op.Seq > Ticket.ToSeq || Op.MaterialId != 0) { continue; }
+		FHole H;
+		H.Center = Op.CenterVoxel;
+		H.Radius = Op.RadiusVoxels;
+		Found.Emplace(Op.Seq, H);
+	}
+	Found.Sort([](const TPair<int32, FHole>& A, const TPair<int32, FHole>& B) { return A.Key < B.Key; });
+	for (const TPair<int32, FHole>& P : Found) { Out.Add(P.Value); }
+}
+
+void VoxelCollapse::BuildingsTouched(const FCollapseWorld& World, const TArray<FHole>& Holes, const FVoxelPatch* Ground, TArray<int32>& OutIds)
+{
+	OutIds.Reset();
+	if (!World.Plan.IsValid()) { return; }
+	for (const FBuildingDesc& B : World.Plan->Buildings)
+	{
+		FIntVector Min, Max;
+		ClpBuildingBox(B, Min, Max);
+		bool bHit = false;
+		for (const FHole& H : Holes)
+		{
+			int64 D2 = 0;
+			for (int32 A = 0; A < 3; ++A)
+			{
+				const int64 D = H.Center[A] < Min[A] ? Min[A] - H.Center[A] : (H.Center[A] > Max[A] ? H.Center[A] - Max[A] : 0);
+				D2 += D * D;
+			}
+			bHit |= D2 <= (int64)H.Radius * H.Radius;
+		}
+		if (Ground && !Ground->IsEmpty())
+		{
+			bHit |= Min.X <= Ground->Max.X && Max.X >= Ground->Min.X && Min.Y <= Ground->Max.Y && Max.Y >= Ground->Min.Y && Min.Z <= Ground->Max.Z && Max.Z >= Ground->Min.Z;
+		}
+		if (bHit) { OutIds.Add(B.Id); }
+	}
+	OutIds.Sort();
+}
+
+namespace
+{
+	/** La forme d'un morceau, assez fine pour l'image. */
+	void ClpShape(const FCollapseGrid& G, FCollapsePiece& P)
+	{
+		const FIntVector Lo = FIntVector((P.Min.X - G.MinVoxel.X) / G.CellVox, (P.Min.Y - G.MinVoxel.Y) / G.CellVox, (P.Min.Z - G.MinVoxel.Z) / G.CellVox);
+		const FIntVector N = FIntVector((P.Max.X - P.Min.X) / G.CellVox + 1, (P.Max.Y - P.Min.Y) / G.CellVox + 1, (P.Max.Z - P.Min.Z) / G.CellVox + 1);
+		const int32 Step = FMath::Max(1, FMath::DivideAndRoundUp(FMath::Max3(N.X, N.Y, N.Z), 96));
+		P.ShapeVox = Step * G.CellVox;
+		P.ShapeSize = FIntVector(FMath::DivideAndRoundUp(N.X, Step), FMath::DivideAndRoundUp(N.Y, Step), FMath::DivideAndRoundUp(N.Z, Step));
+		P.Shape.SetNumZeroed(P.ShapeSize.X * P.ShapeSize.Y * P.ShapeSize.Z);
+		for (const int32 I : P.Cells)
+		{
+			const int32 X = (I % G.Size.X - Lo.X) / Step, Y = ((I / G.Size.X) % G.Size.Y - Lo.Y) / Step, Z = (I / (G.Size.X * G.Size.Y) - Lo.Z) / Step;
+			const int32 At = X + P.ShapeSize.X * (Y + P.ShapeSize.Y * Z);
+			if (P.Shape.IsValidIndex(At)) { P.Shape[At] = G.Mat[I]; }
+		}
+	}
+
+	/** Premiere moitie : qu'est-ce qui tombe ? Independante des autres batiments, donc faisable en parallele. */
+	void ClpDecide(const FCollapseWorld& World, const FCollapseTicket& T, const TArray<const FVoxelPatch*>& Ground, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out, FVoxelPatch& Falling)
+	{
+		Out.Ticket = T;
+		FCollapseGrid After;
+		uint8 Flags = ReadBrushes;
+		TArray<int32> Cuts;
+		TArray<VoxelCollapse::FHole> Holes;
+		if (T.Part == 0)
+		{
+			VoxelCollapse::HolesOf(World, T, Holes);
+			if (Holes.Num() == 0) { return; }
+			ClpGroundGrid(After, Holes, Rules, World.VoxelCm);
+		}
+		else
+		{
+			const FBuildingDesc* B = ClpBuilding(World, T.Part);
+			if (!B) { return; }
+			FIntVector Min, Max;
+			ClpBuildingBox(*B, Min, Max);
+			ClpFit(After, Min, Max, 1, World.VoxelCm, Rules.MaxCells);
+			Flags |= ReadPlan | Thin;
+			for (int32 F = 1; F < B->Floors; ++F) { Cuts.Add(B->BaseZ + F * B->FloorHeightVox); }
+		}
+		Out.Cells = (int32)After.Num();
+		Out.CellVox = After.CellVox;
+		FCollapseGrid Before = After;
+		ClpFill(After, World, T, Flags, Ground);
+		static const TArray<const FVoxelPatch*> Nothing;
+		ClpFill(Before, World, T, Flags | SkipHoles, Nothing);
+
+		TArray<uint8> Falls;
+		int32 N = 0;
+		if (T.WeakPerMille > 0)
+		{
+			// La pluie : rien n'a ete creuse. Tombe ce qui tenait, et ne tient plus avec une matiere plus faible.
+			FCollapseRules Weak = Rules;
+			for (int32* M : { &Weak.StoneM, &Weak.EarthM, &Weak.WoodM, &Weak.RubbleM }) { *M = FMath::Max(1, *M * T.WeakPerMille / 1000); }
+			FCollapseSupport Was, Now;
+			Impl.BuildSupport(After, Rules, Was);
+			Impl.BuildSupport(After, Weak, Now);
+			Falls = MoveTemp(Now.Falls);
+			for (int32 i = 0; i < Falls.Num(); ++i) { if (Falls[i] && Was.Falls[i]) { Falls[i] = 0; } N += Falls[i]; }
+		}
+		else { N = Impl.FindFalling(Before, After, Rules, Falls); }
+		if (T.Part != 0)
+		{
+			// Etat du batiment : ce qui manque par rapport a l'origine, et le point le plus faible.
+			FCollapseGrid Born = After;
+			FMemory::Memzero(Born.Mat.GetData(), Born.Mat.Num());
+			ClpFill(Born, World, T, ReadPlan | Thin, Nothing);
+			FCollapseGrid Left = After;
+			const int32 BaseCell = FMath::Max(0, (ClpBuilding(World, T.Part)->BaseZ - After.MinVoxel.Z) / After.CellVox);
+			int64 Was = 0, Now = 0;
+			for (int32 i = 0; i < Born.Mat.Num(); ++i)
+			{
+				if (Falls[i]) { Left.Mat[i] = 0; }
+				if (Born.Mat[i] == 0 || i / (After.Size.X * After.Size.Y) < BaseCell) { continue; }
+				++Was;
+				Now += Left.Mat[i] != 0;
+			}
+			// Le toit : la plus haute cellule pleine de chaque colonne d'origine est-elle encore la ?
+			const int32 Layer = After.Size.X * After.Size.Y;
+			int32 Tops = 0, Open = 0;
+			for (int32 c = 0; c < Layer; ++c)
+			{
+				for (int32 z = After.Size.Z - 1; z >= BaseCell; --z)
+				{
+					if (Born.Mat[c + z * Layer] == 0) { continue; }
+					++Tops;
+					Open += Left.Mat[c + z * Layer] == 0;
+					break;
+				}
+			}
+			Out.RoofPerMille = Tops > 0 ? (int32)((int64)Open * 1000 / Tops) : 0;
+			Out.MissingPerMille = Was > 0 ? (int32)((Was - Now) * 1000 / Was) : 0;
+			FCollapseSupport S;
+			Impl.BuildSupport(Left, Rules, S);
+			Out.MarginPerMille = S.MarginPerMille;
+		}
+		if (N == 0) { return; }
+		const int32 OneUp = After.Size.X * After.Size.Y;
+		for (int32 i = OneUp; i < Falls.Num() && !Out.bHeld; ++i) { Out.bHeld = Falls[i] && !Falls[i - OneUp] && After.Mat[i - OneUp] != 0; }
+		Impl.SplitPieces(After, Falls, Cuts, Rules, Out.Pieces);
+		for (FCollapsePiece& P : Out.Pieces) { ClpShape(After, P); }
+		ClpFalling(After, Falls, World, T, Flags, Ground, Falling);
+		Out.Fallen = Falling.CountSolid();
+	}
+
+	/** Qui serait dessous ? Douze points sur douze par etage, la ou l'on peut se tenir debout. */
+	void ClpUnder(const FCollapseWorld& World, const IVoxelCollapse& Impl, FCollapsePart& Out)
+	{
+		// Il craque parfois avant de ceder : tire du numero de la ligne, donc pareil partout.
+		uint32 H = HashCombineFast((uint32)Out.Ticket.ToSeq * 2654435761u, (uint32)Out.Ticket.Part * 40503u);
+		H ^= H >> 15;
+		Out.WarnSeconds = Out.Ticket.Part != 0 && Out.bHeld && H % 1000 < 400 ? 2 + (int32)((H >> 12) % 5) : 0;
+		const FBuildingDesc* B = Out.Ticket.Part != 0 ? ClpBuilding(World, Out.Ticket.Part) : nullptr;
+		if (!B || !Out.Patch.IsValid()) { return; }
+		const auto Frame = BuildingFrame(*B);
+		Out.Floors = FMath::Clamp(B->Floors, 1, 4);
+		for (int32 F = 0; F < Out.Floors; ++F)
+		{
+			const int32 Z = B->BaseZ + F * B->FloorHeightVox + 2;
+			int32 Points = 0, Under = 0;
+			int64 Depth = 0;
+			for (int32 k = 0; k < 144; ++k)
+			{
+				const FIntPoint P = Frame.PlanToWorld(B->MinXY.X + (2 * (k % 12) + 1) * B->SizeXY.X / 24, B->MinXY.Y + (2 * (k / 12) + 1) * B->SizeXY.Y / 24);
+				uint8 M = 0;
+				if (World.Plan->MaterialAt(FIntVector(P.X, P.Y, Z + 8), 0, M) && M != 0) { continue; }     // un mur, une cheminee
+				++Points;
+				int32 Over = Impl.BuriedDepth(*Out.Patch, FIntVector(P.X, P.Y, Z)) * World.VoxelCm;
+				if (F > 0 && Out.Patch->Find(P.X, P.Y, Z - 3, M) && M == 0)
+				{
+					// Le plancher est parti : il tombe avec, au milieu du tas.
+					Over = FMath::Max(Over, Impl.BuriedDepth(*Out.Patch, FIntVector(P.X, P.Y, B->BaseZ + 2)) * World.VoxelCm / 2);
+				}
+				if (Over >= 50) { ++Under; Depth += Over; }
+			}
+			Out.UnderPerMille[F] = Points > 0 ? Under * 1000 / Points : 0;
+			Out.DepthCm[F] = Under > 0 ? (int32)(Depth / Under) : 0;
+		}
+	}
+
+	/** Seconde moitie : ou vont les gravats ? Dans l'ordre fixe, chacun voit les precedents. */
+	void ClpDeposit(const FCollapseWorld& World, const TArray<const FVoxelPatch*>& Earlier, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out, const FVoxelPatch& Falling)
+	{
+		if (Falling.IsEmpty()) { return; }
+		FCollapseFloor Floor;
+		ClpFloor(Falling, World, Out.Ticket, Earlier, Floor);
+		for (FCollapsePiece& P : Out.Pieces)
+		{
+			int32 Top = MIN_int32;
+			for (int32 Y = P.Min.Y; Y <= P.Max.Y; Y += 5)
+			{
+				for (int32 X = P.Min.X; X <= P.Max.X; X += 5)
+				{
+					const int32 FX = X - Floor.Min.X, FY = Y - Floor.Min.Y;
+					if (FX >= 0 && FY >= 0 && FX < Floor.Size.X && FY < Floor.Size.Y) { const int32 V = Floor.Top[Floor.At(FX, FY)]; if (V <= P.Min.Z) { Top = FMath::Max(Top, V); } }
+				}
+			}
+			P.DropVox = Top == MIN_int32 ? 0 : P.Min.Z - Top;
+			P.Cells.Empty();
+		}
+		TSharedPtr<FVoxelPatch, ESPMode::ThreadSafe> Patch = MakeShared<FVoxelPatch, ESPMode::ThreadSafe>();
+		Out.Lost = Impl.PlaceRubble(Falling, Rules, Floor, *Patch);
+		Out.Patch = Patch;
+		ClpUnder(World, Impl, Out);
+	}
+}
+
+void VoxelCollapse::ResolvePart(const FCollapseWorld& World, const FCollapseTicket& Ticket, const TArray<FCollapsePart>& Earlier, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out)
+{
+	const double T0 = FPlatformTime::Seconds();
+	TArray<const FVoxelPatch*> Ground, All;
+	for (const FCollapsePart& P : Earlier)
+	{
+		if (!P.Patch.IsValid()) { continue; }
+		All.Add(P.Patch.Get());
+		if (P.Ticket.Part == 0) { Ground.Add(P.Patch.Get()); }
+	}
+	FVoxelPatch Falling;
+	ClpDecide(World, Ticket, Ground, Rules, Impl, Out, Falling);
+	ClpDeposit(World, All, Rules, Impl, Out, Falling);
+	Out.Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
+}
+
+void VoxelCollapse::ResolveYield(const FCollapseWorld& World, int32 BuildingId, int32 AtSeq, int32 WeakPerMille, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out)
+{
+	FCollapseTicket T;
+	T.FromSeq = T.ToSeq = AtSeq;
+	T.Part = BuildingId;
+	T.WeakPerMille = WeakPerMille;
+	ResolvePart(World, T, TArray<FCollapsePart>(), Rules, Impl, Out);
+}
+
+void VoxelCollapse::ResolveAll(const FCollapseWorld& World, int32 FromSeq, int32 ToSeq, const FCollapseRules& Rules, const IVoxelCollapse& Impl, TArray<FCollapsePart>& Out)
+{
+	Out.Reset();
+	if (!Rules.bEnabled) { return; }
+	FCollapseTicket T;
+	T.FromSeq = FromSeq;
+	T.ToSeq = ToSeq;
+	FCollapsePart Soil;
+	ResolvePart(World, T, Out, Rules, Impl, Soil);
+	const TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe> SoilPatch = Soil.Patch;
+	if (SoilPatch.IsValid()) { Out.Add(MoveTemp(Soil)); }
+
+	TArray<FHole> Holes;
+	HolesOf(World, T, Holes);
+	TArray<int32> Ids;
+	BuildingsTouched(World, Holes, SoilPatch.Get(), Ids);
+	TArray<const FVoxelPatch*> Ground;
+	if (SoilPatch.IsValid()) { Ground.Add(SoilPatch.Get()); }
+
+	// Par paquets de quatre : une grande grille prend une cinquantaine de megaoctets.
+	constexpr int32 Batch = 4;
+	TArray<TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe>> Done;
+	if (SoilPatch.IsValid()) { Done.Add(SoilPatch); }
+	for (int32 First = 0; First < Ids.Num(); First += Batch)
+	{
+		const int32 N = FMath::Min(Batch, Ids.Num() - First);
+		TArray<FCollapsePart> Parts;
+		TArray<FVoxelPatch> Falling;
+		Parts.SetNum(N);
+		Falling.SetNum(N);
+		ParallelFor(TEXT("Voxel.Collapse.Decide"), N, 1, [&](int32 i)
+		{
+			const double T0 = FPlatformTime::Seconds();
+			FCollapseTicket Mine = T;
+			Mine.Part = Ids[First + i];
+			ClpDecide(World, Mine, Ground, Rules, Impl, Parts[i], Falling[i]);
+			Parts[i].Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
+		});
+		for (int32 i = 0; i < N; ++i)
+		{
+			const double T0 = FPlatformTime::Seconds();
+			TArray<const FVoxelPatch*> All;
+			for (const TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe>& P : Done) { All.Add(P.Get()); }
+			ClpDeposit(World, All, Rules, Impl, Parts[i], Falling[i]);
+			if (Parts[i].Patch.IsValid()) { Done.Add(Parts[i].Patch); }
+			Parts[i].Ms += (FPlatformTime::Seconds() - T0) * 1000.0;
+			Out.Add(MoveTemp(Parts[i]));
+		}
+	}
+}
+
+int32 VoxelCollapse::CheckBuilding(const FCollapseWorld& World, int32 BuildingId, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out)
+{
+	const FBuildingDesc* B = ClpBuilding(World, BuildingId);
+	if (!B) { return 0; }
+	FIntVector Min, Max;
+	ClpBuildingBox(*B, Min, Max);
+	FCollapseGrid G;
+	ClpFit(G, Min, Max, 1, World.VoxelCm, Rules.MaxCells);
+	static const TArray<const FVoxelPatch*> Nothing;
+	ClpFill(G, World, FCollapseTicket(), ReadPlan | Thin, Nothing);
+	FCollapseSupport S;
+	Impl.BuildSupport(G, Rules, S);
+	Out.Cells = (int32)G.Num();
+	Out.CellVox = G.CellVox;
+	Out.MarginPerMille = S.MarginPerMille;
+	if (S.Fallen > 0)
+	{
+		FCollapseSupport Loose;
+		Impl.BuildSupport(G, ClpEndless(Rules), Loose);
+		Out.Loose = Loose.Fallen;
+		for (int32 i = 0; i < S.Falls.Num(); ++i) { if (S.Falls[i] && Loose.Falls[i]) { S.Falls[i] = 0; --S.Fallen; } }
+		if (S.Fallen > 0) { Impl.SplitPieces(G, S.Falls, TArray<int32>(), Rules, Out.Pieces); }
+	}
+	Out.Fallen = S.Fallen;
+	return S.Fallen;
+}
+
+int32 VoxelCollapse::CheckRelief(const FCollapseWorld& World, const FIntVector& Min, const FIntVector& SizeCells, int32 CellVox, const FCollapseRules& Rules, const IVoxelCollapse& Impl, int32& OutMargin, int32& OutLoose)
+{
+	FCollapseGrid G;
+	G.Init(Min, SizeCells, CellVox, World.VoxelCm);
+	static const TArray<const FVoxelPatch*> Nothing;
+	ClpFill(G, World, FCollapseTicket(), 0, Nothing);
+	FCollapseSupport S;
+	Impl.BuildSupport(G, Rules, S);
+	OutMargin = S.MarginPerMille;
+	OutLoose = 0;
+	if (S.Fallen > 0)
+	{
+		FCollapseSupport Loose;
+		Impl.BuildSupport(G, ClpEndless(Rules), Loose);
+		OutLoose = Loose.Fallen;
+	}
+	return S.Fallen - OutLoose;
+}
```

### `Source/VoxelModule/Private/Collapse/CollapseScene.cpp` (nouveau fichier)

Leur chute, la poussière, et leur disparition quand les voxels sont posés.

```diff
--- avant
+++ apres
@@ -0,0 +1,179 @@
+#include "CollapseScene.h"
+#include "ChunckManager.h"
+#include "Collapse/CollapseResolve.h"
+#include "Components/BoxComponent.h"
+#include "GameFramework/PlayerController.h"
+#include "Engine/World.h"
+#include "Particles/ParticleSystem.h"
+#include "Particles/ParticleSystemComponent.h"
+#include "RealtimeMeshComponent.h"
+#include "RealtimeMeshSimple.h"
+#include "UObject/ConstructorHelpers.h"
+
+ACollapseSceneActor::ACollapseSceneActor()
+{
+	PrimaryActorTick.bCanEverTick = true;
+	bReplicates = false;
+	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
+	static ConstructorHelpers::FObjectFinderOptional<UParticleSystem> SmokeFinder(TEXT("/Game/StarterContent/Particles/P_Smoke.P_Smoke"));
+	Smoke = SmokeFinder.Get();
+}
+
+void ACollapseSceneActor::EndPlay(const EEndPlayReason::Type Reason)
+{
+	for (FCollapseBlock& B : Blocks) { B.Task.Wait(); }
+	Super::EndPlay(Reason);
+}
+
+int32 ACollapseSceneActor::NumMoving() const
+{
+	int32 N = 0;
+	for (const FCollapseBlock& B : Blocks) { N += B.bBusy; }
+	return N;
+}
+
+bool ACollapseSceneActor::IsNear(const FVector& At) const
+{
+	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
+	{
+		const APlayerController* PC = It->Get();
+		if (!PC || !PC->IsLocalController()) { continue; }
+		FVector Eye;
+		FRotator Look;
+		PC->GetPlayerViewPoint(Eye, Look);
+		if (FVector::DistSquared(Eye, At) < SeeCm * SeeCm) { return true; }
+	}
+	return false;
+}
+
+FCollapseBlock* ACollapseSceneActor::Free()
+{
+	for (FCollapseBlock& B : Blocks) { if (!B.bBusy) { return &B; } }
+	if (Blocks.Num() == 0) { Blocks.Reserve(MaxBlocks); }     // jamais deplaces : un calcul en cours ne pointe que sur son propre resultat
+	return Blocks.Num() < MaxBlocks ? &Blocks.AddDefaulted_GetRef() : nullptr;
+}
+
+void ACollapseSceneActor::Dust(const FVector& At, double SizeCm)
+{
+	if (!Smoke) { return; }
+	const double Now = GetWorld()->GetTimeSeconds();
+	int32 Slot = INDEX_NONE;
+	for (int32 i = 0; i < Dusts.Num() && Slot == INDEX_NONE; ++i) { if (Now >= DustEnds[i] + 3.0) { Slot = i; } }
+	if (Slot == INDEX_NONE)
+	{
+		if (Dusts.Num() >= MaxDust) { return; }
+		UParticleSystemComponent* P = NewObject<UParticleSystemComponent>(this);
+		P->bAutoDestroy = false;
+		P->SetTemplate(Smoke);
+		P->SetupAttachment(RootComponent);
+		P->RegisterComponent();
+		Slot = Dusts.Add(P);
+		DustEnds.Add(0.0);
+	}
+	Dusts[Slot]->SetWorldLocation(At);
+	Dusts[Slot]->SetWorldScale3D(FVector(FMath::Clamp(SizeCm / 150.0, 1.5, 10.0)));
+	Dusts[Slot]->ActivateSystem(true);
+	DustEnds[Slot] = Now + 2.0;
+}
+
+void ACollapseSceneActor::Crack(const FCollapsePart& Part, AChunckManager& Manager)
+{
+	for (const FCollapsePiece& P : Part.Pieces)
+	{
+		const FVector At = FVector(P.Min + P.Max) * 0.5 * Manager.VoxelSize;
+		if (IsNear(At)) { Dust(FVector(At.X, At.Y, P.Min.Z * (double)Manager.VoxelSize), 200.0); }
+	}
+}
+
+void ACollapseSceneActor::Show(const FCollapsePart& Part, AChunckManager& Manager)
+{
+	const double Vox = Manager.VoxelSize;
+	for (int32 i = 0; i < Part.Pieces.Num(); ++i)
+	{
+		const FCollapsePiece& P = Part.Pieces[i];
+		const FVector Lo = FVector(P.Min) * Vox, Hi = FVector(P.Max + FIntVector(1)) * Vox, Mid = (Lo + Hi) * 0.5;
+		const double Size = (Hi - Lo).GetMax();
+		if (!IsNear(Mid)) { ++Direct; continue; }
+		FCollapseBlock* B = P.Shape.Num() > 0 ? Free() : nullptr;
+		if (!B) { ++Direct; Dust(Mid, Size); continue; }                 // trop de morceaux : les gravats, sous la poussiere
+		++Shown;
+		if (!B->Mesh)
+		{
+			B->Mesh = NewObject<URealtimeMeshComponent>(this);
+			B->Mesh->SetMobility(EComponentMobility::Movable);
+			B->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
+			B->Mesh->bVisibleInRayTracing = false;
+			B->Mesh->SetCanEverAffectNavigation(false);
+			B->Mesh->SetupAttachment(RootComponent);
+			B->Mesh->RegisterComponent();
+			if (URealtimeMeshSimple* M = B->Mesh->InitializeRealtimeMesh<URealtimeMeshSimple>()) { M->SetupMaterialSlot(0, TEXT("Piece"), Manager.VoxelMaterial); }
+			B->Box = NewObject<UBoxComponent>(this);
+			B->Box->SetMobility(EComponentMobility::Movable);
+			B->Box->SetupAttachment(RootComponent);
+			B->Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
+			B->Box->SetCanEverAffectNavigation(false);
+			B->Box->RegisterComponent();
+		}
+		B->bBusy = true;
+		B->Start = Lo;
+		B->Half = (Hi - Lo) * 0.5;
+		B->Drop = FMath::Clamp(P.DropVox * Vox + FMath::Min(B->Half.Z * 0.8, 400.0), 50.0, 40000.0);   // il s'enfonce dans ses propres gravats
+		B->Born = GetWorld()->GetTimeSeconds();
+		const uint32 H = HashCombineFast((uint32)Part.Ticket.ToSeq * 31u + (uint32)i, (uint32)Part.Ticket.Part);
+		B->Tilt = FRotator((int32)(H % 21) - 10, 0, (int32)((H >> 8) % 21) - 10);
+		B->Mesh->SetVisibility(false);
+		B->Mesh->SetWorldLocationAndRotation(Lo, FRotator::ZeroRotator);
+		B->Box->SetBoxExtent(B->Half * 0.8);
+		B->Box->SetWorldLocation(Mid);
+		B->Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
+		Dust(FVector(Mid.X, Mid.Y, Lo.Z), Size);
+
+		TSharedPtr<FChunckMeshData, ESPMode::ThreadSafe> Out = MakeShared<FChunckMeshData, ESPMode::ThreadSafe>();
+		B->Ready = Out;
+		B->Task = UE::Tasks::Launch(TEXT("Voxel.Collapse.Piece"), [Out, Shape = P.Shape, S = P.ShapeSize, Cell = P.ShapeVox, Vox]
+		{
+			TArray<FVoxelDataStructure> Pad;
+			Pad.SetNumZeroed((S.X + 2) * (S.Y + 2) * (S.Z + 2));
+			for (int32 z = 0; z < S.Z; ++z) { for (int32 y = 0; y < S.Y; ++y) { for (int32 x = 0; x < S.X; ++x) { Pad[(x + 1) + (S.X + 2) * ((y + 1) + (S.Y + 2) * (z + 1))].Material.Id = Shape[x + S.X * (y + S.Y * z)]; } } }
+			AChunckManager::GenerateGreedyMeshVolume(*Out, Pad, TArray<uint8>(), S.X, S.Y, S.Z, (float)(Cell * Vox));
+		});
+	}
+}
+
+void ACollapseSceneActor::Tick(float DeltaTime)
+{
+	Super::Tick(DeltaTime);
+	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_Collapse_Scene);
+	const double T0 = FPlatformTime::Seconds(), Now = GetWorld()->GetTimeSeconds();
+	for (FCollapseBlock& B : Blocks)
+	{
+		if (!B.bBusy) { continue; }
+		if (B.Ready.IsValid() && B.Task.IsCompleted() && (FPlatformTime::Seconds() - T0) * 1000.0 < 1.0)
+		{
+			URealtimeMeshSimple* M = Cast<URealtimeMeshSimple>(B.Mesh->GetRealtimeMesh());
+			if (M && !B.Ready->bIsEmpty)
+			{
+				static const FRealtimeMeshSectionGroupKey Key = FRealtimeMeshSectionGroupKey::Create(0, FName(TEXT("Piece")));
+				if (B.bHasGroup) { M->UpdateSectionGroup(Key, MoveTemp(B.Ready->Streams)); }
+				else { M->CreateSectionGroup(Key, MoveTemp(B.Ready->Streams)); B.bHasGroup = true; }
+				B.Mesh->SetVisibility(true);
+			}
+			B.Ready.Reset();
+		}
+		const double T = Now - B.Born, Fell = 490.0 * T * T;             // chute libre
+		const double Share = FMath::Clamp(Fell / FMath::Max(1.0, B.Drop), 0.0, 1.0);
+		const FQuat Q = FQuat::Slerp(FQuat::Identity, B.Tilt.Quaternion(), Share);
+		const FVector Mid = B.Start + B.Half - FVector(0, 0, FMath::Min(Fell, B.Drop));
+		B.Mesh->SetWorldLocationAndRotation(Mid - Q.RotateVector(B.Half), Q);
+		B.Box->SetWorldLocationAndRotation(Mid, Q);
+		if (Share < 1.0) { continue; }
+		// Arrive : les vrais gravats sont deja la, sous la poussiere.
+		Dust(FVector(Mid.X, Mid.Y, Mid.Z - B.Half.Z * 0.5), B.Half.GetMax() * 2.0);
+		B.Mesh->SetVisibility(false);
+		B.Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
+		B.bBusy = false;
+		B.Ready.Reset();
+	}
+	for (int32 i = 0; i < Dusts.Num(); ++i) { if (Now >= DustEnds[i] && Dusts[i]->IsActive()) { Dusts[i]->DeactivateSystem(); } }
+	WorstMs = FMath::Max(WorstMs, (FPlatformTime::Seconds() - T0) * 1000.0);
+}
```

### `Source/VoxelModule/Private/Collapse/CollapseScene.h` (nouveau fichier)

Les gros blocs animés.

```diff
--- avant
+++ apres
@@ -0,0 +1,61 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "GameFramework/Actor.h"
+#include "Tasks/Task.h"
+#include "FChunckMeshData.h"
+#include "CollapseScene.generated.h"
+
+struct FCollapsePart;
+class AChunckManager;
+class URealtimeMeshComponent;
+class UBoxComponent;
+class UParticleSystem;
+class UParticleSystemComponent;
+
+/** Un morceau en train de tomber. Seulement une image : les voxels sont deja decides. */
+USTRUCT()
+struct FCollapseBlock
+{
+	GENERATED_BODY()
+	UPROPERTY(Transient) TObjectPtr<URealtimeMeshComponent> Mesh;
+	UPROPERTY(Transient) TObjectPtr<UBoxComponent> Box;
+	FVector Start = FVector::ZeroVector;            // coin bas
+	FVector Half = FVector::ZeroVector;
+	FRotator Tilt = FRotator::ZeroRotator;
+	double Drop = 0.0;                              // cm
+	double Born = 0.0;
+	bool bBusy = false;
+	bool bHasGroup = false;
+	TSharedPtr<FChunckMeshData, ESPMode::ThreadSafe> Ready;
+	UE::Tasks::FTask Task;
+};
+
+/** Chacun chez soi, jamais replique : 64 morceaux au plus, et de la poussiere. */
+UCLASS(NotPlaceable, Transient)
+class ACollapseSceneActor : public AActor
+{
+	GENERATED_BODY()
+public:
+	ACollapseSceneActor();
+	void Show(const FCollapsePart& Part, AChunckManager& Manager);
+	void Crack(const FCollapsePart& Part, AChunckManager& Manager);
+	virtual void Tick(float DeltaTime) override;
+	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
+
+	int32 NumMoving() const;
+	int32 Shown = 0, Direct = 0;                    // tombes sous nos yeux ; poses tout de suite
+	double WorstMs = 0.0;
+
+private:
+	static constexpr int32 MaxBlocks = 64, MaxDust = 24;
+	static constexpr double SeeCm = 30000.0;        // 300 m
+	FCollapseBlock* Free();
+	void Dust(const FVector& At, double SizeCm);
+	bool IsNear(const FVector& At) const;
+
+	UPROPERTY(Transient) TArray<FCollapseBlock> Blocks;
+	UPROPERTY(Transient) TArray<TObjectPtr<UParticleSystemComponent>> Dusts;
+	TArray<double> DustEnds;
+	UPROPERTY() TObjectPtr<UParticleSystem> Smoke;
+};
```

### `Source/VoxelModule/Private/Collapse/Test/CollapseTest.cpp` (nouveau fichier)

Neuf essais, joués deux fois : ma version, la tienne.

```diff
--- avant
+++ apres
@@ -0,0 +1,365 @@
+#include "Collapse/CollapseResolve.h"
+#include "Collapse/VoxelCollapse.h"
+#include "Structs/FVoxelColumnQuery.h"
+#include "Persistence/WorldJournalSave.h"
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Chaque essai tourne sur les deux ecritures : VoxelSim.Collapse.Reference.* et VoxelSim.Collapse.Mine.*
+namespace
+{
+	/** Un petit monde dans une boite : sol de terre jusqu'a Ground, puis ce que l'on pose. */
+	struct FColTestBox
+	{
+		FCollapseGrid G;
+		FColTestBox(int32 X, int32 Y, int32 Z, int32 Ground, int32 CellVox = 1)
+		{
+			G.Init(FIntVector(0), FIntVector(X, Y, Z), CellVox, 10);
+			Fill(0, 0, 0, X - 1, Y - 1, Ground - 1, 3);
+		}
+		void Fill(int32 X0, int32 Y0, int32 Z0, int32 X1, int32 Y1, int32 Z1, uint8 M)
+		{
+			for (int32 Z = Z0; Z <= Z1; ++Z) { for (int32 Y = Y0; Y <= Y1; ++Y) { for (int32 X = X0; X <= X1; ++X) { G.Mat[G.At(X, Y, Z)] = M; } } }
+		}
+		/** Une maison : quatre murs de pierre, un plancher de bois, un toit. */
+		void House(int32 X0, int32 Y0, int32 Z0, int32 W, int32 D, int32 H)
+		{
+			Fill(X0, Y0, Z0, X0 + W, Y0 + D, Z0 + H, 8);
+			Fill(X0 + 3, Y0 + 3, Z0, X0 + W - 3, Y0 + D - 3, Z0 + H - 3, 0);
+			Fill(X0 + 3, Y0 + 3, Z0 + H / 2, X0 + W - 3, Y0 + D - 3, Z0 + H / 2 + 1, 7);
+			Fill(X0 + 10, Y0, Z0, X0 + 18, Y0 + 2, Z0 + 20, 0);      // une porte
+		}
+		void Carve(int32 CX, int32 CY, int32 CZ, int32 R)
+		{
+			for (int32 Z = 0; Z < G.Size.Z; ++Z) { for (int32 Y = 0; Y < G.Size.Y; ++Y) { for (int32 X = 0; X < G.Size.X; ++X)
+			{
+				if ((X - CX) * (X - CX) + (Y - CY) * (Y - CY) + (Z - CZ) * (Z - CZ) <= R * R) { G.Mat[G.At(X, Y, Z)] = 0; }
+			} } }
+		}
+		int32 Solid() const { int32 N = 0; for (const uint8 M : G.Mat) { N += M != 0; } return N; }
+	};
+
+	/** Ce qui tombe, en suites verticales, et le sol dessous. */
+	void ColTestFalling(const FCollapseGrid& G, const TArray<uint8>& Falls, FVoxelPatch& Out, FCollapseFloor& Floor)
+	{
+		TArray<TPair<int32, FVoxelRun>> Runs;
+		Floor.Min = FIntPoint(G.MinVoxel.X, G.MinVoxel.Y);
+		Floor.Size = FIntPoint(G.Size.X, G.Size.Y);
+		Floor.Top.Init(0, G.Size.X * G.Size.Y);
+		Floor.Ceil.Init(MAX_int32, G.Size.X * G.Size.Y);
+		for (int32 C = 0; C < G.Size.X * G.Size.Y; ++C)
+		{
+			int32 Highest = INDEX_NONE;
+			for (int32 Z = 0; Z < G.Size.Z; ++Z)
+			{
+				const int32 I = G.At(C % G.Size.X, C / G.Size.X, Z);
+				if (!Falls[I]) { continue; }
+				Highest = Z;
+				if (Runs.Num() > 0 && Runs.Last().Key == C && Runs.Last().Value.Z + Runs.Last().Value.Count == Z && Runs.Last().Value.Material == G.Mat[I]) { ++Runs.Last().Value.Count; continue; }
+				FVoxelRun R;
+				R.Z = Z; R.Count = 1; R.Material = G.Mat[I];
+				Runs.Emplace(C, R);
+			}
+			for (int32 Z = Highest == INDEX_NONE ? G.Size.Z - 1 : Highest; Z >= 0; --Z)
+			{
+				const int32 I = G.At(C % G.Size.X, C / G.Size.X, Z);
+				if (G.Mat[I] != 0 && !Falls[I]) { Floor.Top[C] = Z + 1; break; }
+			}
+			for (int32 Z = Highest + 1; Highest != INDEX_NONE && Z < G.Size.Z; ++Z) { if (G.Mat[G.At(C % G.Size.X, C / G.Size.X, Z)] != 0) { Floor.Ceil[C] = Z; break; } }
+		}
+		Out.Build(G.MinVoxel, G.MinVoxel + G.Size - FIntVector(1), Runs);
+	}
+
+	int32 ColTestCount(const TArray<uint8>& A) { int32 N = 0; for (const uint8 V : A) { N += V; } return N; }
+	void ColTestApply(FCollapseGrid& G, const FVoxelPatch& P)
+	{
+		for (int32 Y = 0; Y < G.Size.Y; ++Y) { for (int32 X = 0; X < G.Size.X; ++X)
+		{
+			P.ApplyColumn(G.MinVoxel.X + X, G.MinVoxel.Y + Y, G.MinVoxel.Z, 1, G.Size.Z, &G.Mat[G.At(X, Y, 0)], G.Size.X * G.Size.Y);
+		} }
+	}
+}
+
+#define COL_TEST(Class, Name) \
+	static bool Class##Body(FAutomationTestBase& T, const IVoxelCollapse& C); \
+	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class##Ref, "VoxelSim.Collapse.Reference." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
+	bool Class##Ref::RunTest(const FString&) { return Class##Body(*this, VoxelCollapse::Reference()); } \
+	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class##Mine, "VoxelSim.Collapse.Mine." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
+	bool Class##Mine::RunTest(const FString&) { return Class##Body(*this, VoxelCollapse::Mine()); } \
+	static bool Class##Body(FAutomationTestBase& T, const IVoxelCollapse& C)
+
+// 1) Une maison posee tient. Un cube en l'air ne tient pas. Ce qui touche le bord de la boite est tenu.
+COL_TEST(FColTestStands, "WhatStands")
+{
+	const FCollapseRules R;
+	FCollapseSupport S;
+	FColTestBox House(80, 80, 80, 10);
+	House.House(20, 20, 10, 40, 40, 50);
+	C.BuildSupport(House.G, R, S);
+	T.TestEqual(TEXT("une maison posee tient"), S.Fallen, 0);
+	T.TestTrue(FString::Printf(TEXT("elle a de la marge : %d pour mille"), S.MarginPerMille), S.MarginPerMille > 1500);
+
+	FColTestBox Air(40, 40, 40, 5);
+	Air.Fill(15, 15, 20, 20, 20, 25, 8);
+	C.BuildSupport(Air.G, R, S);
+	T.TestEqual(TEXT("un cube en l'air cede, entier"), S.Fallen, 216);
+
+	FColTestBox Edge(40, 40, 40, 5);
+	Edge.Fill(0, 15, 20, 20, 20, 25, 8);
+	C.BuildSupport(Edge.G, R, S);
+	T.TestEqual(TEXT("ce qui touche le bord est tenu"), S.Fallen, 0);
+	return true;
+}
+
+// 2) La seconde regle : assez de section pour le volume porte. Le seuil est exact.
+COL_TEST(FColTestThin, "TooLittleSupport")
+{
+	const FCollapseRules R;
+	for (const int32 Side : { 1, 2, 3, 4 })
+	{
+		// Un pilier de pierre de Side x Side voxels porte un bloc de 20 x 20 x 20 : 8 m3 pour 0,01 m2 par voxel.
+		FColTestBox B(40, 40, 50, 5);
+		B.Fill(18, 18, 5, 17 + Side, 17 + Side, 9, 8);
+		B.Fill(10, 10, 10, 29, 29, 29, 8);
+		FCollapseSupport S;
+		C.BuildSupport(B.G, R, S);
+		const bool bHolds = Side * Side * 60 * 100 >= 8000 * 10;       // section x resistance >= volume
+		T.TestEqual(FString::Printf(TEXT("pilier de %d x %d"), Side, Side), S.Fallen, bHolds ? 0 : 8000);
+	}
+	// Du bois porte moins que la pierre, des gravats presque rien.
+	T.TestTrue(TEXT("pierre > bois > terre > gravats"), R.ResistanceM(8) > R.ResistanceM(7) && R.ResistanceM(7) > R.ResistanceM(3) && R.ResistanceM(3) > R.ResistanceM(2));
+	return true;
+}
+
+// 3) Seulement ce que CE trou vient de detacher : une enseigne qui flottait deja reste.
+COL_TEST(FColTestNew, "OnlyNewlyDetachedFalls")
+{
+	const FCollapseRules R;
+	FColTestBox Before(80, 80, 80, 10);
+	Before.Fill(5, 5, 40, 9, 9, 44, 7);                              // flottait deja
+	Before.Fill(38, 38, 10, 41, 41, 39, 8);                          // un mat
+	Before.Fill(30, 30, 40, 49, 49, 45, 8);                          // sa tete
+	FColTestBox After = Before;
+	After.Carve(40, 40, 20, 6);
+	TArray<uint8> Falls;
+	const int32 N = C.FindFalling(Before.G, After.G, R, Falls);
+	T.TestTrue(TEXT("la tete tombe"), Falls[After.G.At(40, 40, 42)] != 0);
+	T.TestFalse(TEXT("l'enseigne reste"), Falls[After.G.At(7, 7, 42)] != 0);
+	T.TestEqual(TEXT("le compte est juste"), N, ColTestCount(Falls));
+	T.TestEqual(TEXT("sans trou, rien ne tombe"), C.FindFalling(Before.G, Before.G, R, Falls), 0);
+	return true;
+}
+
+// 4) Un voxel tombe, un voxel pose ; aucun gravat ne flotte ; rien n'est ecrit dans un mur debout.
+COL_TEST(FColTestLost, "NothingLost")
+{
+	const FCollapseRules R;
+	int32 Moved = 0;
+	for (int32 Seed = 0; Seed < 12; ++Seed)
+	{
+		FRandomStream Rng(900 + Seed);
+		FColTestBox Before(110, 110, 90, 12);
+		Before.House(30, 30, 12, 40, 44, 56);
+		Before.Fill(75, 20, 12, 77, 90, 40, 8);                      // un mur voisin, qui reste
+		FColTestBox After = Before;
+		// Deux gros trous au pied : il ne reste presque plus de murs en bas.
+		After.Carve(Rng.RandRange(40, 60), Rng.RandRange(38, 48), Rng.RandRange(12, 24), Rng.RandRange(27, 33));
+		After.Carve(Rng.RandRange(40, 60), Rng.RandRange(56, 66), Rng.RandRange(12, 24), Rng.RandRange(27, 33));
+		TArray<uint8> Falls;
+		const int32 N = C.FindFalling(Before.G, After.G, R, Falls);
+		if (N == 0) { continue; }
+		FVoxelPatch Falling, Out;
+		FCollapseFloor Floor;
+		ColTestFalling(After.G, Falls, Falling, Floor);
+		T.TestEqual(TEXT("tout ce qui tombe est liste"), Falling.CountSolid(), N);
+		const int32 Was = After.Solid();
+		T.TestEqual(TEXT("tout trouve une place"), C.PlaceRubble(Falling, R, Floor, Out), 0);
+		T.TestEqual(TEXT("autant de gravats que de chute"), Out.CountSolid(), N);
+		ColTestApply(After.G, Out);
+		T.TestEqual(TEXT("autant de matiere dans le monde"), After.Solid(), Was);
+		FCollapseSupport S;
+		FCollapseRules Endless = R;
+		Endless.StoneM = Endless.EarthM = Endless.WoodM = Endless.RubbleM = 1000000;
+		C.BuildSupport(After.G, Endless, S);
+		T.TestEqual(TEXT("aucun gravat en l'air"), S.Fallen, 0);
+		++Moved;
+	}
+	T.TestTrue(FString::Printf(TEXT("%d chutes essayees"), Moved), Moved >= 4);
+	return true;
+}
+
+// 5) Une tour de gravats s'etale : apres coup, aucune pente de plus de 35 degres (mesuree sur 50 cm).
+COL_TEST(FColTestSlope, "RubbleSpreads")
+{
+	const FCollapseRules R;
+	FColTestBox B(120, 120, 80, 5);
+	TArray<uint8> Falls;
+	Falls.SetNumZeroed((int32)B.G.Num());
+	B.Fill(55, 55, 10, 64, 64, 69, 8);
+	for (int32 i = 0; i < Falls.Num(); ++i) { Falls[i] = B.G.Mat[i] == 8 ? 1 : 0; }
+	FVoxelPatch Falling, Out;
+	FCollapseFloor Floor;
+	ColTestFalling(B.G, Falls, Falling, Floor);
+	T.TestEqual(TEXT("rien de perdu"), C.PlaceRubble(Falling, R, Floor, Out), 0);
+	T.TestEqual(TEXT("6 000 voxels"), Out.CountSolid(), 6000);
+	int32 Worst = 0, Top = 0;
+	auto Mean = [&](int32 X, int32 Y) { int32 S = 0; for (int32 k = 0; k < 25; ++k) { S += Floor.Top[Floor.At(X * 5 + k % 5, Y * 5 + k / 5)]; } return S; };
+	for (int32 Y = 0; Y < 23; ++Y) { for (int32 X = 0; X < 23; ++X)
+	{
+		Worst = FMath::Max3(Worst, FMath::Abs(Mean(X, Y) - Mean(X + 1, Y)), FMath::Abs(Mean(X, Y) - Mean(X, Y + 1)));
+		Top = FMath::Max(Top, Mean(X, Y) / 25 - 5);
+	} }
+	T.TestTrue(FString::Printf(TEXT("pente au plus 3,5 voxels sur 5 : %.2f"), Worst / 25.f), Worst <= 25 * 7 / 2 + 25);
+	T.TestTrue(FString::Printf(TEXT("un tas, plus une tour : %d voxels de haut au lieu de 60"), Top), Top < 25);
+	return true;
+}
+
+// 6) L'ordre des trous d'un meme lot ne change rien, et deux machines trouvent la meme somme.
+COL_TEST(FColTestSame, "CollapseSameOnClients")
+{
+	const FCollapseRules R;
+	uint32 Sum[2] = { 0, 0 };
+	for (int32 Pass = 0; Pass < 2; ++Pass)
+	{
+		FColTestBox Before(110, 110, 90, 12);
+		Before.House(30, 30, 12, 40, 44, 56);
+		FColTestBox After = Before;
+		const FIntVector Holes[3] = { FIntVector(50, 40, 20), FIntVector(50, 64, 20), FIntVector(40, 52, 16) };
+		for (int32 k = 0; k < 3; ++k) { const FIntVector H = Holes[Pass == 0 ? k : 2 - k]; After.Carve(H.X, H.Y, H.Z, 33); }
+		TArray<uint8> Falls;
+		if (!T.TestTrue(TEXT("ca tombe"), C.FindFalling(Before.G, After.G, R, Falls) > 0)) { return false; }
+		FVoxelPatch Falling, Out;
+		FCollapseFloor Floor;
+		ColTestFalling(After.G, Falls, Falling, Floor);
+		C.PlaceRubble(Falling, R, Floor, Out);
+		Sum[Pass] = Out.Checksum();
+	}
+	T.TestEqual(TEXT("meme somme"), Sum[0], Sum[1]);
+	return true;
+}
+
+// 7) De un a huit morceaux, coupes aux etages, sans rien oublier.
+COL_TEST(FColTestPieces, "AFewBigPieces")
+{
+	FCollapseRules R;
+	FColTestBox B(150, 150, 150, 5);
+	B.House(20, 20, 20, 100, 100, 110);
+	TArray<uint8> Falls;
+	Falls.SetNumZeroed((int32)B.G.Num());
+	int32 N = 0;
+	for (int32 i = 0; i < Falls.Num(); ++i) { if (i >= 5 * 150 * 150 && B.G.Mat[i] != 0) { Falls[i] = 1; ++N; } }
+	TArray<FCollapsePiece> Pieces;
+	C.SplitPieces(B.G, Falls, { 50, 80, 110 }, R, Pieces);
+	int32 Sum = 0;
+	for (const FCollapsePiece& P : Pieces) { Sum += P.Voxels; T.TestTrue(TEXT("une boite dans le bon sens"), P.Min.X <= P.Max.X && P.Min.Z <= P.Max.Z); }
+	T.TestTrue(FString::Printf(TEXT("de 1 a 8 morceaux : %d"), Pieces.Num()), Pieces.Num() >= 4 && Pieces.Num() <= 8);
+	T.TestEqual(TEXT("tout y est"), Sum, N);
+	return true;
+}
+
+// 8) Combien de gravats au-dessus de quelqu'un.
+COL_TEST(FColTestBuried, "HowDeep")
+{
+	FVoxelPatch P;
+	TArray<TPair<int32, FVoxelRun>> Runs;
+	FVoxelRun Air;  Air.Z = 30; Air.Count = 20; Air.Material = 0;
+	FVoxelRun Heap; Heap.Z = 10; Heap.Count = 24; Heap.Material = 2;
+	Runs.Emplace(0, Heap);
+	Runs.Emplace(1, Air);
+	P.Build(FIntVector(0, 0, 10), FIntVector(1, 0, 60), Runs);
+	T.TestEqual(TEXT("au sol, sous le tas"), C.BuriedDepth(P, FIntVector(0, 0, 10)), 24);
+	T.TestEqual(TEXT("a l'etage"), C.BuriedDepth(P, FIntVector(0, 0, 30)), 4);
+	T.TestEqual(TEXT("a cote"), C.BuriedDepth(P, FIntVector(1, 0, 10)), 0);
+	{
+		// Le plafond a tenu : les gravats sont a l'etage. Celui d'en bas n'a rien, celui d'en haut si.
+		FVoxelPatch Up;
+		TArray<TPair<int32, FVoxelRun>> Two;
+		FVoxelRun Stone; Stone.Z = 40; Stone.Count = 12; Stone.Material = 2;
+		FVoxelRun Wood;  Wood.Z = 52; Wood.Count = 5; Wood.Material = 7;
+		Two.Emplace(0, Stone);
+		Two.Emplace(0, Wood);
+		Up.Build(FIntVector(0, 0, 40), FIntVector(0, 0, 60), Two);
+		T.TestEqual(TEXT("sous un plafond qui a tenu"), C.BuriedDepth(Up, FIntVector(0, 0, 10)), 0);
+		T.TestEqual(TEXT("a l'etage, les deux matieres comptent"), C.BuriedDepth(Up, FIntVector(0, 0, 40)), 17);
+	}
+	T.TestEqual(TEXT("dehors"), C.BuriedDepth(P, FIntVector(9, 9, 10)), 0);
+	return true;
+}
+
+// 9) Vite : une maison en moins de 5 ms, un cube plein de 12,8 m en moins de 100.
+COL_TEST(FColTestSpeed, "Speed")
+{
+	const FCollapseRules R;
+	FCollapseSupport S;
+	FColTestBox House(126, 106, 90, 5);
+	House.House(3, 3, 5, 118, 98, 80);
+	double T0 = FPlatformTime::Seconds();
+	for (int32 k = 0; k < 5; ++k) { C.BuildSupport(House.G, R, S); }
+	const double HouseMs = (FPlatformTime::Seconds() - T0) * 200.0;
+	FColTestBox Cube(128, 128, 128, 128);
+	T0 = FPlatformTime::Seconds();
+	C.BuildSupport(Cube.G, R, S);
+	const double CubeMs = (FPlatformTime::Seconds() - T0) * 1000.0;
+	T.AddInfo(FString::Printf(TEXT("maison %.2f ms, cube plein %.1f ms"), HouseMs, CubeMs));
+	T.TestTrue(TEXT("maison"), HouseMs < 30.0);
+	T.TestTrue(TEXT("cube"), CubeMs < 200.0);
+	return true;
+}
+
+// ---- Une fois suffit : la sauvegarde et la lecture des colonnes ne dependent pas de l'ecriture choisie ----
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FColTestSaved, "VoxelSim.Collapse.SaveKeepsVoxels", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FColTestSaved::RunTest(const FString&)
+{
+	TSharedPtr<FVoxelPatch, ESPMode::ThreadSafe> P = MakeShared<FVoxelPatch, ESPMode::ThreadSafe>();
+	TArray<TPair<int32, FVoxelRun>> Runs;
+	for (int32 c = 0; c < 12; ++c) { FVoxelRun R; R.Z = -40 + c; R.Count = 5 + c; R.Material = c % 3 ? 2 : 0; Runs.Emplace(c, R); }
+	P->Build(FIntVector(-7, 100, -40), FIntVector(-4, 102, 0), Runs);
+	TArray<uint8> Bytes;
+	FMemoryWriter W(Bytes);
+	P->Serialize(W);
+	FVoxelPatch Q;
+	FMemoryReader Rd(Bytes);
+	Q.Serialize(Rd);
+	TestFalse(TEXT("lu"), Rd.IsError());
+	TestEqual(TEXT("meme somme apres relecture"), Q.Checksum(), P->Checksum());
+	Bytes.SetNum(Bytes.Num() / 2);
+	FMemoryReader Bad(Bytes);
+	FVoxelPatch Half;
+	Half.Serialize(Bad);
+	TestTrue(TEXT("un fichier coupe est refuse, sans planter"), Bad.IsError());
+
+	// Les renvois suivent quand les lignes sont renumerotees au chargement.
+	TArray<FVoxelBrushOp> Ops;
+	for (const int32 Seq : { 4, 9, 15 }) { FVoxelBrushOp O; O.Seq = Seq; O.RadiusVoxels = 3; Ops.Add(O); }
+	Ops[2].Type = EVoxelBrushType::Patch; Ops[2].PatchFrom = 9; Ops[2].PatchTo = 9; Ops[2].Patch = P;
+	FWorldJournalOps::RenumberBrushOps(Ops);
+	TestEqual(TEXT("debut"), Ops[2].PatchFrom, 1);
+	TestEqual(TEXT("fin"), Ops[2].PatchTo, 1);
+	TestEqual(TEXT("numero"), Ops[2].Seq, 2);
+
+	// Une ligne d'effondrement se lit comme un trou, dans l'ordre des numeros, a tous les niveaux de detail.
+	FVoxelBrushIndex Index;
+	Ops[2].CenterVoxel = FIntVector(-5, 101, -20); Ops[2].RadiusVoxels = 30; Ops[2].MaterialId = 1;
+	Index.Add(Ops[2]);
+	for (int32 X = -7; X <= -4; ++X)
+	{
+		uint8 One[41], Two[21];
+		FMemory::Memset(One, 9, sizeof(One));
+		FMemory::Memset(Two, 9, sizeof(Two));
+		VoxelColumn::ApplyBrushOps(Index, { 0 }, X, 101, -40, 41, One);
+		P->ApplyColumn(X, 101, -40, 2, 21, Two);
+		for (int32 k = 0; k < 41; ++k)
+		{
+			uint8 M = 9;
+			P->Find(X, 101, -40 + k, M);
+			TestEqual(TEXT("colonne"), (int32)One[k], (int32)M);
+			if (k % 2 == 0) { TestEqual(TEXT("colonne, un voxel sur deux"), (int32)Two[k / 2], (int32)M); }
+		}
+	}
+	return true;
+}
+#endif
```

### `Source/VoxelModule/Private/Collapse/VoxelCollapse.cpp` (nouveau fichier)

Le choix de la version, et ce que les deux partagent : sommes de contrôle, contenu d'une ligne de journal.

```diff
--- avant
+++ apres
@@ -0,0 +1,135 @@
+#include "Collapse/VoxelCollapse.h"
+#include "Collapse/CollapseReference.h"
+#include "Collapse/CollapseMine.h"
+#include "HAL/IConsoleManager.h"
+#include "Misc/Crc.h"
+
+static TAutoConsoleVariable<int32> CVarCollapseImpl(TEXT("Voxel.Collapse.Impl"), 0,
+	TEXT("Effondrement : 0 = version de reference, 1 = la tienne (FCollapseMine)."), ECVF_Default);
+
+int32 FCollapseRules::ResistanceM(uint8 Material) const
+{
+	switch (Material)
+	{
+	case 0: return 0;
+	case 1: case 3: return EarthM;      // herbe, terre, torchis
+	case 2: return RubbleM;             // gravier, gravats
+	case 7: return WoodM;
+	default: return StoneM;             // pierre, tuile, ardoise, calcaire (9 = aussi le chaume : meme numero)
+	}
+}
+
+uint8 FCollapseRules::RubbleOf(uint8 Material)
+{
+	switch (Material)
+	{
+	case 0: return 0;
+	case 1: case 3: return 3;
+	case 7: return 7;
+	default: return 2;
+	}
+}
+
+void FCollapseGrid::Init(const FIntVector& InMin, const FIntVector& InSize, int32 InCellVox, int32 InVoxelCm)
+{
+	MinVoxel = InMin;
+	Size = InSize;
+	CellVox = FMath::Max(1, InCellVox);
+	VoxelCm = FMath::Max(1, InVoxelCm);
+	Closed.Reset();
+	Mat.Reset();
+	Mat.SetNumZeroed((int32)Num());
+}
+
+bool FVoxelPatch::Find(int32 X, int32 Y, int32 Z, uint8& OutMaterial) const
+{
+	if (X < Min.X || Y < Min.Y || Z < Min.Z || X > Max.X || Y > Max.Y || Z > Max.Z || First.Num() == 0) { return false; }
+	const int32 C = (X - Min.X) + (Y - Min.Y) * Width();
+	for (int32 i = First[C]; i < First[C + 1]; ++i)
+	{
+		if (Z >= Runs[i].Z && Z < Runs[i].Z + Runs[i].Count) { OutMaterial = Runs[i].Material; return true; }
+	}
+	return false;
+}
+
+void FVoxelPatch::ApplyColumn(int32 X, int32 Y, int32 ZMin, int32 Step, int32 Count, uint8* Mats, int32 Stride) const
+{
+	if (X < Min.X || Y < Min.Y || X > Max.X || Y > Max.Y || First.Num() == 0 || Step <= 0) { return; }
+	const int32 C = (X - Min.X) + (Y - Min.Y) * Width();
+	for (int32 i = First[C]; i < First[C + 1]; ++i)
+	{
+		const FVoxelRun& R = Runs[i];
+		// Premier echantillon >= R.Z, dernier < R.Z + R.Count.
+		const int64 Lo = (int64)R.Z - ZMin, Hi = Lo + R.Count - 1;
+		if (Hi < 0) { continue; }
+		const int64 K0 = Lo <= 0 ? 0 : (Lo + Step - 1) / Step;
+		const int64 K1 = FMath::Min<int64>(Hi / Step, Count - 1);
+		for (int64 K = K0; K <= K1; ++K) { Mats[K * Stride] = R.Material; }
+	}
+}
+
+uint32 FVoxelPatch::Checksum() const
+{
+	uint32 Crc = FCrc::MemCrc32(&Min, sizeof(Min));
+	Crc = FCrc::MemCrc32(&Max, sizeof(Max), Crc);
+	Crc = FCrc::MemCrc32(First.GetData(), First.Num() * sizeof(int32), Crc);
+	for (const FVoxelRun& R : Runs)
+	{
+		const int32 V[3] = { R.Z, R.Count, R.Material };     // champ par champ : jamais les octets de bourrage
+		Crc = FCrc::MemCrc32(V, sizeof(V), Crc);
+	}
+	return Crc;
+}
+
+int32 FVoxelPatch::CountSolid() const
+{
+	int32 N = 0;
+	for (const FVoxelRun& R : Runs) { if (R.Material != 0) { N += R.Count; } }
+	return N;
+}
+
+void FVoxelPatch::Build(const FIntVector& InMin, const FIntVector& InMax, const TArray<TPair<int32, FVoxelRun>>& Sorted)
+{
+	Min = InMin;
+	Max = InMax;
+	const int32 Columns = Width() * (Max.Y - Min.Y + 1);
+	First.Reset();
+	First.SetNumZeroed(Columns + 1);
+	Runs.Reset(Sorted.Num());
+	for (const TPair<int32, FVoxelRun>& P : Sorted) { ++First[P.Key + 1]; Runs.Add(P.Value); }
+	for (int32 i = 0; i < Columns; ++i) { First[i + 1] += First[i]; }
+}
+
+void FVoxelPatch::Serialize(FArchive& Ar)
+{
+	Ar << Min << Max;
+	int32 N = Runs.Num();
+	Ar << N;
+	const int64 Columns = (int64)(Max.X - Min.X + 1) * (Max.Y - Min.Y + 1);
+	if (Ar.IsLoading())
+	{
+		// Un fichier ou un paquet abime ne doit jamais faire reserver des gigaoctets.
+		if (N < 0 || Columns < 0 || Columns > 16 * 1024 * 1024 || (int64)N * 7 > Ar.TotalSize() - Ar.Tell()) { Ar.SetError(); return; }
+		First.SetNumZeroed((int32)Columns + 1);
+		Runs.SetNum(N);
+	}
+	int32 At = 0;
+	for (int32 C = 0; C < (int32)Columns && !Ar.IsError(); ++C)
+	{
+		uint16 K = Ar.IsLoading() ? 0 : (uint16)(First[C + 1] - First[C]);
+		Ar << K;
+		if (Ar.IsLoading() && At + K > N) { Ar.SetError(); return; }
+		for (int32 i = 0; i < K; ++i, ++At)
+		{
+			FVoxelRun& R = Runs[At];
+			uint16 Count = (uint16)FMath::Min(R.Count, 65535);
+			Ar << R.Z << Count << R.Material;
+			R.Count = Count;
+		}
+		if (Ar.IsLoading()) { First[C + 1] = At; }
+	}
+}
+
+const IVoxelCollapse& VoxelCollapse::Reference() { static FCollapseReference I; return I; }
+const IVoxelCollapse& VoxelCollapse::Mine() { static FCollapseMine I; return I; }
+const IVoxelCollapse& VoxelCollapse::Current() { return CVarCollapseImpl.GetValueOnAnyThread() == 1 ? Mine() : Reference(); }
```

### `Source/VoxelModule/Private/Collapse/VoxelCollapseLink.cpp` (nouveau fichier)

Un client dont la somme diffère redemande les voxels.

```diff
--- avant
+++ apres
@@ -0,0 +1,64 @@
+#include "Collapse/VoxelCollapseLink.h"
+#include "Collapse/VoxelCollapseSubsystem.h"
+#include "ChunckManager.h"
+#include "GameFramework/PlayerController.h"
+#include "Serialization/MemoryWriter.h"
+
+UVoxelCollapseLink::UVoxelCollapseLink()
+{
+	PrimaryComponentTick.bCanEverTick = true;
+	SetIsReplicatedByDefault(true);
+}
+
+void UVoxelCollapseLink::BeginPlay()
+{
+	Super::BeginPlay();
+	const APlayerController* PC = Cast<APlayerController>(GetOwner());
+	UVoxelCollapseSubsystem* S = UVoxelCollapseSubsystem::Get(this);
+	if (!S || !PC || !PC->IsLocalController() || PC->HasAuthority()) { return; }
+	S->AskServer = [Weak = TWeakObjectPtr<UVoxelCollapseLink>(this)](int32 Seq) { if (Weak.IsValid()) { Weak->ServerAskPatch(Seq); } };
+}
+
+void UVoxelCollapseLink::ServerAskPatch_Implementation(int32 Seq)
+{
+	UVoxelCollapseSubsystem* S = UVoxelCollapseSubsystem::Get(this);
+	AChunckManager* M = S ? S->Manager() : nullptr;
+	if (!M || !M->BrushIndex.IsValid() || Budget <= 0 || Sending.Num() >= 8) { return; }   // un client ne peut pas faire travailler le serveur sans fin
+	for (int32 i = M->BrushIndex->Num() - 1; i >= 0; --i)
+	{
+		const FVoxelBrushOp& Op = M->BrushIndex->GetOp(i);
+		if (Op.Seq != Seq) { continue; }
+		if (Op.Type != EVoxelBrushType::Patch || !Op.Patch.IsValid()) { return; }
+		--Budget;
+		FSending& Out = Sending.AddDefaulted_GetRef();
+		Out.Seq = Seq;
+		FVoxelPatch Copy = *Op.Patch;
+		FMemoryWriter W(Out.Bytes);
+		Copy.Serialize(W);
+		return;
+	}
+}
+
+void UVoxelCollapseLink::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
+{
+	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
+	if (!GetOwner() || !GetOwner()->HasAuthority()) { return; }
+	const double Now = FPlatformTime::Seconds();
+	if (Now - LastGain >= 1.0) { LastGain = Now; Budget = FMath::Min(64, Budget + 1); }
+	if (Sending.Num() == 0) { return; }
+	FSending& Out = Sending[0];
+	const int32 Parts = FMath::DivideAndRoundUp(Out.Bytes.Num(), PartBytes), At = Out.Next * PartBytes;
+	ClientPatchPart(Out.Seq, Out.Next, Parts, TArray<uint8>(Out.Bytes.GetData() + At, FMath::Min(PartBytes, Out.Bytes.Num() - At)));
+	if (++Out.Next >= Parts) { Sending.RemoveAt(0); }
+}
+
+void UVoxelCollapseLink::ClientPatchPart_Implementation(int32 Seq, int32 Part, int32 Parts, const TArray<uint8>& Bytes)
+{
+	if (Part == 0) { Getting = Seq; Got = 0; Buffer.Reset(); }
+	if (Seq != Getting || Part != Got) { return; }
+	Buffer.Append(Bytes);
+	if (++Got < Parts) { return; }
+	if (UVoxelCollapseSubsystem* S = UVoxelCollapseSubsystem::Get(this)) { S->ReceivePatch(Seq, Buffer); }
+	Getting = -1;
+	Buffer.Empty();
+}
```

### `Source/VoxelModule/Private/Collapse/VoxelCollapseSubsystem.cpp` (nouveau fichier)

Recherche hors du fil du jeu, file d'attente, écriture par petits morceaux, contrôle.

```diff
--- avant
+++ apres
@@ -0,0 +1,492 @@
+#include "Collapse/VoxelCollapseSubsystem.h"
+#include "ChunckManager.h"
+#include "Collapse/VoxelCollapseLink.h"
+#include "CollapseScene.h"
+#include "Engine/World.h"
+#include "Async/ParallelFor.h"
+#include "EngineUtils.h"
+#include "GameFramework/PlayerController.h"
+#include "GameFramework/Pawn.h"
+#include "GameFramework/Character.h"
+#include "GameFramework/CharacterMovementComponent.h"
+#include "HAL/IConsoleManager.h"
+#include "Misc/App.h"
+#include "Structs/FTerrainGenerator.h"
+#include "Serialization/MemoryReader.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogVoxelCollapse, Log, All);
+
+static TAutoConsoleVariable<int32> CVarCollapseEnabled(TEXT("Voxel.Collapse.Enabled"), 1,
+	TEXT("1 = ce qu'un trou detache tombe. 0 = rien ne tombe (comme avant)."), ECVF_Default);
+static TAutoConsoleVariable<float> CVarCollapseBudget(TEXT("Voxel.Collapse.BudgetMs"), 2.f,
+	TEXT("Temps par image sur le fil du jeu pour ecrire les chutes."), ECVF_Default);
+
+UVoxelCollapseSubsystem* UVoxelCollapseSubsystem::Get(const UObject* WorldContext)
+{
+	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
+	return W ? W->GetSubsystem<UVoxelCollapseSubsystem>() : nullptr;
+}
+
+AChunckManager* UVoxelCollapseSubsystem::Manager()
+{
+	if (!ManagerPtr.IsValid() && GetWorld() && GetWorld()->IsGameWorld())
+	{
+		for (TActorIterator<AChunckManager> It(GetWorld()); It; ++It)
+		{
+			ManagerPtr = *It;
+			It->OnBrushOpCommitted.AddUObject(this, &UVoxelCollapseSubsystem::HandleHole);
+			It->OnPatchNeeded.AddUObject(this, &UVoxelCollapseSubsystem::HandleNeeded);
+			OnPieces.AddWeakLambda(this, [this](const FCollapsePart& P) { if (ACollapseSceneActor* S = Scene()) { S->Show(P, *ManagerPtr); } });
+			OnCrack.AddWeakLambda(this, [this](const FCollapsePart& P) { if (ACollapseSceneActor* S = Scene()) { S->Crack(P, *ManagerPtr); } });
+			break;
+		}
+	}
+	return ManagerPtr.Get();
+}
+
+ACollapseSceneActor* UVoxelCollapseSubsystem::Scene()
+{
+	if (GetWorld()->GetNetMode() == NM_DedicatedServer || !ManagerPtr.IsValid()) { return nullptr; }
+	if (!ScenePtr.IsValid())
+	{
+		FActorSpawnParameters Params;
+		Params.ObjectFlags |= RF_Transient;
+		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
+		ScenePtr = GetWorld()->SpawnActor<ACollapseSceneActor>(ACollapseSceneActor::StaticClass(), FTransform::Identity, Params);
+	}
+	return ScenePtr.Get();
+}
+
+void UVoxelCollapseSubsystem::Deinitialize()
+{
+	// Les calculs en cours ne touchent que leur photo du monde ; on les attend pour ne pas quitter sous eux.
+	Task.Wait();
+	RedoTask.Wait();
+	StateTask.Wait();
+	Super::Deinitialize();
+}
+
+void UVoxelCollapseSubsystem::HandleHole(const FVoxelBrushOp& Op)
+{
+	AChunckManager* M = ManagerPtr.Get();
+	if (!M || !M->HasAuthority() || Op.MaterialId != 0 || CVarCollapseEnabled.GetValueOnGameThread() == 0 || !Rules.bEnabled) { return; }
+	if (PendingFrom < 0) { PendingFrom = Op.Seq; }       // les trous suivants rejoignent le meme lot
+}
+
+void UVoxelCollapseSubsystem::Start()
+{
+	AChunckManager* M = ManagerPtr.Get();
+	const int32 From = PendingFrom, To = M->LastBrushSeq();
+	PendingFrom = -1;
+	TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
+	M->SnapshotForCollapse(FIntVector(MIN_int32 / 2), FIntVector(MAX_int32 / 2), *Photo);
+	Running = MakeShared<FCollapseNews, ESPMode::ThreadSafe>();
+	++NumSearches;
+	const FCollapseRules R = Rules;
+	const IVoxelCollapse* Impl = &VoxelCollapse::Current();
+	Task = UE::Tasks::Launch(TEXT("Voxel.Collapse"), [Photo, News = Running, R, Impl, From, To]
+	{
+		const double T0 = FPlatformTime::Seconds();
+		FCollapseTicket T;
+		T.FromSeq = From;
+		T.ToSeq = To;
+		VoxelCollapse::HolesOf(*Photo, T, News->Holes);
+		VoxelCollapse::ResolveAll(*Photo, From, To, R, *Impl, News->Parts);
+		News->Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
+	}, UE::Tasks::ETaskPriority::BackgroundNormal);
+}
+
+bool UVoxelCollapseSubsystem::IsOn() const { return Rules.bEnabled && CVarCollapseEnabled.GetValueOnGameThread() != 0 && ManagerPtr.IsValid(); }
+
+void UVoxelCollapseSubsystem::AskStates(TArray<int32> BuildingIds, TFunction<void(const TArray<FCollapsePart>&)> Then)
+{
+	AChunckManager* M = Manager();
+	if (!M || States.IsValid() || BuildingIds.Num() == 0) { return; }
+	TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
+	M->SnapshotForCollapse(FIntVector(MIN_int32 / 2), FIntVector(MAX_int32 / 2), *Photo);
+	States = MakeShared<TArray<FCollapsePart>, ESPMode::ThreadSafe>();
+	StatesThen = MoveTemp(Then);
+	const FCollapseRules R = Rules;
+	const IVoxelCollapse* Impl = &VoxelCollapse::Current();
+	StateTask = UE::Tasks::Launch(TEXT("Voxel.Collapse.States"), [Photo, Out = States, Ids = MoveTemp(BuildingIds), R, Impl]
+	{
+		Out->SetNum(Ids.Num());
+		constexpr int32 Batch = 4;
+		for (int32 First = 0; First < Ids.Num(); First += Batch)
+		{
+			ParallelFor(FMath::Min(Batch, Ids.Num() - First), [&](int32 k)
+			{
+				FCollapseTicket T;
+				T.FromSeq = T.ToSeq = MAX_int32;                // aucun trou n'est « nouveau » : rien ne tombe, on lit seulement l'etat
+				T.Part = Ids[First + k];
+				VoxelCollapse::ResolvePart(*Photo, T, TArray<FCollapsePart>(), R, *Impl, (*Out)[First + k]);
+			});
+		}
+	}, UE::Tasks::ETaskPriority::BackgroundNormal);
+}
+
+void UVoxelCollapseSubsystem::StartYield()
+{
+	AChunckManager* M = ManagerPtr.Get();
+	const int32 Id = YieldIds[0], At = M->LastBrushSeq();
+	YieldIds.RemoveAt(0);
+	if (CVarCollapseEnabled.GetValueOnGameThread() == 0 || !Rules.bEnabled) { return; }
+	TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
+	M->SnapshotForCollapse(FIntVector(MIN_int32 / 2), FIntVector(MAX_int32 / 2), *Photo);
+	Running = MakeShared<FCollapseNews, ESPMode::ThreadSafe>();
+	Running->bYield = true;
+	++NumSearches;
+	const FCollapseRules R = Rules;
+	const IVoxelCollapse* Impl = &VoxelCollapse::Current();
+	Task = UE::Tasks::Launch(TEXT("Voxel.Collapse.Yield"), [Photo, News = Running, R, Impl, Id, At]
+	{
+		const double T0 = FPlatformTime::Seconds();
+		// De plus en plus faible, jusqu'a ce que quelque chose cede : au pire, il ne porte plus rien.
+		for (const int32 Weak : { 660, 330, 100, 10 })
+		{
+			FCollapsePart P;
+			VoxelCollapse::ResolveYield(*Photo, Id, At, Weak, R, *Impl, P);
+			if (P.Fallen == 0 && Weak > 10) { continue; }
+			News->Parts.Add(MoveTemp(P));
+			break;
+		}
+		News->Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
+	}, UE::Tasks::ETaskPriority::BackgroundNormal);
+}
+
+void UVoxelCollapseSubsystem::Commit(double BudgetMs)
+{
+	AChunckManager* M = ManagerPtr.Get();
+	const double T0 = FPlatformTime::Seconds();
+	while (Queue.Num() > 0)
+	{
+		// Les chutes s'ecrivent dans l'ordre du calcul : celui qui craque fait attendre les suivants, six secondes au plus.
+		if (Queue[0].WarnSeconds > 0)
+		{
+			if (HoldUntil == 0.0) { HoldUntil = DecidedAt + Queue[0].WarnSeconds; OnCrack.Broadcast(Queue[0]); }
+			if (T0 < HoldUntil) { break; }
+		}
+		HoldUntil = 0.0;
+		const double T1 = FPlatformTime::Seconds();
+		FCollapsePart P = MoveTemp(Queue[0]);
+		Queue.RemoveAt(0);
+		FVoxelBrushOp Op;
+		Op.PatchFrom = P.Ticket.FromSeq;
+		Op.PatchTo = P.Ticket.ToSeq;
+		Op.PatchPart = P.Ticket.Part;
+		Op.PatchVersion = P.Ticket.Packed();
+		Op.Patch = P.Patch;
+		M->CommitPatch(Op);
+		OnPieces.Broadcast(P);
+		++NumFalls;
+		WorstCommitMs = FMath::Max(WorstCommitMs, (FPlatformTime::Seconds() - T1) * 1000.0);
+		if ((FPlatformTime::Seconds() - T0) * 1000.0 >= BudgetMs) { break; }
+	}
+}
+
+void UVoxelCollapseSubsystem::Tick(float DeltaTime)
+{
+	Super::Tick(DeltaTime);
+	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_Collapse_Tick);
+	AChunckManager* M = Manager();
+	if (!M || !M->HasAuthority()) { return; }
+	if (Bench.Stage > 0) { TickBench(); }
+	if (GetWorld()->GetNetMode() != NM_Standalone)
+	{
+		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
+		{
+			APlayerController* PC = It->Get();
+			if (!PC || PC->IsLocalController() || PC->FindComponentByClass<UVoxelCollapseLink>()) { continue; }
+			UVoxelCollapseLink* Link = NewObject<UVoxelCollapseLink>(PC, TEXT("VoxelCollapseLink"));
+			Link->RegisterComponent();
+		}
+	}
+
+	if (States.IsValid() && StateTask.IsCompleted())
+	{
+		const TSharedPtr<TArray<FCollapsePart>, ESPMode::ThreadSafe> Got = States;
+		TFunction<void(const TArray<FCollapsePart>&)> Then = MoveTemp(StatesThen);
+		States.Reset();
+		if (Then) { Then(*Got); }
+	}
+	if (Running.IsValid() && Task.IsCompleted())
+	{
+		const TSharedPtr<FCollapseNews, ESPMode::ThreadSafe> News = Running;
+		Running.Reset();
+		WorstSearchMs = FMath::Max(WorstSearchMs, News->Ms);
+		int32 Fallen = 0, Lost = 0, Falls = 0;
+		for (const FCollapsePart& P : News->Parts) { Fallen += P.Fallen; Lost += P.Lost; Falls += P.Patch.IsValid(); }
+		if (News->Parts.Num() > 0)
+		{
+			UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | %d trous, %d batiments touches, %d chutes, %d voxels (%.1f m3), %d sans place, calcul %.0f ms hors du jeu"),
+				News->Holes.Num(), News->Parts.Num(), Falls, Fallen, Fallen * 0.001, Lost, News->Ms);
+		}
+		DecidedAt = FPlatformTime::Seconds();
+		OnDecided.Broadcast(*News);
+		for (FCollapsePart& P : News->Parts) { if (P.Patch.IsValid() && !P.Patch->IsEmpty()) { Queue.Add(MoveTemp(P)); } }
+		// L'ordre d'ecriture ne change pas le resultat ? Si : deux tas voisins se recouvrent. On garde donc l'ordre du calcul.
+	}
+	if (Queue.Num() > 0) { Commit(CVarCollapseBudget.GetValueOnGameThread()); }
+	else if (PendingFrom >= 0 && !Running.IsValid()) { Start(); }
+	else if (YieldIds.Num() > 0 && !Running.IsValid()) { StartYield(); }
+}
+
+// ---------------- Mesure ----------------
+
+void UVoxelCollapseSubsystem::StartBench(int32 Buildings, double RadiusM, const FVector2D& AtM)
+{
+	Bench = FBench();
+	Bench.Stage = 1;
+	Bench.Buildings = Buildings;
+	Bench.RadiusM = RadiusM;
+	Bench.AtM = AtM;
+	Bench.Began = FPlatformTime::Seconds();
+}
+
+void UVoxelCollapseSubsystem::TickBench()
+{
+	AChunckManager* M = ManagerPtr.Get();
+	const double Now = FPlatformTime::Seconds(), Ms = FApp::GetDeltaTime() * 1000.0;
+	const int32 k = Bench.Stage - 1;
+	++Bench.Frames[k];
+	Bench.Sum[k] += Ms;
+	Bench.Worst[k] = FMath::Max(Bench.Worst[k], Ms);
+	Bench.Over33[k] += Ms > 33.0;
+	if (Bench.Stage == 1)
+	{
+		if (Now - Bench.Began < 10.0) { return; }
+		Bench.Stage = 2;
+		Bench.Began = Now;
+		int32 Done = 0;
+		const double Vox = M->VoxelSize;
+		if (Bench.Buildings > 0 && M->SettlementPlan.IsValid())
+		{
+			TArray<const FBuildingDesc*> Near;
+			const FVector2D At = Bench.AtM * 100.0 / Vox;
+			for (const FBuildingDesc& B : M->SettlementPlan->Buildings) { if (B.Floors > 0) { Near.Add(&B); } }
+			Near.Sort([At](const FBuildingDesc& A, const FBuildingDesc& B) { const double DA = FVector2D::DistSquared(FVector2D(BuildingCenterXY(A)), At), DB = FVector2D::DistSquared(FVector2D(BuildingCenterXY(B)), At); return DA != DB ? DA < DB : A.Id < B.Id; });
+			for (; Done < Bench.Buildings && Done < Near.Num(); ++Done)
+			{
+				const FBuildingDesc& B = *Near[Done];
+				const FIntPoint C = BuildingCenterXY(B);
+				Bench.Holes.Emplace(FVector(C.X, C.Y, B.BaseZ) * Vox, (float)(FMath::Min(B.SizeXY.X, B.SizeXY.Y) * 0.55 * Vox / 100.0));
+			}
+		}
+		else
+		{
+			FCollapseWorld Photo;
+			M->SnapshotForCollapse(FIntVector(0), FIntVector(-1), Photo);
+			FTerrainGenerator Gen;
+			Gen.SetConfig(Photo.Terrain);
+			const FVector2D At = Bench.AtM * 100.0;
+			M->CarveSphereAt(FVector(At, Gen.ComputeHeight((float)(At.X / Vox), (float)(At.Y / Vox)) * Vox), (float)Bench.RadiusM);
+		}
+		UE_LOG(LogVoxelCollapse, Display, TEXT("MESURE | %d trous, deux par image ; preparation %.1f ms"), FMath::Max(1, Done), (FPlatformTime::Seconds() - Now) * 1000.0);
+		return;
+	}
+	for (int32 n = 0; n < 2 && Bench.Holes.Num() > 0; ++n)
+	{
+		const TPair<FVector, float> H = Bench.Holes.Pop(EAllowShrinking::No);
+		M->CarveSphereAt(H.Key, H.Value);
+	}
+	if (Ms > 33.0) { UE_LOG(LogVoxelCollapse, Display, TEXT("MESURE | image de %.0f ms, %.1f s apres ; %d parties a ecrire, %d en mouvement"), Ms, Now - Bench.Began, Queue.Num(), Scene() ? Scene()->NumMoving() : 0); }
+	const ACollapseSceneActor* S = Scene();
+	if (Bench.Holes.Num() > 0 || !IsIdle() || (S && S->NumMoving() > 0)) { Bench.Quiet = 0.0; }
+	else if (Bench.Quiet == 0.0) { Bench.Quiet = Now; }
+	if (Now - Bench.Began < 120.0 && (Bench.Quiet == 0.0 || Now - Bench.Quiet < 5.0)) { return; }
+	const double A = Bench.Sum[0] / FMath::Max(1, Bench.Frames[0]), B = Bench.Sum[1] / FMath::Max(1, Bench.Frames[1]);
+	UE_LOG(LogVoxelCollapse, Display, TEXT("MESURE | calme : %.2f ms en moyenne, pire %.1f, %d images de plus de 33 ms sur %d. Pendant %.0f s : %.2f ms (%+.2f), pire %.1f, %d images de plus de 33 ms sur %d. %d chutes, pire ecriture %.2f ms, pire recherche %.0f ms (autre fil)"),
+		A, Bench.Worst[0], Bench.Over33[0], Bench.Frames[0], Now - Bench.Began, B, B - A, Bench.Worst[1], Bench.Over33[1], Bench.Frames[1], NumFalls, WorstCommitMs, WorstSearchMs);
+	Bench.Stage = 0;
+}
+
+// ---------------- CLIENT ----------------
+
+void UVoxelCollapseSubsystem::HandleNeeded(const FVoxelBrushOp& Op)
+{
+	AChunckManager* M = ManagerPtr.Get();
+	if (!M || M->HasAuthority()) { return; }
+	if (NeededSeq != Op.Seq)
+	{
+		NeededSeq = Op.Seq;
+		bAsked = false;
+		Redo.Reset();
+		if (FCollapseTicket::VersionOf(Op.PatchVersion) != VoxelCollapse::AlgorithmVersion) { bAsked = true; if (AskServer) { AskServer(Op.Seq); } return; }
+		TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
+		M->SnapshotForCollapse(FIntVector(MIN_int32 / 2), FIntVector(MAX_int32 / 2), *Photo);
+		FCollapseTicket T;
+		T.FromSeq = Op.PatchFrom;
+		T.ToSeq = Op.PatchTo;
+		T.Part = Op.PatchPart;
+		T.WeakPerMille = FCollapseTicket::WeakOf(Op.PatchVersion);
+		// Les parties deja ecrites du meme lot : leur contenu est dans l'index, avec un Seq superieur a PatchTo.
+		TArray<FCollapsePart> Earlier;
+		if (Photo->Brushes.IsValid())
+		{
+			TArray<TPair<int32, int32>> Found;
+			for (int32 i = 0; i < Photo->Brushes->Num(); ++i)
+			{
+				const FVoxelBrushOp& O = Photo->Brushes->GetOp(i);
+				if (O.Type == EVoxelBrushType::Patch && O.PatchFrom == T.FromSeq && O.PatchTo == T.ToSeq && O.Seq < Op.Seq) { Found.Emplace(O.Seq, i); }
+			}
+			Found.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key < B.Key; });
+			for (const TPair<int32, int32>& F : Found)
+			{
+				FCollapsePart& P = Earlier.AddDefaulted_GetRef();
+				P.Ticket.Part = Photo->Brushes->GetOp(F.Value).PatchPart;
+				P.Patch = Photo->Brushes->GetOp(F.Value).Patch;
+			}
+		}
+		Redo = MakeShared<FCollapsePart, ESPMode::ThreadSafe>();
+		const FCollapseRules R = Rules;
+		const IVoxelCollapse* Impl = &VoxelCollapse::Current();
+		RedoTask = UE::Tasks::Launch(TEXT("Voxel.Collapse.Redo"), [Photo, T, Earlier = MoveTemp(Earlier), R, Impl, Out = Redo]
+		{
+			VoxelCollapse::ResolvePart(*Photo, T, Earlier, R, *Impl, *Out);
+		}, UE::Tasks::ETaskPriority::BackgroundNormal);
+		return;
+	}
+	if (!Redo.IsValid() || !RedoTask.IsCompleted() || bAsked) { return; }
+	if (Redo->Patch.IsValid() && Redo->Patch->Checksum() == Op.PatchCheck)
+	{
+		M->SetPendingPatch(Op.Seq, Redo->Patch);
+		OnPieces.Broadcast(*Redo);
+		++NumFalls;
+		return;
+	}
+	++NumMismatch;
+	bAsked = true;
+	UE_LOG(LogVoxelCollapse, Warning, TEXT("EFFONDREMENT | ligne %d : somme differente de celle du serveur, contenu demande"), Op.Seq);
+	if (AskServer) { AskServer(Op.Seq); }
+}
+
+void UVoxelCollapseSubsystem::ReceivePatch(int32 Seq, const TArray<uint8>& Bytes)
+{
+	AChunckManager* M = ManagerPtr.Get();
+	if (!M || M->HasAuthority()) { return; }
+	TSharedPtr<FVoxelPatch, ESPMode::ThreadSafe> P = MakeShared<FVoxelPatch, ESPMode::ThreadSafe>();
+	FMemoryReader Ar(Bytes);
+	P->Serialize(Ar);
+	if (!Ar.IsError()) { M->SetPendingPatch(Seq, P); }
+}
+
+// ---------------- Commandes ----------------
+
+#if !UE_BUILD_SHIPPING
+/** Pour les photos : se placer a cote d'un lieu et le regarder. En metres. */
+static void CollapseLook(const TArray<FString>& Args, UWorld* World)
+{
+	UVoxelCollapseSubsystem* S = World ? World->GetSubsystem<UVoxelCollapseSubsystem>() : nullptr;
+	AChunckManager* M = S ? S->Manager() : nullptr;
+	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
+	ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
+	if (!M || !Me || World->GetNetMode() == NM_Client || Args.Num() < 2) { return; }
+	const double Away = Args.Num() > 2 ? FCString::Atod(*Args[2]) : 40.0, Up = Args.Num() > 3 ? FCString::Atod(*Args[3]) : 15.0;
+	FCollapseWorld Photo;
+	M->SnapshotForCollapse(FIntVector(0), FIntVector(-1), Photo);
+	FTerrainGenerator Gen;
+	Gen.SetConfig(Photo.Terrain);
+	const double Vox = M->VoxelSize;
+	const FVector2D At(FCString::Atod(*Args[0]) * 100.0, FCString::Atod(*Args[1]) * 100.0), From = At + FVector2D(-0.8, -0.6) * Away * 100.0;
+	const FVector Target(At, Gen.ComputeHeight((float)(At.X / Vox), (float)(At.Y / Vox)) * Vox + 300.0);
+	const FVector Eye(From, FMath::Max(Target.Z, Gen.ComputeHeight((float)(From.X / Vox), (float)(From.Y / Vox)) * Vox) + Up * 100.0);
+	Me->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
+	Me->GetCharacterMovement()->StopMovementImmediately();
+	Me->SetActorLocation(Eye, false, nullptr, ETeleportType::TeleportPhysics);
+	PC->SetControlRotation((Target - Eye).Rotation());
+	UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | regard vers (%s m, %s m), sol a %.1f m"), *Args[0], *Args[1], Target.Z / 100.0 - 3.0);
+}
+static void CollapseBench(const TArray<FString>& Args, UWorld* World)
+{
+	UVoxelCollapseSubsystem* S = World ? World->GetSubsystem<UVoxelCollapseSubsystem>() : nullptr;
+	if (!S || !S->Manager() || World->GetNetMode() == NM_Client || Args.Num() < 2) { UE_LOG(LogVoxelCollapse, Display, TEXT("Usage : VoxelAI.Bench.HundredBuildings x y [nombre], ou x y champ rayon. En metres.")); return; }
+	const bool bField = Args.Num() > 3 && Args[2] == TEXT("champ");
+	S->StartBench(bField ? 0 : Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 100, bField ? FCString::Atod(*Args[3]) : 0.0, FVector2D(FCString::Atod(*Args[0]), FCString::Atod(*Args[1])));
+}
+static FAutoConsoleCommandWithWorldAndArgs GCollapseBench(TEXT("VoxelAI.Bench.HundredBuildings"), TEXT("Phase 12B, mesure (serveur). Creuse pour de vrai : a lancer dans un monde d'essai. x y [nombre], ou x y champ rayon."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CollapseBench));
+static FAutoConsoleCommandWithWorldAndArgs GCollapseLook(TEXT("Voxel.Collapse.Look"), TEXT("Phase 12B, pour les photos : x y [distance] [hauteur], en metres."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CollapseLook));
+#endif
+
+static void CollapseCheck(const TArray<FString>& Args, UWorld* World)
+{
+	UVoxelCollapseSubsystem* S = World ? World->GetSubsystem<UVoxelCollapseSubsystem>() : nullptr;
+	AChunckManager* M = S ? S->Manager() : nullptr;
+	if (!M) { return; }
+	UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | %d recherches, %d chutes ecrites, %d ecarts ; pire calcul %.0f ms (autre fil), pire ecriture %.2f ms (fil du jeu)"),
+		S->NumSearches, S->NumFalls, S->NumMismatch, S->WorstSearchMs, S->WorstCommitMs);
+	if (const ACollapseSceneActor* Scene = S->Scene()) { UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | image : %d morceaux vus tomber, %d poses directement, %d en mouvement ; pire image %.2f ms"), Scene->Shown, Scene->Direct, Scene->NumMoving(), Scene->WorstMs); }
+	// « monde [km] » : rien du monde d'origine ne doit ceder tout seul.
+	if (Args.Num() == 0 || Args[0] != TEXT("monde")) { return; }
+	const int32 Km = Args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 20) : 10;
+	FVector At = FVector::ZeroVector;
+	if (const APlayerController* PC = World->GetFirstPlayerController()) { if (PC->GetPawn()) { At = PC->GetPawn()->GetActorLocation(); } }
+	const FIntPoint Mid((int32)(At.X / M->VoxelSize), (int32)(At.Y / M->VoxelSize));
+	TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
+	M->SnapshotForCollapse(FIntVector(0), FIntVector(-1), *Photo);
+	const FCollapseRules R = S->Rules;
+	UE::Tasks::Launch(TEXT("Voxel.Collapse.Check"), [Photo, R, Mid, Km]
+	{
+		const IVoxelCollapse& Impl = VoxelCollapse::Current();
+		// Batiments, six a la fois.
+		int32 Bad = 0, Weak = MAX_int32, WeakId = 0, MaxCell = 1, LooseIn = 0;
+		int64 LooseCells = 0;
+		TSet<int32> Sites;
+		const double T0 = FPlatformTime::Seconds();
+		const TArray<FBuildingDesc> None;
+		const TArray<FBuildingDesc>& All = Photo->Plan.IsValid() ? Photo->Plan->Buildings : None;
+		constexpr int32 Batch = 6;
+		for (int32 First = 0; First < All.Num(); First += Batch)
+		{
+			FCollapsePart Parts[Batch];
+			ParallelFor(FMath::Min(Batch, All.Num() - First), [&](int32 k) { VoxelCollapse::CheckBuilding(*Photo, All[First + k].Id, R, Impl, Parts[k]); });
+			for (int32 k = 0; k < Batch && First + k < All.Num(); ++k)
+			{
+				const FBuildingDesc& B = All[First + k];
+				const FCollapsePart& P = Parts[k];
+				Sites.Add(B.SettlementId);
+				MaxCell = FMath::Max(MaxCell, P.CellVox);
+				LooseIn += P.Loose > 0;
+				LooseCells += P.Loose;
+				if (P.MarginPerMille < Weak) { Weak = P.MarginPerMille; WeakId = B.Id; }
+				if (P.Fallen == 0 || ++Bad > 40) { continue; }
+				const FCollapsePiece& Q = P.Pieces[0];
+				UE_LOG(LogVoxelCollapse, Warning, TEXT("EFFONDREMENT | batiment %d (type %d, %dx%d voxels, %d etages) : %d cellules cedent faute d'appui, morceau de %d voxels en (%d,%d,%d) materiau %d, base %d"),
+					B.Id, (int32)B.Type, B.SizeXY.X, B.SizeXY.Y, B.Floors, P.Fallen, Q.Voxels, Q.Min.X, Q.Min.Y, Q.Min.Z, Q.Material, B.BaseZ);
+			}
+			if ((First / Batch) % 100 == 99) { UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | ... %d batiments sur %d, %d cedent, %.0f s"), First + Batch, All.Num(), Bad, FPlatformTime::Seconds() - T0); }
+		}
+		UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | monde d'origine : %d batiments de %d sites, %d cedent faute d'appui ; %d portent un decor deja detache (%lld voxels, jamais touches) ; plus faible appui %d pour mille du besoin (batiment %d) ; plus grosse cellule %d voxels ; %.1f s"),
+			All.Num(), Sites.Num(), Bad, LooseIn, LooseCells, Weak, WeakId, MaxCell, FPlatformTime::Seconds() - T0);
+
+		// Relief : tuiles de 256 m, cellules de 2 m, autour de la surface.
+		const double T1 = FPlatformTime::Seconds();
+		const int32 Tile = 128, Cell = 20, Side = FMath::DivideAndRoundUp(Km * 10000, Tile * Cell);
+		int32 BadTiles = 0, Margin = MAX_int32, LooseTiles = 0;
+		int64 Cells = 0;
+		FTerrainGenerator Gen;
+		Gen.SetConfig(Photo->Terrain);
+		for (int32 T = 0; T < Side * Side; ++T)
+		{
+			const int32 X0 = Mid.X + (T % Side - Side / 2) * Tile * Cell, Y0 = Mid.Y + (T / Side - Side / 2) * Tile * Cell;
+			float Lo = MAX_flt, Hi = -MAX_flt;
+			for (int32 k = 0; k < 81; ++k)
+			{
+				const float H = Gen.ComputeHeight((float)(X0 + (k % 9) * Tile * Cell / 8), (float)(Y0 + (k / 9) * Tile * Cell / 8));
+				Lo = FMath::Min(Lo, H);
+				Hi = FMath::Max(Hi, H);
+			}
+			const int32 SZ = FMath::Clamp((int32)((Hi - Lo) / Cell) + 24, 32, 240);
+			int32 Mg = 0, Loose = 0;
+			const int32 N = VoxelCollapse::CheckRelief(*Photo, FIntVector(X0, Y0, (int32)Hi + 8 * Cell - SZ * Cell), FIntVector(Tile, Tile, SZ), Cell, R, Impl, Mg, Loose);
+			Margin = FMath::Min(Margin, Mg);
+			Cells += N;
+			LooseTiles += Loose > 0;
+			if (N > 0 && ++BadTiles <= 10) { UE_LOG(LogVoxelCollapse, Warning, TEXT("EFFONDREMENT | relief : %d cellules cedent faute d'appui dans la tuile (%d,%d)"), N, X0, Y0); }
+		}
+		UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | monde d'origine : relief %d km2, %d tuiles, %d ou quelque chose cede (%lld cellules), %d avec un bloc deja detache ; plus faible appui %d pour mille ; %.1f s"),
+			Km * Km, Side * Side, BadTiles, Cells, LooseTiles, Margin, FPlatformTime::Seconds() - T1);
+	}, UE::Tasks::ETaskPriority::BackgroundNormal);
+}
+static FAutoConsoleCommandWithWorldAndArgs GCollapseCheck(TEXT("Voxel.Collapse.Check"),
+	TEXT("Etat de l'effondrement. « Voxel.Collapse.Check monde [km] » : rien du monde d'origine ne doit ceder seul."),
+	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CollapseCheck));
```

### `Source/VoxelModule/Private/Persistence/WorldJournalSave.cpp` (modifié)

**Accroche 5.** La sauvegarde garde les voxels des éboulis, version 3.

```diff
--- avant
+++ apres
@@ -5,4 +5,6 @@
 #include "Serialization/MemoryReader.h"
 #include "Serialization/CustomVersion.h"
+#include "Algo/BinarySearch.h"
+#include "Collapse/VoxelCollapse.h"
 #include "UObject/ObjectVersion.h"
 #include "UObject/Class.h"                     // UScriptStruct
@@ -29,5 +31,5 @@
 
 	constexpr int32 BodyVersion = 1;
-	constexpr int32 BrushVersion = 2;   // 2 : + Type (sphere, cone, laser). La 1 se lit encore (Type = Sphere).
+	constexpr int32 BrushVersion = 3;   // 3 : + resultats d'effondrement (Patch). 2 : + Type (sphere, cone, laser). La 1 se lit encore (Type = Sphere).
 	constexpr int32 EditsVersion = 1;
 	constexpr int32 SettlementsVersion = 1;
@@ -54,4 +56,13 @@
 		Ar << Op.MaterialId;
 		Ar << Op.Seq;
+		if (Version >= 3 && Op.Type == EVoxelBrushType::Patch)
+		{
+			// [Effondrement] Le resultat en voxels est la verite finale : un monde relu ne depend pas de l'algorithme.
+			Ar << Op.PatchFrom << Op.PatchTo << Op.PatchPart << Op.PatchVersion << Op.PatchCheck;
+			TSharedPtr<FVoxelPatch, ESPMode::ThreadSafe> Patch = MakeShared<FVoxelPatch, ESPMode::ThreadSafe>();
+			if (!Ar.IsLoading() && Op.Patch.IsValid()) { *Patch = *Op.Patch; }
+			Patch->Serialize(Ar);
+			if (Ar.IsLoading()) { Op.Patch = Patch; }
+		}
 	}
 
@@ -598,7 +609,14 @@
 {
 	Ops.Sort([](const FVoxelBrushOp& A, const FVoxelBrushOp& B) { return A.Seq < B.Seq; });
+	TArray<int32> Old;
+	for (const FVoxelBrushOp& Op : Ops) { Old.Add(Op.Seq); }
 	for (int32 i = 0; i < Ops.Num(); ++i)
 	{
 		Ops[i].Seq = i;
+		if (Ops[i].Type == EVoxelBrushType::Patch)
+		{
+			Ops[i].PatchFrom = Algo::LowerBound(Old, Ops[i].PatchFrom);      // [Effondrement] les renvois suivent les nouveaux numeros
+			Ops[i].PatchTo = Algo::UpperBound(Old, Ops[i].PatchTo) - 1;
+		}
 	}
 	return Ops.Num();
```

### `Source/VoxelModule/Private/Structs/FClipmapChunkGen.cpp` (modifié)

**Accroche 4.** Le terrain lointain lit aussi les éboulis.

```diff
--- avant
+++ apres
@@ -1,3 +1,4 @@
 #include "../../Public/Structs/FClipmapChunkGen.h"
+#include "Collapse/VoxelCollapse.h"
 #include "../../Public/ChunckManager.h"   // AChunckManager::GenerateGreedyMeshVolume (statique)
 
@@ -137,4 +138,13 @@
         for (const FVoxelBrushOp& Op : Job.BrushOps)
         {
+            if (Op.Type == EVoxelBrushType::Patch)
+            {
+                for (int32 i = 0; Op.Patch.IsValid() && i < PS * PS; ++i)   // [Effondrement] une colonne a la fois
+                {
+                    Op.Patch->ApplyColumn((int32)(O[0] + (i % PS - 1) * Step), (int32)(O[1] + (i / PS - 1) * Step), (int32)(O[2] - Step),
+                        (int32)Step, PS, &Pad[i].Material.Id, PS * PS * (int32)sizeof(FVoxelDataStructure));
+                }
+                continue;
+            }
             const int64 R = Op.RadiusVoxels;
             const int64 R2 = R * R;
```

### `Source/VoxelModule/Public/ChunckManager.cpp` (modifié)

**Accroches 2 et 7.** Écrire un éboulis dans un tronçon ; attendre que son contenu soit calculé.

```diff
--- avant
+++ apres
@@ -1723,4 +1723,8 @@
     while (Applied < MaxReplicatedOpsPerFrame)                  // plafond : un late joiner avec 5 000 ops ne gele pas l'image
     {
+        if (!IsNextPatchReady())
+        {
+            break;                                              // [Effondrement] son contenu se calcule sur un autre fil
+        }
         FVoxelBrushOp Op;                                       // copie locale de l'operation
         if (!PendingReplicatedOps.RemoveAndCopyValue(NextSeqToApply, Op))   // la suivante dans l'ordre est-elle la ?
@@ -1729,5 +1733,6 @@
         }
         ApplyBrushOpToWorld(Op);                                // exactement le chemin du serveur
-        OnBrushOpCommitted.Broadcast(Op);
+        if (Op.Type == EVoxelBrushType::Patch) { OnPatchCommitted.Broadcast(Op); }   // [Effondrement] ce n'est pas un trou
+        else { OnBrushOpCommitted.Broadcast(Op); }
         ++NextSeqToApply;                                       // on avance d'un cran dans l'ordre global
         ++Applied;                                              // consomme le budget
@@ -3111,4 +3116,8 @@
     TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ApplyBrushOp);
 
+    if (Op.Type == EVoxelBrushType::Patch)
+    {
+        return ApplyPatchOp(Voxels, ChunkCoord, LOD, ChunkSize, Op);   // [Effondrement] voir ChunckManagerCollapse.cpp
+    }
     bool bModified = false;
     int32 Step = 1 << LOD; 
```

### `Source/VoxelModule/Public/ChunckManager.h` (modifié)

**Accroche 6.** Les déclarations.

```diff
--- avant
+++ apres
@@ -217,4 +217,18 @@
 	void PublishBrushOpToNetJournal(const FVoxelBrushOp& Op);
 
+	// ---- [Effondrement] corps dans Private/Collapse/ChunckManagerCollapse.cpp ----
+	/** SERVEUR : ajoute une ligne « resultat d'effondrement » au journal et l'applique. Rend son Seq. */
+	int32 CommitPatch(FVoxelBrushOp Op);
+	/** Photo du monde pour un calcul sur un autre fil. Les editions ponctuelles de la boite sont copiees. */
+	void SnapshotForCollapse(const FIntVector& MinVox, const FIntVector& MaxVox, struct FCollapseWorld& Out) const;
+	int32 LastBrushSeq() const { return NextBrushSeq - 1; }
+	/** CLIENT : pose le contenu d'une ligne recue sans lui. */
+	void SetPendingPatch(int32 Seq, const TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe>& Patch);
+	static bool ApplyPatchOp(TArray<FVoxelDataStructure>& Voxels, FIntVector ChunkCoord, int32 LOD, int32 ChunkSize, const FVoxelBrushOp& Op);
+	DECLARE_MULTICAST_DELEGATE_OneParam(FOnPatchNeeded, const FVoxelBrushOp&);
+	FOnBrushOpCommitted OnPatchCommitted;   // une chute vient d'entrer dans le monde
+	FOnPatchNeeded OnPatchNeeded;           // CLIENT : la prochaine ligne attend son contenu
+	bool IsNextPatchReady();
+
 
 
```

### `Source/VoxelModule/Public/Collapse/CollapseMine.h` (nouveau fichier)

Ta version : le squelette, à remplir.

```diff
--- avant
+++ apres
@@ -0,0 +1,13 @@
+#pragma once
+
+#include "Collapse/VoxelCollapse.h"
+
+class VOXELMODULE_API FCollapseMine : public IVoxelCollapse
+{
+public:
+	virtual void BuildSupport(const FCollapseGrid& Grid, const FCollapseRules& Rules, FCollapseSupport& Out) const override;
+	virtual int32 FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const override;
+	virtual void SplitPieces(const FCollapseGrid& Grid, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const override;
+	virtual int32 PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const override;
+	virtual int32 BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const override;
+};
```

### `Source/VoxelModule/Public/Collapse/CollapseReference.h` (nouveau fichier)

Ma version.

```diff
--- avant
+++ apres
@@ -0,0 +1,13 @@
+#pragma once
+
+#include "Collapse/VoxelCollapse.h"
+
+class VOXELMODULE_API FCollapseReference : public IVoxelCollapse
+{
+public:
+	virtual void BuildSupport(const FCollapseGrid& Grid, const FCollapseRules& Rules, FCollapseSupport& Out) const override;
+	virtual int32 FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const override;
+	virtual void SplitPieces(const FCollapseGrid& Grid, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const override;
+	virtual int32 PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const override;
+	virtual int32 BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const override;
+};
```

### `Source/VoxelModule/Public/Collapse/CollapseResolve.h` (nouveau fichier)

D'un trou à une décision : quoi étudier, dans quel ordre.

```diff
--- avant
+++ apres
@@ -0,0 +1,73 @@
+#pragma once
+
+#include "Collapse/VoxelCollapse.h"
+#include "Structs/FTerrainGenerator.h"
+#include "Structs/FVoxelBrushIndex.h"
+#include "Settlement/FSettlementPlan.h"
+
+/** Photo du monde, lisible depuis un autre fil. Meme ordre que la generation : terrain, batiments, pinceaux, editions. */
+struct VOXELMODULE_API FCollapseWorld
+{
+	TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe>   Terrain;
+	TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe>  Plan;
+	TSharedPtr<const FVoxelBrushIndex, ESPMode::ThreadSafe> Brushes;
+	TMap<FIntVector, TMap<int32, FVoxelDataStructure>>      Edits;      // par troncon
+	int32 ChunkSize = 32;
+	int32 VoxelCm = 10;
+};
+
+/** Ce qu'il faut pour refaire le calcul, chez n'importe qui. */
+struct VOXELMODULE_API FCollapseTicket
+{
+	int32 FromSeq = 0;                              // premier trou
+	int32 ToSeq = 0;                                // dernier pinceau lu
+	int32 Part = 0;                                 // 0 = le sol, sinon numero du batiment
+	int32 Version = VoxelCollapse::AlgorithmVersion;
+	int32 WeakPerMille = 0;                         // 0 = a cause d'un trou. Sinon la pluie : la matiere ne porte plus que cette part
+
+	/** Une seule case dans la ligne du journal : version, puis faiblesse. */
+	int32 Packed() const { return Version + WeakPerMille * 256; }
+	static int32 VersionOf(int32 Packed) { return Packed & 255; }
+	static int32 WeakOf(int32 Packed) { return Packed >> 8; }
+};
+
+struct VOXELMODULE_API FCollapsePart
+{
+	FCollapseTicket Ticket;
+	TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe> Patch;   // vide : rien ne tombe
+	TArray<FCollapsePiece> Pieces;
+	int32 Fallen = 0;                               // voxels
+	int32 Lost = 0;                                 // 0 attendu
+	int32 MissingPerMille = 0;                      // batiment : part de matiere partie (trou + chute)
+	int32 MarginPerMille = MAX_int32;               // appui / besoin du plus faible point qui tient
+	int32 RoofPerMille = 0;                         // batiment : part du toit partie
+	bool  bHeld = false;                            // ce qui tombe touchait encore quelque chose : il a pu craquer
+	int32 WarnSeconds = 0;                          // il craque avant de ceder : 0, ou 2 a 6 secondes
+	int32 Floors = 0;                               // etages decrits ci-dessous, 4 au plus
+	int32 UnderPerMille[4] = {};                    // part de l'etage couverte de gravats, ou partie avec eux
+	int32 DepthCm[4] = {};                          // hauteur moyenne au-dessus de qui s'y trouve
+	int32 Loose = 0;                                // controle : cellules deja detachees, sans aucun appui (decor)
+	int32 Cells = 0;
+	int32 CellVox = 1;
+	double Ms = 0.0;
+};
+
+namespace VoxelCollapse
+{
+	/** Un trou, ou plusieurs regroupes. */
+	struct FHole { FIntVector Center = FIntVector::ZeroValue; int32 Radius = 0; };
+
+	VOXELMODULE_API void HolesOf(const FCollapseWorld& World, const FCollapseTicket& Ticket, TArray<FHole>& Out);
+	/** Batiments touches par ces trous ou par la chute du sol, tries par numero. */
+	VOXELMODULE_API void BuildingsTouched(const FCollapseWorld& World, const TArray<FHole>& Holes, const FVoxelPatch* Ground, TArray<int32>& OutIds);
+	/** Une partie. Earlier : parties deja resolues du meme lot, dans l'ordre. */
+	VOXELMODULE_API void ResolvePart(const FCollapseWorld& World, const FCollapseTicket& Ticket, const TArray<FCollapsePart>& Earlier, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out);
+	/** Un batiment dangereux cede sous la pluie : sa matiere ne porte plus que WeakPerMille. */
+	VOXELMODULE_API void ResolveYield(const FCollapseWorld& World, int32 BuildingId, int32 AtSeq, int32 WeakPerMille, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out);
+	/** Tout le lot : le sol, puis les batiments. Ne rend que ce qui tombe, plus l'etat de chaque batiment touche. */
+	VOXELMODULE_API void ResolveAll(const FCollapseWorld& World, int32 FromSeq, int32 ToSeq, const FCollapseRules& Rules, const IVoxelCollapse& Impl, TArray<FCollapsePart>& Out);
+	/** Monde d'origine : combien de cellules cedent faute d'appui sans que personne n'ait rien touche ? 0 attendu.
+	 *  Ce qui flottait deja est compte a part : la comparaison avant / apres le protege. */
+	VOXELMODULE_API int32 CheckBuilding(const FCollapseWorld& World, int32 BuildingId, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out);
+	VOXELMODULE_API int32 CheckRelief(const FCollapseWorld& World, const FIntVector& Min, const FIntVector& SizeCells, int32 CellVox, const FCollapseRules& Rules, const IVoxelCollapse& Impl, int32& OutMargin, int32& OutLoose);
+}
```

### `Source/VoxelModule/Public/Collapse/VoxelCollapse.h` (nouveau fichier)

L'interface, les données et les réglages. C'est le contrat entre ma version et la tienne.

```diff
--- avant
+++ apres
@@ -0,0 +1,128 @@
+#pragma once
+
+#include "CoreMinimal.h"
+
+// Effondrement : calcul pur, en entiers, sans UObject ni horloge. Memes entrees = meme resultat sur toute machine.
+// Deux ecritures derriere une seule interface : FCollapseReference et FCollapseMine (Voxel.Collapse.Impl 0|1).
+
+/** Reglages. Resistance = metres de matiere portes par un metre carre d'appui. */
+struct VOXELMODULE_API FCollapseRules
+{
+	bool  bEnabled = true;
+	int32 StoneM = 60;
+	int32 EarthM = 12;
+	int32 WoodM = 40;
+	int32 RubbleM = 6;
+	int32 MaxCells = 4000000;       // par recherche
+	int32 SmallHoleVox = 50;        // jusqu'a 5 m : cellule d'un voxel
+	int32 MediumHoleVox = 300;      // jusqu'a 30 m : cellule de 50 cm ; au-dela, 2 m
+	int32 SplitPieceVox = 200000;   // un morceau de plus de 200 m3 est coupe en deux
+	int32 MaxPiecesPerPart = 8;
+	int32 SlopeNum = 7;             // pente de 35 degres : 7 de haut pour 10 de large
+	int32 SlopeDen = 10;
+
+	int32 ResistanceM(uint8 Material) const;
+	static uint8 RubbleOf(uint8 Material);
+};
+
+/** Une boite de cellules. Mat : 0 = vide. Bord : toucher la boite = tenu. */
+struct VOXELMODULE_API FCollapseGrid
+{
+	FIntVector    MinVoxel = FIntVector::ZeroValue;
+	FIntVector    Size = FIntVector::ZeroValue;     // en cellules
+	int32         CellVox = 1;
+	int32         VoxelCm = 10;
+	TArray<uint8> Mat;
+	TArray<uint8> Closed;                           // par colonne (vide = aucune) : 1 = hors de la bande etudiee, tenu
+
+	void  Init(const FIntVector& InMin, const FIntVector& InSize, int32 InCellVox, int32 InVoxelCm);
+	int64 Num() const { return (int64)Size.X * Size.Y * Size.Z; }
+	int32 At(int32 X, int32 Y, int32 Z) const { return X + Size.X * (Y + Size.Y * Z); }
+	bool  Inside(int32 X, int32 Y, int32 Z) const { return X >= 0 && Y >= 0 && Z >= 0 && X < Size.X && Y < Size.Y && Z < Size.Z; }
+};
+
+/** Pour chaque cellule : tient ou cede. MarginPerMille = plus petit appui / charge rencontre parmi ce qui tient. */
+struct VOXELMODULE_API FCollapseSupport
+{
+	TArray<uint8> Falls;
+	int32 Fallen = 0;
+	int32 MarginPerMille = MAX_int32;
+};
+
+/** Un gros bloc qui tombe : seulement pour l'image et la collision en boite. */
+struct VOXELMODULE_API FCollapsePiece
+{
+	FIntVector Min = FIntVector::ZeroValue;         // voxels du monde, bornes incluses
+	FIntVector Max = FIntVector::ZeroValue;
+	int32      Voxels = 0;
+	int32      DropVox = 0;                         // hauteur de chute jusqu'aux gravats
+	uint8      Material = 0;                        // le plus frequent
+	TArray<int32> Cells;                            // indices dans la grille
+	// Pour l'image : sa forme, 96 cases de cote au plus.
+	TArray<uint8> Shape;
+	FIntVector    ShapeSize = FIntVector::ZeroValue;
+	int32         ShapeVox = 1;
+};
+
+/** Suite verticale d'un meme materiau. */
+struct VOXELMODULE_API FVoxelRun
+{
+	int32 Z = 0;
+	int32 Count = 0;
+	uint8 Material = 0;
+};
+
+/** Le resultat en voxels : valeurs absolues. C'est lui qui est sauve. */
+struct VOXELMODULE_API FVoxelPatch
+{
+	FIntVector        Min = FIntVector::ZeroValue;
+	FIntVector        Max = FIntVector(-1, -1, -1);
+	TArray<int32>     First;                        // par colonne (x + y * largeur), Num = colonnes + 1
+	TArray<FVoxelRun> Runs;
+
+	bool   IsEmpty() const { return Runs.Num() == 0; }
+	int32  Width() const { return Max.X - Min.X + 1; }
+	bool   Find(int32 X, int32 Y, int32 Z, uint8& OutMaterial) const;
+	void   ApplyColumn(int32 X, int32 Y, int32 ZMin, int32 Step, int32 Count, uint8* Mats, int32 Stride = 1) const;
+	uint32 Checksum() const;
+	void   Serialize(FArchive& Ar);
+	int32  CountSolid() const;
+	/** Construit les colonnes. Les suites arrivent triees par (colonne, Z). */
+	void   Build(const FIntVector& InMin, const FIntVector& InMax, const TArray<TPair<int32, FVoxelRun>>& Sorted);
+};
+
+/** Le sol sous les gravats : hauteur du premier vide de chaque colonne (MIN_int32 = colonne interdite). */
+struct VOXELMODULE_API FCollapseFloor
+{
+	FIntPoint     Min = FIntPoint::ZeroValue;
+	FIntPoint     Size = FIntPoint::ZeroValue;
+	TArray<int32> Top;                              // premier vide
+	TArray<int32> Ceil;                             // premier plein encore debout au-dessus (MAX_int32 = ciel)
+	int32 At(int32 X, int32 Y) const { return X + Size.X * Y; }
+};
+
+class VOXELMODULE_API IVoxelCollapse
+{
+public:
+	virtual ~IVoxelCollapse() = default;
+	/** Quelles cellules cedent ? Balayage du haut vers le bas. */
+	virtual void BuildSupport(const FCollapseGrid& Grid, const FCollapseRules& Rules, FCollapseSupport& Out) const = 0;
+	/** Seulement ce que ce trou vient de detacher : cede apres et tenait avant. */
+	virtual int32 FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const = 0;
+	/** Coupe ce qui tombe en quelques gros blocs. CutsZ : etages, en voxels du monde. */
+	virtual void SplitPieces(const FCollapseGrid& Grid, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const = 0;
+	/** Chute droite puis etalement. Un voxel tombe = un voxel pose. Floor est mis a jour.
+	 *  Out : l'air laisse et les gravats. Rend le nombre de voxels sans place (0 attendu). */
+	virtual int32 PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const = 0;
+	/** Hauteur de gravats, en voxels, au-dessus de quelqu'un debout ici. 0 = il n'est pas pris. Un tas qui commence plus haut que sa tete ne compte pas. */
+	virtual int32 BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const = 0;
+};
+
+namespace VoxelCollapse
+{
+	constexpr int32 PersonVox = 17;                 // quelqu'un debout
+	constexpr int32 AlgorithmVersion = 1;           // a monter des qu'un resultat change
+	VOXELMODULE_API const IVoxelCollapse& Reference();
+	VOXELMODULE_API const IVoxelCollapse& Mine();
+	VOXELMODULE_API const IVoxelCollapse& Current();   // Voxel.Collapse.Impl
+}
```

### `Source/VoxelModule/Public/Collapse/VoxelCollapseLink.h` (nouveau fichier)

Le lien par joueur.

```diff
--- avant
+++ apres
@@ -0,0 +1,35 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Components/ActorComponent.h"
+#include "VoxelCollapseLink.generated.h"
+
+/**
+ * Un par joueur, ajoute par le serveur sur son PlayerController. Ne parle que si un client trouve une autre somme :
+ * il demande la ligne, le serveur lui envoie les voxels, par paquets.
+ */
+UCLASS()
+class VOXELMODULE_API UVoxelCollapseLink : public UActorComponent
+{
+	GENERATED_BODY()
+public:
+	UVoxelCollapseLink();
+	virtual void BeginPlay() override;
+
+	UFUNCTION(Server, Reliable)
+	void ServerAskPatch(int32 Seq);
+	UFUNCTION(Client, Reliable)
+	void ClientPatchPart(int32 Seq, int32 Part, int32 Parts, const TArray<uint8>& Bytes);
+
+	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
+
+private:
+	static constexpr int32 PartBytes = 16 * 1024;
+	int32 Budget = 64;                              // SERVEUR : demandes encore acceptees, une de plus par seconde
+	double LastGain = 0.0;
+	struct FSending { int32 Seq = 0; int32 Next = 0; TArray<uint8> Bytes; };
+	TArray<FSending> Sending;                       // SERVEUR : un paquet par image, jamais tout d'un coup
+	int32 Getting = -1;                             // CLIENT
+	int32 Got = 0;
+	TArray<uint8> Buffer;
+};
```

### `Source/VoxelModule/Public/Collapse/VoxelCollapseSubsystem.h` (nouveau fichier)

Le chef d'orchestre, côté serveur et côté client.

```diff
--- avant
+++ apres
@@ -0,0 +1,97 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Subsystems/WorldSubsystem.h"
+#include "Tasks/Task.h"
+#include "Collapse/CollapseResolve.h"
+#include "VoxelCollapseSubsystem.generated.h"
+
+class AChunckManager;
+
+/** Un lot termine : un ou plusieurs trous, et tout ce qu'ils ont fait tomber. */
+struct FCollapseNews
+{
+	TArray<VoxelCollapse::FHole> Holes;
+	TArray<FCollapsePart> Parts;        // sans patch : batiment touche mais debout
+	bool   bYield = false;              // aucun trou : un batiment dangereux a cede tout seul
+	double Ms = 0.0;
+};
+DECLARE_MULTICAST_DELEGATE_OneParam(FOnCollapseDecided, const FCollapseNews&);
+DECLARE_MULTICAST_DELEGATE_OneParam(FOnCollapsePieces, const FCollapsePart&);
+
+/**
+ * Surveille les trous. SERVEUR : cherche ce qui tombe sur un autre fil, puis ajoute une ligne au journal par partie.
+ * CLIENT : refait le calcul a partir de la ligne, et compare la somme.
+ */
+UCLASS()
+class VOXELMODULE_API UVoxelCollapseSubsystem : public UTickableWorldSubsystem
+{
+	GENERATED_BODY()
+public:
+	virtual void Tick(float DeltaTime) override;
+	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UVoxelCollapseSubsystem, STATGROUP_Tickables); }
+	virtual void Deinitialize() override;
+
+	FCollapseRules Rules;
+	FOnCollapseDecided OnDecided;       // SERVEUR : victimes et etats, a l'heure du trou
+	FOnCollapsePieces  OnPieces;        // chacun chez soi : l'image
+	FOnCollapsePieces  OnCrack;         // SERVEUR : il craque, la chute suit
+
+	bool IsIdle() const { return PendingFrom < 0 && !Running.IsValid() && Queue.Num() == 0; }
+	/** SERVEUR. Des trous sont faits, on ne sait pas encore ce qu'ils font tomber : la simulation attend. */
+	bool IsDeciding() const { return PendingFrom >= 0 || Running.IsValid() || YieldIds.Num() > 0; }
+	/** SERVEUR. Dans quel etat sont ces batiments, trous et chutes compris ? La reponse arrive plus tard, sur le fil du jeu. */
+	void AskStates(TArray<int32> BuildingIds, TFunction<void(const TArray<FCollapsePart>&)> Then);
+	bool IsOn() const;
+	class ACollapseSceneActor* Scene();
+	/** SERVEUR. La pluie acheve ce batiment. */
+	void Yield(int32 BuildingId) { YieldIds.AddUnique(BuildingId); }
+	/** CLIENT : contenu envoye par le serveur apres un ecart. */
+	void ReceivePatch(int32 Seq, const TArray<uint8>& Bytes);
+	TFunction<void(int32 Seq)> AskServer;   // pose par le lien reseau
+
+	/** Mesure : dix secondes de calme, puis Buildings maisons percees au pied d'un coup (ou un trou de RadiusM metres), jusqu'au retour au calme. */
+	void StartBench(int32 Buildings, double RadiusM, const FVector2D& AtM);
+
+	int32 NumSearches = 0, NumFalls = 0, NumMismatch = 0;
+	double WorstCommitMs = 0.0, WorstSearchMs = 0.0;
+
+	static UVoxelCollapseSubsystem* Get(const UObject* WorldContext);
+	AChunckManager* Manager();
+
+private:
+	void HandleHole(const struct FVoxelBrushOp& Op);
+	void HandleNeeded(const struct FVoxelBrushOp& Op);
+	void Start();
+	void StartYield();
+	void Commit(double BudgetMs);
+
+	TWeakObjectPtr<class ACollapseSceneActor> ScenePtr;
+	TWeakObjectPtr<AChunckManager> ManagerPtr;
+	int32 PendingFrom = -1;             // premier trou pas encore etudie
+	TSharedPtr<FCollapseNews, ESPMode::ThreadSafe> Running;
+	UE::Tasks::FTask Task;
+	TArray<int32> YieldIds;
+	UE::Tasks::FTask StateTask;
+	TSharedPtr<TArray<FCollapsePart>, ESPMode::ThreadSafe> States;
+	TFunction<void(const TArray<FCollapsePart>&)> StatesThen;
+	double DecidedAt = 0.0;
+	struct FBench
+	{
+		int32 Stage = 0;                // 0 : rien, 1 : calme, 2 : apres
+		int32 Buildings = 0;
+		TArray<TPair<FVector, float>> Holes;   // a creuser, deux par image : une attaque n'en fait jamais cent dans la meme
+		double RadiusM = 0.0, Began = 0.0, Quiet = 0.0;
+		FVector2D AtM = FVector2D::ZeroVector;
+		int32 Frames[2] = {}, Over33[2] = {};
+		double Sum[2] = {}, Worst[2] = {};
+	} Bench;
+	void TickBench();
+	double HoldUntil = 0.0;             // il craque : la chute attend quelques secondes
+	TArray<FCollapsePart> Queue;        // parties decidees, pas encore ecrites
+
+	int32 NeededSeq = -1;               // CLIENT
+	TSharedPtr<FCollapsePart, ESPMode::ThreadSafe> Redo;
+	UE::Tasks::FTask RedoTask;
+	bool bAsked = false;
+};
```

### `Source/VoxelModule/Public/Structs/FChunkEditLayer.h` (modifié)

**Accroche 1.** Un nouveau type de ligne dans le journal.

```diff
--- avant
+++ apres
@@ -12,5 +12,8 @@
 	Cone,
 	Laser,
+	Patch,    // [Effondrement] resultat en voxels (FVoxelPatch) ; CenterVoxel et RadiusVoxels = sphere englobante
 };
+
+struct FVoxelPatch;
 
 USTRUCT()
@@ -28,4 +31,16 @@
 	UPROPERTY()
 	int32 Seq = 0;
+	// [Effondrement] Type == Patch : de quoi refaire le calcul chez un client, et la somme attendue.
+	UPROPERTY()
+	int32 PatchFrom = 0;
+	UPROPERTY()
+	int32 PatchTo = 0;
+	UPROPERTY()
+	int32 PatchPart = 0;
+	UPROPERTY()
+	int32 PatchVersion = 0;
+	UPROPERTY()
+	uint32 PatchCheck = 0;
+	TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe> Patch;   // jamais replique : recalcule, ou envoye en cas d'ecart
 };
 
```

### `Source/VoxelModule/Public/Structs/FVoxelColumnQuery.h` (modifié)

**Accroche 3.** Lire un éboulis dans une colonne.

```diff
--- avant
+++ apres
@@ -3,4 +3,5 @@
 #include "CoreMinimal.h"
 #include "FVoxelBrushIndex.h"
+#include "Collapse/VoxelCollapse.h"
 
 /**
@@ -20,4 +21,9 @@
         {
             const FVoxelBrushOp& Op = Index.GetOp(OpIndex);
+            if (Op.Type == EVoxelBrushType::Patch)
+            {
+                if (Op.Patch.IsValid()) { Op.Patch->ApplyColumn(X, Y, ZMin, 1, Count, Mats); }   // [Effondrement]
+                continue;
+            }
             const int64 R = FMath::Max<int64>(Op.RadiusVoxels, 0);
             const int64 DX = (int64)X - Op.CenterVoxel.X;
```
