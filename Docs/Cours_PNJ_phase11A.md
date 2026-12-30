# Cours — phase 11A : croire

## 1. Le modèle mental, avec un exemple suivi

Un enfant meurt. Ses deux parents croient à la même école, au même degré. Que devient leur foi ?

1. **L'événement** arrive aux deux : `FaithOnEvent(père, mort d'un enfant)`, puis la mère.
2. **Chacun l'explique.** Sept réponses sont possibles : la nature, la magie, une faute, un équilibre brisé, une épreuve, un coupable, « il m'a abandonné ». Chaque réponse reçoit une note. La plus haute gagne.
3. **L'explication change la foi.** « Une épreuve » la renforce. « Il m'a abandonné » la fait tomber.
4. Le père tient, la mère doute. **Le même deuil vient de les séparer.** Aucune ligne de code ne dit « sépare ce couple » : cela sort de leurs caractères.

L'idée à garder : **ce n'est pas l'événement qui change quelqu'un, c'est l'explication qu'il en donne.**

## 2. Une note, pas un `if`

On pourrait écrire « si le pays est savant, alors c'est la nature ». Tout le monde répondrait pareil. À la place, on additionne :

```
Note = école + caractère + savoir du pays + instruction
```

Le savoir du pays pèse lourd, mais il ne décide pas seul. Dans un pays savant, un homme très croyant et peu instruit peut encore y voir une faute. Les exceptions existent sans qu'on les écrive une par une.

## 3. Quatre octets par personne

```cpp
struct FSimFaith { uint8 School; uint8 Faith; uint8 Potential; uint8 Flags; };
```

`School` est un numéro, pas un nom. C'est petit et rapide à comparer. Mais un numéro a un défaut : il dépend de l'ordre du fichier. La sauvegarde écrit donc aussi la liste des **clés**, et traduit au chargement. Règle générale : **un numéro en mémoire, une clé sur le disque.**

La « foi » existait déjà depuis la phase 7. Il y aurait eu deux vérités, et un jour elles se seraient contredites. `ValueAt(…, Faith)` lit maintenant `Faiths` quand la phase est allumée : une seule valeur, et tous les anciens appels continuent de marcher.

## 4. Un interdit est un coût

Un interdit n'empêche rien. Il **coûte** :

```
coût = foi × poids de l'interdit / 100, puis de 50 % à 100 % selon le regard des autres
```

Boire reste possible pour un disciple de La maîtrise. L'envie doit seulement être plus forte. Et la faim passe avant tout : après trois jours sans manger, l'interdit de mendier ne pèse plus rien.

Après l'acte viennent la culpabilité, puis parfois un témoin. Le conjoint qui partage la même foi le voit.

## 5. Une règle qui ne peut pas être oubliée

« Le ki ne prend jamais l'initiative d'attaquer. » Si chaque sermon, chaque rumeur et chaque loi vérifiait cela à sa façon, l'un d'eux oublierait un jour.

Une seule fonction répond : `MayStartReligiousHostility(école)`. Et un compteur, `KiHostile`, surveille le résultat. S'il dépasse zéro, le contrôle du monde échoue.

**Un test vert peut mentir.** Ma première version vérifiait « le ki n'a attaqué personne ». Elle passait. Mais avait-il eu l'occasion de le faire ? Le test compte maintenant aussi les fois où il s'est tu, et vérifie qu'une autre religion, dans la même situation, parle. Sans cela, on prouve seulement qu'il ne s'est rien passé.

## 6. Un seul calcul pour un groupe

Deux cents personnes à une cérémonie, cela fait 19 900 paires. On ne les parcourt jamais. `ExecuteCeremony` passe **une fois** sur la liste des présents : un don, un peu de calme, le même fait raconté à tous. Les rencontres à deux restent celles de la phase 8, déjà limitées.

## 7. Les noms, à un seul endroit

Les mots « ki », « mana » et les autres sont dans `Names_fr.csv` et `Names_en.csv`. Le code ne connaît que des clés, comme `Power.Fruit.Of`.

Pourquoi quatre formes par nom ? En français, on ne peut pas coller « de » et « le pacte » : il faut « du pacte ». Le traducteur écrit la forme complète, et le code n'assemble jamais de grammaire.

## 8. Éteindre pour vérifier

`-nofaith` coupe toute la phase. Neuf villages de vingt ans doivent alors être **identiques** à la phase 10, colonne par colonne. C'est le contrôle le plus sévère : une seule accroche mal placée, et un chiffre bouge.

Attention à comparer avec **les mêmes options**. Mon premier essai donnait cinq villages différents. Le code était bon : la référence avait des épidémies, et pas mon essai.

## 9. Ce qui a été vérifié

| Question | Réponse |
|---|---|
| Sans la foi, rien ne change ? | neuf villages de vingt ans identiques à la phase 10, 70 colonnes sur 70. Cette mesure date d'avant les dernières corrections ; elle est à refaire sur la version finale |
| La religion bouge-t-elle ? | en vingt ans à Valbrune, 8,3 changements d'école et 1,9 de religion pour 1 000 adultes et par an (cibles : 5 à 10, et 1 à 3) |
| Un deuil peut-il séparer un couple ? | oui, 6 à 18 couples par village en vingt ans |
| Le ki attaque-t-il une autre foi ? | jamais ; il s'est tu 23 fois là où une autre religion parlait |
| Cache-t-on sa foi ? | 213 incroyants, 179 se cachent dans un pays peu tolérant ; 35 et 0 dans un pays tolérant |
| Couples de même sexe | attirance de 39,6 ‰ dans le monde d'essai, jamais plus de 50 ‰ |
| Rien ne se perd ? | biens et argent constants, caisse du lieu sacré comprise |
| Soixante ans, vingt villages, avec dîme | premier passage : population dans la fourchette (20 sur 20), mais 5 morts de faim dans un village. L'aide du lieu sacré a été corrigée ; le second passage n'est pas fini |
| Coût | pas encore mesuré |

**Quatre défauts trouvés par ces mesures**
- La caisse du lieu sacré gardait environ un tiers de l'argent du village. Elle paie maintenant des chantiers avec ce qui dépasse sa réserve.
- Cinq personnes sont mortes de faim pendant une sécheresse. Le lieu sacré n'aidait qu'une fois par mois, et seulement ceux qui n'avaient plus d'argent. Il aide maintenant chaque semaine ceux dont le grenier est vide.
- Un joueur pouvait vider un petit étal, puis lui revendre les mêmes objets plus cher. Cette faille datait de la 10E. Le marchand ne reprend plus un objet au-dessus de son propre prix.
- Le banc comptait comme innocents des tricheurs jugés longtemps après la vente. Le compteur est corrigé.

## 10. Le code, fichier par fichier

Chaque fichier modifié, avec sa raison et sa différence complète.

### `Source/VoxelAIModule/Private/NpcTradeCommands.cpp` (modifié)

La commande `VoxelAI.Faith` : les écoles, le clergé, la caisse.

```diff
--- avant
+++ apres
@@ -10,5 +10,5 @@
 #include "Sim/SimDailyLife.h"
 
-DEFINE_LOG_CATEGORY_STATIC(LogNpcTrade, Log, All);
+DEFINE_LOG_CATEGORY_STATIC(LogNpcTradeCommand, Log, All);
 
 namespace
@@ -18,5 +18,5 @@
 	{
 		UNpcLandSubsystem* Land = World && World->GetNetMode() != NM_Client ? UNpcLandSubsystem::Get(World) : nullptr;
-		if (!Land) { UE_LOG(LogNpcTrade, Display, TEXT("Commande du serveur seulement.")); return; }
+		if (!Land) { UE_LOG(LogNpcTradeCommand, Display, TEXT("Commande du serveur seulement.")); return; }
 		Land->RunWhenReady([Do](UNpcLandSubsystem& Ready) { if (FSimWorld* Village = Ready.GetVillage()) { Do(Village); } });
 	}
@@ -26,5 +26,5 @@
 	void NpcTradeMarket(const TArray<FString>&, UWorld* World)
 	{
-		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTrade, Display, TEXT("%s\n%s\n%s"), *DescribeMarket(*V), *DescribeOrders(*V), *DescribeFraud(*V)); });
+		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s\n%s"), *DescribeMarket(*V), *DescribeOrders(*V), *DescribeFraud(*V)); });
 	}
 
@@ -33,6 +33,6 @@
 		NpcTradeRun(World, [Args](FSimWorld* V)
 		{
-			if (Args.Num() < 3) { UE_LOG(LogNpcTrade, Display, TEXT("Usage : VoxelAI.Haggle <id vendeur> <id acheteur> <bien>")); return; }
-			UE_LOG(LogNpcTrade, Display, TEXT("%s"), *DescribeHaggle(*V, NpcTradeId(Args[0]), NpcTradeId(Args[1]), V->Catalog.IsValid() ? V->Catalog->FindGood(FName(*Args[2])) : FGoodIndex()));
+			if (Args.Num() < 3) { UE_LOG(LogNpcTradeCommand, Display, TEXT("Usage : VoxelAI.Haggle <id vendeur> <id acheteur> <bien>")); return; }
+			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeHaggle(*V, NpcTradeId(Args[0]), NpcTradeId(Args[1]), V->Catalog.IsValid() ? V->Catalog->FindGood(FName(*Args[2])) : FGoodIndex()));
 		});
 	}
@@ -40,20 +40,25 @@
 	void NpcTradeDebts(const TArray<FString>& Args, UWorld* World)
 	{
-		NpcTradeRun(World, [Args](FSimWorld* V) { UE_LOG(LogNpcTrade, Display, TEXT("%s"), Args.Num() > 0 ? *FormatDebtSheet(*V, NpcTradeId(Args[0])) : *DescribeDebts(*V)); });
+		NpcTradeRun(World, [Args](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), Args.Num() > 0 ? *FormatDebtSheet(*V, NpcTradeId(Args[0])) : *DescribeDebts(*V)); });
 	}
 
 	void NpcTradeMoney(const TArray<FString>&, UWorld* World)
 	{
-		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTrade, Display, TEXT("%s"), *DescribeMoney(*V)); });
+		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeMoney(*V)); });
 	}
 
 	void NpcTradeShortage(const TArray<FString>&, UWorld* World)
 	{
-		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTrade, Display, TEXT("%s\n%s\n%s\n%s"), *DescribeLord(*V), *DescribeCrisis(*V), *DescribeMint(*V), *DescribeSchool(*V)); });
+		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s\n%s\n%s"), *DescribeLord(*V), *DescribeCrisis(*V), *DescribeMint(*V), *DescribeSchool(*V)); });
 	}
 
 	void NpcTradeTowns(const TArray<FString>&, UWorld* World)
 	{
-		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTrade, Display, TEXT("%s"), *DescribeTowns(*V)); });
+		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeTowns(*V)); });
+	}
+
+	void NpcTradeFaith(const TArray<FString>&, UWorld* World)
+	{
+		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeFaith(*V)); });
 	}
 
@@ -62,9 +67,9 @@
 		NpcTradeRun(World, [](FSimWorld* V)
 		{
-			UE_LOG(LogNpcTrade, Display, TEXT("%s\n%s"), *DescribeJourneys(*V), *DescribeAdventure(*V));
+			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s"), *DescribeJourneys(*V), *DescribeAdventure(*V));
 			for (const FSimJourney& J : V->Journeys)
 			{
 				const FIntPoint P = JourneyPosition(*V, J, V->Now);
-				UE_LOG(LogNpcTrade, Display, TEXT("  %u : ville %d, %s, en (%d ; %d) m, arrive le jour %lld"), J.Npc.Value, J.Town,
+				UE_LOG(LogNpcTradeCommand, Display, TEXT("  %u : ville %d, %s, en (%d ; %d) m, arrive le jour %lld"), J.Npc.Value, J.Town,
 					J.State == EJourneyState::Going ? TEXT("aller") : J.State == EJourneyState::Back ? TEXT("retour") : TEXT("rentre, il vend"), P.X, P.Y, (long long)(J.Arrive / SimTime::Day));
 			}
@@ -74,5 +79,5 @@
 	void NpcTradeJobs(const TArray<FString>&, UWorld* World)
 	{
-		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTrade, Display, TEXT("%s\n%s"), *DescribeTrades(*V), *DescribeHires(*V)); });
+		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s"), *DescribeTrades(*V), *DescribeHires(*V)); });
 	}
 
@@ -89,4 +94,6 @@
 	FAutoConsoleCommandWithWorldAndArgs GNpcTownsCommand(TEXT("VoxelAI.Towns"), TEXT("Phase 10D : les autres villes, leurs habitants, leur caisse et leurs prix (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeTowns));
+	FAutoConsoleCommandWithWorldAndArgs GNpcFaithCommand(TEXT("VoxelAI.Faith"), TEXT("Phase 11A : les ecoles, la foi, le clerge, le lieu sacre."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeFaith));
 	FAutoConsoleCommandWithWorldAndArgs GNpcTripsCommand(TEXT("VoxelAI.Trips"), TEXT("Phase 10D : les voyages, les aventuriers, et ou chacun se trouve (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeTrips));
```

### `Source/VoxelAIModule/Private/Talk/TalkText.cpp` (modifié)

Cinq faits nouveaux à raconter, en français et en anglais.

```diff
--- avant
+++ apres
@@ -265,4 +265,34 @@
 				{ TEXT("Nous avions faim. Je suis passé devant."), TEXT("We were hungry. I went first.") },
 				{ TEXT("On raconte que tu as mené l'émeute du grain."), TEXT("They say you led the grain riot.") } });
+			Add(EFactType::BrokeTaboo, {
+				{ TEXT("{S} a brisé un interdit de sa foi, je l'ai vu de mes yeux."), TEXT("{S} broke a rule of the faith, I saw it myself.") },
+				{ TEXT("{S} a brisé un interdit de sa foi, on me l'a dit."), TEXT("{S} broke a rule of the faith, or so I was told.") },
+				{ TEXT("{S} aurait brisé un interdit de sa foi, à ce qu'il paraît."), TEXT("They say {S} broke a rule of the faith.") },
+				{ TEXT("J'ai brisé un interdit de ma foi. Je n'en suis pas fier."), TEXT("I broke a rule of my faith. I take no pride in it.") },
+				{ TEXT("On raconte que tu as brisé un interdit de ta foi."), TEXT("They say you broke a rule of your faith.") } });
+			Add(EFactType::Unbeliever, {
+				{ TEXT("{S} ne croit plus à rien, je le tiens de sa bouche."), TEXT("{S} no longer believes in anything, I heard it from {S}.") },
+				{ TEXT("{S} ne croit plus à rien, on me l'a dit."), TEXT("{S} no longer believes in anything, or so I was told.") },
+				{ TEXT("{S} ne croirait plus à rien, à ce qu'il paraît."), TEXT("They say {S} no longer believes in anything.") },
+				{ TEXT("Je ne crois plus. Ne le répète pas."), TEXT("I no longer believe. Keep it to yourself.") },
+				{ TEXT("On raconte que tu ne crois plus à rien."), TEXT("They say you no longer believe in anything.") } });
+			Add(EFactType::SawSign, {
+				{ TEXT("{S} porte un vrai pouvoir, je l'ai vu de mes yeux."), TEXT("{S} holds a true power, I saw it myself.") },
+				{ TEXT("{S} porte un vrai pouvoir, on me l'a dit."), TEXT("{S} holds a true power, or so I was told.") },
+				{ TEXT("{S} porterait un vrai pouvoir, à ce qu'il paraît."), TEXT("They say {S} holds a true power.") },
+				{ TEXT("Quelque chose est passé à travers moi. Je ne sais pas l'expliquer."), TEXT("Something went through me. I cannot explain it.") },
+				{ TEXT("On raconte que tu portes un vrai pouvoir."), TEXT("They say you hold a true power.") } });
+			Add(EFactType::BrokeAsylum, {
+				{ TEXT("{S} a brisé l'asile du lieu sacré, je l'ai vu de mes yeux."), TEXT("{S} broke the asylum of the sacred place, I saw it myself.") },
+				{ TEXT("{S} a brisé l'asile du lieu sacré, on me l'a dit."), TEXT("{S} broke the asylum of the sacred place, or so I was told.") },
+				{ TEXT("{S} aurait brisé l'asile du lieu sacré, à ce qu'il paraît."), TEXT("They say {S} broke the asylum of the sacred place.") },
+				{ TEXT("La loi passe avant l'asile. J'ai fait ce qu'il fallait."), TEXT("The law comes before asylum. I did what had to be done.") },
+				{ TEXT("On raconte que tu as brisé l'asile du lieu sacré."), TEXT("They say you broke the asylum of the sacred place.") } });
+			Add(EFactType::ChangedFaith, {
+				{ TEXT("{S} a changé de foi, je l'ai vu de mes yeux."), TEXT("{S} changed faith, I saw it myself.") },
+				{ TEXT("{S} a changé de foi, on me l'a dit."), TEXT("{S} changed faith, or so I was told.") },
+				{ TEXT("{S} aurait changé de foi, à ce qu'il paraît."), TEXT("They say {S} changed faith.") },
+				{ TEXT("J'ai changé de foi. J'ai mes raisons."), TEXT("I changed faith. I have my reasons.") },
+				{ TEXT("On raconte que tu as changé de foi."), TEXT("They say you changed faith.") } });
 			Add(EFactType::SeeksWork, {
 				{ TEXT("{S} cherche du travail, je l'ai vu de mes yeux."), TEXT("{S} is looking for work, I saw it myself.") },
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp` (modifié)

Deux personnes à la même cérémonie peuvent se rapprocher, comme à la taverne.

```diff
--- avant
+++ apres
@@ -39,5 +39,5 @@
 	bool BondShareable(ENpcActivity Type)
 	{
-		return Type == ENpcActivity::Relax || Type == ENpcActivity::Visit || Type == ENpcActivity::Work;
+		return Type == ENpcActivity::Relax || Type == ENpcActivity::Visit || Type == ENpcActivity::Work || Type == ENpcActivity::Ceremony;
 	}
 
@@ -54,4 +54,5 @@
 		if (TypeA == ENpcActivity::Visit || TypeB == ENpcActivity::Visit) { return B.GainVisit; }
 		if (TypeA == ENpcActivity::Relax || TypeB == ENpcActivity::Relax) { return B.GainRelax; }
+		if (TypeA == ENpcActivity::Ceremony || TypeB == ENpcActivity::Ceremony) { return B.GainRelax; }
 		return BondIsField(World, Location) ? B.GainField : B.GainWork;
 	}
@@ -527,4 +528,10 @@
 }
 
+void TidyOccupants(FSimWorld& World, FLocationId Place)
+{
+	const int32 L = (int32)Place.Value - 1;
+	if (World.OccupantsOfLocation.IsValidIndex(L)) { BondPrune(World, World.OccupantsOfLocation[L], Place); }
+}
+
 void RebuildBondLinks(FSimWorld& World)
 {
```

### `Source/VoxelAISimulationModule/Private/Sim/SimConflict.cpp` (modifié)

Frapper le premier coûte plus cher à qui sa foi l'interdit.

```diff
--- avant
+++ apres
@@ -448,5 +448,5 @@
 		Out.Gain = G.Cause() == EGrievanceCause::Land && S >= 2 ? FMath::Clamp(3 * ValueAt(World, *H, ESimValue::Money), 0, C.LandGainMax) : 0;
 		Out.Attraction = G.Force * SimUtility::PersonalityWeight((int8)Aggressive) / CflOne + Out.Gain;
-		Out.Morale = C.StageGravity[S] * Virtue / 200;
+		Out.Morale = C.StageGravity[S] * Virtue / 200 + (S >= 4 ? TabooCost(World, *H, ETaboo::StrikeFirst) : 0);   // phase 11A
 		// Medire n'est puni par personne : ni peur, ni souci des siens.
 		Out.Fear = S >= 2 ? BelievedPunishment(World, *H, C.FearOfPunishment) * C.StageRisk[S] / CflOne : 0;
@@ -507,4 +507,5 @@
 			G.LastDay = CflToday(World);
 			++World.ConflictStats.Acts[(int32)EConflictAct::Assault];
+			TabooBroken(World, Holder, ETaboo::StrikeFirst);    // phase 11A
 			ExecuteBrawl(World, Holder, Target, Where);         // G n'est plus valide apres
 			return;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCountry.cpp` (modifié)

Trois nombres de plus par pays : savoir, tolérance, loi.

```diff
--- avant
+++ apres
@@ -96,4 +96,7 @@
 		Read(TEXT("HomeTax"), C.HomeTax, 0, 200);
 		Read(TEXT("Tithe"), C.Tithe, 0, 100);
+		Read(TEXT("Learning"), C.Learning, 0, 100);
+		Read(TEXT("Tolerance"), C.Tolerance, 0, 100);
+		Read(TEXT("Law"), C.Law, 0, 100);
 		Read(TEXT("UsuryTolerance"), C.UsuryTolerance, 0, 100);
 		Read(TEXT("Toll"), C.Toll, 0, 200);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCouple.cpp` (modifié)

L'accord des familles compte les deux fois ; l'attirance reste entre 30 et 50 pour mille.

```diff
--- avant
+++ apres
@@ -142,5 +142,6 @@
 		const FNpcId Head = HouseholdHead(World, S.State.Home);
 		const int32 OnHead = Head == OutDecider ? 100 : (!Head.IsValid() || Head == S.Identity.Id) ? OnSuitor : GetOpinion(World, OutDecider, Head, World.Now);
-		return FamilyAccord(OnSuitor, OnHead, CplWealth(World, X.State.Home), CplWealth(World, S.State.Home), Median);
+		const FNpcRecord* D = World.FindNpc(OutDecider);
+		return FamilyAccord(OnSuitor, OnHead, CplWealth(World, X.State.Home), CplWealth(World, S.State.Home), Median) + (D ? FaithAccord(World, *D, X, S) : 0);   // phase 11A
 	}
 
@@ -528,4 +529,5 @@
 	// Rien d'autre que la graine de la region : ni le culte, ni la loi locale n'entrent dans ce calcul.
 	FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(RegionSeed, (uint64)ESeedDomain::Couple), 100));
+	if (Rules.bUnderFive) { return 50 - (int32)Rng.RangeInt(0, 20); }   // phase 11A : jamais plus de cinq pour cent
 	return FMath::Clamp(Rules.SameSexPerMille + (int32)Rng.RangeInt(-Rules.SameSexSpread, Rules.SameSexSpread), 0, Rules.SameSexMax);
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCraft.cpp` (modifié)

Le métier du clergé n'existe que si la phase est allumée.

```diff
--- avant
+++ apres
@@ -12,5 +12,5 @@
 bool IsJobOpen(const FSimWorld& World, int32 JobIndex)
 {
-	return World.Jobs.IsValidIndex(JobIndex) && (CraftOn(World) || JobIndex < CraftOldJobs);
+	return World.Jobs.IsValidIndex(JobIndex) && (CraftOn(World) || JobIndex < CraftOldJobs) && (!World.Jobs[JobIndex].bClergy || FaithRuled(World));
 }
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCrisis.cpp` (modifié)

Là où l'on paie la dîme, le four prend moins.

```diff
--- avant
+++ apres
@@ -347,5 +347,5 @@
 	if (!CrisisOn(World) || !Hall || &From == Hall || Value <= 0) { return 0; }
 	const FCountryDef& C = CountryOf(World);
