# Cours — phase 11C : la société

## 1. Le modèle mental, avec un exemple suivi

Dimanche, 15 h. Le maire a annoncé une assemblée : faut-il accueillir des étrangers ? Cent un foyers viennent sur la place.

1. **Avant de parler**, chacun a déjà un avis. Il vient de sa maison (a-t-elle de quoi partager ?), de son caractère et de sa foi.
2. **Cinq orateurs** parlent, l'un après l'autre. On écoute mieux quelqu'un qu'on estime et qui parle bien.
3. **Chacun révise son avis une seule fois.** Quinze foyers changent de camp.
4. **On lève la main.** 27 pour, 74 contre. La main se voit : tes voisins sauront.
5. **Le résultat a un effet** : pendant un an, moins de familles viennent s'installer.

L'idée à garder : **un vote est un calcul simple sur beaucoup de gens.** Aucun habitant ne « comprend » le débat. Pourtant le résultat dépend de qui parle, de qui l'écoute, et de ce que chacun risque.

## 2. Une seule donnée pour tous les groupes

Une guilde, une confrérie, une école, une société secrète, une bande de voleurs, un groupe d'aventuriers : huit sortes de groupe. On pourrait écrire huit classes. Elles auraient toutes un chef, des membres, une caisse… et huit fois les mêmes défauts.

```cpp
struct FSimGroup  { uint32 Id; FNpcId Head; FLocationId Place; int32 Money; … uint8 Kind; };
struct FSimMember { FNpcId Npc; uint32 Group; … uint8 Role; uint8 Loyalty; };
```

`FSimMember` est une **table de liaison** : une ligne dit « cette personne est dans ce groupe ». Une personne peut avoir trois lignes, un groupe peut en avoir quarante.

La table est triée par personne. Trouver les groupes de quelqu'un est donc une recherche dans un tableau trié, pas un parcours de tout le village.

**Déplacer plutôt que copier.** Les bandes existaient depuis la phase 9, les aventuriers depuis la phase 10, chacun dans sa propre donnée. Les garder à côté de la nouvelle aurait créé deux vérités. Je les ai déplacées, et un essai vérifie qu'ils vivent exactement la même vie qu'avant.

## 3. Un groupe n'oblige personne

Chacun reste tant qu'il y gagne. `GroupGain` additionne ce que le groupe apporte et retire ce qu'il coûte. Sous un certain seuil de loyauté, on part.

C'est ce qui rend une guilde vivante : si le chef est détesté et la cotisation trop chère, elle se vide toute seule. Personne n'a écrit « la guilde se dissout ».

**Le piège des métiers vitaux.** Une guilde peut refuser un nouvel atelier. Et si le dernier meunier meurt ? Le village n'a plus de farine. Après soixante jours sans personne, le seigneur passe outre. Un essai coupe exprès la guilde du soin et vérifie que le métier revient.

## 4. Une société secrète ne se connaît pas elle-même

Un membre d'une société secrète connaît trois autres membres au plus. Cette liste n'est écrite nulle part : `SecretMatesOf` la **recalcule**, toujours la même, à partir des numéros.

Avantage : rien à sauver, rien à oublier de mettre à jour. Et si quelqu'un parle au juge, il ne peut livrer que trois noms.

**Règle générale :** quand une donnée peut se recalculer à l'identique, ne la stocke pas.

## 5. Monter lentement, tomber vite

Il y a cinq places : sans rien, commun, notable, gouvernant, souverain. `NextRank` est une fonction pure : elle reçoit quatre nombres et rend une place.

- Monter demande **trois** ans de moyens, une place libre et un accord.
- Tomber demande **un** an.

Seuls ceux qui ne sont pas du commun ont une ligne en mémoire. Dans un village de sept cents habitants, cela fait une vingtaine de lignes au lieu de sept cents.

**Mesurer la bonne chose.** Au bout de vingt ans, il y avait plus de montées que de chutes. Ce n'était pas une erreur de réglage : les places de notable se remplissaient encore. Sur un siècle, le rapport s'inverse. Une règle lente se juge sur une durée longue.

## 6. La servitude

Certains pays sont barbares : savoir bas, tolérance basse. Là, une personne peut en tenir une autre. Le jeu montre un système injuste, sans l'approuver.

**Une personne n'est jamais un bien.** Elle n'entre ni dans les stocks, ni dans les ventes, ni dans le grand livre. Le lien est un contrat entre deux personnes, `FSimBond`. Un essai parcourt toutes les données de marchandises et vérifie qu'aucune ne désigne quelqu'un.

**Une seule porte.** Tout lien passe par `MayBind` :

```cpp
return bEnabled && bBarbarous && !bSelf && !bAlreadyBound && !bPersonIsPlayer && PersonAge >= AdultYears;
```

Regarde ce qui **manque** dans les paramètres : ni école, ni origine, ni sexe. La fonction ne peut pas en tenir compte, puisqu'elle ne les reçoit pas. C'est plus solide qu'un commentaire « ne pas discriminer ».

**Aucune obéissance automatique.** Travailler est une option parmi d'autres, dans la même fonction de choix que tout le monde. Ralentir, fuir, mettre de côté en cachette en sont aussi.

**Fuir** met en balance l'espoir et la peur. Celui qui a des enfants part moins facilement. Une société secrète peut l'aider à passer la frontière.

## 7. Un joueur devant quelqu'un que l'on tient

Le client envoie un seul nombre : 1 racheter pour libérer, 2 aider à fuir, 3 tenir soi-même. Il n'envoie **ni qui, ni combien**. Le serveur regarde qui est en face, à trois mètres au plus, et calcule la rançon.

**Règle générale :** un client demande, il n'affirme jamais. Tout ce qu'il affirmerait pourrait être faux.

## 8. Ce qui a été vérifié

| Question | Réponse |
|---|---|
| Sans la société, rien ne change ? | neuf villages de vingt ans identiques à la 11B |
| Avec la société, le village tient-il ? | oui : neuf villages de vingt ans, aucun mort de faim |
| Sur soixante ans ? | vingt villages : population finale entre 1,27 et 1,78 fois celle du départ (le document accepte 0,6 à 1,8), aucun mort de faim |
| Une assemblée ? | « jour 372253 : accueillir des étrangers. 101 foyers, 5 orateurs. Pour 27, contre 74, 15 ont changé d'avis en écoutant. » |
| Une montée ? | « jour 366825 : 265059 (41 ans) devient prélat par la fortune » |
| Une chute ? | « jour 366460 : 262912 (57 ans) n'est plus prélat, la ruine » |
| Une fuite réussie ? | « jour 365157 : 3145923 (38 ans) passe la frontière. Libre. » |
| Un métier vital sans personne ? | « jour 365193 : plus personne au métier de guérisseur depuis 60 jours ; le seigneur y met 3146562, guilde ou pas » |
| Montées et chutes sur un siècle ? | trois siècles à Rochenoire : 38, 53 et 50 montées (0,75, 1,02 et 0,89 pour 1000 communs et par an ; le document demande 0,3 à 1), 55, 68 et 62 chutes, aucun mort de faim |
| Un moins de 16 ans lié, vendu, capturé, séparé ? | jamais : un essai le tente par toutes les portes |
| Une personne comptée comme un bien ? | jamais : un essai parcourt toutes les données de marchandises |
| L'école, l'origine ou le sexe comptent-ils pour être lié ? | non : la fonction ne les reçoit pas |
| Suite complète | 233 essais réussis sur 235 au premier passage. Les deux échecs sont corrigés et rejoués avec les essais voisins : 23 sur 23 |
| Coût | pas encore mesuré : il faut une machine au repos |

**Cinq défauts trouvés par la suite complète, puis corrigés**

- **Une sauvegarde perdait une information.** Une confrérie de gens qui honorent plusieurs écoles redevenait « sans école » au chargement. Vingt-deux jours plus tard, quelqu'un fondait un groupe qui existait déjà, et la partie relue divergeait. L'essai compare maintenant chaque groupe en mémoire, avant et après.
- **Une phrase manquait** pour le fait « entre dans un groupe secret ».
- **Une foule restait inscrite** sur la place après l'assemblée, jusqu'à la prochaine lecture du lieu. Le ménage passe maintenant partout chaque nuit.
- **Un essai jugeait le chagrin sur un seul veuf**, et le hasard d'une journée suffisait à le renverser. Il en suit maintenant 143, dans douze villages : 41,1 heures de travail la première semaine avec chagrin, 43,0 sans. L'effet est réel mais petit. J'ai choisi de mesurer la première semaine après avoir regardé les chiffres sur vingt jours : il y est du même ordre, et moins net.
- **Un journalier semblait labourer plus vite qu'en vrai.** À l'écran, le champ avançait comme s'il avait apporté sa propre charrue, alors qu'il se sert des outils du patron. Le champ paraissait fini à 1000 quand il en était à 968. Ce défaut date de la 10B ; il ne touchait que l'image, jamais la récolte. L'écart tombe à 9 pour mille : l'arrondi de chaque séance.

## 9. Le code, fichier par fichier

Chaque fichier modifié, avec sa raison et sa différence complète.

### `Source/VoxelAIModule/Private/NpcTradeCommands.cpp` (modifié)

`VoxelAI.Assembly`, `VoxelAI.Groups`, `VoxelAI.Ranks` et `VoxelAI.Bonds`.

```diff
--- avant
+++ apres
@@ -73,4 +73,8 @@
 	}
 
+	void NpcTradeAssembly(const TArray<FString>&, UWorld* World) { NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeAssembly(*V)); }); }
+	void NpcTradeGroups(const TArray<FString>&, UWorld* World) { NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeGroups(*V)); }); }
+	void NpcTradeRanks(const TArray<FString>&, UWorld* World) { NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s"), *DescribeRanks(*V), *DescribeBondage(*V)); }); }
+
 	void NpcTradeLaw(const TArray<FString>& Args, UWorld* World)
 	{
@@ -130,4 +134,10 @@
 	FAutoConsoleCommandWithWorldAndArgs GNpcDecreeCommand(TEXT("VoxelAI.Decree"), TEXT("Phase 11B : decider une loi (serveur). Usage : VoxelAI.Decree <pays> <sujet> <valeur> [religion visee]."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeLaw));
+	FAutoConsoleCommandWithWorldAndArgs GNpcAssemblyCommand(TEXT("VoxelAI.Assembly"), TEXT("Phase 11C : le maire, l'assemblee, les votes, ce qui menace le seigneur (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeAssembly));
+	FAutoConsoleCommandWithWorldAndArgs GNpcGroupsCommand(TEXT("VoxelAI.Groups"), TEXT("Phase 11C : les groupes du village (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeGroups));
+	FAutoConsoleCommandWithWorldAndArgs GNpcRanksCommand(TEXT("VoxelAI.Ranks"), TEXT("Phase 11C : les rangs, qui monte, qui tombe, et la servitude (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeRanks));
 	FAutoConsoleCommandWithWorldAndArgs GNpcTripsCommand(TEXT("VoxelAI.Trips"), TEXT("Phase 10D : les voyages, les aventuriers, et ou chacun se trouve (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeTrips));
```

### `Source/VoxelAIModule/Private/Player/NpcDeeds.cpp` (modifié)

Racheter, aider à fuir, tenir : le client envoie un nombre, le serveur décide.

```diff
--- avant
+++ apres
@@ -4,4 +4,5 @@
 #include "Clock/WorldClockSubsystem.h"
 #include "Sim/SimWorld.h"
+#include "Sim/SimBondage.h"
 #include "Sim/SimJustice.h"
 #include "Sim/SimMind.h"
@@ -37,4 +38,5 @@
 	constexpr double DeedsWalkSeconds = 180.0;            // le temps d'y aller
 	constexpr double DeedsCellCm = 1200.0;
+	constexpr double DeedsThrallCm = 300.0;               // phase 11C : a portee de voix
 	constexpr int32  DeedsNamesPerPage = 6;
 
@@ -129,4 +131,8 @@
 	DOREPLIFETIME(ANpcLawActor, bCanReturn);
 	DOREPLIFETIME(ANpcLawActor, bNearProvost);
+	DOREPLIFETIME(ANpcLawActor, ThrallName);
+	DOREPLIFETIME(ANpcLawActor, ThrallRansom);
+	DOREPLIFETIME(ANpcLawActor, bThrallMine);
+	DOREPLIFETIME(ANpcLawActor, bMayHold);
 }
 
@@ -144,4 +150,6 @@
 void ANpcLawActor::ServerAskWitness_Implementation(uint8 InPage) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->AskWitness(*this, InPage); } }
 void ANpcLawActor::ServerTestify_Implementation(uint32 Case, uint32 Npc) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->Testify(*this, Case, Npc); } }
+
+void ANpcLawActor::ServerBond_Implementation(uint8 What) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->Bond(*this, What); } }
 
 void ANpcLawActor::ClientNote_Implementation(const FString& Text) { if (UNpcDeedsSubsystem* D = UNpcDeedsSubsystem::Get(GetWorld())) { D->ShowNote(Text); } }
@@ -185,4 +193,29 @@
 bool UNpcDeedsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
 TStatId UNpcDeedsSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcDeedsSubsystem, STATGROUP_Tickables); }
+
+// Phase 11C, section 16.5. Aucune de ces trois actions ne rapporte rien : ni argent, ni succes, ni bonus.
+void UNpcDeedsSubsystem::Bond(ANpcLawActor& Desk, uint8 What)
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
+	const APlayerController* PC = Cast<APlayerController>(Desk.GetOwner());
+	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+	if (!V || !Pawn || !Desk.Player.IsValid() || !Desk.Thrall.IsValid() || What < 1 || What > 3) { return; }
+	const FNpcId Who = FindPersonAt(Pawn->GetActorLocation(), DeedsThrallCm);
+	if (Who != Desk.Thrall) { Desk.ClientNote(TEXT("Cette personne s'est éloignée.")); return; }
+	const double Now = FPlatformTime::Seconds();
+	if (What == 3 && Now - Desk.HoldAsked > 8.0)
+	{
+		Desk.HoldAsked = Now;
+		Desk.ClientNote(TEXT("Tenir quelqu'un de force : presque tous te mépriseront, on refusera de te vendre et de te loger, et cette personne gardera toutes ses raisons de fuir. U encore une fois, si c'est vraiment ce que tu veux."));
+		return;
+	}
+	const EBondDeal Deal = What == 2 ? PlayerHelpsFlee(*V, Desk.Player, Who) : PlayerRansoms(*V, Desk.Player, Who, What == 1);
+	Land->NoteVillageChanged();
+	static const TCHAR* Done[] = { TEXT(""), TEXT("C'est fait : cette personne est libre."), TEXT("Le départ a réussi : cette nuit, par le chemin que tu as montré."), TEXT("C'est fait. Tout le village le saura demain.") };
+	static const TCHAR* Not[(int32)EBondDeal::Count] = { TEXT(""), TEXT("Ce n'est plus possible."), TEXT("Tu n'as pas assez d'argent."), TEXT("Non : trop de peur, ou on ne te laissera pas faire."), TEXT("C'est un crime, et la plainte est déjà déposée.") };
+	Desk.ClientNote(Deal == EBondDeal::Done ? Done[What] : Not[(int32)Deal]);
+	Desk.HoldAsked = -100.0;
+}
 
 FNpcId UNpcDeedsSubsystem::FindPersonAt(const FVector& Cm, double MaxCm, FVector* OutCm) const
@@ -450,4 +483,13 @@
 		D->bCanReturn = Stock.IsValid() && V.Loot.ContainsByPredicate([&](const FSimLoot& X) { return X.Holder == D->Player && X.From == Stock; });
 		D->bNearProvost = bHere && NearProvost(*D);
+		// Presque toujours personne : on ne cherche que la ou la servitude existe.
+		const FNpcId Close = bHere && V.Bonds.Num() > 0 ? FindPersonAt(Cm, DeedsThrallCm) : FNpcId();
+		const FSimBond* B = Close.IsValid() ? FindBond(V, Close) : nullptr;
+		const FNpcRecord* Held = B && B->State == (uint8)EBondState::Held ? V.FindNpc(Close) : nullptr;
+		D->Thrall = Held ? Close : FNpcId();
+		D->ThrallName = Held ? DeedsName(V, Close) : FString();
+		D->ThrallRansom = Held ? B->Ransom : 0;
+		D->bThrallMine = Held && B->Holder == D->Player;
+		D->bMayHold = V.Society.Bond.bPlayerCanHoldBond;
 	}
 }
@@ -554,4 +596,14 @@
 		if (Desk->bNearStock) { Lines.Add(TEXT("G  Prendre")); if (PC->WasInputKeyJustPressed(EKeys::G)) { Desk->ServerTake(); } }
 		if (Desk->bCanReturn) { Lines.Add(TEXT("H  Rendre")); if (PC->WasInputKeyJustPressed(EKeys::H)) { Desk->ServerReturn(); } }
+	}
+	if (Page.Case == 0 && !Desk->ThrallName.IsEmpty() && Desk->State != (uint8)EPlayerLaw::Summoned)
+	{
+		Lines.Add(FString::Printf(TEXT("%s vit en servitude."), *Desk->ThrallName));
+		Lines.Add(Desk->bThrallMine ? FString(TEXT("R  Lui rendre sa liberté")) : FString::Printf(TEXT("R  Racheter sa liberté : %d deniers (tu en as %d)"), Desk->ThrallRansom, Desk->Money));
+		if (!Desk->bThrallMine) { Lines.Add(TEXT("F  L'aider à fuir cette nuit")); }
+		if (!Desk->bThrallMine && Desk->bMayHold) { Lines.Add(TEXT("U  Tenir cette personne")); }
+		if (PC->WasInputKeyJustPressed(EKeys::R)) { Desk->ServerBond(1); }
+		else if (!Desk->bThrallMine && PC->WasInputKeyJustPressed(EKeys::F)) { Desk->ServerBond(2); }
+		else if (!Desk->bThrallMine && Desk->bMayHold && PC->WasInputKeyJustPressed(EKeys::U)) { Desk->ServerBond(3); }
 	}
 	if (Now < NoteUntil) { Lines.Insert(Note, 0); }
```

### `Source/VoxelAIModule/Private/Talk/TalkText.cpp` (modifié)

Ces trois faits racontés, en français et en anglais.

```diff
--- avant
+++ apres
@@ -301,4 +301,23 @@
 				{ TEXT("Je prie comme priait ma mère. Où est le mal ?"), TEXT("I pray the way my mother prayed. Where is the harm?") },
 				{ TEXT("On raconte que tu pries comme la loi le défend."), TEXT("They say you pray in a way the law forbids.") } });
+			Add(EFactType::VotedAgainst, {
+				{ TEXT("{S} a levé la main contre le seigneur, je l'ai vu de mes yeux."), TEXT("{S} raised a hand against the lord, I saw it myself.") },
+				{ TEXT("{S} a levé la main contre le seigneur, on me l'a dit."), TEXT("{S} raised a hand against the lord, or so I was told.") },
+				{ TEXT("{S} aurait levé la main contre le seigneur, à ce qu'il paraît."), TEXT("They say {S} raised a hand against the lord.") },
+				{ TEXT("J'ai levé la main contre le seigneur, devant tout le monde."), TEXT("I raised my hand against the lord, in front of everyone.") },
+				{ TEXT("On raconte que tu as levé la main contre le seigneur."), TEXT("They say you raised your hand against the lord.") } });
+			Add(EFactType::JoinedGroup, {
+				{ TEXT("{S} a fondé un groupe, j'y étais."), TEXT("{S} founded a group, I was there.") },
+				{ TEXT("{S} a fondé un groupe, on me l'a dit."), TEXT("{S} founded a group, or so I was told.") },
+				{ TEXT("{S} aurait fondé un groupe, à ce qu'il paraît."), TEXT("They say {S} founded a group.") },
+				{ TEXT("Nous avons fondé un groupe. Nous nous aidons entre nous."), TEXT("We founded a group. We help one another.") },
+				{ TEXT("On raconte que tu as fondé un groupe."), TEXT("They say you founded a group.") } });
+			// Seuls les membres le savent, et son importance est nulle : personne n'en parle de lui-meme. Ces phrases ne nomment rien.
+			Add(EFactType::JoinedSecret, {
+				{ TEXT("{S} est des nôtres. N'en parle à personne."), TEXT("{S} is one of us. Tell no one.") },
+				{ TEXT("{S} serait des nôtres, on me l'a dit tout bas."), TEXT("{S} is one of us, or so I was told in a whisper.") },
+				{ TEXT("{S} serait des nôtres, à ce qu'il paraît."), TEXT("They say {S} is one of us.") },
+				{ TEXT("Je suis des vôtres, à présent."), TEXT("I am one of you now.") },
+				{ TEXT("Tu es des nôtres, à présent."), TEXT("You are one of us now.") } });
 			Add(EFactType::SeeksWork, {
 				{ TEXT("{S} cherche du travail, je l'ai vu de mes yeux."), TEXT("{S} is looking for work, I saw it myself.") },
```

### `Source/VoxelAIModule/Public/Player/NpcDeeds.h` (modifié)

Ce que le joueur voit de quelqu'un que l'on tient.

```diff
--- avant
+++ apres
@@ -73,4 +73,9 @@
 	UPROPERTY(Replicated) bool bCanReturn = false;
 	UPROPERTY(Replicated) bool bNearProvost = false;
+	// Phase 11C : quelqu'un que l'on tient en servitude est devant lui.
+	UPROPERTY(Replicated) FString ThrallName;            // vide : personne
+	UPROPERTY(Replicated) int32 ThrallRansom = 0;
+	UPROPERTY(Replicated) bool bThrallMine = false;      // c'est lui qui le tient
+	UPROPERTY(Replicated) bool bMayHold = false;         // ce serveur le permet
 
 	UFUNCTION(Server, Reliable) void ServerTake();
@@ -79,4 +84,6 @@
 	UFUNCTION(Server, Reliable) void ServerAskWitness(uint8 Page);
 	UFUNCTION(Server, Reliable) void ServerTestify(uint32 Case, uint32 Npc);
+	/** 1 racheter sa liberte (ou la rendre), 2 l'aider a fuir, 3 le tenir soi-meme. De qui : le serveur le sait. */
+	UFUNCTION(Server, Reliable) void ServerBond(uint8 What);
 
 	UFUNCTION(Client, Reliable) void ClientNote(const FString& Text);
@@ -88,4 +95,6 @@
 	double LastHit = -100.0, LastAsk = -100.0;
 	double JailLeft = 0.0, WalkLeft = 0.0;
+	FNpcId Thrall;                                       // celui que le serveur voit devant lui
+	double HoldAsked = -100.0;                           // tenir quelqu'un se demande deux fois
 	TMap<uint32, int32> Met;                             // habitant -> dernier jour ou il l'a croise
 	void ServerSlow(float Seconds);
@@ -100,5 +109,5 @@
 /**
  * Serveur : un guichet par joueur, les verifications, l'horloge du cachot. Chez chaque joueur : la petite fenetre.
- *   G prendre, H rendre, J temoigner, 1 a 6 choisir. Libres dans les IMC du projet.
+ *   G prendre, H rendre, J temoigner, 1 a 6 choisir ; R racheter une liberte, F aider a fuir, U tenir. Libres dans les IMC du projet.
  *   VoxelAI.Law [fine]   ma situation ; avec un montant : une sommation d'essai (serveur)
  */
@@ -120,4 +129,5 @@
 	void AskWitness(ANpcLawActor& Desk, uint8 Page);
 	void Testify(ANpcLawActor& Desk, uint32 Case, uint32 Npc);
+	void Bond(ANpcLawActor& Desk, uint8 What);
 	/** L'habitant le plus proche de ce point, selon la simulation et ce que l'on en montre. */
 	FNpcId FindPersonAt(const FVector& Cm, double MaxCm, FVector* OutCm = nullptr) const;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimAdventure.cpp` (modifié)

Les aventuriers et leur guilde passent par la donnée commune.

```diff
--- avant
+++ apres
@@ -43,9 +43,29 @@
 	}
 
+	// Phase 11C : le groupe d'un aventurier est une ligne de World.Members, comme pour tous les autres groupes.
+	uint32 AdvGroupOf(const FSimWorld& World, FNpcId Npc) { return GroupOf(World, Npc, EGroupKind::Adventurers); }
+	void AdvEnter(FSimWorld& World, FNpcId Npc, uint32 Group)
+	{
+		const uint32 Old = AdvGroupOf(World, Npc);
+		if (Old == Group) { return; }
+		if (Old != 0) { LeaveGroup(World, Npc, Old); }
+		FNpcId Founder;
+		Founder.Value = Group;                                     // il porte le numero de celui qui l'a forme
+		AddGroup(World, Group, EGroupKind::Adventurers, Founder, FLocationId());
+		JoinGroup(World, Npc, Group);
+	}
+	int64 AdvGuildMoney(const FSimWorld& World) { const FSimGroup* G = FindGroupOfKind(World, EGroupKind::AdventurerGuild); return G ? G->Money : 0; }
+	void AdvGuildAdd(FSimWorld& World, int64 Deniers)
+	{
+		const FSimGroup* G = FindGroupOfKind(World, EGroupKind::AdventurerGuild);
+		const uint32 Id = G ? G->Id : AddGroup(World, NewGroupId(World), EGroupKind::AdventurerGuild, FNpcId(), FLocationId()).Id;
+		FindGroup(World, Id)->Money += (int32)Deniers;
+	}
+
 	// Qui, dans ce groupe, peut y aller maintenant.
 	TArray<FNpcId> AdvReadyOf(const FSimWorld& World, uint32 Group)
 	{
 		TArray<FNpcId> Out;
-		for (const FSimAdventurer& A : World.Adventurers) { if (A.Group == Group && AdvReady(World, A.Npc)) { Out.Add(A.Npc); } }
+		for (const FSimAdventurer& A : World.Adventurers) { if (AdvGroupOf(World, A.Npc) == Group && AdvReady(World, A.Npc)) { Out.Add(A.Npc); } }
 		return Out;
 	}
@@ -58,6 +78,7 @@
 		for (const FSimAdventurer& A : World.Adventurers)
 		{
-			Out.AddUnique(A.Group);
-			Name.FindOrAdd(A.Group) += (int32)A.Kept - 2 * (int32)A.Failed;
+			const uint32 Mine = AdvGroupOf(World, A.Npc);
+			Out.AddUnique(Mine);
+			Name.FindOrAdd(Mine) += (int32)A.Kept - 2 * (int32)A.Failed;
 		}
 		Out.Sort([&Name](uint32 A, uint32 B) { const int32 NA = Name[A], NB = Name[B]; return NA != NB ? NA > NB : A < B; });
@@ -81,5 +102,5 @@
 			const int64 Share = Sum * World.Adventure.GuildShare / AdvOne;
 			A->Money -= Share;
-			World.Guild.Money += Share;
+			AdvGuildAdd(World, Share);
 			World.AdventureStats.GuildTook += Share;
 			Sum -= Share;
@@ -93,5 +114,5 @@
 		for (FSimAdventurer& A : World.Adventurers)
 		{
-			if (A.Group != Group) { continue; }
+			if (AdvGroupOf(World, A.Npc) != Group) { continue; }
 			A.LastDay = AdvToday(World);
 			uint16& Count = bKept ? A.Kept : A.Failed;
@@ -156,5 +177,5 @@
 			for (const FSimAdventurer& A : World.Adventurers)
 			{
-				if (A.Group != Group || A.Npc == Npc) { continue; }
+				if (AdvGroupOf(World, A.Npc) != Group || A.Npc == Npc) { continue; }
 				const int32 Like = FMath::Min(GetOpinion(World, Npc, A.Npc, World.Now), GetOpinion(World, A.Npc, Npc, World.Now));
 				++Count;
@@ -332,7 +353,7 @@
 			if (!IsBedridden(World, A.Npc)) { continue; }
 			FSimLocation* Home = SimStock::Find(World, AdvHomeOf(World, A.Npc));
-			const int64 Help = FMath::Min(G.Money, AdvPrice(World, World.Adventure.GuildHelp));
+			const int64 Help = FMath::Min(AdvGuildMoney(World), AdvPrice(World, World.Adventure.GuildHelp));
 			if (!Home || Help <= 0 || Home->Money > 2 * Help) { continue; }
-			G.Money -= Help;
+			AdvGuildAdd(World, -Help);
 			Home->Money += Help;
 			World.AdventureStats.GuildGave += Help;
@@ -370,7 +391,8 @@
 	FSimAdventurer A;
 	A.Npc = Npc;
-	A.Group = AdvPickGroup(World, Npc);
+	const uint32 Group = AdvPickGroup(World, Npc);
 	A.SinceDay = A.LastDay = AdvToday(World);
 	World.Adventurers.Insert(A, Algo::LowerBoundBy(World.Adventurers, Npc.Value, [](const FSimAdventurer& X) { return X.Npc.Value; }));
+	AdvEnter(World, Npc, Group);
 	R->State.Job = Job->Id;
 	++World.AdventureStats.Joined;
@@ -468,9 +490,10 @@
 			++World.AdventureStats.Dead;
 			FSimLocation* Home = SimStock::Find(World, R->State.Home);   // la guilde aide la veuve
-			const int64 Help = FMath::Min(World.Guild.Money, 2 * AdvPrice(World, World.Adventure.GuildHelp));
-			if (Home && Home->Mouths > 0 && Help > 0) { World.Guild.Money -= Help; Home->Money += Help; World.AdventureStats.GuildGave += Help; }
+			const int64 Help = FMath::Min(AdvGuildMoney(World), 2 * AdvPrice(World, World.Adventure.GuildHelp));
+			if (Home && Home->Mouths > 0 && Help > 0) { AdvGuildAdd(World, -Help); Home->Money += Help; World.AdventureStats.GuildGave += Help; }
 		}
 		else { ++World.AdventureStats.LeftIt; }
 		if (bTired && R->State.Job == Job->Id) { R->State.Job = World.Jobs[LabourerJob(World)].Id; }
+		LeaveGroup(World, A.Npc, AdvGroupOf(World, A.Npc));
 		World.Adventurers.RemoveAt(i);
 	}
@@ -489,6 +512,7 @@
 		{
 			const FSimAdventurer A = World.Adventurers[i];
-			const bool bAlone = !World.Adventurers.ContainsByPredicate([&A](const FSimAdventurer& B) { return B.Npc != A.Npc && B.Group == A.Group; });
-			if (bAlone && !AdvBusy(World, A.Group)) { World.Adventurers[i].Group = AdvPickGroup(World, A.Npc); }
+			const uint32 Mine = AdvGroupOf(World, A.Npc);
+			const bool bAlone = !World.Adventurers.ContainsByPredicate([&World, &A, Mine](const FSimAdventurer& B) { return B.Npc != A.Npc && AdvGroupOf(World, B.Npc) == Mine; });
+			if (bAlone && !AdvBusy(World, Mine)) { AdvEnter(World, A.Npc, AdvPickGroup(World, A.Npc)); }
 		}
 	}
@@ -497,5 +521,5 @@
 	{
 		const FSimContract C = World.Contracts[i];
-		const bool bNobody = !World.Adventurers.ContainsByPredicate([&C](const FSimAdventurer& A) { return A.Group == C.Group; });
+		const bool bNobody = !World.Adventurers.ContainsByPredicate([&World, &C](const FSimAdventurer& A) { return AdvGroupOf(World, A.Npc) == C.Group; });
 		bool bDone = bNobody;                                      // plus personne pour le tenir : l'avance est perdue
 		if (bNobody) { ++World.AdventureStats.Failed[(int32)C.Kind]; }
@@ -534,5 +558,5 @@
 	Text += FString::Printf(TEXT(" ; paye %lld deniers, %lld hors-la-loi pris. "), (long long)S.Paid, (long long)S.Outlaws);
 	Text += World.Guild.Country.IsNone() ? FString(TEXT("Pas de guilde.")) : FString::Printf(TEXT("Guilde de %s a la ville %d : caisse %lld, pris %lld, donne %lld."),
-		*World.Guild.Country.ToString(), World.Guild.Town, (long long)World.Guild.Money, (long long)S.GuildTook, (long long)S.GuildGave);
+		*World.Guild.Country.ToString(), World.Guild.Town, (long long)AdvGuildMoney(World), (long long)S.GuildTook, (long long)S.GuildGave);
 	int32 Free = 0, Tempted = 0, Best = -1000;
 	for (const FNpcRecord& R : World.Population)
@@ -557,5 +581,5 @@
 	}
 	for (const FSimContract& C : World.Contracts) { if (C.Price < C.Advance || C.Advance < 0 || C.Kind >= EContract::Count) { OutError = TEXT("Contrat impossible"); return false; } }
-	if (World.Guild.Money < 0) { OutError = TEXT("La caisse de la guilde est sous zero"); return false; }
+	if (AdvGuildMoney(World) < 0) { OutError = TEXT("La caisse de la guilde est sous zero"); return false; }
 	return true;
 }
@@ -575,5 +599,12 @@
 		World.Guild.Allies.SetNum(Allies);
 	}
-	for (FSimAdventurer& A : World.Adventurers) { Ar << A.Npc << A.Group << A.SinceDay << A.LastDay << A.Kept << A.Failed; }
+	// Le format de la phase 10 ne change pas. Une ancienne partie retrouve donc ses groupes ici ; une partie de la 11C les relit ensuite dans son bloc.
+	if (Ar.IsLoading()) { ResetSociety(World); }
+	for (FSimAdventurer& A : World.Adventurers)
+	{
+		uint32 Group = Ar.IsSaving() ? AdvGroupOf(World, A.Npc) : 0;
+		Ar << A.Npc << Group << A.SinceDay << A.LastDay << A.Kept << A.Failed;
+		if (Ar.IsLoading() && !Ar.IsError() && Group != 0) { AdvEnter(World, A.Npc, Group); }
+	}
 	for (FSimContract& C : World.Contracts)
 	{
@@ -583,5 +614,7 @@
 	}
 	SimArchive::SerializeName(Ar, World.Guild.Country);
-	Ar << World.Guild.Town << World.Guild.SinceDay << World.Guild.Money;
+	int64 GuildMoney = AdvGuildMoney(World);
+	Ar << World.Guild.Town << World.Guild.SinceDay << GuildMoney;
+	if (Ar.IsLoading() && !Ar.IsError() && GuildMoney > 0) { AdvGuildAdd(World, GuildMoney); }
 	for (FName& N : World.Guild.Allies) { SimArchive::SerializeName(Ar, N); }
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimAssembly.cpp` (nouveau fichier)