-	const int32 Rate = Kind == ETaxKind::Market ? C.MarketTax : Kind == ETaxKind::Mill ? C.Mill : Kind == ETaxKind::Oven ? C.Oven : CriOne;   // l'impot et l'amende arrivent deja calcules
+	const int32 Rate = Kind == ETaxKind::Market ? C.MarketTax : Kind == ETaxKind::Mill ? C.Mill : Kind == ETaxKind::Oven ? OvenRate(World) : CriOne;   // l'impot et l'amende arrivent deja calcules
 	const int64 Pay = FMath::Clamp<int64>(Value * Rate / CriOne, 0, FMath::Max<int64>(0, From.Money));
 	PayMoney(From, *Hall, Pay);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCult.cpp` (nouveau fichier)

Le lieu sacré : clergé, relève, argent, aides, cérémonie, asile.

```diff
--- avant
+++ apres
@@ -0,0 +1,477 @@
+#include "Sim/SimFaith.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimUtility.h"
+#include "Catalog/SimCatalog.h"
+#include "Random/SimSeed.h"
+
+// Phase 11A : le clerge, le lieu sacre, la ceremonie, l'argent du culte, l'asile. Noms prefixes "Clt".
+namespace
+{
+	constexpr int32 CltOne = 1000;
+	int32 CltToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 CltDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Faith), 100 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	const FSimJobDef* CltJob(const FSimWorld& World) { return World.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.bClergy; }); }
+	bool CltIs(const FSimWorld& World, const FNpcRecord& R) { const FSimJobDef* J = FindJob(World, R.State.Job); return J && J->bClergy; }
+	int64 CltDayWage(const FSimWorld& World) { return (int64)World.Economy.TownWagePerDay * PriceLevel(World) / CltOne; }
+
+	const FNpcRecord* CltLive(const FSimWorld& World, FNpcId Id)
+	{
+		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
+		return R && IsSimulatedNpc(*R) ? R : nullptr;
+	}
+
+	int32 CltZeal(const FSimWorld& World, const FNpcRecord& R)
+	{
+		return PersonalityAt(World, R, EPersonalityAxis::Aggressiveness) + ValueAt(World, R, ESimValue::Faith) - CountryOf(World).Tolerance;
+	}
+
+	// Le plus croyant d'une ecole. Un metier dont le village depend ne se quitte pas.
+	FNpcId CltBest(const FSimWorld& World, uint8 School, int32 MinAge, int32 MaxAge, int32 MinFaith)
+	{
+		FNpcId Best;
+		int32 Note = MIN_int32;
+		for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			const FSimFaith& F = World.Faiths[i];
+			if (F.School != School || F.Faith < MinFaith || !IsSimulatedNpc(R)) { continue; }
+			const int32 Age = R.GetAgeYears(World.Now);
+			const FSimJobDef* Job = FindJob(World, R.State.Job);
+			const FNpcId Id = R.Identity.Id;
+			if (Age < MinAge || Age > MaxAge || (Job && (Job->bEssential || Job->bClergy)) || IsNoble(World, R) || FindHeld(World, Id) || FindOutlaw(World, Id) || IsTravelling(World, Id)) { continue; }
+			const int32 N = 4 * F.Faith + LettersOf(World, Id) + PersonalityAt(World, R, EPersonalityAxis::Discipline) + (!Job || Job->bLabourer ? 300 : 0);
+			if (N > Note) { Note = N; Best = Id; }
+		}
+		return Best;
+	}
+
+	// L'ecole que le village suit vraiment. Une autre ne s'installe que quand la place est vide.
+	uint8 CltMajority(const FSimWorld& World)
+	{
+		int32 By[256] = {};
+		for (int32 i = 0; i < World.Faiths.Num() && i < World.Population.Num(); ++i) { if (IsSimulatedNpc(World.Population[i])) { ++By[World.Faiths[i].School]; } }
+		uint8 Best = World.Cult.Dominant;
+		for (int32 s = 1; World.Schools.IsValid() && s <= World.Schools->List.Num(); ++s) { if (By[s] > By[Best]) { Best = (uint8)s; } }
+		return Best;
+	}
+
+	void CltSuccession(FSimWorld& World, const FSimDate& Date)
+	{
+		FSimCult& C = World.Cult;
+		const FFaithRules& X = World.FaithRules;
+		const int32 Today = CltToday(World);
+		const FNpcId Priest = FindClergy(World);
+		if (Priest.IsValid())
+		{
+			C.EmptySince = -1;
+			// Il forme un jeune, tant qu'il en a le temps.
+			const FNpcRecord* P = CltLive(World, C.Pupil);
+			const FSimFaith* F = P ? FaithOf(World, *P) : nullptr;
+			if (Date.DayOfMonth == 1 && (!F || F->School != C.Dominant || F->Faith < 40))
+			{
+				for (FSimFaith& Any : World.Faiths) { Any.Flags &= (uint8)~FaithFlag::Pupil; }
+				C.Pupil = CltBest(World, C.Dominant, 14, 26, 60);
+				const int32* i = C.Pupil.IsValid() ? World.IndexById.Find(C.Pupil.Value) : nullptr;
+				if (i) { World.Faiths[*i].Flags |= FaithFlag::Pupil; }
+			}
+			return;
+		}
+		if (World.MouthsTotal < 150) { return; }
+		if (C.EmptySince < 0)
+		{
+			C.EmptySince = Today;
+			C.EnvoyDay = Today + X.EnvoyMin + CltDraw(World, 1, (uint64)Today, 0, X.EnvoySpread);
+			C.Dominant = CltMajority(World);
+		}
+		// Un eleve prend la suite ; sinon l'ecole envoie quelqu'un former un habitant ; en attendant, la foi baisse.
+		const FNpcRecord* P = CltLive(World, C.Pupil);
+		const FSimFaith* F = P ? FaithOf(World, *P) : nullptr;
+		if (F && F->School == C.Dominant && P->GetAgeYears(World.Now) >= 18 && !FindHeld(World, C.Pupil) && !IsTravelling(World, C.Pupil))
+		{
+			++World.FaithStats.Successions;
+			World.FaithStats.Clergy = FString::Printf(TEXT("jour %d : %u, %d ans, prend la suite du clerge qui l'a forme."), Today, C.Pupil.Value, P->GetAgeYears(World.Now));
+			const FNpcId Next = C.Pupil;
+			AppointClergy(World, Next);
+			return;
+		}
+		if (Today >= C.EnvoyDay)
+		{
+			const FNpcId Next = CltBest(World, C.Dominant, 20, 60, 30);
+			if (!Next.IsValid()) { C.EnvoyDay = Today + X.EnvoyMin; return; }
+			++World.FaithStats.Envoys;
+			World.FaithStats.Clergy = FString::Printf(TEXT("jour %d : apres %d jours sans clerge, l'ecole forme %u."), Today, Today - C.EmptySince, Next.Value);
+			AppointClergy(World, Next);
+			return;
+		}
+		if (Date.DayOfSeason == 0)
+		{
+			for (int32 i = 0; i < World.Faiths.Num(); ++i) { FSimFaith& Any = World.Faiths[i]; if (Any.School == C.Dominant && Any.Faith > 0) { --Any.Faith; } }
+		}
+	}
+
+	// Le grenier et la caisse, pour ceux qui n'ont rien. Selon le coeur du clerge.
+	// bUrgent : chaque semaine, le grain seulement, a ceux dont le grenier est vide. Avoir des pieces ne nourrit pas quand plus rien n'est a vendre.
+	void CltAid(FSimWorld& World, const FNpcRecord& Priest, bool bUrgent)
+	{
+		FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
+		if (!Place || !World.Eco.IsReady()) { return; }
+		const FFaithRules& X = World.FaithRules;
+		const int32 Heart = FMath::Clamp(700 + 3 * PersonalityAt(World, Priest, EPersonalityAxis::Loyalty) - 3 * (ValueAt(World, Priest, ESimValue::Money) - 50), 200, CltOne);
+		struct FNeedy { FLocationId Home; int32 Days; };
+		TArray<FNeedy> Needy;
+		for (const FSimLocation& L : World.Locations)
+		{
+			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
+			const bool bPoor = !bUrgent && L.Money <= 2 * CltDayWage(World);
+			const FHomeFood Food = CountHomeFood(World, L);
+			if (Food.DaysLeft < (bPoor ? 25 : 7)) { Needy.Add({ L.Id, Food.DaysLeft }); }
+		}
+		Needy.Sort([](const FNeedy& A, const FNeedy& B) { return A.Days != B.Days ? A.Days < B.Days : A.Home.Value < B.Home.Value; });
+		for (const FNeedy& N : Needy)
+		{
+			FSimLocation* Home = SimStock::Find(World, N.Home);
+			int32 Want = X.AidKgPerMouth * Home->Mouths * Heart / CltOne, Given = 0;
+			for (int32 c = 1; c < (int32)ECrop::Count && Want > 0; ++c)
+			{
+				const int32 Moved = SimStock::Move(World, *Place, *Home, World.Eco.Crop[c], Want);
+				Want -= Moved;
+				Given += Moved;
+			}
+			int64 Coins = 0;
+			if (Want > 0 && !bUrgent)                                  // plus de grain : quelques pieces, tant que la caisse tient
+			{
+				Coins = FMath::Clamp<int64>(5 * CltDayWage(World) * Heart / CltOne, 0, FMath::Max<int64>(0, Place->Money - 14 * CltDayWage(World)) / 5);
+				PayMoney(*Place, *Home, Coins);
+			}
+			if (Given == 0 && Coins == 0) { break; }
+			++World.FaithStats.Aided;
+			World.FaithStats.AidKg += Given;
+			World.FaithStats.AidMoney += Coins;
+			const FNpcId Head = HouseholdHead(World, N.Home);
+			if (Head.IsValid() && Head != Priest.Identity.Id) { AddService(World, Head, Priest.Identity.Id, EServiceKind::Food, FMath::Max(1, Given / 2)); }
+		}
+		if (bUrgent) { return; }
+		// Le grain de trop se vend a la halle : il nourrit le village, et la caisse nourrit le clerge.
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		for (int32 c = 1; Hall && c < (int32)ECrop::Count; ++c)
+		{
+			const FGoodIndex Crop = World.Eco.Crop[c];
+			const int64 Price = FMath::Max<int64>(1, GoingPrice(World, Crop));
+			const int32 Extra = (int32)FMath::Min<int64>((SimStock::Count(*Place, Crop) - X.KeepKg) / 4, FMath::Max<int64>(0, Hall->Money) / 10 / Price);
+			if (Extra <= 0) { continue; }
+			const int32 Moved = SimStock::Move(World, *Place, *Hall, Crop, Extra);
+			PayMoney(*Hall, *Place, (int64)Moved * Price);
+		}
+	}
+
+	// Toit, murs, chemin : ce qui depasse la reserve redevient des journees. Sans terre d'abord. Sinon tout l'argent du village dormirait ici.
+	void CltWorks(FSimWorld& World, const FNpcRecord& Priest)
+	{
+		FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
+		if (!Place) { return; }
+		const FFaithRules& X = World.FaithRules;
+		const int64 Day = CltDayWage(World);
+		const int32 Miser = 500 + 10 * ValueAt(World, Priest, ESimValue::Money);   // l'avare garde trois fois plus que le genereux
+		int64 Budget = FMath::Max<int64>(0, Place->Money - Day * X.WorksKeepDays * Miser / CltOne) * X.WorksPerMille / CltOne;
+		TArray<int32> Hands[2];
+		Hands[0].SetNumZeroed(World.Locations.Num());
+		Hands[1].SetNumZeroed(World.Locations.Num());
+		int64 Total[2] = {};
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 At = (int32)R.State.Home.Value - 1, Age = R.GetAgeYears(World.Now);
+			const FSimJobDef* Job = FindJob(World, R.State.Job);
+			if (!IsSimulatedNpc(R) || !World.Locations.IsValidIndex(At) || IsNoble(World, R) || Age < 16 || Age > 60 || (Job && (Job->bTownPaid || Job->bClergy)) || IsBedridden(World, R.Identity.Id)) { continue; }
+			const int32 k = FindParcel(World, R.State.Home) ? 1 : 0;
+			++Hands[k][At];
+			++Total[k];
+		}
+		for (int32 k = 0; k < 2; ++k)
+		{
+			if (Total[k] == 0 || Budget < Total[k]) { continue; }
+			const int64 Each = FMath::Min<int64>(Budget / Total[k], Day * X.WorksDays);
+			for (int32 L = 0; L < Hands[k].Num(); ++L)
+			{
+				if (Hands[k][L] > 0) { PayMoney(*Place, World.Locations[L], Each * Hands[k][L]); }
+			}
+			Budget -= Each * Total[k];
+			World.FaithStats.Works += Each * Total[k];
+		}
+	}
+
+	// Une peine d'asile : le violer est possible, et cela se sait.
+	void CltAsylum(FSimWorld& World)
+	{
+		const FNpcId Judge = FindOffice(World, EOffice::Judge);
+		const FNpcRecord* J = CltLive(World, Judge);
+		if (!J) { return; }
+		const int32 Hard = PersonalityAt(World, *J, EPersonalityAxis::Aggressiveness) - ValueAt(World, *J, ESimValue::Faith);
+		const TArray<FSimSentence> Held = World.Sentences;             // copie : une peine peut tuer
+		for (const FSimSentence& S : Held)
+		{
+			if (S.Kind != (uint8)ESentence::Asylum || CltDraw(World, 2, S.Npc.Value, (uint64)CltToday(World)) >= 3 * Hard) { continue; }
+			++World.FaithStats.AsylumBroken;
+			TArray<FNpcId> Shocked;                                    // ceux qui etaient a la derniere ceremonie : les plus croyants
+			for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
+			{
+				const FNpcRecord& R = World.Population[i];
+				if (IsSimulatedNpc(R) && World.Faiths[i].School == World.Cult.Dominant && World.Faiths[i].Faith >= 60 && R.Identity.Id != Judge && R.GetAgeYears(World.Now) >= 16) { Shocked.Add(R.Identity.Id); }
+			}
+			for (const FNpcId Id : Shocked)
+			{
+				WitnessFact(World, Id, EFactType::BrokeAsylum, Judge, S.Npc.Value, 900);
+				DriftFaith(World, Id, 2);
+			}
+			CarryOutSentence(World, S.Case);
+		}
+	}
+}
+
+// =====================================================================
+//  Le clerge
+// =====================================================================
+FNpcId FindClergy(const FSimWorld& World)
+{
+	const FSimJobDef* Job = CltJob(World);
+	if (!Job) { return FNpcId(); }
+	for (const FNpcRecord& R : World.Population) { if (R.State.Job == Job->Id && IsSimulatedNpc(R)) { return R.Identity.Id; } }
+	return FNpcId();
+}
+
+void AppointClergy(FSimWorld& World, FNpcId Npc)
+{
+	const FSimJobDef* Job = CltJob(World);
+	FNpcRecord* R = World.FindNpc(Npc);
+	const int32* i = World.IndexById.Find(Npc.Value);
+	if (!Job || !R || !i || !World.Faiths.IsValidIndex(*i)) { return; }
+	R->State.Job = Job->Id;
+	FSimFaith& F = World.Faiths[*i];
+	F.School = World.Cult.Dominant;
+	F.Faith = (uint8)FMath::Max<int32>(F.Faith, World.FaithRules.BearerFaith);
+	F.Flags &= (uint8)~(FaithFlag::Pupil | FaithFlag::Pretends);
+	World.Cult.EmptySince = -1;
+	if (World.Cult.Pupil == Npc) { World.Cult.Pupil = FNpcId(); }
+}
+
+void PayTithe(FSimWorld& World, FGoodIndex Crop, int32 Kg)
+{
+	FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
+	if (!Place || Kg <= 0) { return; }
+	SimStock::Produce(World, *Place, Crop, Kg);                    // la gerbe n'existait pas encore dans les comptes : elle nait ici
+	World.FaithStats.TitheKg += Kg;
+}
+
+// Une journee de travail, et seulement pour qui en a trois devant lui.
+void CultFee(FSimWorld& World, FNpcId Payer)
+{
+	const FNpcRecord* R = CltLive(World, Payer);
+	FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
+	FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
+	const int64 Fee = CltDayWage(World);
+	if (!Home || !Place || !FindClergy(World).IsValid() || Home->Money < 3 * Fee) { return; }
+	PayMoney(*Home, *Place, Fee);
+	World.FaithStats.Fees += Fee;
+}
+
+void FaithOnBurial(FSimWorld& World, FNpcId Dead)
+{
+	if (!FaithOn(World)) { return; }
+	const FNpcRecord* D = World.FindNpc(Dead);
+	const FNpcId Head = D ? HouseholdHead(World, D->State.Home) : FNpcId();
+	if (Head.IsValid() && Head != Dead) { CultFee(World, Head); }
+}
+
+// =====================================================================
+//  La ceremonie : une seule boucle sur les presents, jamais sur les paires
+// =====================================================================
+void AddFaithOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
+{
+	const FFaithRules& X = World.FaithRules;
+	const int32 Minute = (int32)((World.Now % SimTime::Day) / 60);
+	if (Minute < X.CeremonyFrom || Minute > X.CeremonyTo || !FaithOn(World) || !World.Cult.Place.IsValid() || !IsRestDay(World, World.Now / SimTime::Day)) { return; }
+	const FSimFaith* F = FaithOf(World, R);
+	if (!F || R.GetAgeYears(World.Now) < 7) { return; }
+	const bool bPriest = CltIs(World, R);
+	const bool bMine = F->School == World.Cult.Dominant || F->School == FaithSchool::Many || PowerOfSchool(World, F->School) == PowerOfSchool(World, World.Cult.Dominant);
+	// La foi, ou la peur du regard. Celui d'une autre religion prie chez lui.
+	const int32 Gaze = IsCivilised(World) ? 0 : World.Cult.DominantShare / 2;
+	const int32 Will = bPriest ? CltOne : F->Has(FaithFlag::Pretends) ? 300 + Gaze : bMine ? 200 + 6 * F->Faith + Gaze / 3 : 0;
+	if (Will < 350) { return; }
+	const int32 C[] = { FMath::Min(Will, 950), SimUtility::InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)) };
+	FActivityOption& O = Options.AddDefaulted_GetRef();
+	O.Option = EActivityOption::Ceremony;
+	O.Choice.Type = ENpcActivity::Ceremony;
+	O.Choice.Location = World.Cult.Place;
+	O.Choice.DurationMinutes = FMath::Max(30, X.CeremonyEnd - Minute);
+	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
+	O.AddTerm(EScoreTerm::Faith, C[0]);
+	O.AddTerm(EScoreTerm::Fatigue, C[1]);
+}
+
+void ExecuteCeremony(FSimWorld& World)
+{
+	const FNpcId Priest = FindClergy(World);
+	const FNpcRecord* P = CltLive(World, Priest);
+	FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
+	if (!FaithOn(World) || !Place) { return; }
+	TArray<int32> Here;
+	for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
+	{
+		const FNpcActivity& A = World.Population[i].State.Activity;
+		if (A.Type == ENpcActivity::Ceremony && A.Arrive <= World.Now && IsSimulatedNpc(World.Population[i])) { Here.Add(i); }
+	}
+	FFaithStats& S = World.FaithStats;
+	++S.Ceremonies;
+	S.Present += Here.Num();
+	if (Here.Num() == 0) { return; }
+
+	// Les dons : un par foyer, selon la foi, les moyens et l'avarice.
+	TSet<uint32> Gave;                                             // recherche seulement
+	const int32 Rate = TitheRate(World) > 0 ? World.FaithRules.GiftWithTithe : World.FaithRules.GiftPerMilleWeek;
+	for (const int32 i : Here)
+	{
+		const FNpcRecord& R = World.Population[i];
+		FSimLocation* Home = SimStock::Find(World, R.State.Home);
+		if (!Home || R.Identity.Id == Priest || Gave.Contains(Home->Id.Value) || R.GetAgeYears(World.Now) < 16) { continue; }
+		Gave.Add(Home->Id.Value);
+		const int64 Gift = FMath::Max<int64>(0, Home->Money) * Rate * World.Faiths[i].Faith / 100 * (150 - ValueAt(World, R, ESimValue::Money)) / 100 / CltOne;
+		PayMoney(*Home, *Place, Gift);
+		S.Gifts += Gift;
+	}
+
+	// Le sermon : un VRAI fait du village, pris dans le carnet du clerge.
+	const FSimFact* Said = nullptr;
+	int32 Kind = 0;
+	if (P)
+	{
+		const uint8 School = World.Faiths[*World.IndexById.Find(Priest.Value)].School;
+		const int32 Zeal = CltZeal(World, *P);
+		int32 Best = 0;
+		for (const FSimFact& F : FactsOf(World, Priest))
+		{
+			const FFactDef& D = FactDef(F.Type);
+			const FNpcRecord* Who = World.FindNpc(F.Subject);
+			if (!Who || F.Subject == Priest || D.Sensitivity > 500 || F.Certainty() < 600 || CltToday(World) - FactDay(*P, F) > 40) { continue; }
+			const bool bBad = D.Opinion < 0;
+			const FSimFaith* Theirs = FaithOf(World, *Who);
+			const bool bOther = Theirs && PowerOfSchool(World, Theirs->School) != PowerOfSchool(World, School);
+			// Designer quelqu'un d'une autre foi est une hostilite religieuse : le ki ne le fait jamais.
+			if (bBad && Zeal < World.FaithRules.ZealFrom) { continue; }
+			if (bBad && bOther && !MayStartReligiousHostility(World, School)) { ++S.KiPassedOver; continue; }
+			const int32 Note = D.Importance + (bBad && bOther ? 200 : 0);
+			if (Note > Best) { Best = Note; Said = &F; Kind = bBad ? 3 : 0; }
+		}
+		if (Kind != 3 && World.HelpRequests.Num() > 0) { Kind = 2; }
+		else if (Kind != 3)                                        // de vraies haines dans le village : il appelle au calme
+		{
+			int32 Hot = 0;
+			for (const FSimGrievance& G : World.Grievances) { Hot += G.Force >= 500 ? 1 : 0; }
+			Kind = Hot > World.MouthsTotal / 60 ? 1 : 0;
+		}
+		if (Kind == 3)
+		{
+			const FNpcRecord* Who = World.FindNpc(Said->Subject);
+			const FSimFaith* Theirs = Who ? FaithOf(World, *Who) : nullptr;
+			const bool bOther = Theirs && PowerOfSchool(World, Theirs->School) != PowerOfSchool(World, School);
+			int32& Count = PowerOfSchool(World, School) == EPowerSource::Ki ? S.KiHostile : S.OtherHostile;   // KiHostile mesure la regle : doit rester a zero
+			Count += bOther ? 1 : 0;
+		}
+	}
+	++S.Sermons[Kind];
+	const bool bSaid = Said != nullptr;
+	const FSimFact Fact = bSaid ? *Said : FSimFact();               // copie : TellFact deplace les carnets
+	TArray<FNpcId> Ids;
+	for (const int32 i : Here) { Ids.Add(World.Population[i].Identity.Id); }
+	const bool bCalm = Kind == 1;
+	for (const FNpcId Id : Ids)
+	{
+		if (FNpcRecord* R = World.FindNpc(Id))
+		{
+			FNpcNeed& Stress = R->Needs[(int32)ENeed::Stress];
+			Stress.SetValue(Stress.ValueAt(World.Now) - 150, World.Now);
+			if (bCalm) { for (FSimGrievance& G : World.Grievances) { if (G.Holder == Id) { G.Force = (int16)(G.Force * 98 / 100); } } }
+		}
+		if (Id == Priest) { continue; }
+		AddFeeling(World, Id, Kind == 0 ? EEmotion::Hope : EEmotion::Affection, 80, EFeelingCause::Prayed, 0);
+		if (bSaid && Fact.Subject != Id) { TellFact(World, Priest, Id, Fact); }
+	}
+	if (Kind == 2)                                                 // « aidez-les » : ceux qui ecoutent y pensent davantage
+	{
+		const FNpcId Asker = World.HelpRequests[0].Asker;
+		for (const FNpcId Id : Ids) { if (Id != Asker) { MergeOpinion(World, Id, Asker, EOpinionReason::Sermon, 5, 10, SimTime::Year); } }
+	}
+}
+
+// =====================================================================
+//  L'asile
+// =====================================================================
+bool SeekAsylum(FSimWorld& World, FNpcId Accused, uint32 Case)
+{
+	if (!FaithOn(World) || !World.Cult.Place.IsValid()) { return false; }
+	const FNpcId Priest = FindClergy(World);
+	const FNpcRecord* P = CltLive(World, Priest);
+	const FNpcRecord* A = CltLive(World, Accused);
+	if (!P || !A || Priest == Accused) { return false; }
+	// Il court jusqu'au lieu sacre s'il en a l'idee ; on le laisse entrer, ou non.
+	const int32 Run = 300 + 3 * ValueAt(World, *A, ESimValue::Faith) - 2 * PersonalityAt(World, *A, EPersonalityAxis::Discipline);
+	const int32 Open = 500 + 3 * PersonalityAt(World, *P, EPersonalityAxis::Loyalty) + 3 * GetOpinion(World, Priest, Accused, World.Now);
+	if (CltDraw(World, 3, Accused.Value, Case) >= Run || CltDraw(World, 4, Accused.Value, Case) >= Open) { return false; }
+	++World.FaithStats.Asylum;
+	HoldNpc(World, Accused, ESentence::Asylum, World.FaithRules.AsylumDays, Case);
+	return true;
+}
+
+void AsylumEnd(FSimWorld& World, FNpcId Npc, uint32 Case)
+{
+	const FNpcRecord* A = CltLive(World, Npc);
+	if (!A) { return; }
+	const int32 Leave = 300 + 3 * PersonalityAt(World, *A, EPersonalityAxis::Courage) - 3 * ValueAt(World, *A, ESimValue::Family);
+	if (CltDraw(World, 5, Npc.Value, Case) < Leave && BanishNpc(World, Npc, false)) { ++World.FaithStats.AsylumExile; return; }
+	++World.FaithStats.AsylumSurrender;
+	CarryOutSentence(World, Case);
+}
+
+// =====================================================================
+//  Chaque nuit
+// =====================================================================
+void CultVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	const int32 Today = CltToday(World);
+	CltSuccession(World, Date);
+	if (World.Sentences.Num() > 0) { CltAsylum(World); }
+	const FNpcId Priest = FindClergy(World);
+	const FNpcRecord* P = CltLive(World, Priest);
+	FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
+	if (!Place) { return; }
+	if (IsRestDay(World, Today) && World.Cult.GoneDay != Today)
+	{
+		World.Cult.GoneDay = Today;
+		ScheduleEvent(World, (FSimTime)Today * SimTime::Day + (FSimTime)(World.FaithRules.CeremonyEnd - 10) * 60, ESimEventType::Ceremony, FNpcId());
+		if (FSimLocation* Home = P ? SimStock::Find(World, P->State.Home) : nullptr)
+		{
+			const int64 Wage = FMath::Clamp<int64>(7 * CltDayWage(World) * World.FaithRules.WagePerMille / CltOne, 0, FMath::Max<int64>(0, Place->Money));
+			PayMoney(*Place, *Home, Wage);
+			World.FaithStats.Wages += Wage;
+		}
+	}
+	TidyOccupants(World, World.Cult.Place);                        // la foule d'hier est repartie
+	if (P && Date.DayOfMonth != 1 && IsRestDay(World, Today)) { CltAid(World, *P, true); }
+	if (Date.DayOfMonth != 1 || !P) { return; }
+	CltAid(World, *P, false);
+	CltWorks(World, *P);
+	// Sincere ou corrompu. Le vol lui-meme appartient a la phase 9.
+	const int32 Greed = ValueAt(World, *P, ESimValue::Money) - PersonalityAt(World, *P, EPersonalityAxis::Honesty) - ValueAt(World, *P, ESimValue::Faith) / 2;
+	if (Greed > 30 && CltDraw(World, 6, Priest.Value, (uint64)Today) < World.FaithRules.EmbezzlePerMille)
+	{
+		const int64 Took = EmbezzleBox(World, Priest, World.Cult.Place, Place->Money / 10);
+		if (Took > 0) { ++World.FaithStats.Embezzled; World.FaithStats.Stolen += Took; }
+	}
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

L'activité « cérémonie », et l'interdit de boire à la sortie de la taverne.

```diff
--- avant
+++ apres
@@ -35,4 +35,5 @@
 		case ENpcActivity::Relax: return Rules.RatesRelax;
 		case ENpcActivity::Serve: return Rules.RatesWork;
+		case ENpcActivity::Ceremony: return Rules.RatesRelax;  // phase 11A
 		case ENpcActivity::School: return Rules.RatesRelax;    // phase 10C : assis, au chaud
 		case ENpcActivity::Trade: return Rules.RatesRelax;     // phase 10B : debout, mais l'on parle
@@ -475,5 +476,5 @@
 	case ENpcActivity::Relax:
 		// A la taverne, on parle : de la terre, des crues, des voisins qui recoltent bien. Avec ou sans biere.
-		if (Loc && Loc->Id == World.RelaxLocation) { BeliefTavernVisit(World, R->Identity.Id); }
+		if (Loc && Loc->Id == World.RelaxLocation) { BeliefTavernVisit(World, R->Identity.Id); TabooBroken(World, R->Identity.Id, ETaboo::Drink); }
 		if (Loc && SimStock::Count(*Loc, World.DrinkGood) > 0)
 		{
@@ -721,4 +722,5 @@
 	HealthOnDailyLifeEnabled(World);                           // phase 8 : la variole a deja circule
 	TownOnDailyLifeEnabled(World);                             // phase 10D : les villes de la region
+	SeedFaiths(World);                                         // phase 11A : chacun garde la foi qu'il avait, et recoit une ecole
 	// Ordre du TABLEAU ; un flux par PNJ, derive de son Id : ajouter un PNJ ne change pas les autres.
 	for (int32 i = 0; i < World.Population.Num(); ++i)
@@ -976,4 +978,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
+	if (!ValidateFaith(World, OutError)) { return false; }
 	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidateTowns(World, OutError) || !ValidateJourneys(World, OutError) || !ValidateAdventure(World, OutError) || !ValidatePlayers(World, OutError) || !ValidatePlayerTrade(World, OutError)) { return false; }
 
@@ -1156,4 +1159,5 @@
 	case ENpcActivity::School:   return TEXT("Ecole");
 	case ENpcActivity::Serve:    return TEXT("Servir");
+	case ENpcActivity::Ceremony: return TEXT("Ceremonie");
 	default:                  return TEXT("?");
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDebt.cpp` (modifié)

Prêter avec gain et rompre un contrat dépendent maintenant de l'école.

```diff
--- avant
+++ apres
@@ -215,4 +215,5 @@
 		FSimLocation* Home = SimStock::Find(World, R->State.Home);
 		FSimLocation* To = DebCreditorPlace(World, D);
+		if (Best != Forget) { TabooBroken(World, Debtor, ETaboo::BreakContract); }   // phase 11A
 		if (Best != Forget && C) { WitnessHome(World, C->State.Home, EFactType::DoesNotPay, Debtor, Creditor.Value); }
 		if (Best == Forget)
@@ -335,5 +336,5 @@
 				if (Guarantor.IsValid()) { Risk /= 2; }
 			}
-			const bool bGain = !bFree && ValueAt(World, L, ESimValue::Faith) < Rules.PiousFrom;
+			const bool bGain = !bFree && LendsForGain(World, L);
 			const int32 Will = 480 + 5 * Opinion + (bKin ? 150 : 0) + 2 * PersonalityAt(World, L, EPersonalityAxis::Loyalty)
 				+ (bGain ? 100 + 3 * (ValueAt(World, L, ESimValue::Money) - 50) : 3 * (ValueAt(World, L, ESimValue::Faith) - 50)) - Risk;
@@ -348,4 +349,5 @@
 			const EDebtUnit Unit = bGrain ? EDebtUnit::GrainKg : EDebtUnit::Deniers;
 			if (!AddDebt(World, Asker, Lender.Id, Written, Want, Unit, NextDueDay(World), Guarantor)) { return; }
+			if (bGain) { TabooBroken(World, Lender.Id, ETaboo::LendForGain); }
 			if (bGrain) { World.DebtStats.GrainLent += DebMoveGrain(World, *From, *To, Want); }
 			else { PayMoney(*From, *To, Want); World.DebtStats.PrivateLent += Want; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp` (modifié)

Le lieu sacré ne paie pas la taxe de la ville.

```diff
--- avant
+++ apres
@@ -1273,5 +1273,5 @@
 		for (FSimLocation& L : World.Locations)
 		{
-			if (L.Id == Hall->Id) { continue; }
+			if (L.Id == Hall->Id || L.Id == World.Cult.Place) { continue; }   // le lieu sacre ne paie pas la taille
 			const int64 Needed = L.Kind == ELocationKind::House ? (int64)E.StartPursePerMouth * L.Mouths : (int64)E.StartShopBox;
 			PayMoney(L, *Hall, FMath::Max<int64>(0, L.Money - Needed) * E.TaxPerMilleMonth / EcoOne);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp` (modifié)

Une seule valeur de foi ; les deuils, moissons et crues demandent une explication.

```diff
--- avant
+++ apres
@@ -266,4 +266,6 @@
 		case EFeelingCause::TookLife:         return World.Conflict.Plot.GuiltDays;
 		case EFeelingCause::Lacking:          return 30;
+		case EFeelingCause::Sin:              return 15;
+		case EFeelingCause::Prayed:           return 4;
 		case EFeelingCause::Contagion:
 			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
@@ -673,5 +675,7 @@
 	const FEmotionRules& E = World.Emotion;
 	const int32 Fragility = FMath::Clamp(500 + (PersonalityAt(World, Record, EPersonalityAxis::Sociability) - PersonalityAt(World, Record, EPersonalityAxis::Discipline)) * 5 / 2, 0, EmoOne);
-	return E.GriefMinDays + E.GriefExtraDays * Fragility / EmoOne;
+	const int32 Days = E.GriefMinDays + E.GriefExtraDays * Fragility / EmoOne;
+	const FSimFaith* F = World.Faiths.Num() > 0 && FaithOn(World) ? FaithOf(World, Record) : nullptr;   // phase 11A : celui qui croit se console
+	return !F ? Days : F->Faith >= 70 ? Days * 8 / 10 : F->Faith < 15 ? Days * 12 / 10 : Days;
 }
 
@@ -691,7 +695,9 @@
 int32 ValueAt(const FSimWorld& World, const FNpcRecord& Record, ESimValue Value)
 {
-	const int32 Birth = BirthValue(World, Record, Value);
+	const FSimFaith* F = FaithOf(World, Record);                // phase 11A : la foi vit dans Faiths ; l'ecole pese sur le reste
+	if (F && Value == ESimValue::Faith) { return F->Faith; }
+	const int32 Birth = BirthValue(World, Record, Value) + (F ? FaithValueBonus(World, *F, (int32)Value) : 0);
 	const int32 i = EmoMarksIndexOf(World, Record);
-	return i == INDEX_NONE ? Birth : FMath::Clamp(Birth + World.LifeMarks[i].ValueDrift[(int32)Value], 0, 100);
+	return i == INDEX_NONE ? FMath::Clamp(Birth, 0, 100) : FMath::Clamp(Birth + World.LifeMarks[i].ValueDrift[(int32)Value], 0, 100);
 }
 
@@ -898,4 +904,5 @@
 {
 	if (!World.Emotion.bEnabled || Points == 0 || (int32)Value >= (int32)ESimValue::Count) { return; }
+	if (Value == ESimValue::Faith && World.Faiths.Num() > 0) { DriftFaith(World, Id, Points); return; }
 	FSimLifeMarks& M = EmoMarksOf(World, Id);
 	const int32 Cap = World.Emotion.DriftCap;
@@ -1014,4 +1021,5 @@
 	}
 
+	FaithOnBurial(World, DeadId);
 	for (const FMourner& M : Mourners)
 	{
@@ -1023,4 +1031,8 @@
 		AddFeeling(World, M.Id, EEmotion::Grief, Force, M.Cause, DeadId.Value);
 		if (M.Cause == EFeelingCause::DeathOfSpouse) { AddFeeling(World, M.Id, EEmotion::Loneliness, E.WidowLoneliness, EFeelingCause::Widowed, DeadId.Value); }
+		if (M.Cause == EFeelingCause::DeathOfChild || M.Cause == EFeelingCause::DeathOfSpouse || M.Cause == EFeelingCause::DeathOfParent)   // phase 11A
+		{
+			FaithOnEvent(World, M.Id, M.Cause == EFeelingCause::DeathOfChild ? EFaithEvent::DeathOfChild : M.Cause == EFeelingCause::DeathOfSpouse ? EFaithEvent::DeathOfSpouse : EFaithEvent::DeathOfParent, DeadId.Value);
+		}
 		if (M.Cause == EFeelingCause::DeathOfChild) { DriftPersonality(World, M.Id, EPersonalityAxis::Sociability, E.ChildDeathSociability); }
 		if (bFamine && World.FindNpc(M.Id) && World.FindNpc(M.Id)->State.Home == Home)
@@ -1080,4 +1092,5 @@
 			AddFeeling(World, Id, EEmotion::Joy, E.GoodHarvestJoy, EFeelingCause::GoodHarvest, 0);
 			AddFeeling(World, Id, EEmotion::Pride, E.GoodHarvestPride, EFeelingCause::GoodHarvest, 0);
+			FaithOnEvent(World, Id, EFaithEvent::GoodHarvest);
 			if (Ratio >= E.HopeHarvestPerMille) { AddFeeling(World, Id, EEmotion::Hope, E.HarvestHope, EFeelingCause::GoodHarvest, 0); }
 		}
@@ -1085,4 +1098,5 @@
 		{
 			AddFeeling(World, Id, EEmotion::Grief, E.BadHarvestGrief, EFeelingCause::BadHarvest, 0);
+			FaithOnEvent(World, Id, EFaithEvent::BadHarvest);
 		}
 	}
@@ -1116,4 +1130,5 @@
 	{
 		AddPhobia(World, Id, EPhobiaKind::Water, Cell, World.Emotion.WaterPhobiaRadiusM / SimLand::CellMeters, World.Emotion.PhobiaForceStart);
+		FaithOnEvent(World, Id, EFaithEvent::Flood);
 	}
 }
@@ -1172,4 +1187,5 @@
 	AddFeeling(World, Id, EEmotion::Shame, World.Emotion.BetrayAlms * Honour / 100, EFeelingCause::Alms, 0);
 	DriftValue(World, Id, ESimValue::Honour, -1);
+	TabooBroken(World, Id, ETaboo::Beg);
 }
 
@@ -1680,5 +1696,6 @@
 	if (!World.Emotion.bEnabled) { return Urgency; }
 	// Trahir une valeur coute AVANT l'acte : avec 100 d'honneur, il reste 70 % de l'attrait. La faim finit par l'emporter.
-	return Urgency * (EmoOne - World.Emotion.AlmsHonourWeight * ValueAt(World, R, ESimValue::Honour)) / EmoOne;
+	const int32 Taboo = R.State.HungryDays >= 3 ? 0 : FMath::Min(700, TabooCost(World, R, ETaboo::Beg));   // phase 11A
+	return (int32)((int64)Urgency * (EmoOne - World.Emotion.AlmsHonourWeight * ValueAt(World, R, ESimValue::Honour)) / EmoOne * (EmoOne - Taboo) / EmoOne);
 }
 
@@ -1858,5 +1875,5 @@
 		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
 		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation"), TEXT("le jeu"), TEXT("un metier refuse"),
-		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un"), TEXT("il manque de tout") };
+		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un"), TEXT("il manque de tout"), TEXT("un interdit brise"), TEXT("une ceremonie") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
 	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFaith.cpp` (nouveau fichier)

Le cœur : écoles, interdits, explications, changements, sauvegarde.