Le maire, la réunion, les orateurs, les mains levées, et les quatre façons de renverser un seigneur.

```diff
--- avant
+++ apres
@@ -0,0 +1,468 @@
+#include "Sim/SimAssembly.h"
+#include "Sim/SimSociety.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimCrisis.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimLord.h"
+#include "Sim/SimPlot.h"
+#include "Sim/SimRealm.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimUtility.h"
+#include "Random/SimSeed.h"
+
+// Phase 11C : le maire et l'assemblee. Noms prefixes "Asm".
+namespace
+{
+	constexpr int32 AsmOne = 1000;
+	int32 AsmToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 AsmDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Society), 200 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+	const FNpcRecord* AsmLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = World.FindNpc(Id); return R && IsSimulatedNpc(*R) ? R : nullptr; }
+	int64 AsmPurse(const FSimWorld& World, const FSimLocation& L) { return (int64)World.Economy.StartPursePerMouth * FMath::Max(1, (int32)L.Mouths) * PriceLevel(World) / AsmOne; }
+	bool AsmFit(const FSimWorld& World, const FNpcRecord& R) { return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 18 && !FindOutlaw(World, R.Identity.Id) && !FindHeld(World, R.Identity.Id) && !IsBedridden(World, R.Identity.Id); }
+
+	/** Ce que le village pense de lui, en moyenne, parmi ceux qui en pensent quelque chose. */
+	int32 AsmAnger(const FSimWorld& World)
+	{
+		int64 Sum = 0; int32 N = 0;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!AsmFit(World, R) || IsNoble(World, R)) { continue; }
+			Sum += GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now); ++N;
+		}
+		return N > 0 ? (int32)(Sum / N) : 0;
+	}
+	int32 AsmWorry(const FSimWorld& World)
+	{
+		int64 Sum = 0; int32 N = 0;
+		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { Sum += WorryOf(World, L.Id); ++N; } }
+		return N > 0 ? (int32)(Sum / N) : 0;
+	}
+	int32 AsmThefts(const FSimWorld& World)
+	{
+		int32 N = 0;
+		for (const FSimCase& C : World.Cases) { N += C.Fact == EFactType::Stole && AsmToday(World) - C.OpenDay < 120 ? 1 : 0; }
+		return N;
+	}
+
+	/** Le maire : nomme par le seigneur, le clerge ou les anciens, ou choisi par le village. La table decide, pas ce fichier. */
+	void AsmMayor(FSimWorld& World)
+	{
+		FSimAssembly& A = World.Assembly;
+		const FNpcRecord* Now = AsmLive(World, A.Mayor);
+		if (Now && AsmFit(World, *Now) && Now->GetAgeYears(World.Now) <= 75 && AsmToday(World) - A.MayorDay < World.Society.Assembly.MayorDays) { return; }
+		const FNpcId By = RoleHolder(World, WhoDecides(CountryOf(World).Regime, EMatter::Mayor));
+		const FNpcRecord* Best = nullptr;
+		int32 Most = MIN_int32;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FNpcId Id = R.Identity.Id;
+			if (!AsmFit(World, R) || IsNoble(World, R) || R.GetAgeYears(World.Now) < 30 || R.GetAgeYears(World.Now) > 70) { continue; }
+			// Celui qui nomme choisit qui lui plait. Sans personne pour nommer, la reputation de chacun aupres de ses voisins.
+			int32 Liked = By.IsValid() ? 3 * GetOpinion(World, By, Id, World.Now) : 0;
+			const FSimLocation* Home = FindLocation(World, R.State.Home);
+			const int32 At = Home ? (int32)Home->Id.Value - 1 : INDEX_NONE;
+			if (!By.IsValid() && World.NeighboursOfLocation.IsValidIndex(At))
+			{
+				for (const int32 N : World.NeighboursOfLocation[At]) { Liked += GetOpinion(World, HouseholdHead(World, World.Locations[N].Id), Id, World.Now); }
+			}
+			const int32 Note = Liked + PersonalityAt(World, R, EPersonalityAxis::Ambition) + PersonalityAt(World, R, EPersonalityAxis::Sociability) + AsmDraw(World, 1, Id.Value, (uint64)AsmToday(World), 60);
+			if (Note > Most) { Most = Note; Best = &R; }
+		}
+		if (Best) { A.Mayor = Best->Identity.Id; A.MayorDay = AsmToday(World); }
+	}
+
+	/** Le sujet le plus pressant. Aucun : pas d'assemblee, on ne derange pas les gens pour rien. */
+	ETopic AsmTopic(const FSimWorld& World)
+	{
+		const FAssemblyRules& X = World.Society.Assembly;
+		const FSimAssembly& A = World.Assembly;
+		const int32 Today = AsmToday(World);
+		const int32 Anger = AsmAnger(World), Worry = AsmWorry(World);
+		int32 Score[(int32)ETopic::Count] = {};
+		Score[(int32)ETopic::Complaint] = RealmOn(World) && Anger <= X.AngerFrom && Today - A.ComplaintDay >= X.ComplaintRestDays && Today - A.OverthrowDay >= X.OverthrowRestDays ? 400 - 10 * Anger : 0;
+		Score[(int32)ETopic::Aid] = Worry >= 150 ? 200 + Worry : 0;
+		Score[(int32)ETopic::Watch] = Today >= A.WatchUntil ? FMath::Min(600, AsmThefts(World) * 60) : 0;
+		Score[(int32)ETopic::Strangers] = Today >= FMath::Max(A.WelcomeUntil, A.ClosedUntil) ? 100 + AsmDraw(World, 2, (uint64)Today, 0, 100) : 0;
+		if (A.LastTopic < (uint8)ETopic::Count) { Score[A.LastTopic] = Score[A.LastTopic] * 6 / 10; }
+		int32 Best = 0;
+		for (int32 k = 1; k < (int32)ETopic::Count; ++k) { if (Score[k] > Score[Best]) { Best = k; } }
+		return (ETopic)Best;
+	}
+
+	/** Ce que SA maison y gagne, -100 a 100. */
+	int32 AsmInterest(const FSimWorld& World, const FNpcRecord& R, ETopic Topic)
+	{
+		const FSimLocation* Home = FindLocation(World, R.State.Home);
+		if (!Home) { return 0; }
+		const int64 Purse = FMath::Max<int64>(1, AsmPurse(World, *Home));
+		const int32 Rich = (int32)FMath::Clamp<int64>(Home->Money * 100 / Purse - 100, -100, 200);    // -100 : rien ; 0 : ordinaire
+		switch (Topic)
+		{
+		case ETopic::Aid:       return FMath::Clamp(-Rich / 2 + (ValueAt(World, R, ESimValue::Faith) + ValueAt(World, R, ESimValue::Honour) - ValueAt(World, R, ESimValue::Money) - 40) / 2, -100, 100);
+		case ETopic::Watch:     return FMath::Clamp(Rich / 3 + AsmThefts(World) * 5 - PersonalityAt(World, R, EPersonalityAxis::Courage) / 5 - 10, -100, 100);
+		case ETopic::Complaint: return FMath::Clamp(-GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now), -100, 100);
+		case ETopic::Strangers: return FMath::Clamp((PersonalityAt(World, R, EPersonalityAxis::Curiosity) + PersonalityAt(World, R, EPersonalityAxis::Sociability)) / 3 - WorryOf(World, Home->Id) / 8, -100, 100);
+		default: return 0;
+		}
+	}
+
+	/** Une part de ce qui depasse la bourse ordinaire de chaque foyer. Personne ne paie de sa necessite. */
+	int64 AsmCollect(FSimWorld& World, int32 PerMille)
+	{
+		int64 Sum = 0;
+		for (FSimLocation& L : World.Locations)
+		{
+			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
+			const int64 Part = FMath::Max<int64>(0, L.Money - AsmPurse(World, L)) * PerMille / AsmOne;
+			L.Money -= Part; Sum += Part;
+		}
+		return Sum;
+	}
+
+	void AsmGive(FSimWorld& World, int64 Pot)
+	{
+		TArray<int32> Poor;
+		for (int32 i = 0; i < World.Locations.Num(); ++i) { const FSimLocation& L = World.Locations[i]; if (L.Kind == ELocationKind::House && L.Mouths > 0 && L.Money < AsmPurse(World, L) / 2) { Poor.Add(i); } }
+		Poor.StableSort([&World](int32 A, int32 B) { return World.Locations[A].Money < World.Locations[B].Money; });
+		if (Poor.Num() == 0) { SimStock::Find(World, World.Eco.Hall)->Money += Pot; return; }
+		const int64 Each = Pot / Poor.Num();
+		for (const int32 i : Poor) { World.Locations[i].Money += Each; }
+		World.Locations[Poor[0]].Money += Pot - Each * Poor.Num();     // les deniers qui restent : au plus pauvre
+	}
+
+	// ---------- Contre le seigneur ----------
+	void AsmStrike(FSimWorld& World)
+	{
+		FSimAssembly& A = World.Assembly;
+		const FAssemblyRules& X = World.Society.Assembly;
+		TArray<uint32> Homes;
+		TArray<int32> Thresholds;
+		for (const FSimParcel& P : World.Parcels)
+		{
+			const FNpcRecord* H = AsmLive(World, HouseholdHead(World, P.Home));
+			if (!H || IsNoble(World, *H) || Homes.Contains(P.Home.Value)) { continue; }
+			// Combien doit-il en voir avant d'oser ? Le courage, la rancune et la loyaute.
+			const int32 Opinion = GetOpinion(World, H->Identity.Id, World.Domain.Head, World.Now);
+			Homes.Add(P.Home.Value);
+			Thresholds.Add(FMath::Max(0, 14 - PersonalityAt(World, *H, EPersonalityAxis::Courage) / 8 + PersonalityAt(World, *H, EPersonalityAxis::Loyalty) / 10 + Opinion / 3));
+		}
+		const int32 Size = RiotSize(Thresholds);
+		if (Homes.Num() == 0 || Size * AsmOne < Homes.Num() * X.StrikeLeastPerMille) { return; }
+		TArray<int32> Order;
+		for (int32 i = 0; i < Homes.Num(); ++i) { Order.Add(i); }
+		Order.Sort([&](int32 L, int32 R) { return Thresholds[L] != Thresholds[R] ? Thresholds[L] < Thresholds[R] : Homes[L] < Homes[R]; });
+		A.Strikers.Reset();
+		for (int32 i = 0; i < Size; ++i) { A.Strikers.Add(Homes[Order[i]]); }
+		A.Strikers.Sort();
+		A.StrikeUntil = AsmToday(World) + X.StrikeDays;
+		++World.AssemblyStats.Strikes;
+	}
+
+	bool AsmRevolt(FSimWorld& World)
+	{
+		TArray<int32> Thresholds;
+		TArray<FNpcId> Who;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 Opinion = AsmFit(World, R) && !IsNoble(World, R) && R.GetAgeYears(World.Now) <= 60 ? GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now) : 0;
+			if (Opinion > -30) { continue; }
+			Who.Add(R.Identity.Id);
+			Thresholds.Add(FMath::Max(0, 22 - PersonalityAt(World, R, EPersonalityAxis::Courage) / 8 - PersonalityAt(World, R, EPersonalityAxis::Aggressiveness) / 12 + Opinion / 5));
+		}
+		const int32 Size = RiotSize(Thresholds);
+		if (Size < World.Society.Assembly.RevoltLeast) { return false; }
+		++World.AssemblyStats.Revolts;
+		RealmReport(World, EMail::Riot, Size);
+		return OverthrowLord(World, EOverthrow::Revolt);
+	}
+
+	/** Le souverain n'a que la lettre. Il ne sait pas ce qui s'est vraiment passe. */
+	void AsmAnswer(FSimWorld& World)
+	{
+		FSimAssembly& A = World.Assembly;
+		A.AnswerDay = 0;
+		if (!RealmOn(World)) { return; }
+		const int32 Note = A.ComplaintWeight + AsmDraw(World, 3, (uint64)A.ComplaintDay, 0, 400) - 200;
+		const EVerdictOnLord V = Note >= 750 ? EVerdictOnLord::Replaces : Note >= 500 ? EVerdictOnLord::Punishes : Note >= 250 ? EVerdictOnLord::Supports : EVerdictOnLord::SendsSoldiers;
+		++World.AssemblyStats.Answers[(int32)V];
+		if (V == EVerdictOnLord::Replaces) { OverthrowLord(World, EOverthrow::Complaint); }
+		else if (V == EVerdictOnLord::Punishes)                       // une amende au domaine, rendue aux plus pauvres du village
+		{
+			FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+			const int64 Fine = Hall ? FMath::Max<int64>(0, Hall->Money / 10) : 0;
+			if (Fine > 0) { Hall->Money -= Fine; AsmGive(World, Fine); }
+			World.Domain.Choice = (uint8)EAlmsChoice::Give;
+		}
+		else if (V == EVerdictOnLord::SendsSoldiers) { A.StrikeUntil = 0; A.Strikers.Reset(); }   // personne ne tient tete a une troupe
+	}
+}
+
+// =====================================================================
+//  Le vote
+// =====================================================================
+int32 VoterStance(const FAssemblyRules& Rules, const FVoterView& V, TConstArrayView<FSpeakerView> Speakers)
+{
+	int32 Words = 0;
+	for (int32 i = 0; i < Speakers.Num() && i < V.SpeakerOpinion.Num(); ++i) { Words += V.SpeakerOpinion[i] * Speakers[i].Talent * (Speakers[i].Side >= 0 ? 1 : -1); }
+	// La main se voit : voter contre le seigneur coute d'autant plus qu'on est craintif. Un brave n'a pas peur.
+	const int32 Fear = V.bAgainstLord ? -Rules.FearOfLord * FMath::Clamp(100 - V.Courage, 0, 200) / 200 : 0;
+	return V.Interest * Rules.InterestWeight + Words / 100 + V.School + Fear;
+}
+
+FVoteResult HoldVote(const FAssemblyRules& Rules, TConstArrayView<FVoterView> Voters, TConstArrayView<FSpeakerView> Speakers)
+{
+	FVoteResult R;
+	R.Hands.Reserve(Voters.Num());
+	for (const FVoterView& V : Voters)
+	{
+		const bool bBefore = VoterStance(Rules, V, {}) > 0;
+		const bool bAfter = VoterStance(Rules, V, Speakers) > 0;
+		R.Changed += bBefore != bAfter ? 1 : 0;
+		(bAfter ? R.Yes : R.No) += 1;
+		R.Hands.Add(bAfter);
+	}
+	return R;
+}
+
+// =====================================================================
+//  La reunion
+// =====================================================================
+void AddAssemblyOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
+{
+	const FAssemblyRules& X = World.Society.Assembly;
+	const int32 Minute = (int32)((World.Now % SimTime::Day) / 60);
+	if (World.Assembly.Day != AsmToday(World) || World.Assembly.Topic == 0 || Minute < X.StartMinute || Minute > X.EndMinute - 20 || !SocietyOn(World) || !AsmFit(World, R)) { return; }
+	const int32 Stake = FMath::Abs(AsmInterest(World, R, (ETopic)World.Assembly.Topic));
+	const int32 Will = FMath::Clamp(520 + 3 * Stake + PersonalityAt(World, R, EPersonalityAxis::Sociability) + (R.Identity.Id == World.Assembly.Mayor ? 400 : 0), 0, 950);
+	const int32 C[] = { Will, SimUtility::InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)) };
+	FActivityOption& O = Options.AddDefaulted_GetRef();
+	O.Option = EActivityOption::Assembly;
+	O.Choice.Type = ENpcActivity::Assembly;
+	O.Choice.Location = World.Eco.Hall;
+	O.Choice.DurationMinutes = FMath::Max(20, X.EndMinute - Minute);
+	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
+	O.AddTerm(EScoreTerm::Urgency, C[0]);
+	O.AddTerm(EScoreTerm::Fatigue, C[1]);
+}
+
+void ExecuteAssembly(FSimWorld& World)
+{
+	FSimAssembly& A = World.Assembly;
+	const FAssemblyRules& X = World.Society.Assembly;
+	const ETopic Topic = (ETopic)A.Topic;
+	const int32 Today = AsmToday(World);
+	if (!SocietyOn(World) || A.Day != Today || Topic == ETopic::None) { return; }
+	A.Day = 0; A.Topic = 0; A.LastDay = Today; A.LastTopic = (uint8)Topic;
+	// 1) Une voix par foyer : l'adulte present le plus age. Trie par maison, donc toujours le meme ordre.
+	TMap<uint32, int32> Eldest;                                    // recherche seulement
+	TArray<int32> Voters;
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (R.State.Activity.Type != ENpcActivity::Assembly || R.State.Activity.Arrive > World.Now || !AsmFit(World, R) || IsNoble(World, R)) { continue; }
+		int32* Had = Eldest.Find(R.State.Home.Value);
+		if (!Had) { Eldest.Add(R.State.Home.Value, Voters.Add(i)); }
+		else if (R.Identity.BirthTime < World.Population[Voters[*Had]].Identity.BirthTime) { Voters[*Had] = i; }
+	}
+	Voters.Sort([&World](int32 L, int32 R) { return World.Population[L].State.Home.Value < World.Population[R].State.Home.Value; });
+	if (Voters.Num() < 5) { return; }                              // trop peu : on se reverra a la saison prochaine
+	// 2) Trois a cinq orateurs : l'audace et ce qu'ils ont a y gagner.
+	TArray<TPair<int32, int32>> Bold;
+	for (const int32 i : Voters)
+	{
+		const FNpcRecord& R = World.Population[i];
+		const int32 Note = PersonalityAt(World, R, EPersonalityAxis::Courage) + PersonalityAt(World, R, EPersonalityAxis::Ambition) / 2 + FMath::Abs(AsmInterest(World, R, Topic)) + (R.Identity.Id == A.Mayor ? 60 : 0);
+		if (Note > 40) { Bold.Add({ Note, i }); }
+	}
+	Bold.Sort([](const TPair<int32, int32>& L, const TPair<int32, int32>& R) { return L.Key != R.Key ? L.Key > R.Key : L.Value < R.Value; });
+	const int32 Talkers = FMath::Min(Bold.Num(), FMath::Clamp(Voters.Num() / 15, X.SpeakersMin, X.SpeakersMax));
+	TArray<FSpeakerView> Speakers;
+	for (int32 k = 0; k < Talkers; ++k)
+	{
+		const FNpcRecord& R = World.Population[Bold[k].Value];
+		FSpeakerView& S = Speakers.AddDefaulted_GetRef();
+		S.Talent = FMath::Clamp(50 + PersonalityAt(World, R, EPersonalityAxis::Sociability) / 2, 5, 100);
+		S.Side = AsmInterest(World, R, Topic) >= 0 ? 1 : -1;
+	}
+	// 3) Chacun ecoute, revise une fois, puis leve la main.
+	TArray<FVoterView> Views;
+	for (const int32 i : Voters)
+	{
+		const FNpcRecord& R = World.Population[i];
+		FVoterView& V = Views.AddDefaulted_GetRef();
+		V.Interest = AsmInterest(World, R, Topic);
+		V.Courage = PersonalityAt(World, R, EPersonalityAxis::Courage);
+		V.bAgainstLord = Topic == ETopic::Complaint;
+		V.School = Topic == ETopic::Aid ? (ValueAt(World, R, ESimValue::Faith) - 50) / 2 : 0;
+		for (int32 k = 0; k < Talkers; ++k) { const FNpcId S = World.Population[Bold[k].Value].Identity.Id; V.SpeakerOpinion.Add(S == R.Identity.Id ? 0 : GetOpinion(World, R.Identity.Id, S, World.Now)); }
+	}
+	const FVoteResult Vote = HoldVote(X, Views, Speakers);
+	A.Yes = (uint16)Vote.Yes; A.No = (uint16)Vote.No; A.bPassed = Vote.Passed() ? 1 : 0;
+	FAssemblyStats& S = World.AssemblyStats;
+	++S.Held; S.Passed += A.bPassed; S.Present += Voters.Num(); S.Changed += Vote.Changed; ++S.Topics[(int32)Topic];
+	// 4) La main se voit. Le prevot regarde pour le seigneur.
+	if (Topic == ETopic::Complaint)
+	{
+		const FNpcId Eyes = FindOffice(World, EOffice::Provost);
+		for (int32 v = 0; v < Voters.Num(); ++v)
+		{
+			if (!Vote.Hands[v]) { continue; }
+			const FNpcId Id = World.Population[Voters[v]].Identity.Id;
+			++S.AgainstLord;
+			for (const FNpcId W : { World.Domain.Head, Eyes }) { if (W.IsValid() && W != Id && AsmLive(World, W)) { WitnessFact(World, W, EFactType::VotedAgainst, Id, World.Domain.Head.Value); } }
+		}
+	}
+	const FNpcId First = Talkers > 0 ? World.Population[Bold[0].Value].Identity.Id : FNpcId();
+	S.Vote = FString::Printf(TEXT("jour %d, sujet : %s. %d foyers, %d orateurs (le premier : %u, %s). Pour %d, contre %d, %d ont change d'avis en ecoutant."), Today, TopicName(Topic), Voters.Num(), Talkers, First.Value,
+		Speakers.Num() > 0 && Speakers[0].Side > 0 ? TEXT("pour") : TEXT("contre"), Vote.Yes, Vote.No, Vote.Changed);
+	// 5) Une decision a un effet, tout de suite. Fermer la porte est aussi une decision.
+	if (Topic == ETopic::Strangers) { (Vote.Passed() ? A.WelcomeUntil : A.ClosedUntil) = Today + X.DecisionDays; return; }
+	if (!Vote.Passed()) { return; }
+	switch (Topic)
+	{
+	case ETopic::Aid:   { const int64 Pot = AsmCollect(World, X.AidPerMille); S.Aid += Pot; AsmGive(World, Pot); break; }
+	case ETopic::Watch: A.WatchMoney += AsmCollect(World, X.WatchPerMille); A.WatchUntil = Today + X.DecisionDays; break;
+	case ETopic::Complaint:
+		A.ComplaintDay = Today;
+		A.ComplaintWeight = FMath::Clamp(-8 * AsmAnger(World) + 400 * Vote.Yes / FMath::Max(1, Vote.Yes + Vote.No) + (World.Domain.ToldChoice == (uint8)EAlmsChoice::Refuse ? 150 : 0), 0, 1000);
+		A.AnswerDay = Today + 2 * FMath::Max(1, MessengerDays(World, World.Realm.States[World.Realm.Mine].Capital));
+		RealmReport(World, EMail::Complaint, A.ComplaintWeight);
+		++S.Complaints;
+		break;
+	default: break;
+	}
+}
+
+// =====================================================================
+//  Chaque nuit
+// =====================================================================
+void AssemblyVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!SocietyOn(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Assembly);
+	FSimAssembly& A = World.Assembly;
+	const FAssemblyRules& X = World.Society.Assembly;
+	const int32 Today = AsmToday(World);
+	AsmMayor(World);
+	if (A.AnswerDay != 0 && Today >= A.AnswerDay) { AsmAnswer(World); }
+	// Le guet paye : une journee de soldat par veilleur, chaque semaine. Caisse vide, plus de guet.
+	if (Today < A.WatchUntil && Today % 7 == 5)
+	{
+		const int64 Wage = (int64)World.Economy.TownWagePerDay * PriceLevel(World) / AsmOne;
+		for (int32 k = 0; k < X.WatchExtra; ++k)
+		{
+			const FNpcRecord* W = AsmLive(World, NightWatch(World, 2 + k));
+			FSimLocation* Home = W ? SimStock::Find(World, W->State.Home) : nullptr;
+			const int64 Pay = Home ? FMath::Min(A.WatchMoney, Wage) : 0;
+			A.WatchMoney -= Pay;
+			if (Home) { Home->Money += Pay; }
+			World.AssemblyStats.WatchPaid += Pay;
+		}
+		if (A.WatchMoney <= 0) { A.WatchUntil = Today; }
+	}
+	if (Today >= A.WatchUntil && A.WatchMoney > 0) { SimStock::Find(World, World.Eco.Hall)->Money += A.WatchMoney; A.WatchMoney = 0; }
+	if (Today >= A.StrikeUntil && A.Strikers.Num() > 0)
+	{
+		// La greve a tenu jusqu'au bout. Un seigneur sans grain et sans amis peut ceder ; c'est rare.
+		TSet<uint32> Homes;
+		for (const FSimParcel& P : World.Parcels) { if (P.Home.IsValid()) { Homes.Add(P.Home.Value); } }
+		const bool bMost = A.Strikers.Num() * 2 >= Homes.Num();
+		A.Strikers.Reset();
+		if (bMost && Today - A.OverthrowDay >= X.OverthrowRestDays && AsmDraw(World, 5, (uint64)Today, 0) < 300) { OverthrowLord(World, EOverthrow::Strike); }
+	}
+
+	// Une par saison, et en crise.
+	const bool bSeason = Date.Month % 3 == 1 && Date.DayOfMonth == 15;
+	const bool bCrisis = !bSeason && Today % 7 == 4 && Today - A.LastDay >= X.CrisisRestDays && Today - A.LastCrisis >= 3 * X.CrisisRestDays && AsmWorry(World) >= 450;
+	if (A.Day < Today && (bSeason || bCrisis))
+	{
+		const ETopic Topic = AsmTopic(World);
+		if (Topic != ETopic::None)
+		{
+			A.Day = Today; A.Topic = (uint8)Topic; A.bCrisis = bCrisis ? 1 : 0;
+			if (bCrisis) { A.LastCrisis = Today; }
+			ScheduleEvent(World, (FSimTime)Today * SimTime::Day + (FSimTime)(X.EndMinute - 10) * 60, ESimEventType::Assembly, FNpcId());
+		}
+	}
+
+	// Une fois par mois : la colere contre le seigneur. La plupart du temps, il n'y en a pas assez.
+	if (Date.DayOfMonth != 20 || !World.Domain.Head.IsValid() || Today - A.OverthrowDay < X.OverthrowRestDays) { return; }
+	const int32 Anger = AsmAnger(World);
+	if (Anger > X.AngerFrom) { return; }
+	if (Date.Month == 5 && A.Strikers.Num() == 0) { AsmStrike(World); }         // juste avant la moisson
+	if (A.Strikers.Num() > 0 && Anger <= X.AngerFrom - 10 && AsmRevolt(World)) { return; }
+	// Un seul homme ou une seule femme, a bout. Le projet suit les regles de la phase 9.
+	const FNpcRecord* Worst = nullptr;
+	int32 Hate = -60;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!AsmFit(World, R) || IsNoble(World, R) || PersonalityAt(World, R, EPersonalityAxis::Aggressiveness) < 40) { continue; }
+		const int32 O = GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now);
+		if (O < Hate) { Hate = O; Worst = &R; }
+	}
+	if (Worst && AsmDraw(World, 4, Worst->Identity.Id.Value, (uint64)Today, 11999) < X.PlotPerMille) { StartPlot(World, Worst->Identity.Id, World.Domain.Head, (uint8)EGrievanceCause::Threat); }
+}
+
+bool IsOnStrike(const FSimWorld& World, FLocationId Home) { return AsmToday(World) < World.Assembly.StrikeUntil && Algo::BinarySearch(World.Assembly.Strikers, Home.Value) != INDEX_NONE; }
+int32 WatchersTonight(const FSimWorld& World) { return 2 + (SocietyOn(World) && AsmToday(World) < World.Assembly.WatchUntil ? World.Society.Assembly.WatchExtra : 0); }
+
+int32 StrangersPerMille(const FSimWorld& World)
+{
+	if (!SocietyOn(World)) { return AsmOne; }
+	const int32 Today = AsmToday(World);
+	return Today < World.Assembly.ClosedUntil ? World.Society.Assembly.ClosedPerMille : Today < World.Assembly.WelcomeUntil ? World.Society.Assembly.WelcomePerMille : AsmOne;
+}
+
+bool OverthrowLord(FSimWorld& World, EOverthrow How)
+{
+	const FNpcId Old = World.Domain.Head;
+	const FNpcId Named = RoleHolder(World, WhoDecides(CountryOf(World).Regime, EMatter::LandAndTax));
+	if (!ReplaceLord(World, Named != Old ? Named : FNpcId())) { return false; }
+	FSimAssembly& A = World.Assembly;
+	A.OverthrowDay = AsmToday(World);
+	++A.Overthrows[(int32)How];
+	A.Strikers.Reset(); A.StrikeUntil = 0; A.AnswerDay = 0;
+	static const TCHAR* Ways[] = { TEXT("?"), TEXT("la plainte du village au souverain"), TEXT("la greve"), TEXT("la revolte"), TEXT("un assassinat") };
+	World.AssemblyStats.Fall = FString::Printf(TEXT("jour %d : le seigneur %u tombe par %s. Lui succede %u."), A.OverthrowDay, Old.Value, Ways[FMath::Min((int32)How, 4)], World.Domain.Head.Value);
+	return true;
+}
+
+const TCHAR* TopicName(ETopic Topic)
+{
+	static const TCHAR* Names[(int32)ETopic::Count] = { TEXT("aucun"), TEXT("aider les plus pauvres"), TEXT("payer un guet"), TEXT("se plaindre du seigneur"), TEXT("accueillir des etrangers") };
+	return Names[(int32)Topic < (int32)ETopic::Count ? (int32)Topic : 0];
+}
+
+void SerializeAssembly(FArchive& Ar, FSimAssembly& A)
+{
+	Ar << A.Mayor << A.MayorDay << A.Day << A.LastDay << A.LastCrisis << A.Topic << A.LastTopic << A.bPassed << A.bCrisis << A.Yes << A.No;
+	Ar << A.WatchUntil << A.WelcomeUntil << A.ClosedUntil << A.WatchMoney << A.ComplaintDay << A.AnswerDay << A.ComplaintWeight << A.StrikeUntil << A.Strikers << A.OverthrowDay;
+	for (int32 k = 0; k < (int32)EOverthrow::Count; ++k) { Ar << A.Overthrows[k]; }
+}
+
+bool ValidateAssembly(const FSimWorld& World, FString& OutError)
+{
+	const FSimAssembly& A = World.Assembly;
+	if (A.Topic >= (uint8)ETopic::Count || A.LastTopic >= (uint8)ETopic::Count) { OutError = TEXT("Assemblee : sujet inconnu"); return false; }
+	if (A.WatchMoney < 0) { OutError = TEXT("Assemblee : caisse du guet negative"); return false; }
+	for (int32 i = 1; i < A.Strikers.Num(); ++i) { if (A.Strikers[i - 1] >= A.Strikers[i]) { OutError = TEXT("Assemblee : grevistes non tries"); return false; } }
+	return true;
+}
+
+FString DescribeAssembly(const FSimWorld& World)
+{
+	const FSimAssembly& A = World.Assembly;
+	const FAssemblyStats& S = World.AssemblyStats;
+	FString Text = FString::Printf(TEXT("Maire %u. %d assemblees (%d oui), %d foyers presents en moyenne, %d avis changes. Sujets :"), A.Mayor.Value, S.Held, S.Passed, S.Held > 0 ? S.Present / S.Held : 0, S.Changed);
+	for (int32 k = 1; k < (int32)ETopic::Count; ++k) { Text += FString::Printf(TEXT(" %s %d ;"), TopicName((ETopic)k), S.Topics[k]); }
+	Text += FString::Printf(TEXT(" aide %lld, guet paye %lld. Contre le seigneur : colere %d, %d plaintes, %d greves, %d revoltes ; tombes : plainte %d, greve %d, revolte %d, assassinat %d.\n  Dernier vote : %s\n  %s"), (long long)S.Aid, (long long)S.WatchPaid,
+		AsmAnger(World), S.Complaints, S.Strikes, S.Revolts, A.Overthrows[1], A.Overthrows[2], A.Overthrows[3], A.Overthrows[4], *S.Vote, *S.Fall);
+	return Text;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp` (modifié)