```diff
--- avant
+++ apres
@@ -0,0 +1,878 @@
+#include "Sim/SimFaith.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimArchive.h"
+#include "Catalog/SimCatalog.h"
+#include "Random/SimSeed.h"
+#include "Dom/JsonObject.h"
+#include "Misc/Crc.h"
+#include "Misc/FileHelper.h"
+#include "Misc/Paths.h"
+#include "Serialization/JsonReader.h"
+#include "Serialization/JsonSerializer.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogSimFaith, Log, All);
+
+// Phase 11A : les ecoles, la foi de chacun, expliquer, changer. Le clerge et le lieu sacre : SimCult.cpp. Noms prefixes "Fth".
+namespace
+{
+	constexpr int32 FthOne = 1000;
+	int32 FthToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 FthDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Faith), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	int32 FthIndex(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const UPTRINT Base = (UPTRINT)World.Population.GetData(), At = (UPTRINT)&R;
+		if (At >= Base && At < Base + (UPTRINT)World.Population.Num() * sizeof(FNpcRecord)) { return (int32)((At - Base) / sizeof(FNpcRecord)); }
+		const int32* i = World.IndexById.Find(R.Identity.Id.Value);
+		return i ? *i : INDEX_NONE;
+	}
+
+	FSimFaith* FthOf(FSimWorld& World, FNpcId Id)
+	{
+		const int32* i = World.IndexById.Find(Id.Value);
+		return i && World.Faiths.IsValidIndex(*i) ? &World.Faiths[*i] : nullptr;
+	}
+
+	const TCHAR* const FthTabooKeys[] = { TEXT("None"), TEXT("Drink"), TEXT("StrikeFirst"), TEXT("ClearLand"), TEXT("Beg"), TEXT("InformOnFriend"), TEXT("FalseWitness"),
+		TEXT("WorkRestDay"), TEXT("LendForGain"), TEXT("RefuseHelp"), TEXT("BreakContract"), TEXT("WelcomeBearer") };
+	static_assert(UE_ARRAY_COUNT(FthTabooKeys) == (int32)ETaboo::Count, "une cle par interdit");
+	const TCHAR* const FthExplainKeys[] = { TEXT("Natural"), TEXT("Magic"), TEXT("Fault"), TEXT("Balance"), TEXT("Trial"), TEXT("Culprit"), TEXT("Abandoned") };
+	static_assert(UE_ARRAY_COUNT(FthExplainKeys) == (int32)EExplain::Count, "une cle par explication");
+	const TCHAR* const FthTraitKeys[] = { TEXT("Courage"), TEXT("Ambition"), TEXT("Sociability"), TEXT("Aggressiveness"), TEXT("Honesty"), TEXT("Curiosity"), TEXT("Discipline"), TEXT("Loyalty") };
+	static_assert(UE_ARRAY_COUNT(FthTraitKeys) == (int32)EPersonalityAxis::Count, "une cle par axe");
+	struct FFthLean { const TCHAR* Key; EActivityOption Option; };
+	const FFthLean FthLeans[] = { { TEXT("Craft"), EActivityOption::Craft }, { TEXT("Field"), EActivityOption::Field }, { TEXT("Help"), EActivityOption::Help },
+		{ TEXT("Relax"), EActivityOption::Relax }, { TEXT("Idle"), EActivityOption::Idle }, { TEXT("Visit"), EActivityOption::Visit }, { TEXT("Mourn"), EActivityOption::Mourn } };
+
+	int32 FthHabit(const FSimWorld& World, const FNpcRecord& R)
+	{
+		return FMath::Clamp((R.GetAgeYears(World.Now) - 14) * World.FaithRules.HabitPerYear, 0, World.FaithRules.HabitMax);
+	}
+
+	bool FthIsClergy(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FSimJobDef* Job = FindJob(World, R.State.Job);
+		return Job && Job->bClergy;
+	}
+
+	// Il ne croit plus. Le cacher n'a d'interet que la ou l'on juge, ou s'il a une charge a perdre.
+	void FthLoseBelief(FSimWorld& World, FNpcId Id)
+	{
+		FSimFaith* F = FthOf(World, Id);
+		const FNpcRecord* R = World.FindNpc(Id);
+		const FSchoolDef* Was = F ? SchoolDef(World, F->School) : nullptr;
+		if (!F || !R || !Was) { return; }
+		const bool bClergy = FthIsClergy(World, *R);
+		const FNpcId Priest = FindClergy(World);
+		const FNpcRecord* P = Priest.IsValid() ? World.FindNpc(Priest) : nullptr;
+		const int32 Gaze = IsCivilised(World) ? 0 : 100 + World.Cult.DominantShare / 4 + (P ? FMath::Max(0, PersonalityAt(World, *P, EPersonalityAxis::Aggressiveness)) * 2 : 0);
+		const int32 Lie = 250 + 2 * PersonalityAt(World, *R, EPersonalityAxis::Honesty) + 2 * PersonalityAt(World, *R, EPersonalityAxis::Courage);
+		F->School = FaithSchool::None;
+		F->Flags &= (uint8)~(FaithFlag::Bearer | FaithFlag::Pupil);
+		if (bClergy || (Gaze > 0 && Gaze > Lie))                   // personne ne juge : rien a cacher, meme pour un menteur
+		{
+			F->Flags |= FaithFlag::Pretends;
+			++World.FaithStats.Pretenders;
+			const FSimJobDef* Job = FindJob(World, R->State.Job);
+			World.FaithStats.Pretender = FString::Printf(TEXT("jour %d : %u (%s, %d ans) ne croit plus a %s, foi %d. Il le cache : peur du regard %d, poids du mensonge %d%s."), FthToday(World), Id.Value,
+				Job ? *Job->Name : TEXT("sans metier"), R->GetAgeYears(World.Now), *Was->Id.ToString(), F->Faith, Gaze, Lie, bClergy ? TEXT(" ; il a une charge a perdre") : TEXT(""));
+			return;
+		}
+		if (!IsCivilised(World)) { WitnessHome(World, R->State.Home, EFactType::Unbeliever, Id, 0); }
+	}
+
+	// Celui qu'il admire le plus parmi ses proches, d'une autre ecole.
+	FNpcId FthAdmired(const FSimWorld& World, FNpcId Id, int32& OutOpinion)
+	{
+		OutOpinion = 0;
+		FNpcId Best;
+		const int32* Me = World.IndexById.Find(Id.Value);
+		if (!Me || !World.Faiths.IsValidIndex(*Me) || !World.CloseOfIndex.IsValidIndex(*Me)) { return Best; }
+		for (const FSimLinkRef& L : World.CloseOfIndex[*Me].Link)
+		{
+			if (!World.Faiths.IsValidIndex(L.Target)) { continue; }
+			const FSimFaith& O = World.Faiths[L.Target];
+			const FNpcRecord& R = World.Population[L.Target];
+			if (O.School == World.Faiths[*Me].School || !SchoolDef(World, O.School) || O.Faith < 50 || !IsSimulatedNpc(R)) { continue; }
+			const int32 Opinion = GetOpinion(World, Id, R.Identity.Id, World.Now);
+			if (Opinion > OutOpinion || (Opinion == OutOpinion && Best.IsValid() && R.Identity.Id.Value < Best.Value)) { OutOpinion = Opinion; Best = R.Identity.Id; }
+		}
+		return Best;
+	}
+
+	void FthCount(FSimWorld& World)
+	{
+		int32 Same = 0, All = 0;
+		for (int32 i = 0; i < World.Faiths.Num() && i < World.Population.Num(); ++i)
+		{
+			if (!IsSimulatedNpc(World.Population[i])) { continue; }
+			++All;
+			Same += World.Faiths[i].School == World.Cult.Dominant ? 1 : 0;
+		}
+		World.Cult.DominantShare = All > 0 ? Same * FthOne / All : 0;
+	}
+
+	uint8 FthPotential(const FSimWorld& World, uint64 Seed)   // le produit de deux tirages : beaucoup de petits, peu de grands
+	{
+		return (uint8)(FthDraw(World, 1, Seed, 1, 100) * FthDraw(World, 1, Seed, 2, 100) / 100);
+	}
+
+	// Les nouveau-nes, et ceux que la population a gagnes depuis hier.
+	void FthNewcomers(FSimWorld& World)
+	{
+		for (int32 i = World.Faiths.Num(); i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			FSimFaith F;
+			F.Faith = (uint8)FMath::Clamp(BirthValue(World, R, ESimValue::Faith), 0, 100);
+			F.Potential = FthPotential(World, R.Identity.Seed);
+			const FSimFaith* Best = nullptr;
+			for (const FNpcId P : { R.Identity.Mother, R.Identity.Father })
+			{
+				const int32* k = P.IsValid() ? World.IndexById.Find(P.Value) : nullptr;
+				if (k && *k < i && (!Best || World.Faiths[*k].Faith > Best->Faith)) { Best = &World.Faiths[*k]; }
+			}
+			if (Best) { F.School = Best->School; F.Faith = (uint8)(((int32)F.Faith + Best->Faith) / 2); }
+			else if (R.Identity.Kind == ENpcKind::Npc) { F.School = World.Cult.Dominant; }
+			World.Faiths.Add(F);
+		}
+	}
+
+	// Un point par an vers les siens ; a quatorze ans, un enfant de deux ecoles choisit ; l'ecole faconne un peu.
+	void FthNewYear(FSimWorld& World)
+	{
+		TArray<int32> Sum, Num;
+		Sum.SetNumZeroed(World.Locations.Num());
+		Num.SetNumZeroed(World.Locations.Num());
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			const int32 h = (int32)R.State.Home.Value - 1;
+			if (IsSimulatedNpc(R) && Sum.IsValidIndex(h)) { Sum[h] += World.Faiths[i].Faith; ++Num[h]; }
+		}
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			const int32 h = (int32)R.State.Home.Value - 1;
+			if (!IsSimulatedNpc(R) || !Num.IsValidIndex(h) || Num[h] == 0) { continue; }
+			FSimFaith& F = World.Faiths[i];
+			const FNpcId Id = R.Identity.Id;
+			const int32 Age = R.GetAgeYears(World.Now);
+			World.FaithStats.AdultYears += Age >= 16 ? 1 : 0;
+			F.Flags &= (uint8)~FaithFlag::Changed;
+			const int32 Gap = Sum[h] / Num[h] - F.Faith;
+			if (FMath::Abs(Gap) > World.FaithRules.HomeGap) { F.Faith = (uint8)(F.Faith + (Gap > 0 ? 1 : -1)); }
+			if (Age == 14)
+			{
+				const FSimFaith* M = R.Identity.Mother.IsValid() ? FthOf(World, R.Identity.Mother) : nullptr;
+				const FSimFaith* D = R.Identity.Father.IsValid() ? FthOf(World, R.Identity.Father) : nullptr;
+				if (M && D && M->School != D->School) { F.School = GetOpinion(World, Id, R.Identity.Mother, World.Now) >= GetOpinion(World, Id, R.Identity.Father, World.Now) ? M->School : D->School; }
+			}
+			const FSchoolDef* S = SchoolDef(World, F.School);
+			if (!S || Age < 14 || F.Faith < World.FaithRules.BearerFaith || FthDraw(World, 2, Id.Value, (uint64)FthToday(World)) >= 250) { continue; }
+			for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { DriftPersonality(World, Id, (EPersonalityAxis)a, S->Traits[a]); }
+		}
+	}
+
+	// Les porteurs, une fois par mois : parfois, quelqu'un voit.
+	void FthSigns(FSimWorld& World)
+	{
+		const FFaithRules& X = World.FaithRules;
+		const int32 Num = World.Population.Num();
+		for (int32 i = 0; i < Num; ++i)
+		{
+			FSimFaith& F = World.Faiths[i];
+			if (F.Potential < X.BearerPotential && !F.Has(FaithFlag::Bearer)) { continue; }
+			const FNpcRecord& R = World.Population[i];
+			const FNpcId Id = R.Identity.Id;
+			const bool bIs = IsSimulatedNpc(R) && F.Potential >= X.BearerPotential && F.Faith >= X.BearerFaith && SchoolDef(World, F.School) && R.GetAgeYears(World.Now) >= 16;
+			F.Flags = (uint8)(bIs ? F.Flags | FaithFlag::Bearer : F.Flags & ~FaithFlag::Bearer);
+			if (!bIs || !X.bProofs || FthDraw(World, 3, Id.Value, (uint64)FthToday(World)) >= X.SignPerMille) { continue; }
+			++World.FaithStats.Signs;
+			TArray<FNpcId, TInlineAllocator<16>> Near;                 // ses proches, et ceux de sa maison
+			if (World.CloseOfIndex.IsValidIndex(i))
+			{
+				for (const FSimLinkRef& L : World.CloseOfIndex[i].Link)
+				{
+					if (World.Population.IsValidIndex(L.Target) && IsSimulatedNpc(World.Population[L.Target])) { Near.AddUnique(World.Population[L.Target].Identity.Id); }
+				}
+			}
+			for (const FNpcRecord& O : World.Population)
+			{
+				if (O.State.Home == R.State.Home && O.Identity.Id != Id && IsSimulatedNpc(O) && O.GetAgeYears(World.Now) >= 14) { Near.AddUnique(O.Identity.Id); }
+			}
+			if (Near.Num() > 0) { FaithProof(World, Near[FthDraw(World, 4, Id.Value, (uint64)FthToday(World), Near.Num() - 1)], Id); }
+		}
+	}
+
+	// Un secret pese : il le dit a un ami.
+	void FthConfide(FSimWorld& World)
+	{
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcId Id = World.Population[i].Identity.Id;
+			if (!World.Faiths[i].Has(FaithFlag::Pretends) || !IsSimulatedNpc(World.Population[i]) || FthDraw(World, 5, Id.Value, (uint64)FthToday(World)) >= World.FaithRules.ConfidePerMille) { continue; }
+			TArray<FNpcId> Friends;
+			FriendsOf(World, Id, Friends);
+			const FNpcId* To = Friends.FindByPredicate([&World, Id](const FNpcId& F) { return TrustPerMille(World, Id, F) >= 600; });
+			if (!To) { continue; }
+			WitnessFact(World, *To, EFactType::Unbeliever, Id, 0);
+			++World.FaithStats.Confided;
+		}
+	}
+}
+
+// =====================================================================
+//  Le livre des ecoles
+// =====================================================================
+bool ParseSchools(const FString& Json, FSchoolBook& Out, TArray<FString>& OutErrors)
+{
+	const int32 Before = OutErrors.Num();
+	TArray<TSharedPtr<FJsonValue>> Rows;
+	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
+	if (!FJsonSerializer::Deserialize(Reader, Rows)) { OutErrors.Add(TEXT("Religions.json : JSON illisible")); return false; }
+	for (int32 i = 0; i < Rows.Num(); ++i)
+	{
+		const TSharedPtr<FJsonObject>* Obj = nullptr;
+		if (!Rows[i].IsValid() || !Rows[i]->TryGetObject(Obj)) { OutErrors.Add(FString::Printf(TEXT("Ecole %d : une fiche est attendue"), i)); continue; }
+		FSchoolDef S;
+		FString Id, Power;
+		(*Obj)->TryGetStringField(TEXT("Id"), Id);
+		S.Id = FName(*Id);
+		if (Id.IsEmpty() || Out.List.ContainsByPredicate([&S](const FSchoolDef& X) { return X.Id == S.Id; })) { OutErrors.Add(FString::Printf(TEXT("Ecole %d : Id vide ou en double"), i)); }
+		(*Obj)->TryGetStringField(TEXT("Power"), Power);
+		for (uint8 p = 1; p < (uint8)EPowerSource::Count; ++p) { if (Power == PowerKey((EPowerSource)p)) { S.Power = (EPowerSource)p; } }
+		if (S.Power == EPowerSource::None) { OutErrors.Add(FString::Printf(TEXT("Ecole '%s' : Power inconnu"), *Id)); }
+		auto Whole = [&OutErrors, &Id](const TSharedPtr<FJsonObject>& In, const TCHAR* Field, int32& Value, int32 Min, int32 Max)
+		{
+			if (!In->HasField(Field)) { return; }
+			double V = 0;
+			if (!In->TryGetNumberField(Field, V) || V != FMath::FloorToDouble(V) || V < Min || V > Max)
+			{
+				OutErrors.Add(FString::Printf(TEXT("Ecole '%s' : %s doit etre un entier de %d a %d"), *Id, Field, Min, Max));
+				return;
+			}
+			Value = (int32)V;
+		};
+		Whole(*Obj, TEXT("FeastMonth"), S.FeastMonth, 1, 12);
+		Whole(*Obj, TEXT("FeastDay"), S.FeastDay, 1, 31);
+		Whole(*Obj, TEXT("Share"), S.Share, 1, 1000);
+		const TSharedPtr<FJsonObject>* Sub = nullptr;
+		if ((*Obj)->TryGetObjectField(TEXT("Values"), Sub))
+		{
+			static const TCHAR* const Keys[4] = { TEXT("Honour"), TEXT("Faith"), TEXT("Family"), TEXT("Money") };
+			for (int32 v = 0; v < 4; ++v) { Whole(*Sub, Keys[v], S.Values[v], -20, 20); }
+		}
+		if ((*Obj)->TryGetObjectField(TEXT("Traits"), Sub)) { for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { Whole(*Sub, FthTraitKeys[a], S.Traits[a], -2, 2); } }
+		if ((*Obj)->TryGetObjectField(TEXT("Explain"), Sub)) { for (int32 e = 0; e < (int32)EExplain::Count; ++e) { Whole(*Sub, FthExplainKeys[e], S.Explain[e], -400, 400); } }
+		if ((*Obj)->TryGetObjectField(TEXT("Lean"), Sub)) { for (const FFthLean& L : FthLeans) { Whole(*Sub, L.Key, S.Lean[(int32)L.Option], -150, 150); } }
+		const TArray<TSharedPtr<FJsonValue>>* Taboos = nullptr;
+		if ((*Obj)->TryGetArrayField(TEXT("Taboos"), Taboos))
+		{
+			for (const TSharedPtr<FJsonValue>& V : *Taboos)
+			{
+				const TSharedPtr<FJsonObject>* T = nullptr;
+				FString Act;
+				if (!V.IsValid() || !V->TryGetObject(T) || !(*T)->TryGetStringField(TEXT("Act"), Act)) { OutErrors.Add(FString::Printf(TEXT("Ecole '%s' : un interdit sans Act"), *Id)); continue; }
+				bool bInactive = false;
+				(*T)->TryGetBoolField(TEXT("bInactive"), bInactive);
+				FTabooRule Rule;
+				Rule.Name = FName(*Act);
+				Whole(*T, TEXT("Weight"), Rule.Weight, 1, 1000);
+				for (int32 k = 1; k < (int32)ETaboo::Count; ++k) { if (Act == FthTabooKeys[k]) { Rule.Act = (ETaboo)k; } }
+				if (Rule.Act == ETaboo::None && !bInactive) { OutErrors.Add(FString::Printf(TEXT("Ecole '%s' : le code ne connait pas l'interdit '%s' ; note-le bInactive"), *Id, *Act)); }
+				if (Rule.Act != ETaboo::None && !bInactive) { S.TabooWeight[(int32)Rule.Act] = Rule.Weight; }
+				S.Taboos.Add(Rule);
+			}
+		}
+		Out.List.Add(S);
+	}
+	if (Out.List.Num() == 0 || Out.List.Num() > 250) { OutErrors.Add(TEXT("Religions.json : de 1 a 250 ecoles")); }
+	return OutErrors.Num() == Before;
+}
+
+TSharedPtr<const FSchoolBook> LoadDefaultSchools()
+{
+	static TSharedPtr<const FSchoolBook> Cached;
+	if (Cached.IsValid()) { return Cached; }
+	TSharedPtr<FSchoolBook> Book = MakeShared<FSchoolBook>();
+	FString Text;
+	TArray<FString> Errors;
+	const FString Path = FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Religions.json"));
+	if (!FFileHelper::LoadFileToString(Text, *Path) || !ParseSchools(Text, *Book, Errors))
+	{
+		for (const FString& E : Errors) { UE_LOG(LogSimFaith, Error, TEXT("%s"), *E); }
+		UE_LOG(LogSimFaith, Warning, TEXT("%s absent ou refuse : aucune religion"), *Path);
+		Book->List.Reset();
+	}
+	Cached = Book;
+	return Cached;
+}
+
+// =====================================================================
+//  Lire
+// =====================================================================
+bool FaithRuled(const FSimWorld& World)
+{
+	return World.FaithRules.bEnabled && CraftOn(World) && World.Lord.bEnabled && World.Market.bEnabled && World.Catalog.IsValid();
+}
+
+bool FaithOn(const FSimWorld& World) { return World.Cult.bSeeded && World.bDailyLifeEnabled && World.Faiths.Num() > 0 && World.Schools.IsValid() && FaithRuled(World); }
+
+const FSimFaith* FaithOf(const FSimWorld& World, const FNpcRecord& R)
+{
+	if (World.Faiths.Num() == 0) { return nullptr; }
+	const int32 i = FthIndex(World, R);
+	return World.Faiths.IsValidIndex(i) ? &World.Faiths[i] : nullptr;
+}
+
+const FSchoolDef* SchoolDef(const FSimWorld& World, uint8 School)
+{
+	return World.Schools.IsValid() && World.Schools->List.IsValidIndex((int32)School - 1) ? &World.Schools->List[(int32)School - 1] : nullptr;
+}
+
+uint8 SchoolByName(const FSimWorld& World, FName Id)
+{
+	const int32 i = World.Schools.IsValid() ? World.Schools->List.IndexOfByPredicate([Id](const FSchoolDef& S) { return S.Id == Id; }) : INDEX_NONE;
+	return i == INDEX_NONE ? FaithSchool::None : (uint8)(i + 1);
+}
+
+EPowerSource PowerOfSchool(const FSimWorld& World, uint8 School)
+{
+	const FSchoolDef* S = SchoolDef(World, School);
+	return S ? S->Power : EPowerSource::None;
+}
+
+FString SchoolText(const FSimWorld& World, uint8 School, ENameForm Form)
+{
+	if (const FSchoolDef* S = SchoolDef(World, School)) { return SchoolName(S->Id, Form); }
+	return SchoolName(School == FaithSchool::Many ? FName(TEXT("Many")) : FName(TEXT("None")), Form == ENameForm::One ? ENameForm::One : ENameForm::The);
+}
+
+bool MayStartReligiousHostility(const FSimWorld& World, uint8 School)
+{
+	const EPowerSource P = PowerOfSchool(World, School);
+	return P != EPowerSource::None && P != EPowerSource::Ki;       // le ki se defend, il ne commence jamais. Qui ne croit a rien n'a pas de foi a imposer
+}
+
+int32 SeesConjuredPerMille(int32 Learning, int32 Letters) { return FMath::Clamp((Learning + Letters) * 5, 0, 950); }
+
+bool IsCivilised(const FSimWorld& World)
+{
+	const FCountryDef& C = CountryOf(World);
+	return C.Learning >= World.FaithRules.CivilFrom && C.Tolerance >= World.FaithRules.CivilFrom;
+}
+
+int32 TabooCost(const FSimWorld& World, const FNpcRecord& R, ETaboo Act)
+{
+	if (World.Faiths.Num() == 0 || !FaithOn(World)) { return 0; }
+	const FSimFaith* F = FaithOf(World, R);
+	const FSchoolDef* S = F ? SchoolDef(World, F->School) : nullptr;
+	const int32 Weight = S ? S->TabooWeight[(int32)Act] : 0;
+	if (Weight == 0) { return 0; }
+	// Plein poids au milieu des siens ; la moitie au moins, car lui, il sait.
+	const int32 Seen = F->School == World.Cult.Dominant ? 500 + World.Cult.DominantShare / 2 : 500;
+	return (int32)F->Faith * Weight / 100 * Seen / FthOne;
+}
+
+int32 FaithOptionPerMille(const FSimWorld& World, const FNpcRecord& R, const FActivityOption& O)
+{
+	const FSimFaith* F = FaithOf(World, R);
+	const FSchoolDef* S = F ? SchoolDef(World, F->School) : nullptr;
+	if (!S) { return FthOne; }
+	int32 Weight = FthOne + S->Lean[(int32)O.Option] * F->Faith / 100;
+	if (O.Option == EActivityOption::Relax) { Weight -= TabooCost(World, R, ETaboo::Drink); }
+	return FMath::Clamp(Weight, 200, 1150);
+}
+
+int32 RestDayWeight(const FSimWorld& World, const FNpcRecord& R)
+{
+	if (World.Faiths.Num() == 0 || !FaithOn(World)) { return FthOne; }
+	const FSimFaith* F = FaithOf(World, R);
+	const FSchoolDef* S = F ? SchoolDef(World, F->School) : nullptr;
+	const int32 Holy = S ? S->TabooWeight[(int32)ETaboo::WorkRestDay] : 0;
+	return Holy > 0 ? FthOne + Holy : S ? 700 : 300;
+}
+
+int32 FaithValueBonus(const FSimWorld& World, const FSimFaith& F, int32 Value)
+{
+	const FSchoolDef* S = F.School == FaithSchool::None ? nullptr : SchoolDef(World, F.School);
+	return S ? S->Values[Value] * F.Faith / 100 : 0;
+}
+
+int32 FaithAccord(const FSimWorld& World, const FNpcRecord& Decider, const FNpcRecord& Mine, const FNpcRecord& Suitor)
+{
+	if (!FaithOn(World)) { return 0; }
+	const FSimFaith* A = FaithOf(World, Mine);
+	const FSimFaith* B = FaithOf(World, Suitor);
+	const FSimFaith* D = FaithOf(World, Decider);
+	if (!A || !B || !D) { return 0; }
+	auto Shown = [&World](const FSimFaith& F) { return F.Has(FaithFlag::Pretends) ? World.Cult.Dominant : F.School; };   // on juge ce que l'on voit
+	const uint8 Sa = Shown(*A), Sb = Shown(*B);
+	if (Sa == Sb) { return 0; }
+	const EPowerSource Pa = PowerOfSchool(World, Sa), Pb = PowerOfSchool(World, Sb);
+	if (Pa == Pb) { return -50; }
+	if ((Pa == EPowerSource::None || Pb == EPowerSource::None) && IsCivilised(World)) { return 0; }
+	return -50 - 250 * (100 - CountryOf(World).Tolerance) / 100 * D->Faith / 100;
+}
+
+int32 TitheRate(const FSimWorld& World) { return World.Cult.bSeeded && World.Cult.Place.IsValid() && FaithRuled(World) ? CountryOf(World).Tithe : 0; }
+int32 OvenRate(const FSimWorld& World) { return FMath::Max(0, CountryOf(World).Oven - TitheRate(World) / 2); }
+
+bool LendsForGain(const FSimWorld& World, const FNpcRecord& R)
+{
+	const int32 Pious = World.Market.Debt.PiousFrom, Faith = ValueAt(World, R, ESimValue::Faith);
+	if (!FaithOn(World)) { return Faith < Pious; }
+	const FSimFaith* F = FaithOf(World, R);
+	const FSchoolDef* S = F ? SchoolDef(World, F->School) : nullptr;
+	return !S || S->TabooWeight[(int32)ETaboo::LendForGain] == 0 || Faith < Pious - 20;   // l'interdit appartient a certaines ecoles
+}
+
+void ApplyFaithRules(FSimWorld& World)
+{
+	if (!World.Schools.IsValid()) { World.Schools = LoadDefaultSchools(); }
+	if (!FaithRuled(World)) { return; }
+	World.Couple.bUnderFive = true;                                // de 30 a 50 pour mille, jamais plus
+	World.Couple.SameSexMarriagePerMille = IsBarbarous(CountryOf(World)) ? 0 : FthOne;
+}
+
+int32 MinorityPerMille(const FSimWorld& World)
+{
+	const EPowerSource Main = PowerOfSchool(World, World.Cult.Dominant);
+	int32 Other = 0, All = 0;
+	for (int32 i = 0; i < World.Faiths.Num() && i < World.Population.Num(); ++i)
+	{
+		if (!IsSimulatedNpc(World.Population[i])) { continue; }
+		++All;
+		const EPowerSource P = PowerOfSchool(World, World.Faiths[i].School);
+		Other += P != EPowerSource::None && P != Main ? 1 : 0;
+	}
+	return All > 0 ? Other * FthOne / All : 0;
+}
+
+// =====================================================================
+//  Bouger
+// =====================================================================
+void DriftFaith(FSimWorld& World, FNpcId Id, int32 Points)
+{
+	if (FSimFaith* F = FthOf(World, Id)) { F->Faith = (uint8)FMath::Clamp((int32)F->Faith + Points, 0, 100); }
+}
+
+void TabooBroken(FSimWorld& World, FNpcId Id, ETaboo Act)
+{
+	const FNpcRecord* R = World.Faiths.Num() > 0 ? World.FindNpc(Id) : nullptr;
+	const int32 Cost = R ? TabooCost(World, *R, Act) : 0;
+	if (Cost <= 0) { return; }
+	++World.FaithStats.Broken[(int32)Act];
+	const FNpcId Spouse = R->State.Spouse;
+	if (Cost >= 150) { AddFeeling(World, Id, EEmotion::Guilt, Cost, EFeelingCause::Sin, 0); }
+	const FNpcRecord* S = Spouse.IsValid() ? World.FindNpc(Spouse) : nullptr;
+	if (S && IsSimulatedNpc(*S) && TabooCost(World, *S, Act) > 0) { WitnessFact(World, Spouse, EFactType::BrokeTaboo, Id, 0); }   // celui qui partage sa foi le voit
+}
+
+bool ConsiderSchool(FSimWorld& World, FNpcId Id, uint8 New, int32 Pull)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	FSimFaith* F = FthOf(World, Id);
+	if (!FaithOn(World) || !R || !F || !SchoolDef(World, New) || F->School == New || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) < 14 || FthIsClergy(World, *R)) { return false; }
+	const FFaithRules& X = World.FaithRules;
+	bool bFamily = false;
+	for (const FNpcId K : { R->State.Spouse, R->Identity.Mother, R->Identity.Father })
+	{
+		const FNpcRecord* O = K.IsValid() ? World.FindNpc(K) : nullptr;
+		const FSimFaith* OF = O && IsSimulatedNpc(*O) ? FthOf(World, K) : nullptr;
+		bFamily |= OF && OF->School == F->School;
+	}
+	int32 Attach = X.FaithWeight * F->Faith + (bFamily ? X.FamilyWeight : 0) + FthHabit(World, *R);
+	const EPowerSource Old = PowerOfSchool(World, F->School), Now = PowerOfSchool(World, New);
+	if (Old != EPowerSource::None && Old != Now) { Attach *= X.PowerFactor; }
+	if (F->Has(FaithFlag::Bearer)) { Attach *= X.BearerFactor; }   // un porteur perd tout en changeant
+	if (Pull <= Attach) { return false; }
+	const FSchoolDef* Was = SchoolDef(World, F->School);
+	F->School = New;
+	F->Faith = (uint8)FMath::Clamp((int32)F->Faith, 40, 70);
+	F->Flags = (uint8)((F->Flags | FaithFlag::Changed) & ~(FaithFlag::Bearer | FaithFlag::Pretends | FaithFlag::Pupil));
+	(Old == EPowerSource::None || Old == Now ? World.FaithStats.SchoolChanges : World.FaithStats.PowerChanges) += 1;
+	World.FaithStats.Change = FString::Printf(TEXT("jour %d : %u quitte %s pour %s (attrait %d, attachement %d)."), FthToday(World), Id.Value,
+		Was ? *Was->Id.ToString() : TEXT("rien"), *SchoolDef(World, New)->Id.ToString(), Pull, Attach);
+	WitnessHome(World, R->State.Home, EFactType::ChangedFaith, Id, 0);
+	return true;
+}
+
+void FaithProof(FSimWorld& World, FNpcId Witness, FNpcId Bearer)
+{
+	const FNpcRecord* W = World.FindNpc(Witness);
+	FSimFaith* F = FthOf(World, Witness);
+	const FSimFaith* B = FthOf(World, Bearer);
+	if (!FaithOn(World) || !W || !F || !B || !SchoolDef(World, B->School)) { return; }
+	++World.FaithStats.Proofs;
+	F->Flags |= FaithFlag::SawProof;
+	const uint8 Theirs = B->School;
+	WitnessFact(World, Witness, EFactType::SawSign, Bearer, 0);
+	if (PowerOfSchool(World, Theirs) == PowerOfSchool(World, F->School)) { DriftFaith(World, Witness, 10); return; }
+	if (TabooCost(World, *W, ETaboo::WelcomeBearer) > 0) { MergeOpinion(World, Witness, Bearer, EOpinionReason::FaithGap, -15, 40, 5 * SimTime::Year); return; }
+	const int32 Pull = World.FaithRules.ProofPull + 3 * GetOpinion(World, Witness, Bearer, World.Now) + PersonalityAt(World, *W, EPersonalityAxis::Curiosity) + FthDraw(World, 6, Witness.Value, (uint64)World.Now, 200);
+	ConsiderSchool(World, Witness, Theirs, Pull);
+}
+
+void FaithOnMarriage(FSimWorld& World, FNpcId A, FNpcId B)
+{
+	if (!FaithOn(World)) { return; }
+	CultFee(World, A);
+	const FSimFaith* Fa = FthOf(World, A);
+	const FSimFaith* Fb = FthOf(World, B);
+	if (!Fa || !Fb || Fa->School == Fb->School) { return; }
+	const bool bAMoves = Fa->Faith != Fb->Faith ? Fa->Faith < Fb->Faith : A.Value > B.Value;   // le moins croyant y pense
+	const FNpcId Me = bAMoves ? A : B, Other = bAMoves ? B : A;
+	const uint8 To = bAMoves ? Fb->School : Fa->School;
+	ConsiderSchool(World, Me, To, 100 + 3 * GetOpinion(World, Me, Other, World.Now) + FthDraw(World, 22, Me.Value, Other.Value, 150));
+}
+
+void FaithOnEvent(FSimWorld& World, FNpcId Id, EFaithEvent Event, uint32 CauseId)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	const FSimFaith* F = FthOf(World, Id);
+	if (!FaithOn(World) || !R || !F || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) < 14) { return; }
+	const FFaithRules& X = World.FaithRules;
+	const int32 Today = FthToday(World);
+	const uint64 When = SimSeed::Combine((uint64)Today, CauseId);
+	const FSchoolDef* S = SchoolDef(World, F->School);
+	const int32 Faith = F->Faith;
+	if (Event == EFaithEvent::GoodHarvest)                         // il avait prie, et c'est arrive
+	{
+		if (S && FthDraw(World, 7, Id.Value, When) < X.ThankPerMille * Faith / 50) { DriftFaith(World, Id, 3 + FthDraw(World, 8, Id.Value, When, 7)); }
+		return;
+	}
+	const int32 Learning = CountryOf(World).Learning, Letters = LettersOf(World, Id);
+	const int32 Courage = PersonalityAt(World, *R, EPersonalityAxis::Courage), Discipline = PersonalityAt(World, *R, EPersonalityAxis::Discipline);
+	const bool bLand = Event == EFaithEvent::BadHarvest || Event == EFaithEvent::Flood;
+	const int32 Hit = Event == EFaithEvent::DeathOfChild ? 200 : Event == EFaithEvent::DeathOfSpouse ? 130 : bLand ? 40 : 50;
+
+	// 1) Expliquer. Les raisons sont gardees : la fiche les montre.
+	FSimExplanation E;
+	E.Npc = Id;
+	E.Day = Today;
+	E.CauseId = CauseId;
+	E.Event = (uint8)Event;
+	int32 Note[(int32)EExplain::Count];
+	Note[(int32)EExplain::Natural] = 130 + (Learning >= X.LearnedFrom ? X.LearnedBonus : Learning < X.IgnorantBelow ? -X.LearnedBonus : 0) + 2 * Letters + (Event == EFaithEvent::DeathOfParent ? 120 : 0);
+	Note[(int32)EExplain::Magic] = 40 + PersonalityAt(World, *R, EPersonalityAxis::Curiosity) / 2;
+	Note[(int32)EExplain::Fault] = 70 + Faith / 2 + PersonalityAt(World, *R, EPersonalityAxis::Honesty) / 2 + EmotionLevel(World, *R, EEmotion::Guilt) / 4;
+	Note[(int32)EExplain::Balance] = 40 + (bLand ? 120 : 0);
+	Note[(int32)EExplain::Trial] = 80 + Faith + (Courage + Discipline) / 2;
+	Note[(int32)EExplain::Culprit] = 20 + PersonalityAt(World, *R, EPersonalityAxis::Aggressiveness);
+	Note[(int32)EExplain::Abandoned] = S ? 40 + Hit - Faith / 2 - (Courage + Discipline) / 2 : -20000;   // on n'est pas abandonne par ce a quoi on ne croit pas
+	if (bLand && World.Weather.IsValid() && World.Weather->DayAt(Today).Cause == EWeatherCause::Conjured && FthDraw(World, 23, Id.Value, When) < SeesConjuredPerMille(Learning, Letters)) { Note[(int32)EExplain::Magic] += 2000; }   // il a vu juste
+	int32 Best = 0;
+	for (int32 e = 0; e < (int32)EExplain::Count; ++e)
+	{
+		Note[e] += S ? S->Explain[e] : e != (int32)EExplain::Natural ? -150 : 0;
+		Note[e] += FthDraw(World, 9 + e, Id.Value, When, 2 * X.Draw) - X.Draw;
+		E.Score[e] = (int16)FMath::Clamp(Note[e], -30000, 30000);
+		if (E.Score[e] > E.Score[Best]) { Best = e; }
+	}
+	const EExplain Choice = (EExplain)Best;
+	E.Choice = (uint8)Best;
+	++World.FaithStats.Explained[Best];
+
+	// 2) En tirer une conclusion.
+	const int32 Roll = FthDraw(World, 20, Id.Value, When);
+	switch (Choice)
+	{
+	case EExplain::Trial:
+	case EExplain::Fault:     E.Move = S ? (int8)(2 + Roll * 7 / FthOne) : 0; break;
+	case EExplain::Balance:   E.Move = S ? 2 : 0; break;
+	case EExplain::Abandoned: E.Move = (int8)-(5 + Hit / 20 + Roll * 6 / FthOne); break;
+	default: break;
+	}
+	DriftFaith(World, Id, E.Move);
+	const int32 After = FthOf(World, Id)->Faith;
+
+	// Le meme deuil, deux conclusions : c'est ainsi qu'un couple se separe sur la foi.
+	if (Event == EFaithEvent::DeathOfChild && R->State.Spouse.IsValid() && E.Move != 0)
+	{
+		for (int32 k = World.Explanations.Num() - 1; k >= 0 && World.Explanations[k].Day == Today; --k)
+		{
+			const FSimExplanation& O = World.Explanations[k];
+			const FSimFaith* OF = O.Npc == R->State.Spouse && O.CauseId == CauseId && (int32)O.Move * E.Move < 0 ? FthOf(World, O.Npc) : nullptr;
+			if (!OF) { continue; }
+			++World.FaithStats.Split;
+			World.FaithStats.Couple = FString::Printf(TEXT("jour %d : %u et %u perdent leur enfant %u. %u y voit : %s (foi %d, %+d). %u y voit : %s (foi %d, %+d)."), Today, O.Npc.Value, Id.Value, CauseId,
+				O.Npc.Value, ExplainName((EExplain)O.Choice), OF->Faith, (int32)O.Move, Id.Value, ExplainName(Choice), After, (int32)E.Move);
+			break;
+		}
+	}
+	if (World.Explanations.Num() >= X.KeepExplanations) { World.Explanations.RemoveAt(0, World.Explanations.Num() - X.KeepExplanations + 1); }
+	World.Explanations.Add(E);
+
+	if (Choice == EExplain::Culprit)                               // un soupcon, jamais une preuve : la justice garde ses regles
+	{
+		FNpcId Who;
+		int32 Least = -10;
+		for (const FOpinionModifier& M : World.Opinions)               // celui qu'il aimait deja le moins
+		{
+			if (M.Holder != Id || M.BaseValue >= 0) { continue; }
+			const FNpcRecord* O = World.FindNpc(M.Target);
+			const int32 V = O && IsSimulatedNpc(*O) && O->GetAgeYears(World.Now) >= 16 ? GetOpinion(World, Id, M.Target, World.Now) : 0;
+			if (V >= Least) { continue; }
+			const FSimFaith* Theirs = FaithOf(World, *O);              // accuser celui d'une autre foi : le ki ne commence jamais
+			if (Theirs && PowerOfSchool(World, Theirs->School) != PowerOfSchool(World, F->School) && !MayStartReligiousHostility(World, F->School)) { continue; }
+			Least = V;
+			Who = M.Target;
+		}
+		if (Who.IsValid()) { MergeOpinion(World, Id, Who, EOpinionReason::Blamed, -15, 45, 3 * SimTime::Year); }
+	}
+
+	// 3) Un choc : il ecoute celui qu'il admire. Decu, il l'ecoute davantage.
+	int32 Opinion = 0;
+	const FNpcId Model = FthAdmired(World, Id, Opinion);
+	const FSimFaith* M = Model.IsValid() ? FthOf(World, Model) : nullptr;
+	const bool bLost = Choice == EExplain::Abandoned;
+	const bool bChanged = M && ConsiderSchool(World, Id, M->School, (bLost ? 150 : 0) + (bLost ? 4 : 3) * Opinion + FthDraw(World, 21, Id.Value, When, 250));
+	if (bLost && !bChanged && Faith >= X.PretendBelow && After < X.PretendBelow) { FthLoseBelief(World, Id); }
+}
+
+// =====================================================================
+//  Au depart, et chaque nuit
+// =====================================================================
+void SeedFaiths(FSimWorld& World)
+{
+	if (!FaithRuled(World) || World.Cult.bSeeded || !World.Schools.IsValid() || World.Schools->List.Num() == 0) { return; }
+	const TArray<FSchoolDef>& List = World.Schools->List;
+	const FFaithRules& X = World.FaithRules;
+	// L'ecole du village : une religion par zone de quatre kilometres, puis une de ses ecoles.
+	World.Cult.Dominant = SchoolByName(World, X.ForcedSchool);
+	if (World.Cult.Dominant == FaithSchool::None)
+	{
+		const uint64 Land = FCrc::StrCrc32(*World.Country.ToString());
+		const uint64 Zone = SimSeed::Combine((uint64)(uint32)FMath::FloorToInt32(World.Town.OriginMeters.X / 4000.0), (uint64)(uint32)FMath::FloorToInt32(World.Town.OriginMeters.Y / 4000.0));
+		const EPowerSource Power = (EPowerSource)(1 + FthDraw(World, 30, Land, Zone, (int32)EPowerSource::Count - 2));
+		int32 Total = 0;
+		for (const FSchoolDef& S : List) { Total += S.Power == Power ? S.Share : 0; }
+		int32 Pick = Total > 0 ? FthDraw(World, 31, Land, Zone, Total - 1) : 0;
+		World.Cult.Dominant = 1;
+		for (int32 s = 0; s < List.Num() && Total > 0; ++s)
+		{
+			if (List[s].Power != Power) { continue; }
+			if (Pick < List[s].Share) { World.Cult.Dominant = (uint8)(s + 1); break; }
+			Pick -= List[s].Share;
+		}
+	}
+	const uint8 Main = World.Cult.Dominant;
+	const EPowerSource MainPower = List[Main - 1].Power;
+	TArray<uint8> Sisters, Others;
+	for (int32 s = 0; s < List.Num(); ++s) { if (s + 1 != Main) { (List[s].Power == MainPower ? Sisters : Others).Add((uint8)(s + 1)); } }
+	const int32 Kept = X.Same + X.Sister + X.Other;
+	const int32 Rest = IsCivilised(World) ? X.OpenRest : FMath::Max(0, FthOne - Kept);
+
+	TArray<FSimFaith> Out;
+	Out.SetNum(World.Population.Num());
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		FSimFaith& F = Out[i];
+		const uint64 Seed = R.Identity.Seed;
+		F.Faith = (uint8)FMath::Clamp(ValueAt(World, R, ESimValue::Faith), 0, 100);   // la valeur de la phase 7, sans la changer
+		F.Potential = FthPotential(World, Seed);
+		if (R.Identity.Kind != ENpcKind::Npc) { continue; }
+		// Un enfant suit celui de ses parents qui croit le plus. Les parents sont plus haut dans le tableau.
+		const FSimFaith* Parent = nullptr;
+		for (const FNpcId P : { R.Identity.Mother, R.Identity.Father })
+		{
+			const int32* k = P.IsValid() ? World.IndexById.Find(P.Value) : nullptr;
+			if (k && *k < i && (!Parent || Out[*k].Faith > Parent->Faith)) { Parent = &Out[*k]; }
+		}
+		const int32 Roll = FthDraw(World, 32, Seed, 0);
+		if (Parent) { F.School = Parent->School; }
+		else if (Roll < Rest) { F.School = FthDraw(World, 33, Seed, 0) < 500 ? FaithSchool::None : FaithSchool::Many; }
+		else
+		{
+			const int32 In = (Roll - Rest) * Kept / FMath::Max(1, FthOne - Rest);
+			const TArray<uint8>& From = In < X.Same + X.Sister ? Sisters : Others;
+			F.School = In < X.Same || From.Num() == 0 ? Main : From[FthDraw(World, 34, Seed, 0, From.Num() - 1)];
+		}
+		if (F.School == FaithSchool::None) { F.Faith = (uint8)FMath::Min<int32>(F.Faith, X.PretendBelow - 1); }
+	}
+	World.Faiths = MoveTemp(Out);
+	AddMissingWorkplaces(World);                                   // une ancienne sauvegarde n'a pas de lieu sacre
+	for (const FSimLocation& L : World.Locations) { if (L.PlaceType == FName(TEXT("Church"))) { World.Cult.Place = L.Id; break; } }
+	World.Cult.bSeeded = true;
+	FthCount(World);
+
+	// Le premier clerge : le plus croyant de l'ecole du village, un journalier s'il y en a.
+	FNpcId First;
+	int32 BestNote = MIN_int32, Living = 0;
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (!IsSimulatedNpc(R)) { continue; }
+		++Living;
+		const int32 Age = R.GetAgeYears(World.Now);
+		if (Age < 28 || Age > 55 || World.Faiths[i].School != Main || IsNoble(World, R)) { continue; }
+		const FSimJobDef* Job = FindJob(World, R.State.Job);
+		if (Job && Job->bEssential) { continue; }                  // le village a besoin de son meunier
+		const int32 N = World.Faiths[i].Faith * 4 + LettersOf(World, R.Identity.Id) + (!Job || Job->bLabourer ? 400 : Job->bWorksLand ? 100 : 0);
+		if (N > BestNote) { BestNote = N; First = R.Identity.Id; }
+	}
+	if (First.IsValid() && Living >= 150) { AppointClergy(World, First); }
+}
+
+void FaithVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!FaithRuled(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Faith);
+	if (!World.Cult.bSeeded) { SeedFaiths(World); }
+	if (!FaithOn(World)) { return; }
+	FthNewcomers(World);
+	if (Date.DayOfYear == 0) { FthNewYear(World); }
+	if (Date.DayOfMonth == 1) { FthCount(World); FthSigns(World); FthConfide(World); }
+	CultVillageDay(World, Date);
+}
+
+// =====================================================================
+//  Sauver, verifier, montrer
+// =====================================================================
+void SerializeFaithBlock(FArchive& Ar, FSimWorld& World)
+{
+	// Une ecole est ecrite par sa CLE : le fichier peut changer d'ordre, une sauvegarde reste vraie.
+	TArray<FName> Names;
+	if (Ar.IsSaving() && World.Schools.IsValid()) { for (const FSchoolDef& S : World.Schools->List) { Names.Add(S.Id); } }
+	int32 Num = Names.Num();
+	Ar << Num;
+	if (Num < 0 || Num > 250) { Ar.SetError(); return; }
+	Names.SetNum(Num);
+	for (FName& N : Names) { SimArchive::SerializeName(Ar, N); }
+	uint8 Now[256] = {};
+	Now[FaithSchool::Many] = FaithSchool::Many;
+	if (Ar.IsLoading())
+	{
+		if (!World.Schools.IsValid()) { World.Schools = LoadDefaultSchools(); }
+		for (int32 i = 0; i < Num; ++i) { Now[i + 1] = SchoolByName(World, Names[i]); }   // une ecole retiree : aucune
+	}
+	int32 Count = World.Faiths.Num();
+	Ar << Count;
+	if (Count < 0 || Count > World.Population.Num()) { Ar.SetError(); return; }
+	if (Ar.IsLoading()) { World.Faiths.SetNum(Count); }
+	for (FSimFaith& F : World.Faiths)
+	{
+		Ar << F.School; Ar << F.Faith; Ar << F.Potential; Ar << F.Flags;
+		if (Ar.IsLoading()) { F.School = Now[F.School]; }
+	}
+	FSimCult& C = World.Cult;
+	Ar << C.Place; Ar << C.Pupil; Ar << C.EmptySince; Ar << C.EnvoyDay; Ar << C.Dominant; Ar << C.DominantShare; Ar << C.GoneDay; Ar << C.bSeeded;
+	if (Ar.IsLoading()) { C.Dominant = Now[C.Dominant]; if (C.bSeeded && C.Dominant == FaithSchool::None) { C.Dominant = 1; } }
+	int32 Told = World.Explanations.Num();
+	Ar << Told;
+	if (Told < 0 || Told > 100000) { Ar.SetError(); return; }
+	if (Ar.IsLoading()) { World.Explanations.SetNum(Told); }
+	for (FSimExplanation& E : World.Explanations)
+	{
+		Ar << E.Npc; Ar << E.Day; Ar << E.CauseId;
+		for (int16& S : E.Score) { Ar << S; }
+		Ar << E.Event; Ar << E.Choice; Ar << E.Move;
+	}
+}
+
+bool ValidateFaith(const FSimWorld& World, FString& OutError)
+{
+	if (World.Faiths.Num() > World.Population.Num()) { OutError = TEXT("Plus de fois que d'habitants"); return false; }
+	for (int32 i = 0; i < World.Faiths.Num(); ++i)
+	{
+		const FSimFaith& F = World.Faiths[i];
+		const uint32 Id = World.Population[i].Identity.Id.Value;
+		if (F.Faith > 100 || F.Potential > 100 || (F.School != FaithSchool::None && F.School != FaithSchool::Many && !SchoolDef(World, F.School)))
+		{
+			OutError = FString::Printf(TEXT("%u : foi %d, energie %d, ecole %d"), Id, F.Faith, F.Potential, F.School);
+			return false;
+		}
+		if (F.Has(FaithFlag::Pretends) && SchoolDef(World, F.School)) { OutError = FString::Printf(TEXT("%u : il croit et fait semblant"), Id); return false; }
+	}
+	if (World.Cult.Place.IsValid() && !FindLocation(World, World.Cult.Place)) { OutError = TEXT("Lieu sacre inconnu"); return false; }
+	if (World.FaithStats.KiHostile > 0) { OutError = TEXT("Une ecole du ki a commence une hostilite religieuse"); return false; }
+	return true;
+}
+
+const TCHAR* ExplainName(EExplain Choice)
+{
+	static const TCHAR* Names[] = { TEXT("la nature"), TEXT("de la magie"), TEXT("une faute a expier"), TEXT("un equilibre brise"), TEXT("une epreuve"), TEXT("un coupable"), TEXT("il m'a abandonne") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EExplain::Count, "un nom par explication");
+	return Choice < EExplain::Count ? Names[(int32)Choice] : TEXT("?");
+}
+
+const TCHAR* TabooName(ETaboo Act)
+{
+	static const TCHAR* Names[] = { TEXT("rien"), TEXT("s'enivrer"), TEXT("frapper le premier"), TEXT("defricher"), TEXT("mendier"), TEXT("livrer un ami"), TEXT("mentir devant temoins"),
+		TEXT("travailler le jour saint"), TEXT("preter avec gain"), TEXT("refuser son aide"), TEXT("rompre un contrat"), TEXT("accueillir un porteur") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)ETaboo::Count, "un nom par interdit");
+	return Act < ETaboo::Count ? Names[(int32)Act] : TEXT("?");
+}
+
+FString DescribeFaith(const FSimWorld& World)
+{
+	if (!World.Cult.bSeeded || World.Faiths.Num() == 0) { return TEXT("Foi : coupee"); }
+	const FFaithStats& S = World.FaithStats;
+	int32 By[256] = {};
+	int32 All = 0, Sum = 0, Bearers = 0, Hide = 0;
+	for (int32 i = 0; i < World.Faiths.Num() && i < World.Population.Num(); ++i)
+	{
+		if (!IsSimulatedNpc(World.Population[i])) { continue; }
+		const FSimFaith& F = World.Faiths[i];
+		++All; ++By[F.School]; Sum += F.Faith;
+		Bearers += F.Has(FaithFlag::Bearer) ? 1 : 0;
+		Hide += F.Has(FaithFlag::Pretends) ? 1 : 0;
+	}
+	const FSchoolDef* Main = SchoolDef(World, World.Cult.Dominant);
+	FString Text = FString::Printf(TEXT("Foi : ecole du village %s, foi moyenne %d, autre religion %d pour mille, porteurs %d, font semblant %d ;"), Main ? *Main->Id.ToString() : TEXT("?"), All > 0 ? Sum / All : 0, MinorityPerMille(World), Bearers, Hide);
+	for (int32 s = 0; World.Schools.IsValid() && s < World.Schools->List.Num(); ++s) { if (By[s + 1] > 0) { Text += FString::Printf(TEXT(" %s %d"), *World.Schools->List[s].Id.ToString(), By[s + 1]); } }
+	Text += FString::Printf(TEXT(" ; aucune %d ; un peu toutes %d"), By[FaithSchool::None], By[FaithSchool::Many]);
+	const double Years = FMath::Max<double>(1.0, (double)S.AdultYears) / 1000.0;
+	Text += FString::Printf(TEXT("\n  Changements : ecole %d (%.1f pour 1000 adultes et par an), religion %d (%.1f) ; preuves %d, signes %d ; ont cesse de croire et le cachent %d, se sont confies %d ; couples separes par un deuil %d"),
+		S.SchoolChanges, S.SchoolChanges / Years, S.PowerChanges, S.PowerChanges / Years, S.Proofs, S.Signs, S.Pretenders, S.Confided, S.Split);
+	Text += TEXT("\n  Explications :");
+	for (int32 e = 0; e < (int32)EExplain::Count; ++e) { Text += FString::Printf(TEXT(" %s %d ;"), ExplainName((EExplain)e), S.Explained[e]); }
+	Text += TEXT("\n  Interdits brises :");
+	for (int32 t = 1; t < (int32)ETaboo::Count; ++t) { if (S.Broken[t] > 0) { Text += FString::Printf(TEXT(" %s %d ;"), TabooName((ETaboo)t), S.Broken[t]); } }
+	const FSimLocation* Place = FindLocation(World, World.Cult.Place);
+	Text += FString::Printf(TEXT("\n  Ceremonies %d, presents en moyenne %d ; sermons : encourager %d, calmer %d, aider %d, designer %d ; caisse %lld"),
+		S.Ceremonies, S.Ceremonies > 0 ? S.Present / S.Ceremonies : 0, S.Sermons[0], S.Sermons[1], S.Sermons[2], S.Sermons[3], (long long)(Place ? Place->Money : 0));
+	Text += FString::Printf(TEXT(" ; dime %lld kg, dons %lld, services %lld, salaires %lld, chantiers %lld, voles %lld ; aides %d foyers, %lld kg, %lld deniers"),
+		(long long)S.TitheKg, (long long)S.Gifts, (long long)S.Fees, (long long)S.Wages, (long long)S.Works, (long long)S.Stolen, S.Aided, (long long)S.AidKg, (long long)S.AidMoney);
+	Text += FString::Printf(TEXT("\n  Clerge : %u, successions %d, envoyes %d ; asile %d, se sont rendus %d, exiles %d, violes %d"), FindClergy(World).Value, S.Successions, S.Envoys, S.Asylum, S.AsylumSurrender, S.AsylumExile, S.AsylumBroken);
+	for (const FString* Story : { &S.Couple, &S.Pretender, &S.Clergy, &S.Change }) { if (!Story->IsEmpty()) { Text += TEXT("\n  ") + *Story; } }
+	return Text;
+}
+
+FString FormatFaithSheet(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
+	if (!F) { return FString(); }
+	FString Text = FString::Printf(TEXT("Foi : %s, %d/100%s%s%s%s\n"), *SchoolText(World, F->School), F->Faith, F->Has(FaithFlag::Pretends) ? TEXT(" ; il fait semblant") : TEXT(""),
+		F->Has(FaithFlag::Bearer) ? TEXT(" ; porteur") : TEXT(""), F->Has(FaithFlag::Changed) ? TEXT(" ; converti dans l'annee") : TEXT(""), F->Has(FaithFlag::Pupil) ? TEXT(" ; eleve du clerge") : TEXT(""));
+	if (const FSchoolDef* S = SchoolDef(World, F->School))
+	{
+		Text += TEXT("  Interdits :");
+		for (const FTabooRule& T : S->Taboos)
+		{
+			Text += T.Act != ETaboo::None ? FString::Printf(TEXT(" %s (%d) ;"), TabooName(T.Act), TabooCost(World, *R, T.Act)) : FString::Printf(TEXT(" %s (sans effet) ;"), *T.Name.ToString());
+		}
+		Text += TEXT("\n");
+	}
+	for (int32 k = World.Explanations.Num() - 1; k >= 0; --k)
+	{
+		const FSimExplanation& E = World.Explanations[k];
+		if (E.Npc != Id) { continue; }
+		Text += FString::Printf(TEXT("  Dernier malheur, jour %d : il y voit %s ("), E.Day, ExplainName((EExplain)E.Choice));
+		for (int32 e = 0; e < (int32)EExplain::Count; ++e) { Text += FString::Printf(TEXT("%s%s %d"), e > 0 ? TEXT(", ") : TEXT(""), ExplainName((EExplain)e), E.Score[e]); }
+		Text += FString::Printf(TEXT(") ; foi %+d\n"), (int32)E.Move);
+		break;
+	}
+	return Text;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

La dîme à la moisson, et la foi à la fin de la nuit.

```diff
--- avant
+++ apres
@@ -493,5 +493,5 @@
 		const int64 KgPerHa = S.Sown > 0 ? (int64)SoleYieldKg(Rules, P, s) * 10000 / FMath::Max(1, SoleAreaM2(P, s)) : (int64)Rules.Crops[(int32)Crop].YieldPerHectare * S.QualityPerMille / FarmOne * S.Soil / FarmOne;
 		const int64 Worth = KgPerHa * Rules.FullDayMinutes / PerHa * GoingPrice(World, World.Eco.Crop[(int32)Crop]) * Rules.Steps[(int32)Rule.Step].StakePerMille / FarmOne