On se rapproche aussi à l'assemblée ; une rencontre peut donner l'idée d'un groupe.

```diff
--- avant
+++ apres
@@ -39,5 +39,5 @@
 	bool BondShareable(ENpcActivity Type)
 	{
-		return Type == ENpcActivity::Relax || Type == ENpcActivity::Visit || Type == ENpcActivity::Work || Type == ENpcActivity::Ceremony;
+		return Type == ENpcActivity::Relax || Type == ENpcActivity::Visit || Type == ENpcActivity::Work || Type == ENpcActivity::Ceremony || Type == ENpcActivity::Assembly;
 	}
 
@@ -54,5 +54,5 @@
 		if (TypeA == ENpcActivity::Visit || TypeB == ENpcActivity::Visit) { return B.GainVisit; }
 		if (TypeA == ENpcActivity::Relax || TypeB == ENpcActivity::Relax) { return B.GainRelax; }
-		if (TypeA == ENpcActivity::Ceremony || TypeB == ENpcActivity::Ceremony) { return B.GainRelax; }
+		if (TypeA == ENpcActivity::Ceremony || TypeB == ENpcActivity::Ceremony || TypeA == ENpcActivity::Assembly || TypeB == ENpcActivity::Assembly) { return B.GainRelax; }
 		return BondIsField(World, Location) ? B.GainField : B.GainWork;
 	}
@@ -743,4 +743,5 @@
 	TalkOnEncounter(World, Event.Primary, Event.Secondary, Where);
 	ConflictOnEncounter(World, Event.Primary, Event.Secondary, Where);
+	SocietyMeeting(World, Event.Primary, Event.Secondary);        // phase 11C : fonder, inviter
 	++World.EncountersMet;
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBondage.cpp` (nouveau fichier)

Y tomber, y vivre, en sortir : rançon, liberté, testament, fuite.

```diff
--- avant
+++ apres
@@ -0,0 +1,413 @@
+#include "Sim/SimBondage.h"
+#include "Sim/SimSociety.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimCrisis.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimDebt.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimRealm.h"
+#include "Random/SimSeed.h"
+
+// Phase 11C : la servitude. Noms prefixes "Bdg".
+// Aucun enfant n'a de ligne. Il vit avec le parent qui l'eleve, et part avec lui.
+namespace
+{
+	constexpr int32 BdgOne = 1000;
+	int32 BdgToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 BdgDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Society), 300 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+	int32 BdgLower(const FSimWorld& World, FNpcId Person) { return Algo::LowerBoundBy(World.Bonds, Person.Value, [](const FSimBond& B) { return B.Person.Value; }); }
+	int64 BdgWage(const FSimWorld& World) { return FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * PriceLevel(World) / BdgOne); }
+	const FNpcRecord* BdgLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = World.FindNpc(Id); return R && IsSimulatedNpc(*R) ? R : nullptr; }
+
+	int32 BdgChildren(const FSimWorld& World, const FNpcRecord& R)
+	{
+		int32 N = 0;
+		for (const FNpcRecord& C : World.Population) { N += IsSimulatedNpc(C) && C.State.Home == R.State.Home && C.GetAgeYears(World.Now) < World.Society.Bond.AdultYears ? 1 : 0; }
+		return N;
+	}
+
+	// ---------- Partir ----------
+	bool BdgFlee(FSimWorld& World, const FSimBond B, bool bPlayer = false)
+	{
+		const FBondageRules& X = World.Society.Bond;
+		const FNpcRecord* R = BdgLive(World, B.Person);
+		if (!R || IsBedridden(World, B.Person) || FindHeld(World, B.Person)) { return false; }
+		const FNpcId Helper = SecretHelper(World, B.Person);
+		FFleeView V;
+		V.Courage = PersonalityAt(World, *R, EPersonalityAxis::Courage);
+		V.Harshness = FMath::Clamp(-GetOpinion(World, B.Person, B.Holder, World.Now), -100, 100);
+		V.Family = BdgChildren(World, *R);
+		V.Hope = FMath::Clamp(50 + PersonalityAt(World, *R, EPersonalityAxis::Curiosity) / 4, 0, 100);
+		V.bHelped = bPlayer || Helper.IsValid();
+		V.Years = (BdgToday(World) - B.SinceDay) / 365;
+		const int32 Need = B.Kind == (uint8)EBondKind::Serf ? X.FleeFrom + 120 : X.FleeFrom;   // il a une maison a perdre
+		if (FleeNote(V) + BdgDraw(World, 1, B.Person.Value, (uint64)BdgToday(World), 200) < Need) { return false; }
+		++World.BondStats.Tried;
+		World.BondStats.Helped += V.bHelped ? 1 : 0;
+		const int32 Risk = X.CaughtPerMille - (V.bHelped ? X.HelpedLess : 0) + 40 * V.Family;
+		const int32 At = BdgLower(World, B.Person);
+		if (BdgDraw(World, 2, B.Person.Value, (uint64)BdgToday(World)) >= Risk)
+		{
+			World.Bonds[At].State = (uint8)EBondState::Fleeing;     // il marche la nuit ; la frontiere est a quelques jours
+			World.Bonds[At].Ransom = BdgToday(World) + X.FleeDays;  // le prix n'a plus de sens : on y garde le jour d'arrivee
+			return true;
+		}
+		// Repris. Il en veut davantage a celui qui le tient, et tout le monde a vu qu'il avait essaye.
+		++World.BondStats.Caught;
+		MergeOpinion(World, B.Person, B.Holder, EOpinionReason::BadBoss, -20, 60, 5 * 365 * SimTime::Day);
+		World.Bonds[At].SinceDay = BdgToday(World);
+		World.BondStats.Taken = FString::Printf(TEXT("jour %d : %u (%d ans) tente de fuir%s. On le reprend avant la frontiere."), BdgToday(World), B.Person.Value, R->GetAgeYears(World.Now), V.bHelped ? TEXT(", avec de l'aide") : TEXT(", sans aide"));
+		return false;
+	}
+
+	void BdgArrive(FSimWorld& World, FNpcId Person)
+	{
+		const FNpcRecord* R = BdgLive(World, Person);
+		const int32 At = BdgLower(World, Person);
+		if (!R) { FreePerson(World, Person, EBondEnd::Death); return; }
+		const int32 Children = BdgChildren(World, *R), Age = R->GetAgeYears(World.Now);
+		const FLocationId Home = R->State.Home;
+		TArray<FNpcId> Kin;                                         // un conjoint lie lui aussi passe la frontiere avec lui
+		for (const FSimBond& B : World.Bonds) { const FNpcRecord* K = B.Person != Person ? BdgLive(World, B.Person) : nullptr; if (K && K->State.Home == Home) { Kin.Add(B.Person); } }
+		if (!FamilyLeaves(World, Home)) { World.Bonds[At].Ransom = BdgToday(World) + 2; return; }   // l'un des siens est sur la route : il l'attend, cache
+		World.BondStats.Escape = FString::Printf(TEXT("jour %d : %u (%d ans) passe la frontiere%s. Libre."), BdgToday(World), Person.Value, Age, Children > 0 ? *FString::Printf(TEXT(" avec sa maison, dont %d enfants"), Children) : TEXT(""));
+		FreePerson(World, Person, EBondEnd::Fled);
+		for (const FNpcId K : Kin) { FreePerson(World, K, EBondEnd::Fled); }
+	}
+
+	/** Celui qui tient quelqu'un doit au moins le nourrir. Ce n'est pas un salaire : le tiers, et seulement si la maison est vide. */
+	void BdgUpkeep(FSimWorld& World)
+	{
+		for (const FSimBond& B : World.Bonds)
+		{
+			const FNpcRecord* R = B.Kind == (uint8)EBondKind::Slave && B.State == (uint8)EBondState::Held ? BdgLive(World, B.Person) : nullptr;
+			if (!R) { continue; }
+			FSimLocation* Home = SimStock::Find(World, R->State.Home);
+			FSimLocation* From = SimStock::Find(World, PaidTo(World, *R));
+			if (!Home || !From || From == Home || Home->Money > 14 * BdgWage(World)) { continue; }
+			const int64 Food = FMath::Clamp<int64>(7 * BdgWage(World) / 3, 0, FMath::Max<int64>(0, From->Money));
+			PayMoney(*From, *Home, Food);
+			World.BondStats.Upkeep += Food;
+		}
+	}
+
+	/** A seize ans, l'enfant d'une personne liee decide pour lui-meme. Rien ne l'a jamais lie : partir libre ne demande aucun rachat. */
+	void BdgComeOfAge(FSimWorld& World)
+	{
+		struct FBdgChild { FNpcId Id, Holder; uint8 Kind; };
+		TArray<FBdgChild> Turn;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) != World.Society.Bond.AdultYears || R.GetAgeYears(World.Now - 31 * SimTime::Day) >= World.Society.Bond.AdultYears) { continue; }
+			const FSimBond* Parent = FindBond(World, R.Identity.Mother);
+			Parent = Parent ? Parent : FindBond(World, R.Identity.Father);
+			const FNpcRecord* P = Parent ? BdgLive(World, Parent->Person) : nullptr;
+			if (!P || P->State.Home != R.State.Home) { continue; }
+			// Rester pres des siens, au prix de leur statut, ou partir libre.
+			const int32 Stay = 40 + ValueAt(World, R, ESimValue::Family) + PersonalityAt(World, R, EPersonalityAxis::Loyalty) / 2;
+			const int32 Go = 60 + PersonalityAt(World, R, EPersonalityAxis::Courage) + PersonalityAt(World, R, EPersonalityAxis::Ambition) / 2 - GetOpinion(World, R.Identity.Id, Parent->Holder, World.Now) / 2;
+			if (Stay > Go) { Turn.Add({ R.Identity.Id, Parent->Holder, Parent->Kind }); }
+		}
+		for (const FBdgChild& C : Turn) { BindPerson(World, C.Id, C.Holder, (EBondKind)C.Kind, EBondCause::ComingOfAge); }
+	}
+
+	// ---------- Une fois par mois ----------
+	void BdgMonth(FSimWorld& World)
+	{
+		const FBondageRules& X = World.Society.Bond;
+		const TArray<FSimBond> All = World.Bonds;                   // des copies : la liste bouge pendant la boucle
+		for (const FSimBond& B : All)
+		{
+			const FNpcRecord* R = BdgLive(World, B.Person);
+			if (!R || B.State != (uint8)EBondState::Held) { continue; }
+			FSimBond& Mine = World.Bonds[BdgLower(World, B.Person)];
+			// Un pecule cache : quelques deniers gagnes le soir. Ils viennent de sa propre maison.
+			if (FSimLocation* Home = SimStock::Find(World, R->State.Home))
+			{
+				const int32 Save = (int32)FMath::Clamp<int64>(Home->Money / 20, 0, FMath::Min<int64>(2 * BdgWage(World), MAX_uint16 - Mine.Hidden));
+				Home->Money -= Save;
+				Mine.Hidden = (uint16)(Mine.Hidden + Save);
+				// Se racheter.
+				const FNpcRecord* H = BdgLive(World, B.Holder);
+				FSimLocation* To = H ? SimStock::Find(World, H->State.Home) : SimStock::Find(World, World.Eco.Hall);
+				if (To && To != Home && Home->Money + Mine.Hidden >= (int64)B.Ransom + 10 * BdgWage(World))
+				{
+					Home->Money += Mine.Hidden;
+					Mine.Hidden = 0;
+					PayMoney(*Home, *To, B.Ransom);
+					FreePerson(World, B.Person, EBondEnd::Ransom);
+					continue;
+				}
+			}
+			// Celui qui le tient peut le liberer : par foi, par honneur, par affection.
+			if (const FNpcRecord* H = BdgLive(World, B.Holder))
+			{
+				const int32 Heart = (ValueAt(World, *H, ESimValue::Honour) + ValueAt(World, *H, ESimValue::Faith)) / 2 - ValueAt(World, *H, ESimValue::Money) / 2 + GetOpinion(World, B.Holder, B.Person, World.Now);
+				if (Heart > 0 && BdgDraw(World, 3, B.Person.Value, (uint64)BdgToday(World)) < X.FreePerMille * Heart / 50) { FreePerson(World, B.Person, EBondEnd::Freed); continue; }
+			}
+			BdgFlee(World, B);
+		}
+		// La dette, en dernier recours : plus rien a saisir, et plus d'un an de journees dues.
+		TArray<TPair<FNpcId, FNpcId>> Fall;
+		for (const FSimDebt& D : World.Debts)
+		{
+			const FNpcRecord* R = BdgLive(World, D.Debtor);
+			const FSimLocation* Home = R && D.Creditor.IsValid() ? FindLocation(World, R->State.Home) : nullptr;
+			if (Home && Home->Money <= 0 && DebtOfHome(World, Home->Id, false) >= (int64)X.DebtDays * BdgWage(World)) { Fall.Add({ D.Debtor, D.Creditor }); }
+		}
+		for (const TPair<FNpcId, FNpcId>& F : Fall) { BindPerson(World, F.Key, F.Value, EBondKind::Slave, EBondCause::Debt); }
+	}
+}
+
+// =====================================================================
+//  Les regles pures
+// =====================================================================
+bool MayBind(const FBondageRules& X, const FBindView& V) { return X.bEnabled && V.bBarbarous && !V.bSelf && !V.bAlreadyBound && !V.bPersonIsPlayer && V.PersonAge >= X.AdultYears; }
+
+int32 FleeNote(const FFleeView& V)
+{
+	// L'espoir et la colere poussent ; la peur et ceux qu'il faut emmener retiennent.
+	return 250 + 2 * V.Courage + 2 * V.Harshness + 2 * V.Hope + (V.bHelped ? 200 : 0) - 40 * V.Family + FMath::Min(60, 6 * V.Years);
+}
+
+// =====================================================================
+//  API
+// =====================================================================
+bool BondageAllowed(const FSimWorld& World) { return World.Society.Bond.bEnabled && SocietyOn(World) && IsBarbarous(CountryOf(World)); }
+
+const FSimBond* FindBond(const FSimWorld& World, FNpcId Person)
+{
+	const int32 At = BdgLower(World, Person);
+	return World.Bonds.IsValidIndex(At) && World.Bonds[At].Person == Person ? &World.Bonds[At] : nullptr;
+}
+bool IsThrall(const FSimWorld& World, FNpcId Person) { return FindBond(World, Person) != nullptr; }
+
+bool BindPerson(FSimWorld& World, FNpcId Person, FNpcId Holder, EBondKind Kind, EBondCause Cause)
+{
+	const FNpcRecord* R = World.FindNpc(Person);
+	const FNpcRecord* H = World.FindNpc(Holder);
+	if (!R || !H || !IsSimulatedNpc(*R) || !H->State.bAlive || IsNoble(World, *R)) { return false; }
+	FBindView V;
+	V.PersonAge = R->GetAgeYears(World.Now);
+	V.bBarbarous = BondageAllowed(World);
+	V.bSelf = Person == Holder || R->State.Home == H->State.Home;
+	V.bAlreadyBound = FindBond(World, Person) != nullptr;
+	V.bPersonIsPlayer = R->Identity.Kind != ENpcKind::Npc;
+	if (H->Identity.Kind != ENpcKind::Npc && !World.Society.Bond.bPlayerCanHoldBond) { return false; }
+	if (!MayBind(World.Society.Bond, V)) { ++World.BondStats.Refused; return false; }
+	FSimBond B;
+	B.Person = Person; B.Holder = Holder; B.Kind = (uint8)Kind; B.SinceDay = BdgToday(World);
+	B.Ransom = (int32)FMath::Min<int64>(MAX_int32 / 2, World.Society.Bond.RansomDays * BdgWage(World));
+	World.Bonds.Insert(B, BdgLower(World, Person));
+	if (Kind == EBondKind::Slave && LabourerJob(World) != INDEX_NONE) { World.FindNpc(Person)->State.Job = World.Jobs[LabourerJob(World)].Id; }   // le travail qu'on lui impose
+	++World.BondStats.Fell[(int32)Cause];
+	MergeOpinion(World, Person, Holder, EOpinionReason::BadBoss, Kind == EBondKind::Slave ? -50 : -15, 60, 20 * 365 * SimTime::Day);
+	return true;
+}
+
+bool FreePerson(FSimWorld& World, FNpcId Person, EBondEnd How)
+{
+	const int32 At = BdgLower(World, Person);
+	if (!World.Bonds.IsValidIndex(At) || World.Bonds[At].Person != Person) { return false; }
+	const int32 Hidden = World.Bonds[At].Hidden;
+	World.Bonds.RemoveAt(At);
+	++World.BondStats.Out[(int32)How];
+	const FNpcRecord* R = World.FindNpc(Person);
+	if (R && !R->State.bPresent) { World.MoneyAway += Hidden; }      // il l'emporte
+	else if (FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr) { Home->Money += Hidden; }
+	else { SimStock::Find(World, World.Eco.Hall)->Money += Hidden; }
+	return true;
+}
+
+int32 ThrallWorkPerMille(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimBond* B = FindBond(World, R.Identity.Id);
+	if (!B || B->Kind != (uint8)EBondKind::Slave) { return BdgOne; }
+	// Il ralentit, selon sa rancune et son courage. C'est son choix ; aucune regle ne le force.
+	return FMath::Clamp(850 + 3 * GetOpinion(World, R.Identity.Id, B->Holder, World.Now) - PersonalityAt(World, R, EPersonalityAxis::Courage), 350, BdgOne);
+}
+
+void BondageOnDeath(FSimWorld& World, FNpcId Dead)
+{
+	FreePerson(World, Dead, EBondEnd::Death);
+	TArray<FNpcId> Heirs;
+	TArray<int32> Weights;
+	TArray<FNpcId> Held;
+	for (const FSimBond& B : World.Bonds) { if (B.Holder == Dead) { Held.Add(B.Person); } }
+	if (Held.Num() == 0) { return; }
+	const FNpcRecord* D = World.FindNpc(Dead);
+	HeirsOf(World, Dead, Heirs, Weights);
+	const FNpcRecord* Next = nullptr;
+	for (const FNpcId H : Heirs) { const FNpcRecord* R = BdgLive(World, H); if (R && R->GetAgeYears(World.Now) >= World.Society.Bond.AdultYears) { Next = R; break; } }
+	const bool bWill = D && ValueAt(World, *D, ESimValue::Honour) + ValueAt(World, *D, ESimValue::Faith) >= 120;
+	for (const FNpcId P : Held)
+	{
+		if (bWill || !Next || Next->Identity.Id == P) { FreePerson(World, P, EBondEnd::Will); }
+		else { World.Bonds[BdgLower(World, P)].Holder = Next->Identity.Id; }
+	}
+}
+
+void BondageVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (World.Bonds.Num() > 0 && !BondageAllowed(World))             // la loi a change : tous libres, le jour meme
+	{
+		while (World.Bonds.Num() > 0) { FreePerson(World, World.Bonds.Last().Person, EBondEnd::LawChanged); }
+	}
+	if (!BondageAllowed(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Bondage);
+	TArray<FNpcId> There;
+	for (const FSimBond& B : World.Bonds) { if (B.State == (uint8)EBondState::Fleeing && BdgToday(World) >= B.Ransom) { There.Add(B.Person); } }
+	for (const FNpcId P : There) { BdgArrive(World, P); }
+	if (BdgToday(World) % 7 == 2) { BdgUpkeep(World); }
+	if (Date.DayOfMonth == 3) { BdgMonth(World); BdgComeOfAge(World); }
+}
+
+FLocationId PaidTo(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimBond* B = World.Bonds.Num() > 0 ? FindBond(World, R.Identity.Id) : nullptr;
+	const FNpcRecord* H = B && B->Kind == (uint8)EBondKind::Slave && B->State == (uint8)EBondState::Held ? World.FindNpc(B->Holder) : nullptr;
+	return H && H->State.bAlive && H->State.Home.IsValid() ? H->State.Home : R.State.Home;
+}
+
+void BondOnMarriage(FSimWorld& World, FNpcId Person)
+{
+	const FSimBond* B = World.Bonds.Num() > 0 ? FindBond(World, Person) : nullptr;
+	const FNpcRecord* R = B ? BdgLive(World, Person) : nullptr;
+	const FNpcRecord* H = B ? BdgLive(World, B->Holder) : nullptr;
+	FSimLocation* From = R ? SimStock::Find(World, R->State.Home) : nullptr;
+	FSimLocation* To = H ? SimStock::Find(World, H->State.Home) : nullptr;
+	if (!From || !To || From == To) { return; }
+	const int64 Price = (GetOpinion(World, B->Holder, Person, World.Now) < -30 ? 10 : 5) * BdgWage(World);
+	PayMoney(*From, *To, FMath::Clamp<int64>(Price, 0, FMath::Max<int64>(0, From->Money)));
+}
+
+bool CaptureTraveller(FSimWorld& World, FNpcId Traveller, FLocationId Camp)
+{
+	if (!BondageAllowed(World) || BdgDraw(World, 4, Traveller.Value, (uint64)BdgToday(World)) >= World.Society.Bond.CapturePerMille) { return false; }
+	const FNpcRecord* T = BdgLive(World, Traveller);
+	if (!T) { return false; }
+	// Qui paie ces gens-la ? Une maison riche, sans scrupule.
+	const FNpcRecord* Buyer = nullptr;
+	int64 Most = 60 * BdgWage(World);
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 25 || R.State.Home == T->State.Home || FindOutlaw(World, R.Identity.Id) || FindBond(World, R.Identity.Id)) { continue; }
+		if (ValueAt(World, R, ESimValue::Honour) + ValueAt(World, R, ESimValue::Faith) > ValueAt(World, R, ESimValue::Money) + 40 || HouseholdHead(World, R.State.Home) != R.Identity.Id) { continue; }
+		const FSimLocation* Home = FindLocation(World, R.State.Home);
+		if (Home && Home->Money > Most) { Most = Home->Money; Buyer = &R; }
+	}
+	if (!Buyer) { return false; }
+	const FNpcId BuyerId = Buyer->Identity.Id;
+	const FLocationId From = Buyer->State.Home;
+	if (!BindPerson(World, Traveller, BuyerId, EBondKind::Slave, EBondCause::Capture)) { return false; }
+	FSimLocation* Purse = SimStock::Find(World, From);
+	FSimLocation* Den = SimStock::Find(World, Camp);
+	if (Purse && Den) { PayMoney(*Purse, *Den, FMath::Min<int64>(Purse->Money, 30 * BdgWage(World))); }   // ce que touche la bande. Un crime, meme ici, aux yeux des siens
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (IsSimulatedNpc(R) && R.State.Home == World.FindNpc(Traveller)->State.Home && R.Identity.Id != Traveller && R.GetAgeYears(World.Now) >= 16) { AddGrievance(World, R.Identity.Id, BuyerId, EGrievanceCause::Threat, 700); }
+	}
+	return true;
+}
+
+// =====================================================================
+//  Le joueur
+// =====================================================================
+EBondDeal PlayerRansoms(FSimWorld& World, FNpcId Player, FNpcId Person, bool bFree)
+{
+	FNpcRecord* Me = World.FindNpc(Player);
+	const FNpcRecord* R = BdgLive(World, Person);
+	if (!Me || Me->Identity.Kind == ENpcKind::Npc || !Me->State.bAlive || !R || !SocietyOn(World)) { return EBondDeal::Unknown; }
+	const FBondageRules& X = World.Society.Bond;
+	if (R->GetAgeYears(World.Now) < X.AdultYears) { return EBondDeal::Refused; }
+	const FSimBond* B = FindBond(World, Person);
+	if (!B)
+	{
+		if (bFree) { return EBondDeal::Unknown; }                  // deja libre
+		// Vouloir tenir une personne libre : un crime partout. Il ne la tient pas ; elle porte plainte.
+		MergeOpinion(World, Person, Player, EOpinionReason::BadBoss, X.HolderOpinion, 100, 5 * SimTime::Year);
+		OpenCase(World, EFactType::Threatened, Person, Person, R->State.Home, FIntPoint::ZeroValue, BdgToday(World), 0, true);
+		return EBondDeal::Crime;
+	}
+	if (B->Holder == Player)
+	{
+		if (!bFree) { return EBondDeal::Unknown; }
+		FreePerson(World, Person, EBondEnd::Freed);
+		return EBondDeal::Done;
+	}
+	if (B->State != (uint8)EBondState::Held || (!bFree && !X.bPlayerCanHoldBond)) { return EBondDeal::Refused; }
+	const int32 Price = B->Ransom;
+	if (Me->State.Money < Price) { return EBondDeal::NoMoney; }
+	const FNpcRecord* H = BdgLive(World, B->Holder);
+	FSimLocation* To = SimStock::Find(World, H ? H->State.Home : World.Eco.Hall);
+	if (!To) { return EBondDeal::Unknown; }
+	Me->State.Money -= Price;
+	To->Money += Price;
+	if (bFree)
+	{
+		FreePerson(World, Person, EBondEnd::Ransom);
+		MergeOpinion(World, Person, Player, EOpinionReason::Helped, 40, 60, 10 * SimTime::Year);   // la sienne seulement : aucune recompense du village
+		return EBondDeal::Done;
+	}
+	World.Bonds[BdgLower(World, Person)].Holder = Player;
+	MergeOpinion(World, Person, Player, EOpinionReason::BadBoss, X.HolderOpinion, 100, 20 * SimTime::Year);
+	for (const FNpcRecord& O : World.Population)                   // les gens l'apprennent, et presque tous le meprisent
+	{
+		if (!IsSimulatedNpc(O) || O.Identity.Id == Person || O.GetAgeYears(World.Now) < 12) { continue; }
+		if (ValueAt(World, O, ESimValue::Money) - ValueAt(World, O, ESimValue::Honour) > 60) { continue; }
+		MergeOpinion(World, O.Identity.Id, Player, EOpinionReason::BadBoss, X.HolderOpinion, 100, 5 * SimTime::Year);
+	}
+	return EBondDeal::Done;
+}
+
+EBondDeal PlayerHelpsFlee(FSimWorld& World, FNpcId Player, FNpcId Person)
+{
+	const FNpcRecord* Me = World.FindNpc(Player);
+	const FSimBond* B = FindBond(World, Person);
+	if (!Me || Me->Identity.Kind == ENpcKind::Npc || !B || B->State != (uint8)EBondState::Held) { return EBondDeal::Unknown; }
+	const FNpcId Holder = B->Holder;
+	const int32 Caught = World.BondStats.Caught;
+	const bool bAway = BdgFlee(World, *B, true);
+	if (bAway) { MergeOpinion(World, Person, Player, EOpinionReason::Helped, 30, 60, 10 * SimTime::Year); return EBondDeal::Done; }
+	if (World.BondStats.Caught > Caught && Holder.IsValid()) { MergeOpinion(World, Holder, Player, EOpinionReason::BadBoss, -40, 100, 5 * SimTime::Year); }   // on les a vus ensemble
+	return EBondDeal::Refused;
+}
+
+int64 HiddenMoney(const FSimWorld& World)
+{
+	int64 Sum = 0;
+	for (const FSimBond& B : World.Bonds) { Sum += B.Hidden; }
+	return Sum;
+}
+
+bool ValidateBonds(const FSimWorld& World, FString& OutError)
+{
+	for (int32 i = 0; i < World.Bonds.Num(); ++i)
+	{
+		const FSimBond& B = World.Bonds[i];
+		const FNpcRecord* R = World.FindNpc(B.Person);
+		if (i > 0 && World.Bonds[i - 1].Person.Value >= B.Person.Value) { OutError = TEXT("Servitude : liens non tries"); return false; }
+		if (!R || R->GetAgeYears(World.Now) < 16) { OutError = FString::Printf(TEXT("Servitude : %u a moins de 16 ans"), B.Person.Value); return false; }
+		if (!IsBarbarous(CountryOf(World))) { OutError = TEXT("Servitude : un lien dans un pays qui l'interdit"); return false; }
+	}
+	return true;
+}
+
+FString DescribeBondage(const FSimWorld& World)
+{
+	const FBondStats& S = World.BondStats;
+	int32 Serfs = 0;
+	for (const FSimBond& B : World.Bonds) { Serfs += B.Kind == (uint8)EBondKind::Serf ? 1 : 0; }
+	return FString::Printf(TEXT("Servitude : %s. %d serfs, %d esclaves. Tombes : peine %d, dette %d, capture %d, a 16 ans %d. Sortis : fuite %d, rachat %d, liberes %d, testament %d, loi %d, mort %d. Fuites tentees %d (aidees %d), reprises %d.\n  %s\n  %s"),
+		BondageAllowed(World) ? TEXT("permise par ce pays") : TEXT("interdite ici"), Serfs, World.Bonds.Num() - Serfs, S.Fell[0], S.Fell[1], S.Fell[2], S.Fell[3], S.Out[0], S.Out[1], S.Out[2], S.Out[3], S.Out[4], S.Out[5], S.Tried, S.Helped, S.Caught, *S.Escape, *S.Taken);
+}
+
+FArchive& operator<<(FArchive& Ar, FSimBond& B) { return Ar << B.Person << B.Holder << B.SinceDay << B.Ransom << B.Kind << B.State << B.Hidden; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCouple.cpp` (modifié)

Un serf paie l'accord de son mariage.

```diff
--- avant
+++ apres
@@ -192,4 +192,5 @@
 
 		FSimRandom Rng = CplRng(World, 2, SimSeed::Combine(C.A.Value, C.B.Value), (uint64)World.Now);
+		for (const FNpcId P : Pair) { BondOnMarriage(World, P); }      // phase 11C : l'accord d'un serf se paie
 		MarryCouple(World, C.A, C.B, Rng);
 		for (int32 i = 0; i < 2; ++i)
@@ -510,5 +511,5 @@
 				continue;
 			}
-			// Celui qui RESTE peut aller voir l'autorite (EAuthority::Mayor) : une option, pas un automatisme.
+			// Celui qui RESTE peut aller voir l'autorite (WhoDecides, EMatter::Mayor) : une option, pas un automatisme.
 			if (S.Stage == (uint8)EStrainStage::Left)
 			{
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCrisis.cpp` (modifié)

Le vote sur les étrangers change le nombre d'arrivées ; une personne tenue ne part pas à sa guise.

```diff
--- avant
+++ apres
@@ -295,5 +295,5 @@
 		}
 		for (const FLocationId Id : Leaving) { FamilyLeaves(World, Id); }
-		if (Leaving.Num() > 0 || !Empty.IsValid() || Homes == 0 || Sum / Homes > Rules.ComeWorryMax || CriDraw(World, 3, 0, (uint64)Today) >= Rules.ComePerMille) { return; }
+		if (Leaving.Num() > 0 || !Empty.IsValid() || Homes == 0 || Sum / Homes > Rules.ComeWorryMax || CriDraw(World, 3, 0, (uint64)Today) >= Rules.ComePerMille * StrangersPerMille(World) / CriOne) { return; }
 		int32 People = 0;
 		if (FamilyArrives(World, Empty, People)) { ++World.CrisisStats.FamiliesCame; World.CrisisStats.PeopleCame += People; }
@@ -359,7 +359,9 @@
 {
 	TArray<FNpcId> Who;
+	bool bBound = false, bFleeing = false;                         // phase 11C : lie, il ne part pas a sa guise ; il peut fuir
 	for (const FNpcRecord& R : World.Population)
 	{
 		if (!IsSimulatedNpc(R) || R.State.Home != HomeId) { continue; }
+		if (const FSimBond* B = World.Bonds.Num() > 0 ? FindBond(World, R.Identity.Id) : nullptr) { bBound |= B->State == (uint8)EBondState::Held; bFleeing |= B->State == (uint8)EBondState::Fleeing; }
 		for (const FSimOffice& O : World.Offices) { if (O.Npc == R.Identity.Id) { return false; } }   // le prevot ne deserte pas
 		for (const FSimSentence& S : World.Sentences) { if (S.Npc == R.Identity.Id) { return false; } }
@@ -368,5 +370,5 @@
 	}
 	FSimLocation* Home = SimStock::Find(World, HomeId);
-	if (!Home || Who.Num() == 0) { return false; }
+	if (!Home || Who.Num() == 0 || (bBound && !bFleeing)) { return false; }
 	World.MoneyAway += Home->Money;                                 // leur bourse part avec eux ; le reste de la maison attend un heritier, ou la halle
 	Home->Money = 0;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCult.cpp` (modifié)

Les foules de la veille sont effacées partout chaque nuit, plus seulement au lieu sacré.

```diff
--- avant
+++ apres
@@ -463,5 +463,5 @@
 		}
 	}
-	TidyOccupants(World, World.Cult.Place);                        // la foule d'hier est repartie
+	for (const FSimLocation& L : World.Locations) { TidyOccupants(World, L.Id); }   // la foule d'hier est repartie : ceremonie, assemblee, fete
 	if (P && Date.DayOfMonth != 1 && IsRestDay(World, Today)) { CltAid(World, *P, true); }
 	if (Date.DayOfMonth != 1 || !P) { return; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

Les besoins pendant une assemblée ; le contrôle du monde visite la société.

```diff
--- avant
+++ apres
@@ -36,4 +36,5 @@
 		case ENpcActivity::Serve: return Rules.RatesWork;
 		case ENpcActivity::Ceremony: return Rules.RatesRelax;  // phase 11A
+		case ENpcActivity::Assembly: return Rules.RatesRelax;  // phase 11C
 		case ENpcActivity::School: return Rules.RatesRelax;    // phase 10C : assis, au chaud
 		case ENpcActivity::Trade: return Rules.RatesRelax;     // phase 10B : debout, mais l'on parle
@@ -979,5 +980,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateFaith(World, OutError) || !ValidateRealm(World, OutError)) { return false; }
+	if (!ValidateFaith(World, OutError) || !ValidateRealm(World, OutError) || !ValidateSociety(World, OutError)) { return false; }
 	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidateTowns(World, OutError) || !ValidateJourneys(World, OutError) || !ValidateAdventure(World, OutError) || !ValidatePlayers(World, OutError) || !ValidatePlayerTrade(World, OutError)) { return false; }
 
@@ -1161,4 +1162,5 @@
 	case ENpcActivity::Serve:    return TEXT("Servir");
 	case ENpcActivity::Ceremony: return TEXT("Ceremonie");