-			* (FarmOne - World.Tenure.RentPerMille) / FarmOne;
+			* (FarmOne - World.Tenure.RentPerMille - TitheRate(World)) / FarmOne;
 		if (Worth * L <= BestWorth * Late) { continue; }
 		BestWorth = Worth;
@@ -639,7 +639,9 @@
 			LordRent(World, World.Eco.Crop[(int32)S.Crop], Rent);     // phase 10C : elle attend au champ qu'on la porte
 			Stats.RentKg += Rent;
+			const int32 Tithe = (Cut - Wage) * TitheRate(World) / FarmOne;   // phase 11A : au lieu sacre, le jour meme
+			PayTithe(World, World.Eco.Crop[(int32)S.Crop], Tithe);
 			if (S.SheafKg > 0 && S.SheafCrop != S.Crop) { S.SheafKg = 0; }          // de vieilles gerbes d'un autre grain : les souris les ont eues
 			S.SheafCrop = S.Crop;
-			S.SheafKg = (uint16)FMath::Min<int32>(S.SheafKg + Cut - Wage - Rent, MAX_uint16);
+			S.SheafKg = (uint16)FMath::Min<int32>(S.SheafKg + Cut - Wage - Rent - Tithe, MAX_uint16);
 			P.YearHarvest = (uint16)FMath::Min<int32>(P.YearHarvest + Cut, MAX_uint16);
 			Stats.HarvestKg += Cut;
@@ -827,4 +829,5 @@
 	PlayerTradeDay(World);                                     // phase 10E : prets, taches et ateliers des joueurs
 	SchoolVillageDay(World, Date);                             // phase 10C : l'ecole
+	FaithVillageDay(World, Date);                              // phase 11A : la foi, le clerge, la ceremonie du jour de repos
 	OutlawVillageDay(World);                                   // phase 9C : haro, camps
 	ConflictVillageDay(World);                                 // phase 9 : le premier du mois, envies et griefs
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHire.cpp` (modifié)

Le jour de repos pèse selon l'école ; le clergé ne cherche pas d'embauche.

```diff
--- avant
+++ apres
@@ -210,5 +210,6 @@
 	}
 	if (HirExcused(World, O.Choice.Recipe)) { return HirOne; }
-	return HirOne - (int32)((int64)World.Hire.RestCost * FMath::Clamp(ValueAt(World, R, ESimValue::Faith), 0, 100) / 100 * Seen / HirOne);
+	const int32 Weight = RestDayWeight(World, R);                // phase 11A : le jour saint de certaines ecoles
+	return FMath::Max(100, HirOne - (int32)((int64)World.Hire.RestCost * FMath::Clamp(ValueAt(World, R, ESimValue::Faith), 0, 100) / 100 * Seen / HirOne * Weight / HirOne));
 }
 
@@ -220,4 +221,5 @@
 	if (!L || !Me || World.Population.Num() == 0) { return; }
 	if (L->Kind == ELocationKind::House) { return; }             // la cuisine, chez soi
+	TabooBroken(World, Worker, ETaboo::WorkRestDay);
 	const FIntPoint At(L->PositionMeters.X, L->PositionMeters.Y);
 	const FLocationId MyHome = Me->State.Home;
@@ -319,5 +321,5 @@
 		if (!Home || Home->Money > Wage * Rules.SeekBelowDays) { continue; }
 		const FSimJobDef* Job = FindJob(World, R.State.Job);
-		if ((Job && Job->bTownPaid) || IsNoble(World, R) || FindHire(World, R.Identity.Id) || FindHeld(World, R.Identity.Id) || FindOutlaw(World, R.Identity.Id) || IsTravelling(World, R.Identity.Id) || IsBedridden(World, R.Identity.Id)) { continue; }
+		if ((Job && (Job->bTownPaid || Job->bClergy)) || IsNoble(World, R) || FindHire(World, R.Identity.Id) || FindHeld(World, R.Identity.Id) || FindOutlaw(World, R.Identity.Id) || IsTravelling(World, R.Identity.Id) || IsBedridden(World, R.Identity.Id)) { continue; }
 		int64 Otherwise = Wage * Rules.IdlePerMille / HirOne;
 		const bool bCraft = Job && !Job->bWorksLand && !Job->bLabourer && !FindAdventurer(World, R.Identity.Id);   // entre deux contrats, un aventurier fait des journees
```

### `Source/VoxelAISimulationModule/Private/Sim/SimJustice.cpp` (modifié)

Mentir et livrer un ami coûtent ; la peine est séparée du jugement, pour qu'un asile puisse la retarder.

```diff
--- avant
+++ apres
@@ -123,6 +123,7 @@
 			for (const FSimGrievance& G : World.Grievances)
 			{
-				if (G.Holder != Who || G.Force < J.LieForce || !JstAdultLive(World, G.Target) || G.Target == C.Victim || JstDraw(World, 1, Who.Value, C.Id) >= J.LiePerMille) { continue; }
+				if (G.Holder != Who || G.Force < J.LieForce || !JstAdultLive(World, G.Target) || G.Target == C.Victim || JstDraw(World, 1, Who.Value, C.Id) >= J.LiePerMille * (1000 - FMath::Min(900, TabooCost(World, *R, ETaboo::FalseWitness))) / 1000) { continue; }
 				++S.Lies;
+				TabooBroken(World, Who, ETaboo::FalseWitness);
 				JstDirect(World, C, Who, G.Target, Trust);
 				return;
@@ -143,7 +144,9 @@
 			// Parler ou se taire : honneur, foi, confiance dans le prevot ; contre le lien avec le coupable, et la peur de lui.
 			const bool bNamedKin = JstKin(*R, *Named);
+			const bool bFriend = GetOpinion(World, Who, F.Subject, World.Now) >= 40;   // phase 11A
 			const int32 Speak = 500 + 3 * Honour + 2 * Faith + 2 * GetOpinion(World, Who, Provost, World.Now) + (JstKin(*R, *Victim) ? 400 : 0);
 			const int32 Silence = 300 + 4 * FMath::Max(0, GetOpinion(World, Who, F.Subject, World.Now)) + (bNamedKin ? 600 : 0)
-				+ 2 * FMath::Max(0, PersonalityAt(World, *Named, EPersonalityAxis::Aggressiveness)) - 2 * PersonalityAt(World, *R, EPersonalityAxis::Courage);
+				+ 2 * FMath::Max(0, PersonalityAt(World, *Named, EPersonalityAxis::Aggressiveness)) - 2 * PersonalityAt(World, *R, EPersonalityAxis::Courage)
+				+ (bFriend ? TabooCost(World, *R, ETaboo::InformOnFriend) : 0);
 			if (Silence > Speak)
 			{
@@ -158,4 +161,5 @@
 				continue;
 			}
+			if (bFriend) { TabooBroken(World, Who, ETaboo::InformOnFriend); }
 			if (bDirect) { JstDirect(World, C, Who, F.Subject, Trust); }
 			else if (bAct)
@@ -325,4 +329,6 @@
 		return true;
 	}
+
+	void JstExecute(FSimWorld& World, uint32 CaseId, int32 Days);
 
 	void JstSentence(FSimWorld& World, uint32 CaseId)
@@ -384,4 +390,15 @@
 		for (FSimGrievance& G : World.Grievances) { if ((G.Holder == C->Victim || G.Holder == C->Plaintiff) && G.Target == Accused) { G.Force = (int16)(G.Force * 6 / 10); } }   // il a obtenu quelque chose
 		JstProclaim(World, *C, Kind == ESentence::Pillory || Kind == ESentence::Death);
+		if (Kind != ESentence::Restore && Kind != ESentence::Fine && SeekAsylum(World, Accused, CaseId)) { return; }   // phase 11A
+		JstExecute(World, CaseId, Days);
+	}
+
+	// La peine ecrite dans l'affaire. Days : pilori ou cachot.
+	void JstExecute(FSimWorld& World, uint32 CaseId, int32 Days)
+	{
+		const FSimCase* C = JstCase(World, CaseId);
+		if (!C || !JstLive(World, C->Accused)) { return; }
+		const FNpcId Accused = C->Accused;
+		ESentence Kind = (ESentence)C->Sentence;
 		if (Kind == ESentence::Death && IsAllowedTarget(World, FindOffice(World, EOffice::Provost), Accused, EViolenceKind::Execute))
 		{
@@ -645,4 +662,12 @@
 }
 
+void CarryOutSentence(FSimWorld& World, uint32 Case)
+{
+	const FSimCase* C = JstCase(World, Case);
+	if (!C) { return; }
+	JstRelease(World, C->Accused);
+	JstExecute(World, Case, C->Sentence == (uint8)ESentence::Pillory ? 1 : C->Grave || C->Fact == EFactType::SetFire ? 90 : 30);
+}
+
 bool JusticeOn(const FSimWorld& World) { return World.Justice.bEnabled && ConflictOn(World); }
 bool IsProven(int32 Direct, bool bConfessedTwice) { return Direct >= 2 || bConfessedTwice; }
@@ -790,5 +815,11 @@
 	TArray<FNpcId> Out;
 	for (const FSimSentence& S : World.Sentences) { if (Today >= S.UntilDay || !JstLive(World, S.Npc)) { Out.Add(S.Npc); } }
-	for (const FNpcId Npc : Out) { JstRelease(World, Npc); }
+	for (const FNpcId Npc : Out)
+	{
+		const FSimSentence* Held = FindHeld(World, Npc);
+		const uint32 Asylum = Held && Held->Kind == (uint8)ESentence::Asylum ? Held->Case : 0;
+		JstRelease(World, Npc);
+		if (Asylum != 0) { AsylumEnd(World, Npc, Asylum); }          // phase 11A : se rendre, ou partir
+	}
 	JstBlackmailDay(World);
 	JstHearConfessions(World);
@@ -820,4 +851,5 @@
 	FLocationId Cell = World.Eco.Hall.IsValid() ? World.Eco.Hall : R.State.Home;
 	for (const FSimLocation& L : World.Locations) { if (L.PlaceType == FName(TEXT("Barracks"))) { Cell = L.Id; break; } }
+	if (S && S->Kind == (uint8)ESentence::Asylum && World.Cult.Place.IsValid()) { Cell = World.Cult.Place; }   // phase 11A
 	FSimActivityChoice C;
 	C.Type = bDay ? ENpcActivity::Held : ENpcActivity::Sleep;
@@ -891,5 +923,5 @@
 	static const TCHAR* Kinds[] = { TEXT("temoin direct"), TEXT("oui-dire"), TEXT("indice"), TEXT("conflit connu"), TEXT("alibi"), TEXT("nomme par l'accuse"), TEXT("aveu"), TEXT("se retracte"), TEXT("pot-de-vin") };
 	static const TCHAR* Verdicts[] = { TEXT("en cours"), TEXT("coupable"), TEXT("relache"), TEXT("sans preuve") };
-	static const TCHAR* Penalties[] = { TEXT("aucune"), TEXT("rendre"), TEXT("amende"), TEXT("pilori"), TEXT("cachot"), TEXT("bannissement"), TEXT("mort"), TEXT("garde") };
+	static const TCHAR* Penalties[] = { TEXT("aucune"), TEXT("rendre"), TEXT("amende"), TEXT("pilori"), TEXT("cachot"), TEXT("bannissement"), TEXT("mort"), TEXT("garde"), TEXT("asile") };
 	static_assert(UE_ARRAY_COUNT(Kinds) == (int32)EDepositionKind::Count && UE_ARRAY_COUNT(Verdicts) == (int32)EVerdict::Count && UE_ARRAY_COUNT(Penalties) == (int32)ESentence::Count, "un nom par valeur");
 	const FSimCase* C = FindCase(World, Id);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMarket.cpp` (modifié)

Le lieu sacré n'est pas une boutique.

```diff
--- avant
+++ apres
@@ -620,5 +620,5 @@
 		if (P > Pull) { Pull = P; Place = L->Id; }
 	};
-	if (const FSimLocation* Shop = FindLocation(World, FindWorkplaceOf(World, R)); Shop && Shop->Kind == ELocationKind::Workplace && Shop->Id != World.Eco.Hall && Shop->Id != World.RelaxLocation)
+	if (const FSimLocation* Shop = FindLocation(World, FindWorkplaceOf(World, R)); Shop && Shop->Kind == ELocationKind::Workplace && Shop->Id != World.Eco.Hall && Shop->Id != World.RelaxLocation && Shop->Id != World.Cult.Place)
 	{
 		FSimWants Wants;
@@ -782,5 +782,5 @@
 		{
 			const FSimLocation* W = IsSimulatedNpc(R) ? FindLocation(World, FindWorkplaceOf(World, R)) : nullptr;
-			if (W && W->Kind == ELocationKind::Workplace && W->Id != World.Eco.Hall && R.State.Home.IsValid()) { Workers.FindOrAdd(W->Id.Value).Add(R.State.Home.Value); }
+			if (W && W->Kind == ELocationKind::Workplace && W->Id != World.Eco.Hall && W->Id != World.Cult.Place && R.State.Home.IsValid()) { Workers.FindOrAdd(W->Id.Value).Add(R.State.Home.Value); }
 		}
 		const int64 Box = (int64)World.Economy.StartShopBox * World.MarketLevel / MktOne;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp` (modifié)

Les noms de la nouvelle activité et du nouveau terme.

```diff
--- avant
+++ apres
@@ -380,5 +380,5 @@
 	static const TCHAR* Names[] = { TEXT("Atelier"), TEXT("Champ"), TEXT("Aider"), TEXT("Cuisiner"), TEXT("Porter"), TEXT("Dormir"),
 		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir"), TEXT("Cimetiere"), TEXT("Boire"), TEXT("Dispute"),
-		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole") };
+		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole"), TEXT("Ceremonie") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EActivityOption::Count, "un nom par option");
 	return (int32)Option < (int32)EActivityOption::Count ? Names[(int32)Option] : TEXT("?");
@@ -389,5 +389,5 @@
 	static const TCHAR* Names[] = { TEXT("-"), TEXT("capable"), TEXT("zele"), TEXT("gout"), TEXT("urgence"), TEXT("vivres"), TEXT("faim"),
 		TEXT("fatigue"), TEXT("nuit"), TEXT("stress"), TEXT("soir"), TEXT("place"), TEXT("elan"), TEXT("habitude"), TEXT("projet"),
-		TEXT("sociable"), TEXT("famille"), TEXT("danger"), TEXT("emotion"), TEXT("phobie"), TEXT("rupture"), TEXT("chagrin"), TEXT("amitie"), TEXT("il l'evite"), TEXT("conscience"), TEXT("jour de repos") };
+		TEXT("sociable"), TEXT("famille"), TEXT("danger"), TEXT("emotion"), TEXT("phobie"), TEXT("rupture"), TEXT("chagrin"), TEXT("amitie"), TEXT("il l'evite"), TEXT("conscience"), TEXT("jour de repos"), TEXT("foi") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EScoreTerm::Count, "un nom par terme");
 	return (int32)Term < (int32)EScoreTerm::Count ? Names[(int32)Term] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNames.cpp` (nouveau fichier)

Lit les deux tables de noms.

```diff
--- avant
+++ apres
@@ -0,0 +1,63 @@
+#include "Sim/SimNames.h"
+#include "Internationalization/Culture.h"
+#include "Internationalization/Internationalization.h"
+#include "Internationalization/StringTableRegistry.h"
+#include "Internationalization/StringTableCore.h"
+
+// Phase 11A : les noms. Prefixe "Nam".
+namespace
+{
+	FName NamTable(const TCHAR* Language)
+	{
+		// Une table par langue, chargee une fois. Le fichier est dans Content : DefaultGame.ini l'empaquete deja.
+		static const FName Fr = TEXT("SimNamesFr"), En = TEXT("SimNamesEn");
+		static const bool bLoaded = []
+		{
+			LOCTABLE_FROMFILE_GAME("SimNamesFr", "SimNamesFr", "SimCatalog/Names_fr.csv");
+			LOCTABLE_FROMFILE_GAME("SimNamesEn", "SimNamesEn", "SimCatalog/Names_en.csv");
+			return true;
+		}();
+		(void)bLoaded;
+		return FCString::Strcmp(Language, TEXT("en")) == 0 ? En : Fr;
+	}
+
+	bool NamFind(const TCHAR* Language, const FString& Key, FString& Out)
+	{
+		const FStringTableConstPtr Table = FStringTableRegistry::Get().FindStringTable(NamTable(Language));
+		return Table.IsValid() && Table->GetSourceString(Key, Out);
+	}
+}
+
+bool HasSimName(const TCHAR* Language, const FString& Key) { FString S; return NamFind(Language, Key, S); }
+
+FString SimNameTextIn(const TCHAR* Language, const FString& Key)
+{
+	FString S;
+	return NamFind(Language, Key, S) ? S : Key;
+}
+
+FString SimNameText(const FString& Key)
+{
+	const FCulturePtr Culture = FInternationalization::Get().GetCurrentLanguage();
+	return SimNameTextIn(Culture.IsValid() && Culture->GetTwoLetterISOLanguageName() == TEXT("en") ? TEXT("en") : TEXT("fr"), Key);
+}
+
+const TCHAR* PowerKey(EPowerSource Power)
+{
+	switch (Power)
+	{
+	case EPowerSource::Ki:    return TEXT("Ki");
+	case EPowerSource::Mana:  return TEXT("Mana");
+	case EPowerSource::Fruit: return TEXT("Fruit");
+	default:                  return TEXT("None");
+	}
+}
+
+const TCHAR* NameFormKey(ENameForm Form)
+{
+	static const TCHAR* Keys[] = { TEXT("One"), TEXT("Many"), TEXT("The"), TEXT("Of") };
+	return Form < ENameForm::Count ? Keys[(int32)Form] : Keys[0];
+}
+
+FString PowerName(EPowerSource Power, ENameForm Form) { return SimNameText(FString::Printf(TEXT("Power.%s.%s"), PowerKey(Power), NameFormKey(Form))); }
+FString SchoolName(FName School, ENameForm Form) { return SimNameText(FString::Printf(TEXT("School.%s.%s"), *School.ToString(), NameFormKey(Form))); }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp` (modifié)

La foi dans la fiche d'un habitant.

```diff
--- avant
+++ apres
@@ -149,4 +149,5 @@
 	if (Guilty + Freed + Open > 0) { Text += FString::Printf(TEXT("  Casier connu : %d condamnations, %d relaxes, suspect dans %d affaires ouvertes\n"), Guilty, Freed, Open); }
 	if (const FSimSentence* S = FindHeld(World, Id)) { Text += FString::Printf(TEXT("  Peine en cours : %s, jusqu'au jour %d\n"), S->Kind == (uint8)ESentence::Pillory ? TEXT("pilori") : TEXT("cachot"), S->UntilDay); }
+	Text += FormatFaithSheet(World, Id);                       // phase 11A
 	if (const FSimOutlaw* O = FindOutlaw(World, Id)) { Text += FString::Printf(TEXT("  Hors-la-loi depuis le jour %d%s\n"), O->SinceDay, O->bKilled ? TEXT(", pour un meurtre") : TEXT("")); }
 	return Text;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlaces.cpp` (modifié)

Le métier du clergé et sa vraie église, si le plan en a une.

```diff
--- avant
+++ apres
@@ -156,5 +156,8 @@
 	AddJob(TEXT("Labourer"), 0, 11, NAME_None, NAME_None);         // il travaille aux champs des autres
 	Jobs.Last().bLabourer = true;
-	AddJob(TEXT("Adventurer"), 0, 0, NAME_None, NAME_None);        // zero place : on le devient (phase 10D). TOUJOURS le dernier a zero place
+	AddJob(TEXT("Adventurer"), 0, 0, NAME_None, NAME_None);        // zero place : on le devient (phase 10D). 
+	AddJob(TEXT("Clergy"), 0, 0, NAME_None, TEXT("Church"));       // phase 11A : zero place, l'ecole le nomme
+	Jobs.Last().bClergy = true;
+	Jobs.Last().MaxAgeYears = 75;
 	// Ce que l'on pense d'un metier, ce que l'on en craint, et s'il faut des bras.
 	struct FView { const TCHAR* Name; int32 Prestige; int32 Risk; bool bHard; };
@@ -166,4 +169,5 @@
 		{ TEXT("Potter"), 400, 30, false }, { TEXT("Healer"), 800, 200, false }, { TEXT("Teacher"), 800, 10, false }, { TEXT("Carter"), 400, 200, true },
 		{ TEXT("Peddler"), 300, 250, false }, { TEXT("Soldier"), 500, 500, true }, { TEXT("Labourer"), 150, 100, true }, { TEXT("Adventurer"), 500, 700, true },
+		{ TEXT("Clergy"), 800, 20, false },
 	};
 	for (FSimJobDef& J : Jobs)
@@ -250,4 +254,5 @@
 		const FLocationId Workplace = PlacesAddLocation(World, ELocationKind::Workplace, Position, World.Jobs[JobIndex].Id);
 		World.Locations[(int32)Workplace.Value - 1].PlaceType = World.Jobs[JobIndex].PlaceType;
+		if (World.Jobs[JobIndex].bClergy && Town.bHasCemetery) { World.Locations[(int32)Workplace.Value - 1].PositionMeters = Town.CemeteryMeters; }   // la vraie eglise
 	}
 
@@ -287,4 +292,5 @@
 		FSimLocation& L = World.Locations[(int32)Id.Value - 1];
 		L.PlaceType = Job.PlaceType;
+		if (Job.bClergy && Town.bHasCemetery) { L.PositionMeters = Town.CemeteryMeters; }
 		L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(Job.PlaceType) : FPlaceTypeIndex();
 		if (FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall)) { PayMoney(*Hall, L, FMath::Clamp<int64>(World.Economy.StartShopBox, 0, FMath::Max<int64>(0, Hall->Money) / 20)); }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlayerTrade.cpp` (modifié)

Un marchand ne reprend plus un objet au-dessus de son propre prix : la revente ne rapporte plus.

```diff
--- avant
+++ apres
@@ -237,4 +237,12 @@
 		if (Want < Q) { Answer.Reply = ETradeReply::NotSold; Answer.Quantity = Want; return Answer; }
 		Limit = PtrFallingWorth(Unit * (PtrOne + 2 * Opinion) / PtrOne * PtrOne / Hard, Q, FMath::Max<int64>(Supply, 10));
+		// Un marchand ne reprend pas au-dessus de ce qu'il demanderait lui-meme une fois l'objet de retour en rayon :
+		// sinon, vider un petit etal ferait monter le prix, et le lui revendre rapporterait.
+		if (Seller != INDEX_NONE)
+		{
+			int64 Shelf = 0;
+			for (int32 i = 1; i <= Q; ++i) { Shelf += (int64)World.Sellers[Seller].Price * FMath::Max<int64>(1, Supply) / (FMath::Max<int64>(1, Supply) + i); }
+			Limit = FMath::Min(Limit, Shelf * (PtrOne - FMath::Abs(2 * Opinion)) / PtrOne);
+		}
 		if (Limit <= 0) { Answer.Reply = ETradeReply::NotSold; Answer.Quantity = 0; return Answer; }
 		if (L->Money <= 0) { Answer.Reply = ETradeReply::ShopPoor; return Answer; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlot.cpp` (modifié)

Le relevé des verdicts reconnaît un tricheur jugé longtemps après la vente.

```diff
--- avant
+++ apres
@@ -499,6 +499,8 @@
 		if (C.Verdict != (uint8)EVerdict::Guilty || C.CloseDay != Today - 1) { continue; }
 		bool bRight = C.Fact == EFactType::Stole && C.Value == 0 && C.Deposits.ContainsByPredicate([&C](const FSimDeposition& D) { return D.By == C.Victim && D.Against == C.Accused && D.Kind == (uint8)EDepositionKind::Direct; });   // surpris les mains vides : aucun vol au registre
-		for (const FSimCrime& X : FCrimeTruth::MutableRows(World)) { bRight |= X.Victim == C.Victim && FMath::Abs(X.Minute / (24 * 60) - C.EventDay) <= 2 && (X.Author == C.Accused || X.Helper == C.Accused); }
+		const bool bCheat = C.Fact == EFactType::Cheated;           // une tromperie se decouvre des semaines apres la vente
+		for (const FSimCrime& X : FCrimeTruth::MutableRows(World)) { bRight |= (X.Victim == C.Victim || (bCheat && X.Where == C.Where)) && (X.Kind == (uint8)ECrimeKind::Fraud) == bCheat && FMath::Abs(X.Minute / (24 * 60) - C.EventDay) <= (bCheat ? 200 : 2) && (X.Author == C.Accused || X.Helper == C.Accused); }
 		++(bRight ? World.PlotStats.RightVerdicts : World.PlotStats.WrongVerdicts);
+		World.PlotStats.WrongCheats += !bRight && bCheat ? 1 : 0;
 	}
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimService.cpp` (modifié)

Refuser son aide coûte à certaines écoles.

```diff
--- avant
+++ apres
@@ -111,7 +111,8 @@
 			const int32 Will = 500 + 8 * GetOpinion(World, G.Head, Request.Asker, World.Now)
 				+ 3 * PersonalityAt(World, *Head, EPersonalityAxis::Loyalty)
-				+ 3 * (ValueAt(World, *Head, ESimValue::Faith) - 50) - 4 * (ValueAt(World, *Head, ESimValue::Money) - 50);
+				+ 3 * (ValueAt(World, *Head, ESimValue::Faith) - 50) - 4 * (ValueAt(World, *Head, ESimValue::Money) - 50) + TabooCost(World, *Head, ETaboo::RefuseHelp);
 			if (Will < 500)
 			{
+				TabooBroken(World, G.Head, ETaboo::RefuseHelp);
 				++World.CoupleStats.FoodRefused;
 				MergeOpinion(World, Request.Asker, G.Head, EOpinionReason::RefusedHelp, S.RefusedValue, S.RefusedCap, (FSimTime)S.RefusedYears * SimTime::Year);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp` (modifié)

Les noms de trois raisons d'aimer ou non quelqu'un.

```diff
--- avant
+++ apres
@@ -91,4 +91,7 @@
 		case EOpinionReason::WorkedHoliday: return TEXT("WorkedHoliday");
 		case EOpinionReason::OrderLate:     return TEXT("OrderLate");
+		case EOpinionReason::FaithGap:      return TEXT("FaithGap");
+		case EOpinionReason::Blamed:        return TEXT("Blamed");
+		case EOpinionReason::Sermon:        return TEXT("Sermon");
 		case EOpinionReason::Count:         break;
 		}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTalk.cpp` (modifié)

L'importance et le secret des cinq faits.

```diff
--- avant
+++ apres
@@ -64,4 +64,9 @@
 		{ TEXT("a triche sur l'impot"),      -5,  500,  400,   365, ESimValue::Count,  false, false, false },
 		{ TEXT("a mene l'emeute"),            5,  400,  900,  1825, ESimValue::Count,  false, false, false },
+		{ TEXT("a brise un interdit"),       -5,  300,  400,   365, ESimValue::Faith,  false, false, false },
+		{ TEXT("ne croit plus"),            -10,  900,  600,  1825, ESimValue::Faith,  false, false, false },
+		{ TEXT("porte un vrai pouvoir"),      0,  100,  950,  7300, ESimValue::Count,  false, false, false },
+		{ TEXT("a brise l'asile"),          -30,  100,  950,  7300, ESimValue::Faith,  false, false, false },
+		{ TEXT("a change de foi"),            0,  200,  600,  1095, ESimValue::Count,  false, false, false },
 	};
 	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTenure.cpp` (modifié)

La dîme entre dans le calcul d'une terre ; défricher coûte à qui tient la forêt pour sacrée.

```diff
--- avant
+++ apres
@@ -143,4 +143,5 @@
 	struct FTenureContext
 	{
+		int32 ClearTaboo = 0;                                      // phase 11A : ce que sa foi lui fait perdre a defricher
 		FLocationId Home;
 		FIntVector  HomeMeters = FIntVector::ZeroValue;
@@ -236,6 +237,6 @@
 		Terms[(int32)ELandTerm::Travel] = Harvest * WalkMs / DayMs;
 		Terms[(int32)ELandTerm::Work] = (int64)O.PrepMinutes * T.WorkDayMeals / FMath::Max(1, Farm.FullDayMinutes) / FMath::Max(1, T.AmortizeYears);
-		Terms[(int32)ELandTerm::Rent] = Harvest * T.RentPerMille / TenureOne;
-		Terms[(int32)ELandTerm::Change] = O.Origin == ELandOrigin::Own ? 0 : Ctx.ChangeMeals;
+		Terms[(int32)ELandTerm::Rent] = Harvest * (T.RentPerMille + TitheRate(World)) / TenureOne;
+		Terms[(int32)ELandTerm::Change] = (O.Origin == ELandOrigin::Own ? 0 : Ctx.ChangeMeals) + (O.HasClearing() ? Harvest * Ctx.ClearTaboo / TenureOne : 0);   // phase 11A : la foret est sacree
 
 		int64 Value = Harvest;
@@ -471,4 +472,5 @@
 		Ctx.Head = H.Head;
 		Ctx.EmoRisk = MakeEmotionRiskView(World, H.Head);
+		if (const FNpcRecord* Pious = World.Faiths.Num() > 0 ? World.FindNpc(H.Head) : nullptr) { Ctx.ClearTaboo = TabooCost(World, *Pious, ETaboo::ClearLand); }
 		Ctx.Prudence = (100 - Courage) * T.PrudenceMaxPerMille / 200;
 		Ctx.BadYearPerMille = BeliefBadYearPerMille(World, Ctx.Belief);
@@ -823,4 +825,5 @@
 				{
 					TenureGrant(World, *LandJob, Homes[D.Slot], O);
+					if (O.HasClearing()) { TabooBroken(World, Homes[D.Slot].Head, ETaboo::ClearLand); }
 					GrantedKeys.Add(Claims[i].Key);
 					Clearings += World.bDailyLifeEnabled && O.HasClearing() ? 1 : 0;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTheft.cpp` (modifié)

Voler dans la caisse du lieu sacré est un vol comme un autre.

```diff
--- avant
+++ apres
@@ -504,4 +504,23 @@
 }
 
+int64 EmbezzleBox(FSimWorld& World, FNpcId Thief, FLocationId Place, int64 Deniers)
+{
+	const FNpcRecord* R = World.FindNpc(Thief);
+	FSimLocation* Box = SimStock::Find(World, Place);
+	FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
+	const FNpcId Lord = HouseholdHead(World, World.Domain.Home);
+	const int64 Took = Box && Home && ConflictOn(World) ? FMath::Clamp<int64>(Deniers, 0, FMath::Max<int64>(0, Box->Money)) : 0;
+	if (Took <= 0 || !Lord.IsValid() || Lord == Thief) { return 0; }
+	PayMoney(*Box, *Home, Took);
+	ThfRecord(World, ECrimeKind::Theft, EGrievanceCause::None, Thief, Lord, Place, FName(), (int32)FMath::Min<int64>(Took, MAX_int32));
+	const FNpcId Pupil = World.Cult.Pupil;                          // celui qui balaie voit la caisse
+	if (Pupil.IsValid() && World.FindNpc(Pupil) && ThfDraw(World, 40, Pupil.Value, (uint64)ThfToday(World)) < 200)
+	{
+		WitnessFact(World, Pupil, EFactType::Stole, Thief, Lord.Value);
+		ThfComplain(World, EFactType::Stole, Lord, Place, ThfToday(World), (int32)FMath::Min<int64>(Took, MAX_int32), false, 500);
+	}
+	return Took;
+}
+
 bool ValidateTheft(const FSimWorld& World, FString& OutError)
 {
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

La cérémonie devient un choix, et l'école plie un peu les autres.

```diff
--- avant
+++ apres
@@ -307,4 +307,6 @@
 	if (HiresOn(World) && !IsBedridden(World, R.Identity.Id)) { AddHireOptions(World, R, Options); }
 	if (LordOn(World) && !IsBedridden(World, R.Identity.Id)) { AddSchoolOptions(World, R, Options); }
+	const bool bFaith = World.Faiths.Num() > 0 && FaithOn(World);
+	if (bFaith && !IsBedridden(World, R.Identity.Id)) { AddFaithOptions(World, R, Options); }
 
 	// --- Ne rien faire : le plancher ---
@@ -326,5 +328,5 @@
 			return O.Option == EActivityOption::Craft || O.Option == EActivityOption::Field || O.Option == EActivityOption::Help
 				|| O.Option == EActivityOption::Cook || O.Option == EActivityOption::Carry || O.Option == EActivityOption::Trade
-				|| O.Option == EActivityOption::HireWait || O.Option == EActivityOption::Serve || O.Option == EActivityOption::School;
+				|| O.Option == EActivityOption::HireWait || O.Option == EActivityOption::Serve || O.Option == EActivityOption::School || O.Option == EActivityOption::Ceremony;
 		});
 	}
@@ -338,4 +340,5 @@
 		if (Habit > 0) { UtilApply(O, EScoreTerm::Habit, One + Habit); }
 		if (const int32 Rest = RestDayPerMille(World, R, O); Rest != One) { UtilApply(O, EScoreTerm::Rest, Rest); }
+		if (bFaith) { if (const int32 W = FaithOptionPerMille(World, R, O); W != One) { UtilApply(O, EScoreTerm::Faith, W); } }
 		if (World.Grievances.Num() > 0) { UtilApply(O, EScoreTerm::Avoid, ConflictPlacePerMille(World, R.Identity.Id, O.Choice.Location)); }   // phase 9 : celui qu'il evite y est
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

La sauvegarde version 22 et l'appel de la cérémonie.

```diff
--- avant
+++ apres
@@ -46,4 +46,5 @@
 		SimWorldTowns = 20,                                   // + les autres villes, les voyages
 		SimWorldPlayerTrade = 21,                             // + marchandages, taches, prets et ateliers des joueurs
+		SimWorldFaith = 22,                                   // + la foi de chacun, le lieu sacre
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -410,8 +411,12 @@
 	World.JourneyRules = Config.Journey;
 	World.Adventure = Config.Adventure;
+	World.FaithRules = Config.Faith;
+	if (!Config.Country.IsNone()) { World.Country = Config.Country; }
+	World.Schools = Config.Schools;
 	World.TownSeeds = Config.TownSeeds;
 	World.Countries = Config.Countries;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
+	if (!World.Schools.IsValid()) { World.Schools = LoadDefaultSchools(); }
 	World.Weather = Config.Weather.IsValid() ? Config.Weather : MakeShared<FSimSimpleWeather>(World.WorldSeed);
 	World.SoilWaterTenthMm = ReplaySoilWater(World);
@@ -439,4 +444,5 @@
 	EnsureLord(World, World.Domain.Home);
 	ApplyCountry(World);
+	ApplyFaithRules(World);
 
 	// Economie (si un catalogue est fourni) : indices resolus, puis stocks de depart et compteurs.
@@ -571,4 +577,5 @@
 	EmotionOnMarriage(W, SeekerId, PartnerId);
 	TalkOnMarriage(W, SeekerId, PartnerId);
+	FaithOnMarriage(W, SeekerId, PartnerId);                   // phase 11A : le moins croyant y pense
 	ConflictOnMarriage(W, SeekerId, PartnerId);                // phase 9 : celui qui aimait l'un des deux
 }
@@ -647,4 +654,5 @@
 		case ESimEventType::CorpseFound:     ExecuteCorpseFound(World, Event.Primary, Event.Secondary); break;
 		case ESimEventType::TripStep:        ExecuteJourneyStep(World, Event.Primary, Event.Seq); break;
+		case ESimEventType::Ceremony:        ExecuteCeremony(World);                    break;
 		case ESimEventType::Brawl:           ExecuteBrawl(World, Event.Primary, Event.Secondary, FLocationId()); break;
 		default:                             checkNoEntry();                            break;
@@ -1042,4 +1050,8 @@
 	else if (Ar.IsLoading()) { World.PlayerDeals.Empty(); World.PlayerTasks.Empty(); World.PlayerLoans.Empty(); World.PlayerSeen.Empty(); World.PlayerShops.Empty(); }
 
+	// --- Version 22 : la phase 11A. Plus ancien : chacun recevra sa foi la nuit prochaine, celle qu'il avait deja. ---
+	if (Version >= SimWorldFaith) { SerializeFaithBlock(Ar, World); }
+	else if (Ar.IsLoading()) { World.Faiths.Empty(); World.Cult = FSimCult(); World.Explanations.Empty(); }
+
 	if (Ar.IsLoading() && !Ar.IsError())
 	{
@@ -1074,4 +1086,5 @@
 		if (Version < SimWorldLord) { EnsureLord(World, FLocationId()); }   // personne au donjon : le village se choisit un seigneur
 		ApplyCountry(World);                                       // les regles du pays ne sont pas sauvees : son nom, si
+		ApplyFaithRules(World);
 		if (World.Emotion.bEnabled && !World.Cemetery.IsValid()) { EnsureCemetery(World); }   // ancienne sauvegarde : le village se donne un cimetiere
 		if (Version < SimWorldFarm)
```

### `Source/VoxelAISimulationModule/Private/Test/SimBeliefTest.cpp` (modifié)

Les champs sur le coteau se comptent sur les six villages ensemble.

```diff
--- avant
+++ apres
@@ -240,4 +240,5 @@
 	// La scene pour une graine. bTwins : les quatre villages jumeaux et le recit ; sinon le seul village inonde qui apprend.
 	bool BeliefTestFloodScene(FAutomationTestBase& Test, uint64 Seed, bool bTwins, int32& OutMoved, int32& OutStayed);
+	int32 BeliefTestHill = 0;                                              // champs sur le coteau, au depart, dans les six villages
 }
 
@@ -247,7 +248,9 @@
 	// graines sur six ; phase 8 : quatre sur six). La question se pose donc sur six villages, choisis d'avance : 30 a 35.
 	int32 Moved = 0, Stayed = 0;
+	BeliefTestHill = 0;
 	for (uint64 Seed = 30; Seed <= 35; ++Seed) { if (!BeliefTestFloodScene(*this, Seed, Seed == 30, Moved, Stayed)) { return false; } }
 	AddInfo(FString::Printf(TEXT("Six villages : %d foyers noyes sont partis, %d sont restes"), Moved, Stayed));
 	TestTrue(TEXT("Parmi les noyes, certains partent et d'autres restent"), Moved > 0 && Stayed > 0);
+	TestTrue(TEXT("Au depart, des champs sur le coteau"), BeliefTestHill > 0);   // phase 11A : un village sur six choisit toute la plaine
 	return true;
 }
@@ -304,10 +307,11 @@
 		Center.X, Center.Y, RiverX, PlainCellX * SimLand::CellMeters, Valley.EastSoilFromM, FloodDay));
 	Test.AddInfo(TEXT("Premiers choix :\n") + DescribeLandChoices(Scenes[0].World) + TEXT("\n") + DescribeBeliefs(Scenes[0].World));