+	case ENpcActivity::Assembly: return TEXT("Assemblee");
 	default:                  return TEXT("?");
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp` (modifié)

Les caisses des groupes comptent dans l'argent du monde ; la paie de quelqu'un que l'on tient va ailleurs.

```diff
--- avant
+++ apres
@@ -186,5 +186,5 @@
 int64 TotalMoney(const FSimWorld& World)
 {
-	int64 Total = World.MoneyAway + World.Guild.Money + TownMoney(World) + HoardedMoney(World);       // phase 9C : ceux qui sont partis ont emporte leur part ; 10C : l'argent enterre
+	int64 Total = World.MoneyAway + TownMoney(World) + HoardedMoney(World) + SocietyMoney(World);       // phase 9C : ceux qui sont partis ont emporte leur part ; 10C : l'argent enterre
 	for (const FNpcRecord& R : World.Population) { Total += R.State.Money; }
 	for (const FSimLocation& L : World.Locations) { Total += L.Money; }
@@ -1263,5 +1263,5 @@
 		{
 			const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
-			FSimLocation* Home = SimStock::Find(World, R.State.Home);
+			FSimLocation* Home = SimStock::Find(World, PaidTo(World, R));
 			if (!Job || !Job->bTownPaid || !Home) { continue; }
 			PayMoney(*Hall, *Home, FMath::Min(Wage, FMath::Max<int64>(0, Hall->Money)));
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFamily.cpp` (modifié)

Quelqu'un que l'on force peut travailler moins vite.

```diff
--- avant
+++ apres
@@ -517,4 +517,5 @@
 	int32 Work = HealthOn(World) ? HealthWorkPerMille(World, R.Identity.Id) : 1000;
 	Work = Work * InjuryWorkPerMille(World, R.Identity.Id) / 1000;   // phase 9
+	if (World.Bonds.Num() > 0) { Work = Work * ThrallWorkPerMille(World, R) / 1000; }   // phase 11C : il ralentit, s'il le veut
 	if (!FamilyOn(World)) { return Work; }
 	const int32 Age = R.GetAgeYears(World.Now);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

Une maison en grève garde sa redevance ; l'appel de chaque nuit ; à l'écran, un journalier se sert des outils du patron.

```diff
--- avant
+++ apres
@@ -439,5 +439,5 @@
 	if (Step == EFarmStep::Thresh || Step == EFarmStep::Clear || Sole < 0 || Sole >= FFarmRules::NumSoles || !World.Catalog.IsValid()) { return 0; }
 	// Les memes lieux que ApplyFarmWork : le champ, la maison du foyer, et celle de l'aide s'il vient d'ailleurs.
-	const bool bOwner = Parcel.Home == Record.State.Home;
+	const bool bOwner = Parcel.Home == Record.State.Home || IsHiredBy(World, Record.Identity.Id, Parcel.Home);   // paye a la journee : les outils du patron, comme la-bas
 	const FSimLocation* const Look[3] = { FindLocation(World, Parcel.Place), FindLocation(World, Parcel.Home),
 		bOwner ? nullptr : FindLocation(World, Record.State.Home) };
@@ -636,5 +636,5 @@
 			SimStock::Produce(World, *Mine, World.Eco.Crop[(int32)S.Crop], Wage);   // sa part, qu'il bat lui-meme le soir
 			// La gerbe du seigneur : le champart part a sa grange (la halle) le jour meme. Ses gens viennent la prendre au champ.
-			const int32 Rent = (Cut - Wage) * World.Tenure.RentPerMille / FarmOne;
+			const int32 Rent = IsOnStrike(World, P.Home) ? 0 : (Cut - Wage) * World.Tenure.RentPerMille / FarmOne;   // phase 11C : la greve
 			LordRent(World, World.Eco.Crop[(int32)S.Crop], Rent);     // phase 10C : elle attend au champ qu'on la porte
 			Stats.RentKg += Rent;
@@ -830,4 +830,5 @@
 	SchoolVillageDay(World, Date);                             // phase 10C : l'ecole
 	RealmVillageDay(World, Date);                              // phase 11B : les cours, les lois, les voisins
+	SocietyVillageDay(World, Date);                            // phase 11C : les groupes, l'assemblee, la servitude
 	FaithVillageDay(World, Date);                              // phase 11A : la foi, le clerge, la ceremonie du jour de repos
 	OutlawVillageDay(World);                                   // phase 9C : haro, camps
```

### `Source/VoxelAISimulationModule/Private/Sim/SimGroup.cpp` (nouveau fichier)

Entrer, sortir, fermer un groupe sans perdre d'argent ; la sauvegarde.

```diff
--- avant
+++ apres
@@ -0,0 +1,195 @@
+#include "Sim/SimGroup.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimArchive.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 11C : la donnee des groupes, et rien de ce qu'ils font (SimSociety.cpp). Noms prefixes "Grp".
+namespace
+{
+	int32 GrpAt(const FSimWorld& World, uint32 Id) { return Algo::BinarySearchBy(World.Groups, Id, [](const FSimGroup& G) { return G.Id; }); }
+	int32 GrpFirst(const FSimWorld& World, FNpcId Npc) { return Algo::LowerBoundBy(World.Members, Npc.Value, [](const FSimMember& M) { return M.Npc.Value; }); }
+	bool GrpBefore(const FSimMember& A, const FSimMember& B) { return A.Npc.Value != B.Npc.Value ? A.Npc.Value < B.Npc.Value : A.Group < B.Group; }
+
+	void GrpClose(FSimWorld& World, uint32 Id, FNpcId Last)
+	{
+		const int32 At = GrpAt(World, Id);
+		if (At == INDEX_NONE) { return; }
+		FSimGroup& G = World.Groups[At];
+		if (G.Money > 0)
+		{
+			const FNpcRecord* R = World.FindNpc(Last);
+			FSimLocation* To = R ? SimStock::Find(World, R->State.Home) : nullptr;
+			if (!To) { To = SimStock::Find(World, World.Eco.Hall); }
+			if (To) { To->Money += G.Money; G.Money = 0; }
+			else { return; }                                       // personne a qui le rendre : la caisse attend
+		}
+		++World.GroupStats.Ended[FMath::Min<int32>(G.Kind, (int32)EGroupKind::Count - 1)];
+		World.Groups.RemoveAt(At);
+	}
+}
+
+const TCHAR* GroupKindName(EGroupKind Kind)
+{
+	static const TCHAR* Names[] = { TEXT("guilde de metier"), TEXT("confrerie"), TEXT("ecole de pensee"), TEXT("societe secrete"), TEXT("bande"), TEXT("aventuriers"), TEXT("guilde d'aventuriers"), TEXT("compagnie de batisseurs") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EGroupKind::Count, "un nom par sorte de groupe");
+	return Names[(int32)Kind < (int32)EGroupKind::Count ? (int32)Kind : 0];
+}
+
+FSimGroup* FindGroup(FSimWorld& World, uint32 Id) { const int32 At = GrpAt(World, Id); return At != INDEX_NONE ? &World.Groups[At] : nullptr; }
+const FSimGroup* FindGroup(const FSimWorld& World, uint32 Id) { const int32 At = GrpAt(World, Id); return At != INDEX_NONE ? &World.Groups[At] : nullptr; }
+const FSimGroup* FindGroupAt(const FSimWorld& World, EGroupKind Kind, FLocationId Place) { return World.Groups.FindByPredicate([Kind, Place](const FSimGroup& G) { return G.Kind == (uint8)Kind && G.Place == Place; }); }
+const FSimGroup* FindGroupOfKind(const FSimWorld& World, EGroupKind Kind) { return World.Groups.FindByPredicate([Kind](const FSimGroup& G) { return G.Kind == (uint8)Kind; }); }
+
+TArrayView<const FSimMember> MembershipsOf(const FSimWorld& World, FNpcId Npc)
+{
+	const int32 From = GrpFirst(World, Npc);
+	int32 To = From;
+	while (To < World.Members.Num() && World.Members[To].Npc == Npc) { ++To; }
+	return TArrayView<const FSimMember>(World.Members.GetData() + From, To - From);
+}
+
+uint32 GroupOf(const FSimWorld& World, FNpcId Npc, EGroupKind Kind)
+{
+	for (const FSimMember& M : MembershipsOf(World, Npc)) { const FSimGroup* G = FindGroup(World, M.Group); if (G && G->Kind == (uint8)Kind) { return G->Id; } }
+	return 0;
+}
+
+void MembersOf(const FSimWorld& World, uint32 Group, TArray<FNpcId>& Out) { for (const FSimMember& M : World.Members) { if (M.Group == Group) { Out.Add(M.Npc); } } }
+
+uint32 NewGroupId(FSimWorld& World)
+{
+	// Les groupes d'aventuriers portent le numero d'une personne, toujours grand : les autres comptent a partir de un.
+	do { ++World.LastGroup; } while (GrpAt(World, World.LastGroup) != INDEX_NONE);
+	return World.LastGroup;
+}
+
+FSimGroup& AddGroup(FSimWorld& World, uint32 Id, EGroupKind Kind, FNpcId Head, FLocationId Place)
+{
+	const int32 Old = GrpAt(World, Id);
+	if (Old != INDEX_NONE) { return World.Groups[Old]; }
+	FSimGroup G;
+	G.Id = Id; G.Kind = (uint8)Kind; G.Head = Head; G.Place = Place;
+	G.SinceDay = (int32)(World.Now / SimTime::Day);
+	const int32 At = Algo::LowerBoundBy(World.Groups, Id, [](const FSimGroup& X) { return X.Id; });
+	World.Groups.Insert(G, At);
+	++World.GroupStats.Founded[(int32)Kind];
+	return World.Groups[At];
+}
+
+bool JoinGroup(FSimWorld& World, FNpcId Npc, uint32 Group, EGroupRole Role, int32 Loyalty)
+{
+	FSimGroup* G = FindGroup(World, Group);
+	if (!G || !Npc.IsValid() || MembershipsOf(World, Npc).ContainsByPredicate([Group](const FSimMember& M) { return M.Group == Group; })) { return false; }
+	FSimMember M;
+	M.Npc = Npc; M.Group = Group; M.Role = (uint8)Role;
+	M.SinceDay = (int32)(World.Now / SimTime::Day);
+	M.Loyalty = (uint8)FMath::Clamp(Loyalty, 0, 100);
+	World.Members.Insert(M, Algo::LowerBound(World.Members, M, &GrpBefore));
+	++G->Members;
+	if (!G->Head.IsValid() && G->Kind != (uint8)EGroupKind::AdventurerGuild) { G->Head = Npc; }
+	++World.GroupStats.Joined;
+	return true;
+}
+
+void LeaveGroup(FSimWorld& World, FNpcId Npc, uint32 Group)
+{
+	for (int32 i = GrpFirst(World, Npc); i < World.Members.Num() && World.Members[i].Npc == Npc; ++i)
+	{
+		if (World.Members[i].Group != Group) { continue; }
+		World.Members.RemoveAt(i);
+		++World.GroupStats.Left;
+		FSimGroup* G = FindGroup(World, Group);
+		if (!G) { return; }
+		G->Members = (uint16)FMath::Max(0, (int32)G->Members - 1);
+		if (G->Members == 0) { GrpClose(World, Group, Npc); return; }
+		if (G->Head == Npc)                                        // le plus ancien prend la suite
+		{
+			const FSimMember* Next = nullptr;
+			for (const FSimMember& M : World.Members) { if (M.Group == Group && (!Next || M.SinceDay < Next->SinceDay)) { Next = &M; } }
+			G->Head = Next ? Next->Npc : FNpcId();
+		}
+		return;
+	}
+}
+
+int64 GroupMoney(const FSimWorld& World)
+{
+	int64 Sum = 0;
+	for (const FSimGroup& G : World.Groups) { Sum += G.Money; }
+	return Sum;
+}
+
+void SerializeGroupBlock(FArchive& Ar, FSimWorld& World)
+{
+	static const FName GrpMany(TEXT("+"));                        // aucune ecole ne peut porter ce nom
+	int32 Num = World.Groups.Num(), People = World.Members.Num();
+	Ar << World.LastGroup << Num << People;
+	if (Num < 0 || Num > 100000 || People < 0 || People > 1000000) { Ar.SetError(); return; }
+	if (Ar.IsLoading()) { World.Groups.Reset(); World.Groups.SetNum(Num); World.Members.Reset(); World.Members.SetNum(People); }
+	for (FSimGroup& G : World.Groups)
+	{
+		// Une ecole ou un metier est un rang en memoire, une cle sur le disque.
+		FName Key;
+		if (Ar.IsSaving())
+		{
+			if (G.Kind == (uint8)EGroupKind::Craft) { Key = World.Jobs.IsValidIndex((int32)G.School - 1) ? FName(*World.Jobs[G.School - 1].Name) : FName(); }
+			else if (G.School == FaithSchool::Many) { Key = GrpMany; }     // ceux qui honorent plusieurs ecoles : un rang a part, sans fiche
+			else if (const FSchoolDef* S = SchoolDef(World, G.School)) { Key = S->Id; }
+		}
+		Ar << G.Id << G.Head << G.Place << G.Money << G.SinceDay << G.Kind << G.Members;
+		SimArchive::SerializeName(Ar, Key);
+		if (Ar.IsLoading())
+		{
+			if (G.Kind >= (uint8)EGroupKind::Count) { Ar.SetError(); return; }
+			G.School = Key.IsNone() ? 0 : Key == GrpMany ? FaithSchool::Many : G.Kind == (uint8)EGroupKind::Craft ? (uint8)(1 + World.Jobs.IndexOfByPredicate([Key](const FSimJobDef& J) { return FName(*J.Name) == Key; })) : SchoolByName(World, Key);
+		}
+	}
+	for (FSimMember& M : World.Members) { Ar << M.Npc << M.Group << M.SinceDay << M.Role << M.Loyalty; }
+}
+
+bool ValidateGroups(const FSimWorld& World, FString& OutError)
+{
+	TArray<int32> Count;
+	Count.SetNumZeroed(World.Groups.Num());
+	for (int32 i = 0; i < World.Members.Num(); ++i)
+	{
+		const FSimMember& M = World.Members[i];
+		if (i > 0 && !GrpBefore(World.Members[i - 1], M)) { OutError = TEXT("Groupes : membres en desordre, ou en double"); return false; }
+		const int32 At = GrpAt(World, M.Group);
+		if (At == INDEX_NONE || !World.FindNpc(M.Npc)) { OutError = FString::Printf(TEXT("Groupes : %u est membre de %u, qui n'existe pas"), M.Npc.Value, M.Group); return false; }
+		++Count[At];
+	}
+	for (int32 g = 0; g < World.Groups.Num(); ++g)
+	{
+		const FSimGroup& G = World.Groups[g];
+		if (g > 0 && World.Groups[g - 1].Id >= G.Id) { OutError = TEXT("Groupes : ordre ou doublon"); return false; }
+		if (G.Money < 0) { OutError = FString::Printf(TEXT("Groupe %u : caisse sous zero"), G.Id); return false; }
+		if (Count[g] != G.Members) { OutError = FString::Printf(TEXT("Groupe %u (%s) : %d membres comptes, %d ecrits"), G.Id, GroupKindName((EGroupKind)G.Kind), Count[g], G.Members); return false; }
+	}
+	// Les bandes : celui qui vit dans un camp est dans la bande de ce camp, et personne d'autre.
+	int32 Outlaws = 0, Banded = 0;
+	for (const FSimOutlaw& O : World.Outlaws)
+	{
+		if (!O.Camp.IsValid()) { continue; }
+		++Outlaws;
+		const FSimGroup* G = FindGroup(World, GroupOf(World, O.Npc, EGroupKind::Band));
+		if (!G || G->Place != O.Camp) { OutError = FString::Printf(TEXT("Bande : %u vit au camp %u sans en etre"), O.Npc.Value, O.Camp.Value); return false; }
+	}
+	for (const FSimGroup& G : World.Groups) { Banded += G.Kind == (uint8)EGroupKind::Band ? G.Members : 0; }
+	if (Banded != Outlaws) { OutError = FString::Printf(TEXT("Bandes : %d membres pour %d hors-la-loi"), Banded, Outlaws); return false; }
+	return true;
+}
+
+FString DescribeGroups(const FSimWorld& World)
+{
+	const FGroupStats& S = World.GroupStats;
+	FString Text = FString::Printf(TEXT("Groupes : %d, %d adhesions ; entrees %d, sorties %d, refus %d, le seigneur passe outre %d fois ; cotisations %lld, aides %lld ; loyautes opposees %d ; trahis %d, fuites aidees %d"),
+		World.Groups.Num(), World.Members.Num(), S.Joined, S.Left, S.Refused, S.Overruled, (long long)S.Dues, (long long)S.Helped, S.Conflicts, S.Betrayed, S.HelpedFlee);
+	for (int32 k = 0; k < (int32)EGroupKind::Count; ++k)
+	{
+		int32 Now = 0, People = 0;
+		for (const FSimGroup& G : World.Groups) { if (G.Kind == k) { ++Now; People += G.Members; } }
+		if (Now + S.Founded[k] > 0) { Text += FString::Printf(TEXT("\n  %s : %d (%d membres), nes %d, finis %d"), GroupKindName((EGroupKind)k), Now, People, S.Founded[k], S.Ended[k]); }
+	}
+	return Text + (S.Story.IsEmpty() ? FString() : TEXT("\n  ") + S.Story) + (S.Conflict.IsEmpty() ? FString() : TEXT("\n  ") + S.Conflict);
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHire.cpp` (modifié)

La journée d'un esclave est payée à qui le tient.

```diff
--- avant
+++ apres
@@ -69,5 +69,5 @@
 		const FNpcRecord* Worker = HirLive(World, Hire.Worker);
 		FSimLocation* From = Boss ? SimStock::Find(World, Boss->State.Home) : nullptr;
-		FSimLocation* To = Worker ? SimStock::Find(World, Worker->State.Home) : nullptr;
+		FSimLocation* To = Worker ? SimStock::Find(World, PaidTo(World, *Worker)) : nullptr;   // phase 11C : la paie d'un esclave ne va pas chez lui
 		Hire.Worked = 0;
 		if (!From || !To || From == To) { return; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimJourney.cpp` (modifié)

Une bande peut capturer un voyageur vaincu, dans un pays barbare seulement.

```diff
--- avant
+++ apres
@@ -340,4 +340,5 @@
 				PayMoney(*Cart, *SimStock::Find(World, Camp), FMath::Max<int64>(0, Cart->Money));
 				JnyEmptyInto(World, CartId, Camp);
+				if (CaptureTraveller(World, Npc, Camp)) { What = TEXT("se bat, perd tout, et on le vend"); }   // phase 11C
 			}
 		}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimJustice.cpp` (modifié)

Dans un pays barbare, la servitude remplace le cachot et le bannissement.

```diff
--- avant
+++ apres
@@ -383,4 +383,5 @@
 			break;
 		}
+		if ((Kind == ESentence::Jail || Kind == ESentence::Banish) && BondageAllowed(World)) { Kind = ESentence::Bondage; }   // phase 11C : la, et la seulement
 		const FNpcId Accused = C->Accused;
 		++S.Guilty;
@@ -415,4 +416,9 @@
 			KillNpc(World, Accused, EChronicleType::Execution);
 			return;
+		}
+		if (Kind == ESentence::Bondage)                           // erreurs judiciaires comprises. Moins de seize ans : BindPerson refuse
+		{
+			if (BindPerson(World, Accused, World.Domain.Head, C->Grave ? EBondKind::Slave : EBondKind::Serf, EBondCause::Sentence)) { JstRelease(World, Accused); return; }
+			Days = 30; Kind = ESentence::Jail;
 		}
 		if (Kind == ESentence::Banish && BanishNpc(World, Accused, C->Fact == EFactType::Killed)) { return; }
@@ -945,5 +951,5 @@
 	static const TCHAR* Kinds[] = { TEXT("temoin direct"), TEXT("oui-dire"), TEXT("indice"), TEXT("conflit connu"), TEXT("alibi"), TEXT("nomme par l'accuse"), TEXT("aveu"), TEXT("se retracte"), TEXT("pot-de-vin") };
 	static const TCHAR* Verdicts[] = { TEXT("en cours"), TEXT("coupable"), TEXT("relache"), TEXT("sans preuve") };
-	static const TCHAR* Penalties[] = { TEXT("aucune"), TEXT("rendre"), TEXT("amende"), TEXT("pilori"), TEXT("cachot"), TEXT("bannissement"), TEXT("mort"), TEXT("garde"), TEXT("asile"), TEXT("avertissement"), TEXT("penitence") };
+	static const TCHAR* Penalties[] = { TEXT("aucune"), TEXT("rendre"), TEXT("amende"), TEXT("pilori"), TEXT("cachot"), TEXT("bannissement"), TEXT("mort"), TEXT("garde"), TEXT("asile"), TEXT("avertissement"), TEXT("penitence"), TEXT("servitude") };
 	static_assert(UE_ARRAY_COUNT(Kinds) == (int32)EDepositionKind::Count && UE_ARRAY_COUNT(Verdicts) == (int32)EVerdict::Count && UE_ARRAY_COUNT(Penalties) == (int32)ESentence::Count, "un nom par valeur");
 	const FSimCase* C = FindCase(World, Id);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimLord.cpp` (modifié)

Le nouveau seigneur arrive avec sa maison ; il peut être pire.

```diff
--- avant
+++ apres
@@ -290,4 +290,28 @@
 }
 
+bool ReplaceLord(FSimWorld& World, FNpcId Next)
+{
+	FSimLord& D = World.Domain;
+	const FNpcId Old = D.Head;
+	const FNpcRecord* R = Next.IsValid() && Next != Old ? World.FindNpc(Next) : nullptr;
+	if (!R || !IsSimulatedNpc(*R) || R->State.Home == D.Home)
+	{
+		// Personne de designe : le plus estime des adultes qui ne sont pas de sa maison.
+		R = nullptr;
+		for (const FNpcRecord& O : World.Population)
+		{
+			const int32 Age = IsSimulatedNpc(O) ? O.GetAgeYears(World.Now) : 0;
+			if (Age < 25 || Age > 65 || O.State.Home == D.Home || !O.State.Home.IsValid() || FindOutlaw(World, O.Identity.Id) || FindHeld(World, O.Identity.Id)) { continue; }
+			if (!R || PersonalityAt(World, O, EPersonalityAxis::Ambition) > PersonalityAt(World, *R, EPersonalityAxis::Ambition)) { R = &O; }
+		}
+	}
+	if (!R) { return false; }
+	D.Home = R->State.Home;
+	D.Head = R->Identity.Id;
+	D.SinceDay = LrdToday(World);
+	++World.LordStats.Successions;
+	return true;
+}
+
 void LordRent(FSimWorld& World, FGoodIndex Crop, int32 Kg)
 {
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMarket.cpp` (modifié)

Un membre d'une guilde ne vend pas sous un prix plancher.

```diff
--- avant
+++ apres
@@ -62,4 +62,5 @@
 		Abundance = FMath::Clamp<int64>(Abundance, Rules.AbundanceMin, Rules.AbundanceMax);
 		P.Price = (int32)FMath::Max<int64>(1, MktBase(World, P.Good) * (1000000 / Abundance) / MktOne * P.Adjust / MktOne);
+		if (const FNpcRecord* Member = World.Groups.Num() > 0 ? MktHead(World, P.Place) : nullptr) { P.Price = FMath::Max(P.Price, (int32)((int64)MktBase(World, P.Good) * GuildFloorPerMille(World, *Member) / MktOne)); }   // phase 11C : le prix que la guilde a fixe
 		if (const FSimPlayerShop* Owned = FindPlayerShop(World, P.Place)) { P.Price = FMath::Max(1, (int32)((int64)P.Price * Owned->PricePerMille / MktOne)); }   // phase 10E : la consigne de son maitre
 		if (World.Domain.Choice == (uint8)EAlmsChoice::Cheap && P.Place == World.Eco.Hall && World.Eco.CropOf(P.Good) != ECrop::None) { P.Price = FMath::Max(1, P.Price * World.Lord.CheapPerMille / MktOne); }   // phase 10C
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp` (modifié)

Son nom.

```diff
--- avant
+++ apres
@@ -380,5 +380,5 @@
 	static const TCHAR* Names[] = { TEXT("Atelier"), TEXT("Champ"), TEXT("Aider"), TEXT("Cuisiner"), TEXT("Porter"), TEXT("Dormir"),
 		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir"), TEXT("Cimetiere"), TEXT("Boire"), TEXT("Dispute"),
-		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole"), TEXT("Ceremonie") };
+		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole"), TEXT("Ceremonie"), TEXT("Assemblee") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EActivityOption::Count, "un nom par option");
 	return (int32)Option < (int32)EActivityOption::Count ? Names[(int32)Option] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimOutlaw.cpp` (modifié)

Une bande suit son camp.

```diff
--- avant
+++ apres
@@ -117,4 +117,5 @@
 		const FSimOutlaw O = World.Outlaws[At];
 		World.Outlaws.RemoveAt(At);
+		SyncBands(World);                                          // phase 11C : il n'est plus de la bande
 		InterruptActivity(World, Npc);
 		FNpcRecord* R = World.FindNpc(Npc);
@@ -203,4 +204,5 @@
 		OutDepart(World, Npc, O.Camp);
 		World.Outlaws[OutAt(World, Npc)].Camp = FLocationId();
+		SyncBands(World);
 	}
 }
@@ -259,4 +261,5 @@
 	R->State.Job = FJobId();                                     // plus de solde ni d'atelier
 	World.Outlaws.Add(O);
+	SyncBands(World);
 	BeginChosenActivity(World, Npc, OutlawActivity(World, *World.FindNpc(Npc)));
 	return true;
@@ -332,4 +335,5 @@
 	FOutlawStats& S = World.OutlawStats;
 	S.DiedOut += World.Outlaws.RemoveAll([&World](const FSimOutlaw& O) { const FNpcRecord* R = World.FindNpc(O.Npc); return !R || !R->State.bAlive; });
+	SyncBands(World);
 
 	TArray<FNpcId> Here;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimRank.cpp` (nouveau fichier)

Une fois par an : qui a les moyens, qui les a perdus.

```diff
--- avant
+++ apres
@@ -0,0 +1,206 @@
+#include "Sim/SimRank.h"
+#include "Sim/SimSociety.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimDebt.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimLord.h"
+#include "Sim/SimRealm.h"
+
+// Phase 11C : monter et tomber. Noms prefixes "Rnk". Une fois par an, une boucle sur les adultes.
+namespace
+{
+	int32 RnkToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 RnkLower(const FSimWorld& World, FNpcId Id) { return Algo::LowerBoundBy(World.Ranks, Id.Value, [](const FSimRank& R) { return R.Npc.Value; }); }
+	const FSimRank* RnkFind(const FSimWorld& World, FNpcId Id) { const int32 At = RnkLower(World, Id); return World.Ranks.IsValidIndex(At) && World.Ranks[At].Npc == Id ? &World.Ranks[At] : nullptr; }
+	FSimRank& RnkLine(FSimWorld& World, FNpcId Id)
+	{
+		const int32 At = RnkLower(World, Id);
+		if (!World.Ranks.IsValidIndex(At) || World.Ranks[At].Npc != Id) { FSimRank R; R.Npc = Id; R.SinceDay = RnkToday(World); World.Ranks.Insert(R, At); }
+		return World.Ranks[At];
+	}
+	int64 RnkPurse(const FSimWorld& World, const FSimLocation& L) { return FMath::Max<int64>(1, (int64)World.Economy.StartPursePerMouth * FMath::Max(1, (int32)L.Mouths) * PriceLevel(World) / 1000); }
+
+	bool RnkSentenced(const FSimWorld& World, FNpcId Id)
+	{
+		return World.Cases.ContainsByPredicate([&World, Id](const FSimCase& C) { return C.Accused == Id && C.Verdict == (uint8)EVerdict::Guilty && RnkToday(World) - C.OpenDay < 400; });
+	}
+
+	/** Par quelle voie il a les moyens cette annee. Le mariage n'en est pas une : on regarde ce que LUI fait, ou sa maison s'il la tient. */
+	ERankPath RnkMeans(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FNpcId Id = R.Identity.Id;
+		const FSimJobDef* Job = FindJob(World, R.State.Job);
+		if (Job && Job->bClergy) { return ERankPath::Service; }
+		if (World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; }) || World.Assembly.Mayor == Id) { return ERankPath::Service; }
+		const FSimLocation* Home = FindLocation(World, R.State.Home);
+		if (Home && HouseholdHead(World, Home->Id) == Id && Home->Money >= World.Society.Rank.RichTimes * RnkPurse(World, *Home)) { return ERankPath::Fortune; }
+		for (const FSimMember& M : MembershipsOf(World, Id)) { if (M.Role == (uint8)EGroupRole::Head) { const FSimGroup* G = FindGroup(World, M.Group); if (G && G->Kind <= (uint8)EGroupKind::School && G->Members >= 6) { return ERankPath::Merit; } } }
+		return ERankPath::None;
+	}
+
+	EFallCause RnkBad(const FSimWorld& World, const FNpcRecord& R, bool bNotable)
+	{
+		const FNpcId Id = R.Identity.Id;
+		const FSimLocation* Home = FindLocation(World, R.State.Home);
+		if (RnkSentenced(World, Id)) { return EFallCause::Sentence; }
+		if (!Home) { return EFallCause::None; }
+		const int64 Purse = RnkPurse(World, *Home);
+		if (DebtOfHome(World, Home->Id, false) > 2 * Purse) { return EFallCause::Debt; }
+		if (bNotable) { if (Home->Money < Purse / 2 && CountHomeFood(World, *Home).DaysLeft < World.Society.Rank.RuinFoodDays) { return EFallCause::Ruin; } }
+		// Sans rien : ni argent, ni terre, ni de quoi manger. Qui a son grain au grenier n'est pas demuni.
+		else if (Home->Money < Purse * World.Society.Rank.PoorPerMille / 1000 && !FindParcel(World, Home->Id) && CountHomeFood(World, *Home).DaysLeft < World.Society.Rank.PoorFoodDays) { return EFallCause::Ruin; }
+		if (bNotable && World.Domain.Head.IsValid() && World.Domain.Head != Id && GetOpinion(World, World.Domain.Head, Id, World.Now) <= -50) { return EFallCause::Disgrace; }
+		return EFallCause::None;
+	}
+
+	void RnkFell(FSimWorld& World, const FNpcRecord& R, ERank From, EFallCause Why)
+	{
+		static const TCHAR* Causes[(int32)EFallCause::Count] = { TEXT("?"), TEXT("ses dettes"), TEXT("une condamnation"), TEXT("la ruine"), TEXT("la disgrace"), TEXT("aucun heritage") };
+		++World.RankStats.FallBy[(int32)Why];
+		if (From != ERank::Notable) { return; }
+		++World.RankStats.Falls;
+		++World.RankStats.NotableFallBy[(int32)Why];
+		World.RankStats.Fall = FString::Printf(TEXT("jour %d : %u (%d ans) n'est plus %s. Cause : %s."), RnkToday(World), R.Identity.Id.Value, R.GetAgeYears(World.Now), RankName(World, ERank::Notable), Causes[(int32)Why]);
+	}
+}
+
+ERank NextRank(const FRankRules& X, const FRankView& V)
+{
+	if (V.Rank > ERank::Notable) { return V.Rank; }                // gouverner ne vient pas d'ici : c'est une charge
+	if (V.Bad >= X.FallYears) { return V.Rank == ERank::Notable ? ERank::Common : ERank::Destitute; }
+	if (V.Rank == ERank::Destitute) { return V.Bad == 0 ? ERank::Common : V.Rank; }
+	return V.Rank == ERank::Common && V.Good >= X.RiseYears && V.bFreePlace && V.bAgreed ? ERank::Notable : V.Rank;
+}
+
+ERank RankOf(const FSimWorld& World, const FNpcRecord& R)
+{
+	if (R.Identity.Id == World.Domain.Head) { return ERank::Ruling; }
+	// Un enfant a le rang du parent le plus haut, tant que ce parent le tient.
+	if (R.GetAgeYears(World.Now) < 16)
+	{
+		ERank Best = ERank::Destitute;
+		bool bAny = false;
+		for (const FNpcId P : { R.Identity.Father, R.Identity.Mother })
+		{
+			const FNpcRecord* PR = P.IsValid() ? World.FindNpc(P) : nullptr;
+			if (PR && PR->State.bAlive && PR->GetAgeYears(World.Now) >= 16) { Best = FMath::Max(Best, RankOf(World, *PR)); bAny = true; }
+		}
+		return bAny ? Best : ERank::Common;
+	}
+	if (IsNoble(World, R)) { return ERank::Notable; }
+	const FSimRank* L = RnkFind(World, R.Identity.Id);
+	return L ? (ERank)L->Rank : ERank::Common;
+}
+
+void RankNewYear(FSimWorld& World)
+{
+	if (!SocietyOn(World)) { return; }
+	const FRankRules& X = World.Society.Rank;
+	World.Ranks.RemoveAll([&World](const FSimRank& L)
+	{
+		const FNpcRecord* R = World.FindNpc(L.Npc);
+		if (R && IsSimulatedNpc(*R)) { return false; }
+		World.RankStats.Died += L.Rank == (uint8)ERank::Notable ? 1 : 0;
+		return true;
+	});
+	int32 Adults = 0, Notables = 0;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
+		++Adults;
+		Notables += RankOf(World, R) >= ERank::Notable ? 1 : 0;
+	}
+	World.RankStats.NotableYears += Notables;
+	World.RankStats.CommonYears += Adults - Notables;
+	const int32 Places = Adults * X.NotablePerMille / 1000;
+	const FNpcId Judge = RoleHolder(World, WhoDecides(CountryOf(World).Regime, EMatter::LandAndTax));
+	TArray<FNpcId> Old;
+	for (const FSimRank& L : World.Ranks) { if (L.Rank == (uint8)ERank::Notable) { Old.Add(L.Npc); } }
+	const bool bFirst = World.RankYear == 0;                       // la premiere annee, les places se remplissent sans attendre trois ans
+	World.RankYear = RnkToday(World);
+	for (const FNpcRecord& R : World.Population)
+	{
+		const FNpcId Id = R.Identity.Id;
+		const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
+		if (Age < 16 || IsNoble(World, R)) { continue; }
+		const FSimRank* Had = RnkFind(World, Id);
+		const ERank Now = Had ? (ERank)Had->Rank : ERank::Common;
+		const ERankPath Path = RnkMeans(World, R);
+		EFallCause Why = RnkBad(World, R, Now == ERank::Notable);
+		// Un cadet de bonne famille, sans terre, sans atelier, sans charge a 25 ans : il glisse.
+		if (Why == EFallCause::None && Now == ERank::Notable && Had->Path == (uint8)ERankPath::Birth && Age >= X.YoungestAt && Path == ERankPath::None && HouseholdHead(World, R.State.Home) != Id) { Why = EFallCause::NoInheritance; }
+		// A 16 ans, l'enfant d'un notable l'est encore, par naissance.
+		bool bBorn = false;
+		if (!Had && Age == 16)
+		{
+			for (const FNpcId P : { R.Identity.Father, R.Identity.Mother }) { const FNpcRecord* PR = P.IsValid() ? World.FindNpc(P) : nullptr; bBorn |= PR && IsSimulatedNpc(*PR) && RankOf(World, *PR) >= ERank::Notable; }
+		}
+		if (bBorn) { FSimRank& L = RnkLine(World, Id); L.Rank = (uint8)ERank::Notable; L.Path = (uint8)ERankPath::Birth; ++Notables; ++World.RankStats.Born; continue; }
+		if (!Had && Path == ERankPath::None && Why == EFallCause::None) { continue; }   // le cas de presque tous : aucune ligne
+		FSimRank& L = RnkLine(World, Id);
+		L.Good = Path != ERankPath::None ? (uint8)FMath::Min(200, L.Good + 1) : 0;
+		L.Bad = Why != EFallCause::None ? (uint8)FMath::Min(200, L.Bad + 1) : 0;
+		FRankView V;
+		V.Rank = Now;
+		V.Good = bFirst && L.Good > 0 ? X.RiseYears : L.Good;
+		V.Bad = L.Bad;
+		V.bFreePlace = Notables < Places;
+		V.bAgreed = !Judge.IsValid() || Judge == Id || GetOpinion(World, Judge, Id, World.Now) >= 0;
+		const ERank Next = NextRank(X, V);
+		if (Next != Now)
+		{
+			L.Rank = (uint8)Next; L.SinceDay = RnkToday(World); L.Bad = 0;
+			if (Next < Now) { L.Good = 0; Notables -= Now == ERank::Notable ? 1 : 0; RnkFell(World, R, Now, Why); }
+			else if (Next == ERank::Notable)
+			{
+				L.Path = (uint8)Path;
+				++Notables;
+				if (!bFirst)
+				{
+					++World.RankStats.Rises;
+					static const TCHAR* Ways[(int32)ERankPath::Count] = { TEXT("?"), TEXT("la fortune"), TEXT("le merite"), TEXT("une charge"), TEXT("la naissance") };
+					World.RankStats.Rise = FString::Printf(TEXT("jour %d : %u (%d ans) devient %s par %s, apres %d ans."), RnkToday(World), Id.Value, Age, RankName(World, ERank::Notable), Ways[(int32)Path], (int32)L.Good);
+					for (const FNpcId O : Old) { if (O != Id && AreFriends(World, O, Id) == false) { MergeOpinion(World, O, Id, EOpinionReason::Envy, X.Scorn, FMath::Abs(X.Scorn), X.ScornDays * SimTime::Day); } }
+				}
+			}
+		}
+		if (L.Rank == (uint8)ERank::Common && L.Good == 0 && L.Bad == 0) { World.Ranks.RemoveAt(RnkLower(World, Id)); }
+	}
+}
+
+const TCHAR* RankName(const FSimWorld& World, ERank Rank)
+{
+	// Le nom vient de qui decide des terres, jamais d'une comparaison de regime.
+	const ERole By = WhoDecides(CountryOf(World).Regime, EMatter::LandAndTax);
+	switch (Rank)
+	{
+	case ERank::Destitute: return TEXT("sans rien");
+	case ERank::Notable:   return By == ERole::Council ? TEXT("conseiller") : By == ERole::Clergy ? TEXT("prelat") : By == ERole::FamilyHeads ? TEXT("chef de famille") : TEXT("notable");
+	case ERank::Ruling:    return TEXT("maitre du lieu");
+	case ERank::Sovereign: return TEXT("souverain");
+	default:               return TEXT("du commun");
+	}
+}
+
+FString DescribeRanks(const FSimWorld& World)
+{
+	const FRankStats& S = World.RankStats;
+	int32 Count[(int32)ERank::Count] = {};
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16) { ++Count[(int32)RankOf(World, R)]; } }
+	return FString::Printf(TEXT("Rangs (adultes) : sans rien %d, commun %d, %s %d. Montees %d (%.2f pour 1000 communs par an), chutes %d (%.1f pour 1000 notables par an) : dette %d, peine %d, ruine %d, disgrace %d, sans heritage %d. Des seuls notables : dette %d, peine %d, ruine %d, disgrace %d, sans heritage %d ; %d le sont devenus a 16 ans, %d sont morts ou partis.\n  %s\n  %s"),
+		Count[0], Count[1], RankName(World, ERank::Notable), Count[2], S.Rises, 1000.0 * S.Rises / FMath::Max<int64>(1, S.CommonYears), S.Falls, 1000.0 * S.Falls / FMath::Max<int64>(1, S.NotableYears),
+		S.FallBy[1], S.FallBy[2], S.FallBy[3], S.FallBy[4], S.FallBy[5], S.NotableFallBy[1], S.NotableFallBy[2], S.NotableFallBy[3], S.NotableFallBy[4], S.NotableFallBy[5], S.Born, S.Died, *S.Rise, *S.Fall);
+}
+
+bool ValidateRanks(const FSimWorld& World, FString& OutError)
+{
+	for (int32 i = 0; i < World.Ranks.Num(); ++i)
+	{
+		if (World.Ranks[i].Rank > (uint8)ERank::Notable) { OutError = TEXT("Rangs : une charge ne s'ecrit pas ici"); return false; }
+		if (i > 0 && World.Ranks[i - 1].Npc.Value >= World.Ranks[i].Npc.Value) { OutError = TEXT("Rangs : non tries"); return false; }
+	}
+	return true;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimRank& R) { return Ar << R.Npc << R.SinceDay << R.Rank << R.Path << R.Good << R.Bad; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSight.cpp` (modifié)

Des veilleurs en plus, si le village les paie.

```diff
--- avant
+++ apres
@@ -127,5 +127,5 @@
 	if (!Act.bInsideOnly && (Hour >= 21 || Hour < 3))
 	{
-		for (int32 k = 0; k < 2; ++k)
+		for (int32 k = 0, N = WatchersTonight(World); k < N; ++k)   // deux, et ceux que le village paie (phase 11C)
 		{
 			const FNpcId W = NightWatch(World, k);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSociety.cpp` (nouveau fichier)

Fonder, inviter, cotiser, s'entraider, partir ; le métier vital que la guilde bloque ; la société secrète.

```diff
--- avant
+++ apres
@@ -0,0 +1,429 @@
+#include "Sim/SimSociety.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimFamily.h"
+#include "Sim/SimInjury.h"
+#include "Random/SimSeed.h"
+
+// Phase 11C : ce que font les groupes. Noms prefixes "Soc".
+namespace
+{
+	constexpr int32 SocOne = 1000;
+	int32 SocToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 SocDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Society), 100 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	const FNpcRecord* SocLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = World.FindNpc(Id); return R && IsSimulatedNpc(*R) ? R : nullptr; }
+	bool SocAdult(const FSimWorld& World, const FNpcRecord& R) { return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 18 && !FindOutlaw(World, R.Identity.Id); }
+	int64 SocPurse(const FSimWorld& World, const FSimLocation& L) { return (int64)World.Economy.StartPursePerMouth * FMath::Max(1, (int32)L.Mouths) * PriceLevel(World) / SocOne; }
+	int32 SocJobOf(const FNpcRecord& R) { return (int32)R.State.Job.Value; }
+
+	/** Un metier ou l'on tient boutique : une guilde y a un sens. */
+	bool SocIsCraft(const FSimWorld& World, int32 Job)
+	{
+		if (!World.Jobs.IsValidIndex(Job - 1)) { return false; }
+		const FSimJobDef& J = World.Jobs[Job - 1];
+		return !J.bWorksLand && !J.bTownPaid && !J.PlaceType.IsNone() && J.CatalogJobIndex.IsValid();
+	}
+
+	/** Une raison de se cacher : une foi poursuivie. Rien d'autre n'est secret pour l'instant ; la servitude s'y ajoute. */
+	bool SocNeedsSecret(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FSimFaith* F = FaithOf(World, R);
+		return (F && F->Has(FaithFlag::Hides)) || IsHunted(World, R) || IsThrall(World, R.Identity.Id);
+	}
+
+	bool SocFits(const FSimWorld& World, const FNpcRecord& R, EGroupKind Kind, uint8 School)
+	{
+		const FSimFaith* F = FaithOf(World, R);
+		switch (Kind)
+		{
+		case EGroupKind::Craft:       return SocJobOf(R) == School;
+		case EGroupKind::Brotherhood: return F && F->School == School && School != 0 && !F->Has(FaithFlag::Pretends);
+		case EGroupKind::School:      return R.GetAgeYears(World.Now) <= 60;
+		case EGroupKind::Secret:      return SocNeedsSecret(World, R) || PersonalityAt(World, R, EPersonalityAxis::Courage) >= 40;
+		case EGroupKind::Builders:    { const FSimJobDef* J = FindJob(World, R.State.Job); return J && (J->Name == TEXT("Carpenter") || J->Name == TEXT("Labourer") || J->Name == TEXT("Woodcutter")); }
+		default: return false;
+		}
+	}
+
+	int32 SocCount(const FSimWorld& World, FNpcId Npc) { return MembershipsOf(World, Npc).Num(); }
+
+	/** Il y gagne assez, il a de la place, et on veut de lui. */
+	bool SocTryJoin(FSimWorld& World, FNpcId Npc, uint32 Group)
+	{
+		const FNpcRecord* R = SocLive(World, Npc);
+		const FSimGroup* G = FindGroup(World, Group);
+		if (!R || !G || !SocAdult(World, *R)) { return false; }
+		const int32 Gain = GroupGainOf(World, *R, *G);
+		if (Gain <= 0) { return false; }
+		if (G->Head.IsValid() && G->Head != Npc && GetOpinion(World, G->Head, Npc, World.Now) < -10) { ++World.GroupStats.Refused; return false; }
+		if (SocCount(World, Npc) >= World.Society.Groups.MaxPerNpc)
+		{
+			// Trois au plus : il quitte celui auquel il tient le moins, si le nouveau vaut mieux.
+			const FSimMember* Least = nullptr;
+			for (const FSimMember& M : MembershipsOf(World, Npc)) { if (!Least || M.Loyalty < Least->Loyalty) { Least = &M; } }
+			if (!Least || Least->Loyalty >= 40 + Gain / 4) { return false; }
+			LeaveGroup(World, Npc, Least->Group);
+		}
+		return JoinGroup(World, Npc, Group, EGroupRole::Member, FMath::Clamp(40 + Gain / 4, 25, 80));
+	}
+
+	/** Trois personnes au moins, et CHACUNE y gagne. Rend 0 si ce n'est pas le cas. */
+	uint32 SocFound(FSimWorld& World, EGroupKind Kind, uint8 School, FNpcId Founder, TArray<FNpcId> Friends, int32 YearsAgo)
+	{
+		Friends.Remove(Founder);
+		Friends.Insert(Founder, 0);
+		TArray<FNpcId> Who;
+		FSimGroup Idea;
+		Idea.Kind = (uint8)Kind; Idea.School = School; Idea.Head = Founder; Idea.Members = (uint16)World.Society.Groups.LeastToFound;
+		for (const FNpcId Id : Friends)
+		{
+			const FNpcRecord* R = SocLive(World, Id);
+			if (R && SocAdult(World, *R) && SocCount(World, Id) < World.Society.Groups.MaxPerNpc && SocFits(World, *R, Kind, School) && GroupGainOf(World, *R, Idea) > 0) { Who.Add(Id); }
+			if (Who.Num() >= 12) { break; }
+		}
+		if (Who.Num() < World.Society.Groups.LeastToFound || Who[0] != Founder) { return 0; }
+		const uint32 Id = NewGroupId(World);
+		FSimGroup& G = AddGroup(World, Id, Kind, Founder, SocLive(World, Founder)->State.Home);
+		G.School = School;
+		G.SinceDay -= YearsAgo * 365;
+		for (const FNpcId M : Who) { JoinGroup(World, M, Id, M == Founder ? EGroupRole::Head : EGroupRole::Member, 55); }
+		if (Kind != EGroupKind::Secret && YearsAgo == 0) { for (int32 i = 1; i < Who.Num(); ++i) { WitnessFact(World, Who[i], EFactType::JoinedGroup, Founder, Id); } }
+		return Id;
+	}
+
+	// ---------- Au depart : des groupes qui ont deja un passe ----------
+	void SocSeed(FSimWorld& World)
+	{
+		const FGroupRules& G = World.Society.Groups;
+		const int32 Want = G.SeedMin + SocDraw(World, 1, 0, 0, G.SeedMax - G.SeedMin);
+		struct FIdea { EGroupKind Kind; uint8 School; FNpcId Head; TArray<FNpcId> Who; int32 Score; };
+		TArray<FIdea> Ideas;
+		auto Collect = [&](EGroupKind Kind, uint8 School, TFunctionRef<int32(const FNpcRecord&)> HeadScore)
+		{
+			FIdea I;
+			I.Kind = Kind; I.School = School;
+			int32 Best = MIN_int32;
+			for (const FNpcRecord& R : World.Population)
+			{
+				if (!SocAdult(World, R) || !SocFits(World, R, Kind, School)) { continue; }
+				I.Who.Add(R.Identity.Id);
+				const int32 S = HeadScore(R);
+				if (S > Best) { Best = S; I.Head = R.Identity.Id; }
+			}
+			I.Score = FMath::Min(20, I.Who.Num()) * 10 + SocDraw(World, 2, (uint64)Kind, School, 150);
+			if (I.Who.Num() >= G.LeastToFound) { Ideas.Add(MoveTemp(I)); }
+		};
+		auto Old = [&World](const FNpcRecord& R) { return R.GetAgeYears(World.Now); };
+		auto Pious = [&World](const FNpcRecord& R) { return 2 * ValueAt(World, R, ESimValue::Faith) + PersonalityAt(World, R, EPersonalityAxis::Sociability); };
+		for (int32 j = 1; j <= World.Jobs.Num(); ++j) { if (SocIsCraft(World, j)) { Collect(EGroupKind::Craft, (uint8)j, Old); } }
+		for (int32 s = 1; World.Schools.IsValid() && s <= World.Schools->List.Num(); ++s) { Collect(EGroupKind::Brotherhood, (uint8)s, Pious); }
+		Collect(EGroupKind::Builders, 0, Old);
+		Ideas.Sort([](const FIdea& A, const FIdea& B) { return A.Score != B.Score ? A.Score > B.Score : A.Kind != B.Kind ? A.Kind < B.Kind : A.School < B.School; });
+		int32 Made = 0, Crafts = 0, Brothers = 0;
+		for (const FIdea& I : Ideas)
+		{
+			if (Made >= Want) { break; }
+			int32& Same = I.Kind == EGroupKind::Craft ? Crafts : I.Kind == EGroupKind::Brotherhood ? Brothers : Made;
+			if (&Same != &Made && Same >= 2) { continue; }
+			if (SocFound(World, I.Kind, I.School, I.Head, I.Who, 2 + SocDraw(World, 3, I.Head.Value, 0, 60)) != 0) { if (&Same != &Made) { ++Same; } ++Made; }
+		}
+	}
+
+	// ---------- Une fois par mois ----------
+	void SocMonth(FSimWorld& World)
+	{
+		const FGroupRules& X = World.Society.Groups;
+		const int32 Today = SocToday(World);
+		// 1) Les cotisations : une part de ce qui depasse la bourse ordinaire, par foyer.
+		TArray<bool> Paid;
+		Paid.SetNumZeroed(World.Locations.Num());
+		for (const FSimMember& M : World.Members)
+		{
+			FSimGroup* G = FindGroup(World, M.Group);
+			const FNpcRecord* R = SocLive(World, M.Npc);
+			if (!G || !R || G->Kind > (uint8)EGroupKind::Secret) { continue; }
+			FSimLocation* Home = SimStock::Find(World, R->State.Home);
+			const int64 Over = Home ? Home->Money - SocPurse(World, *Home) : 0;
+			if (Over <= 0) { continue; }
+			const int64 Part = FMath::Min<int64>(Over * X.DuesPerMille / SocOne, FMath::Max<int64>(0, (int64)MAX_int32 / 4 - G->Money));
+			Home->Money -= Part;
+			G->Money += (int32)Part;
+			World.GroupStats.Dues += Part;
+		}
+		// 2) L'aide : un membre couche, une veuve, un foyer sans rien. Celui qui en a le moins d'abord.
+		for (FSimGroup& G : World.Groups)
+		{
+			if (G.Kind > (uint8)EGroupKind::Secret || G.Money <= 0) { continue; }
+			TArray<TPair<int64, uint32>> Need;
+			for (const FSimMember& M : World.Members)
+			{
+				const FNpcRecord* R = M.Group == G.Id ? SocLive(World, M.Npc) : nullptr;
+				const FSimLocation* Home = R ? FindLocation(World, R->State.Home) : nullptr;
+				if (Home && Home->Money < SocPurse(World, *Home) / 2 && (IsBedridden(World, M.Npc) || Home->Money < SocPurse(World, *Home) / 5)) { Need.Add({ Home->Money, Home->Id.Value }); }
+			}
+			Need.Sort([](const TPair<int64, uint32>& A, const TPair<int64, uint32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
+			const int32 Each = (int32)((int64)X.SickHelpDays * World.Economy.TownWagePerDay * PriceLevel(World) / SocOne);
+			uint32 Last = 0;
+			for (const TPair<int64, uint32>& N : Need)
+			{
+				if (N.Value == Last || G.Money <= 0) { continue; }
+				Last = N.Value;
+				FLocationId At; At.Value = N.Value;
+				const int32 Give = FMath::Min(G.Money, Each);
+				G.Money -= Give;
+				SimStock::Find(World, At)->Money += Give;
+				World.GroupStats.Helped += Give;
+			}
+		}
+		// 3) La loyaute suit ce qu'il y gagne. En dessous d'un seuil, il s'en va.
+		TArray<TPair<FNpcId, uint32>> Out;
+		for (FSimMember& M : World.Members)
+		{
+			const FSimGroup* G = FindGroup(World, M.Group);
+			if (!G || G->Kind > (uint8)EGroupKind::Secret) { if (!G || G->Kind != (uint8)EGroupKind::Builders) { continue; } }
+			const FNpcRecord* R = SocLive(World, M.Npc);
+			if (!R || FindOutlaw(World, M.Npc)) { Out.Add({ M.Npc, M.Group }); continue; }
+			if ((int32)(M.Npc.Value % 12) != SimCalendar::ToDate(World.Now).Month) { continue; }
+			const int32 Aim = FMath::Clamp(40 + GroupGainOf(World, *R, *G) / 3, 0, 100);
+			M.Loyalty = (uint8)FMath::Clamp((int32)M.Loyalty + FMath::Clamp(Aim - (int32)M.Loyalty, -15, 10), 0, 100);
+			if (M.Loyalty < X.LeaveBelow) { Out.Add({ M.Npc, M.Group }); }
+		}
+		for (const TPair<FNpcId, uint32>& O : Out) { LeaveGroup(World, O.Key, O.Value); }
+		// 4) A deux, ce n'est plus un groupe.
+		TArray<uint32> Ends;
+		for (const FSimGroup& G : World.Groups) { if ((G.Kind <= (uint8)EGroupKind::Secret || G.Kind == (uint8)EGroupKind::Builders) && G.Members < 3 && Today - G.SinceDay > 90) { Ends.Add(G.Id); } }
+		for (const uint32 Id : Ends)
+		{
+			TArray<FNpcId> Who;
+			MembersOf(World, Id, Who);
+			for (const FNpcId N : Who) { LeaveGroup(World, N, Id); }
+		}
+		// 5) Une ecole de pensee forme ses eleves, un peu.
+		for (const FSimMember& M : World.Members)
+		{
+			const FSimGroup* G = FindGroup(World, M.Group);
+			if (G && G->Kind == (uint8)EGroupKind::School && G->Head != M.Npc && SocDraw(World, 4, M.Npc.Value, (uint64)Today) < 120) { DriftPersonality(World, M.Npc, EPersonalityAxis::Discipline, 1); }
+		}
+	}
+
+	// ---------- Un metier vital sans personne : le seigneur passe outre ----------
+	void SocVital(FSimWorld& World)
+	{
+		const int32 Today = SocToday(World);
+		World.JobEmptySince.SetNumZeroed(World.Jobs.Num());
+		TArray<int32> Workers;
+		Workers.SetNumZeroed(World.Jobs.Num());
+		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && Workers.IsValidIndex(SocJobOf(R) - 1)) { ++Workers[SocJobOf(R) - 1]; } }
+		for (int32 j = 0; j < World.Jobs.Num(); ++j)
+		{
+			if (!World.Jobs[j].bEssential || Workers[j] > 0 || !IsJobOpen(World, j)) { World.JobEmptySince[j] = 0; continue; }
+			if (World.JobEmptySince[j] == 0) { World.JobEmptySince[j] = Today; }
+			if (Today - World.JobEmptySince[j] < World.Society.Groups.VitalEmptyDays) { continue; }
+			// Celui qui l'a appris, sinon celui a qui il plairait le plus. Ni une charge, ni un atelier : personne n'est arrache a sa place.
+			const FNpcRecord* Best = nullptr;
+			int32 Most = MIN_int32;
+			for (const FNpcRecord& R : World.Population)
+			{
+				const FNpcId Id = R.Identity.Id;
+				const int32 Age = R.GetAgeYears(World.Now);
+				if (!IsSimulatedNpc(R) || Age < 16 || Age > 55 || IsNoble(World, R) || FindOutlaw(World, Id) || FindHeld(World, Id) || IsBedridden(World, Id) || IsThrall(World, Id)) { continue; }
+				const FSimJobDef* Now = FindJob(World, R.State.Job);
+				if (Now && (Now->bEssential || Now->bTownPaid || Now->bClergy)) { continue; }
+				if (World.Shops.ContainsByPredicate([Id](const FSimShop& S) { return S.Owner == Id; }) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
+				const FSimApprentice* A = FindApprentice(World, Id);
+				const bool bFarmHead = FindParcel(World, R.State.Home) && HouseholdHead(World, R.State.Home) == Id;
+				const int32 Score = (A && A->Job == j + 1 ? 2000 : 0) + TradeTaste(World, R, j) + (Now ? 0 : 300) - (bFarmHead ? 1500 : 0) - FMath::Abs(Age - 28) * 5;
+				if (Score > Most) { Most = Score; Best = &R; }
+			}
+			if (!Best) { continue; }
+			const FNpcId Id = Best->Identity.Id;
+			World.FindNpc(Id)->State.Job = World.Jobs[j].Id;
+			World.JobEmptySince[j] = 0;
+			++World.GroupStats.Overruled;
+			World.GroupStats.Story = FString::Printf(TEXT("jour %d : plus personne au metier %s depuis %d jours ; le seigneur y met %u, guilde ou pas."), Today, *World.Jobs[j].Name, World.Society.Groups.VitalEmptyDays, Id.Value);
+		}
+	}
+}
+
+int32 GroupGain(const FGroupGainView& V)
+{
+	if (!V.bFits) { return -200; }
+	const int32 Size = FMath::Min(V.Members, 12) * 6;              // a plusieurs, on compte davantage
+	int32 Gain = Size + V.LikesHead / 2 + V.Sociability / 4 - V.Dues;
+	switch (V.Kind)
+	{
+	case EGroupKind::Craft:       Gain += 70; break;               // de meilleurs prix, une aide s'il tombe malade
+	case EGroupKind::Brotherhood: Gain += 2 * (V.Faith - 50) + (V.bNeedsIt ? 60 : 0); break;
+	case EGroupKind::School:      Gain += V.Curiosity / 2 + V.Discipline / 2 - 20; break;
+	case EGroupKind::Secret:      Gain += (V.bNeedsIt ? 150 : -20) + V.Courage / 2 - 60; break;   // on y risque sa vie
+	case EGroupKind::Builders:    Gain += 50; break;
+	default: break;
+	}
+	return Gain;
+}
+
+int32 GroupGainOf(const FSimWorld& World, const FNpcRecord& R, const FSimGroup& G)
+{
+	FGroupGainView V;
+	V.Kind = (EGroupKind)G.Kind;
+	V.bFits = SocFits(World, R, V.Kind, G.School);
+	V.Members = G.Members;
+	V.LikesHead = G.Head.IsValid() && G.Head != R.Identity.Id ? GetOpinion(World, R.Identity.Id, G.Head, World.Now) : 30;
+	V.Dues = World.Society.Groups.DuesPerMille;
+	V.Faith = ValueAt(World, R, ESimValue::Faith);
+	V.Curiosity = PersonalityAt(World, R, EPersonalityAxis::Curiosity);
+	V.Discipline = PersonalityAt(World, R, EPersonalityAxis::Discipline);
+	V.Courage = PersonalityAt(World, R, EPersonalityAxis::Courage);
+	V.Sociability = PersonalityAt(World, R, EPersonalityAxis::Sociability);
+	const FSimLocation* Home = FindLocation(World, R.State.Home);
+	V.bNeedsIt = V.Kind == EGroupKind::Secret ? SocNeedsSecret(World, R) : Home && Home->Money < SocPurse(World, *Home);
+	return GroupGain(V);
+}
+
+bool SocietyOn(const FSimWorld& World) { return World.Society.bEnabled && World.bDailyLifeEnabled && LordOn(World) && RealmRuled(World); }
+
+void SocietyMeeting(FSimWorld& World, FNpcId A, FNpcId B)
+{
+	if (!SocietyOn(World) || !World.bSocietySeeded) { return; }
+	const FNpcRecord* R = SocLive(World, A);
+	const FNpcRecord* O = SocLive(World, B);
+	if (!R || !O || !SocAdult(World, *R) || !SocAdult(World, *O)) { return; }
+	const int32 Today = SocToday(World);
+	const int32 Drive = World.Society.Groups.FoundPerMille / 5 * (100 + PersonalityAt(World, *R, EPersonalityAxis::Sociability)) / 100;
+	if (SocDraw(World, 5, A.Value, (uint64)Today * 1000003ull + B.Value) >= Drive) { return; }   // la plupart du temps, on parle d'autre chose
+	// 1) Il parle a l'autre d'un groupe dont il est. D'une societe secrete, seulement a un ami sur.
+	const TArray<FSimMember> Mine(MembershipsOf(World, A));
+	for (const FSimMember& M : Mine)
+	{
+		const FSimGroup* G = FindGroup(World, M.Group);
+		if (!G || G->Kind == (uint8)EGroupKind::Band || G->Kind == (uint8)EGroupKind::Adventurers) { continue; }
+		if (G->Kind == (uint8)EGroupKind::Secret && GetOpinion(World, A, B, World.Now) < 40) { continue; }
+		const uint32 Id = G->Id;
+		const bool bSecret = G->Kind == (uint8)EGroupKind::Secret;
+		if (SocTryJoin(World, B, Id)) { if (bSecret) { WitnessFact(World, A, EFactType::JoinedSecret, B, Id); } return; }
+	}
+	// 2) Ou il pense a en fonder un, avec ceux qu'il connait. Jamais une recherche dans tout le village.
+	if (PersonalityAt(World, *R, EPersonalityAxis::Ambition) + PersonalityAt(World, *R, EPersonalityAxis::Sociability) < 40) { return; }
+	TArray<FNpcId> Known;
+	FriendCandidates(World, A, Known);
+	Known.AddUnique(B);
+	const FSimFaith* F = FaithOf(World, *R);
+	auto Has = [&World](EGroupKind Kind, uint8 School) { return World.Groups.ContainsByPredicate([Kind, School](const FSimGroup& G) { return G.Kind == (uint8)Kind && G.School == School; }); };
+	if (SocNeedsSecret(World, *R) && !Has(EGroupKind::Secret, 0)) { if (SocFound(World, EGroupKind::Secret, 0, A, Known, 0)) { return; } }
+	if (SocIsCraft(World, SocJobOf(*R)) && !Has(EGroupKind::Craft, (uint8)SocJobOf(*R))) { if (SocFound(World, EGroupKind::Craft, (uint8)SocJobOf(*R), A, Known, 0)) { return; } }
+	if (F && F->School != 0 && !Has(EGroupKind::Brotherhood, F->School)) { if (SocFound(World, EGroupKind::Brotherhood, F->School, A, Known, 0)) { return; } }
+	if (R->GetAgeYears(World.Now) >= 45 && PersonalityAt(World, *R, EPersonalityAxis::Discipline) >= 30 && !Has(EGroupKind::School, 0)) { SocFound(World, EGroupKind::School, 0, A, Known, 0); }
+}
+
+bool GuildAllowsShop(FSimWorld& World, const FNpcRecord& Who, const FSimJobDef& Job)
+{
+	if (!SocietyOn(World)) { return true; }
+	const FSimGroup* G = World.Groups.FindByPredicate([&Job](const FSimGroup& X) { return X.Kind == (uint8)EGroupKind::Craft && X.School == (uint8)Job.Id.Value; });
+	if (!G || GroupOf(World, Who.Identity.Id, EGroupKind::Craft) == G->Id) { return true; }
+	if (!G->Head.IsValid() || GetOpinion(World, G->Head, Who.Identity.Id, World.Now) >= 20) { return true; }
+	++World.GroupStats.Refused;                                   // la porte est fermee
+	return false;
+}
+
+int32 GuildQualityPerMille(const FSimWorld& World, const FNpcRecord& Who) { return SocietyOn(World) && GroupOf(World, Who.Identity.Id, EGroupKind::Craft) != 0 ? SocOne + World.Society.Groups.QualityBonus : SocOne; }
+int32 GuildFloorPerMille(const FSimWorld& World, const FNpcRecord& Seller) { return SocietyOn(World) && GroupOf(World, Seller.Identity.Id, EGroupKind::Craft) != 0 ? World.Society.Groups.PriceFloorPerMille : 0; }
+
+void SecretMatesOf(const FSimWorld& World, FNpcId Npc, TArray<FNpcId>& Out)
+{
+	// Un anneau : chacun connait celui d'avant, celui d'apres, et un troisieme plus loin. Il ne sait pas combien ils sont.
+	const uint32 Group = GroupOf(World, Npc, EGroupKind::Secret);
+	if (Group == 0) { return; }
+	TArray<FNpcId> All;
+	MembersOf(World, Group, All);
+	const int32 N = All.Num(), At = All.IndexOfByKey(Npc);
+	for (const int32 Step : { 1, N - 1, N / 2 })
+	{
+		const FNpcId Other = N > 1 ? All[(At + Step) % N] : Npc;
+		if (Other != Npc && Out.Num() < World.Society.Groups.CellKnows) { Out.AddUnique(Other); }
+	}
+}
+
+FNpcId SecretHelper(const FSimWorld& World, FNpcId Fugitive)
+{
+	if (!SocietyOn(World)) { return FNpcId(); }
+	TArray<FNpcId> Mates;
+	SecretMatesOf(World, Fugitive, Mates);
+	if (Mates.Num() > 0) { return Mates[0]; }
+	for (const FSimMember& M : World.Members)
+	{
+		const FSimGroup* G = FindGroup(World, M.Group);
+		if (G && G->Kind == (uint8)EGroupKind::Secret && GetOpinion(World, M.Npc, Fugitive, World.Now) >= 20) { return M.Npc; }
+	}
+	return FNpcId();
+}
+
+FString GroupPast(const FSimWorld& World, const FSimGroup& G)
+{
+	static const TCHAR* Why[] = { TEXT("apres un hiver trop long"), TEXT("apres un incendie"), TEXT("pour enterrer leurs morts dignement"), TEXT("parce qu'un marchand les avait trompes"), TEXT("un soir de moisson"), TEXT("quand la riviere avait tout pris") };
+	const int32 Year = SimCalendar::ToDate((FSimTime)G.SinceDay * SimTime::Day).Year;
+	return FString::Printf(TEXT("%s, fondee en l'an %d %s"), GroupKindName((EGroupKind)G.Kind), Year, Why[SocDraw(World, 6, G.Id, (uint64)G.SinceDay, UE_ARRAY_COUNT(Why) - 1)]);
+}
+
+void SocietyVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!SocietyOn(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Society);
+	if (!World.bSocietySeeded)
+	{
+		if (!World.Cult.bSeeded && FaithRuled(World)) { return; }  // demain : la foi de chacun d'abord
+		World.bSocietySeeded = true;
+		SocSeed(World);
+	}
+	if (Date.DayOfMonth == 2) { SocMonth(World); }
+	if (SocToday(World) % 7 == 3) { SocVital(World); }
+	AssemblyVillageDay(World, Date);
+	BondageVillageDay(World, Date);
+}
+
+void SyncBands(FSimWorld& World)
+{
+	// Qui n'est plus au camp sort de la bande. Puis chacun entre dans celle de son camp, dans l'ordre des hors-la-loi.
+	TArray<FSimMember> Gone;
+	for (const FSimMember& M : World.Members)
+	{
+		const FSimGroup* G = FindGroup(World, M.Group);
+		if (!G || G->Kind != (uint8)EGroupKind::Band) { continue; }
+		const FSimOutlaw* O = FindOutlaw(World, M.Npc);
+		if (!O || !O->Camp.IsValid() || O->Camp != G->Place) { Gone.Add(M); }
+	}
+	for (const FSimMember& M : Gone) { LeaveGroup(World, M.Npc, M.Group); }
+	for (const FSimOutlaw& O : World.Outlaws)
+	{
+		if (!O.Camp.IsValid() || GroupOf(World, O.Npc, EGroupKind::Band) != 0) { continue; }
+		const FSimGroup* At = FindGroupAt(World, EGroupKind::Band, O.Camp);
+		const uint32 Id = At ? At->Id : AddGroup(World, NewGroupId(World), EGroupKind::Band, O.Npc, O.Camp).Id;
+		JoinGroup(World, O.Npc, Id);
+	}
+}
+
+void ResetSociety(FSimWorld& World)
+{
+	World.Groups.Empty(); World.Members.Empty(); World.LastGroup = 0; World.bSocietySeeded = false; World.JobEmptySince.Empty();
+	World.Assembly = FSimAssembly(); World.Bonds.Empty(); World.Ranks.Empty(); World.RankYear = 0;
+}
+
+void SerializeSocietyBlock(FArchive& Ar, FSimWorld& World)
+{
+	if (Ar.IsLoading()) { ResetSociety(World); }
+	SerializeGroupBlock(Ar, World);
+	SerializeAssembly(Ar, World.Assembly);
+	Ar << World.bSocietySeeded << World.JobEmptySince << World.Bonds << World.Ranks << World.RankYear;
+}
+
+int64 SocietyMoney(const FSimWorld& World) { return GroupMoney(World) + World.Assembly.WatchMoney + HiddenMoney(World); }
+bool ValidateSociety(const FSimWorld& World, FString& OutError) { return ValidateGroups(World, OutError) && ValidateAssembly(World, OutError) && ValidateBonds(World, OutError) && ValidateRanks(World, OutError); }
+FString DescribeSociety(const FSimWorld& World) { return DescribeGroups(World) + TEXT("\n") + DescribeAssembly(World) + TEXT("\n") + DescribeRanks(World) + TEXT("\n") + DescribeBondage(World); }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTalk.cpp` (modifié)

Leur importance et leur secret.

```diff
--- avant
+++ apres
@@ -70,4 +70,7 @@
 		{ TEXT("a change de foi"),            0,  200,  600,  1095, ESimValue::Count,  false, false, false },
 		{ TEXT("prie comme la loi le defend"), 0, 700,  500,   730, ESimValue::Count,  false, false, false },
+		{ TEXT("a vote contre le seigneur"),  0,  500,  500,   730, ESimValue::Count,  false, false, false },
+		{ TEXT("a fonde un groupe"),          0,  100,  350,   365, ESimValue::Count,  false, false, false },
+		{ TEXT("est d'une societe secrete"),  0, 1000,    0,  3650, ESimValue::Count,  false, false, false },
 	};
 	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTrade.cpp` (modifié)

La guilde donne son avis sur un atelier et surveille la qualité.

```diff
--- avant
+++ apres
@@ -142,5 +142,5 @@
 			if (Opinion != 0) { ++Asked; Liked += Opinion; }
 		}
-		if (Open >= T.MaxShopsPerJob || Workers < 2 * (Open + 1) || Liked < 0) { ++World.TradeStats.ShopsRefused; return false; }
+		if (Open >= T.MaxShopsPerJob || Workers < 2 * (Open + 1) || Liked < 0 || !GuildAllowsShop(World, R, *Job)) { ++World.TradeStats.ShopsRefused; return false; }
 
 		const FIntVector At = Home->PositionMeters;
@@ -527,5 +527,5 @@
 	const int32 Stuff = TrdDraw(World, 30, Shop.Id.Value, (uint64)(Today / 7), 2 * T.Stuff) - T.Stuff;   // le lot de la semaine
 	const int32 Luck = TrdDraw(World, 31, Shop.Id.Value, Piece, 2 * T.Luck) - T.Luck;
-	const EQuality Q = QualityFromNote(T, TradeSpeedOf(World, Maker) + Tool + Stuff + Luck);
+	const EQuality Q = QualityFromNote(T, TradeSpeedOf(World, Maker) + Tool + Stuff + Luck + GuildQualityPerMille(World, Maker) - TrdOne);   // phase 11C : la guilde surveille l'ouvrage
 	++World.TradeStats.Made[(int32)Q];
 	return Q;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

Aller à l'assemblée est un choix parmi d'autres.

```diff
--- avant
+++ apres
@@ -309,4 +309,5 @@
 	const bool bFaith = World.Faiths.Num() > 0 && FaithOn(World);
 	if (bFaith && !IsBedridden(World, R.Identity.Id)) { AddFaithOptions(World, R, Options); }
+	if (World.Assembly.Day != 0) { AddAssemblyOptions(World, R, Options); }   // phase 11C
 
 	// --- Ne rien faire : le plancher ---
@@ -328,5 +329,6 @@
 			return O.Option == EActivityOption::Craft || O.Option == EActivityOption::Field || O.Option == EActivityOption::Help
 				|| O.Option == EActivityOption::Cook || O.Option == EActivityOption::Carry || O.Option == EActivityOption::Trade
-				|| O.Option == EActivityOption::HireWait || O.Option == EActivityOption::Serve || O.Option == EActivityOption::School || O.Option == EActivityOption::Ceremony;
+				|| O.Option == EActivityOption::HireWait || O.Option == EActivityOption::Serve || O.Option == EActivityOption::School || O.Option == EActivityOption::Ceremony
+				|| O.Option == EActivityOption::Assembly;
 		});
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