-	Test.TestTrue(TEXT("Des champs des deux cotes : plaine et coteau"), [&]()
+	Test.TestTrue(TEXT("Des champs dans la plaine"), [&]()
 	{
 		int32 Plain = 0, Hill = 0;
 		for (const FSimParcel& P : Scenes[0].World.Parcels) { (P.CellX * SimLand::CellMeters < Valley.EastSoilFromM ? Plain : Hill) += 1; }
 		Test.AddInfo(FString::Printf(TEXT("Au depart : %d champs en plaine, %d sur le coteau"), Plain, Hill));
-		return Plain > 0 && Hill > 0;
+		BeliefTestHill += Hill;
+		return Plain > 0;
 	}());
 
```

### `Source/VoxelAISimulationModule/Private/Test/SimBondTest.cpp` (modifié)

On compte les présents le lendemain d'une cérémonie.

```diff
--- avant
+++ apres
@@ -191,8 +191,18 @@
 
 	// Les occupants inscrits : ceux qui n'y sont plus partent a la prochaine lecture du lieu, la liste ne grossit pas sans fin.
+	// Phase 11A : l'annee finit un soir de ceremonie, et la foule n'est effacee qu'a minuit. On compte donc le lendemain.
+	AdvanceSimTo(World, World.Now + SimTime::Day);
 	int32 Alive = 0, Listed = 0;
 	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
 	for (const TArray<FSimOccupant>& L : World.OccupantsOfLocation) { Listed += L.Num(); }
 	AddInfo(FString::Printf(TEXT("occupants inscrits : %d pour %d vivants"), Listed, Alive));
+	for (int32 i = 0; i < World.OccupantsOfLocation.Num(); ++i)
+	{
+		const TArray<FSimOccupant>& L = World.OccupantsOfLocation[i];
+		if (L.Num() < 12) { continue; }
+		int32 Here = 0;
+		for (const FSimOccupant& O : L) { Here += World.Population.IsValidIndex(O.Index) && IsSharingPlace(World.Population[O.Index], World.Locations[i].Id, World.Now) ? 1 : 0; }
+		AddInfo(FString::Printf(TEXT("lieu %d, %s : %d inscrits, %d presents"), i + 1, *World.Locations[i].PlaceType.ToString(), L.Num(), Here));
+	}
 	TestTrue(TEXT("occupants inscrits bornes"), Listed <= Alive);
 	return true;
```

### `Source/VoxelAISimulationModule/Private/Test/SimCraftTest.cpp` (modifié)

Un métier de plus : le clergé.

```diff
--- avant
+++ apres
@@ -100,6 +100,6 @@
 	CrfTestWorld(World, 1002, 60);
 	CrfTestWorld(Old, 1002, 60, false);
-	// 22 metiers s'apprennent. Le journalier (faute de mieux) et l'aventurier (on le devient) ne s'apprennent pas.
-	TestEqual(TEXT("24 metiers"), World.Jobs.Num(), 24);
+	// 22 metiers s'apprennent. Le journalier (faute de mieux), l'aventurier (on le devient) et le clerge (l'ecole le nomme, phase 11A) ne s'apprennent pas.
+	TestEqual(TEXT("25 metiers"), World.Jobs.Num(), 25);
 	TestEqual(TEXT("22 s'apprennent"), NumOpenJobs(World), 22);
 	TestEqual(TEXT("coupee : les sept metiers d'avant"), NumOpenJobs(Old), CraftOldJobs);
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

Cet essai fabrique une vieille sauvegarde à la main : il doit connaître chaque nouveau bloc.

```diff
--- avant
+++ apres
@@ -710,4 +710,5 @@
 		SerializeAdventureBlock(Writer, P6);
 		SerializePlayerTradeBlock(Writer, P6);                    // la 10E
+		SerializeFaithBlock(Writer, P6);                          // la 11A
 		Bytes.SetNum(Bytes.Num() - Tail.Num());
 	}
```

### `Source/VoxelAISimulationModule/Private/Test/SimFaithTest.cpp` (nouveau fichier)

Les essais de la 11A.

```diff
--- avant
+++ apres
@@ -0,0 +1,463 @@
+#include "Misc/AutomationTest.h"
+#include "HAL/FileManager.h"
+#include "Misc/FileHelper.h"
+#include "Misc/Paths.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimFaith.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 11A : les noms, les ecoles, la foi, le clerge, l'asile. Noms prefixes "FthTest".
+namespace
+{
+	TSharedPtr<const FCountryBook> FthTestBook(int32 Learning, int32 Tolerance, int32 Tithe)
+	{
+		TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
+		FCountryDef A;
+		A.Id = TEXT("Un"); A.Name = TEXT("Un"); A.Learning = Learning; A.Tolerance = Tolerance; A.Tithe = Tithe;
+		Book->List.Add(A);
+		return Book;
+	}
+
+	void FthTestWorld(FSimWorld& World, uint64 Seed, int32 Households = 60, const TCHAR* School = nullptr, int32 Learning = 45, int32 Tolerance = 45, int32 Tithe = 50, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed; P.TownId = 11; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Countries = FthTestBook(Learning, Tolerance, Tithe);
+		if (School) { Config.Faith.ForcedSchool = School; }
+		if (Tune) { Tune(Config); }
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	bool FthTestOk(FAutomationTestBase& T, const FSimWorld& World)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
+		return bOk;
+	}
+
+	int32 FthTestLiving(const FSimWorld& World, int32 MinAge = 16)
+	{
+		int32 N = 0;
+		for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= MinAge ? 1 : 0; }
+		return N;
+	}
+
+	struct FFthTestStorm : public ISimWeather
+	{
+		virtual FSimWeatherDay DayAt(int64) const override { FSimWeatherDay D; D.RainMm = 40; D.Cause = EWeatherCause::Conjured; return D; }
+	};
+}
+
+// Les noms proteges vivent dans les deux tables, et nulle part ailleurs : les renommer prend une minute.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestNames, "VoxelSim.Faith.NamesLiveInOneFile", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestNames::RunTest(const FString&)
+{
+	TArray<FString> Words;                                     // lus dans les tables : l'essai lui-meme ne les ecrit pas
+	for (const TCHAR* Language : { TEXT("fr"), TEXT("en") })
+	{
+		for (const ENameForm Form : { ENameForm::One, ENameForm::Many })
+		{
+			const FString Word = SimNameTextIn(Language, PowerKey(EPowerSource::Fruit) ? FString::Printf(TEXT("Power.Fruit.%s"), NameFormKey(Form)) : FString());
+			if (TestTrue(TEXT("le nom existe"), Word.Len() > 6)) { Words.AddUnique(Word); Words.AddUnique(Word.Replace(TEXT(" "), TEXT(""))); }
+		}
+	}
+	TArray<FString> Files;
+	for (const TCHAR* Dir : { TEXT("Source"), TEXT("Config"), TEXT("Content/SimCatalog") })
+	{
+		for (const TCHAR* Ext : { TEXT("*.cpp"), TEXT("*.h"), TEXT("*.cs"), TEXT("*.ini"), TEXT("*.json"), TEXT("*.csv") })
+		{
+			TArray<FString> Found;
+			IFileManager::Get().FindFilesRecursive(Found, *FPaths::Combine(FPaths::ProjectDir(), Dir), Ext, true, false);
+			Files.Append(Found);
+		}
+	}
+	TestTrue(TEXT("des fichiers a lire"), Files.Num() > 100);
+	for (const FString& File : Files)
+	{
+		if (FPaths::GetCleanFilename(File).StartsWith(TEXT("Names_"))) { continue; }
+		FString Text;
+		if (!FFileHelper::LoadFileToString(Text, *File)) { continue; }
+		for (const FString& W : Words) { if (Text.Contains(W, ESearchCase::IgnoreCase)) { AddError(FString::Printf(TEXT("%s contient « %s »"), *File, *W)); } }
+	}
+	// Chaque ecole a ses quatre formes, dans les deux langues.
+	const TSharedPtr<const FSchoolBook> Book = LoadDefaultSchools();
+	TestEqual(TEXT("dix ecoles"), Book->List.Num(), 10);
+	for (const FSchoolDef& S : Book->List)
+	{
+		TestEqual(FString::Printf(TEXT("%s : trois interdits"), *S.Id.ToString()), S.Taboos.Num(), 3);
+		for (const TCHAR* Language : { TEXT("fr"), TEXT("en") })
+		{
+			for (const ENameForm Form : { ENameForm::One, ENameForm::Many, ENameForm::The, ENameForm::Of })
+			{
+				const FString Key = FString::Printf(TEXT("School.%s.%s"), *S.Id.ToString(), NameFormKey(Form));
+				const FString Name = SimNameTextIn(Language, Key);
+				TestTrue(FString::Printf(TEXT("%s en %s"), *Key, Language), !Name.IsEmpty() && Name != Key);
+			}
+		}
+	}
+	FSchoolBook Bad;
+	TArray<FString> Errors;
+	TestFalse(TEXT("un interdit inconnu est refuse"), ParseSchools(TEXT("[{\"Id\":\"X\",\"Power\":\"Ki\",\"Taboos\":[{\"Act\":\"Inconnu\",\"Weight\":100}]}]"), Bad, Errors));
+	TestTrue(TEXT("et le message le nomme"), Errors.Num() > 0 && Errors[0].Contains(TEXT("Inconnu")));
+	return true;
+}
+
+// Coupee : ni foi, ni lieu sacre, ni clerge, et la valeur de la phase 7 intacte. Allumee : la meme valeur, au depart.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestOff, "VoxelSim.Faith.OffIsPhase10", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestOff::RunTest(const FString&)
+{
+	FSimWorld Off, On;
+	FthTestWorld(Off, 4101, 60, nullptr, 45, 45, 50, [](FSimWorldConfig& C) { C.Faith.bEnabled = false; });
+	FthTestWorld(On, 4101);
+	TestEqual(TEXT("aucune foi"), Off.Faiths.Num(), 0);
+	TestFalse(TEXT("aucun lieu sacre"), Off.Cult.Place.IsValid() || Off.Locations.ContainsByPredicate([](const FSimLocation& L) { return L.PlaceType == FName(TEXT("Church")); }));
+	TestFalse(TEXT("aucun clerge"), FindClergy(Off).IsValid());
+	TestEqual(TEXT("aucune dime"), TitheRate(Off), 0);
+	TestTrue(TEXT("un lieu sacre"), On.Cult.Place.IsValid());
+	TestTrue(TEXT("un clerge"), FindClergy(On).IsValid());
+	TestEqual(TEXT("autant de fois que d'habitants"), On.Faiths.Num(), On.Population.Num());
+	int32 Same = 0, Lower = 0, Other = 0;
+	for (int32 i = 0; i < FMath::Min(Off.Population.Num(), On.Population.Num()); ++i)
+	{
+		const FNpcRecord& A = Off.Population[i];
+		const FNpcRecord& B = On.Population[i];
+		if (A.Identity.Seed != B.Identity.Seed || B.Identity.Id == FindClergy(On)) { continue; }
+		const int32 Was = ValueAt(Off, A, ESimValue::Faith), Now = ValueAt(On, B, ESimValue::Faith);
+		if (Was == Now) { ++Same; }
+		else if (On.Faiths[i].School == FaithSchool::None && Now < Was) { ++Lower; }
+		else { ++Other; }
+	}
+	AddInfo(FString::Printf(TEXT("meme foi %d, baissee car sans ecole %d, autre %d"), Same, Lower, Other));
+	TestTrue(TEXT("presque tous gardent leur foi"), Same > On.Population.Num() * 8 / 10);
+	TestEqual(TEXT("aucun ecart inexplique"), Other, 0);
+	AdvanceSimTo(Off, Off.Now + 40 * SimTime::Day);
+	TestEqual(TEXT("toujours aucune foi"), Off.Faiths.Num(), 0);
+	return FthTestOk(*this, Off);
+}
+
+// « Le ki ne prend jamais l'initiative. »
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestKi, "VoxelSim.Faith.KiNeverStarts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestKi::RunTest(const FString&)
+{
+	FSimWorld World;
+	FthTestWorld(World, 4102, 60, TEXT("KiStrongest"), 45, 10, 50, [](FSimWorldConfig& C) { C.Faith.ZealFrom = -500; });   // le pire clerge, le pire pays
+	int32 Ki = 0;
+	for (int32 s = 1; s <= World.Schools->List.Num(); ++s)
+	{
+		const bool bKi = World.Schools->List[s - 1].Power == EPowerSource::Ki;
+		Ki += bKi ? 1 : 0;
+		TestEqual(*World.Schools->List[s - 1].Id.ToString(), MayStartReligiousHostility(World, (uint8)s), !bKi);
+	}
+	TestEqual(TEXT("quatre ecoles du ki"), Ki, 4);
+	TestFalse(TEXT("sans foi, rien a imposer"), MayStartReligiousHostility(World, FaithSchool::None));
+	AdvanceSimTo(World, World.Now + 400 * SimTime::Day);
+	AddInfo(DescribeFaith(World));
+	TestTrue(TEXT("il y a eu des sermons"), World.FaithStats.Ceremonies > 40);
+	TestEqual(TEXT("aucune hostilite commencee par le ki"), World.FaithStats.KiHostile, 0);
+
+	FSimWorld Mana;                                            // le meme reglage, une autre religion : la, cela arrive
+	FthTestWorld(Mana, 4102, 60, TEXT("ManaChosen"), 45, 10, 50, [](FSimWorldConfig& C) { C.Faith.ZealFrom = -500; });
+	AdvanceSimTo(Mana, Mana.Now + 400 * SimTime::Day);
+	AddInfo(FString::Printf(TEXT("contre une autre religion : ki %d (s'est tu %d fois), mana %d"), World.FaithStats.KiHostile, World.FaithStats.KiPassedOver, Mana.FaithStats.OtherHostile));
+	TestTrue(TEXT("l'occasion s'est presentee au ki"), World.FaithStats.KiPassedOver > 0);
+	TestTrue(TEXT("ailleurs, un clerge zele le fait"), Mana.FaithStats.OtherHostile > 0);
+	return FthTestOk(*this, World);
+}
+
+// Une religion qui ne change qu'un dialogue ne sert a rien.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestLife, "VoxelSim.Faith.SchoolChangesLife", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestLife::RunTest(const FString&)
+{
+	int32 Tavern[2] = {}, Field[2] = {};
+	const TCHAR* const Schools[2] = { TEXT("KiMastery"), TEXT("FruitPact") };
+	for (int32 k = 0; k < 2; ++k)
+	{
+		FSimWorld World;
+		FthTestWorld(World, 4103, 60, Schools[k]);
+		const FSimTime End = World.Now + 60 * SimTime::Day;
+		while (World.Now < End)
+		{
+			AdvanceSimTo(World, World.Now + SimTime::Hour);
+			for (const FNpcRecord& R : World.Population)
+			{
+				if (!IsSimulatedNpc(R)) { continue; }
+				Tavern[k] += R.State.Activity.Type == ENpcActivity::Relax ? 1 : 0;
+				Field[k] += R.State.Activity.Type == ENpcActivity::Work ? 1 : 0;
+			}
+		}
+		FthTestOk(*this, World);
+	}
+	AddInfo(FString::Printf(TEXT("heures de taverne : %s %d, %s %d ; de travail : %d et %d"), Schools[0], Tavern[0], Schools[1], Tavern[1], Field[0], Field[1]));
+	TestTrue(TEXT("ou s'enivrer est interdit, on boit au moins un dixieme de moins"), Tavern[0] * 10 < Tavern[1] * 9);
+	TestTrue(TEXT("mais personne n'y renonce tout a fait"), Tavern[0] > 0);
+	return true;
+}
+
+// Dans chaque village, les trois religions vivent encore apres cinq ans.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestThree, "VoxelSim.Faith.ThreeReligionsLive", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestThree::RunTest(const FString&)
+{
+	for (const TCHAR* School : { TEXT("KiHarmony"), TEXT("ManaStudy"), TEXT("FruitGift") })
+	{
+		FSimWorld World;
+		FthTestWorld(World, 4104, 80, School);
+		const int32 Before = MinorityPerMille(World);
+		AdvanceSimTo(World, World.Now + 5 * SimTime::Year);
+		const int32 After = MinorityPerMille(World);
+		int32 By[(int32)EPowerSource::Count] = {};
+		for (int32 i = 0; i < World.Faiths.Num(); ++i) { if (IsSimulatedNpc(World.Population[i])) { ++By[(int32)PowerOfSchool(World, World.Faiths[i].School)]; } }
+		AddInfo(FString::Printf(TEXT("%s : minorites %d puis %d pour mille ; ki %d, mana %d, fruit %d, aucune %d\n%s"), School, Before, After, By[1], By[2], By[3], By[0], *DescribeFaith(World)));
+		TestTrue(TEXT("les trois religions vivent"), By[1] > 0 && By[2] > 0 && By[3] > 0);
+		TestTrue(TEXT("la minorite ne disparait pas"), After * 2 > Before);
+		TestTrue(TEXT("et ne prend pas le village en cinq ans"), After < 500);
+		FthTestOk(*this, World);
+	}
+	return true;
+}
+
+// Jamais plus de cinq pour cent du monde ; ni le culte ni la loi n'entrent dans l'attirance.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestShare, "VoxelSim.Faith.WorldShareUnderFive", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestShare::RunTest(const FString&)
+{
+	FCoupleRules Rules;
+	Rules.bUnderFive = true;
+	int64 Sum = 0;
+	int32 Low = 1000, High = 0, Drawn = 0;
+	constexpr int32 Regions = 400, People = 63000;
+	for (int32 k = 0; k < Regions; ++k)
+	{
+		const int32 Rate = SameSexRatePerMille(Rules, 9000 + k);
+		Sum += Rate; Low = FMath::Min(Low, Rate); High = FMath::Max(High, Rate);
+	}
+	for (int32 i = 0; i < People; ++i)
+	{
+		FNpcRecord R;
+		R.Identity.Seed = SimSeed::Combine(77, (uint64)i);
+		Drawn += IsDrawnToSameSex(Rules, 9000 + i % Regions, R) ? 1 : 0;
+	}
+	AddInfo(FString::Printf(TEXT("taux : de %d a %d, moyenne %lld ; dans un monde de %d : %d, soit %.1f pour mille"), Low, High, (long long)(Sum / Regions), People, Drawn, Drawn * 1000.0 / People));
+	TestTrue(TEXT("entre trente et cinquante"), Low >= 30 && High <= 50);
+	TestTrue(TEXT("quarante en moyenne"), Sum / Regions >= 38 && Sum / Regions <= 42);
+	TestTrue(TEXT("sous cinq pour cent du monde"), Drawn * 20 < People);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestLaw, "VoxelSim.Faith.MarriageLawByCountry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestLaw::RunTest(const FString&)
+{
+	struct FCase { int32 Learning, Tolerance; bool bAllowed; };
+	for (const FCase& C : { FCase{ 20, 20, false }, FCase{ 80, 10, true }, FCase{ 10, 80, true }, FCase{ 70, 70, true } })
+	{
+		for (const TCHAR* School : { TEXT("KiMastery"), TEXT("ManaChosen"), TEXT("FruitCurse") })
+		{
+			FSimWorld World;
+			FthTestWorld(World, 4105, 20, School, C.Learning, C.Tolerance);
+			TestEqual(FString::Printf(TEXT("savoir %d, tolerance %d, %s"), C.Learning, C.Tolerance, School), SameSexMarriageAllowed(World.Couple, World.WorldSeed), C.bAllowed);
+		}
+	}
+	return true;
+}
+
+// Expliquer : le savoir du pays change la reponse, et le meme deuil peut separer un couple.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestExplain, "VoxelSim.Faith.ExplainByCountry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestExplain::RunTest(const FString&)
+{
+	int32 Natural[2] = {}, All[2] = {};
+	for (int32 k = 0; k < 2; ++k)
+	{
+		FSimWorld World;
+		FthTestWorld(World, 4106, 80, TEXT("ManaChosen"), k == 0 ? 80 : 20, 40);
+		TArray<TPair<FNpcId, FNpcId>> Couples;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (IsSimulatedNpc(R) && R.State.Spouse.IsValid() && R.Identity.Id.Value < R.State.Spouse.Value && World.FindNpc(R.State.Spouse) && IsSimulatedNpc(*World.FindNpc(R.State.Spouse))) { Couples.Emplace(R.Identity.Id, R.State.Spouse); }
+		}
+		uint32 Fake = 1;                                       // un enfant perdu, le meme pour les deux
+		for (const auto& C : Couples)
+		{
+			FaithOnEvent(World, C.Key, EFaithEvent::DeathOfChild, Fake);
+			FaithOnEvent(World, C.Value, EFaithEvent::DeathOfChild, Fake);
+			++Fake;
+		}
+		for (int32 e = 0; e < (int32)EExplain::Count; ++e) { All[k] += World.FaithStats.Explained[e]; }
+		Natural[k] = World.FaithStats.Explained[(int32)EExplain::Natural];
+		AddInfo(FString::Printf(TEXT("savoir %d : %d couples\n%s"), k == 0 ? 80 : 20, Couples.Num(), *DescribeFaith(World)));
+		if (k == 1) { TestTrue(TEXT("au moins un couple se separe sur la foi"), World.FaithStats.Split > 0); }
+		FthTestOk(*this, World);
+	}
+	TestTrue(TEXT("pays savant : la nature d'abord"), Natural[0] * 2 > All[0]);
+	TestTrue(TEXT("pays sans savoir : rarement la nature"), Natural[1] * 5 < All[1]);
+
+	// Une pluie faite par magie : on la reconnait selon le savoir et l'instruction.
+	TestEqual(TEXT("borne"), SeesConjuredPerMille(100, 100), 950);
+	TestEqual(TEXT("cinq pour mille par point"), SeesConjuredPerMille(40, 20), 300);
+	FSimWorld Storm;
+	FthTestWorld(Storm, 4106, 80, TEXT("ManaStudy"), 90, 40, 0, [](FSimWorldConfig& C) { C.Weather = MakeShared<FFthTestStorm>(); });
+	for (const FNpcRecord& R : Storm.Population) { if (IsSimulatedNpc(R)) { FaithOnEvent(Storm, R.Identity.Id, EFaithEvent::Flood); } }
+	int32 Total = 0;
+	for (const int32 N : Storm.FaithStats.Explained) { Total += N; }
+	const int32 Magic = Storm.FaithStats.Explained[(int32)EExplain::Magic];
+	AddInfo(FString::Printf(TEXT("tempete magique : %d la reconnaissent sur %d"), Magic, Total));
+	TestTrue(TEXT("un pays savant reconnait la magie, sans etre infaillible"), Magic * 10 > Total * 3 && Magic < Total);
+	return true;
+}
+
+// Celui qui ne croit plus : il le cache la ou l'on juge, jamais en pays savant et tolerant.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestHide, "VoxelSim.Faith.PretendOnlyWhereJudged", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestHide::RunTest(const FString&)
+{
+	int32 Hide[2] = {}, Lost[2] = {};
+	for (int32 k = 0; k < 2; ++k)
+	{
+		FSimWorld World;
+		FthTestWorld(World, 4107, 80, TEXT("ManaChosen"), k == 0 ? 80 : 40, k == 0 ? 80 : 20);
+		const FNpcId Priest = FindClergy(World);
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 20 || R.Identity.Id == Priest || !SchoolDef(World, World.Faiths[i].School)) { continue; }
+			World.Faiths[i].Faith = 16;                        // au bord : un malheur de plus
+			for (uint32 e = 1; e <= 12 && SchoolDef(World, World.Faiths[i].School); ++e) { FaithOnEvent(World, R.Identity.Id, EFaithEvent::DeathOfChild, e); }
+			Lost[k] += World.Faiths[i].School == FaithSchool::None ? 1 : 0;
+			Hide[k] += World.Faiths[i].Has(FaithFlag::Pretends) ? 1 : 0;
+		}
+		AddInfo(DescribeFaith(World));
+		FthTestOk(*this, World);
+	}
+	AddInfo(FString::Printf(TEXT("savant et tolerant : %d ne croient plus, %d le cachent ; ailleurs : %d et %d"), Lost[0], Hide[0], Lost[1], Hide[1]));
+	TestEqual(TEXT("la ou personne ne juge, personne ne fait semblant"), Hide[0], 0);
+	TestTrue(TEXT("ailleurs, certains le cachent"), Hide[1] > 0);
+	TestTrue(TEXT("et d'autres le disent"), Hide[1] < Lost[1]);
+	return true;
+}
+
+// Le clerge meurt : un eleve prend la suite, ou l'ecole envoie quelqu'un. Jamais plus d'un an sans personne.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestHeir, "VoxelSim.Faith.ClergySuccession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestHeir::RunTest(const FString&)
+{
+	FSimWorld World;
+	FthTestWorld(World, 4108, 60);
+	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
+	int32 Longest = 0;
+	for (int32 k = 0; k < 4; ++k)
+	{
+		const FNpcId Was = FindClergy(World);
+		if (!TestTrue(TEXT("un clerge"), Was.IsValid())) { return false; }
+		if (k == 2) { World.Cult.Pupil = FNpcId(); }           // sans eleve : l'ecole envoie
+		KillNpc(World, Was);
+		int32 Days = 0;
+		while (!FindClergy(World).IsValid() && Days < 400) { AdvanceSimTo(World, World.Now + SimTime::Day); ++Days; }
+		Longest = FMath::Max(Longest, Days);
+		AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
+	}
+	AddInfo(FString::Printf(TEXT("la plus longue attente : %d jours\n%s"), Longest, *DescribeFaith(World)));
+	TestTrue(TEXT("les deux chemins ont servi"), World.FaithStats.Successions > 0 && World.FaithStats.Envoys > 0);
+	TestTrue(TEXT("jamais plus de trois cents jours"), Longest <= 301);
+	return FthTestOk(*this, World);
+}
+
+// Huit jours au lieu sacre, puis il se rend ou il part.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestAsylum, "VoxelSim.Faith.AsylumEightDays", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestAsylum::RunTest(const FString&)
+{
+	FSimWorld World;
+	FthTestWorld(World, 4109, 60);
+	AdvanceSimTo(World, World.Now + 10 * SimTime::Day);
+	const FNpcId Judge = FindOffice(World, EOffice::Judge), Victim = FindOffice(World, EOffice::Provost);
+	if (!TestTrue(TEXT("un juge et un prevot"), Judge.IsValid() && Victim.IsValid())) { return false; }
+	TArray<FNpcId> Ids;
+	for (const FNpcRecord& R : World.Population) { const int32 Age = R.GetAgeYears(World.Now); if (IsSimulatedNpc(R) && Age >= 20 && Age < 60 && R.Identity.Id != Judge && R.Identity.Id != Victim && R.Identity.Id != FindClergy(World)) { Ids.Add(R.Identity.Id); } }
+	int32 In = 0, Refused = 0;
+	TArray<TPair<FNpcId, uint32>> Safe;
+	for (int32 k = 0; k < Ids.Num() && In < 6; ++k)
+	{
+		const uint32 Case = OpenCase(World, EFactType::Struck, Victim, Victim, World.Eco.Hall, FIntPoint(0, 0), (int32)(World.Now / SimTime::Day) - 3 * k, 100, true);
+		FSimCase* C = World.Cases.FindByPredicate([Case](const FSimCase& X) { return X.Id == Case; });
+		if (!C) { continue; }
+		C->Accused = Ids[k]; C->Verdict = (uint8)EVerdict::Guilty; C->Stage = (uint8)ECaseStage::Closed; C->CloseDay = (int32)(World.Now / SimTime::Day); C->Sentence = (uint8)ESentence::Jail;
+		if (SeekAsylum(World, Ids[k], Case)) { ++In; Safe.Emplace(Ids[k], Case); } else { ++Refused; World.Cases.RemoveAll([Case](const FSimCase& X) { return X.Id == Case; }); }
+	}
+	TestTrue(TEXT("certains entrent, d'autres non"), In >= 4 && Refused > 0);
+	for (const auto& S : Safe)
+	{
+		const FSimSentence* H = FindHeld(World, S.Key);
+		TestTrue(TEXT("il est sous asile"), H && H->Kind == (uint8)ESentence::Asylum);
+		const FNpcRecord* R = World.FindNpc(S.Key);
+		TestTrue(TEXT("au lieu sacre"), HeldActivity(World, *R).Location == World.Cult.Place);
+	}
+	AdvanceSimTo(World, World.Now + 10 * SimTime::Day);
+	int32 Jail = 0, Gone = 0;
+	for (const auto& S : Safe)
+	{
+		const FSimSentence* H = FindHeld(World, S.Key);
+		TestFalse(TEXT("l'asile a une fin"), H && H->Kind == (uint8)ESentence::Asylum);
+		Jail += H && H->Kind == (uint8)ESentence::Jail ? 1 : 0;
+		Gone += FindOutlaw(World, S.Key) ? 1 : 0;
+	}
+	AddInfo(FString::Printf(TEXT("%d entrent, %d refuses ; apres huit jours : %d au cachot, %d partis\n%s"), In, Refused, Jail, Gone, *DescribeFaith(World)));
+	TestEqual(TEXT("chacun a fait son choix"), Jail + Gone, Safe.Num());
+	return FthTestOk(*this, World);
+}
+
+// Au milieu d'une ceremonie : sauver, recharger, et la suite est la meme.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestSave, "VoxelSim.Faith.SaveMidCeremony", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestSave::RunTest(const FString&)
+{
+	FSimWorld A;
+	FthTestWorld(A, 4110, 50);
+	AdvanceSimTo(A, A.Now + 35 * SimTime::Day);
+	while (!IsRestDay(A, A.Now / SimTime::Day)) { AdvanceSimTo(A, (A.Now / SimTime::Day + 1) * SimTime::Day); }
+	AdvanceSimTo(A, (A.Now / SimTime::Day) * SimTime::Day + 10 * SimTime::Hour);
+	int32 Praying = 0;
+	for (const FNpcRecord& R : A.Population) { Praying += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Ceremony ? 1 : 0; }
+	AddInfo(FString::Printf(TEXT("%d a la ceremonie, sur %d adultes"), Praying, FthTestLiving(A)));
+	TestTrue(TEXT("on est au milieu d'une ceremonie"), Praying > 10);
+	TArray<uint8> Bytes;
+	FMemoryWriter Writer(Bytes, true);
+	if (!TestTrue(TEXT("sauver"), SerializeSimWorld(Writer, A))) { return false; }
+	FSimWorld B;
+	FthTestWorld(B, 4110, 50);
+	FMemoryReader Reader(Bytes, true);
+	if (!TestTrue(TEXT("charger"), SerializeSimWorld(Reader, B))) { return false; }
+	TestEqual(TEXT("les fois"), B.Faiths.Num(), A.Faiths.Num());
+	TestTrue(TEXT("au meme octet"), A.Faiths.Num() == B.Faiths.Num() && FMemory::Memcmp(A.Faiths.GetData(), B.Faiths.GetData(), A.Faiths.Num() * sizeof(FSimFaith)) == 0);
+	const FSimTime End = A.Now + 9 * SimTime::Day;
+	AdvanceSimTo(A, End);
+	AdvanceSimTo(B, End);
+	TArray<uint8> Left, Right;
+	FMemoryWriter L(Left, true), M(Right, true);
+	SerializeSimWorld(L, A);
+	SerializeSimWorld(M, B);
+	TestTrue(TEXT("neuf jours plus tard, les deux mondes sont identiques"), Left == Right);
+	return FthTestOk(*this, B);
+}
+
+// Dime, dons, salaires, aides : pas un denier ni un kilo ne nait ou ne se perd.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFthTestMoney, "VoxelSim.Faith.NothingLost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FFthTestMoney::RunTest(const FString&)
+{
+	FSimWorld World;
+	FthTestWorld(World, 4111, 70);
+	const int64 Before = MoneyWithoutMint(World);
+	AdvanceSimTo(World, World.Now + 500 * SimTime::Day);
+	AddInfo(DescribeFaith(World));
+	TestEqual(TEXT("les deniers"), MoneyWithoutMint(World), Before);
+	TestTrue(TEXT("la dime est entree"), World.FaithStats.TitheKg > 0);
+	TestTrue(TEXT("le clerge est paye"), World.FaithStats.Wages > 0);
+	TestTrue(TEXT("les pauvres sont aides"), World.FaithStats.Aided > 0);
+	const FSimLocation* Place = FindLocation(World, World.Cult.Place);
+	TestTrue(TEXT("la caisse n'est jamais vide au point de devoir"), Place && Place->Money >= 0);
+	return FthTestOk(*this, World);
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimLifeTest.cpp` (modifié)

Pas de lieu sacré dans un monde sans catalogue.

```diff
--- avant
+++ apres
@@ -3,4 +3,5 @@
 #include "Sim/SimSocial.h"
 #include "Sim/SimPlaces.h"
+#include "Sim/SimCraft.h"
 #include "Npc/NpcRecord.h"
 
@@ -287,5 +288,6 @@
 	{
 		// Phase 10A : le colporteur, le soldat, le journalier et l'aventurier n'ont pas d'atelier, par choix.
-		if (Job.PlaceType.IsNone())
+		// Phase 11A : ce monde n'a pas de catalogue, donc pas de foi, donc pas de lieu sacre.
+		if (Job.PlaceType.IsNone() || !IsJobOpen(World, (int32)(&Job - World.Jobs.GetData())))
 		{
 			TestFalse(*FString::Printf(TEXT("%s : pas de lieu a lui"), *Job.Name), FindWorkplace(World, Job.Id).IsValid());
```

### `Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h` (modifié)

L'activité « cérémonie », et deux noms protégés retirés du code.

```diff
--- avant
+++ apres
@@ -83,5 +83,5 @@
 enum class ESkillDomain : uint8       // le DOMAINE seulement ; les competences sont des donnees
 {
-	MartialArts, Ki, Magic, DevilFruit, Stand, Craft,
+	MartialArts, Ki, Magic, Fruit, KiSpirit, Craft,
 	Count
 };
@@ -120,4 +120,5 @@
 	School = 22,             // phase 10C
 	Serve = 23,              // domestique, dans la maison de son patron (phase 10B)
+	Ceremony = 24,           // phase 11A : au lieu sacre, le jour de repos
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Des tirages à part : la foi ne change aucun ancien hasard.

```diff
--- avant
+++ apres
@@ -73,4 +73,5 @@
 	Lord = 34,               // phase 10C : le seigneur, son prevot, les crises
 	Journey = 35,            // phase 10D : voyages
+	Faith = 36,              // phase 11A : les ecoles, la foi, le clerge
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimBond.h` (modifié)

`TidyOccupants` : vider la liste d'un lieu sans attendre sa prochaine lecture.

```diff
--- avant
+++ apres
@@ -145,4 +145,5 @@
 VOXELAISIMULATIONMODULE_API bool IsSharingPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now);
 VOXELAISIMULATIONMODULE_API void  RebuildBondDerived(FSimWorld& World);            // chargement, creation, apres le menage des opinions
+VOXELAISIMULATIONMODULE_API void  TidyOccupants(FSimWorld& World, FLocationId Place);   // retire ceux qui n'y sont plus, sans attendre la prochaine lecture
 VOXELAISIMULATIONMODULE_API void  RebuildBondLinks(FSimWorld& World);              // seulement les liens (apres CompactSocial)
 VOXELAISIMULATIONMODULE_API void  BondOnDailyLifeEnabled(FSimWorld& World);        // amorcage des liens, une seule fois
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCountry.h` (modifié)

Ces trois nombres, et la seule définition d'un pays barbare.

```diff
--- avant
+++ apres
@@ -29,6 +29,10 @@
 	int32   Toll = 10;                   // peage, pour mille de la charge (10D)
 	int32   Measure = 1000;              // le boisseau du pays, pour mille du notre (10D)
+	int32   Learning = 50, Tolerance = 50, Law = 50;   // phase 11A : ce pays, de 0 a 100
 	int32   MarketDay = 2, RestDay = 6;  // jours de la semaine, 0 a 6
 };
+
+/** LA definition d'un pays barbare : ni savoir, ni tolerance. Servitude, mariage et superstition en dependent. */
+inline bool IsBarbarous(const FCountryDef& Country) { return Country.Learning < 35 && Country.Tolerance < 35; }
 
 struct FCountryBook { TArray<FCountryDef> List; };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCouple.h` (modifié)

Le réglage de cette attirance.

```diff
--- avant
+++ apres
@@ -114,4 +114,5 @@
 	int32 SameSexPerMille = 50;            // part de la population, plus ou moins 20 selon la region
 	int32 SameSexSpread = 20;
+	bool  bUnderFive = false;              // phase 11A : de 30 a 50 pour mille, quelle que soit la foi
 	int32 SameSexMax = 100;                // jamais plus de 10 %
 	int32 SameSexMarriagePerMille = 500;   // [P] part des regions qui reconnaissent ce mariage ; la phase 11 (cultes) le remplacera
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h` (modifié)

Deux causes de plus, à la fin de la liste sauvegardée.

```diff
--- avant
+++ apres
@@ -71,4 +71,6 @@
 	TookLife = 38,       // phase 9 : il a tue CauseId
 	Lacking = 39,        // phase 10A : froid, haillons ou toujours le meme pain
+	Sin = 40,            // phase 11A : il a brise un interdit de sa foi
+	Prayed = 41,         // phase 11A : une ceremonie
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

L'événement hebdomadaire de la cérémonie.

```diff
--- avant
+++ apres
@@ -23,4 +23,5 @@
 	Brawl       = 14,      // phase 9 : une dispute tourne aux coups (hors de la decision en cours)
 	TripStep    = 15,      // phase 10D : Primary passe un camp, ou arrive. Perime si World.Journeys attend un autre numero
+	Ceremony    = 16,      // phase 11A : la fin de la ceremonie, une fois par semaine. Aucun personnage.
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFaith.h` (nouveau fichier)

Les 4 octets par personne, les règles et les fonctions.