La sauvegarde version 24.

```diff
--- avant
+++ apres
@@ -48,4 +48,5 @@
 		SimWorldFaith = 22,                                   // + la foi de chacun, le lieu sacre
 		SimWorldRealm = 23,                                   // + les pays, les lois, les cours
+		SimWorldSociety = 24,                                 // + les groupes, l'assemblee, les rangs, la servitude
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -223,4 +224,6 @@
 		HealthOnDeath(W, DeadId);
 		InjuryOnDeath(W, DeadId);
+		if (DeadId == W.Domain.Head && Cause == EChronicleType::Killing && SocietyOn(W)) { ++W.Assembly.Overthrows[(int32)EOverthrow::Murder]; W.Assembly.OverthrowDay = (int32)(W.Now / SimTime::Day); }
+		BondageOnDeath(W, DeadId);                                // phase 11C : un testament libere, ou un heritier reprend le contrat
 		FamilyOnDeath(W, DeadId, (uint8)Cause);                   // phase 8 : l'heritage, avant que la maison vide aille a la halle
 	}
@@ -335,4 +338,5 @@
 	{
 		CompactSocial(W);
+		RankNewYear(W);                                            // phase 11C : qui monte, qui tombe
 		FamilyNewYear(W);                                          // phase 8 : apprentis et valeurs, AVANT les embauches
 		AssignJobs(W, Rng);
@@ -414,4 +418,5 @@
 	World.FaithRules = Config.Faith;
 	World.RealmRules = Config.Realm;
+	World.Society = Config.Society;
 	if (!Config.Country.IsNone()) { World.Country = Config.Country; }
 	World.Schools = Config.Schools;
@@ -658,4 +663,5 @@
 		case ESimEventType::Ceremony:        ExecuteCeremony(World);                    break;
 		case ESimEventType::LawArrives:      ExecuteLawArrives(World);                  break;
+		case ESimEventType::Assembly:        ExecuteAssembly(World);                    break;
 		case ESimEventType::Brawl:           ExecuteBrawl(World, Event.Primary, Event.Secondary, FLocationId()); break;
 		default:                             checkNoEntry();                            break;
@@ -1047,5 +1053,5 @@
 	// --- Version 20 : la phase 10D. ---
 	if (Version >= SimWorldTowns) { SerializeTownBlock(Ar, World); SerializeJourneyBlock(Ar, World); SerializeAdventureBlock(Ar, World); }
-	else if (Ar.IsLoading()) { World.Towns.Empty(); World.Journeys.Empty(); World.PriceBeliefs.Empty(); World.SickWaits.Empty(); World.Adventurers.Empty(); World.Contracts.Empty(); World.Guild = FSimGuild(); }
+	else if (Ar.IsLoading()) { World.Towns.Empty(); World.Journeys.Empty(); World.PriceBeliefs.Empty(); World.SickWaits.Empty(); World.Adventurers.Empty(); World.Contracts.Empty(); World.Guild = FSimGuild(); ResetSociety(World); }
 
 	// --- Version 21 : la phase 10E. ---
@@ -1060,4 +1066,8 @@
 	if (Version >= SimWorldRealm) { SerializeRealmBlock(Ar, World); }
 	else if (Ar.IsLoading()) { World.Realm = FSimRealm(); }
+
+	// --- Version 24 : la phase 11C. Plus ancien : aucun groupe, puis les bandes d'apres les camps ; le village fonde les siens la nuit prochaine. ---
+	if (Version >= SimWorldSociety) { SerializeSocietyBlock(Ar, World); }
+	else if (Ar.IsLoading()) { SyncBands(World); }                // les groupes d'aventuriers viennent d'etre relus avec la version 20
 
 	if (Ar.IsLoading() && !Ar.IsError())
```

### `Source/VoxelAISimulationModule/Private/Test/SimBondTest.cpp` (modifié)

La foule d'une réunion se compte après le ménage de la nuit.

```diff
--- avant
+++ apres
@@ -191,6 +191,6 @@
 
 	// Les occupants inscrits : ceux qui n'y sont plus partent a la prochaine lecture du lieu, la liste ne grossit pas sans fin.
-	// Phase 11A : l'annee finit un soir de ceremonie, et la foule n'est effacee qu'a minuit. On compte donc le lendemain.
-	AdvanceSimTo(World, World.Now + SimTime::Day);
+	// Phases 11A a 11D : une ceremonie, une assemblee ou une fete laisse sa foule inscrite jusqu'au menage de trois heures. On compte donc juste apres.
+	AdvanceSimTo(World, World.Now + SimTime::Day + 4 * 3600);
 	int32 Alive = 0, Listed = 0;
 	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

La vieille sauvegarde reçoit le nouveau bloc ; le chagrin se mesure sur 143 veufs au lieu d'un.

```diff
--- avant
+++ apres
@@ -624,5 +624,52 @@
 	TestTrue(TEXT("B va sur la tombe"), GraveB > 0);
 	TestEqual(TEXT("C n'y va pas"), GraveC, 0);
-	TestTrue(TEXT("le chagrin freine le travail (B < C)"), WorkB < WorkC);
+	// L'effet sur le travail est reel, mais petit (3 a 4 % la premiere semaine) : sur un veuf ou sur huit, le hasard d'une journee pese davantage.
+	// Douze villages, douze veufs chacun, par quatre : les memes hommes avec et sans chagrin.
+	int32 Widowers = 0;
+	double HoursB = 0.0, HoursC = 0.0;
+	for (uint64 Seed = 80; Seed < 92; ++Seed)
+	{
+		TArray<FNpcId> Husbands;
+		{
+			FSimWorld P;
+			EmoTestMakeWorld(P, Seed, 30, true, 200);
+			AdvanceSimTo(P, P.Now + 10 * SimTime::Day);
+			for (const FNpcRecord& R : P.Population)
+			{
+				const FNpcRecord* S = R.State.Spouse.IsValid() ? P.FindNpc(R.State.Spouse) : nullptr;
+				if (Husbands.Num() < 12 && IsSimulatedNpc(R) && R.Identity.Sex == ENpcSex::Male && S && IsSimulatedNpc(*S) && S->State.Home == R.State.Home && R.GetAgeYears(P.Now) < 60) { Husbands.Add(R.Identity.Id); }
+			}
+		}
+		for (int32 First = 0; First < Husbands.Num(); First += 4)
+		{
+			for (int32 w = 0; w < 2; ++w)
+			{
+				FSimWorld W;
+				if (w == 0) { EmoTestMakeWorld(W, Seed, 30, true, 200); } else { EmoTestMakeWorld(W, Seed, 30, true, 200, NoDeathFeelings); }
+				AdvanceSimTo(W, W.Now + 10 * SimTime::Day);
+				W.bRecordActionLog = true;
+				for (int32 k = First; k < FMath::Min(First + 4, Husbands.Num()); ++k)
+				{
+					const FNpcRecord* H = W.FindNpc(Husbands[k]);
+					if (H && H->State.Spouse.IsValid()) { KillNpc(W, H->State.Spouse); }
+				}
+				AdvanceSimTo(W, W.Now + 7 * SimTime::Day);
+				for (int32 k = First; k < FMath::Min(First + 4, Husbands.Num()); ++k)
+				{
+					Widowers += w == 0 ? 1 : 0;
+					FSimTime Began = 0;
+					for (const FSimActionLogEntry& E : W.ActionLog)
+					{
+						if (E.Npc != Husbands[k]) { continue; }
+						if (Began != 0) { (w == 0 ? HoursB : HoursC) += (E.Time - Began) / 3600.0; Began = 0; }
+						if (E.Kind == ESimLogKind::Start && E.Activity == ENpcActivity::Work) { Began = E.Time; }
+					}
+				}
+			}
+		}
+	}
+	UE_LOG(LogTemp, Display, TEXT("GriefTwins : %d veufs, heures de travail la premiere semaine : avec emotions %.1f chacun, sans %.1f"), Widowers, HoursB / FMath::Max(1, Widowers), HoursC / FMath::Max(1, Widowers));
+	TestTrue(TEXT("assez de veufs"), Widowers >= 100);
+	TestTrue(TEXT("le chagrin freine le travail (B < C)"), HoursB < HoursC);
 	TestTrue(TEXT("le chagrin baisse avec le temps"), EmotionLevel(B, *B.FindNpc(Man), EEmotion::Grief) < B.Emotion.GriefSpouse / 2);
 	return true;
@@ -692,4 +739,5 @@
 	FSimWorld P6;
 	EmoTestMakeWorld(P6, 82, 20, false);
+	P6.Society.bEnabled = false;                                  // aucun groupe, donc aucune caisse, dans une partie de la phase 6
 	AdvanceSimTo(P6, P6.Now + 5 * SimTime::Day);
 	TArray<uint8> Bytes;
@@ -712,4 +760,5 @@
 		SerializeFaithBlock(Writer, P6);                          // la 11A
 		SerializeRealmBlock(Writer, P6);                          // la 11B
+		SerializeSocietyBlock(Writer, P6);                        // la 11C
 		Bytes.SetNum(Bytes.Num() - Tail.Num());
 	}
```

### `Source/VoxelAISimulationModule/Private/Test/SimFieldViewTest.cpp` (modifié)

L'avance de la vue se juge une fois l'arrondi de chaque séance retiré.

```diff
--- avant
+++ apres
@@ -67,5 +67,8 @@
 	TArray<FViewTestShown> Before, After;
 	int32 Backs = 0, Below = 0, Steps = 0, Versions = 0, WorkersSeen = 0, RowsDone = 0;
-	int64 MaxLead = 0, MaxIdleLead = 0;
+	int64 MaxLead = 0, MaxIdleLead = 0, MaxLeft = 0;
+	TMap<TPair<uint32, uint8>, TPair<uint8, int32>> Sessions;      // (champ, sole) -> (etape, seances finies depuis qu'elle a commence)
+	int32 Read = 0;
+	World.bRecordActionLog = true;
 	int32 IdleLeads = 0;
 	const FSimTime Slice = 10 * 60;
@@ -88,4 +91,11 @@
 			}
 		}
+		// Les seances finies pendant ce pas : chacune arrondit son travail au pour mille du dessous.
+		for (; Read < World.ActionLog.Num(); ++Read)
+		{
+			const FSimActionLogEntry& E = World.ActionLog[Read];
+			if (E.Kind != ESimLogKind::End || E.Activity != ENpcActivity::Work) { continue; }
+			for (int32 s = 0; s < FFarmRules::NumSoles; ++s) { ++Sessions.FindOrAdd({ E.Location.Value, (uint8)s }).Value; }
+		}
 		// Jamais en dessous de la vraie sole ; de combien la vue la devance.
 		for (int32 p = 0; p < View.Parcels.Num(); ++p)
@@ -102,4 +112,7 @@
 				const bool bBusy = View.Workers.ContainsByPredicate([&](const FSimFieldWorkerView& W) { return W.Place == View.Parcels[p].Place && W.Sole == s; });
 				(bBusy ? MaxLead : MaxIdleLead) = FMath::Max(bBusy ? MaxLead : MaxIdleLead, Shown - Real);
+				TPair<uint8, int32>& Since = Sessions.FindOrAdd({ View.Parcels[p].Place, (uint8)s });
+				if (Since.Key != (uint8)View.Parcels[p].Soles[s].Step) { Since = { (uint8)View.Parcels[p].Soles[s].Step, 0 }; }
+				if (!bBusy) { MaxLeft = FMath::Max(MaxLeft, Shown - Real - (int64)Since.Value * 1000); }
 				if (!bBusy && Shown - Real > 20000 && IdleLeads++ < 3)
 				{
@@ -120,5 +133,7 @@
 	TestTrue(TEXT("des sillons faits"), RowsDone > 0);
 	// Une seance prevue et finie fait le meme travail, aux arrondis pres : la vue ne devance la sole que des seances en cours.
-	TestTrue(TEXT("sans personne, la vue est la sole"), MaxIdleLead <= 20000);
+	// Une fois l'arrondi de chaque seance retire, il ne reste presque rien. Un journalier que l'on croyait muni de sa charrue laissait 40 pour mille.
+	AddInfo(FString::Printf(TEXT("une fois retire un pour mille par seance finie, il reste %.1f pour mille au pire"), MaxLeft / 1000.0));
+	TestTrue(TEXT("sans personne, la vue est la sole, a un arrondi par seance pres"), MaxLeft <= 5000 && MaxIdleLead <= 20000);
 	TestTrue(TEXT("la vue ne change pas a chaque pas"), Versions < Steps);
 	return true;
```

### `Source/VoxelAISimulationModule/Private/Test/SimJourneyTest.cpp` (modifié)

Le groupe d'un aventurier se lit au nouvel endroit.

```diff
--- avant
+++ apres
@@ -200,5 +200,11 @@
 	TestEqual(TEXT("aucun enfant"), Children, 0);
 	if (!TestTrue(TEXT("des adultes sans terre s'engagent"), Joined >= 2)) { return false; }
-	for (FSimAdventurer& A : World.Adventurers) { A.Group = World.Adventurers[0].Npc.Value; }
+	const uint32 OneGroup = World.Adventurers[0].Npc.Value;
+	AddGroup(World, OneGroup, EGroupKind::Adventurers, World.Adventurers[0].Npc, FLocationId());
+	for (const FSimAdventurer& A : World.Adventurers)
+	{
+		const uint32 Was = GroupOf(World, A.Npc, EGroupKind::Adventurers);
+		if (Was != OneGroup) { LeaveGroup(World, A.Npc, Was); JoinGroup(World, A.Npc, OneGroup); }
+	}
 
 	// Une lettre : payee en deux fois, portee pour de vrai sur la route.
```

### `Source/VoxelAISimulationModule/Private/Test/SimSocietyTest.cpp` (nouveau fichier)

Les essais de la 11C.

```diff
--- avant
+++ apres
@@ -0,0 +1,417 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimSociety.h"
+#include "Sim/SimTown.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 11C : les groupes, l'assemblee, les rangs, la servitude. Noms prefixes "SocTest".
+namespace
+{
+	/** Quatre pays identiques sauf le savoir et la tolerance : barbares ou non, a volonte. */
+	TSharedPtr<const FCountryBook> SocTestBook(bool bBarbarous)
+	{
+		TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
+		for (int32 k = 0; k < 4; ++k)
+		{
+			FCountryDef A;
+			A.Id = *FString::Printf(TEXT("Pays%d"), k); A.Name = A.Id.ToString();
+			A.Learning = A.Tolerance = bBarbarous ? 20 : 60;
+			A.Regime = (ERegime)k;
+			Book->List.Add(A);
+		}
+		return Book;
+	}
+
+	void SocTestWorld(FSimWorld& World, uint64 Seed, int32 Households, bool bBarbarous, bool bOn = true, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Countries = SocTestBook(bBarbarous);
+		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
+		Config.Society.bEnabled = bOn;
+		if (Tune) { Tune(Config); }
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	void SocTestDays(FSimWorld& World, int32 Days) { AdvanceSimTo(World, World.Now + (FSimTime)Days * SimTime::Day); }
+	void SocTestSave(const FSimWorld& World, TArray<uint8>& Out) { Out.Reset(); FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); }
+
+	bool SocTestOk(FAutomationTestBase& T, const FSimWorld& World)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		return T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
+	}
+
+	/** Des adultes de maisons differentes, ni nobles, ni en charge. */
+	void SocTestAdults(const FSimWorld& World, int32 Num, TArray<FNpcId>& Out)
+	{
+		TSet<uint32> Homes;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
+			if (Out.Num() >= Num || Age < 20 || Age > 50 || IsNoble(World, R) || Homes.Contains(R.State.Home.Value) || FindJourney(World, R.Identity.Id)) { continue; }
+			if (World.Offices.ContainsByPredicate([&R](const FSimOffice& O) { return O.Npc == R.Identity.Id; })) { continue; }
+			Homes.Add(R.State.Home.Value);
+			Out.Add(R.Identity.Id);
+		}
+	}
+}
+
+#define SOC_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Society." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+
+// Coupee, la phase ne laisse aucune trace : ni groupe fonde, ni assemblee, ni rang, ni lien.
+SOC_TEST(FSocTestOff, "OffIsPhase11B")
+bool FSocTestOff::RunTest(const FString&)
+{
+	FSimWorld World;
+	SocTestWorld(World, 5201, 60, true, false);
+	SocTestDays(World, 120);
+	for (const FSimGroup& G : World.Groups) { TestTrue(TEXT("seules les bandes et les aventuriers existent"), G.Kind == (uint8)EGroupKind::Band || G.Kind == (uint8)EGroupKind::Adventurers || G.Kind == (uint8)EGroupKind::AdventurerGuild); }
+	TestEqual(TEXT("aucune assemblee"), World.AssemblyStats.Held, 0);
+	TestEqual(TEXT("aucun rang"), World.Ranks.Num(), 0);
+	TestEqual(TEXT("aucun lien"), World.Bonds.Num(), 0);
+	return SocTestOk(*this, World);
+}
+
+// Les bandes sont dans la structure commune : un membre par hors-la-loi au camp, a chaque instant.
+SOC_TEST(FSocTestBands, "GroupsMatchOldBands")
+bool FSocTestBands::RunTest(const FString&)
+{
+	FSimWorld World;
+	SocTestWorld(World, 5202, 60, false, true, [](FSimWorldConfig& C) { C.Outlaw.StayBase = 5000; });   // ils restent au camp
+	SocTestDays(World, 3);
+	TArray<FNpcId> Who;
+	SocTestAdults(World, 5, Who);
+	if (!TestEqual(TEXT("cinq adultes"), Who.Num(), 5)) { return false; }
+	for (const FNpcId Id : Who) { BanishNpc(World, Id, false); }
+	int32 Camped = 0;
+	for (const FSimOutlaw& O : World.Outlaws) { Camped += O.Camp.IsValid() ? 1 : 0; }
+	if (!TestTrue(TEXT("il y a bien une bande a comparer"), Camped >= 2)) { return false; }
+	for (int32 Day = 0; Day < 90; ++Day)
+	{
+		SocTestDays(World, 1);
+		for (const FSimOutlaw& O : World.Outlaws)
+		{
+			const uint32 Id = GroupOf(World, O.Npc, EGroupKind::Band);
+			const FSimGroup* G = FindGroup(World, Id);
+			if (O.Camp.IsValid() ? !G || G->Place != O.Camp : Id != 0) { AddError(FString::Printf(TEXT("jour %d : %u et sa bande ne disent pas la meme chose"), Day, O.Npc.Value)); return false; }
+		}
+		if (!SocTestOk(*this, World)) { return false; }
+	}
+	return true;
+}
+
+// Plus un seul meunier, et une guilde qui ferme la porte : le seigneur passe outre.
+SOC_TEST(FSocTestVital, "VitalTradesSurvive")
+bool FSocTestVital::RunTest(const FString&)
+{
+	FSimWorld World;
+	SocTestWorld(World, 5203, 110, false);
+	SocTestDays(World, 5);
+	int32 Tried = 0;
+	for (int32 j = 0; j < World.Jobs.Num(); ++j)
+	{
+		if (!World.Jobs[j].bEssential) { continue; }
+		int32 Had = 0;
+		for (FNpcRecord& R : World.Population) { if (R.State.Job == World.Jobs[j].Id) { R.State.Job = FJobId(); ++Had; } }
+		Tried += Had > 0 ? 1 : 0;
+	}
+	if (!TestTrue(TEXT("il y avait des metiers vitaux a perdre"), Tried > 0)) { return false; }
+	SocTestDays(World, World.Society.Groups.VitalEmptyDays + 16);
+	for (int32 j = 0; j < World.Jobs.Num(); ++j)
+	{
+		if (!World.Jobs[j].bEssential || !IsJobOpen(World, j)) { continue; }
+		const bool bSomeone = World.Population.ContainsByPredicate([&World, j](const FNpcRecord& R) { return IsSimulatedNpc(R) && R.State.Job == World.Jobs[j].Id; });
+		TestTrue(FString::Printf(TEXT("quelqu'un est au metier %s"), *World.Jobs[j].Name), bSomeone);
+	}
+	AddInfo(World.GroupStats.Story);
+	return SocTestOk(*this, World);
+}
+
+// Douze membres, et chacun n'en connait que trois. Le lien va dans les deux sens pour ses voisins.
+SOC_TEST(FSocTestCell, "SecretCellKnowsThree")
+bool FSocTestCell::RunTest(const FString&)
+{
+	FSimWorld World;
+	SocTestWorld(World, 5204, 60, false);
+	SocTestDays(World, 3);
+	TArray<FNpcId> Who;
+	SocTestAdults(World, 12, Who);
+	if (!TestEqual(TEXT("douze adultes"), Who.Num(), 12)) { return false; }
+	const uint32 Id = NewGroupId(World);
+	AddGroup(World, Id, EGroupKind::Secret, Who[0], FLocationId());
+	for (const FNpcId N : Who) { JoinGroup(World, N, Id); }
+	for (const FNpcId N : Who)
+	{
+		TArray<FNpcId> Mates;
+		SecretMatesOf(World, N, Mates);
+		TestTrue(TEXT("au moins un, trois au plus"), Mates.Num() >= 1 && Mates.Num() <= 3);
+		TestFalse(TEXT("pas lui-meme"), Mates.Contains(N));
+		for (const FNpcId M : Mates) { TestTrue(TEXT("un vrai membre"), Who.Contains(M)); }
+	}
+	TArray<FNpcId> None;
+	SecretMatesOf(World, World.Domain.Head, None);
+	TestEqual(TEXT("celui qui n'en est pas n'apprend rien"), None.Num(), 0);
+	TestEqual(TEXT("aucun texte n'en parle"), FactDef(EFactType::JoinedSecret).Importance, (int16)0);
+	return SocTestOk(*this, World);
+}
+
+// Le vote pur : l'orateur convainc, la peur retient, l'egalite ne change rien.
+SOC_TEST(FSocTestVote, "VoteIsVisibleVote")
+bool FSocTestVote::RunTest(const FString&)
+{
+	const FAssemblyRules X;
+	FVoterView Shy;
+	Shy.Interest = 10; Shy.Courage = -100; Shy.bAgainstLord = true;
+	FVoterView Brave = Shy;
+	Brave.Courage = 100;
+	TestTrue(TEXT("le craintif ne vote pas contre le seigneur"), VoterStance(X, Shy, {}) <= 0);
+	TestTrue(TEXT("le brave si, avec le meme interet"), VoterStance(X, Brave, {}) > 0);
+	FVoterView Open;
+	Open.Interest = -5; Open.SpeakerOpinion = { 80 };
+	const FSpeakerView For[] = { { 80, 1 } }, Against[] = { { 80, -1 } };
+	TestTrue(TEXT("un ami eloquent le fait changer d'avis"), VoterStance(X, Open, {}) <= 0 && VoterStance(X, Open, For) > 0);
+	TestTrue(TEXT("le meme, dans l'autre sens, non"), VoterStance(X, Open, Against) < 0);
+	const FVoteResult R = HoldVote(X, { Shy, Brave }, {});
+	TestTrue(TEXT("un partout : rien ne change"), R.Yes == 1 && R.No == 1 && !R.Passed());
+	TestTrue(TEXT("chaque main est connue"), R.Hands.Num() == 2 && !R.Hands[0] && R.Hands[1]);
+
+	// Dans un vrai village : une plainte. Chaque main levee contre lui, le seigneur l'apprend.
+	FSimWorld World;
+	SocTestWorld(World, 5205, 80, false);
+	SocTestDays(World, 3);
+	const FNpcId Lord = World.Domain.Head;
+	for (const FNpcRecord& N : World.Population) { if (IsSimulatedNpc(N) && N.Identity.Id != Lord && N.GetAgeYears(World.Now) >= 18) { AddOpinion(World, N.Identity.Id, Lord, EOpinionReason::BadBoss, -80, 3650 * SimTime::Day); } }
+	int32 Held = 0;
+	for (int32 Day = 0; Day < 130 && World.AssemblyStats.AgainstLord == 0; ++Day) { SocTestDays(World, 1); Held = World.AssemblyStats.Held; }
+	AddInfo(World.AssemblyStats.Vote);
+	if (!TestTrue(TEXT("une assemblee a eu lieu"), Held > 0) || !TestTrue(TEXT("des mains contre le seigneur"), World.AssemblyStats.AgainstLord > 0)) { return false; }
+	int32 Knows = 0;
+	for (const FSimFact& F : FactsOf(World, Lord)) { Knows += F.Type == EFactType::VotedAgainst ? 1 : 0; }
+	TestTrue(TEXT("le seigneur en connait"), Knows > 0);
+	return SocTestOk(*this, World);
+}
+
+// Le meme village dans deux pays : le lien n'existe que dans l'un. Et si la loi change, tous sont libres le lendemain.
+SOC_TEST(FSocTestBarb, "BondOnlyBarbarous")
+bool FSocTestBarb::RunTest(const FString&)
+{
+	for (const bool bBarbarous : { false, true })
+	{
+		FSimWorld World;
+		SocTestWorld(World, 5206, 50, bBarbarous);
+		SocTestDays(World, 3);
+		TArray<FNpcId> Who;
+		SocTestAdults(World, 2, Who);
+		if (!TestEqual(TEXT("deux adultes"), Who.Num(), 2)) { return false; }
+		TestEqual(TEXT("lier quelqu'un"), BindPerson(World, Who[0], Who[1], EBondKind::Slave, EBondCause::Sentence), bBarbarous);
+		TestEqual(TEXT("le lien existe"), IsThrall(World, Who[0]), bBarbarous);
+		if (!bBarbarous) { continue; }
+		if (!SocTestOk(*this, World)) { return false; }
+		World.Realm.Here.Def.Learning = World.Realm.Here.Def.Tolerance = 60;
+		World.Realm.States[World.Realm.Mine].Def.Learning = World.Realm.States[World.Realm.Mine].Def.Tolerance = 60;
+		SocTestDays(World, 2);
+		TestFalse(TEXT("la loi a change : libre"), IsThrall(World, Who[0]));
+		if (!SocTestOk(*this, World)) { return false; }
+	}
+	return true;
+}
+
+// Une personne n'est ni une marchandise, ni une ligne de stock, ni de l'argent.
+SOC_TEST(FSocTestGood, "PersonIsNeverGood")
+bool FSocTestGood::RunTest(const FString&)
+{
+	FSimWorld World;
+	SocTestWorld(World, 5207, 50, true);
+	SocTestDays(World, 3);
+	TArray<FNpcId> Who;
+	SocTestAdults(World, 2, Who);
+	if (Who.Num() < 2) { return false; }
+	int32 Lines = 0;
+	for (const FSimLocation& L : World.Locations) { Lines += L.Stock.Num(); }
+	const int64 Money = TotalMoney(World);
+	const int32 Liked = GetOpinion(World, Who[0], Who[1], World.Now);
+	const int32 Goods = World.Ledger.Num();
+	TestTrue(TEXT("lie"), BindPerson(World, Who[0], Who[1], EBondKind::Slave, EBondCause::Debt));
+	int32 After = 0;
+	for (const FSimLocation& L : World.Locations) { After += L.Stock.Num(); }
+	TestEqual(TEXT("aucune ligne de stock"), After, Lines);
+	TestEqual(TEXT("aucune marchandise de plus"), World.Ledger.Num(), Goods);
+	TestEqual(TEXT("aucun denier de plus"), TotalMoney(World), Money);
+	TestTrue(TEXT("il a toujours sa maison et ses pensees"), World.FindNpc(Who[0])->State.Home.IsValid() && GetOpinion(World, Who[0], Who[1], World.Now) <= Liked - 40);
+	return SocTestOk(*this, World);
+}
+
+// Moins de seize ans : jamais, par aucune voie.
+SOC_TEST(FSocTestMinor, "MinorNeverTraded")
+bool FSocTestMinor::RunTest(const FString&)
+{
+	const FBondageRules X;
+	for (int32 Age = 0; Age < 16; ++Age) { FBindView V; V.PersonAge = Age; V.bBarbarous = true; TestFalse(FString::Printf(TEXT("%d ans"), Age), MayBind(X, V)); }
+	FSimWorld World;
+	SocTestWorld(World, 5208, 60, true);
+	SocTestDays(World, 3);
+	TArray<FNpcId> Who;
+	SocTestAdults(World, 1, Who);
+	int32 Minors = 0;
+	for (int32 i = 0; Who.Num() > 0 && i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) >= 16) { continue; }
+		++Minors;
+		for (int32 c = 0; c < (int32)EBondCause::Count; ++c) { TestFalse(TEXT("un enfant n'est jamais lie"), BindPerson(World, R.Identity.Id, Who[0], EBondKind::Slave, (EBondCause)c)); }
+	}
+	TestTrue(TEXT("il y avait des enfants"), Minors > 10);
+	return SocTestOk(*this, World);
+}
+
+// Ni l'ecole, ni la culture, ni le sexe n'entrent dans la regle : on change tout cela, la reponse reste la meme.
+SOC_TEST(FSocTestOrigin, "BondIgnoresOrigin")
+bool FSocTestOrigin::RunTest(const FString&)
+{
+	FSimWorld World;
+	SocTestWorld(World, 5209, 60, true);
+	SocTestDays(World, 3);
+	TArray<FNpcId> Who;
+	SocTestAdults(World, 21, Who);
+	if (!TestEqual(TEXT("vingt et une personnes"), Who.Num(), 21)) { return false; }
+	const FNpcId Holder = Who.Pop();
+	TSet<uint8> Schools, Sexes;
+	for (const FNpcId Id : Who)
+	{
+		const FSimFaith* F = FaithOf(World, *World.FindNpc(Id));
+		Schools.Add(F ? F->School : 0);
+		Sexes.Add((uint8)World.FindNpc(Id)->Identity.Sex);
+		TestTrue(TEXT("la meme reponse pour tous"), BindPerson(World, Id, Holder, EBondKind::Serf, EBondCause::Sentence));
+		TestEqual(TEXT("le meme prix pour tous"), FindBond(World, Id)->Ransom, FindBond(World, Who[0])->Ransom);
+	}
+	TestTrue(TEXT("ils etaient vraiment differents"), Schools.Num() >= 2 && Sexes.Num() >= 2);
+	return SocTestOk(*this, World);
+}
+
+// Fuir : la note suit le courage, l'espoir et l'aide. Et celui qui passe la frontiere est libre, avec les siens.
+SOC_TEST(FSocTestFlee, "FleeAcrossBorder")
+bool FSocTestFlee::RunTest(const FString&)
+{
+	FFleeView V;
+	V.Hope = 50;
+	const int32 Base = FleeNote(V);
+	V.Courage = 60;      TestTrue(TEXT("le courage pousse"), FleeNote(V) > Base);
+	V.bHelped = true;    const int32 Helped = FleeNote(V);
+	V.Family = 3;        TestTrue(TEXT("des enfants a emmener retiennent"), FleeNote(V) < Helped);
+
+	FSimWorld World;
+	SocTestWorld(World, 5210, 60, true, true, [](FSimWorldConfig& C) { C.Society.Bond.FleeFrom = -5000; C.Society.Bond.CaughtPerMille = -5000; C.Society.Bond.FreePerMille = 0; });
+	SocTestDays(World, 3);
+	TArray<FNpcId> Who;
+	SocTestAdults(World, 6, Who);
+	if (!TestEqual(TEXT("six adultes"), Who.Num(), 6)) { return false; }
+	const FNpcId Holder = Who.Pop();
+	for (const FNpcId Id : Who) { TestTrue(TEXT("lie"), BindPerson(World, Id, Holder, EBondKind::Slave, EBondCause::Debt)); }
+	SocTestDays(World, 45);
+	TestTrue(TEXT("quelqu'un a passe la frontiere"), World.BondStats.Out[(int32)EBondEnd::Fled] > 0);
+	AddInfo(World.BondStats.Escape);
+	for (const FNpcId Id : Who)
+	{
+		const FNpcRecord* R = World.FindNpc(Id);
+		if (!R || R->State.bPresent || !R->State.bAlive) { continue; }
+		TestFalse(TEXT("parti : plus aucun lien"), IsThrall(World, Id));
+		for (const FNpcRecord& C : World.Population) { TestFalse(TEXT("aucun enfant laisse derriere"), IsSimulatedNpc(C) && C.State.Home == R->State.Home && C.GetAgeYears(World.Now) < 16); }
+	}
+	return SocTestOk(*this, World);
+}
+
+// Une sauvegarde prise pendant l'assemblee, avec quelqu'un en fuite, continue exactement pareil.
+SOC_TEST(FSocTestSave, "SaveLoad")
+bool FSocTestSave::RunTest(const FString&)
+{
+	auto Tune = [](FSimWorldConfig& C) { C.Society.Bond.FleeFrom = -5000; C.Society.Bond.CaughtPerMille = -5000; C.Society.Bond.FreePerMille = 0; C.Society.Bond.FleeDays = 200; };
+	FSimWorld A;
+	SocTestWorld(A, 5211, 60, true, true, Tune);
+	SocTestDays(A, 1);                                            // lies avant le 3 du mois : le jour ou l'on tente de partir
+	TArray<FNpcId> Who;
+	SocTestAdults(A, 4, Who);
+	if (Who.Num() < 4) { return false; }
+	for (int32 k = 0; k < 3; ++k) { BindPerson(A, Who[k], Who[3], EBondKind::Slave, EBondCause::Debt); }
+	AdvanceSimTo(A, A.Now + 12 * 3600);                           // a midi : une assemblee dure de quinze a dix-sept heures
+	for (int32 Day = 0; Day < 130 && A.Assembly.Day == 0; ++Day) { SocTestDays(A, 1); }
+	if (!TestTrue(TEXT("une assemblee est annoncee"), A.Assembly.Day != 0)) { return false; }
+	AdvanceSimTo(A, (FSimTime)A.Assembly.Day * SimTime::Day + 16 * 3600);   // les gens sont sur la place, le vote n'a pas eu lieu
+	TestTrue(TEXT("une assemblee est en cours"), A.Assembly.Day != 0 && A.Assembly.Topic != 0);
+	TestTrue(TEXT("quelqu'un est en fuite"), A.Bonds.ContainsByPredicate([](const FSimBond& B) { return B.State == (uint8)EBondState::Fleeing; }));
+	TestTrue(TEXT("il y a des groupes"), A.Groups.Num() > 0);
+	// Une confrerie de ceux qui honorent plusieurs ecoles : ce rang n'a pas de fiche, et il se perdait au chargement.
+	const uint32 Many = NewGroupId(A);
+	AddGroup(A, Many, EGroupKind::Brotherhood, Who[0], FLocationId()).School = FaithSchool::Many;
+	for (int32 k = 0; k < 3; ++k) { JoinGroup(A, Who[k], Many); }
+	TArray<uint8> Bytes, Right;
+	SocTestSave(A, Bytes);
+	FSimWorld B;
+	SocTestWorld(B, 5211, 60, true, true, Tune);
+	FMemoryReader Reader(Bytes, true);
+	if (!TestTrue(TEXT("charger"), SerializeSimWorld(Reader, B))) { return false; }
+	SocTestSave(B, Right);
+	TestTrue(TEXT("relue puis resauvee : les memes octets"), Bytes == Right);
+	for (int32 g = 0; g < A.Groups.Num() && g < B.Groups.Num(); ++g) { TestTrue(TEXT("le meme groupe en memoire"), FMemory::Memcmp(&A.Groups[g], &B.Groups[g], sizeof(FSimGroup)) == 0); }
+	SocTestDays(A, 40);
+	SocTestDays(B, 40);
+	SocTestSave(A, Bytes);
+	SocTestSave(B, Right);
+	TestTrue(TEXT("quarante jours plus tard, les deux mondes sont identiques"), Bytes == Right);
+	return SocTestOk(*this, B);
+}
+
+// Toutes les portes d'entree et de sortie : la peine, la route, la paie, le rachat. Et ce que le joueur y perd.
+SOC_TEST(FSocTestDoors, "BondDoors")
+bool FSocTestDoors::RunTest(const FString&)
+{
+	for (const bool bBarbarous : { false, true })
+	{
+		FSimWorld World;
+		SocTestWorld(World, 5212, 60, bBarbarous, true, [](FSimWorldConfig& C) { C.Society.Bond.CapturePerMille = 1000; C.Society.Bond.FleeFrom = 9999; C.Society.Bond.FreePerMille = 0; });
+		SocTestDays(World, 3);
+		TArray<FNpcId> Who;
+		SocTestAdults(World, 4, Who);
+		if (!TestEqual(TEXT("quatre adultes"), Who.Num(), 4)) { return false; }
+		for (const FNpcRecord& R : World.Population) { if (FSimLocation* L = IsSimulatedNpc(R) ? SimStock::Find(World, R.State.Home) : nullptr) { World.InitialMoneyTotal += 20000; L->Money += 20000; } }
+		TestEqual(TEXT("vendu sur la route : dans un pays barbare seulement"), CaptureTraveller(World, Who[0], World.Eco.Hall) && IsThrall(World, Who[0]), bBarbarous);
+		if (!bBarbarous) { if (!SocTestOk(*this, World)) { return false; } continue; }
+		const FNpcRecord& T = *World.FindNpc(Who[0]);
+		TestTrue(TEXT("sa paie va chez un autre"), PaidTo(World, T) != T.State.Home);
+		TestTrue(TEXT("il peut ralentir"), ThrallWorkPerMille(World, T) < 1000 && ThrallWorkPerMille(World, T) >= 350);
+		TestFalse(TEXT("sa maison ne part pas a sa guise"), FamilyLeaves(World, T.State.Home));
+		if (!SocTestOk(*this, World)) { return false; }
+		TestTrue(TEXT("un numero inconnu ne fait rien"), PlayerRansoms(World, Who[1], Who[0], true) == EBondDeal::Unknown);   // un habitant n'est pas un joueur
+		TestTrue(TEXT("il est toujours lie"), IsThrall(World, Who[0]));
+	}
+	return true;
+}
+
+// Monter demande trois ans, une place et un accord. Tomber demande un an.
+SOC_TEST(FSocTestRank, "RiseSlowFallFast")
+bool FSocTestRank::RunTest(const FString&)
+{
+	const FRankRules X;
+	FRankView V;
+	V.bFreePlace = V.bAgreed = true;
+	V.Good = 2;           TestTrue(TEXT("deux ans : pas encore"), NextRank(X, V) == ERank::Common);
+	V.Good = 3;           TestTrue(TEXT("trois ans : il monte"), NextRank(X, V) == ERank::Notable);
+	V.bFreePlace = false; TestTrue(TEXT("aucune place : non"), NextRank(X, V) == ERank::Common);
+	V.bFreePlace = true; V.bAgreed = false; TestTrue(TEXT("aucun accord : non"), NextRank(X, V) == ERank::Common);
+	FRankView N;
+	N.Rank = ERank::Notable; N.Good = 10; N.Bad = 1;
+	TestTrue(TEXT("un an suffit pour tomber"), NextRank(X, N) == ERank::Common);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h` (modifié)

L'activité « assemblée ».

```diff
--- avant
+++ apres
@@ -121,4 +121,5 @@
 	Serve = 23,              // domestique, dans la maison de son patron (phase 10B)
 	Ceremony = 24,           // phase 11A : au lieu sacre, le jour de repos
+	Assembly = 25,           // phase 11C : sur la place, une fois par saison
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Des tirages à part pour la société.

```diff
--- avant
+++ apres
@@ -75,4 +75,5 @@
 	Faith = 36,              // phase 11A : les ecoles, la foi, le clerge
 	Realm = 37,              // phase 11B : les pays, les lois, les cours
+	Society = 38,            // phase 11C : les groupes, l'assemblee, les rangs, la servitude
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimAdventure.h` (modifié)

Le groupe d'un aventurier n'est plus écrit ici : c'est un groupe comme les autres.

```diff
--- avant
+++ apres
@@ -39,13 +39,12 @@
 };
 
-struct FSimAdventurer                    // World.Adventurers, tries par PNJ. 20 octets
+struct FSimAdventurer                    // World.Adventurers, tries par PNJ. 16 octets. Son groupe : World.Members
 {
 	FNpcId Npc;
-	uint32 Group = 0;                    // le numero de celui qui l'a formee
 	int32  SinceDay = 0;
 	int32  LastDay = 0;                  // son dernier contrat
 	uint16 Kept = 0, Failed = 0;
 };
-static_assert(sizeof(FSimAdventurer) == 20, "FSimAdventurer : 20 octets");
+static_assert(sizeof(FSimAdventurer) == 16, "FSimAdventurer : 16 octets");
 
 struct FSimContract                      // World.Contracts, par ordre d'arrivee
@@ -64,6 +63,5 @@
 	FName  Country;                      // aucun : pas de guilde
 	int32  Town = 0;                     // la grande ville ou est sa maison
-	int32  SinceDay = 0;
-	int64  Money = 0;                    // compte dans TotalMoney
+	int32  SinceDay = 0;                 // sa caisse : le groupe AdventurerGuild (SimGroup.h)
 	TArray<FName> Allies;                // vide jusqu'a la phase 14
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimAssembly.h` (nouveau fichier)

Les sujets, l'avis d'un foyer et le vote : deux fonctions pures.

```diff
--- avant
+++ apres
@@ -0,0 +1,114 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimPlaces.h"
+#include "Sim/SimMind.h"
+
+struct FSimWorld;
+struct FSimDate;
+
+// =====================================================================
+//  Phase 11C : le maire, l'assemblee, et les quatre facons de renverser un seigneur.
+//  Un foyer, une voix, portee par l'adulte present le plus age qui le veut. Femmes et hommes a egalite, partout.
+//  Cout : foyers x orateurs. Jamais foyers x foyers.
+// =====================================================================
+
+/** SAUVEGARDE : ajouter a la fin. Un sujet sans effet reel n'a pas sa place ici. */
+enum class ETopic : uint8
+{
+	None = 0,
+	Aid = 1,            // chacun donne un peu, les plus pauvres recoivent
+	Watch = 2,          // une garde payee par tous
+	Complaint = 3,      // une plainte au souverain, avec de vrais faits
+	Strangers = 4,      // accueillir, ou fermer la porte
+	// Les reparations manquent expres : la simulation ne connait aucun batiment abime, le vote n'aurait aucun effet.
+	Count
+};
+
+/** SAUVEGARDE. Ce que le souverain repond a une plainte. */
+enum class EVerdictOnLord : uint8 { None = 0, Supports = 1, Punishes = 2, Replaces = 3, SendsSoldiers = 4, Count };
+/** SAUVEGARDE. Par quelle voie un seigneur est tombe. */
+enum class EOverthrow : uint8 { None = 0, Complaint = 1, Strike = 2, Revolt = 3, Murder = 4, Count };
+
+struct FAssemblyRules
+{
+	int32 StartMinute = 15 * 60, EndMinute = 17 * 60;
+	int32 SpeakersMin = 3, SpeakersMax = 5;
+	int32 CrisisRestDays = 30;           // jamais deux assemblees de crise le meme mois
+	int32 InterestWeight = 5;
+	int32 FearOfLord = 120;              // au plus, pour qui n'a aucun courage
+	int32 DecisionDays = 365;            // une decision vaut un an, puis on en reparle
+	int32 MayorDays = 6 * 365;
+	int32 AidPerMille = 20, WatchPerMille = 10;   // de ce qui depasse la bourse ordinaire du foyer
+	// ---------- Renverser un seigneur : tres rare ----------
+	int32 AngerFrom = -25;               // opinion moyenne du village sur lui
+	int32 StrikeLeastPerMille = 350;     // des foyers qui versent un champart
+	int32 StrikeDays = 120;
+	int32 ComplaintRestDays = 3 * 365;
+	int32 OverthrowRestDays = 20 * 365;
+	int32 RevoltLeast = 25;              // personnes debout devant sa maison
+	int32 PlotPerMille = 4;              // par an, pour le plus en colere du village
+	int32 WatchExtra = 2;                // veilleurs de plus, quand le village les paie
+	int32 WelcomePerMille = 2500, ClosedPerMille = 200;   // familles qui s'installent, apres le vote
+};
+
+/** Un foyer qui vote. Rien d'autre du monde n'est lu : le meme tableau donne toujours le meme vote. */
+struct FVoterView
+{
+	int32 Interest = 0;                  // -100 a 100 : ce que SA maison y gagne
+	int32 School = 0;                    // -60 a 60 : ce que dit sa foi
+	int32 Courage = 0;                   // -100 a 100
+	bool  bAgainstLord = false;          // voter oui deplait au seigneur
+	TArray<int32, TInlineAllocator<5>> SpeakerOpinion;   // ce qu'il pense de chaque orateur, dans l'ordre
+};
+struct FSpeakerView { int32 Talent = 50; int32 Side = 1; };   // 0 a 100 ; +1 pour, -1 contre
+
+/** Avis = Interet x 5 + somme(Opinion x Talent x cote) / 100 + Ecole + PeurDuSeigneur. */
+VOXELAISIMULATIONMODULE_API int32 VoterStance(const FAssemblyRules& Rules, const FVoterView& Voter, TConstArrayView<FSpeakerView> Speakers);
+/** Vote a main levee. Avant les orateurs, chacun a un avis ; apres, il le revise UNE fois. A egalite, rien ne change : non. */
+struct FVoteResult { int32 Yes = 0, No = 0, Changed = 0; TArray<bool> Hands; bool Passed() const { return Yes > No; } };
+VOXELAISIMULATIONMODULE_API FVoteResult HoldVote(const FAssemblyRules& Rules, TConstArrayView<FVoterView> Voters, TConstArrayView<FSpeakerView> Speakers);
+
+/** SAUVEGARDE. L'etat de la vie publique du village. */
+struct FSimAssembly
+{
+	FNpcId Mayor;
+	int32  MayorDay = 0;
+	int32  Day = 0;                      // prochaine assemblee ; 0 : aucune
+	int32  LastDay = -100000, LastCrisis = -100000;
+	uint8  Topic = 0;                    // ETopic de celle qui vient, choisi quand on l'annonce
+	uint8  LastTopic = 0;
+	uint8  bPassed = 0, bCrisis = 0;
+	uint16 Yes = 0, No = 0;
+	int32  WatchUntil = 0, WelcomeUntil = 0, ClosedUntil = 0;
+	int64  WatchMoney = 0;               // la caisse du guet : elle compte dans l'argent du village
+	int32  ComplaintDay = -100000;       // la derniere plainte partie
+	int32  AnswerDay = 0;                // le jour ou la reponse arrive ; 0 : rien en route
+	int32  ComplaintWeight = 0;          // ce que la lettre raconte, 0 a 1000
+	int32  StrikeUntil = 0;
+	TArray<uint32> Strikers;             // maisons, triees
+	int32  OverthrowDay = -100000;
+	int32  Overthrows[(int32)EOverthrow::Count] = {};
+};
+struct FAssemblyStats                    // jamais sauvegarde
+{
+	int32 Held = 0, Passed = 0, Present = 0, Changed = 0, AgainstLord = 0, Complaints = 0, Strikes = 0, Revolts = 0;
+	int32 Topics[(int32)ETopic::Count] = {}, Answers[(int32)EVerdictOnLord::Count] = {};
+	int64 Aid = 0, WatchPaid = 0;
+	FString Vote, Fall;                  // des recits, pour le rapport
+};
+
+VOXELAISIMULATIONMODULE_API void AssemblyVillageDay(FSimWorld& World, const FSimDate& Date);
+VOXELAISIMULATIONMODULE_API void AddAssemblyOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
+VOXELAISIMULATIONMODULE_API void ExecuteAssembly(FSimWorld& World);
+/** Cette maison garde sa redevance. Lu a la moisson. */
+VOXELAISIMULATIONMODULE_API bool IsOnStrike(const FSimWorld& World, FLocationId Home);
+VOXELAISIMULATIONMODULE_API int32 WatchersTonight(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API int32 StrangersPerMille(const FSimWorld& World);
+/** Le seigneur tombe. Le successeur vient de WhoDecides ; il peut etre pire. */
+VOXELAISIMULATIONMODULE_API bool OverthrowLord(FSimWorld& World, EOverthrow How);
+VOXELAISIMULATIONMODULE_API const TCHAR* TopicName(ETopic Topic);
+VOXELAISIMULATIONMODULE_API FString DescribeAssembly(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void SerializeAssembly(FArchive& Ar, FSimAssembly& A);
+VOXELAISIMULATIONMODULE_API bool ValidateAssembly(const FSimWorld& World, FString& OutError);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimBondage.h` (nouveau fichier)

Ce que la servitude permet et interdit. `MayBind` est la seule porte.

```diff
--- avant
+++ apres
@@ -0,0 +1,96 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+struct FSimDate;
+
+// =====================================================================
+//  Phase 11C : la servitude, dans les pays barbares seulement. Un systeme injuste, vecu par des personnes.
+//
+//  Une personne n'est JAMAIS un bien : ni Goods, ni Stock, ni Ledger. Le lien est un contrat entre deux personnes.
+//  Moins de 16 ans : jamais lie, vendu, capture, puni, ni separe du parent qui l'eleve. Il n'a pas de ligne ici.
+//  Le statut ne depend ni d'une ecole, ni d'un peuple, ni d'une apparence, ni d'un sexe : MayBind ne les recoit pas.
+//  Aucune obeissance automatique : travailler est une option, refuser en est une autre.
+// =====================================================================
+
+/** SAUVEGARDE. */
+enum class EBondKind : uint8 { None = 0, Serf = 1, Slave = 2, Count };
+enum class EBondState : uint8 { Held = 0, Fleeing = 1, Count };
+/** SAUVEGARDE. Comment on y tombe. */
+enum class EBondCause : uint8 { Sentence = 0, Debt = 1, Capture = 2, ComingOfAge = 3, Count };
+/** SAUVEGARDE. Comment on en sort. */
+enum class EBondEnd : uint8 { Fled = 0, Ransom = 1, Freed = 2, Will = 3, LawChanged = 4, Death = 5, Count };
+
+struct FSimBond
+{
+	FNpcId Person;
+	FNpcId Holder;                       // servage : le seigneur de la terre, quel qu'il soit
+	int32  SinceDay = 0;
+	int32  Ransom = 0;                   // ce qu'il faut pour se racheter, en deniers
+	uint8  Kind = 0;
+	uint8  State = 0;
+	uint16 Hidden = 0;                   // son pecule cache. Seuls lui et les essais le lisent
+};
+static_assert(sizeof(FSimBond) == 20, "FSimBond : 20 octets");
+
+struct FBondageRules
+{
+	bool  bEnabled = true;
+	bool  bPlayerCanHoldBond = true;     // un serveur peut le couper
+	int32 AdultYears = 16;
+	int32 DebtDays = 400;                // journees dues : le dernier recours
+	int32 RansomDays = 500;              // journees de travail
+	int32 FleeFrom = 560;                // la note qu'il faut pour partir
+	int32 FleeDays = 4;                  // jusqu'a la frontiere
+	int32 CaughtPerMille = 450;
+	int32 HelpedLess = 250;              // de moins, quand une societe secrete l'aide
+	int32 CapturePerMille = 250;         // une bande qui a gagne prend aussi le voyageur
+	int32 FreePerMille = 12;             // par mois, pour qui a de l'honneur et de l'affection
+	int32 HolderOpinion = -60;           // ce que presque tous pensent d'un joueur qui en tient un, ailleurs
+};
+
+struct FBondStats                        // jamais sauvegarde
+{
+	int32 Fell[(int32)EBondCause::Count] = {}, Out[(int32)EBondEnd::Count] = {};
+	int64 Kept = 0, Upkeep = 0;          // salaires pris par celui qui tient, entretien rendu
+	int32 Tried = 0, Caught = 0, Helped = 0, Slowed = 0, Refused = 0;
+	FString Escape, Taken;               // des recits, pour le rapport
+};
+
+/** LA regle. Tout lien passe par la, sans exception. Ne recoit expres ni ecole, ni origine, ni sexe. */
+struct FBindView { int32 PersonAge = 0; bool bBarbarous = false; bool bSelf = false; bool bAlreadyBound = false; bool bPersonIsPlayer = false; };
+VOXELAISIMULATIONMODULE_API bool MayBind(const FBondageRules& Rules, const FBindView& View);
+
+/** L'envie de partir, sans le monde autour : peur de la peine contre espoir de reussir. */
+struct FFleeView { int32 Courage = 0; int32 Harshness = 0; int32 Family = 0; int32 Hope = 0; bool bHelped = false; int32 Years = 0; };
+VOXELAISIMULATIONMODULE_API int32 FleeNote(const FFleeView& View);
+
+VOXELAISIMULATIONMODULE_API bool BondageAllowed(const FSimWorld& World);                     // ce pays l'autorise
+VOXELAISIMULATIONMODULE_API const FSimBond* FindBond(const FSimWorld& World, FNpcId Person);
+VOXELAISIMULATIONMODULE_API bool IsThrall(const FSimWorld& World, FNpcId Person);
+VOXELAISIMULATIONMODULE_API bool BindPerson(FSimWorld& World, FNpcId Person, FNpcId Holder, EBondKind Kind, EBondCause Cause);
+VOXELAISIMULATIONMODULE_API bool FreePerson(FSimWorld& World, FNpcId Person, EBondEnd How);
+/** Ce qu'il donne vraiment au travail impose, pour mille. Il peut ralentir ; personne ne l'en empeche tout a fait. */
+VOXELAISIMULATIONMODULE_API int32 ThrallWorkPerMille(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API void BondageVillageDay(FSimWorld& World, const FSimDate& Date);
+/** Le detenteur est mort : son testament libere, ou l'heritier reprend le contrat. */
+VOXELAISIMULATIONMODULE_API void BondageOnDeath(FSimWorld& World, FNpcId Dead);
+/** Ou va sa paie. Un esclave ne touche rien : elle va chez celui qui le tient. */
+VOXELAISIMULATIONMODULE_API FLocationId PaidTo(const FSimWorld& World, const FNpcRecord& Worker);
+/** Un serf se marie : il faut un accord, et l'accord se paie. */
+VOXELAISIMULATIONMODULE_API void BondOnMarriage(FSimWorld& World, FNpcId Person);
+/** Une bande tient un voyageur vaincu. Ailleurs que dans un pays barbare, personne n'achete : ils le laissent. */
+VOXELAISIMULATIONMODULE_API bool CaptureTraveller(FSimWorld& World, FNpcId Traveller, FLocationId Camp);
+
+/** Le joueur. Le serveur decide de tout ; le client ne donne que des numeros. */
+enum class EBondDeal : uint8 { Done = 0, Unknown = 1, NoMoney = 2, Refused = 3, Crime = 4, Count };
+/** Racheter pour liberer (bFree), ou tenir soi-meme. Tenir : adulte, pays barbare, et si le serveur le permet. */
+VOXELAISIMULATIONMODULE_API EBondDeal PlayerRansoms(FSimWorld& World, FNpcId Player, FNpcId Person, bool bFree);
+/** L'aider a fuir cette nuit. Il refuse s'il a trop peur : c'est sa decision. */
+VOXELAISIMULATIONMODULE_API EBondDeal PlayerHelpsFlee(FSimWorld& World, FNpcId Player, FNpcId Person);
+VOXELAISIMULATIONMODULE_API int64 HiddenMoney(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateBonds(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeBondage(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBond& B);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCouple.h` (modifié)

L'ancienne liste des autorités disparaît : le tableau de la 11B la remplace.

```diff
--- avant
+++ apres
@@ -63,5 +63,4 @@
 enum class ECoupleOption : uint8 { GiveUp = 0, Wait = 1, Insist = 2, Defy = 3, Count };
 enum class EStrainStage : uint8 { Strained = 0, Left = 1, Asked = 2, Count };
-enum class EAuthority : uint8 { Mayor = 0, Church = 1, Count };                             // l'eglise : phase 11
 
 // Trie par A. A est celui qui a commence. Une personne n'est que dans une seule ligne.
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

L'événement « assemblée ».

```diff
--- avant
+++ apres
@@ -25,4 +25,5 @@
 	Ceremony    = 16,      // phase 11A : la fin de la ceremonie, une fois par semaine. Aucun personnage.
 	LawArrives  = 17,      // phase 11B : un messager arrive de la capitale. Aucun personnage.
+	Assembly    = 18,      // phase 11C : la fin de l'assemblee, le vote. Aucun personnage.
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimGroup.h` (nouveau fichier)

La donnée commune à tous les groupes, et la table qui relie une personne à ses groupes.

```diff
--- avant
+++ apres
@@ -0,0 +1,97 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+struct FSimDate;
+
+// =====================================================================
+//  Les groupes (phase 11C) : une seule donnee pour tous.
+//
+//  La guilde de metier, la confrerie, l'ecole de pensee, la societe secrete, la bande, le groupe d'aventuriers et leur guilde,
+//  la compagnie de batisseurs : un FSimGroup et des FSimMember. Les bandes (phase 9) et les aventuriers (phase 10) ont ete DEPLACES ici :
+//  deux systemes de groupe finiraient par se contredire.
+//  Un groupe n'oblige personne : il apporte quelque chose, il coute quelque chose, et chacun reste tant qu'il y gagne.
+// =====================================================================
+enum class EGroupKind : uint8                // SAUVEGARDE : on ajoute a la fin
+{
+	Craft = 0,                               // guilde de metier. FSimGroup::School : le rang du metier
+	Brotherhood = 1,                         // confrerie d'une ecole
+	School = 2,                              // un maitre, une discipline
+	Secret = 3,                              // connue de ses seuls membres
+	Band = 4,                                // hors-la-loi : Place est leur camp
+	Adventurers = 5,                         // Id : le NpcId de celui qui l'a forme
+	AdventurerGuild = 6,                     // aucun membre ecrit : ils le sont tous
+	Builders = 7,                            // vont de chantier en chantier
+	Count
+};
+enum class EGroupRole : uint8 { Member = 0, Head = 1, Pupil = 2, Count };
+
+struct FSimGroup                             // World.Groups, tries par Id
+{
+	uint32      Id = 0;
+	FNpcId      Head;
+	FLocationId Place;
+	int32       Money = 0;                   // compte dans TotalMoney
+	int32       SinceDay = 0;
+	uint8       Kind = 0;
+	uint8       School = 0;                  // ecole de la phase 11A, ou metier pour une guilde ; 0 : aucun
+	uint16      Members = 0;                 // derive de World.Members, tenu par JoinGroup et LeaveGroup
+};
+static_assert(sizeof(FSimGroup) == 24, "FSimGroup : 24 octets");
+
+struct FSimMember                            // World.Members, tries par personne puis par groupe
+{
+	FNpcId Npc;
+	uint32 Group = 0;
+	int32  SinceDay = 0;
+	uint8  Role = 0;
+	uint8  Loyalty = 50;                     // 0 a 100
+	uint16 Pad = 0;
+};
+static_assert(sizeof(FSimMember) == 16, "FSimMember : 16 octets");
+
+struct FGroupRules
+{
+	int32 MaxPerNpc = 3;                     // [D]
+	int32 LeastToFound = 3;
+	int32 SeedMin = 3, SeedMax = 6;          // au depart, dans chaque village
+	int32 FoundPerMille = 25;                // par mois, pour celui qui en aurait le caractere
+	int32 LeaveBelow = 20;                   // de loyaute
+	int32 DuesPerMille = 10;                 // par mois, de ce qui depasse la bourse ordinaire
+	int32 SickHelpDays = 10;                 // journees de travail versees a un membre couche
+	int32 QualityBonus = 60;                 // pour mille, pour l'ouvrage d'un membre d'une guilde
+	int32 PriceFloorPerMille = 950;          // du prix ordinaire : un membre ne vend pas moins cher
+	int32 VitalEmptyDays = 60;               // un metier vital sans personne : le seigneur passe outre
+	int32 CellKnows = 3;                     // [D] un membre d'une societe secrete en connait trois au plus
+};
+
+struct FGroupStats                           // jamais sauvegarde
+{
+	int32 Founded[(int32)EGroupKind::Count] = {}, Ended[(int32)EGroupKind::Count] = {};
+	int32 Joined = 0, Left = 0, Refused = 0, Overruled = 0, Betrayed = 0, HelpedFlee = 0, Conflicts = 0;
+	int64 Dues = 0, Helped = 0;
+	FString Story, Conflict;
+};
+
+VOXELAISIMULATIONMODULE_API const TCHAR* GroupKindName(EGroupKind Kind);
+VOXELAISIMULATIONMODULE_API FSimGroup* FindGroup(FSimWorld& World, uint32 Id);
+VOXELAISIMULATIONMODULE_API const FSimGroup* FindGroup(const FSimWorld& World, uint32 Id);
+/** Le groupe de cette sorte qui se tient a cet endroit (une bande et son camp). */
+VOXELAISIMULATIONMODULE_API const FSimGroup* FindGroupAt(const FSimWorld& World, EGroupKind Kind, FLocationId Place);
+VOXELAISIMULATIONMODULE_API const FSimGroup* FindGroupOfKind(const FSimWorld& World, EGroupKind Kind);
+/** Les lignes de cette personne : une recherche, jamais un parcours. */
+VOXELAISIMULATIONMODULE_API TArrayView<const FSimMember> MembershipsOf(const FSimWorld& World, FNpcId Npc);
+/** 0 : il n'est dans aucun groupe de cette sorte. */
+VOXELAISIMULATIONMODULE_API uint32 GroupOf(const FSimWorld& World, FNpcId Npc, EGroupKind Kind);
+VOXELAISIMULATIONMODULE_API void MembersOf(const FSimWorld& World, uint32 Group, TArray<FNpcId>& Out);   // par numero croissant
+VOXELAISIMULATIONMODULE_API uint32 NewGroupId(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FSimGroup& AddGroup(FSimWorld& World, uint32 Id, EGroupKind Kind, FNpcId Head, FLocationId Place);
+VOXELAISIMULATIONMODULE_API bool JoinGroup(FSimWorld& World, FNpcId Npc, uint32 Group, EGroupRole Role = EGroupRole::Member, int32 Loyalty = 50);
+/** Le dernier parti ferme la porte : un groupe sans membre disparait, son argent va au dernier. */
+VOXELAISIMULATIONMODULE_API void LeaveGroup(FSimWorld& World, FNpcId Npc, uint32 Group);
+VOXELAISIMULATIONMODULE_API int64 GroupMoney(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void SerializeGroupBlock(FArchive& Ar, FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateGroups(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeGroups(const FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimJustice.h` (modifié)

Une peine de plus.

```diff
--- avant
+++ apres
@@ -25,5 +25,5 @@
 enum class ECaseStage : uint8 { Inquiry = 0, Pressure = 1, Duel = 2, Closed = 3, Count };
 enum class EVerdict : uint8 { Open = 0, Guilty = 1, Freed = 2, Unsolved = 3, Count };
-enum class ESentence : uint8 { None = 0, Restore = 1, Fine = 2, Pillory = 3, Jail = 4, Banish = 5, Death = 6, Custody = 7, Asylum = 8, Warning = 9, Penance = 10, Count };
+enum class ESentence : uint8 { None = 0, Restore = 1, Fine = 2, Pillory = 3, Jail = 4, Banish = 5, Death = 6, Custody = 7, Asylum = 8, Warning = 9, Penance = 10, Bondage = 11, Count };
 enum class EDepositionKind : uint8 { Direct = 0, Hearsay = 1, Clue = 2, KnownConflict = 3, Alibi = 4, NamedByAccused = 5, Confession = 6, Denial = 7, Bribe = 8, Count };
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimLord.h` (modifié)

Remplacer un seigneur.

```diff
--- avant
+++ apres
@@ -88,4 +88,6 @@
 /** Cree la maison noble (elle est deja dans la population), la grange et la charrette. Les nouveaux lieux vont A LA FIN. */
 VOXELAISIMULATIONMODULE_API void EnsureLord(FSimWorld& World, FLocationId NobleHome);
+/** Un autre prend sa place, avec sa maison. Invalide : la succession ordinaire, sans le sortant. */
+VOXELAISIMULATIONMODULE_API bool ReplaceLord(FSimWorld& World, FNpcId Next);
 VOXELAISIMULATIONMODULE_API bool IsNoble(const FSimWorld& World, const FNpcRecord& Record);
 VOXELAISIMULATIONMODULE_API void LordVillageDay(FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h` (modifié)

L'option « assemblée ».

```diff
--- avant
+++ apres
@@ -39,4 +39,5 @@
 	School,                                     // phase 10C
 	Ceremony,                                   // phase 11A
+	Assembly,                                   // phase 11C
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimRank.h` (nouveau fichier)

Cinq places, et la fonction pure qui dit la prochaine.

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
+struct FSimDate;
+
+// Phase 11C : cinq places. Monter demande trois ans, une place libre et un accord. Tomber demande un an.
+// Le mariage n'eleve pas. Une seule ligne par personne qui n'est PAS du commun : les autres n'en ont pas.
+
+/** SAUVEGARDE. Common n'est jamais ecrit. */
+enum class ERank : uint8 { Destitute = 0, Common = 1, Notable = 2, Ruling = 3, Sovereign = 4, Count };
+/** SAUVEGARDE. */
+enum class ERankPath : uint8 { None = 0, Fortune = 1, Merit = 2, Service = 3, Birth = 4, Count };   // Service : clerge ou armee
+enum class EFallCause : uint8 { None = 0, Debt = 1, Sentence = 2, Ruin = 3, Disgrace = 4, NoInheritance = 5, Count };
+
+struct FSimRank
+{
+	FNpcId Npc;
+	int32  SinceDay = 0;
+	uint8  Rank = (uint8)ERank::Common;
+	uint8  Path = 0;
+	uint8  Good = 0;                     // annees de suite ou il a eu les moyens
+	uint8  Bad = 0;                      // annees de suite ou il ne les a plus
+};
+static_assert(sizeof(FSimRank) == 12, "FSimRank : 12 octets");
+
+struct FRankRules
+{
+	int32 NotablePerMille = 80;          // des adultes : les places
+	int32 RiseYears = 3, FallYears = 1;
+	int32 RichTimes = 6;                 // tant de fois la bourse ordinaire (4 au depart : trop de montees sur un siecle)
+	int32 PoorPerMille = 100;            // en dessous de cette part de la bourse : sans rien
+	int32 PoorFoodDays = 30;             // et moins de vivres que cela, et pas de terre
+	int32 RuinFoodDays = 30;             // un notable est ruine sans argent NI reserves : une bourse vide apres un achat n'est pas une ruine
+	int32 YoungestAt = 25;               // les cadets sans heritage glissent d'une place
+	int32 Scorn = -15, ScornDays = 3650; // le mepris des anciens notables
+};
+
+struct FRankStats { int32 Rises = 0, Falls = 0, Born = 0, Died = 0, NotableFallBy[(int32)EFallCause::Count] = {}; int32 FallBy[(int32)EFallCause::Count] = {}; int64 CommonYears = 0, NotableYears = 0; FString Rise, Fall; };
+
+/** Ce qu'il en est cette annee. Une fonction pure : trois ans de moyens pour monter, un an sans pour tomber. */
+struct FRankView { ERank Rank = ERank::Common; int32 Good = 0, Bad = 0; bool bFreePlace = false, bAgreed = false; };
+VOXELAISIMULATIONMODULE_API ERank NextRank(const FRankRules& Rules, const FRankView& View);
+
+VOXELAISIMULATIONMODULE_API ERank RankOf(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API void RankNewYear(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const TCHAR* RankName(const FSimWorld& World, ERank Rank);
+VOXELAISIMULATIONMODULE_API FString DescribeRanks(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateRanks(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimRank& R);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimRealm.h` (modifié)

Une lettre de plus : la plainte.

```diff
--- avant
+++ apres
@@ -56,5 +56,5 @@
 
 // Ce qui part du village vers la capitale. Lu quand il arrive, jamais avant.
-enum class EMail : uint8 { Tax = 0, Riot = 1, Hunger = 2, Disobeyed = 3, Count };
+enum class EMail : uint8 { Tax = 0, Riot = 1, Hunger = 2, Disobeyed = 3, Complaint = 4, Count };
 struct FSimMail
 {
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSociety.h` (nouveau fichier)

Les réglages de la phase et ce qu'un groupe vaut pour quelqu'un.

```diff
--- avant
+++ apres
@@ -0,0 +1,59 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Sim/SimGroup.h"
+#include "Sim/SimAssembly.h"
+#include "Sim/SimBondage.h"
+#include "Sim/SimRank.h"
+#include "Sim/SimPlaces.h"
+
+struct FSimWorld;
+struct FSimDate;
+
+// Phase 11C : ce que font les groupes. La donnee est dans SimGroup.h, l'assemblee dans SimAssembly.h.
+
+struct FSocietyRules
+{
+	bool           bEnabled = true;      // coupe : exactement la phase 11B
+	FGroupRules    Groups;
+	FAssemblyRules Assembly;
+	FRankRules     Rank;
+	FBondageRules     Bond;
+};
+
+/** Ce que ce groupe vaut pour lui, sans le monde autour. Au-dessus de 0 : il y gagne. */
+struct FGroupGainView
+{
+	EGroupKind Kind = EGroupKind::Craft;
+	bool  bFits = false;                 // meme metier, meme ecole, meme secret
+	int32 Members = 0;
+	int32 LikesHead = 0;                 // -100 a 100
+	int32 Dues = 0;                      // ce qu'il paie, pour mille de sa bourse ordinaire
+	int32 Faith = 50, Curiosity = 0, Discipline = 0, Courage = 0, Sociability = 0;
+	bool  bNeedsIt = false;              // il se cache, on le tient, ou il est pauvre
+};
+VOXELAISIMULATIONMODULE_API int32 GroupGain(const FGroupGainView& View);
+VOXELAISIMULATIONMODULE_API int32 GroupGainOf(const FSimWorld& World, const FNpcRecord& Record, const FSimGroup& Group);
+
+VOXELAISIMULATIONMODULE_API bool SocietyOn(const FSimWorld& World);
+/** Les bandes suivent les camps des hors-la-loi. A appeler des qu'un camp change ; vrai meme si la phase est coupee. */
+VOXELAISIMULATIONMODULE_API void SyncBands(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void SerializeSocietyBlock(FArchive& Ar, FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void ResetSociety(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API int64 SocietyMoney(const FSimWorld& World);      // caisses des groupes, guet, pecules
+VOXELAISIMULATIONMODULE_API bool ValidateSociety(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeSociety(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void SocietyVillageDay(FSimWorld& World, const FSimDate& Date);
+/** Deux personnes viennent de se parler : l'une pense peut-etre a fonder quelque chose, ou invite l'autre. */
+VOXELAISIMULATIONMODULE_API void SocietyMeeting(FSimWorld& World, FNpcId A, FNpcId B);
+/** La guilde de ce metier donne son avis sur un nouvel atelier. Vrai aussi quand elle n'existe pas. */
+VOXELAISIMULATIONMODULE_API bool GuildAllowsShop(FSimWorld& World, const FNpcRecord& Who, const FSimJobDef& Job);
+/** Ce qu'un membre ajoute a la qualite de son ouvrage, et le prix sous lequel il ne vend pas. */
+VOXELAISIMULATIONMODULE_API int32 GuildQualityPerMille(const FSimWorld& World, const FNpcRecord& Who);
+VOXELAISIMULATIONMODULE_API int32 GuildFloorPerMille(const FSimWorld& World, const FNpcRecord& Seller);
+/** Les personnes que celui-ci connait dans sa societe secrete : trois au plus, toujours les memes. */
+VOXELAISIMULATIONMODULE_API void SecretMatesOf(const FSimWorld& World, FNpcId Npc, TArray<FNpcId>& Out);
+/** Un membre d'une societe secrete peut aider cette maison a passer la frontiere. Invalide : personne. */
+VOXELAISIMULATIONMODULE_API FNpcId SecretHelper(const FSimWorld& World, FNpcId Fugitive);
+/** L'origine du groupe, racontee : le fondateur, l'annee, la raison. Toujours la meme pour le meme groupe. */
+VOXELAISIMULATIONMODULE_API FString GroupPast(const FSimWorld& World, const FSimGroup& Group);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTalk.h` (modifié)

Trois faits de plus.

```diff
--- avant
+++ apres
@@ -68,4 +68,7 @@
 	ChangedFaith = 47,        // Object : 0
 	Heresy = 48,              // phase 11B. Object : celui qui s'en plaint
+	VotedAgainst = 49,        // phase 11C. Object : le seigneur
+	JoinedGroup = 50,         // Object : le groupe
+	JoinedSecret = 51,        // Object : le groupe. Connu des seuls membres
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les données de la phase dans le monde.

```diff
--- avant
+++ apres
@@ -42,4 +42,5 @@
 #include "Sim/SimFaith.h"
 #include "Sim/SimRealm.h"
+#include "Sim/SimSociety.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -102,4 +103,5 @@
 	FFaithRules        Faith;
 	FRealmRules        Realm;                   // phase 11B
+	FSocietyRules      Society;                 // phase 11C
 	FName              Country;                 // vide : celui de la carte. Les bancs et les essais en choisissent un
 	TSharedPtr<const FSchoolBook> Schools;      // phase 11A. Nul : le fichier livre
@@ -193,4 +195,5 @@
 	FFaithRules          FaithRules;
 	FRealmRules          RealmRules;
+	FSocietyRules        Society;
 	TSharedPtr<const FSchoolBook> Schools;    // phase 11A : les ecoles ; une sauvegarde les ecrit par leur nom
 	TArray<FTownSeed>    TownSeeds;                 // configuration, jamais sauvegarde : ne sert qu'une fois
@@ -372,4 +375,13 @@
 	TArray<FSimExplanation>      Explanations;      // phase 11A : les derniers malheurs, expliques. Sauvegarde, borne
 	FSimRealm                    Realm;             // phase 11B : les pays, leurs lois, leurs cours. Sauvegarde
+	TArray<FSimGroup>            Groups;            // phase 11C, tries par Id. Sauvegarde
+	TArray<FSimMember>           Members;           // tries par personne puis par groupe. Sauvegarde
+	uint32                       LastGroup = 0;
+	bool                         bSocietySeeded = false;
+	TArray<int32>                JobEmptySince;     // par metier : le jour ou il n'y a plus eu personne ; 0 : quelqu'un
+	FSimAssembly                 Assembly;          // le maire, l'assemblee, ses decisions. Sauvegarde
+	TArray<FSimBond>             Bonds;             // la servitude, triee par personne. Vide hors des pays barbares. Sauvegarde
+	TArray<FSimRank>             Ranks;             // ceux qui ne sont pas du commun, tries par personne. Sauvegarde
+	int32                        RankYear = 0;
 
 	// ---------- Statistiques et journal : transitoires, ni sauvegardes ni dans l'empreinte ----------
@@ -409,4 +421,8 @@
 	FFaithStats                  FaithStats;
 	FRealmStats                  RealmStats;
+	FGroupStats                  GroupStats;
+	FAssemblyStats               AssemblyStats;
+	FBondStats                   BondStats;
+	FRankStats                   RankStats;
 	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
 	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-nosociety` coupe la phase.

```diff
--- avant
+++ apres
@@ -155,4 +155,5 @@
 	Config.Faith.bProofs = !FParse::Param(*Params, TEXT("noproof"));
 	Config.Realm.bEnabled = !FParse::Param(*Params, TEXT("norealm"));              // -norealm : la phase 11B coupee (doit refaire la 11A)
+	Config.Society.bEnabled = !FParse::Param(*Params, TEXT("nosociety"));          // -nosociety : la phase 11C coupee (doit refaire la 11B)
 	Config.Realm.bCourts = !FParse::Param(*Params, TEXT("nocourt"));
 	Config.Realm.bPersecution = !FParse::Param(*Params, TEXT("nohunt"));
@@ -320,4 +321,5 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFaith(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeRealm(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeSociety(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFraud(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeOrders(World));
```