```diff
--- avant
+++ apres
@@ -0,0 +1,240 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimPlaces.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimNames.h"
+
+struct FSimWorld;
+struct FSimDate;
+struct FSimEvent;
+
+// =====================================================================
+//  Croire (phase 11A). Les ecoles viennent de Content/SimCatalog/Religions.json : en ajouter une ne demande aucun code.
+//  Une ecole se sauvegarde par sa CLE. En memoire, c'est son rang dans le livre + 1.
+// =====================================================================
+
+// Les interdits que le code sait reconnaitre. Ceux du fichier qui ne sont pas ici doivent y etre notes bInactive.
+enum class ETaboo : uint8
+{
+	None = 0,
+	Drink = 1,            // la taverne
+	StrikeFirst = 2,      // frapper le premier
+	ClearLand = 3,        // defricher
+	Beg = 4,              // demander du pain
+	InformOnFriend = 5,   // dire au prevot ce qu'un ami a fait
+	FalseWitness = 6,
+	WorkRestDay = 7,
+	LendForGain = 8,
+	RefuseHelp = 9,
+	BreakContract = 10,   // ne pas rendre ce que l'on doit
+	WelcomeBearer = 11,   // rester l'ami de quelqu'un qui montre un pouvoir
+	Count
+};
+
+// Comment on s'explique un malheur. Valeurs SAUVEGARDEES.
+enum class EExplain : uint8 { Natural = 0, Magic = 1, Fault = 2, Balance = 3, Trial = 4, Culprit = 5, Abandoned = 6, Count };
+// Ce qui arrive. Valeurs SAUVEGARDEES.
+enum class EFaithEvent : uint8 { DeathOfChild = 0, DeathOfSpouse = 1, DeathOfParent = 2, BadHarvest = 3, Flood = 4, GoodHarvest = 5, Count };
+
+struct FTabooRule { ETaboo Act = ETaboo::None; FName Name; int32 Weight = 0; };
+
+struct FSchoolDef
+{
+	FName Id;
+	EPowerSource Power = EPowerSource::None;
+	int32 Values[4] = {};                               // ESimValue : Honour, Faith, Family, Money
+	int32 Traits[(int32)EPersonalityAxis::Count] = {};  // vers ou l'ecole pousse un caractere, d'un point
+	int32 TabooWeight[(int32)ETaboo::Count] = {};       // 0 : permis
+	TArray<FTabooRule> Taboos;                          // les trois, meme ceux sans effet
+	int32 Explain[(int32)EExplain::Count] = {};
+	int32 Lean[(int32)EActivityOption::Count] = {};     // pour mille d'envie en plus ou en moins, a foi 100 ; 150 au plus
+	int32 FeastMonth = 1, FeastDay = 1;
+	int32 Share = 100;                                  // poids au tirage de l'ecole d'un village, dans sa religion
+};
+struct FSchoolBook { TArray<FSchoolDef> List; };
+
+/** Faux et des messages si le fichier est mauvais. Un interdit inconnu et non note inactif est refuse. */
+VOXELAISIMULATIONMODULE_API bool ParseSchools(const FString& Json, FSchoolBook& Out, TArray<FString>& OutErrors);
+/** Le fichier livre, lu une fois. S'il manque : aucune ecole, et la phase se coupe d'elle-meme. */
+VOXELAISIMULATIONMODULE_API TSharedPtr<const FSchoolBook> LoadDefaultSchools();
+
+namespace FaithSchool { constexpr uint8 None = 0; constexpr uint8 Many = 255; }
+namespace FaithFlag
+{
+	constexpr uint8 Pretends = 1;    // il ne croit plus, et le cache
+	constexpr uint8 Bearer = 2;      // porteur : grande energie, grande foi, et il a vu
+	constexpr uint8 Changed = 4;     // converti dans l'annee
+	constexpr uint8 Pupil = 8;       // l'eleve du clerge
+	constexpr uint8 SawProof = 16;
+}
+
+struct FSimFaith                         // 4 octets, PARALLELE a Population
+{
+	uint8 School = FaithSchool::None;
+	uint8 Faith = 0;                     // 0 a 100 : LA valeur « foi » de la phase 7, des que la phase est allumee
+	uint8 Potential = 0;                 // energie, 0 a 100
+	uint8 Flags = 0;
+	bool Has(uint8 F) const { return (Flags & F) != 0; }
+};
+static_assert(sizeof(FSimFaith) == 4, "FSimFaith : 4 octets");
+
+// La derniere explication de quelqu'un : pour la fiche, et pour raconter. Un journal borne.
+struct FSimExplanation
+{
+	FNpcId Npc;
+	int32  Day = 0;
+	uint32 CauseId = 0;                  // le mort, 0 sinon
+	int16  Score[(int32)EExplain::Count] = {};
+	uint8  Event = 0;
+	uint8  Choice = 0;
+	int8   Move = 0;                     // ce que sa foi a gagne ou perdu
+	uint8  Pad[3] = {};
+};
+
+struct FSimCult
+{
+	FLocationId Place;                   // le lieu sacre : sa caisse et son grenier
+	FNpcId  Pupil;
+	int32   EmptySince = -1;             // plus de clerge depuis ce jour
+	int32   EnvoyDay = 0;                // l'ecole envoie quelqu'un former un habitant
+	uint8   Dominant = 0;                // l'ecole du village (rang en memoire, cle dans la sauvegarde)
+	int32   DominantShare = 0;           // pour mille des habitants, compte chaque mois
+	int32   GoneDay = -1;                // le jour de la derniere ceremonie programmee
+	bool    bSeeded = false;
+};
+
+struct FFaithRules
+{
+	bool  bEnabled = true;               // coupe : exactement la phase 10
+	bool  bProofs = true;                // coupe : aucun signe, donc une religion peut mourir (essai)
+	FName ForcedSchool;                  // l'ecole du village, imposee par un essai
+
+	// ---------- Au depart, pour mille ----------
+	int32 Same = 750, Sister = 120, Other = 100;   // le reste : aucune, ou un peu toutes
+	int32 OpenRest = 150;                // ce reste, en pays savant et tolerant
+	int32 CivilFrom = 60;                // savant et tolerant : les deux curseurs au-dela
+
+	// ---------- Expliquer, bouger ----------
+	int32 LearnedFrom = 60, LearnedBonus = 400, IgnorantBelow = 35;
+	int32 Draw = 150;                    // hasard, en plus ou en moins
+	int32 ThankPerMille = 100;           // une bonne moisson attribuee a une priere
+	int32 HomeGap = 15;                  // un point par an vers les siens, au-dela
+	int32 KeepExplanations = 400;
+
+	// ---------- Changer ----------
+	int32 FaithWeight = 3, FamilyWeight = 100, HabitMax = 150, HabitPerYear = 3;
+	int32 PowerFactor = 2, BearerFactor = 4;
+	int32 PretendBelow = 15;
+	int32 ConfidePerMille = 40;          // par mois, a un ami
+
+	// ---------- Porteurs ----------
+	int32 BearerPotential = 60, BearerFaith = 70;
+	int32 SignPerMille = 25;             // par mois et par porteur
+	int32 ProofPull = 520;
+
+	// ---------- Clerge et lieu sacre ----------
+	int32 CeremonyFrom = 8 * 60 + 15, CeremonyTo = 9 * 60 + 45, CeremonyEnd = 10 * 60 + 45;
+	int32 WagePerMille = 700;            // d'une journee de garde
+	int32 WorksKeepDays = 400;           // journees gardees en caisse ; au-dela, le lieu sacre fait travailler
+	int32 WorksPerMille = 400;           // par mois, de ce qui depasse
+	int32 WorksDays = 12;                // journees au plus par adulte et par mois
+	int32 GiftPerMilleWeek = 2;          // de la bourse, a foi 100
+	int32 GiftWithTithe = 1;             // la ou l'on donne deja la dime
+	int32 KeepKg = 400;                  // de grain, pour les pauvres
+	int32 AidKgPerMouth = 12;
+	int32 AsylumDays = 8;
+	int32 EnvoyMin = 60, EnvoySpread = 240;
+	int32 EmbezzlePerMille = 120;        // par mois, chez un clerge malhonnete
+	int32 ZealFrom = 60;
+};
+
+struct FFaithStats
+{
+	int32 SchoolChanges = 0, PowerChanges = 0, Proofs = 0, Signs = 0, Pretenders = 0, Confided = 0;
+	int32 Explained[(int32)EExplain::Count] = {};
+	int32 Broken[(int32)ETaboo::Count] = {};
+	int32 Ceremonies = 0, Present = 0, Sermons[4] = {};
+	int32 Successions = 0, Envoys = 0, Embezzled = 0, Aided = 0;
+	int32 Asylum = 0, AsylumSurrender = 0, AsylumExile = 0, AsylumBroken = 0;
+	int32 Split = 0;                     // couples que le meme deuil a separes sur la foi
+	int32 KiHostile = 0;                 // doit rester a zero : la regle du ki
+	int32 OtherHostile = 0;              // un sermon contre quelqu'un d'une autre religion, hors du ki
+	int64 Works = 0;                     // chantiers du lieu sacre
+	int32 KiPassedOver = 0;              // le ki aurait pu, et s'est tu
+	int64 AdultYears = 0;                // pour mille adultes et par an
+	int64 TitheKg = 0, Gifts = 0, Fees = 0, Wages = 0, Stolen = 0, AidKg = 0, AidMoney = 0;
+	FString Couple, Pretender, Clergy, Change;   // des vies, pour le rapport
+};
+
+// ---------- Lire ----------
+/** La phase peut exister dans ce monde : metiers, marche et seigneur allumes. */
+VOXELAISIMULATIONMODULE_API bool FaithRuled(const FSimWorld& World);
+/** Elle tourne : vie quotidienne, et chacun a recu sa foi. */
+VOXELAISIMULATIONMODULE_API bool FaithOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const FSimFaith* FaithOf(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API const FSchoolDef* SchoolDef(const FSimWorld& World, uint8 School);
+VOXELAISIMULATIONMODULE_API uint8 SchoolByName(const FSimWorld& World, FName Id);
+VOXELAISIMULATIONMODULE_API EPowerSource PowerOfSchool(const FSimWorld& World, uint8 School);
+VOXELAISIMULATIONMODULE_API FString SchoolText(const FSimWorld& World, uint8 School, ENameForm Form = ENameForm::The);
+/** LA regle du ki : faux pour toutes ses ecoles. Garde toute hostilite contre une foi. */
+VOXELAISIMULATIONMODULE_API bool MayStartReligiousHostility(const FSimWorld& World, uint8 School);
+/** Chance, pour mille, de reconnaitre un temps fait par magie : savoir du pays et instruction. */
+VOXELAISIMULATIONMODULE_API int32 SeesConjuredPerMille(int32 Learning, int32 Letters);
+VOXELAISIMULATIONMODULE_API bool IsCivilised(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FNpcId FindClergy(const FSimWorld& World);
+/** Ce que coute un interdit dans une note, 0 s'il est permis : Foi x Poids / 100. */
+VOXELAISIMULATIONMODULE_API int32 TabooCost(const FSimWorld& World, const FNpcRecord& Record, ETaboo Act);
+/** Poids d'une option d'activite : penchant de l'ecole et interdits. 1000 : neutre. */
+VOXELAISIMULATIONMODULE_API int32 FaithOptionPerMille(const FSimWorld& World, const FNpcRecord& Record, const FActivityOption& Option);
+/** Ce que l'accord d'une famille perd quand les ecoles different (0 ou negatif). */
+VOXELAISIMULATIONMODULE_API int32 FaithAccord(const FSimWorld& World, const FNpcRecord& Decider, const FNpcRecord& Mine, const FNpcRecord& Suitor);
+/** Le four, baisse la ou la dime existe ; et la part de la dime. */
+VOXELAISIMULATIONMODULE_API int32 OvenRate(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API int32 TitheRate(const FSimWorld& World);
+
+// ---------- Agir ----------
+VOXELAISIMULATIONMODULE_API void DriftFaith(FSimWorld& World, FNpcId Id, int32 Points);
+VOXELAISIMULATIONMODULE_API void TabooBroken(FSimWorld& World, FNpcId Id, ETaboo Act);
+/** Un evenement fort : il l'explique, puis en tire une conclusion. */
+VOXELAISIMULATIONMODULE_API void FaithOnEvent(FSimWorld& World, FNpcId Id, EFaithEvent Event, uint32 CauseId = 0);
+/** Il a vu un vrai pouvoir. */
+VOXELAISIMULATIONMODULE_API void FaithProof(FSimWorld& World, FNpcId Witness, FNpcId Bearer);
+/** Il y pense, apres un choc, un mariage, un maitre admire, une preuve. Vrai s'il change. */
+VOXELAISIMULATIONMODULE_API bool ConsiderSchool(FSimWorld& World, FNpcId Id, uint8 NewSchool, int32 Pull);
+VOXELAISIMULATIONMODULE_API void FaithOnMarriage(FSimWorld& World, FNpcId A, FNpcId B);
+VOXELAISIMULATIONMODULE_API void FaithOnBurial(FSimWorld& World, FNpcId Dead);
+/** Un service paye au lieu sacre, si l'on en a les moyens. */
+VOXELAISIMULATIONMODULE_API void CultFee(FSimWorld& World, FNpcId Payer);
+/** Le poids du jour de repos selon son ecole. 1000 : comme avant. */
+VOXELAISIMULATIONMODULE_API int32 RestDayWeight(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API void PayTithe(FSimWorld& World, FGoodIndex Crop, int32 Kg);
+VOXELAISIMULATIONMODULE_API void AddFaithOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
+VOXELAISIMULATIONMODULE_API void ExecuteCeremony(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void SeedFaiths(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void FaithVillageDay(FSimWorld& World, const FSimDate& Date);
+/** Il demande l'asile au lieu de sa peine. Une fois par affaire. */
+VOXELAISIMULATIONMODULE_API bool SeekAsylum(FSimWorld& World, FNpcId Accused, uint32 Case);
+/** Ce qu'une peine d'asile devient apres ses huit jours. */
+VOXELAISIMULATIONMODULE_API void AsylumEnd(FSimWorld& World, FNpcId Npc, uint32 Case);
+VOXELAISIMULATIONMODULE_API void CultVillageDay(FSimWorld& World, const FSimDate& Date);   // SimCult.cpp : le clerge, la caisse, l'asile
+VOXELAISIMULATIONMODULE_API void AppointClergy(FSimWorld& World, FNpcId Npc);
+/** Il prete avec interet, ou sa foi le lui interdit. */
+VOXELAISIMULATIONMODULE_API bool LendsForGain(const FSimWorld& World, const FNpcRecord& Record);
+/** Pose le taux d'attirance et la loi du mariage. A la creation, et apres un chargement. */
+VOXELAISIMULATIONMODULE_API void ApplyFaithRules(FSimWorld& World);
+/** Ce que l'ecole ajoute a une valeur (honneur, famille, argent). */
+VOXELAISIMULATIONMODULE_API int32 FaithValueBonus(const FSimWorld& World, const FSimFaith& Faith, int32 Value);
+/** Un clerge prend dans la caisse (SimTheft.cpp : la verite s'ecrit la-bas). */
+VOXELAISIMULATIONMODULE_API int64 EmbezzleBox(FSimWorld& World, FNpcId Thief, FLocationId Place, int64 Deniers);
+
+// ---------- Sauver, verifier, montrer ----------
+VOXELAISIMULATIONMODULE_API void  SerializeFaithBlock(FArchive& Ar, FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool  ValidateFaith(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeFaith(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatFaithSheet(const FSimWorld& World, FNpcId Id);
+VOXELAISIMULATIONMODULE_API const TCHAR* ExplainName(EExplain Choice);
+VOXELAISIMULATIONMODULE_API const TCHAR* TabooName(ETaboo Act);
+/** Part, pour mille, des croyants d'une autre religion que celle du village. */
+VOXELAISIMULATIONMODULE_API int32 MinorityPerMille(const FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimJustice.h` (modifié)

La peine « asile », à la fin de la liste.

```diff
--- avant
+++ apres
@@ -25,5 +25,5 @@
 enum class ECaseStage : uint8 { Inquiry = 0, Pressure = 1, Duel = 2, Closed = 3, Count };
 enum class EVerdict : uint8 { Open = 0, Guilty = 1, Freed = 2, Unsolved = 3, Count };
-enum class ESentence : uint8 { None = 0, Restore = 1, Fine = 2, Pillory = 3, Jail = 4, Banish = 5, Death = 6, Custody = 7, Count };
+enum class ESentence : uint8 { None = 0, Restore = 1, Fine = 2, Pillory = 3, Jail = 4, Banish = 5, Death = 6, Custody = 7, Asylum = 8, Count };
 enum class EDepositionKind : uint8 { Direct = 0, Hearsay = 1, Clue = 2, KnownConflict = 3, Alibi = 4, NamedByAccused = 5, Confession = 6, Denial = 7, Bribe = 8, Count };
 
@@ -105,4 +105,6 @@
 
 VOXELAISIMULATIONMODULE_API void HoldNpc(FSimWorld& World, FNpcId Npc, ESentence Kind, int32 Days, uint32 Case);   // l'enferme, quoi qu'il fasse
+/** Execute la peine deja ecrite dans l'affaire (phase 11A : apres un asile, ou malgre lui). */
+VOXELAISIMULATIONMODULE_API void CarryOutSentence(FSimWorld& World, uint32 Case);
 VOXELAISIMULATIONMODULE_API const FSimSentence* FindHeld(const FSimWorld& World, FNpcId Npc);   // enferme ou expose : il ne choisit plus
 VOXELAISIMULATIONMODULE_API FSimActivityChoice HeldActivity(const FSimWorld& World, const FNpcRecord& R);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h` (modifié)

L'option « cérémonie », le terme « foi », deux cases de plus.

```diff
--- avant
+++ apres
@@ -38,4 +38,5 @@
 	HireWait, Serve,                            // phase 10B : chercher une journee, servir
 	School,                                     // phase 10C
+	Ceremony,                                   // phase 11A
 	Count
 };
@@ -66,4 +67,5 @@
 	Moral,       // phase 9 : ce que sa morale et sa peur laissent passer
 	Rest,        // phase 10B : un jour de repos, on vous regarde
+	Faith,       // phase 11A : ce que son ecole aime ou interdit
 	Count
 };
@@ -161,5 +163,5 @@
 	EActivityOption    Option = EActivityOption::Idle;
 	int32              Score = 0;
-	static constexpr int32 MaxTerms = 11;      // phase 7 : 5 ne suffisaient plus (champ : 5 + emotion, phobie, inertie, habitude = 9) ; un terme perdu fausserait la fiche
+	static constexpr int32 MaxTerms = 13;      // phase 7 : 5 ne suffisaient plus (champ : 5 + emotion, phobie, inertie, habitude = 9) ; un terme perdu fausserait la fiche
 	FActivityTermValue Terms[MaxTerms];
 	int32              NumTerms = 0;
```

### `Source/VoxelAISimulationModule/Public/Sim/SimNames.h` (nouveau fichier)

Les quatre formes d'un nom.

```diff
--- avant
+++ apres
@@ -0,0 +1,23 @@
+#pragma once
+
+#include "CoreMinimal.h"
+
+// =====================================================================
+//  Les noms provisoires (phase 11A) : un seul endroit a changer, Content/SimCatalog/Names_fr.csv et Names_en.csv.
+//  Le code et les sauvegardes ne connaissent que des cles. L'essai Faith.NamesLiveInOneFile le verifie.
+// =====================================================================
+enum class EPowerSource : uint8 { None = 0, Ki = 1, Mana = 2, Fruit = 3, Count };
+
+// Quatre formes : une phrase ne colle jamais « du » et un nom.
+enum class ENameForm : uint8 { One = 0, Many = 1, The = 2, Of = 3, Count };
+
+/** Un texte de la table, dans la langue du jeu (francais, sinon anglais). La cle elle-meme si elle manque : cela se voit. */
+VOXELAISIMULATIONMODULE_API FString SimNameText(const FString& Key);
+/** La meme, dans une langue choisie : "fr" ou "en". */
+VOXELAISIMULATIONMODULE_API FString SimNameTextIn(const TCHAR* Language, const FString& Key);
+VOXELAISIMULATIONMODULE_API bool    HasSimName(const TCHAR* Language, const FString& Key);
+
+VOXELAISIMULATIONMODULE_API const TCHAR* PowerKey(EPowerSource Power);      // "Ki", "Mana", "Fruit"
+VOXELAISIMULATIONMODULE_API const TCHAR* NameFormKey(ENameForm Form);
+VOXELAISIMULATIONMODULE_API FString PowerName(EPowerSource Power, ENameForm Form = ENameForm::The);
+VOXELAISIMULATIONMODULE_API FString SchoolName(FName School, ENameForm Form = ENameForm::The);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlaces.h` (modifié)

Le drapeau « clergé » d'un métier.

```diff
--- avant
+++ apres
@@ -75,4 +75,5 @@
 	bool    bTownPaid = false;                      // ne fabrique rien : la halle le paie a la semaine
 	bool    bEssential = false;                     // phase 10A : au moins un des 300 habitants
+	bool    bClergy = false;                        // phase 11A : nomme par sa foi (SimCult.cpp), jamais embauche
 	bool    bLabourer = false;                      // phase 10A : celui qui n'a pas de place ailleurs
 	int32   Prestige = 400;                         // phase 10A : ce que le village en pense, 0 a 1000
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlot.h` (modifié)

Le compte des tromperies mal jugées.

```diff
--- avant
+++ apres
@@ -66,4 +66,5 @@
 	int64 Helped = 0, Dissuaded = 0, Found = 0, FoundBySearch = 0, FoundLate = 0, Confessed = 0, Brawls = 0, Separated = 0, Tavern = 0, WoundDeaths = 0;
 	int64 RightVerdicts = 0, WrongVerdicts = 0;   // mesure seulement : la justice ne les lit jamais
+	int64 WrongCheats = 0;               // dont les affaires de tromperie
 	int64 MurdersByMotive[16] = {};
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSocial.h` (modifié)

Ces trois raisons, à la fin de la liste.

```diff
--- avant
+++ apres
@@ -45,4 +45,7 @@
 	WorkedHoliday = 27,  // phase 10 : "il a travaille un jour saint"
 	OrderLate     = 28,  // phase 10B : "sa commande n'arrive pas"
+	FaithGap      = 29,  // phase 11A : "son pouvoir est une insulte a ma foi"
+	Blamed        = 30,  // phase 11A : "mon malheur vient de lui"
+	Sermon        = 31,  // phase 11A : "on nous a demande de l'aider"
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTalk.h` (modifié)

Ces cinq faits, à la fin de la liste.

```diff
--- avant
+++ apres
@@ -62,4 +62,9 @@
 	TaxCheat = 41,            // Object : 0
 	Rioted = 42,              // Object : 0. Subject : le meneur
+	BrokeTaboo = 43,          // phase 11A. Object : 0
+	Unbeliever = 44,          // Object : 0. Un secret
+	SawSign = 45,             // Object : 0. Subject : un porteur
+	BrokeAsylum = 46,         // Object : celui que l'asile protegeait. Subject : le juge
+	ChangedFaith = 47,        // Object : 0
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWeather.h` (modifié)

D'où vient un temps : naturel, ou magique. Seuls les essais en créent.

```diff
--- avant
+++ apres
@@ -12,4 +12,7 @@
 // =====================================================================
 
+// Phase 11A : d'ou vient ce temps. Rien ne le fabrique encore : seuls les essais creent une tempete magique.
+enum class EWeatherCause : uint8 { Natural = 0, Conjured = 1 };
+
 struct FSimWeatherDay
 {
@@ -20,4 +23,5 @@
 	int32 HailRadiusM = 0;               // la grele est LOCALE : un disque, pas tout le village
 	FIntPoint HailOffsetM = FIntPoint::ZeroValue;   // centre du disque, depuis le centre du village
+	EWeatherCause Cause = EWeatherCause::Natural;
 };
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les données de la phase dans le monde.

```diff
--- avant
+++ apres
@@ -40,4 +40,5 @@
 #include "Sim/SimPlayerTrade.h"
 #include "Sim/SimPlayerShop.h"
+#include "Sim/SimFaith.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -98,4 +99,7 @@
 	FJourneyRules      Journey;
 	FAdventureRules    Adventure;
+	FFaithRules        Faith;
+	FName              Country;                 // vide : celui de la carte. Les bancs et les essais en choisissent un
+	TSharedPtr<const FSchoolBook> Schools;      // phase 11A. Nul : le fichier livre
 	TArray<FTownSeed>  TownSeeds;               // phase 10D : les autres villes. Vide : aucune, et personne ne voyage
 	TSharedPtr<const FCountryBook> Countries;   // nul : le fichier livre
@@ -185,4 +189,6 @@
 	FJourneyRules        JourneyRules;
 	FAdventureRules      Adventure;
+	FFaithRules          FaithRules;
+	TSharedPtr<const FSchoolBook> Schools;    // phase 11A : les ecoles ; une sauvegarde les ecrit par leur nom
 	TArray<FTownSeed>    TownSeeds;                 // configuration, jamais sauvegarde : ne sert qu'une fois
 	TSharedPtr<const FCountryBook> Countries;  // les fiches ; le monde sauve le NOM du sien
@@ -359,4 +365,8 @@
 	TArray<FSimHelpRequest>      HelpRequests;      // phase 8 : demandes d'aide de ce matin, triees (type, demandeur)
 
+	TArray<FSimFaith>            Faiths;            // phase 11A : PARALLELE a Population. Sauvegarde. Vide : phase coupee
+	FSimCult                     Cult;              // phase 11A : le lieu sacre, l'ecole du village. Sauvegarde
+	TArray<FSimExplanation>      Explanations;      // phase 11A : les derniers malheurs, expliques. Sauvegarde, borne
+
 	// ---------- Statistiques et journal : transitoires, ni sauvegardes ni dans l'empreinte ----------
 	int32                        DailyActions[(int32)ENpcActivity::Count] = {};   // activites demarrees aujourd'hui
@@ -393,4 +403,5 @@
 	FHireStats                   HireStats;
 	FOrderStats                  OrderStats;
+	FFaithStats                  FaithStats;
 	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
 	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-nofaith` coupe la phase, `-noproof` les signes.

```diff
--- avant
+++ apres
@@ -149,4 +149,9 @@
 	Config.Craft.bEnabled = !FParse::Param(*Params, TEXT("nocraft"));              // -nocraft : la phase 10A coupee (doit refaire la 9)
 	Config.Market.bEnabled = !FParse::Param(*Params, TEXT("nomarket"));            // -nomarket : la phase 10B coupee (doit refaire la 10A)
+	Config.Faith.bEnabled = !FParse::Param(*Params, TEXT("nofaith")) && !FParse::Param(*Params, TEXT("notown")) && !FParse::Param(*Params, TEXT("nolord"));   // -nofaith : la phase 11A coupee (doit refaire la 10E)
+	FString Wanted;
+	if (FParse::Value(*Params, TEXT("country="), Wanted)) { Config.Country = FName(*Wanted); }   // -country=Valbrune : a l'origine, la carte donne toujours le meme pays
+	if (FParse::Value(*Params, TEXT("school="), Wanted)) { Config.Faith.ForcedSchool = FName(*Wanted); }
+	Config.Faith.bProofs = !FParse::Param(*Params, TEXT("noproof"));
 	Config.Lord.bEnabled = !FParse::Param(*Params, TEXT("nolord"));                // -nolord : la phase 10C coupee (doit refaire la 10B)
 	Config.Market.bStalls = !FParse::Param(*Params, TEXT("nostall"));
@@ -308,7 +313,9 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeAdventure(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeHires(World));
+		UE_LOG(LogSimBench, Display, TEXT("Pays : %s"), *World.Country.ToString());
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFaith(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFraud(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeOrders(World));
-		UE_LOG(LogSimBench, Display, TEXT("Verdicts : %lld justes, %lld innocents condamnes ; tavernes %lld, morts de plaies nommees %lld"), (long long)World.PlotStats.RightVerdicts, (long long)World.PlotStats.WrongVerdicts, (long long)World.PlotStats.Tavern, (long long)World.PlotStats.WoundDeaths);
+		UE_LOG(LogSimBench, Display, TEXT("Verdicts : %lld justes, %lld innocents condamnes (dont tromperies %lld) ; tavernes %lld, morts de plaies nommees %lld"), (long long)World.PlotStats.RightVerdicts, (long long)World.PlotStats.WrongVerdicts, (long long)World.PlotStats.WrongCheats, (long long)World.PlotStats.Tavern, (long long)World.PlotStats.WoundDeaths);
 		if (Config.Talk.bRecordTalks) { UE_LOG(LogSimBench, Display, TEXT("%s"), *ListRumours(World, 30)); }
 		int32 Counts[(int32)EChronicleType::Count] = {};                              // depuis le present : naissances, morts, mariages, morts de faim
```
