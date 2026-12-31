# Cours — phase 11D : les légendes et les fêtes

## 1. Le modèle mental, avec un exemple suivi

Un incendie, la nuit. Une femme entre dans la maison en feu et en sort quelqu'un.

1. **Le fait est noté** : « a fait un exploit ». Ceux qui étaient là l'ont vu, les autres l'apprendront.
2. **On en parle.** Le récit passe par les conversations de la phase 8 : il perd en certitude à chaque bouche.
3. **Quelqu'un prêche.** Il croit fort, et il lui manque quelque chose : un proche mort, ou de quoi vivre.
4. **Douze personnes qui se connaissent** le suivent. Une branche est née.
5. **Elle grandit ou s'éteint.** Presque toutes s'éteignent.

L'idée à garder : **personne ne décide qu'une religion naît.** Chaque étape a sa condition, et la plupart des exploits s'arrêtent à l'étape 2.

## 2. L'énergie : une moyenne qui ne tue pas les exceptions

Chacun naît avec une énergie de 0 à 100. Elle ne donne aucun pouvoir.

```cpp
int32 V = ((Mother + Father) / 2 + X.Pull) / 2 + Rng.RangeInt(-X.Spread, X.Spread);
while (V < 100 && Rng.RangeInt(0, 999) < X.GiftPerMille) { V += X.Gift; }
```

La première ligne ramène tout le monde vers 30. Seule, elle efface les exceptions : après quelques générations, plus personne ne dépasse 60. La seconde ligne donne parfois un don, et parfois un deuxième.

**Règle générale :** une moyenne répétée écrase les extrêmes. Si tu veux des êtres rares, il faut une source qui en recrée.

La génération de départ est tirée **comme si le monde était vieux** : on calcule quelques générations d'ancêtres. Sinon, les cent premières années seraient différentes des suivantes.

## 3. Une racine cubique pour les prières

Un « dieu » est une personne très puissante que des gens prient. Ses fidèles le renforcent :

| Fidèles | Ce qu'ils lui donnent |
|---|---|
| 300 | 64 |
| 5 000 | 168 |
| 100 000 | 456 |
| 1 million | 984 |
| 100 millions | 4 576 |

Mille fois plus de fidèles donnent environ dix fois plus de force. Chaque fidèle compte, de moins en moins. Avec une racine carrée, 100 millions de fidèles donneraient plus de 38 000 : un « dieu » dépasserait un grand maître du ki, ce que le jeu interdit.

**Sans nombre à virgule.** La racine se trouve bit par bit, du plus grand au plus petit : on essaie d'ajouter un bit, on le garde si le cube ne dépasse pas. Vingt et un essais suffisent pour tout nombre de 64 bits. Un calcul à virgule pourrait donner un résultat différent sur une autre machine, et le monde divergerait.

## 4. Garder un secret dans un jeu en réseau

Personne ne doit connaître la vraie force d'un « dieu » avant de l'affronter. C'est une règle du jeu, mais surtout un problème de programmation : **un secret fuit par l'endroit auquel on n'a pas pensé.**

Voici sept fuites possibles, et ce qui les ferme.

| Fuite | Comment elle arrive | Ce qui la ferme |
|---|---|---|
| Le réseau | une valeur répliquée est lisible chez le joueur, même si l'écran ne la montre pas | elle n'est dans aucune donnée répliquée |
| Le jeu livré | un fichier empaqueté peut être extrait | il est dans `Content/SimServer/`, un dossier qui n'est pas dans la liste des dossiers empaquetés |
| Le journal | un message d'erreur écrit « force 7 500 refusée » | les messages nomment la fiche, jamais la valeur |
| La fiche de débogage | on affiche toute la structure | la valeur n'est pas dans la structure affichée |
| La sauvegarde | on sauve tout le monde simulé | la vraie force n'y est pas : elle se relit dans son fichier |
| Le modèle de langage | il répète ce qu'on lui envoie | on ne lui envoie que la fiche publique |
| Les récits | « il est plus fort que… » calculé depuis la vraie valeur | un récit ne vient que de ce que tout le monde raconte |

**La huitième, la plus sournoise.** Imagine que les plus forts vident leurs fidèles plus souvent. Rien ne serait écrit nulle part. Pourtant, en observant le monde assez longtemps, on devinerait qui est le plus fort. La chance est donc la même pour tous.

Un essai le prouve d'une façon simple : il crée deux mondes et **échange** les forces de deux « dieux ». Vingt ans plus tard, les deux sauvegardes sont identiques à l'octet près. Si une seule règle lisait la vraie force, elles seraient différentes.

**Une liste, tenue par un essai.** Deux fichiers seulement peuvent inclure `SimLegendTruth.h`. L'essai lit toutes les sources du projet et échoue si un troisième s'y ajoute. Un commentaire « ne pas utiliser » n'arrête personne ; un essai rouge, si.

**La limite, honnêtement.** En solo, ou quand un joueur héberge, le fichier est sur sa machine. Un curieux peut l'ouvrir. Rien ne l'empêche vraiment. Seul un serveur que tu tiens toi-même garde ce secret.

**Ce qui n'a pas été fait :** je n'ai pas fabriqué puis ouvert un paquet complet du jeu. J'ai vérifié les réglages qui décident de son contenu.

## 5. Vider ses fidèles

Une fois tous les deux cents ans environ, un « dieu » prend toute l'énergie de ceux qui le prient, partout, au même instant. Ils travaillent à 30 % pendant trois à dix jours. Leur énergie revient en un mois.

Pour qu'elle revienne, il faut se souvenir de ce qu'elle était. `FSimDrained` garde la valeur d'avant, puis la ligne s'efface. Et si cela arrive deux fois de suite ? Regarde bien : la valeur d'avant n'est écrite **que si la ligne n'existe pas encore**. L'exercice 3 montre ce qui se passerait autrement.

Un moins de 16 ans n'en meurt jamais. Le contrôle du monde le vérifie à chaque fois.

## 6. Une branche ne change qu'une ou deux règles

Une religion née d'un exploit n'est pas une école de plus. Elle garde tout de l'école dont elle vient, sauf un interdit retiré, un interdit ajouté, ou les deux. Dans le code, elle est un **groupe** comme les autres (11C), avec trois petits nombres en plus.

**Choix écarté :** créer une vraie école à chaque naissance. Il aurait fallu ajouter une case à chaque habitant pour quelque chose qui disparaît presque toujours en moins de dix ans.

## 7. Le héros

Vivant, il gagne un peu de force grâce à ceux qui le prient. Elle n'agit que sur l'issue de ses combats, avec un plafond de 300 pour mille. Il ne la comprend pas. Mort, on le prie encore, mais il ne gagne plus rien.

## 8. Les fêtes

Une fête est **un seul calcul de groupe**. Chacun choisit de venir, comme il choisirait la taverne. À la fin de la soirée, une boucle règle tout : la nourriture mangée, la boisson, la joie, les rencontres, une bagarre peut-être.

- **La nourriture est vraie.** Elle sort des réserves de celui qui invite.
- **En disette**, on réduit ou on annule. Celui qui fête quand même est mal vu.
- **Celui qui veut paraître s'endette pour de vrai**, avec le système de dettes de la phase 10.
- **Un concours ne blesse personne** : l'issue vient du même calcul que les combats, mais aucun coup n'est donné.

## 9. Ce qui a été vérifié

| Question | Réponse |
|---|---|
| Sans légendes ni fêtes, rien ne change ? | oui : neuf villages de vingt ans donnent, jour par jour, les mêmes 72 colonnes que la 11C |
| Sans aucune fiche remplie, le jeu tourne ? | oui, en silence : c'est l'état actuel des fiches |
| L'énergie garde-t-elle sa forme ? | oui : moyenne 34,5 au départ et 34,5 après douze générations ; 28,6 puis 28,0 pour mille au-dessus de 60 |
| Un « dieu » dépasse-t-il un grand maître ? | jamais : 8 000 + 5 000 au plus, contre 20 000 |
| Une corruption par prodige ? | 988 pour cent millions de tirages ; la règle dit une sur cent mille |
| Une religion naît et meurt ? | « jour 376407 : 264555 (51 ans) prêche au nom de 264773, qui a survécu, seul, à ce qui tue. Douze le suivent. » Puis : « jour 387997 : la branche s'éteint après 31 ans. Elle a compté 18 fidèles ; les 4 derniers retournent à ManaNature. » |
| Un village vidé en pleine moisson ? | 1er août, 380 personnes sur 657 tombent au même instant. Dix jours plus tard, 87,7 tonnes rentrées au lieu de 89,9. À la fin, 515 kg de perdus sur 92 tonnes, et aucun mort de faim dans l'année |
| Le vrai pouvoir fuit-il ? | non : quatre essais cherchent la valeur dans la sauvegarde, la fiche, les textes et les sources ; en échangeant deux forces, vingt ans donnent la même sauvegarde |
| Combien mangent les fêtes ? | environ 3 200 portions par an pour un millier d'habitants, soit moins de 1 % de ce qu'ils mangent |
| Un siècle, quatre villages ? | aucun mort de faim ; 52 à 85 habitants sur 1000 d'une autre religion ; 0 à 4 branches nées, toutes éteintes ; 10 à 23 personnes assez puissantes pour qu'on le remarque ; montées 0,68, 1,11, 0,78 et 0,96 pour 1000 communs et par an |
| Soixante ans, vingt villages ? | vingt villages : population finale entre 1,23 et 1,79 fois celle du départ (le document accepte 0,6 à 1,8), aucun mort de faim. Un village s'était arrêté sur un vrai défaut de la 11C : il est corrigé et ce village a été refait en entier ; les dix-neuf autres ont tourné avant la correction |
| Suite complète | 251 essais réussis sur 252. Le seul échec venait de l'essai lui-même (il commandait des chaussures à un revendeur) : corrigé, les 22 essais du commerce repassent. Avec la correction de la servitude, les 23 essais de la société et des pays passent aussi |

**Ce qui n'a pas été vérifié**

- **Aucun paquet du jeu n'a été fabriqué puis ouvert.** J'ai contrôlé la liste des dossiers empaquetés : `SimCatalog` y est, `SimServer` n'y est pas.
- **Une fiche remplie par toi.** Les essais utilisent des fiches vides de sens, nommées « Essai 1 », « Essai 2 »…

## 10. Le code, fichier par fichier

Chaque fichier modifié, avec sa raison et sa différence complète.

### `Source/VoxelAIModule/Private/NpcTradeCommands.cpp` (modifié)

`VoxelAI.Legend`, `VoxelAI.Drain`, `VoxelAI.Master.Fall` et `VoxelAI.Feasts`.

```diff
--- avant
+++ apres
@@ -77,4 +77,37 @@
 	void NpcTradeRanks(const TArray<FString>&, UWorld* World) { NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s"), *DescribeRanks(*V), *DescribeBondage(*V)); }); }
 
+	void NpcTradeLegend(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcTradeRun(World, [Args](FSimWorld* V)
+		{
+			if (Args.Num() == 0) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeLegends(*V)); return; }
+			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeLegend(*V, FName(*Args[0])));
+			// La vraie force : a l'ecran de l'administrateur, JAMAIS dans le journal, qui est un fichier.
+			LoadLegendTruth(*V);
+			if (GEngine) { GEngine->AddOnScreenDebugMessage(INDEX_NONE, 15.0f, FColor::Orange, FString::Printf(TEXT("%s : %s"), *Args[0], *AdminLegendForce(*V, FName(*Args[0])))); }
+		});
+	}
+
+	void NpcTradeDrain(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcTradeRun(World, [Args](FSimWorld* V)
+		{
+			const int32 L = Args.Num() > 0 ? FindLegend(*V, FName(*Args[0])) : INDEX_NONE;
+			const int32 N = L != INDEX_NONE ? DrainFaithful(*V, L) : 0;
+			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), N > 0 ? *V->LegendStats.Drain : TEXT("Personne ne le prie ici. Usage : VoxelAI.Drain <cle de Legends.json>"));
+		});
+	}
+
+	void NpcTradeMasterFall(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcTradeRun(World, [Args](FSimWorld* V)
+		{
+			const bool bDone = Args.Num() > 0 && MasterFall(*V, FName(*Args[0]));
+			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), bDone ? *V->LegendStats.Fall : TEXT("Refuse : cle inconnue, place vide, ou deja tombe. Usage : VoxelAI.Master.Fall <cle de Masters.json>"));
+		});
+	}
+
+	void NpcTradeFeasts(const TArray<FString>&, UWorld* World) { NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeFeasts(*V)); }); }
+
 	void NpcTradeLaw(const TArray<FString>& Args, UWorld* World)
 	{
@@ -140,4 +173,12 @@
 	FAutoConsoleCommandWithWorldAndArgs GNpcRanksCommand(TEXT("VoxelAI.Ranks"), TEXT("Phase 11C : les rangs, qui monte, qui tombe, et la servitude (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeRanks));
+	FAutoConsoleCommandWithWorldAndArgs GNpcLegendCommand(TEXT("VoxelAI.Legend"), TEXT("Phase 11D : ce que l'on raconte d'un « dieu » ou d'un grand maitre ; sa force, a l'ecran du serveur seulement. Usage : VoxelAI.Legend [cle]."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeLegend));
+	FAutoConsoleCommandWithWorldAndArgs GNpcDrainCommand(TEXT("VoxelAI.Drain"), TEXT("Phase 11D : il prend toute l'energie de ses fideles (serveur). Usage : VoxelAI.Drain <cle>."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeDrain));
+	FAutoConsoleCommandWithWorldAndArgs GNpcMasterFallCommand(TEXT("VoxelAI.Master.Fall"), TEXT("Phase 11D : un grand maitre du ki tombe. Decision du serveur. Usage : VoxelAI.Master.Fall <cle>."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeMasterFall));
+	FAutoConsoleCommandWithWorldAndArgs GNpcFeastsCommand(TEXT("VoxelAI.Feasts"), TEXT("Phase 11D : les fetes, les concours, les dettes pour paraitre (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeFeasts));
 	FAutoConsoleCommandWithWorldAndArgs GNpcTripsCommand(TEXT("VoxelAI.Trips"), TEXT("Phase 10D : les voyages, les aventuriers, et ou chacun se trouve (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeTrips));
```

### `Source/VoxelAIModule/Private/Talk/TalkText.cpp` (modifié)

Ces faits racontés, en français et en anglais.

```diff
--- avant
+++ apres
@@ -313,4 +313,40 @@
 				{ TEXT("Nous avons fondé un groupe. Nous nous aidons entre nous."), TEXT("We founded a group. We help one another.") },
 				{ TEXT("On raconte que tu as fondé un groupe."), TEXT("They say you founded a group.") } });
+			Add(EFactType::Exploit, {
+				{ TEXT("Ce que {S} a fait, peu de gens l'auraient fait. J'y étais."), TEXT("What {S} did, few would have done. I was there.") },
+				{ TEXT("Ce que {S} a fait, peu de gens l'auraient fait. On me l'a raconté."), TEXT("What {S} did, few would have done. I was told about it.") },
+				{ TEXT("{S} aurait fait une chose que personne ne fait, à ce qu'il paraît."), TEXT("They say {S} did something nobody does.") },
+				{ TEXT("On me regarde autrement, depuis ce jour-là. Je n'ai fait que ce qu'il fallait."), TEXT("People look at me differently since that day. I only did what had to be done.") },
+				{ TEXT("On raconte partout ce que tu as fait."), TEXT("Everyone tells what you did.") } });
+			Add(EFactType::GodsAreMen, {
+				{ TEXT("{S} dit que les dieux sont des gens comme nous. Quel orgueil !"), TEXT("{S} says the gods are people like us. What pride!") },
+				{ TEXT("{S} dit que les dieux sont des gens comme nous, on me l'a rapporté."), TEXT("{S} says the gods are people like us, or so I was told.") },
+				{ TEXT("{S} dirait que les dieux sont des gens comme nous, à ce qu'il paraît."), TEXT("They say {S} claims the gods are people like us.") },
+				{ TEXT("Ceux que l'on appelle dieux sont des gens. Puissants, mais des gens."), TEXT("Those we call gods are people. Powerful, but people.") },
+				{ TEXT("Tu dis que les dieux sont des gens. Qui te croira ?"), TEXT("You say the gods are people. Who will believe you?") } });
+			Add(EFactType::WonContest, {
+				{ TEXT("{S} a gagné le concours de la fête, je l'ai vu de mes yeux."), TEXT("{S} won the contest at the feast, I saw it myself.") },
+				{ TEXT("{S} a gagné le concours de la fête, on me l'a dit."), TEXT("{S} won the contest at the feast, or so I was told.") },
+				{ TEXT("{S} aurait gagné le concours de la fête, à ce qu'il paraît."), TEXT("They say {S} won the contest at the feast.") },
+				{ TEXT("J'ai gagné le concours de la fête !"), TEXT("I won the contest at the feast!") },
+				{ TEXT("Tu as gagné le concours de la fête, on ne parle que de ça."), TEXT("You won the contest at the feast, everyone talks about it.") } });
+			Add(EFactType::FeastedInDearth, {
+				{ TEXT("{S} a festoyé pendant que nous comptions nos sacs. Je l'ai vu."), TEXT("{S} feasted while we counted our sacks. I saw it.") },
+				{ TEXT("{S} a festoyé en pleine disette, on me l'a dit."), TEXT("{S} feasted in the middle of the dearth, or so I was told.") },
+				{ TEXT("{S} aurait festoyé en pleine disette, à ce qu'il paraît."), TEXT("They say {S} feasted in the middle of the dearth.") },
+				{ TEXT("Oui, j'ai donné une fête, même cette année-là. On ne vit pas que de prudence."), TEXT("Yes, I held a feast, even that year. One does not live on caution alone.") },
+				{ TEXT("On raconte que tu as festoyé en pleine disette."), TEXT("They say you feasted in the middle of the dearth.") } });
+			Add(EFactType::Emptied, {
+				{ TEXT("{S} s'est effondré d'un coup, sans fièvre ni blessure. Je l'ai vu."), TEXT("{S} collapsed all at once, with no fever and no wound. I saw it.") },
+				{ TEXT("{S} s'est effondré d'un coup, sans fièvre ni blessure, on me l'a dit."), TEXT("{S} collapsed all at once, with no fever and no wound, or so I was told.") },
+				{ TEXT("{S} se serait effondré d'un coup, sans raison, à ce qu'il paraît."), TEXT("They say {S} collapsed all at once, for no reason.") },
+				{ TEXT("Mes forces m'ont quitté d'un coup. Je ne comprends pas."), TEXT("My strength left me all at once. I do not understand.") },
+				{ TEXT("On raconte que tu t'es effondré d'un coup, sans raison."), TEXT("They say you collapsed all at once, for no reason.") } });
+			Add(EFactType::SaysMasterFell, {
+				{ TEXT("{S} raconte qu'un grand maître du ki est tombé. Je l'ai entendu."), TEXT("{S} says a great ki master has fallen. I heard it.") },
+				{ TEXT("{S} raconte qu'un grand maître du ki est tombé, à ce qu'on m'a dit."), TEXT("{S} says a great ki master has fallen, or so I was told.") },
+				{ TEXT("Il paraît que {S} parle d'un grand maître du ki qui serait tombé."), TEXT("They say {S} speaks of a great ki master who has fallen.") },
+				{ TEXT("Un grand maître du ki est tombé. Je n'en dors plus."), TEXT("A great ki master has fallen. I cannot sleep.") },
+				{ TEXT("C'est toi qui racontes qu'un grand maître du ki est tombé ?"), TEXT("Are you the one saying a great ki master has fallen?") } });
 			// Seuls les membres le savent, et son importance est nulle : personne n'en parle de lui-meme. Ces phrases ne nomment rien.
 			Add(EFactType::JoinedSecret, {
```

### `Source/VoxelAISimulationModule/Private/Sim/SimAdventure.cpp` (modifié)

Vaincre une bande est un exploit.

```diff
--- avant
+++ apres
@@ -300,4 +300,5 @@
 		for (const FNpcId Man : After) { AdvPay(World, World.Eco.Hall, Man, Won / After.Num()); }
 		AdvNote(World, C.Group, EContract::Hunt, Caught > 0);
+		if (Caught > 0 && After.Num() > 0) { NoteExploit(World, After[0], EExploit::BeatBand); }   // phase 11D
 		AdvStory(World, FString::Printf(TEXT("Jour %d : le groupe de %u chasse la bande du camp %u pour %d deniers et ramene %d hors-la-loi."), AdvToday(World), C.Group, C.Camp.Value, C.Price, Caught));
 		return true;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp` (modifié)

On se rapproche aussi à une fête.

```diff
--- avant
+++ apres
@@ -39,5 +39,5 @@
 	bool BondShareable(ENpcActivity Type)
 	{
-		return Type == ENpcActivity::Relax || Type == ENpcActivity::Visit || Type == ENpcActivity::Work || Type == ENpcActivity::Ceremony || Type == ENpcActivity::Assembly;
+		return Type == ENpcActivity::Relax || Type == ENpcActivity::Visit || Type == ENpcActivity::Work || Type == ENpcActivity::Ceremony || Type == ENpcActivity::Assembly || Type == ENpcActivity::Feast;
 	}
 
@@ -54,5 +54,5 @@
 		if (TypeA == ENpcActivity::Visit || TypeB == ENpcActivity::Visit) { return B.GainVisit; }
 		if (TypeA == ENpcActivity::Relax || TypeB == ENpcActivity::Relax) { return B.GainRelax; }
-		if (TypeA == ENpcActivity::Ceremony || TypeB == ENpcActivity::Ceremony || TypeA == ENpcActivity::Assembly || TypeB == ENpcActivity::Assembly) { return B.GainRelax; }
+		if (TypeA == ENpcActivity::Ceremony || TypeB == ENpcActivity::Ceremony || TypeA == ENpcActivity::Assembly || TypeB == ENpcActivity::Assembly || TypeA == ENpcActivity::Feast || TypeB == ENpcActivity::Feast) { return B.GainRelax; }
 		return BondIsField(World, Location) ? B.GainField : B.GainWork;
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBondage.cpp` (modifié)

Libérer à l'heure même quand la loi interdit la servitude. Avant, on attendait la nuit suivante.

```diff
--- avant
+++ apres
@@ -256,10 +256,13 @@
 }
 
+void BondageLawChanged(FSimWorld& World)
+{
+	if (World.Bonds.Num() == 0 || BondageAllowed(World)) { return; }
+	while (World.Bonds.Num() > 0) { FreePerson(World, World.Bonds.Last().Person, EBondEnd::LawChanged); }
+}
+
 void BondageVillageDay(FSimWorld& World, const FSimDate& Date)
 {
-	if (World.Bonds.Num() > 0 && !BondageAllowed(World))             // la loi a change : tous libres, le jour meme
-	{
-		while (World.Bonds.Num() > 0) { FreePerson(World, World.Bonds.Last().Person, EBondEnd::LawChanged); }
-	}
+	BondageLawChanged(World);
 	if (!BondageAllowed(World)) { return; }
 	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Bondage);
@@ -397,5 +400,11 @@
 		if (i > 0 && World.Bonds[i - 1].Person.Value >= B.Person.Value) { OutError = TEXT("Servitude : liens non tries"); return false; }
 		if (!R || R->GetAgeYears(World.Now) < 16) { OutError = FString::Printf(TEXT("Servitude : %u a moins de 16 ans"), B.Person.Value); return false; }
-		if (!IsBarbarous(CountryOf(World))) { OutError = TEXT("Servitude : un lien dans un pays qui l'interdit"); return false; }
+		if (!IsBarbarous(CountryOf(World)))
+		{
+			const FCountryDef& C = CountryOf(World);
+			OutError = FString::Printf(TEXT("Servitude : un lien dans un pays qui l'interdit (%s : savoir %d, tolerance %d ; %d liens, celui de %u depuis le jour %d, nous sommes le %d ; phase %d)"),
+				*C.Id.ToString(), C.Learning, C.Tolerance, World.Bonds.Num(), B.Person.Value, B.SinceDay, BdgToday(World), SocietyOn(World) ? 1 : 0);
+			return false;
+		}
 	}
 	return true;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

Les besoins pendant une fête ; le contrôle du monde visite les légendes.

```diff
--- avant
+++ apres
@@ -37,4 +37,5 @@
 		case ENpcActivity::Ceremony: return Rules.RatesRelax;  // phase 11A
 		case ENpcActivity::Assembly: return Rules.RatesRelax;  // phase 11C
+		case ENpcActivity::Feast: return Rules.RatesRelax;     // phase 11D
 		case ENpcActivity::School: return Rules.RatesRelax;    // phase 10C : assis, au chaud
 		case ENpcActivity::Trade: return Rules.RatesRelax;     // phase 10B : debout, mais l'on parle
@@ -980,5 +981,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateFaith(World, OutError) || !ValidateRealm(World, OutError) || !ValidateSociety(World, OutError)) { return false; }
+	if (!ValidateFaith(World, OutError) || !ValidateRealm(World, OutError) || !ValidateSociety(World, OutError) || !ValidateLegends(World, OutError) || !ValidateFeasts(World, OutError)) { return false; }
 	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidateTowns(World, OutError) || !ValidateJourneys(World, OutError) || !ValidateAdventure(World, OutError) || !ValidatePlayers(World, OutError) || !ValidatePlayerTrade(World, OutError)) { return false; }
 
@@ -1163,4 +1164,5 @@
 	case ENpcActivity::Ceremony: return TEXT("Ceremonie");
 	case ENpcActivity::Assembly: return TEXT("Assemblee");
+	case ENpcActivity::Feast:    return TEXT("Fete");
 	default:                  return TEXT("?");
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp` (modifié)

Leur durée et leur nom ; un enterrement réunit les proches.

```diff
--- avant
+++ apres
@@ -268,4 +268,7 @@
 		case EFeelingCause::Sin:              return 15;
 		case EFeelingCause::Prayed:           return 4;
+		case EFeelingCause::Feast:            return 6;
+		case EFeelingCause::Emptied:          return 40;
+		case EFeelingCause::MasterFell:       return 60;
 		case EFeelingCause::Contagion:
 			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
@@ -1022,4 +1025,5 @@
 
 	FaithOnBurial(World, DeadId);
+	AskFeast(World, EFeast::Funeral, DeadId);                  // phase 11D
 	for (const FMourner& M : Mourners)
 	{
@@ -1875,5 +1879,5 @@
 		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
 		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation"), TEXT("le jeu"), TEXT("un metier refuse"),
-		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un"), TEXT("il manque de tout"), TEXT("un interdit brise"), TEXT("une ceremonie") };
+		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un"), TEXT("il manque de tout"), TEXT("un interdit brise"), TEXT("une ceremonie"), TEXT("une fete"), TEXT("vide de son energie"), TEXT("un grand maitre est tombe") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
 	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFaith.cpp` (modifié)

L'énergie d'un enfant vient maintenant de ses parents.

```diff
--- avant
+++ apres
@@ -134,4 +134,11 @@
 			F.Faith = (uint8)FMath::Clamp(BirthValue(World, R, ESimValue::Faith), 0, 100);
 			F.Potential = FthPotential(World, R.Identity.Seed);
+			if (World.Legends.bSeeded)                             // phase 11D : l'energie vient des parents
+			{
+				const FSimFaith* M = FthOf(World, R.Identity.Mother);
+				const FSimFaith* D = FthOf(World, R.Identity.Father);
+				const uint64 Seed = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Legend), R.Identity.Seed);
+				F.Potential = (uint8)(M && D ? BornPotential(World.LegendRules, M->Potential, D->Potential, Seed) : SettledPotential(World.LegendRules, Seed));
+			}
 			const FSimFaith* Best = nullptr;
 			for (const FNpcId P : { R.Identity.Mother, R.Identity.Father })
@@ -169,5 +176,7 @@
 			F.Flags &= (uint8)~FaithFlag::Changed;
 			const int32 Gap = Sum[h] / Num[h] - F.Faith;
-			if (FMath::Abs(Gap) > World.FaithRules.HomeGap) { F.Faith = (uint8)(F.Faith + (Gap > 0 ? 1 : -1)); }
+			if (FMath::Abs(Gap) > World.FaithRules.HomeGap && !(World.Legends.bSeeded && F.Has(FaithFlag::Bearer))) {   // phase 11D : un porteur sait, les siens ne le font plus douter
+				F.Faith = (uint8)(F.Faith + (Gap > 0 ? 1 : -1));
+			}
 			if (Age == 14)
 			{
@@ -193,5 +202,13 @@
 			const FNpcRecord& R = World.Population[i];
 			const FNpcId Id = R.Identity.Id;
-			const bool bIs = IsSimulatedNpc(R) && F.Potential >= X.BearerPotential && F.Faith >= X.BearerFaith && SchoolDef(World, F.School) && R.GetAgeYears(World.Now) >= 16;
+			const bool bGifted = IsSimulatedNpc(R) && F.Potential >= X.BearerPotential && SchoolDef(World, F.School) && R.GetAgeYears(World.Now) >= 16;
+			// Phase 11D : il a vu une preuve, chez un autre ou en lui-meme.
+			if (bGifted && F.Faith >= X.OwnSignFaith && !F.Has(FaithFlag::Pretends) && X.bProofs && World.Legends.bSeeded && !F.Has(FaithFlag::SawProof) && FthDraw(World, 10, Id.Value, (uint64)FthToday(World)) < X.OwnSignPerMille)
+			{
+				F.Flags |= FaithFlag::SawProof;
+				F.Faith = (uint8)FMath::Max<int32>(F.Faith, X.BearerFaith);
+			}
+			const bool bCould = bGifted && F.Faith >= X.BearerFaith;
+			const bool bIs = bCould && (!World.Legends.bSeeded || F.Has(FaithFlag::SawProof));
 			F.Flags = (uint8)(bIs ? F.Flags | FaithFlag::Bearer : F.Flags & ~FaithFlag::Bearer);
 			if (!bIs || !X.bProofs || FthDraw(World, 3, Id.Value, (uint64)FthToday(World)) >= X.SignPerMille) { continue; }
@@ -376,5 +393,5 @@
 	const FSimFaith* F = FaithOf(World, R);
 	const FSchoolDef* S = F ? SchoolDef(World, F->School) : nullptr;
-	const int32 Weight = S ? S->TabooWeight[(int32)Act] : 0;
+	const int32 Weight = S ? BranchTabooWeight(World, R.Identity.Id, Act, S->TabooWeight[(int32)Act]) : 0;   // phase 11D : une branche change une ou deux regles
 	if (Weight == 0) { return 0; }
 	// Plein poids au milieu des siens ; la moitie au moins, car lui, il sait.
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFamily.cpp` (modifié)

Quelqu'un que l'on a vidé travaille à 30 %.

```diff
--- avant
+++ apres
@@ -518,4 +518,5 @@
 	Work = Work * InjuryWorkPerMille(World, R.Identity.Id) / 1000;   // phase 9
 	if (World.Bonds.Num() > 0) { Work = Work * ThrallWorkPerMille(World, R) / 1000; }   // phase 11C : il ralentit, s'il le veut
+	if (World.Legends.Drained.Num() > 0) { Work = Work * LegendWorkPerMille(World, R.Identity.Id) / 1000; }   // phase 11D : vide de son energie
 	if (!FamilyOn(World)) { return Work; }
 	const int32 Age = R.GetAgeYears(World.Now);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

L'appel de chaque nuit.

```diff
--- avant
+++ apres
@@ -832,4 +832,6 @@
 	SocietyVillageDay(World, Date);                            // phase 11C : les groupes, l'assemblee, la servitude
 	FaithVillageDay(World, Date);                              // phase 11A : la foi, le clerge, la ceremonie du jour de repos
+	LegendVillageDay(World, Date);                             // phase 11D : apres la foi : elle lit l'energie et la foi de chacun
+	FeastVillageDay(World, Date);                              // phase 11D : ce que l'on fete ce soir
 	OutlawVillageDay(World);                                   // phase 9C : haro, camps
 	ConflictVillageDay(World);                                 // phase 9 : le premier du mois, envies et griefs
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFeast.cpp` (nouveau fichier)

Choisir la fête du soir, y venir, tout régler en une boucle.

```diff
--- avant
+++ apres
@@ -0,0 +1,448 @@
+#include "Sim/SimFeast.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimFight.h"
+#include "Sim/SimPlot.h"
+#include "Sim/SimUtility.h"
+#include "Random/SimSeed.h"
+
+// Phase 11D : les fetes. Noms prefixes "Fst".
+namespace
+{
+	constexpr int32 FstOne = 1000;
+	int32 FstToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 FstDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Legend), 1000 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+	const FNpcRecord* FstLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr; return R && IsSimulatedNpc(*R) ? R : nullptr; }
+	bool FstFamily(EFeast Kind) { return Kind >= EFeast::Wedding; }
+
+	/** Une portion de plus par personne, prise dans ce que ce lieu peut donner sans toucher aux semences. Rend les portions mangees. */
+	int32 FstEat(FSimWorld& World, FSimLocation& Loc, int32 Portions)
+	{
+		int32 Left = Portions - SimStock::Consume(World, Loc, World.Eco.Bread, Portions);
+		const FHomeFood Food = CountHomeFood(World, Loc);
+		for (int32 c = 0; c < (int32)ECrop::Count && Left > 0; ++c)
+		{
+			const int32 PerKg = FMath::Max(1, World.Economy.PortionsPerKg);
+			const int32 Kg = FMath::Min(Food.FreeKg[c], (Left + PerKg - 1) / PerKg);
+			if (Kg > 0) { Left -= SimStock::Consume(World, Loc, World.Eco.Crop[c], Kg) * PerKg; }
+		}
+		return Portions - FMath::Max(0, Left);
+	}
+
+	/** La biere d'une fete, payee : la taverne d'abord, puis ceux qui la brassent. Pay prend l'argent et le donne au vendeur. */
+	int32 FstBuyDrinks(FSimWorld& World, FLocationId Payer, int32 Wanted, int64 Purse, TFunctionRef<void(FSimLocation&, int64)> Pay)
+	{
+		if (Wanted <= 0 || Purse <= 0 || !World.Eco.IsReady() || !World.DrinkGood.IsValid()) { return 0; }
+		int32 Got = 0;
+		auto From = [&](FSimLocation& Seller, int32 Part)
+		{
+			const int32 Has = SimStock::Count(Seller, World.DrinkGood);
+			if (Has <= 0 || Seller.Id == Payer || Got >= Wanted) { return; }
+			const int64 Price = FMath::Max<int64>(1, HallPrice(World, World.DrinkGood, Has));
+			const int32 N = (int32)FMath::Min3<int64>(Wanted - Got, Has * Part / 10, Purse / Price);
+			if (N <= 0) { return; }
+			Purse -= Price * N;
+			Pay(Seller, Price * N);
+			Got += SimStock::Consume(World, Seller, World.DrinkGood, N);
+		};
+		if (FSimLocation* Tavern = SimStock::Find(World, World.RelaxLocation)) { From(*Tavern, 6); }
+		for (FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::Workplace && L.Id != World.RelaxLocation) { From(L, 8); } }
+		return Got;
+	}
+	int32 FstDrink(FSimWorld& World, FSimLocation* Payer, int32 Wanted, int64 Purse)
+	{
+		return Payer ? FstBuyDrinks(World, Payer->Id, Wanted, Purse, [Payer](FSimLocation& Seller, int64 Money) { PayMoney(*Payer, Seller, Money); }) : 0;
+	}
+
+	void FstInvite(const FSimWorld& World, FNpcId For, TArray<FNpcId>& Out)
+	{
+		const FNpcRecord* Center = World.FindNpc(For);             // un mort aussi : sa maison le veille
+		if (!Center) { return; }
+		TArray<FNpcId> First, Rest;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R)) { continue; }
+			const FNpcId Id = R.Identity.Id;
+			const bool bKin = R.State.Home == Center->State.Home || Id == Center->State.Spouse || Id == Center->Identity.Mother || Id == Center->Identity.Father
+				|| (R.Identity.Mother.IsValid() && (R.Identity.Mother == Center->Identity.Mother || R.Identity.Mother == For)) || R.Identity.Father == For;
+			if (bKin) { First.Add(Id); }
+		}
+		for (const FNpcId Id : { For, Center->State.Spouse }) { if (FstLive(World, Id)) { TArray<FNpcId> F; FriendsOf(World, Id, F); for (const FNpcId N : F) { Rest.AddUnique(N); } } }
+		for (const FNpcId Id : First) { if (Out.Num() < World.FeastRules.GuestsMax) { Out.AddUnique(Id); } }
+		for (const FNpcId Id : Rest) { if (Out.Num() < World.FeastRules.GuestsMax && FstLive(World, Id)) { Out.AddUnique(Id); } }
+		Out.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
+	}
+
+	bool FstDearth(const FSimWorld& World) { return GrainPlenty(World) < World.FeastRules.DearthBelow; }
+
+	/** Il emprunte pour paraitre : au plus aise de ses amis. De vrais deniers, une vraie dette. */
+	void FstBorrow(FSimWorld& World, FNpcId Head, FSimLocation& Home, int64 Need)
+	{
+		if (Need <= 0 || Need > 1000000 || !DebtsOn(World)) { return; }
+		TArray<FNpcId> Friends;
+		FriendsOf(World, Head, Friends);
+		for (const FNpcId F : Friends)
+		{
+			const FNpcRecord* R = FstLive(World, F);
+			FSimLocation* Theirs = R && R->State.Home != Home.Id && R->GetAgeYears(World.Now) >= 18 ? SimStock::Find(World, R->State.Home) : nullptr;
+			if (!Theirs || Theirs->Money < Need * 5) { continue; }
+			if (!AddDebt(World, Head, F, (int32)Need, (int32)Need, EDebtUnit::Deniers, NextDueDay(World))) { return; }
+			PayMoney(*SimStock::Find(World, R->State.Home), Home, Need);
+			++World.FeastStats.Debts;
+			World.FeastStats.Owed += Need;
+			return;
+		}
+	}
+
+	struct FFstDuel : public IFightListener
+	{
+		FNpcId A;
+		int32 HitsA = 0, HitsB = 0;
+		EFightEnd End = EFightEnd::None;
+		virtual void OnExchange(uint32, int32, FNpcId Author, EFightPart, EWoundSeverity S) override { if (S != EWoundSeverity::None) { (Author == A ? HitsA : HitsB) += (int32)S; } }
+		virtual void EndFight(uint32, EFightEnd InEnd) override { End = InEnd; }
+	};
+
+	/** Un combat regle : le calcul du combat decide, et personne n'est blesse. */
+	bool FstBeats(const FSimWorld& World, FNpcId A, FNpcId B, int32 Round, bool bJoust)
+	{
+		const FNpcRecord* RA = World.FindNpc(A);
+		const FNpcRecord* RB = World.FindNpc(B);
+		auto Power = [](const FNpcRecord& R) { return (int32)R.State.Attributes[(int32)EPhysicalAttribute::Strength] + R.State.Attributes[(int32)EPhysicalAttribute::Agility]; };
+		FSimFight F;
+		F.Id = (uint32)SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)FstToday(World)), SimSeed::Combine(SimSeed::Combine(A.Value, B.Value), (uint64)Round));
+		F.A = A;
+		F.B = B;
+		F.EdgeA = (int16)FMath::Clamp((Power(*RA) - Power(*RB)) * 300 / FMath::Max(1, Power(*RA) + Power(*RB)) + HeroFightEdge(World, A) - HeroFightEdge(World, B), -400, 400);
+		F.CourageA = (int8)FMath::Clamp(PersonalityAt(World, *RA, EPersonalityAxis::Courage), -100, 100);
+		F.CourageB = (int8)FMath::Clamp(PersonalityAt(World, *RB, EPersonalityAxis::Courage), -100, 100);
+		F.Intent = (uint8)EFightIntent::Duel;
+		F.WeaponA = F.WeaponB = (uint8)(bJoust ? EFightWeapon::Stick : EFightWeapon::Fists);
+		FFstDuel Heard;
+		Heard.A = A;
+		FCalculatedFight Resolver;
+		IFightResolver& Door = Resolver;
+		Door.StartFight(World.Conflict.Fight, F, Heard);
+		for (int32 k = 0; k < 6 && Door.Step(World.Conflict.Fight, F, Heard); ++k) {}
+		if (Heard.End == EFightEnd::AFled || Heard.End == EFightEnd::AYielded || Heard.End == EFightEnd::ADown) { return false; }
+		if (Heard.End == EFightEnd::BFled || Heard.End == EFightEnd::BYielded || Heard.End == EFightEnd::BDown) { return true; }
+		return Heard.HitsA != Heard.HitsB ? Heard.HitsA > Heard.HitsB : A.Value < B.Value;
+	}
+
+	void FstContest(FSimWorld& World, EFeast Kind, const TArray<int32>& Here)
+	{
+		const FFeastRules& X = World.FeastRules;
+		TArray<TPair<int32, FNpcId>> Bold;
+		const EContest C = (EContest)(1 + World.Feasts.LastContest % ((int32)EContest::Count - 1));   // un autre que la derniere fois
+		for (const int32 i : Here)
+		{
+			const FNpcRecord& R = World.Population[i];
+			const int32 Age = R.GetAgeYears(World.Now);
+			if (Age < 16 || Age > (C == EContest::Riddles ? 80 : 50) || IsBedridden(World, R.Identity.Id)) { continue; }
+			const int32 Will = PersonalityAt(World, R, C == EContest::Riddles ? EPersonalityAxis::Curiosity : EPersonalityAxis::Courage) + PersonalityAt(World, R, EPersonalityAxis::Ambition) + FstDraw(World, 1, R.Identity.Id.Value, (uint64)FstToday(World), 80);
+			if (Will >= 50) { Bold.Add({ Will, R.Identity.Id }); }
+		}
+		if (Bold.Num() < X.ContestMin) { return; }
+		Bold.Sort([](const TPair<int32, FNpcId>& A, const TPair<int32, FNpcId>& B) { return A.Key != B.Key ? A.Key > B.Key : A.Value.Value < B.Value.Value; });
+		TArray<FNpcId> Who;
+		for (int32 k = 0; k < FMath::Min(Bold.Num(), X.ContestMax); ++k) { Who.Add(Bold[k].Value); }
+		const FNpcId Won = HoldContest(World, C, Who);
+		World.Feasts.LastContest = (uint8)C;
+		++World.FeastStats.Contests[(int32)C];
+		if (!Won.IsValid()) { return; }
+		AddFeeling(World, Won, EEmotion::Pride, 260, EFeelingCause::Feast, 0);
+		int32 Told = 0;
+		TArray<FNpcId> Saw;
+		for (const int32 i : Here) { Saw.Add(World.Population[i].Identity.Id); }
+		for (const FNpcId Id : Saw)
+		{
+			if (Id == Won || !FstLive(World, Id)) { continue; }
+			MergeOpinion(World, Id, Won, EOpinionReason::Feast, 4, 12, 5 * SimTime::Year);
+			if (Told < 12 && World.FindNpc(Id)->GetAgeYears(World.Now) >= 10) { ++Told; WitnessFact(World, Id, EFactType::WonContest, Won, (uint32)C); }
+		}
+		World.FeastStats.Contest = FString::Printf(TEXT("jour %d : %s, %d concurrents. %u (%d ans) l'emporte."), FstToday(World), ContestName(C), Who.Num(), Won.Value, World.FindNpc(Won)->GetAgeYears(World.Now));
+	}
+}
+
+const TCHAR* FeastName(EFeast Kind)
+{
+	static const TCHAR* Names[] = { TEXT("aucune"), TEXT("la grande fete de l'ecole"), TEXT("un nouveau souverain"), TEXT("la fin de la moisson"), TEXT("les semailles"), TEXT("la plus longue nuit"), TEXT("un mariage"), TEXT("un retour"), TEXT("une naissance"), TEXT("un enterrement") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeast::Count, "un nom par fete");
+	return Names[(int32)Kind < (int32)EFeast::Count ? (int32)Kind : 0];
+}
+const TCHAR* ContestName(EContest Kind)
+{
+	static const TCHAR* Names[] = { TEXT("aucun"), TEXT("un tournoi a mains nues"), TEXT("une joute au baton"), TEXT("des enigmes"), TEXT("une course") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EContest::Count, "un nom par concours");
+	return Names[(int32)Kind < (int32)EContest::Count ? (int32)Kind : 0];
+}
+
+FNpcId HoldContest(const FSimWorld& World, EContest Kind, TConstArrayView<FNpcId> Who)
+{
+	TArray<FNpcId> In(Who.GetData(), Who.Num());
+	In.RemoveAll([&World](const FNpcId& Id) { return !FstLive(World, Id); });
+	if (In.Num() == 0 || Kind == EContest::None) { return FNpcId(); }
+	if (Kind == EContest::Tournament || Kind == EContest::Joust)
+	{
+		for (int32 Round = 0; In.Num() > 1; ++Round)
+		{
+			TArray<FNpcId> Next;
+			for (int32 k = 0; k + 1 < In.Num(); k += 2) { Next.Add(FstBeats(World, In[k], In[k + 1], Round, Kind == EContest::Joust) ? In[k] : In[k + 1]); }
+			if (In.Num() % 2 == 1) { Next.Add(In.Last()); }
+			In = MoveTemp(Next);
+		}
+		return In[0];
+	}
+	FNpcId Best;
+	int32 Most = MIN_int32;
+	for (const FNpcId Id : In)
+	{
+		const FNpcRecord& R = *World.FindNpc(Id);
+		const int32 Skill = Kind == EContest::Riddles ? LettersOf(World, Id) + PersonalityAt(World, R, EPersonalityAxis::Curiosity)
+			: 2 * (int32)R.State.Attributes[(int32)EPhysicalAttribute::Agility] - R.GetAgeYears(World.Now);
+		const int32 Note = Skill + FstDraw(World, 2, Id.Value, (uint64)FstToday(World), 60);
+		if (Note > Most || (Note == Most && Id.Value < Best.Value)) { Most = Note; Best = Id; }
+	}
+	return Best;
+}
+
+bool FeastsOn(const FSimWorld& World) { return World.FeastRules.bEnabled && World.Legends.bSeeded && LegendOn(World) && World.Eco.IsReady(); }
+
+void AskFeast(FSimWorld& World, EFeast Kind, FNpcId For)
+{
+	if (!FeastsOn(World) || !FstFamily(Kind) || !World.FindNpc(For) || World.Feasts.Asked.Num() >= 32) { return; }
+	const int32 Today = FstToday(World);
+	if (Kind == EFeast::Return && FstDraw(World, 3, For.Value, (uint64)Today) >= 150) { return; }   // un marchand rentre souvent : on ne fete pas chaque fois
+	if (World.Feasts.Asked.ContainsByPredicate([For](const FSimFeastAsk& A) { return A.For == For; })) { return; }
+	FSimFeastAsk A;
+	A.For = For;
+	A.Day = Today;
+	A.Kind = (uint8)Kind;
+	World.Feasts.Asked.Add(A);
+}
+
+void AddFeastOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
+{
+	const FSimFeast& T = World.Feasts.Tonight;
+	const FFeastRules& X = World.FeastRules;
+	const int32 Minute = (int32)((World.Now % SimTime::Day) / 60);
+	if (T.Day != FstToday(World) || Minute < X.FromMinute || Minute > X.LastMinute || R.GetAgeYears(World.Now) < 5) { return; }
+	const EFeast Kind = (EFeast)T.Kind;
+	if (FstFamily(Kind) && Algo::BinarySearchBy(T.Guests, R.Identity.Id.Value, [](const FNpcId& G) { return G.Value; }) == INDEX_NONE) { return; }
+	int32 Will = 620 + 2 * PersonalityAt(World, R, EPersonalityAxis::Sociability);
+	if (Kind == EFeast::School)
+	{
+		const FSimFaith* F = FaithOf(World, R);
+		if (F) { Will += PowerOfSchool(World, F->School) == PowerOfSchool(World, World.Cult.Dominant) ? 2 * F->Faith : -150; }
+	}
+	else if (FstFamily(Kind)) { Will += R.State.Home == T.Host ? 300 : 150; }
+	if (Kind != EFeast::Funeral && EmotionLevel(World, R, EEmotion::Grief) >= 300) { Will -= 400; }   // il n'a pas le coeur a cela
+	const int32 C[] = { FMath::Clamp(Will, 0, 960), SimUtility::InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)) };
+	FActivityOption& O = Options.AddDefaulted_GetRef();
+	O.Option = EActivityOption::Feast;
+	O.Choice.Type = ENpcActivity::Feast;
+	O.Choice.Location = T.Place;
+	O.Choice.DurationMinutes = FMath::Max(30, X.EndMinute - Minute);
+	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
+	O.AddTerm(EScoreTerm::Evening, C[0]);
+	O.AddTerm(EScoreTerm::Fatigue, C[1]);
+}
+
+void ExecuteFeast(FSimWorld& World)
+{
+	const FSimFeast T = World.Feasts.Tonight;                      // copie : tout bouge ensuite
+	const FFeastRules& X = World.FeastRules;
+	const int32 Today = FstToday(World);
+	if (!FeastsOn(World) || T.Day != Today || T.Kind == 0) { return; }
+	World.Feasts.Tonight = FSimFeast();
+	World.Feasts.LastDay = Today;
+	World.Feasts.LastKind = T.Kind;
+	const EFeast Kind = (EFeast)T.Kind;
+	TArray<int32> Here;
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (R.State.Activity.Type == ENpcActivity::Feast && R.State.Activity.Arrive <= World.Now && IsSimulatedNpc(R)) { Here.Add(i); }
+	}
+	FFeastStats& S = World.FeastStats;
+	++S.Held[(int32)Kind];
+	S.Present += Here.Num();
+	if (Here.Num() == 0) { return; }
+	const bool bDearth = FstDearth(World);
+	const bool bReduced = bDearth && !FstFamily(Kind);
+	S.Reduced += bReduced ? 1 : 0;
+
+	// 1) Manger et boire, pour de vrai. Chaque foyer apporte sa part ; l'hote nourrit ses invites.
+	FSimLocation* Host = SimStock::Find(World, FstFamily(Kind) ? T.Host : Kind == EFeast::School ? World.Cult.Place : World.Domain.Home);
+	const FNpcId Head = FstFamily(Kind) ? HouseholdHead(World, T.Host) : FNpcId();
+	int32 Adults = 0, Ate = 0, Drank = 0;
+	for (const int32 i : Here) { Adults += World.Population[i].GetAgeYears(World.Now) >= 16 ? 1 : 0; }
+	if (!bReduced && FstFamily(Kind) && Host)
+	{
+		const FNpcRecord* H = FstLive(World, Head);
+		const int64 Cost = Adults * HallPrice(World, World.DrinkGood);
+		const bool bProud = H && PersonalityAt(World, *H, EPersonalityAxis::Ambition) >= X.ProudFrom;
+		if (bProud && Host->Money < Cost) { FstBorrow(World, Head, *Host, Cost - FMath::Max<int64>(0, Host->Money)); }
+		Host = SimStock::Find(World, T.Host);
+		Ate = FstEat(World, *Host, Here.Num());
+		Drank = FstDrink(World, Host, Adults, bProud ? Host->Money : Host->Money / 4);
+	}
+	else if (!bReduced)
+	{
+		TMap<uint32, int32> ByHome;                                // recherche seulement ; l'ordre vient de Here
+		TArray<uint32> Homes;
+		for (const int32 i : Here) { int32& N = ByHome.FindOrAdd(World.Population[i].State.Home.Value); if (N++ == 0) { Homes.Add(World.Population[i].State.Home.Value); } }
+		int32 Poor = 0;
+		for (const uint32 V : Homes)
+		{
+			FLocationId At; At.Value = V;
+			FSimLocation* Home = SimStock::Find(World, At);
+			if (Home && CountHomeFood(World, *Home).DaysLeft >= X.HomeDays) { Ate += FstEat(World, *Home, ByHome[V]); } else { Poor += ByHome[V]; }
+		}
+		if (Host && Poor > 0 && CountHomeFood(World, *Host).TotalFreeKg > Poor) { Ate += FstEat(World, *Host, Poor); }
+		Drank = FstDrink(World, Host, Adults, Host ? Host->Money * (Kind == EFeast::School ? 10 : 2) / 100 : 0);
+		if (Kind == EFeast::School)                                // la confrerie de l'ecole offre une tournee
+		{
+			FSimGroup* G = World.Groups.FindByPredicate([&World](const FSimGroup& B) { return B.Kind == (uint8)EGroupKind::Brotherhood && B.School == World.Cult.Dominant; });
+			if (G) { Drank += FstBuyDrinks(World, FLocationId(), Adults - Drank, G->Money / 3, [G](FSimLocation& Seller, int64 Money) { G->Money -= (int32)Money; Seller.Money += Money; }); }
+		}
+	}
+	S.Portions += Ate;
+	S.Drinks += Drank;
+
+	// 2) La joie, la fatigue qui tombe, l'hote que l'on estime.
+	TArray<FNpcId> Ids;
+	for (const int32 i : Here)
+	{
+		FNpcRecord& R = World.Population[i];
+		Ids.Add(R.Identity.Id);
+		FNpcNeed& Stress = R.Needs[(int32)ENeed::Stress];
+		Stress.SetValue(Stress.ValueAt(World.Now) - World.DailyLife.StressAfterBeer * (Drank > 0 ? 2 : 1), World.Now);
+	}
+	for (const FNpcId Id : Ids)
+	{
+		AddFeeling(World, Id, Kind == EFeast::Funeral ? EEmotion::Affection : EEmotion::Joy, bReduced ? 60 : 140, EFeelingCause::Feast, 0);
+		if (Head.IsValid() && Id != Head && FstLive(World, Head) && World.FindNpc(Id)->GetAgeYears(World.Now) >= 12) { MergeOpinion(World, Id, Head, EOpinionReason::Feast, 4, 12, 3 * SimTime::Year); }
+	}
+	// 3) Il festoie pendant que d'autres comptent leurs sacs : ceux qui manquent s'en souviennent.
+	if (bDearth && FstFamily(Kind) && Kind != EFeast::Funeral && FstLive(World, Head))
+	{
+		++S.Shamed;
+		int32 Told = 0;
+		for (const FNpcId Id : Ids)
+		{
+			const FNpcRecord* R = FstLive(World, Id);
+			const FSimLocation* Home = R && R->State.Home != T.Host && R->GetAgeYears(World.Now) >= 16 ? FindLocation(World, R->State.Home) : nullptr;
+			if (Home && Told < 5 && CountHomeFood(World, *Home).DaysLeft < X.HomeDays) { ++Told; WitnessFact(World, Id, EFactType::FeastedInDearth, Head, 0); }
+		}
+	}
+	// 4) Un concours, aux fetes du village.
+	if (Kind == EFeast::School || Kind == EFeast::Harvest || Kind == EFeast::Court) { FstContest(World, Kind, Here); }
+	// 5) Du vin, et deux personnes qui se haissent.
+	if (Drank > 0)
+	{
+		const TSet<FNpcId> There(Ids);                             // recherche seulement
+		for (int32 g = 0; g < World.Grievances.Num(); ++g)
+		{
+			const FSimGrievance G = World.Grievances[g];
+			if (G.Force < 400 || !There.Contains(G.Holder) || !There.Contains(G.Target) || !FstLive(World, G.Holder) || !FstLive(World, G.Target)) { continue; }
+			if (FstDraw(World, 4, G.Holder.Value, SimSeed::Combine(G.Target.Value, (uint64)Today)) >= X.BrawlPerMille) { continue; }
+			if (ExecuteBrawl(World, G.Holder, G.Target, T.Place) != EFightEnd::None) { ++S.Brawls; }
+			break;
+		}
+	}
+	S.Story = FString::Printf(TEXT("jour %d : %s. %d presents, %d portions, %d boissons%s."), Today, FeastName(Kind), Here.Num(), Ate, Drank, bDearth ? TEXT(", en pleine disette") : TEXT(""));
+}
+
+void FeastVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!FeastsOn(World)) { return; }
+	const FFeastRules& X = World.FeastRules;
+	const int32 Today = FstToday(World);
+	FSimFeasts& W = World.Feasts;
+	W.Tonight = FSimFeast();
+	EFeast Kind = EFeast::None;
+	FNpcId For;
+	const FSchoolDef* S = SchoolDef(World, World.Cult.Dominant);
+	const int32 Mine = World.Realm.Mine;
+	const int32 Since = World.Realm.States.IsValidIndex(Mine) ? World.Realm.States[Mine].RulerSince : 0;
+	const bool bNewRuler = W.RulerSince != 0 && Since != W.RulerSince;
+	W.RulerSince = Since;
+	if (S && Date.Month + 1 == S->FeastMonth && Date.DayOfMonth == S->FeastDay) { Kind = EFeast::School; }
+	else if (bNewRuler) { Kind = EFeast::Court; }
+	else if (Date.DayOfYear == 258) { Kind = EFeast::Harvest; }
+	else if (Date.DayOfYear == 304) { Kind = EFeast::Sowing; }
+	else if (Date.DayOfYear == 354) { Kind = EFeast::LongNight; }
+	W.Asked.RemoveAll([Today, &X](const FSimFeastAsk& A) { return Today - A.Day > X.AskDays; });
+	if (Kind == EFeast::None && W.Asked.Num() > 0)
+	{
+		int32 Best = 0;
+		for (int32 k = 1; k < W.Asked.Num(); ++k) { if (W.Asked[k].Kind < W.Asked[Best].Kind) { Best = k; } }
+		Kind = (EFeast)W.Asked[Best].Kind;
+		For = W.Asked[Best].For;
+		W.Asked.RemoveAt(Best);
+	}
+	if (Kind == EFeast::None) { return; }
+	FSimFeast T;
+	T.Kind = (uint8)Kind;
+	T.Day = Today;
+	T.For = For;
+	T.Place = Kind == EFeast::School && World.Cult.Place.IsValid() ? World.Cult.Place : World.Eco.Hall;
+	if (FstFamily(Kind))
+	{
+		const FNpcRecord* R = World.FindNpc(For);
+		T.Host = R ? R->State.Home : FLocationId();
+		const FNpcRecord* H = FstLive(World, HouseholdHead(World, T.Host));
+		if (!H || H->GetAgeYears(World.Now) < 16) { return; }
+		// En disette, on renonce. Sauf celui a qui le regard des autres importe plus que le grenier. Un mort, lui, se veille toujours.
+		if (Kind != EFeast::Funeral && FstDearth(World) && PersonalityAt(World, *H, EPersonalityAxis::Ambition) < X.ProudFrom) { ++World.FeastStats.Cancelled; return; }
+		FstInvite(World, For, T.Guests);
+		if (T.Guests.Num() < 3) { return; }
+		if (T.Guests.Num() <= 12) { T.Place = T.Host; }
+	}
+	else if (Kind != EFeast::School && FstDearth(World)) { ++World.FeastStats.Cancelled; return; }
+	W.Tonight = T;
+	ScheduleEvent(World, (FSimTime)Today * SimTime::Day + (FSimTime)(X.EndMinute - 10) * 60, ESimEventType::Feast, FNpcId());
+}
+
+void SerializeFeasts(FArchive& Ar, FSimWorld& World)
+{
+	FSimFeasts& W = World.Feasts;
+	FSimFeast& T = W.Tonight;
+	Ar << T.Day; Ar << T.Place; Ar << T.Host; Ar << T.For; Ar << T.Kind;
+	auto Count = [&Ar](int32 Num) { Ar << Num; if (Num < 0 || Num > 10000) { Ar.SetError(); Num = 0; } return Num; };
+	T.Guests.SetNum(Count(T.Guests.Num()));
+	for (FNpcId& G : T.Guests) { Ar << G; }
+	W.Asked.SetNum(Count(W.Asked.Num()));
+	for (FSimFeastAsk& A : W.Asked) { Ar << A.For; Ar << A.Day; Ar << A.Kind; }
+	Ar << W.LastDay; Ar << W.LastKind; Ar << W.LastContest; Ar << W.RulerSince;
+}
+
+bool ValidateFeasts(const FSimWorld& World, FString& OutError)
+{
+	const FSimFeasts& W = World.Feasts;
+	if (W.Tonight.Kind >= (uint8)EFeast::Count || W.LastContest >= (uint8)EContest::Count) { OutError = TEXT("Fetes : sorte inconnue"); return false; }
+	for (int32 k = 1; k < W.Tonight.Guests.Num(); ++k) { if (W.Tonight.Guests[k - 1].Value >= W.Tonight.Guests[k].Value) { OutError = TEXT("Fetes : invites non tries"); return false; } }
+	for (const FSimFeastAsk& A : W.Asked) { if (!FstFamily((EFeast)A.Kind) || A.Kind >= (uint8)EFeast::Count) { OutError = TEXT("Fetes : une demande n'est pas une fete de famille"); return false; } }
+	return true;
+}
+
+FString DescribeFeasts(const FSimWorld& World)
+{
+	const FFeastStats& S = World.FeastStats;
+	int32 All = 0;
+	FString Kinds;
+	for (int32 k = 1; k < (int32)EFeast::Count; ++k) { All += S.Held[k]; if (S.Held[k] > 0) { Kinds += FString::Printf(TEXT(" %s %d ;"), FeastName((EFeast)k), S.Held[k]); } }
+	FString Text = FString::Printf(TEXT("Fetes : %d tenues, %d annulees, %d reduites, %d presents en moyenne ; %lld portions et %lld boissons consommees.%s"), All, S.Cancelled, S.Reduced, All > 0 ? S.Present / All : 0,
+		(long long)S.Portions, (long long)S.Drinks, *Kinds);
+	Text += FString::Printf(TEXT("\n  Pour paraitre : %d dettes, %lld deniers. Fetes mal vues en disette : %d. Bagarres : %d. Concours : %d tournois, %d joutes, %d enigmes, %d courses."), S.Debts, (long long)S.Owed, S.Shamed, S.Brawls,
+		S.Contests[1], S.Contests[2], S.Contests[3], S.Contests[4]);
+	for (const FString* Story : { &S.Story, &S.Contest }) { if (!Story->IsEmpty()) { Text += TEXT("\n  ") + *Story; } }
+	return Text;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFight.cpp` (modifié)

Ce plafond.

```diff
--- avant
+++ apres
@@ -77,5 +77,5 @@
 int32 FightHitPerMille(const FFightRules& Rules, int32 AttackerWounds, int32 Edge, bool bSurprise)
 {
-	const int32 Hit = Rules.HitBase - Rules.HitPerWound * AttackerWounds + FMath::Clamp(Edge, -Rules.HitEdgeMax, Rules.HitEdgeMax) + (bSurprise ? Rules.HitSurprise : 0);
+	const int32 Hit = Rules.HitBase - Rules.HitPerWound * AttackerWounds + FMath::Clamp(Edge, -Rules.HitEdgeMax - Rules.HeroEdgeMax, Rules.HitEdgeMax + Rules.HeroEdgeMax) + (bSurprise ? Rules.HitSurprise : 0);
 	return FMath::Clamp(Hit, Rules.HitMin, Rules.HitMax);
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFire.cpp` (modifié)

Sortir quelqu'un du feu est un exploit.

```diff
--- avant
+++ apres
@@ -87,4 +87,10 @@
 			{
 				if (IsInPlace(R, Home, World.Now)) { Inside.Add(R.Identity.Id); }
+			}
+			if (Inside.Num() > 0 && Helpers.Num() > 0)             // phase 11D : le plus courageux de ceux qui sont venus
+			{
+				FNpcId Bold = Helpers[0];
+				for (const FNpcId H : Helpers) { if (PersonalityAt(World, *World.FindNpc(H), EPersonalityAxis::Courage) > PersonalityAt(World, *World.FindNpc(Bold), EPersonalityAxis::Courage)) { Bold = H; } }
+				NoteExploit(World, Bold, EExploit::SavedFromFire);
 			}
 			for (const FNpcId Id : Inside)
```

### `Source/VoxelAISimulationModule/Private/Sim/SimGroup.cpp` (modifié)

Son nom.

```diff
--- avant
+++ apres
@@ -31,5 +31,5 @@
 const TCHAR* GroupKindName(EGroupKind Kind)
 {
-	static const TCHAR* Names[] = { TEXT("guilde de metier"), TEXT("confrerie"), TEXT("ecole de pensee"), TEXT("societe secrete"), TEXT("bande"), TEXT("aventuriers"), TEXT("guilde d'aventuriers"), TEXT("compagnie de batisseurs") };
+	static const TCHAR* Names[] = { TEXT("guilde de metier"), TEXT("confrerie"), TEXT("ecole de pensee"), TEXT("societe secrete"), TEXT("bande"), TEXT("aventuriers"), TEXT("guilde d'aventuriers"), TEXT("compagnie de batisseurs"), TEXT("branche") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EGroupKind::Count, "un nom par sorte de groupe");
 	return Names[(int32)Kind < (int32)EGroupKind::Count ? (int32)Kind : 0];
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHealth.cpp` (modifié)

Survivre seul à une maladie grave aussi.

```diff
--- avant
+++ apres
@@ -326,4 +326,5 @@
 	World.Illnesses.RemoveAt(At);
 	HeaImmunise(World, Id, I.Disease, D.ImmunityDays);
+	if (I.Severity == (uint8)EIllnessSeverity::Grave && I.CareHours == 0) { NoteExploit(World, Id, EExploit::SurvivedAlone); }   // phase 11D
 }
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimInjury.cpp` (modifié)

L'avantage d'un héros que l'on prie.

```diff
--- avant
+++ apres
@@ -275,4 +275,10 @@
 	const int32 PA = InjPower(*RA), PB = InjPower(*RB);
 	F.EdgeA = (int16)FMath::Clamp((PA - PB) * 300 / FMath::Max(1, PA + PB), -World.Conflict.Fight.HitEdgeMax, World.Conflict.Fight.HitEdgeMax);
+	if (World.Legends.Branches.Num() > 0)                      // phase 11D : un heros que l'on prie
+	{
+		const int32 Hero = HeroFightEdge(World, A) - HeroFightEdge(World, B);
+		F.EdgeA = (int16)(F.EdgeA + Hero);
+		World.LegendStats.HeroFights += Hero != 0 ? 1 : 0;
+	}
 	F.CourageA = (int8)FMath::Clamp(PersonalityAt(World, *RA, EPersonalityAxis::Courage), -100, 100);
 	F.CourageB = (int8)FMath::Clamp(PersonalityAt(World, *RB, EPersonalityAxis::Courage), -100, 100);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimJourney.cpp` (modifié)

Un voyageur qui rentre avec un gain est fêté.

```diff
--- avant
+++ apres
@@ -457,4 +457,5 @@
 		J.State = EJourneyState::Selling;
 		J.HomeDay = JnyToday(World);
+		if (Won > 0) { AskFeast(World, EFeast::Return, J.Npc); }   // phase 11D
 		J.StepSeq = 0;
 		EndEscort(World, J, !J.bRobbed);                            // les gardes d'abord
```

### `Source/VoxelAISimulationModule/Private/Sim/SimLegend.cpp` (nouveau fichier)

L'énergie, les prières, les exploits, une branche qui naît et s'éteint, les fidèles vidés.

```diff
--- avant
+++ apres
@@ -0,0 +1,754 @@
+#include "Sim/SimLegend.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimHealth.h"
+#include "Catalog/SimCatalog.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+#include "Dom/JsonObject.h"
+#include "Misc/FileHelper.h"
+#include "Misc/Paths.h"
+#include "Serialization/JsonReader.h"
+#include "Serialization/JsonSerializer.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogSimLegend, Log, All);
+
+// Phase 11D : les legendes. Noms prefixes "Leg". La vraie force n'est pas ici : SimLegendTruth.cpp.
+namespace
+{
+	constexpr int32 LegOne = 1000;
+	int32 LegToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 LegRoll(uint64 Key, int32 Max) { FSimRandom Rng(Key); return (int32)Rng.RangeInt(0, FMath::Max(0, Max)); }
+	int32 LegDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Legend), Use);
+		return LegRoll(SimSeed::Combine(SimSeed::Combine(Key, A), B), Max);
+	}
+	const FNpcRecord* LegLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr; return R && IsSimulatedNpc(*R) ? R : nullptr; }
+	bool LegAdult(const FSimWorld& World, const FNpcRecord& R) { return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16; }
+	bool LegHolds(const FSimWorld& World, FNpcId Who, FNpcId Hero)
+	{
+		for (const FSimFact& F : FactsOf(World, Who)) { if (F.Type == EFactType::Exploit && F.Subject == Hero) { return true; } }
+		return false;
+	}
+	const FSimDrained* LegDrained(const FSimWorld& World, FNpcId Id)
+	{
+		const int32 At = Algo::LowerBoundBy(World.Legends.Drained, Id.Value, [](const FSimDrained& D) { return D.Npc.Value; });
+		return World.Legends.Drained.IsValidIndex(At) && World.Legends.Drained[At].Npc == Id ? &World.Legends.Drained[At] : nullptr;
+	}
+
+	bool LegRead(const FString& Json, const TCHAR* File, TFunctionRef<void(const FJsonObject&, FName)> Row, TArray<FString>& OutErrors)
+	{
+		const int32 Before = OutErrors.Num();
+		TArray<TSharedPtr<FJsonValue>> Rows;
+		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
+		if (!FJsonSerializer::Deserialize(Reader, Rows)) { OutErrors.Add(FString::Printf(TEXT("%s : JSON illisible"), File)); return false; }
+		TSet<FName> Seen;
+		for (const TSharedPtr<FJsonValue>& V : Rows)
+		{
+			const TSharedPtr<FJsonObject>* Obj = nullptr;
+			FString Key;
+			if (!V.IsValid() || !V->TryGetObject(Obj) || !(*Obj)->TryGetStringField(TEXT("Key"), Key) || Key.IsEmpty() || Seen.Contains(FName(*Key))) { OutErrors.Add(FString::Printf(TEXT("%s : cle vide ou en double"), File)); continue; }
+			Seen.Add(FName(*Key));
+			Row(**Obj, FName(*Key));
+		}
+		return OutErrors.Num() == Before;
+	}
+
+	// ---------- Prier l'un d'eux ----------
+	void LegDevotion(FSimWorld& World)
+	{
+		FSimLegends& L = World.Legends;
+		L.Devotion.SetNumZeroed(World.Population.Num());
+		const TArray<FLegendDef>& Defs = World.LegendBook->Legends;
+		TArray<int32> Of[(int32)EPowerSource::Count];
+		for (int32 k = 0; k < Defs.Num(); ++k) { if (Defs[k].IsActive()) { Of[(int32)Defs[k].Power].Add(k); } }
+		for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			if (!IsSimulatedNpc(R)) { L.Devotion[i] = 0; continue; }
+			const FSimFaith& F = World.Faiths[i];
+			const int32 Had = (int32)L.Devotion[i] - 1;
+			const EPowerSource P = PowerOfSchool(World, F.School);
+			const bool bKeeps = Defs.IsValidIndex(Had) && Defs[Had].IsActive() && Defs[Had].Power == P && F.Faith >= World.LegendRules.PrayFrom - 10;
+			if (bKeeps) { continue; }
+			L.Devotion[i] = 0;
+			const TArray<int32>& Mine = Of[(int32)P];
+			if (F.Faith < World.LegendRules.PrayFrom || Mine.Num() == 0) { continue; }
+			// Celui de sa mere, le plus souvent. Sinon le sien.
+			const int32* M = R.Identity.Mother.IsValid() ? World.IndexById.Find(R.Identity.Mother.Value) : nullptr;
+			const int32 Hers = M ? (int32)L.Devotion[*M] - 1 : INDEX_NONE;
+			const bool bHers = Mine.Contains(Hers) && LegDraw(World, 1, R.Identity.Seed, 0) < 700;
+			L.Devotion[i] = (uint8)(1 + (bHers ? Hers : Mine[LegDraw(World, 2, R.Identity.Seed, 0, Mine.Num() - 1)]));
+		}
+	}
+
+	void LegCountPrayer(FSimWorld& World)
+	{
+		FSimLegends& L = World.Legends;
+		for (int64& P : L.Prayer) { P = 0; }
+		for (int32 i = 0; i < L.Devotion.Num() && i < World.Faiths.Num(); ++i)
+		{
+			if (L.Devotion[i] == 0 || !L.Prayer.IsValidIndex(L.Devotion[i] - 1) || !IsSimulatedNpc(World.Population[i])) { continue; }
+			L.Prayer[L.Devotion[i] - 1] += (int64)World.Faiths[i].Potential * World.Faiths[i].Faith / 100;
+		}
+	}
+
+	// L'energie revient en un mois ; puis la ligne s'efface.
+	void LegRecover(FSimWorld& World)
+	{
+		TArray<FSimDrained>& Rows = World.Legends.Drained;
+		const int32 Today = LegToday(World), Back = World.LegendRules.DrainBack;
+		for (const FSimDrained& D : Rows)
+		{
+			const int32* i = World.IndexById.Find(D.Npc.Value);
+			if (i && World.Faiths.IsValidIndex(*i)) { World.Faiths[*i].Potential = (uint8)((int32)D.Before * FMath::Clamp(Today - D.Day, 0, Back) / Back); }
+		}
+		Rows.RemoveAll([&World, Today, Back](const FSimDrained& D) { return Today - D.Day >= Back || !LegLive(World, D.Npc); });
+	}
+
+	// ---------- Une religion nait ----------
+	/** Ce qui le pousse : une perte, ou il n'a rien. */
+	bool LegLacks(const FSimWorld& World, const FNpcRecord& R)
+	{
+		if (EmotionLevel(World, R, EEmotion::Grief) >= 150 || RankOf(World, R) == ERank::Destitute) { return true; }
+		for (int32 k = World.Explanations.Num() - 1; k >= 0 && LegToday(World) - World.Explanations[k].Day < 2 * 365; --k)
+		{
+			if (World.Explanations[k].Npc == R.Identity.Id && World.Explanations[k].Event <= (uint8)EFaithEvent::DeathOfParent) { return true; }
+		}
+		return false;
+	}
+
+	bool LegMayFollow(const FSimWorld& World, FNpcId Id, uint8 Base)
+	{
+		const FNpcRecord* R = LegLive(World, Id);
+		const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
+		if (!F || R->GetAgeYears(World.Now) < 16 || F->Has(FaithFlag::Pretends) || FindOutlaw(World, Id) || MembershipsOf(World, Id).Num() >= World.Society.Groups.MaxPerNpc) { return false; }
+		const FSimJobDef* Job = FindJob(World, R->State.Job);
+		return PowerOfSchool(World, F->School) == PowerOfSchool(World, Base) && !(Job && Job->bClergy) && !BranchOf(World, Id);
+	}
+
+	bool LegFound(FSimWorld& World, const FSimExploit& E, FNpcId Preacher)
+	{
+		const FLegendRules& X = World.LegendRules;
+		const FNpcRecord* P = LegLive(World, Preacher);
+		const FSimFaith* F = P ? FaithOf(World, *P) : nullptr;
+		if (!F) { return false; }
+		const uint8 Base = F->School;
+		// Douze qui se CONNAISSENT : ses amis, puis les amis de ceux qui le suivent. Jamais un tirage dans tout le village.
+		TArray<FNpcId> Twelve = { Preacher };
+		for (int32 k = 0; k < Twelve.Num() && Twelve.Num() < X.Twelve; ++k)
+		{
+			TArray<FNpcId> Known, More;
+			FriendsOf(World, Twelve[k], Known);
+			FriendCandidates(World, Twelve[k], More);
+			for (const FNpcId N : More) { Known.AddUnique(N); }
+			for (const FNpcId N : Known)
+			{
+				if (Twelve.Num() >= X.Twelve) { break; }
+				if (Twelve.Contains(N) || !LegMayFollow(World, N, Base) || GetOpinion(World, N, Twelve[k], World.Now) < 5) { continue; }
+				if (LegHolds(World, N, E.Hero) || N == E.Hero || LegDraw(World, 11, N.Value, E.Hero.Value) < 250) { Twelve.Add(N); }
+			}
+		}
+		if (Twelve.Num() < X.Twelve) { ++World.LegendStats.Failed; return false; }
+
+		FSimBranch B;
+		B.Hero = E.Hero;
+		B.Preacher = Preacher;
+		B.BornDay = LegToday(World);
+		B.Base = Base;
+		B.Kind = E.Kind;
+		B.Most = Twelve.Num();
+		// Une ou deux regles changent, jamais plus : elle reste une branche.
+		const FSchoolDef* S = SchoolDef(World, Base);
+		for (int32 t = 1; t < (int32)ETaboo::Count; ++t) { if (S->TabooWeight[t] > (B.Dropped ? S->TabooWeight[B.Dropped] : 0)) { B.Dropped = (uint8)t; } }
+		TArray<uint8> Free;
+		for (int32 t = 1; t < (int32)ETaboo::Count; ++t) { if (S->TabooWeight[t] == 0 && t != (int32)ETaboo::WelcomeBearer) { Free.Add((uint8)t); } }
+		if (Free.Num() > 0 && (B.Dropped == 0 || LegDraw(World, 12, E.Hero.Value, Preacher.Value) < 500)) { B.Added = Free[LegDraw(World, 13, E.Hero.Value, Preacher.Value, Free.Num() - 1)]; }
+		if (const FNpcRecord* H = LegLive(World, E.Hero))
+		{
+			const int32 Proud = PersonalityAt(World, *H, EPersonalityAxis::Ambition) - PersonalityAt(World, *H, EPersonalityAxis::Honesty);
+			B.Mood = Proud >= 60 ? 2 : PersonalityAt(World, *H, EPersonalityAxis::Courage) < -10 ? 1 : 0;
+			AddFeeling(World, E.Hero, B.Mood == 1 ? EEmotion::Fear : EEmotion::Pride, 200, EFeelingCause::Prayed, Preacher.Value);
+		}
+		B.Group = NewGroupId(World);
+		AddGroup(World, B.Group, EGroupKind::Branch, Preacher, World.Cult.Place).School = Base;
+		for (const FNpcId N : Twelve) { JoinGroup(World, N, B.Group, N == Preacher ? EGroupRole::Head : EGroupRole::Member, 70); }
+		World.Legends.Branches.Add(B);
+		++World.LegendStats.Born;
+		FString Rule;
+		if (B.Dropped) { Rule += FString::Printf(TEXT(" n'interdit plus : %s."), TabooName((ETaboo)B.Dropped)); }
+		if (B.Added) { Rule += FString::Printf(TEXT(" interdit en plus : %s."), TabooName((ETaboo)B.Added)); }
+		World.LegendStats.Birth = FString::Printf(TEXT("jour %d : %u (%d ans) preche au nom de %u, qui %s le jour %d. Douze le suivent. C'est une branche de %s ; elle%s"), B.BornDay, Preacher.Value,
+			World.FindNpc(Preacher)->GetAgeYears(World.Now), E.Hero.Value, ExploitName((EExploit)E.Kind), E.Day, *S->Id.ToString(), *Rule);
+		return true;
+	}
+
+	void LegExploitsMonth(FSimWorld& World)
+	{
+		const FLegendRules& X = World.LegendRules;
+		const int32 Today = LegToday(World);
+		TArray<FSimExploit>& Rows = World.Legends.Exploits;
+		Rows.RemoveAll([Today, &X](const FSimExploit& E) { return Today - E.Day > X.TalkedDays; });
+		for (int32 e = 0; e < Rows.Num(); ++e)
+		{
+			const FSimExploit E = Rows[e];
+			if (E.bTried || World.Legends.Branches.ContainsByPredicate([&E](const FSimBranch& B) { return B.Hero == E.Hero; })) { continue; }
+			TArray<int32> Know;
+			int32 Living = 0;
+			for (int32 i = 0; i < World.Population.Num(); ++i)
+			{
+				if (!LegAdult(World, World.Population[i])) { continue; }
+				++Living;
+				if (LegHolds(World, World.Population[i].Identity.Id, E.Hero)) { Know.Add(i); }
+			}
+			if (Know.Num() < FMath::Max(X.KnowLeast, Living * X.KnowPerMille / LegOne)) { continue; }
+			for (const int32 i : Know)
+			{
+				const FNpcRecord& R = World.Population[i];
+				const FNpcId Id = R.Identity.Id;
+				const FSimFaith* F = FaithOf(World, R);
+				if (!F || Id == E.Hero || !SchoolDef(World, F->School) || F->Faith < X.PreachFaith || PersonalityAt(World, R, EPersonalityAxis::Sociability) < 10) { continue; }
+				if (!LegLacks(World, R) || !LegMayFollow(World, Id, F->School) || LegDraw(World, 10, Id.Value, (uint64)Today) >= X.PreachPerMille) { continue; }
+				Rows[e].bTried = 1;
+				LegFound(World, E, Id);
+				break;
+			}
+		}
+	}
+
+	void LegBranchesMonth(FSimWorld& World)
+	{
+		const FLegendRules& X = World.LegendRules;
+		const int32 Today = LegToday(World);
+		for (int32 b = 0; b < World.Legends.Branches.Num(); ++b)
+		{
+			const FSimBranch B = World.Legends.Branches[b];
+			if (B.EndDay != 0) { continue; }
+			TArray<FNpcId> Who;
+			MembersOf(World, B.Group, Who);
+			const bool bHero = LegLive(World, B.Hero) != nullptr;
+			// Les signes d'un heros vivant : plus on le prie, plus il en montre.
+			if (bHero && Who.Num() > 1 && LegDraw(World, 14, B.Hero.Value, (uint64)Today) < HeroForce(World, B.Hero))
+			{
+				const FNpcId Sees = Who[LegDraw(World, 15, B.Hero.Value, (uint64)Today, Who.Num() - 1)];
+				if (Sees != B.Hero && LegLive(World, Sees)) { FaithProof(World, Sees, B.Hero); ++World.LegendStats.HeroSigns; }
+			}
+			for (const FNpcId N : Who)
+			{
+				// Partir : la ferveur passe, deux fois plus vite sans heros.
+				const FNpcRecord* R = LegLive(World, N);
+				const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
+				const bool bStill = F && PowerOfSchool(World, F->School) == PowerOfSchool(World, B.Base);
+				const int32 Fade = X.LeavePerMille * (150 - (F ? F->Faith : 0)) / 100 * (bHero ? 1 : 2);
+				if (!bStill || LegDraw(World, 16, N.Value, (uint64)Today) < Fade) { LeaveGroup(World, N, B.Group); continue; }
+				if (LegDraw(World, 17, N.Value, (uint64)Today) >= X.JoinPerMille * (bHero ? 2 : 1)) { continue; }
+				TArray<FNpcId> Friends;
+				FriendsOf(World, N, Friends);
+				for (const FNpcId Kin : { R->State.Spouse, R->Identity.Mother, R->Identity.Father }) { if (Kin.IsValid()) { Friends.AddUnique(Kin); } }
+				if (Friends.Num() == 0) { continue; }
+				const FNpcId To = Friends[LegDraw(World, 18, N.Value, (uint64)Today, Friends.Num() - 1)];
+				if (LegMayFollow(World, To, B.Base)) { JoinGroup(World, To, B.Group, EGroupRole::Member, 55); }
+			}
+			const FSimGroup* G = FindGroup(World, B.Group);
+			const int32 Now = G ? G->Members : 0;
+			World.Legends.Branches[b].Most = FMath::Max(B.Most, Now);
+			if (Now >= 5) { continue; }
+			// Elle finit : les derniers rentrent dans l'ecole dont elle venait.
+			Who.Reset();
+			if (G) { MembersOf(World, B.Group, Who); }
+			for (const FNpcId N : Who) { LeaveGroup(World, N, B.Group); }
+			World.Legends.Branches[b].EndDay = Today;
+			++World.LegendStats.Ended;
+			const FSchoolDef* S = SchoolDef(World, B.Base);
+			World.LegendStats.End = FString::Printf(TEXT("jour %d : la branche nee le jour %d autour de %u s'eteint apres %d ans. Elle a compte %d fideles ; les %d derniers retournent a %s."), Today, B.BornDay, B.Hero.Value,
+				(Today - B.BornDay) / SimCalendar::DaysPerYear, B.Most, Now, S ? *S->Id.ToString() : TEXT("rien"));
+		}
+	}
+}
+
+// =====================================================================
+//  Fonctions pures
+// =====================================================================
+int32 BornPotential(const FLegendRules& X, int32 Mother, int32 Father, uint64 Seed)
+{
+	FSimRandom Rng(Seed);
+	int32 V = ((Mother + Father) / 2 + X.Pull) / 2 + (int32)Rng.RangeInt(-X.Spread, X.Spread);
+	while (V < 100 && (int32)Rng.RangeInt(0, 999) < X.GiftPerMille) { V += X.Gift; }
+	return FMath::Clamp(V, 0, 100);
+}
+
+int32 SettledPotential(const FLegendRules& X, uint64 Seed)
+{
+	// Seize ancetres a la moyenne du monde, puis les generations qui suivent.
+	int32 P[16];
+	for (int32& V : P) { V = X.Pull + 5; }
+	int32 Step = 0;
+	for (int32 n = 16; n > 1; n /= 2)
+	{
+		for (int32 k = 0; k < n / 2; ++k) { P[k] = BornPotential(X, P[2 * k], P[2 * k + 1], SimSeed::Combine(Seed, (uint64)(1 + Step++))); }
+	}
+	return P[0];
+}
+
+int64 IntegerCubeRoot(int64 Value)
+{
+	if (Value <= 0) { return 0; }
+	int64 Root = 0;
+	for (int32 Bit = 20; Bit >= 0; --Bit)                          // 2^21 au cube est hors d'un int64 : la reponse tient sur 21 bits
+	{
+		const int64 Try = Root | ((int64)1 << Bit);
+		if (Try * Try <= Value / Try) { Root = Try; }              // sans jamais deborder
+	}
+	return Root;
+}
+
+int64 PrayerForce(int64 Prayer)
+{
+	const FLegendRules X;
+	return FMath::Min<int64>(X.PrayerCap, X.PrayerFactor * IntegerCubeRoot(Prayer));
+}
+
+bool MasterBornCorrupt(uint64 WorldSeed, uint64 Appearance)
+{
+	return LegRoll(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(WorldSeed, (uint64)ESeedDomain::Legend), 90), Appearance), 99999) == 0;
+}
+
+// =====================================================================
+//  Les tables
+// =====================================================================
+bool ParseLegends(const FString& Json, FLegendBook& Out, TArray<FString>& OutErrors)
+{
+	return LegRead(Json, TEXT("Legends.json"), [&Out, &OutErrors](const FJsonObject& O, FName Key)
+	{
+		FLegendDef& L = Out.Legends.AddDefaulted_GetRef();
+		L.Key = Key;
+		FString Power;
+		O.TryGetStringField(TEXT("Name"), L.Name); O.TryGetStringField(TEXT("Domain"), L.Domain); O.TryGetStringField(TEXT("Story"), L.Story);
+		O.TryGetStringField(TEXT("Place"), L.Place); O.TryGetStringField(TEXT("Symbol"), L.Symbol); O.TryGetStringField(TEXT("Power"), Power);
+		for (uint8 p = 1; p < (uint8)EPowerSource::Count; ++p) { if (Power == PowerKey((EPowerSource)p)) { L.Power = (EPowerSource)p; } }
+		if (!L.Name.IsEmpty() && L.Power == EPowerSource::None) { OutErrors.Add(FString::Printf(TEXT("Legends.json : '%s' a un nom, mais sa religion manque ou est inconnue"), *Key.ToString())); }
+		if (O.HasField(TEXT("Force"))) { OutErrors.Add(FString::Printf(TEXT("Legends.json : '%s' porte une force. Elle va dans LegendSecrets.json, jamais ici"), *Key.ToString())); }
+	}, OutErrors) && Out.Legends.Num() <= 200;
+}
+
+bool ParseMasters(const FString& Json, FLegendBook& Out, TArray<FString>& OutErrors)
+{
+	return LegRead(Json, TEXT("Masters.json"), [&Out, &OutErrors](const FJsonObject& O, FName Key)
+	{
+		FMasterDef& M = Out.Masters.AddDefaulted_GetRef();
+		M.Key = Key;
+		double Rank = 0;
+		O.TryGetStringField(TEXT("Name"), M.Name);
+		O.TryGetNumberField(TEXT("Rank"), Rank);
+		O.TryGetBoolField(TEXT("bCanFall"), M.bCanFall);
+		M.Rank = (int32)Rank;
+		if (M.Rank < 1 || M.Rank > 7) { OutErrors.Add(FString::Printf(TEXT("Masters.json : '%s' : un rang de 1 a 7"), *Key.ToString())); }
+		if (O.HasField(TEXT("Force"))) { OutErrors.Add(FString::Printf(TEXT("Masters.json : '%s' porte une force. Elle va dans LegendSecrets.json, jamais ici"), *Key.ToString())); }
+	}, OutErrors) && Out.Masters.Num() <= 7;
+}
+
+TSharedPtr<const FLegendBook> LoadDefaultLegends()
+{
+	static TSharedPtr<const FLegendBook> Cached;
+	if (Cached.IsValid()) { return Cached; }
+	TSharedPtr<FLegendBook> Book = MakeShared<FLegendBook>();
+	TArray<FString> Errors;
+	FString Text;
+	if (FFileHelper::LoadFileToString(Text, *FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Legends.json"))) && !ParseLegends(Text, *Book, Errors)) { Book->Legends.Reset(); }
+	if (FFileHelper::LoadFileToString(Text, *FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Masters.json"))) && !ParseMasters(Text, *Book, Errors)) { Book->Masters.Reset(); }
+	for (const FString& E : Errors) { UE_LOG(LogSimLegend, Error, TEXT("%s"), *E); }
+	Cached = Book;
+	return Cached;
+}
+
+// =====================================================================
+//  Lire
+// =====================================================================
+bool LegendOn(const FSimWorld& World) { return World.LegendRules.bEnabled && World.LegendBook.IsValid() && World.Faiths.Num() > 0 && SocietyOn(World) && FaithOn(World); }
+
+int32 FindLegend(const FSimWorld& World, FName Key) { return World.LegendBook.IsValid() ? World.LegendBook->Legends.IndexOfByPredicate([Key](const FLegendDef& L) { return L.Key == Key; }) : INDEX_NONE; }
+int32 FindMaster(const FSimWorld& World, FName Key) { return World.LegendBook.IsValid() ? World.LegendBook->Masters.IndexOfByPredicate([Key](const FMasterDef& M) { return M.Key == Key; }) : INDEX_NONE; }
+
+int64 LegendPrayer(const FSimWorld& World, int32 Legend)
+{
+	if (!World.LegendBook.IsValid() || !World.LegendBook->Legends.IsValidIndex(Legend) || !World.LegendBook->Legends[Legend].IsActive()) { return 0; }
+	const int64 Here = World.Legends.Prayer.IsValidIndex(Legend) ? World.Legends.Prayer[Legend] : 0;
+	// Les autres villes : on ne connait que leur nombre d'habitants. Un tiers par religion, la moitie prie, energie 34, foi 60.
+	int32 Same = 0;
+	for (const FLegendDef& L : World.LegendBook->Legends) { Same += L.IsActive() && L.Power == World.LegendBook->Legends[Legend].Power ? 1 : 0; }
+	int64 Away = 0;
+	for (const FSimTown& T : World.Towns) { Away += (int64)T.People * 34 * 60 / 100 / 6 / FMath::Max(1, Same); }
+	const int32 Emptied = World.Legends.DrainDay.IsValidIndex(Legend) ? World.Legends.DrainDay[Legend] : 0;
+	const int32 Back = World.LegendRules.DrainBack, Since = Emptied != 0 ? FMath::Clamp(LegToday(World) - Emptied, 0, Back) : Back;
+	return Here + Away * Since / FMath::Max(1, Back);
+}
+
+int32 LegendWorkPerMille(const FSimWorld& World, FNpcId Npc)
+{
+	const FSimDrained* D = LegDrained(World, Npc);
+	return D && LegToday(World) - D->Day < D->WorkDays ? World.LegendRules.TiredWork : LegOne;
+}
+
+const FSimBranch* BranchOf(const FSimWorld& World, FNpcId Npc)
+{
+	for (const FSimBranch& B : World.Legends.Branches)
+	{
+		if (B.EndDay != 0) { continue; }
+		for (const FSimMember& M : MembershipsOf(World, Npc)) { if (M.Group == B.Group) { return &B; } }
+	}
+	return nullptr;
+}
+
+int32 BranchTabooWeight(const FSimWorld& World, FNpcId Npc, ETaboo Act, int32 SchoolWeight)
+{
+	const FSimBranch* B = World.Legends.Branches.Num() > 0 ? BranchOf(World, Npc) : nullptr;
+	return !B ? SchoolWeight : B->Dropped == (uint8)Act ? 0 : B->Added == (uint8)Act ? 400 : SchoolWeight;
+}
+
+int32 HeroForce(const FSimWorld& World, FNpcId Npc)
+{
+	constexpr int32 Ordinary = 5;                                  // un habitant : 1 a 10
+	if (!LegLive(World, Npc)) { return 0; }                        // mort, il est toujours prie, mais ne gagne plus rien
+	int64 Sum = 0;
+	for (const FSimBranch& B : World.Legends.Branches)
+	{
+		if (B.Hero != Npc || B.EndDay != 0) { continue; }
+		TArray<FNpcId> Who;
+		MembersOf(World, B.Group, Who);
+		for (const FNpcId N : Who)
+		{
+			const FNpcRecord* R = N != Npc ? LegLive(World, N) : nullptr;
+			const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
+			Sum += F ? (int64)F->Potential * F->Faith / 100 : 0;
+		}
+	}
+	return Ordinary + (int32)PrayerForce(Sum);
+}
+
+int32 HeroFightEdge(const FSimWorld& World, FNpcId Npc)
+{
+	if (!World.Legends.Branches.ContainsByPredicate([Npc](const FSimBranch& B) { return B.Hero == Npc && B.EndDay == 0; })) { return 0; }
+	return FMath::Clamp((HeroForce(World, Npc) - 5) * World.LegendRules.HeroFightPerForce, 0, World.LegendRules.HeroFightMax);
+}
+
+int32 KiRankOf(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimFaith* F = FaithOf(World, R);
+	if (!F || PowerOfSchool(World, F->School) != EPowerSource::Ki) { return 0; }
+	const FSimJobDef* Job = FindJob(World, R.State.Job);
+	return Job && Job->bClergy ? 2 : World.Cult.Pupil == R.Identity.Id ? 1 : 0;
+}
+
+const TCHAR* ExploitName(EExploit Kind)
+{
+	static const TCHAR* Names[] = { TEXT("n'a rien fait"), TEXT("a sauve des gens du feu"), TEXT("a vaincu une bande"), TEXT("a nourri des affames"), TEXT("a survecu, seul, a ce qui tue") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EExploit::Count, "un nom par exploit");
+	return Names[(int32)Kind < (int32)EExploit::Count ? (int32)Kind : 0];
+}
+
+// =====================================================================
+//  Agir
+// =====================================================================
+void NoteExploit(FSimWorld& World, FNpcId Hero, EExploit Kind)
+{
+	const FNpcRecord* R = LegLive(World, Hero);
+	if (!LegendOn(World) || !World.Legends.bSeeded || !R || R->GetAgeYears(World.Now) < 16 || Kind == EExploit::None) { return; }
+	const int32 Today = LegToday(World);
+	if (World.Legends.Exploits.ContainsByPredicate([Hero, Today](const FSimExploit& E) { return E.Hero == Hero && Today - E.Day < 365; })) { return; }
+	FSimExploit E;
+	E.Hero = Hero;
+	E.Day = Today;
+	E.Kind = (uint8)Kind;
+	World.Legends.Exploits.Add(E);
+	++World.LegendStats.Exploits[(int32)Kind];
+	// Sa maison et ses amis l'ont vu. Le reste, ce sont les conversations.
+	const FLocationId Home = R->State.Home;
+	TArray<FNpcId> Friends;
+	FriendsOf(World, Hero, Friends);
+	WitnessHome(World, Home, EFactType::Exploit, Hero, (uint32)Kind);
+	for (const FNpcId N : Friends) { if (LegLive(World, N)) { WitnessFact(World, N, EFactType::Exploit, Hero, (uint32)Kind); } }
+	AddFeeling(World, Hero, EEmotion::Pride, 250, EFeelingCause::Prayed, 0);
+}
+
+int32 DrainFaithful(FSimWorld& World, int32 Legend)
+{
+	if (!LegendOn(World) || !World.LegendBook->Legends.IsValidIndex(Legend) || !World.LegendBook->Legends[Legend].IsActive() || !World.Legends.DrainDay.IsValidIndex(Legend)) { return 0; }
+	const FLegendRules& X = World.LegendRules;
+	const int32 Today = LegToday(World);
+	World.Legends.DrainDay[Legend] = Today;
+	TArray<FSimDrained>& Rows = World.Legends.Drained;
+	TArray<FNpcId> Dead, Lost;
+	int32 Emptied = 0;
+	for (int32 i = 0; i < World.Population.Num() && i < World.Legends.Devotion.Num() && i < World.Faiths.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (World.Legends.Devotion[i] != Legend + 1 || !IsSimulatedNpc(R)) { continue; }
+		const FNpcId Id = R.Identity.Id;
+		FSimFaith& F = World.Faiths[i];
+		++Emptied;
+		const int32 At = Algo::LowerBoundBy(Rows, Id.Value, [](const FSimDrained& D) { return D.Npc.Value; });
+		if (!Rows.IsValidIndex(At) || Rows[At].Npc != Id)
+		{
+			FSimDrained New;
+			New.Npc = Id;
+			New.Before = F.Potential;
+			Rows.Insert(New, At);
+		}
+		Rows[At].Day = Today;                                      // deja vide : le compte repart, son energie d'avant reste la meme
+		Rows[At].WorkDays = (uint8)(X.TiredMin + LegDraw(World, 20, Id.Value, (uint64)Today, X.TiredMax - X.TiredMin));
+		F.Potential = 0;
+		const int32 Age = R.GetAgeYears(World.Now);
+		const FSimIllness* Ill = FindVisibleIllness(World, Id);
+		const bool bFrail = Age > X.DrainOldFrom || (Ill && Ill->Severity == (uint8)EIllnessSeverity::Grave);
+		if (bFrail && Age >= 16 && LegDraw(World, 21, Id.Value, (uint64)Today) < X.DrainDeath) { Dead.Add(Id); }
+		else { Lost.Add(Id); }
+	}
+	// Peu comprennent. Certains y voient un miracle, d'autres perdent la foi.
+	for (const FNpcId Id : Lost)
+	{
+		const FSimFaith* F = FaithOf(World, *World.FindNpc(Id));
+		const int32 Miracle = 300 + 4 * ((int32)F->Faith - 50) - LettersOf(World, Id) * 2;
+		const bool bMiracle = LegDraw(World, 22, Id.Value, (uint64)Today) < Miracle;
+		AddFeeling(World, Id, bMiracle ? EEmotion::Hope : EEmotion::Fear, 220, EFeelingCause::Emptied, 0);
+		DriftFaith(World, Id, bMiracle ? 6 : -14);
+	}
+	// Ce que l'on raconte : quelqu'un est tombe, sans fievre ni blessure. Trois maisons l'ont vu, le reste se dira.
+	for (int32 k = 0; k < FMath::Min(3, Lost.Num()); ++k)
+	{
+		const FNpcId Fell = Lost[LegDraw(World, 23, (uint64)k, (uint64)Today, Lost.Num() - 1)];
+		WitnessHome(World, World.FindNpc(Fell)->State.Home, EFactType::Emptied, Fell, 0);
+	}
+	for (const FNpcId Id : Dead)
+	{
+		World.LegendStats.YoungDead += World.FindNpc(Id)->GetAgeYears(World.Now) < 16 ? 1 : 0;   // doit rester a zero
+		KillNpc(World, Id, EChronicleType::Illness);
+	}
+	++World.LegendStats.Drains;
+	World.LegendStats.Emptied += Emptied;
+	World.LegendStats.DrainDead += Dead.Num();
+	World.LegendStats.Drain = FString::Printf(TEXT("jour %d : tous ceux qui prient %s tombent au meme instant. %d personnes videes au village, %d mortes ; travail a %d pour mille pendant %d a %d jours."), Today,
+		*World.LegendBook->Legends[Legend].Key.ToString(), Emptied, Dead.Num(), X.TiredWork, X.TiredMin, X.TiredMax);
+	return Emptied;
+}
+
+bool MasterFall(FSimWorld& World, FName Key)
+{
+	const int32 M = FindMaster(World, Key);
+	if (M == INDEX_NONE || !World.LegendBook->Masters[M].IsActive() || !World.Legends.Masters.IsValidIndex(M) || World.Legends.Masters[M].bFallen) { return false; }
+	World.Legends.Masters[M].bFallen = true;
+	World.Legends.Masters[M].FallDay = LegToday(World);
+	if (!LegendOn(World)) { return true; }
+	// Des recits, de la peur, des fideles qui s'en vont. Le reste attend le combat.
+	int32 Shaken = 0;
+	FNpcId First;
+	TArray<FNpcId> All;
+	for (const FNpcRecord& R : World.Population) { if (LegAdult(World, R)) { All.Add(R.Identity.Id); } }
+	for (const FNpcId Id : All)
+	{
+		const FSimFaith* F = FaithOf(World, *World.FindNpc(Id));
+		const bool bKi = F && PowerOfSchool(World, F->School) == EPowerSource::Ki;
+		AddFeeling(World, Id, EEmotion::Fear, bKi ? 350 : 150, EFeelingCause::MasterFell, 0);
+		if (!First.IsValid() && PersonalityAt(World, *World.FindNpc(Id), EPersonalityAxis::Sociability) >= 20) { First = Id; }
+		if (!bKi) { continue; }
+		++Shaken;
+		DriftFaith(World, Id, -(10 + LegDraw(World, 30, Id.Value, (uint64)M, 20)));
+	}
+	if (First.IsValid()) { WitnessHome(World, World.FindNpc(First)->State.Home, EFactType::SaysMasterFell, First, 0); }
+	World.LegendStats.Fall = FString::Printf(TEXT("jour %d : un grand maitre est tombe (%s). %d croyants du ki ebranles au village."), LegToday(World), *Key.ToString(), Shaken);
+	return true;
+}
+
+void SeedLegends(FSimWorld& World)
+{
+	FSimLegends& L = World.Legends;
+	const FLegendRules& X = World.LegendRules;
+	// L'energie : la meme repartition que si le monde etait vieux. Les parents d'abord : ils sont plus haut dans le tableau.
+	for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		const uint64 Seed = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Legend), R.Identity.Seed);
+		const int32* M = R.Identity.Mother.IsValid() ? World.IndexById.Find(R.Identity.Mother.Value) : nullptr;
+		const int32* D = R.Identity.Father.IsValid() ? World.IndexById.Find(R.Identity.Father.Value) : nullptr;
+		FSimFaith& F = World.Faiths[i];
+		F.Potential = (uint8)(M && D && *M < i && *D < i ? BornPotential(X, World.Faiths[*M].Potential, World.Faiths[*D].Potential, Seed) : SettledPotential(X, Seed));
+		if (F.Faith >= World.FaithRules.BearerFaith && R.GetAgeYears(World.Now) >= 20 && LegDraw(World, 3, R.Identity.Seed, 0) < X.SawAtStart) { F.Flags |= FaithFlag::SawProof; }
+	}
+	L.Prayer.SetNumZeroed(World.LegendBook->Legends.Num());
+	L.DrainDay.SetNumZeroed(World.LegendBook->Legends.Num());
+	L.Masters.SetNum(World.LegendBook->Masters.Num());
+	for (int32 m = 0; m < L.Masters.Num(); ++m)
+	{
+		const FMasterDef& M = World.LegendBook->Masters[m];
+		if (M.IsActive() && M.bCanFall && MasterBornCorrupt(World.WorldSeed, (uint64)m)) { L.Masters[m].bFallen = true; L.Masters[m].FallDay = LegToday(World); }
+	}
+	L.bSeeded = true;
+	LegDevotion(World);
+	LegCountPrayer(World);
+}
+
+void LegendVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!LegendOn(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Legend);
+	FSimLegends& L = World.Legends;
+	if (!L.bSeeded) { SeedLegends(World); }
+	L.Devotion.SetNumZeroed(World.Population.Num());               // les nouveau-nes de la nuit
+	if (L.Drained.Num() > 0) { LegRecover(World); }
+	if (Date.DayOfMonth == 3) { LegExploitsMonth(World); LegBranchesMonth(World); }
+	if (World.LegendBook->Legends.ContainsByPredicate([](const FLegendDef& D) { return D.IsActive(); }))
+	{
+		if (Date.DayOfMonth == 3) { LegDevotion(World); }
+		LegCountPrayer(World);
+		// Un jour au hasard de l'annee, une chance sur deux cents. Sans rapport avec sa force : sinon, l'observer la revelerait.
+		for (int32 k = 0; k < World.LegendBook->Legends.Num(); ++k)
+		{
+			if (!World.LegendBook->Legends[k].IsActive() || LegDraw(World, 24, (uint64)k, (uint64)Date.Year, World.LegendRules.DrainOneIn - 1) != 0) { continue; }
+			if (LegDraw(World, 25, (uint64)k, (uint64)Date.Year, SimCalendar::DaysPerYear - 1) == Date.DayOfYear) { DrainFaithful(World, k); }
+		}
+	}
+	// Un maitre de village a pu etre l'eleve d'un grand : il sait que les « dieux » sont des gens. On ne le croit guere.
+	if (Date.DayOfYear == 40)
+	{
+		const FNpcId Priest = FindClergy(World);
+		const FNpcRecord* R = LegLive(World, Priest);
+		if (R && KiRankOf(World, *R) == 2 && LegDraw(World, 26, Priest.Value, 0) < 200 && World.LegendBook->Masters.ContainsByPredicate([](const FMasterDef& M) { return M.IsActive(); }))
+		{
+			TArray<FNpcId> Friends;
+			FriendsOf(World, Priest, Friends);
+			if (LegLive(World, World.Cult.Pupil)) { Friends.AddUnique(World.Cult.Pupil); }
+			for (const FNpcId N : Friends) { if (LegLive(World, N)) { WitnessFact(World, N, EFactType::GodsAreMen, Priest, 0); } }
+		}
+	}
+}
+
+// =====================================================================
+//  Sauver, verifier, montrer
+// =====================================================================
+void SerializeLegendBlock(FArchive& Ar, FSimWorld& World)
+{
+	// Les fiches s'ecrivent par leur CLE. La vraie force n'est JAMAIS dans une sauvegarde : elle est relue du fichier du serveur.
+	FSimLegends& L = World.Legends;
+	if (Ar.IsLoading()) { L = FSimLegends(); if (!World.LegendBook.IsValid()) { World.LegendBook = LoadDefaultLegends(); } }
+	Ar << L.bSeeded;
+	TArray<FName> Gods, Masters;
+	if (Ar.IsSaving() && World.LegendBook.IsValid() && L.bSeeded)
+	{
+		for (const FLegendDef& D : World.LegendBook->Legends) { Gods.Add(D.Key); }
+		for (const FMasterDef& M : World.LegendBook->Masters) { Masters.Add(M.Key); }
+	}
+	int32 NumGods = Gods.Num(), NumMasters = Masters.Num();
+	Ar << NumGods << NumMasters;
+	if (NumGods < 0 || NumGods > 200 || NumMasters < 0 || NumMasters > 7) { Ar.SetError(); return; }
+	Gods.SetNum(NumGods);
+	Masters.SetNum(NumMasters);
+	uint8 Now[256] = {};
+	if (Ar.IsLoading() && World.LegendBook.IsValid())
+	{
+		L.Prayer.SetNumZeroed(World.LegendBook->Legends.Num());
+		L.DrainDay.SetNumZeroed(World.LegendBook->Legends.Num());
+		L.Masters.SetNum(World.LegendBook->Masters.Num());
+	}
+	for (int32 k = 0; k < NumGods; ++k)
+	{
+		SimArchive::SerializeName(Ar, Gods[k]);
+		int64 Prayer = Ar.IsSaving() ? L.Prayer[k] : 0;
+		int32 Day = Ar.IsSaving() ? L.DrainDay[k] : 0;
+		Ar << Prayer << Day;
+		const int32 At = Ar.IsLoading() ? FindLegend(World, Gods[k]) : INDEX_NONE;
+		if (At != INDEX_NONE) { Now[k + 1] = World.LegendBook->Legends[At].IsActive() ? (uint8)(At + 1) : 0; L.Prayer[At] = Prayer; L.DrainDay[At] = Day; }
+	}
+	for (int32 k = 0; k < NumMasters; ++k)
+	{
+		SimArchive::SerializeName(Ar, Masters[k]);
+		FSimMasterState S = Ar.IsSaving() ? L.Masters[k] : FSimMasterState();
+		Ar << S.bFallen << S.FallDay;
+		const int32 At = Ar.IsLoading() ? FindMaster(World, Masters[k]) : INDEX_NONE;
+		if (At != INDEX_NONE) { L.Masters[At] = S; }
+	}
+	Ar << L.Devotion;
+	if (Ar.IsLoading()) { for (uint8& D : L.Devotion) { D = Now[D]; } }   // une fiche retiree ou videe : on ne le prie plus
+	auto Count = [&Ar](int32 Num) { Ar << Num; if (Num < 0 || Num > 1000000) { Ar.SetError(); Num = 0; } return Num; };
+	L.Drained.SetNum(Count(L.Drained.Num()));
+	for (FSimDrained& D : L.Drained) { Ar << D.Npc; Ar << D.Day; Ar << D.Before; Ar << D.WorkDays; }
+	L.Exploits.SetNum(Count(L.Exploits.Num()));
+	for (FSimExploit& E : L.Exploits) { Ar << E.Hero; Ar << E.Day; Ar << E.Kind; Ar << E.bTried; }
+	L.Branches.SetNum(Count(L.Branches.Num()));
+	for (FSimBranch& B : L.Branches)
+	{
+		FName School = Ar.IsSaving() && SchoolDef(World, B.Base) ? SchoolDef(World, B.Base)->Id : NAME_None;
+		Ar << B.Group; Ar << B.Hero; Ar << B.Preacher; Ar << B.BornDay; Ar << B.EndDay; Ar << B.Most; Ar << B.Dropped; Ar << B.Added; Ar << B.Kind; Ar << B.Mood;
+		SimArchive::SerializeName(Ar, School);
+		if (Ar.IsLoading()) { B.Base = SchoolByName(World, School); }
+	}
+}
+
+bool ValidateLegends(const FSimWorld& World, FString& OutError)
+{
+	const FSimLegends& L = World.Legends;
+	if (!L.bSeeded) { return true; }
+	const int32 Gods = World.LegendBook.IsValid() ? World.LegendBook->Legends.Num() : 0;
+	if (L.Prayer.Num() != Gods || L.DrainDay.Num() != Gods || L.Devotion.Num() > World.Population.Num()) { OutError = TEXT("Legendes : un tableau n'a pas la bonne taille"); return false; }
+	for (int32 i = 0; i < L.Devotion.Num(); ++i)
+	{
+		if (L.Devotion[i] == 0) { continue; }
+		if (L.Devotion[i] > Gods || !World.LegendBook->Legends[L.Devotion[i] - 1].IsActive()) { OutError = FString::Printf(TEXT("%u prie une fiche vide"), World.Population[i].Identity.Id.Value); return false; }
+	}
+	for (int32 k = 0; k < L.Drained.Num(); ++k)
+	{
+		if ((k > 0 && L.Drained[k - 1].Npc.Value >= L.Drained[k].Npc.Value) || L.Drained[k].Before > 100) { OutError = TEXT("Legendes : les vides ne sont pas tries"); return false; }
+	}
+	for (const FSimBranch& B : L.Branches)
+	{
+		if ((B.Dropped == 0 && B.Added == 0) || B.Dropped >= (uint8)ETaboo::Count || B.Added >= (uint8)ETaboo::Count || (B.EndDay != 0 && B.EndDay < B.BornDay)) { OutError = FString::Printf(TEXT("Branche %u : elle ne change rien, ou ses jours sont faux"), B.Group); return false; }
+	}
+	if (World.LegendStats.YoungDead > 0) { OutError = TEXT("Un moins de 16 ans est mort vide de son energie"); return false; }
+	return true;
+}
+
+FString DescribeLegends(const FSimWorld& World)
+{
+	const FLegendStats& S = World.LegendStats;
+	int32 Living = 0, Sum = 0, High = 0, Top = 0, Bearers = 0, ByPower[(int32)EPowerSource::Count] = {}, Active = 0, Pray = 0, Alive = 0;
+	for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
+	{
+		if (!IsSimulatedNpc(World.Population[i])) { continue; }
+		const FSimFaith& F = World.Faiths[i];
+		++Living;
+		Sum += F.Potential;
+		High += F.Potential >= 60 ? 1 : 0;
+		Top = FMath::Max(Top, (int32)F.Potential);
+		if (F.Has(FaithFlag::Bearer)) { ++Bearers; ++ByPower[(int32)PowerOfSchool(World, F.School)]; }
+		Pray += World.Legends.Devotion.IsValidIndex(i) && World.Legends.Devotion[i] != 0 ? 1 : 0;
+	}
+	if (World.LegendBook.IsValid()) { for (const FLegendDef& L : World.LegendBook->Legends) { Active += L.IsActive() ? 1 : 0; } }
+	for (const FSimBranch& B : World.Legends.Branches) { Alive += B.EndDay == 0 ? 1 : 0; }
+	FString Text = FString::Printf(TEXT("Legendes : energie moyenne %d, %d au-dessus de 60, la plus haute %d ; %d porteurs (ki %d, mana %d, fruits %d) sur %d habitants. %d fiches remplies, %d personnes en prient une."),
+		Living > 0 ? Sum / Living : 0, High, Top, Bearers, ByPower[(int32)EPowerSource::Ki], ByPower[(int32)EPowerSource::Mana], ByPower[(int32)EPowerSource::Fruit], Living, Active, Pray);
+	Text += FString::Printf(TEXT("\n  Exploits : %d du feu, %d contre une bande, %d en nourrissant, %d en survivant. Branches : %d nees, %d vivantes, %d finies, %d preches sans suite. Signes d'un heros : %d ; ses combats : %d."),
+		S.Exploits[1], S.Exploits[2], S.Exploits[3], S.Exploits[4], S.Born, Alive, S.Ended, S.Failed, S.HeroSigns, S.HeroFights);
+	for (const FString* Story : { &S.Birth, &S.End, &S.Drain, &S.Fall }) { if (!Story->IsEmpty()) { Text += TEXT("\n  ") + *Story; } }
+	return Text;
+}
+
+FString DescribeLegend(const FSimWorld& World, FName Key)
+{
+	if (const int32 L = FindLegend(World, Key); L != INDEX_NONE)
+	{
+		const FLegendDef& D = World.LegendBook->Legends[L];
+		if (!D.IsActive()) { return FString::Printf(TEXT("%s : fiche vide. Personne ne le prie."), *Key.ToString()); }
+		int32 Faithful = 0;
+		for (const uint8 V : World.Legends.Devotion) { Faithful += V == L + 1 ? 1 : 0; }
+		return FString::Printf(TEXT("%s, %s. Domaine : %s. On raconte : %s. On le dit a : %s. Symbole : %s. %d fideles au village."), *D.Name, *PowerName(D.Power), *D.Domain, *D.Story, *D.Place, *D.Symbol, Faithful);
+	}
+	if (const int32 M = FindMaster(World, Key); M != INDEX_NONE)
+	{
+		const FMasterDef& D = World.LegendBook->Masters[M];
+		if (!D.IsActive()) { return FString::Printf(TEXT("%s : place vide."), *Key.ToString()); }
+		const bool bFallen = World.Legends.Masters.IsValidIndex(M) && World.Legends.Masters[M].bFallen;
+		return FString::Printf(TEXT("%s, grand maitre du ki.%s"), *D.Name, bFallen ? TEXT(" Il est tombe.") : TEXT(""));
+	}
+	return FString::Printf(TEXT("%s : cle inconnue."), *Key.ToString());
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimLegendTruth.cpp` (nouveau fichier)

Lire le fichier secret et refuser un ordre faux, sans jamais écrire une valeur.

```diff
--- avant
+++ apres
@@ -0,0 +1,75 @@
+#include "Sim/SimLegendTruth.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimLegend.h"
+#include "Dom/JsonObject.h"
+#include "Misc/FileHelper.h"
+#include "Misc/Paths.h"
+#include "Serialization/JsonReader.h"
+#include "Serialization/JsonSerializer.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogSimLegendTruth, Log, All);
+
+// Phase 11D. Noms prefixes "Tru". Aucun UE_LOG de ce fichier ne prend un nombre.
+bool ParseLegendTruth(const FString& Json, const FSimWorld& World, FLegendTruth& Out, TArray<FString>& OutErrors)
+{
+	const int32 Before = OutErrors.Num();
+	TSharedPtr<FJsonObject> Root;
+	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
+	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { OutErrors.Add(TEXT("LegendSecrets.json : JSON illisible")); return false; }
+	if (!World.LegendBook.IsValid()) { return false; }
+	auto Read = [&OutErrors, &Out, &Root](const TCHAR* Table, FName Key, int64 Min, int64 Max)
+	{
+		const TSharedPtr<FJsonObject>* Rows = nullptr;
+		double V = 0;
+		if (!Root->TryGetObjectField(Table, Rows) || !(*Rows)->TryGetNumberField(Key.ToString(), V) || V == 0) { return; }   // vide ou 0 : pas encore remplie
+		if (V != FMath::FloorToDouble(V) || V < (double)Min || V > (double)Max) { OutErrors.Add(FString::Printf(TEXT("LegendSecrets.json : la force de '%s' est hors des bornes"), *Key.ToString())); return; }
+		Out.Own.Add(Key, (int64)V);
+	};
+	for (const FLegendDef& L : World.LegendBook->Legends) { Read(TEXT("Legends"), L.Key, LegendLimits::GodMin, LegendLimits::GodMax); }
+	const FMasterDef* First = nullptr;
+	for (const FMasterDef& M : World.LegendBook->Masters)
+	{
+		Read(TEXT("Masters"), M.Key, LegendLimits::MasterMin, 1000000000);
+		if (M.Rank == 1) { First = &M; }
+	}
+	// Le premier est strictement au-dessus de tous. On dit QUI casse l'ordre, jamais de combien.
+	if (const int64* Top = First ? Out.Own.Find(First->Key) : nullptr)
+	{
+		for (const FMasterDef& M : World.LegendBook->Masters)
+		{
+			const int64* Its = M.Rank != 1 ? Out.Own.Find(M.Key) : nullptr;
+			if (Its && *Its >= *Top) { OutErrors.Add(FString::Printf(TEXT("LegendSecrets.json : '%s' ne peut pas egaler le premier des grands maitres"), *M.Key.ToString())); }
+		}
+	}
+	return OutErrors.Num() == Before;
+}
+
+void LoadLegendTruth(FSimWorld& World)
+{
+	World.LegendTruth.Reset();
+	FString Text;
+	const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("SimServer"), TEXT("LegendSecrets.json"));
+	if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToString(Text, *Path)) { return; }
+	const TSharedPtr<FLegendTruth> Truth = MakeShared<FLegendTruth>();
+	TArray<FString> Errors;
+	if (!ParseLegendTruth(Text, World, *Truth, Errors))
+	{
+		for (const FString& E : Errors) { UE_LOG(LogSimLegendTruth, Error, TEXT("%s"), *E); }
+		return;                                                     // une fiche fausse : aucune valeur, plutot qu'un ordre du monde casse
+	}
+	World.LegendTruth = Truth;
+}
+
+int64 LegendForce(const FSimWorld& World, FName Key)
+{
+	const int64* Own = World.LegendTruth.IsValid() ? World.LegendTruth->Own.Find(Key) : nullptr;
+	if (!Own) { return -1; }
+	const int32 God = FindLegend(World, Key);
+	return *Own + (God != INDEX_NONE ? PrayerForce(LegendPrayer(World, God)) : 0);   // un grand maitre ne prend RIEN a personne
+}
+
+FString AdminLegendForce(const FSimWorld& World, FName Key)
+{
+	const int64 Force = LegendForce(World, Key);
+	return Force < 0 ? FString(TEXT("force non remplie dans LegendSecrets.json")) : FString::Printf(TEXT("force %lld"), (long long)Force);
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimLegendTruth.h` (nouveau fichier)

La vraie force. En-tête privé : deux fichiers seulement ont le droit de l'inclure.

```diff
--- avant
+++ apres
@@ -0,0 +1,29 @@
+#pragma once
+
+#include "CoreMinimal.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  LA VRAIE PUISSANCE DES « DIEUX » ET DES GRANDS MAITRES (phase 11D, 18.3)
+//
+//  Personne ne la connait avant de les affronter. Cet en-tete est donc PRIVE au module, et quatre fichiers seulement ont le droit de l'inclure :
+//  SimLegendTruth.cpp, SimLegend.cpp (il pose le pointeur, sans rien lire), et les essais. VoxelSim.Legend.SecretKept le verifie.
+//  Rien ici ne doit atteindre : le reseau, un journal, une fiche, une sauvegarde, une demande au modele de langage, un recit.
+//  Aucune REGLE de la simulation ne la lit non plus : si le monde changeait avec elle, l'observer la revelerait.
+// =====================================================================
+struct FLegendTruth
+{
+	TMap<FName, int64> Own;                  // par cle, « dieux » et grands maitres. Recherche seulement
+};
+
+namespace LegendLimits
+{
+	constexpr int64 GodMin = 2000, GodMax = 8000;
+	constexpr int64 MasterMin = 20000;       // au-dessus du plus fort « dieu » possible : 8 000 + 5 000
+}
+
+/** Lit Content/SimServer/LegendSecrets.json. Absent : aucune valeur, et le jeu marche. Les messages d'erreur ne contiennent JAMAIS une valeur. */
+bool ParseLegendTruth(const FString& Json, const FSimWorld& World, FLegendTruth& Out, TArray<FString>& OutErrors);
+/** La force d'un « dieu », avec ce que lui donnent ses fideles ; celle d'un grand maitre, seule. -1 : non remplie. */
+int64 LegendForce(const FSimWorld& World, FName Key);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp` (modifié)

Son nom.

```diff
--- avant
+++ apres
@@ -380,5 +380,5 @@
 	static const TCHAR* Names[] = { TEXT("Atelier"), TEXT("Champ"), TEXT("Aider"), TEXT("Cuisiner"), TEXT("Porter"), TEXT("Dormir"),
 		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir"), TEXT("Cimetiere"), TEXT("Boire"), TEXT("Dispute"),
-		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole"), TEXT("Ceremonie"), TEXT("Assemblee") };
+		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole"), TEXT("Ceremonie"), TEXT("Assemblee"), TEXT("Fete") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EActivityOption::Count, "un nom par option");
 	return (int32)Option < (int32)EActivityOption::Count ? Names[(int32)Option] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimOutlaw.cpp` (modifié)

Ramener un tueur aussi.

```diff
--- avant
+++ apres
@@ -150,4 +150,5 @@
 		++S.Caught;
 		OutReturn(World, Npc, true);
+		if (bKilled) { NoteExploit(World, Man, EExploit::BeatBand); }   // phase 11D : il a ramene un tueur
 		if (bKilled && IsAllowedTarget(World, Man, Npc, EViolenceKind::Execute)) { KillNpc(World, Npc, EChronicleType::Execution); }
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimRealm.cpp` (modifié)

Le messager lit la loi à neuf heures : les liens tombent à neuf heures.

```diff
--- avant
+++ apres
@@ -94,4 +94,5 @@
 		ApplyCountry(World);
 		ApplyFaithRules(World);
+		BondageLawChanged(World);                                  // le messager arrive en plein jour : personne n'attend la nuit pour etre libre
 		++World.RealmStats.LawsHere;
 		World.RealmStats.Law = LawText(World, L);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimService.cpp` (modifié)

Nourrir les autres pendant une disette aussi.

```diff
--- avant
+++ apres
@@ -196,4 +196,5 @@
 	Weight = FMath::Clamp(Weight, 0, 100);
 	if (!ServicesOn(World) || !Owner.IsValid() || !Helper.IsValid() || Owner == Helper || Weight == 0) { return; }
+	if (Kind == EServiceKind::Food && World.Legends.bSeeded && GrainPlenty(World) < World.FeastRules.DearthBelow) { NoteExploit(World, Helper, EExploit::FedTheHungry); }   // phase 11D : il partage quand personne n'a rien
 	const FServiceRules& Rules = World.Service;
 	const int32 Today = ServToday(World);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp` (modifié)

Son nom.

```diff
--- avant
+++ apres
@@ -94,4 +94,5 @@
 		case EOpinionReason::Blamed:        return TEXT("Blamed");
 		case EOpinionReason::Sermon:        return TEXT("Sermon");
+		case EOpinionReason::Feast:         return TEXT("Feast");
 		case EOpinionReason::Count:         break;
 		}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSociety.cpp` (modifié)

Une branche vit selon ses propres règles : la 11C n'y touche pas.

```diff
--- avant
+++ apres
@@ -306,5 +306,5 @@
 	{
 		const FSimGroup* G = FindGroup(World, M.Group);
-		if (!G || G->Kind == (uint8)EGroupKind::Band || G->Kind == (uint8)EGroupKind::Adventurers) { continue; }
+		if (!G || G->Kind == (uint8)EGroupKind::Band || G->Kind == (uint8)EGroupKind::Adventurers || G->Kind == (uint8)EGroupKind::Branch) { continue; }
 		if (G->Kind == (uint8)EGroupKind::Secret && GetOpinion(World, A, B, World.Now) < 40) { continue; }
 		const uint32 Id = G->Id;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTalk.cpp` (modifié)

Leur importance et leur secret.

```diff
--- avant
+++ apres
@@ -73,4 +73,10 @@
 		{ TEXT("a fonde un groupe"),          0,  100,  350,   365, ESimValue::Count,  false, false, false },
 		{ TEXT("est d'une societe secrete"),  0, 1000,    0,  3650, ESimValue::Count,  false, false, false },
+		{ TEXT("a fait un exploit"),         25,    0,  950,  7300, ESimValue::Count,  false, false, false },
+		{ TEXT("dit que les dieux sont des gens"), -6, 300, 500, 1095, ESimValue::Faith, false, false, false },
+		{ TEXT("a gagne un concours"),        8,    0,  600,  1095, ESimValue::Count,  false, false, false },
+		{ TEXT("a festoye en pleine disette"), -15, 100, 650,  1095, ESimValue::Count, false, false, false },
+		{ TEXT("est tombe sans raison"),      0,    0,  700,   365, ESimValue::Count,  false, false, false },
+		{ TEXT("annonce la chute d'un grand maitre"), 0, 100, 850, 1825, ESimValue::Count, false, false, false },
 	};
 	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

Aller à la fête est un choix parmi d'autres.

```diff
--- avant
+++ apres
@@ -310,4 +310,5 @@
 	if (bFaith && !IsBedridden(World, R.Identity.Id)) { AddFaithOptions(World, R, Options); }
 	if (World.Assembly.Day != 0) { AddAssemblyOptions(World, R, Options); }   // phase 11C
+	if (World.Feasts.Tonight.Day != 0 && !IsBedridden(World, R.Identity.Id)) { AddFeastOptions(World, R, Options); }   // phase 11D
 
 	// --- Ne rien faire : le plancher ---
@@ -330,5 +331,5 @@
 				|| O.Option == EActivityOption::Cook || O.Option == EActivityOption::Carry || O.Option == EActivityOption::Trade
 				|| O.Option == EActivityOption::HireWait || O.Option == EActivityOption::Serve || O.Option == EActivityOption::School || O.Option == EActivityOption::Ceremony
-				|| O.Option == EActivityOption::Assembly;
+				|| O.Option == EActivityOption::Assembly || O.Option == EActivityOption::Feast;
 		});
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

La sauvegarde version 25. Une naissance peut être fêtée.

```diff
--- avant
+++ apres
@@ -49,4 +49,5 @@
 		SimWorldRealm = 23,                                   // + les pays, les lois, les cours
 		SimWorldSociety = 24,                                 // + les groupes, l'assemblee, les rangs, la servitude
+		SimWorldLegend = 25,                                  // + l'energie, les legendes, les branches, les fetes. Jamais la vraie force
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -332,4 +333,5 @@
 		TalkOnBirth(W, Id, MotherId, FatherId);                    // phase 8 : la nouvelle
 		FamilyAfterBirth(W, Id);                                   // phase 8 : filiation, risque de la mere
+		AskFeast(W, EFeast::Birth, Id);                            // phase 11D
 	}
 
@@ -419,4 +421,7 @@
 	World.RealmRules = Config.Realm;
 	World.Society = Config.Society;
+	World.LegendRules = Config.Legend;
+	World.FeastRules = Config.Feast;
+	World.LegendBook = Config.Legends.IsValid() ? Config.Legends : LoadDefaultLegends();
 	if (!Config.Country.IsNone()) { World.Country = Config.Country; }
 	World.Schools = Config.Schools;
@@ -585,4 +590,5 @@
 	TalkOnMarriage(W, SeekerId, PartnerId);
 	FaithOnMarriage(W, SeekerId, PartnerId);                   // phase 11A : le moins croyant y pense
+	AskFeast(W, EFeast::Wedding, SeekerId);                    // phase 11D
 	ConflictOnMarriage(W, SeekerId, PartnerId);                // phase 9 : celui qui aimait l'un des deux
 }
@@ -664,4 +670,5 @@
 		case ESimEventType::LawArrives:      ExecuteLawArrives(World);                  break;
 		case ESimEventType::Assembly:        ExecuteAssembly(World);                    break;
+		case ESimEventType::Feast:           ExecuteFeast(World);                       break;
 		case ESimEventType::Brawl:           ExecuteBrawl(World, Event.Primary, Event.Secondary, FLocationId()); break;
 		default:                             checkNoEntry();                            break;
@@ -1070,4 +1077,8 @@
 	if (Version >= SimWorldSociety) { SerializeSocietyBlock(Ar, World); }
 	else if (Ar.IsLoading()) { SyncBands(World); }                // les groupes d'aventuriers viennent d'etre relus avec la version 20
+
+	// --- Version 25 : la phase 11D. Plus ancien : chacun recoit son energie la nuit prochaine. ---
+	if (Version >= SimWorldLegend) { SerializeLegendBlock(Ar, World); SerializeFeasts(Ar, World); }
+	else if (Ar.IsLoading()) { World.Legends = FSimLegends(); World.Feasts = FSimFeasts(); if (!World.LegendBook.IsValid()) { World.LegendBook = LoadDefaultLegends(); } }
 
 	if (Ar.IsLoading() && !Ar.IsError())
```

### `Source/VoxelAISimulationModule/Private/Test/SimDealTest.cpp` (modifié)

L'essai des commandes prenait le premier vendeur de chaussures venu ; c'était parfois un simple revendeur. Il cherche maintenant un vrai cordonnier, et vérifie qu'un revendeur refuse la commande.

```diff
--- avant
+++ apres
@@ -178,7 +178,22 @@
 	// Un artisan qui fait des chaussures, et n'en a plus.
 	int32 Seller = INDEX_NONE;
+	int32 Reseller = INDEX_NONE;                                            // il en vend, mais n'en fait pas
 	for (int32 i = 0; i < World.Sellers.Num(); ++i)
 	{
-		if (World.Sellers[i].Good == World.Eco.LackGood[1] && World.Sellers[i].Place != World.Eco.Hall) { Seller = i; break; }
+		const FGoodIndex Shoes = World.Eco.LackGood[1];
+		if (World.Sellers[i].Good != Shoes || World.Sellers[i].Place == World.Eco.Hall) { continue; }
+		const FSimLocation* L = FindLocation(World, World.Sellers[i].Place);
+		const FSimJobDef* Job = L && L->Job.IsValid() ? FindJob(World, L->Job) : nullptr;
+		const bool bMakes = Job && Job->CatalogJobIndex.IsValid() && World.Catalog->Job(Job->CatalogJobIndex).Recipes.ContainsByPredicate([&World, Shoes](FRecipeIndex RI)
+		{
+			return World.Catalog->Recipe(RI).Outputs.ContainsByPredicate([Shoes](const FSimQuantity& Q) { return Q.Good == Shoes; });
+		});
+		int32& Found = bMakes ? Seller : Reseller;
+		if (Found == INDEX_NONE) { Found = i; }
+	}
+	if (Reseller != INDEX_NONE)
+	{
+		const FNpcId Id = DeaHeads(World, 1)[0];
+		TestFalse(TEXT("on ne commande pas a qui revend sans savoir faire"), PlaceOrder(World, *SimStock::Find(World, DeaHome(World, Id)), *World.FindNpc(Id), Reseller, 1, 700));
 	}
 	if (!TestTrue(TEXT("un cordonnier"), Seller != INDEX_NONE)) { return false; }
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

La vieille sauvegarde reçoit les nouveaux blocs.

```diff
--- avant
+++ apres
@@ -761,4 +761,6 @@
 		SerializeRealmBlock(Writer, P6);                          // la 11B
 		SerializeSocietyBlock(Writer, P6);                        // la 11C
+		SerializeLegendBlock(Writer, P6);                         // la 11D
+		SerializeFeasts(Writer, P6);
 		Bytes.SetNum(Bytes.Num() - Tail.Num());
 	}
```

### `Source/VoxelAISimulationModule/Private/Test/SimLegendTest.cpp` (nouveau fichier)

Les essais de la 11D, dont un village vidé en pleine moisson.

```diff
--- avant
+++ apres
@@ -0,0 +1,501 @@
+#include "Misc/AutomationTest.h"
+#include "HAL/FileManager.h"
+#include "Misc/FileHelper.h"
+#include "Misc/Paths.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimLegendTruth.h"
+#include "Sim/SimTown.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 11D : l'energie, les legendes et leur secret, une religion qui nait, les fetes. Noms prefixes "LgdTest".
+namespace
+{
+	/** Les vraies tables, avec des fiches d'ESSAI remplies. Les vraies restent a l'utilisateur. */
+	TSharedPtr<const FLegendBook> LgdTestBook(int32 Filled)
+	{
+		const TSharedPtr<FLegendBook> Book = MakeShared<FLegendBook>(*LoadDefaultLegends());
+		for (int32 k = 0; k < Filled && k < Book->Legends.Num(); ++k)
+		{
+			Book->Legends[k].Name = FString::Printf(TEXT("Essai %d"), k + 1);
+			Book->Legends[k].Power = (EPowerSource)(1 + k % ((int32)EPowerSource::Count - 1));
+		}
+		return Book;
+	}
+
+	void LgdTestWorld(FSimWorld& World, uint64 Seed, int32 Households, int32 Filled, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
+		Config.Realm.bCourts = false;                              // ces essais parlent du village
+		Config.Legends = LgdTestBook(Filled);
+		if (Tune) { Tune(Config); }
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	void LgdTestDays(FSimWorld& World, int32 Days) { AdvanceSimTo(World, World.Now + (FSimTime)Days * SimTime::Day); }
+	void LgdTestSave(const FSimWorld& World, TArray<uint8>& Out) { Out.Reset(); FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); }
+	bool LgdTestOk(FAutomationTestBase& T, const FSimWorld& World)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		return T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
+	}
+	bool LgdTestHas(const TArray<uint8>& Bytes, const void* What, int32 Size)
+	{
+		for (int32 i = 0; i + Size <= Bytes.Num(); ++i) { if (FMemory::Memcmp(Bytes.GetData() + i, What, Size) == 0) { return true; } }
+		return false;
+	}
+	TSharedPtr<FLegendTruth> LgdTestTruth(TArray<TPair<const TCHAR*, int64>> Rows)
+	{
+		TSharedPtr<FLegendTruth> T = MakeShared<FLegendTruth>();
+		for (const TPair<const TCHAR*, int64>& R : Rows) { T->Own.Add(FName(R.Key), R.Value); }
+		return T;
+	}
+}
+
+#define LGD_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Legend." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+
+LGD_TEST(FLgdTestOff, "OffIsPhase11C")
+bool FLgdTestOff::RunTest(const FString&)
+{
+	FSimWorld World;
+	LgdTestWorld(World, 6101, 40, 3, [](FSimWorldConfig& C) { C.Legend.bEnabled = false; });
+	LgdTestDays(World, 200);
+	TestFalse(TEXT("rien n'est seme"), World.Legends.bSeeded);
+	TestEqual(TEXT("aucune fete"), World.Feasts.LastDay, 0);
+	TestEqual(TEXT("aucun exploit"), World.Legends.Exploits.Num(), 0);
+	return LgdTestOk(*this, World);
+}
+
+// Le don : sans lui, aucun porteur ne naitrait jamais. Soixante mille personnes, douze generations.
+LGD_TEST(FLgdTestPotential, "PotentialKeepsItsShape")
+bool FLgdTestPotential::RunTest(const FString&)
+{
+	const FLegendRules X;
+	constexpr int32 N = 60000;
+	TArray<int32> P, Next;
+	P.Init(30, N);
+	Next.SetNum(N);
+	for (int32 g = 0; g < 12; ++g)
+	{
+		FSimRandom Rng(SimSeed::Combine(77, (uint64)g));
+		for (int32 i = 0; i < N; ++i) { Next[i] = BornPotential(X, P[(int32)Rng.RangeInt(0, N - 1)], P[(int32)Rng.RangeInt(0, N - 1)], SimSeed::Combine((uint64)g + 1, (uint64)i)); }
+		Swap(P, Next);
+	}
+	auto Measure = [this](const TArray<int32>& V, const TCHAR* Label)
+	{
+		int64 Sum = 0;
+		int32 High = 0, Higher = 0, Top = 0;
+		for (const int32 p : V) { Sum += p; High += p >= 60; Higher += p >= 80; Top += p >= 95; }
+		const int32 Num = V.Num();
+		AddInfo(FString::Printf(TEXT("%s : moyenne %.1f ; 60 et plus %.1f pour mille ; 80 et plus %.2f ; 95 et plus %.2f"), Label, (double)Sum / Num, High * 1000.0 / Num, Higher * 1000.0 / Num, Top * 1000.0 / Num));
+		TestTrue(TEXT("moyenne pres de 34"), Sum / Num >= 32 && Sum / Num <= 37);
+		TestTrue(TEXT("60 et plus : de 20 a 40 pour mille"), High * 1000 / Num >= 20 && High * 1000 / Num <= 40);
+		TestTrue(TEXT("80 et plus : rares, mais il y en a"), Higher > 0 && Higher * 1000 / Num <= 5);
+	};
+	Measure(P, TEXT("apres douze generations"));
+	TArray<int32> Settled;
+	for (int32 i = 0; i < N; ++i) { Settled.Add(SettledPotential(X, SimSeed::Combine(9, (uint64)i))); }
+	Measure(Settled, TEXT("au depart du monde"));
+	return true;
+}
+
+LGD_TEST(FLgdTestCube, "PrayerIsACubeRoot")
+bool FLgdTestCube::RunTest(const FString&)
+{
+	for (const int64 V : { (int64)0, (int64)1, (int64)7, (int64)8, (int64)26, (int64)27, (int64)999999, (int64)1000000, (int64)1497193984, MAX_int64 })
+	{
+		const int64 R = IntegerCubeRoot(V);
+		TestTrue(FString::Printf(TEXT("racine de %lld = %lld"), (long long)V, (long long)R), R >= 0 && (R == 0 ? V < 1 : R * R <= V / R) && (R >= 2097151 || (R + 1) * (R + 1) * (R + 1) > V));
+	}
+	TestEqual(TEXT("la borne"), IntegerCubeRoot(MAX_int64), (int64)2097151);
+	const TPair<int64, int64> Table[] = { { 300, 64 }, { 5000, 168 }, { 100000, 456 }, { 1000000, 984 }, { 100000000, 4576 } };
+	for (const TPair<int64, int64>& T : Table) { TestEqual(FString::Printf(TEXT("%lld fideles"), (long long)T.Key), PrayerForce(T.Key * 1498 / 100), T.Value); }
+	TestEqual(TEXT("jamais plus de cinq mille"), PrayerForce(MAX_int64), (int64)5000);
+	return true;
+}
+
+// BLOQUANT. La vraie force n'est nulle part ou un joueur pourrait la lire, et rien dans le monde ne change avec elle.
+LGD_TEST(FLgdTestSecret, "SecretKept")
+bool FLgdTestSecret::RunTest(const FString&)
+{
+	// 1) Deux mondes, les forces echangees : vingt ans plus tard, les memes octets.
+	TArray<uint8> Bytes[2];
+	const int64 Mark = 7654321;
+	for (int32 w = 0; w < 2; ++w)
+	{
+		FSimWorld World;
+		LgdTestWorld(World, 6103, 30, 3, [](FSimWorldConfig& C) { C.Legend.DrainOneIn = 5; });   // on les voit agir
+		World.LegendTruth = LgdTestTruth({ { TEXT("Legend1"), w == 0 ? 2000 : 8000 }, { TEXT("Legend2"), w == 0 ? 8000 : 2000 }, { TEXT("Legend3"), Mark }, { TEXT("Master1"), Mark } });
+		LgdTestDays(World, 20 * 365);
+		LgdTestSave(World, Bytes[w]);
+		if (w == 1) { continue; }
+		TestTrue(TEXT("ils ont agi"), World.LegendStats.Drains > 0);
+		const FString All = DescribeLegends(World) + DescribeLegend(World, TEXT("Legend3")) + DescribeLegend(World, TEXT("Master1")) + DescribeFaith(World) + DescribeFeasts(World) + DescribeSociety(World)
+			+ FormatFaithSheet(World, World.Population[0].Identity.Id);
+		TestFalse(TEXT("aucun texte ne la porte"), All.Contains(TEXT("7654321")) || All.Contains(TEXT("7 654 321")));
+		const int32 Short = (int32)Mark;
+		TestFalse(TEXT("la sauvegarde ne la porte pas"), LgdTestHas(Bytes[w], &Short, sizeof(Short)));
+		TestTrue(TEXT("la commande de l'administrateur, elle, la connait"), AdminLegendForce(World, TEXT("Master1")).Contains(TEXT("7654321")));
+	}
+	TestTrue(TEXT("forces echangees : le monde est identique"), Bytes[0] == Bytes[1]);
+
+	// 2) Qui a le droit de la lire. Une liste, tenue par cet essai.
+	TArray<FString> Files;
+	const FString Root = FPaths::Combine(FPaths::ProjectDir(), TEXT("Source"));
+	IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.*"), true, false);
+	const TSet<FString> MayInclude = { TEXT("SimLegendTruth.cpp"), TEXT("SimLegendTest.cpp") };
+	const TSet<FString> MayName = { TEXT("SimLegendTruth.h"), TEXT("SimLegendTruth.cpp"), TEXT("SimLegend.h"), TEXT("SimLegend.cpp"), TEXT("SimWorld.h"), TEXT("SimLegendTest.cpp"), TEXT("NpcTradeCommands.cpp") };
+	int32 Seen = 0;
+	for (const FString& F : Files)
+	{
+		const FString Ext = FPaths::GetExtension(F);
+		FString Text;
+		if ((Ext != TEXT("h") && Ext != TEXT("cpp") && Ext != TEXT("cs")) || !FFileHelper::LoadFileToString(Text, *F)) { continue; }
+		++Seen;
+		const FString Name = FPaths::GetCleanFilename(F);
+		if (Text.Contains(TEXT("#include \"Sim/SimLegendTruth.h\""))) { TestTrue(FString::Printf(TEXT("%s n'a pas le droit d'inclure la vraie force"), *Name), MayInclude.Contains(Name)); }
+		if (Text.Contains(TEXT("LegendTruth")) || Text.Contains(TEXT("AdminLegendForce"))) { TestTrue(FString::Printf(TEXT("%s n'a pas le droit de nommer la vraie force"), *Name), MayName.Contains(Name)); }
+	}
+	TestTrue(TEXT("les sources ont ete lues"), Seen > 100);
+
+	// 3) Le paquet : seuls les dossiers nommes partent chez le joueur, et celui du serveur n'en est pas.
+	FString Ini;
+	if (TestTrue(TEXT("lire DefaultGame.ini"), FFileHelper::LoadFileToString(Ini, *FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("DefaultGame.ini")))))
+	{
+		TestFalse(TEXT("SimServer n'est pas empaquete"), Ini.Contains(TEXT("SimServer")));
+		TestTrue(TEXT("les tables publiques le sont"), Ini.Contains(TEXT("SimCatalog")));
+	}
+	return true;
+}
+
+LGD_TEST(FLgdTestOrder, "MasterAboveGods")
+bool FLgdTestOrder::RunTest(const FString&)
+{
+	FSimWorld World;
+	World.LegendBook = LoadDefaultLegends();
+	TestTrue(TEXT("le plus fort dieu possible reste sous le plus faible grand maitre"), LegendLimits::GodMax + PrayerForce(MAX_int64) < LegendLimits::MasterMin);
+	auto Try = [&World](const TCHAR* Json, TArray<FString>& Errors) { FLegendTruth T; Errors.Reset(); return ParseLegendTruth(Json, World, T, Errors); };
+	TArray<FString> E;
+	TestTrue(TEXT("un ordre juste"), Try(TEXT("{\"Legends\":{\"Legend1\":7999},\"Masters\":{\"Master1\":31234,\"Master2\":24567,\"Master3\":24567}}"), E));
+	TestTrue(TEXT("rien de rempli"), Try(TEXT("{\"Legends\":{\"Legend1\":0},\"Masters\":{}}"), E));
+	for (const TCHAR* Bad : { TEXT("{\"Legends\":{\"Legend1\":8123}}"), TEXT("{\"Masters\":{\"Master2\":19876}}"), TEXT("{\"Masters\":{\"Master1\":31234,\"Master2\":31234}}"), TEXT("{\"Masters\":{\"Master1\":31234,\"Master3\":45678}}") })
+	{
+		TestFalse(TEXT("refuse"), Try(Bad, E));
+		TestTrue(TEXT("et dit pourquoi"), E.Num() > 0);
+		for (const FString& M : E) { for (const TCHAR* V : { TEXT("8123"), TEXT("19876"), TEXT("31234"), TEXT("45678") }) { TestFalse(TEXT("sans jamais ecrire une valeur"), M.Contains(V)); } }
+	}
+	return true;
+}
+
+LGD_TEST(FLgdTestNoFaith, "MastersTakeNoFaith")
+bool FLgdTestNoFaith::RunTest(const FString&)
+{
+	FSimWorld World;
+	LgdTestWorld(World, 6107, 60, 3, [](FSimWorldConfig& C) { C.Faith.ForcedSchool = TEXT("KiHarmony"); });
+	LgdTestDays(World, 3);
+	World.LegendTruth = LgdTestTruth({ { TEXT("Legend1"), 3000 }, { TEXT("Master1"), 30000 } });
+	TestTrue(TEXT("un « dieu » du ki est prie ici"), LegendPrayer(World, 0) > 0);
+	TestTrue(TEXT("et il y gagne"), LegendForce(World, TEXT("Legend1")) > 3000);
+	TestEqual(TEXT("un grand maitre ne prend rien a personne"), LegendForce(World, TEXT("Master1")), (int64)30000);
+	TestEqual(TEXT("une fiche sans force"), LegendForce(World, TEXT("Legend2")), (int64)-1);
+	return true;
+}
+
+LGD_TEST(FLgdTestNames, "NamesAreExact")
+bool FLgdTestNames::RunTest(const FString&)
+{
+	const TSharedPtr<const FLegendBook> Book = LoadDefaultLegends();
+	if (!TestEqual(TEXT("sept places"), Book->Masters.Num(), 7)) { return false; }
+	const TCHAR* Exact[] = { TEXT("Julien"), TEXT("Franck"), TEXT("Thomartin") };
+	for (int32 k = 0; k < 7; ++k)
+	{
+		TestEqual(TEXT("dans l'ordre"), Book->Masters[k].Rank, k + 1);
+		if (k < 3) { TestTrue(Exact[k], Book->Masters[k].Name.Equals(Exact[k], ESearchCase::CaseSensitive)); TestFalse(TEXT("jamais tire au sort"), Book->Masters[k].bCanFall); }
+	}
+	// Ces noms ne vivent que dans Masters.json : jamais dans le code, sauf ici.
+	TArray<FString> Files;
+	IFileManager::Get().FindFilesRecursive(Files, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Source")), TEXT("*.cpp"), true, false);
+	IFileManager::Get().FindFilesRecursive(Files, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Source")), TEXT("*.h"), true, false, false);
+	for (const FString& F : Files)
+	{
+		FString Text;
+		if (FPaths::GetCleanFilename(F) == TEXT("SimLegendTest.cpp") || !FFileHelper::LoadFileToString(Text, *F)) { continue; }
+		TestFalse(FString::Printf(TEXT("%s nomme un grand maitre"), *F), Text.Contains(TEXT("Thomartin")));
+	}
+	return true;
+}
+
+LGD_TEST(FLgdTestCorrupt, "CorruptionRate")
+bool FLgdTestCorrupt::RunTest(const FString&)
+{
+	int32 Fallen = 0;
+	for (uint64 k = 0; k < 100000000ull; ++k) { Fallen += MasterBornCorrupt(5, k) ? 1 : 0; }
+	AddInfo(FString::Printf(TEXT("%d corrompus sur cent millions de tirages"), Fallen));
+	return TestTrue(TEXT("un sur cent mille"), Fallen > 880 && Fallen < 1120);
+}
+
+LGD_TEST(FLgdTestEmpty, "EmptyLegendIsSilent")
+bool FLgdTestEmpty::RunTest(const FString&)
+{
+	TestEqual(TEXT("douze fiches"), LoadDefaultLegends()->Legends.Num(), 12);
+	FSimWorld World;
+	LgdTestWorld(World, 6109, 40, 0);
+	// Les fiches livrees peuvent etre remplies un jour par l'utilisateur : l'essai les vide pour lui.
+	const TSharedPtr<FLegendBook> Book = MakeShared<FLegendBook>(*World.LegendBook);
+	for (FLegendDef& L : Book->Legends) { L.Name.Empty(); }
+	World.LegendBook = Book;
+	LgdTestDays(World, 70);
+	TestTrue(TEXT("la phase tourne"), World.Legends.bSeeded);
+	for (const uint8 D : World.Legends.Devotion) { if (D != 0) { AddError(TEXT("quelqu'un prie une fiche vide")); break; } }
+	TestEqual(TEXT("elle ne peut rien prendre"), DrainFaithful(World, 0), 0);
+	TestEqual(TEXT("personne ne lui donne rien"), LegendPrayer(World, 0), (int64)0);
+	TestTrue(TEXT("on le dit"), DescribeLegend(World, TEXT("Legend1")).Contains(TEXT("fiche vide")));
+	return LgdTestOk(*this, World);
+}
+
+// Vides au meme instant, fatigues, puis remis. Aucun enfant n'en meurt. Et la sauvegarde coupe au milieu.
+LGD_TEST(FLgdTestHarvest, "DrainedAtHarvest")
+bool FLgdTestHarvest::RunTest(const FString&)
+{
+	// Le meme village, deux fois. Dans l'un, celui que l'on prie prend tout, le premier jour d'aout.
+	FSimWorld A, B;
+	for (FSimWorld* W : { &A, &B }) { LgdTestWorld(*W, 6119, 100, 1, [](FSimWorldConfig& C) { C.Legend.DrainOneIn = MAX_int32; C.Faith.ForcedSchool = TEXT("KiMastery"); }); LgdTestDays(*W, 92); }
+	auto Reaped = [](const FSimWorld& W) { int64 Kg = 0; for (const FSimFarmYear& Y : W.FarmYears) { Kg += Y.HarvestKg; } return Kg; };
+	auto Hungry = [](const FSimWorld& W) { int32 N = 0; for (const FSimFarmYear& Y : W.FarmYears) { N += Y.HungerDeaths; } return N; };
+	const int64 Before = Reaped(A);
+	TestEqual(TEXT("les deux mondes sont le meme"), Reaped(B), Before);
+	const int32 Hit = DrainFaithful(A, 0);
+	int64 At[2][3] = {};
+	for (int32 k = 0; k < 3; ++k) { LgdTestDays(A, 10); LgdTestDays(B, 10); At[0][k] = Reaped(A) - Before; At[1][k] = Reaped(B) - Before; }
+	LgdTestDays(A, 300);
+	LgdTestDays(B, 300);
+	AddInfo(FString::Printf(TEXT("%s : %d vides sur %d habitants. Grain rentre apres 10, 20 et 30 jours : %lld, %lld, %lld kg ; sans cela : %lld, %lld, %lld. Un an apres : %d morts d'epuisement, %d morts de faim contre %d"),
+		*SimCalendar::FormatDate(B.Now - 330 * SimTime::Day), Hit, A.Population.Num(), At[0][0], At[0][1], At[0][2], At[1][0], At[1][1], At[1][2], A.LegendStats.DrainDead, Hungry(A), Hungry(B)));
+	AddInfo(A.LegendStats.Drain);
+	TestTrue(TEXT("beaucoup le priaient"), Hit > 50);
+	TestTrue(TEXT("la moisson prend du retard"), At[0][0] < At[1][0]);
+	TestEqual(TEXT("aucun moins de 16 ans"), A.LegendStats.YoungDead, 0);
+	return LgdTestOk(*this, A);
+}
+
+LGD_TEST(FLgdTestDrain, "DrainAndSaveLoad")
+bool FLgdTestDrain::RunTest(const FString&)
+{
+	auto Tune = [](FSimWorldConfig& C) { C.Legend.DrainDeath = 1000; };   // tous les fragiles meurent : on verra bien si un enfant en est
+	FSimWorld A;
+	LgdTestWorld(A, 6113, 80, 3, Tune);
+	LgdTestDays(A, 20);
+	int32 Best = 0;
+	for (int32 k = 1; k < 3; ++k) { if (LegendPrayer(A, k) > LegendPrayer(A, Best)) { Best = k; } }
+	TMap<uint32, uint8> Before;
+	int32 Children = 0, Old = 0;
+	for (int32 i = 0; i < A.Legends.Devotion.Num(); ++i)
+	{
+		if (A.Legends.Devotion[i] != Best + 1 || !IsSimulatedNpc(A.Population[i])) { continue; }
+		Before.Add(A.Population[i].Identity.Id.Value, A.Faiths[i].Potential);
+		Children += A.Population[i].GetAgeYears(A.Now) < 16;
+		Old += A.Population[i].GetAgeYears(A.Now) > 70;
+	}
+	AddInfo(FString::Printf(TEXT("%d le prient, dont %d enfants et %d de plus de 70 ans"), Before.Num(), Children, Old));
+	TestTrue(TEXT("on le prie"), Before.Num() > 10);
+	TestEqual(TEXT("tous, au meme instant"), DrainFaithful(A, Best), Before.Num());
+	int32 Alive = 0;
+	for (const TPair<uint32, uint8>& P : Before)
+	{
+		const FNpcRecord* R = A.FindNpc(FNpcId(P.Key));
+		if (!IsSimulatedNpc(*R)) { continue; }
+		++Alive;
+		TestEqual(TEXT("plus d'energie"), (int32)FaithOf(A, *R)->Potential, 0);
+		TestEqual(TEXT("un tiers du travail"), LegendWorkPerMille(A, FNpcId(P.Key)), 300);
+	}
+	TestTrue(TEXT("seuls des fragiles sont morts"), Before.Num() - Alive >= Old && Before.Num() - Alive <= Old + 8);
+	TestEqual(TEXT("aucun moins de 16 ans"), A.LegendStats.YoungDead, 0);
+
+	LgdTestDays(A, 5);
+	TArray<uint8> Bytes, Right;
+	LgdTestSave(A, Bytes);
+	FSimWorld B;
+	LgdTestWorld(B, 6113, 80, 3, Tune);
+	FMemoryReader Reader(Bytes, true);
+	if (!TestTrue(TEXT("charger au milieu"), SerializeSimWorld(Reader, B))) { return false; }
+	LgdTestSave(B, Right);
+	TestTrue(TEXT("relue puis resauvee : les memes octets"), Bytes == Right);
+	LgdTestDays(A, 40);
+	LgdTestDays(B, 40);
+	LgdTestSave(A, Bytes);
+	LgdTestSave(B, Right);
+	TestTrue(TEXT("quarante jours plus tard, les deux mondes sont identiques"), Bytes == Right);
+	for (const TPair<uint32, uint8>& P : Before)
+	{
+		const FNpcRecord* R = A.FindNpc(FNpcId(P.Key));
+		if (IsSimulatedNpc(*R)) { TestEqual(TEXT("son energie est revenue"), (int32)FaithOf(A, *R)->Potential, (int32)P.Value); }
+	}
+	TestEqual(TEXT("plus aucune ligne"), A.Legends.Drained.Num(), 0);
+	return LgdTestOk(*this, B);
+}
+
+// Un exploit, un recit, quelqu'un qui preche, douze qui se connaissent. Puis plus personne.
+LGD_TEST(FLgdTestBirth, "ReligionIsBornAndDies")
+bool FLgdTestBirth::RunTest(const FString&)
+{
+	FSimWorld World;
+	LgdTestWorld(World, 6121, 100, 0, [](FSimWorldConfig& C) { C.Legend.PreachPerMille = 1000; C.Legend.PreachFaith = 30; C.Legend.KnowPerMille = 40; C.Legend.KnowLeast = 8; });
+	LgdTestDays(World, 200);                                       // le temps que l'on se connaisse
+	FNpcId Hero;
+	int32 Most = 0;
+	for (const FNpcRecord& R : World.Population)                   // quelqu'un que beaucoup connaissent
+	{
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 20 || R.GetAgeYears(World.Now) > 45) { continue; }
+		TArray<FNpcId> F;
+		FriendsOf(World, R.Identity.Id, F);
+		if (F.Num() > Most) { Most = F.Num(); Hero = R.Identity.Id; }
+	}
+	NoteExploit(World, Hero, EExploit::SavedFromFire);
+	TestTrue(TEXT("l'exploit est note"), World.Legends.Exploits.ContainsByPredicate([Hero](const FSimExploit& E) { return E.Hero == Hero; }));
+	NoteExploit(World, Hero, EExploit::BeatBand);
+	int32 Rows = 0;
+	for (const FSimExploit& E : World.Legends.Exploits) { Rows += E.Hero == Hero; }
+	TestEqual(TEXT("un par an au plus"), Rows, 1);
+	const FSimBranch* B = nullptr;
+	for (int32 Month = 0; Month < 48 && !B; ++Month) { LgdTestDays(World, 30); B = World.Legends.Branches.Num() > 0 ? &World.Legends.Branches[0] : nullptr; }
+	AddInfo(World.LegendStats.Birth);
+	if (!TestNotNull(TEXT("une branche est nee"), B)) { AddInfo(DescribeLegends(World)); return false; }
+	TestTrue(TEXT("douze au moins"), B->Most >= 12);
+	TestTrue(TEXT("elle change une ou deux regles"), B->Dropped != 0 || B->Added != 0);
+	const FSchoolDef* S = SchoolDef(World, B->Base);
+	TArray<FNpcId> Who;
+	MembersOf(World, B->Group, Who);
+	if (B->Dropped != 0 && Who.Num() > 0)
+	{
+		TestTrue(TEXT("son ecole l'interdit"), S->TabooWeight[B->Dropped] > 0);
+		TestEqual(TEXT("sa branche, non"), TabooCost(World, *World.FindNpc(Who[0]), (ETaboo)B->Dropped), 0);
+	}
+	for (const FNpcId N : Who) { if (PowerOfSchool(World, FaithOf(World, *World.FindNpc(N))->School) != S->Power) { AddError(TEXT("une branche garde le pouvoir dont elle vient")); break; } }
+	const FNpcId H = B->Hero;
+	if (IsSimulatedNpc(*World.FindNpc(H)))
+	{
+		TestTrue(TEXT("les prieres le renforcent"), HeroForce(World, H) > 5);
+		TestTrue(TEXT("et cela reste borne"), HeroForce(World, H) < 2000 && HeroFightEdge(World, H) >= 0 && HeroFightEdge(World, H) <= 300);
+	}
+	TestEqual(TEXT("un inconnu n'y gagne rien"), HeroFightEdge(World, FNpcId(1)), 0);
+	World.LegendRules.LeavePerMille = 1000;
+	World.LegendRules.JoinPerMille = 0;
+	LgdTestDays(World, 400);
+	TestTrue(TEXT("elle s'eteint"), World.Legends.Branches[0].EndDay != 0);
+	TestNull(TEXT("son groupe aussi"), FindGroup(World, World.Legends.Branches[0].Group));
+	AddInfo(World.LegendStats.End);
+	return LgdTestOk(*this, World);
+}
+
+LGD_TEST(FLgdTestFall, "OnlyAnOrderFellsTheThree")
+bool FLgdTestFall::RunTest(const FString&)
+{
+	FSimWorld World;
+	LgdTestWorld(World, 6131, 60, 0, [](FSimWorldConfig& C) { C.Faith.ForcedSchool = TEXT("KiMastery"); });
+	LgdTestDays(World, 5);
+	int64 Before = 0, After = 0;
+	for (const FSimFaith& F : World.Faiths) { Before += F.Faith; }
+	TestFalse(TEXT("une place vide"), MasterFall(World, TEXT("Master5")));
+	TestFalse(TEXT("une cle inconnue"), MasterFall(World, TEXT("Personne")));
+	TestTrue(TEXT("une decision du serveur"), MasterFall(World, TEXT("Master2")));
+	TestFalse(TEXT("on ne tombe qu'une fois"), MasterFall(World, TEXT("Master2")));
+	for (const FSimFaith& F : World.Faiths) { After += F.Faith; }
+	TestTrue(TEXT("la foi du ki vacille"), After < Before);
+	TestTrue(TEXT("la fiche le dit"), DescribeLegend(World, TEXT("Master2")).Contains(TEXT("tombe")));
+	LgdTestDays(World, 30);
+	return LgdTestOk(*this, World);
+}
+
+// De la vraie nourriture, de la vraie boisson, et pas un denier qui se perd.
+LGD_TEST(FLgdTestFeast, "FeastEatsRealFood")
+bool FLgdTestFeast::RunTest(const FString&)
+{
+	FSimWorld World;
+	LgdTestWorld(World, 6133, 80, 0);
+	bool bSeen = false;
+	AdvanceSimTo(World, World.Now + 12 * 3600);                    // a midi : la fete du soir est annoncee, et pas encore finie
+	for (int32 Day = 0; Day < 365; ++Day)
+	{
+		LgdTestDays(World, 1);
+		if (World.Feasts.Tonight.Day == 0 || bSeen) { continue; }
+		AdvanceSimTo(World, (FSimTime)World.Feasts.Tonight.Day * SimTime::Day + 20 * 3600 + 1800);
+		int32 There = 0;
+		for (const FNpcRecord& R : World.Population) { There += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Feast; }
+		bSeen |= There > 0;
+	}
+	AddInfo(DescribeFeasts(World));
+	int32 Held = 0;
+	for (const int32 H : World.FeastStats.Held) { Held += H; }
+	TestTrue(TEXT("on a vu des gens a une fete"), bSeen);
+	TestTrue(TEXT("plusieurs fetes dans l'annee"), Held >= 4);
+	TestTrue(TEXT("on y mange"), World.FeastStats.Portions > 0);
+	TestTrue(TEXT("on y boit"), World.FeastStats.Drinks > 0);
+	return LgdTestOk(*this, World);
+}
+
+// Une famille qui veut paraitre emprunte vraiment. En disette, on renonce.
+LGD_TEST(FLgdTestDearth, "DearthCancelsFeasts")
+bool FLgdTestDearth::RunTest(const FString&)
+{
+	FSimWorld World;
+	LgdTestWorld(World, 6137, 60, 0, [](FSimWorldConfig& C) { C.Feast.DearthBelow = 1000000; C.Feast.ProudFrom = 1000; });   // tout le monde a peur de manquer, personne n'est vaniteux
+	LgdTestDays(World, 365);
+	AddInfo(DescribeFeasts(World));
+	TestEqual(TEXT("aucun mariage fete"), World.FeastStats.Held[(int32)EFeast::Wedding], 0);
+	TestEqual(TEXT("ni moisson"), World.FeastStats.Held[(int32)EFeast::Harvest], 0);
+	TestTrue(TEXT("des fetes annulees"), World.FeastStats.Cancelled > 0);
+	return LgdTestOk(*this, World);
+}
+
+LGD_TEST(FLgdTestContest, "ContestHurtsNobody")
+bool FLgdTestContest::RunTest(const FString&)
+{
+	FSimWorld World;
+	LgdTestWorld(World, 6143, 60, 0);
+	LgdTestDays(World, 5);
+	TArray<FNpcId> Who;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 18 && R.GetAgeYears(World.Now) <= 40 && Who.Num() < 8) { Who.Add(R.Identity.Id); } }
+	const int32 Wounds = World.Injuries.Num();
+	for (int32 k = 1; k < (int32)EContest::Count; ++k)
+	{
+		const FNpcId Won = HoldContest(World, (EContest)k, Who);
+		TestTrue(ContestName((EContest)k), Who.Contains(Won));
+		TestTrue(TEXT("le meme vainqueur si l'on recommence"), HoldContest(World, (EContest)k, Who) == Won);
+	}
+	TestEqual(TEXT("personne n'est blesse"), World.Injuries.Num(), Wounds);
+	TestFalse(TEXT("personne ne concourt : personne ne gagne"), HoldContest(World, EContest::Race, {}).IsValid());
+	return true;
+}
+
+// Rien ne met encore en oeuvre une rencontre. Un faux montre que la porte suffit.
+LGD_TEST(FLgdTestActor, "LegendActorDoor")
+bool FLgdTestActor::RunTest(const FString&)
+{
+	struct FFake : public ILegendActor
+	{
+		TArray<FString> Did;
+		virtual bool Appear(FName Key, const FIntPoint&) override { Did.Add(TEXT("vient ") + Key.ToString()); return true; }
+		virtual void Speak(FName, const FString& Text) override { Did.Add(Text); }
+		virtual bool StartFight(FName, FNpcId) override { return false; }
+	};
+	FFake Fake;
+	ILegendActor& Door = Fake;
+	TestTrue(TEXT("il vient"), Door.Appear(TEXT("Legend1"), FIntPoint(1, 2)));
+	Door.Speak(TEXT("Legend1"), TEXT("bonjour"));
+	TestFalse(TEXT("il ne se bat pas encore"), Door.StartFight(TEXT("Legend1"), FNpcId(1)));
+	return TestEqual(TEXT("deux gestes"), Fake.Did.Num(), 2);
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimSocietyTest.cpp` (modifié)

L'essai qui garde cette correction.

```diff
--- avant
+++ apres
@@ -204,4 +204,27 @@
 
 // Le meme village dans deux pays : le lien n'existe que dans l'un. Et si la loi change, tous sont libres le lendemain.
+// Le messager arrive a neuf heures avec une loi qui interdit la servitude : libres a neuf heures, pas la nuit suivante.
+SOC_TEST(FSocTestLawHour, "LawFreesTheSameHour")
+bool FSocTestLawHour::RunTest(const FString&)
+{
+	FSimWorld World;
+	SocTestWorld(World, 5231, 50, true, true, [](FSimWorldConfig& C) { C.Realm.HidePerMille = 0; C.Realm.IgnorePerMille = 0; });
+	SocTestDays(World, 3);
+	World.Realm.Here.Def.Learning = World.Realm.States[World.Realm.Mine].Def.Learning = 32;      // juste sous le seuil : cinq points suffisent
+	const uint32 Id = DecideLaw(World, World.Realm.Mine, ELaw::School, 80, ELawReason::Command);
+	const FSimLaw* L = World.Realm.Laws.FindByPredicate([Id](const FSimLaw& O) { return O.Id == Id; });
+	if (!TestTrue(TEXT("une loi est partie"), Id != 0 && L)) { return false; }
+	const int32 Comes = L->ArrivesDay;
+	AdvanceSimTo(World, (FSimTime)Comes * SimTime::Day + 8 * SimTime::Hour);                     // une heure avant le messager
+	TArray<FNpcId> Who;
+	SocTestAdults(World, 2, Who);
+	if (!TestEqual(TEXT("deux adultes"), Who.Num(), 2) || !TestTrue(TEXT("liee"), BindPerson(World, Who[0], Who[1], EBondKind::Slave, EBondCause::Sentence))) { return false; }
+	AdvanceSimTo(World, World.Now + 2 * SimTime::Hour);
+	TestFalse(TEXT("ce pays ne le permet plus"), BondageAllowed(World));
+	TestEqual(TEXT("plus aucun lien, tout de suite"), World.Bonds.Num(), 0);
+	TestTrue(TEXT("compte : la loi a change"), World.BondStats.Out[(int32)EBondEnd::LawChanged] > 0);
+	return SocTestOk(*this, World);
+}
+
 SOC_TEST(FSocTestBarb, "BondOnlyBarbarous")
 bool FSocTestBarb::RunTest(const FString&)
```

### `Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h` (modifié)

L'activité « fête ».

```diff
--- avant
+++ apres
@@ -122,4 +122,5 @@
 	Ceremony = 24,           // phase 11A : au lieu sacre, le jour de repos
 	Assembly = 25,           // phase 11C : sur la place, une fois par saison
+	Feast = 26,              // phase 11D : a une fete
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Des tirages à part pour les légendes et les fêtes.

```diff
--- avant
+++ apres
@@ -76,4 +76,5 @@
 	Realm = 37,              // phase 11B : les pays, les lois, les cours
 	Society = 38,            // phase 11C : les groupes, l'assemblee, les rangs, la servitude
+	Legend = 39,             // phase 11D : l'energie, les legendes, les fetes
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimBondage.h` (modifié)

Un nom pour « la loi vient de changer ».

```diff
--- avant
+++ apres
@@ -75,4 +75,6 @@
 /** Ce qu'il donne vraiment au travail impose, pour mille. Il peut ralentir ; personne ne l'en empeche tout a fait. */
 VOXELAISIMULATIONMODULE_API int32 ThrallWorkPerMille(const FSimWorld& World, const FNpcRecord& Record);
+/** La loi vient de changer : si ce pays interdit la servitude, tous sont libres, a l'heure meme. */
+VOXELAISIMULATIONMODULE_API void BondageLawChanged(FSimWorld& World);
 VOXELAISIMULATIONMODULE_API void BondageVillageDay(FSimWorld& World, const FSimDate& Date);
 /** Le detenteur est mort : son testament libere, ou l'heritier reprend le contrat. */
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h` (modifié)

Trois causes de plus : une fête, être vidé, un maître tombé.

```diff
--- avant
+++ apres
@@ -73,4 +73,7 @@
 	Sin = 40,            // phase 11A : il a brise un interdit de sa foi
 	Prayed = 41,         // phase 11A : une ceremonie
+	Feast = 42,          // phase 11D
+	Emptied = 43,        // phase 11D : celui qu'il prie lui a tout pris. Il ne comprend pas
+	MasterFell = 44,     // phase 11D : un grand maitre du ki est tombe
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

L'événement « fin de la fête ».

```diff
--- avant
+++ apres
@@ -26,4 +26,5 @@
 	LawArrives  = 17,      // phase 11B : un messager arrive de la capitale. Aucun personnage.
 	Assembly    = 18,      // phase 11C : la fin de l'assemblee, le vote. Aucun personnage.
+	Feast       = 19,      // phase 11D : la fin d'une fete. Aucun personnage.
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFaith.h` (modifié)

Celui qui sent un signe en lui n'en doute plus.

```diff
--- avant
+++ apres
@@ -135,4 +135,6 @@
 	int32 BearerPotential = 60, BearerFaith = 70;
 	int32 SignPerMille = 25;             // par mois et par porteur
+	int32 OwnSignPerMille = 15;          // par mois : il le sent en lui, et n'en doute plus. Sans cela, il faudrait un porteur pour en faire un autre
+	int32 OwnSignFaith = 50;             // encore faut-il y croire deja un peu
 	int32 ProofPull = 520;
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFeast.h` (nouveau fichier)

Neuf fêtes, quatre concours, leurs réglages.

```diff
--- avant
+++ apres
@@ -0,0 +1,72 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimMind.h"
+
+struct FSimWorld;
+struct FSimDate;
+
+// =====================================================================
+//  Les fetes (phase 11D, 21). De la vraie nourriture et de la vraie boisson, prises chez ceux qui paient.
+//  Une fete est UN calcul de groupe, comme la ceremonie : chacun choisit d'y venir, puis tout se regle en une boucle.
+// =====================================================================
+enum class EFeast : uint8                    // SAUVEGARDE. L'ordre est aussi la priorite, du plus grand au plus petit
+{
+	None = 0, School = 1, Court = 2, Harvest = 3, Sowing = 4, LongNight = 5, Wedding = 6, Return = 7, Birth = 8, Funeral = 9, Count
+};
+enum class EContest : uint8 { None = 0, Tournament = 1, Joust = 2, Riddles = 3, Race = 4, Count };
+
+struct FSimFeast
+{
+	int32       Day = 0;                     // 0 : aucune ce soir
+	FLocationId Place;
+	FLocationId Host;                        // le foyer qui paie ; invalide : le lieu sacre
+	FNpcId      For;                         // le marie, l'enfant, le mort, celui qui revient
+	uint8       Kind = 0;
+	TArray<FNpcId> Guests;                   // une fete de famille : les invites, tries. Vide : tout le village
+};
+struct FSimFeastAsk { FNpcId For; int32 Day = 0; uint8 Kind = 0; };
+
+struct FSimFeasts
+{
+	FSimFeast Tonight;
+	TArray<FSimFeastAsk> Asked;              // les fetes de famille qui attendent leur soir
+	int32 LastDay = 0;
+	uint8 LastKind = 0, LastContest = 0;
+	int32 RulerSince = 0;                    // pour voir qu'un souverain a change
+};
+
+struct FFeastRules
+{
+	bool  bEnabled = true;
+	int32 FromMinute = 16 * 60 + 30, LastMinute = 19 * 60 + 30, EndMinute = 21 * 60 + 30;
+	int32 DearthBelow = 350;                 // GrainPlenty : en dessous, on reduit ou on annule
+	int32 HomeDays = 45;                     // un foyer qui a moins de vivres ne donne rien
+	int32 GuestsMax = 40;
+	int32 AskDays = 10;                      // au-dela, la fete n'a plus de sens
+	int32 ProudFrom = 45;                    // d'ambition : il fete quand meme, et il emprunte
+	int32 BrawlPerMille = 60;                // deux personnes qui se haissent, et du vin
+	int32 ContestMin = 4, ContestMax = 8;
+};
+
+struct FFeastStats
+{
+	int32 Held[(int32)EFeast::Count] = {};
+	int32 Cancelled = 0, Reduced = 0, Present = 0, Debts = 0, Shamed = 0, Brawls = 0, Contests[(int32)EContest::Count] = {};
+	int64 Portions = 0, Drinks = 0, Owed = 0;
+	FString Story, Contest;
+};
+
+VOXELAISIMULATIONMODULE_API bool FeastsOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void AskFeast(FSimWorld& World, EFeast Kind, FNpcId For);
+VOXELAISIMULATIONMODULE_API void AddFeastOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
+VOXELAISIMULATIONMODULE_API void ExecuteFeast(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void FeastVillageDay(FSimWorld& World, const FSimDate& Date);
+/** Le vainqueur parmi ceux-ci. Les combats regles passent par IFightResolver : personne n'y est blesse. */
+VOXELAISIMULATIONMODULE_API FNpcId HoldContest(const FSimWorld& World, EContest Kind, TConstArrayView<FNpcId> Who);
+VOXELAISIMULATIONMODULE_API void SerializeFeasts(FArchive& Ar, FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateFeasts(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeFeasts(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const TCHAR* FeastName(EFeast Kind);
+VOXELAISIMULATIONMODULE_API const TCHAR* ContestName(EContest Kind);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFight.h` (modifié)

Ce que des prières ajoutent à un héros, au plus.

```diff
--- avant
+++ apres
@@ -47,4 +47,5 @@
 	int32 MaxExchanges = 10;
 	int32 HitBase = 450, HitPerWound = 60, HitEdgeMax = 150, HitSurprise = 250, HitMin = 100, HitMax = 850;
+	int32 HeroEdgeMax = 300;           // phase 11D : ce que des prieres ajoutent a un heros, au plus. FightNow borne la force ordinaire a HitEdgeMax
 	int32 GoOnBase = 800, GoOnPerCourage = 2, GoOnPerWound = 130, GoOnPerDealt = 60, GoOnMax = 950;
 	int32 FleePerMille = 500;          // celui qui arrete fuit une fois sur deux ; sinon il se rend
```

### `Source/VoxelAISimulationModule/Public/Sim/SimGroup.h` (modifié)

Une sorte de groupe de plus : la branche.

```diff
--- avant
+++ apres
@@ -25,4 +25,5 @@
 	AdventurerGuild = 6,                     // aucun membre ecrit : ils le sont tous
 	Builders = 7,                            // vont de chantier en chantier
+	Branch = 8,                              // phase 11D : une religion nee d'un exploit. School : l'ecole dont elle vient
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimLegend.h` (nouveau fichier)

Ce que tout le monde sait des légendes. La vraie force n'y est pas.

```diff
--- avant
+++ apres
@@ -0,0 +1,173 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimPlaces.h"
+#include "Sim/SimFaith.h"
+
+struct FSimWorld;
+struct FSimDate;
+struct FLegendTruth;
+
+// =====================================================================
+//  Les legendes (phase 11D) : l'energie de chacun, les « dieux », les grands maitres du ki, une religion qui nait d'un exploit.
+//
+//  Un « dieu » est une personne tres puissante que des gens prient. Ce fichier ne connait que ce que TOUT LE MONDE raconte.
+//  La vraie force est ailleurs (SimLegendTruth.h, prive), et aucune regle d'ici ne la lit.
+// =====================================================================
+
+// ---------- Les tables publiques ----------
+struct FLegendDef                            // Legends.json : douze fiches, vides a la livraison. L'utilisateur les ecrit
+{
+	FName  Key;
+	FString Name, Domain, Story, Place, Symbol;
+	EPowerSource Power = EPowerSource::None;
+	bool IsActive() const { return !Name.IsEmpty() && Power != EPowerSource::None; }
+};
+struct FMasterDef                            // Masters.json
+{
+	FName  Key;
+	FString Name;
+	int32  Rank = 0;                         // 1 : le plus puissant
+	bool   bCanFall = true;                  // faux : jamais tire au sort ; seule la commande d'un administrateur peut le faire tomber
+	bool IsActive() const { return !Name.IsEmpty(); }
+};
+struct FLegendBook { TArray<FLegendDef> Legends; TArray<FMasterDef> Masters; };
+VOXELAISIMULATIONMODULE_API bool ParseLegends(const FString& Json, FLegendBook& Out, TArray<FString>& OutErrors);
+VOXELAISIMULATIONMODULE_API bool ParseMasters(const FString& Json, FLegendBook& Out, TArray<FString>& OutErrors);
+VOXELAISIMULATIONMODULE_API TSharedPtr<const FLegendBook> LoadDefaultLegends();
+
+// ---------- L'etat ----------
+enum class EExploit : uint8 { None = 0, SavedFromFire = 1, BeatBand = 2, FedTheHungry = 3, SurvivedAlone = 4, Count };   // SAUVEGARDE
+
+struct FSimExploit                           // un exploit dont on parle encore
+{
+	FNpcId Hero;
+	int32  Day = 0;
+	uint8  Kind = 0;
+	uint8  bTried = 0;                       // quelqu'un a deja preche, sans suite
+	uint16 Pad = 0;
+};
+struct FSimBranch                            // une religion nee d'un exploit : une branche d'une ecole
+{
+	uint32 Group = 0;                        // World.Groups, sorte Branch
+	FNpcId Hero, Preacher;
+	int32  BornDay = 0, EndDay = 0;          // EndDay 0 : elle vit
+	int32  Most = 0;                         // le plus de fideles qu'elle ait eus
+	uint8  Base = 0;                         // l'ecole dont elle garde tout, sauf une ou deux regles
+	uint8  Dropped = 0, Added = 0;           // ETaboo ; 0 : rien
+	uint8  Kind = 0;                         // EExploit
+	uint8  Mood = 0;                         // 0 heureux, 1 effraye, 2 il en abuse
+	uint8  Pad[3] = {};
+};
+struct FSimDrained                           // vide de son energie par celui qu'il prie. Trie par personne
+{
+	FNpcId Npc;
+	int32  Day = 0;
+	uint8  Before = 0;                       // son energie d'avant
+	uint8  WorkDays = 0;                     // jours d'epuisement
+	uint16 Pad = 0;
+};
+struct FSimMasterState { bool bFallen = false; int32 FallDay = 0; };
+
+struct FSimLegends
+{
+	bool bSeeded = false;
+	TArray<uint8> Devotion;                  // PARALLELE a Population : le rang du « dieu » qu'il prie + 1. 0 : aucun
+	TArray<int64> Prayer;                    // PARALLELE aux fiches : somme de energie x foi / 100 du village, chaque nuit
+	TArray<int32> DrainDay;                  // PARALLELE aux fiches ; 0 : jamais
+	TArray<FSimMasterState> Masters;         // PARALLELE aux grands maitres
+	TArray<FSimDrained> Drained;
+	TArray<FSimExploit> Exploits;
+	TArray<FSimBranch>  Branches;            // les finies restent : on s'en souvient
+};
+
+struct FLegendRules
+{
+	bool  bEnabled = true;                   // coupe : exactement la phase 11C
+	// ---------- L'energie [D] ----------
+	int32 Pull = 30, Spread = 15, Gift = 15, GiftPerMille = 150;
+	int32 SawAtStart = 700;                  // pour mille des grands croyants qui ont deja vu un signe
+	// ---------- Les « dieux » ----------
+	int32 PrayFrom = 40;                     // de foi, pour en prier un en particulier
+	int32 PrayerCap = 5000, PrayerFactor = 4;
+	int32 DrainOneIn = 200;                  // par an et par « dieu » actif
+	int32 DrainBack = 30;                    // jours pour retrouver son energie
+	int32 TiredMin = 3, TiredMax = 10, TiredWork = 300;
+	int32 DrainDeath = 20, DrainOldFrom = 70;
+	// ---------- Une religion nait ----------
+	int32 KnowPerMille = 80, KnowLeast = 20; // ceux qui racontent l'exploit
+	int32 PreachPerMille = 60;               // par mois, chez celui a qui il manque quelque chose
+	int32 PreachFaith = 65;
+	int32 Twelve = 12;                       // [D]
+	int32 TalkedDays = 4 * 365;
+	int32 JoinPerMille = 30, LeavePerMille = 14;   // par mois
+	// ---------- Le heros ----------
+	int32 HeroFightMax = 300;                // pour mille [D]
+	int32 HeroFightPerForce = 4;
+};
+
+struct FLegendStats
+{
+	int32 Exploits[(int32)EExploit::Count] = {};
+	int32 Born = 0, Ended = 0, Failed = 0, Drains = 0, Emptied = 0, DrainDead = 0, YoungDead = 0, HeroFights = 0, HeroSigns = 0;
+	FString Birth, End, Drain, Fall;
+};
+
+// ---------- Fonctions pures ----------
+/** 0 a 100. Les deux parents, la moyenne du monde, le hasard, et parfois un don. */
+VOXELAISIMULATIONMODULE_API int32 BornPotential(const FLegendRules& Rules, int32 Mother, int32 Father, uint64 Seed);
+/** Sans parents connus : comme si le monde existait depuis longtemps (cinq generations tirees). */
+VOXELAISIMULATIONMODULE_API int32 SettledPotential(const FLegendRules& Rules, uint64 Seed);
+/** La partie entiere de la racine cubique, sans virgule. */
+VOXELAISIMULATIONMODULE_API int64 IntegerCubeRoot(int64 Value);
+/** Min(5000, 4 x racine cubique) : chaque fidele compte, de moins en moins. */
+VOXELAISIMULATIONMODULE_API int64 PrayerForce(int64 Prayer);
+/** Un sur cent mille, une fois, quand un grand maitre apparait. */
+VOXELAISIMULATIONMODULE_API bool MasterBornCorrupt(uint64 WorldSeed, uint64 Appearance);
+
+// ---------- Lire ----------
+VOXELAISIMULATIONMODULE_API bool LegendOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API int32 FindLegend(const FSimWorld& World, FName Key);
+VOXELAISIMULATIONMODULE_API int32 FindMaster(const FSimWorld& World, FName Key);
+/** Le village et les autres villes. */
+VOXELAISIMULATIONMODULE_API int64 LegendPrayer(const FSimWorld& World, int32 Legend);
+VOXELAISIMULATIONMODULE_API int32 LegendWorkPerMille(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API const FSimBranch* BranchOf(const FSimWorld& World, FNpcId Npc);
+/** L'interdit tel que SA branche le voit : son ecole, avec une ou deux regles changees. */
+VOXELAISIMULATIONMODULE_API int32 BranchTabooWeight(const FSimWorld& World, FNpcId Npc, ETaboo Act, int32 SchoolWeight);
+/** Ce que les prieres ajoutent a un heros vivant. Il ne le comprend pas lui-meme. */
+VOXELAISIMULATIONMODULE_API int32 HeroForce(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API int32 HeroFightEdge(const FSimWorld& World, FNpcId Npc);
+/** Les trois rangs du ki au village. 0 : aucun ; 1 : eleve ; 2 : maitre. Un grand maitre n'est jamais un habitant. */
+VOXELAISIMULATIONMODULE_API int32 KiRankOf(const FSimWorld& World, const FNpcRecord& Record);
+
+// ---------- Agir ----------
+VOXELAISIMULATIONMODULE_API void NoteExploit(FSimWorld& World, FNpcId Hero, EExploit Kind);
+/** Il prend tout a tous ses fideles, au meme instant. Rend le nombre de personnes videes au village. */
+VOXELAISIMULATIONMODULE_API int32 DrainFaithful(FSimWorld& World, int32 Legend);
+/** Un grand maitre tombe : une decision du serveur. Faux : cle inconnue, place vide, ou deja tombe. */
+VOXELAISIMULATIONMODULE_API bool MasterFall(FSimWorld& World, FName Key);
+VOXELAISIMULATIONMODULE_API void SeedLegends(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void LegendVillageDay(FSimWorld& World, const FSimDate& Date);
+VOXELAISIMULATIONMODULE_API void LoadLegendTruth(FSimWorld& World);          // SimLegendTruth.cpp
+
+// ---------- Sauver, verifier, montrer ----------
+VOXELAISIMULATIONMODULE_API void SerializeLegendBlock(FArchive& Ar, FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateLegends(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeLegends(const FSimWorld& World);
+/** Ce que tout le monde sait d'un « dieu » ou d'un grand maitre. Jamais sa force. */
+VOXELAISIMULATIONMODULE_API FString DescribeLegend(const FSimWorld& World, FName Key);
+/** La SEULE porte de sortie de la vraie force : la commande d'un administrateur, sur le serveur. Ne l'appelle nulle part ailleurs. */
+VOXELAISIMULATIONMODULE_API FString AdminLegendForce(const FSimWorld& World, FName Key);
+VOXELAISIMULATIONMODULE_API const TCHAR* ExploitName(EExploit Kind);
+
+/** Pour plus tard : un « dieu » ou un grand maitre que l'on rencontre. Rien ne le met en oeuvre, sauf un essai. */
+class ILegendActor
+{
+public:
+	virtual ~ILegendActor() = default;
+	virtual bool Appear(FName Key, const FIntPoint& Meters) = 0;
+	virtual void Speak(FName Key, const FString& Text) = 0;
+	virtual bool StartFight(FName Key, FNpcId Against) = 0;      // c'est la, et seulement la, que sa force se decouvre
+};
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h` (modifié)

L'option « fête ».

```diff
--- avant
+++ apres
@@ -40,4 +40,5 @@
 	Ceremony,                                   // phase 11A
 	Assembly,                                   // phase 11C
+	Feast,                                      // phase 11D
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSocial.h` (modifié)

Une raison d'aimer quelqu'un de plus.

```diff
--- avant
+++ apres
@@ -48,4 +48,5 @@
 	Blamed        = 30,  // phase 11A : "mon malheur vient de lui"
 	Sermon        = 31,  // phase 11A : "on nous a demande de l'aider"
+	Feast         = 32,  // phase 11D : "il nous a bien recus", ou "il a gagne"
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTalk.h` (modifié)

Sept faits de plus.

```diff
--- avant
+++ apres
@@ -71,4 +71,10 @@
 	JoinedGroup = 50,         // Object : le groupe
 	JoinedSecret = 51,        // Object : le groupe. Connu des seuls membres
+	Exploit = 52,             // phase 11D. Object : EExploit
+	GodsAreMen = 53,          // il dit que les « dieux » sont des gens. On y voit de l'orgueil
+	WonContest = 54,          // Object : EContest
+	FeastedInDearth = 55,
+	Emptied = 56,             // il est tombe, sans fievre ni blessure
+	SaysMasterFell = 57,      // il raconte qu'un grand maitre est tombe
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les données de la phase dans le monde.

```diff
--- avant
+++ apres
@@ -43,4 +43,6 @@
 #include "Sim/SimRealm.h"
 #include "Sim/SimSociety.h"
+#include "Sim/SimLegend.h"
+#include "Sim/SimFeast.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -104,4 +106,7 @@
 	FRealmRules        Realm;                   // phase 11B
 	FSocietyRules      Society;                 // phase 11C
+	FLegendRules       Legend;                  // phase 11D
+	FFeastRules        Feast;                   // phase 11D
+	TSharedPtr<const FLegendBook> Legends;      // phase 11D. Nul : les fichiers livres
 	FName              Country;                 // vide : celui de la carte. Les bancs et les essais en choisissent un
 	TSharedPtr<const FSchoolBook> Schools;      // phase 11A. Nul : le fichier livre
@@ -196,4 +201,8 @@
 	FRealmRules          RealmRules;
 	FSocietyRules        Society;
+	FLegendRules         LegendRules;
+	FFeastRules          FeastRules;
+	TSharedPtr<const FLegendBook> LegendBook; // phase 11D : ce que tout le monde raconte
+	TSharedPtr<const FLegendTruth> LegendTruth;   // phase 11D : LA VRAIE FORCE. Sur le serveur, jamais sauvegardee, jamais envoyee. Lire SimLegendTruth.h
 	TSharedPtr<const FSchoolBook> Schools;    // phase 11A : les ecoles ; une sauvegarde les ecrit par leur nom
 	TArray<FTownSeed>    TownSeeds;                 // configuration, jamais sauvegarde : ne sert qu'une fois
@@ -384,4 +393,6 @@
 	TArray<FSimRank>             Ranks;             // ceux qui ne sont pas du commun, tries par personne. Sauvegarde
 	int32                        RankYear = 0;
+	FSimLegends                  Legends;           // phase 11D : l'energie, les prieres, les branches. Sauvegarde
+	FSimFeasts                   Feasts;            // phase 11D. Sauvegarde
 
 	// ---------- Statistiques et journal : transitoires, ni sauvegardes ni dans l'empreinte ----------
@@ -425,4 +436,6 @@
 	FBondStats                   BondStats;
 	FRankStats                   RankStats;
+	FLegendStats                 LegendStats;
+	FFeastStats                  FeastStats;
 	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
 	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-nolegend` et `-nofeast` coupent la phase ; `-legends=N` remplit des fiches d'essai.

```diff
--- avant
+++ apres
@@ -156,4 +156,13 @@
 	Config.Realm.bEnabled = !FParse::Param(*Params, TEXT("norealm"));              // -norealm : la phase 11B coupee (doit refaire la 11A)
 	Config.Society.bEnabled = !FParse::Param(*Params, TEXT("nosociety"));          // -nosociety : la phase 11C coupee (doit refaire la 11B)
+	Config.Legend.bEnabled = !FParse::Param(*Params, TEXT("nolegend"));            // -nolegend : la phase 11D coupee (doit refaire la 11C)
+	Config.Feast.bEnabled = !FParse::Param(*Params, TEXT("nofeast"));
+	int32 Fake = 0;
+	if (FParse::Value(*Params, TEXT("legends="), Fake) && Fake > 0)                // -legends=3 : autant de fiches d'ESSAI remplies ; les vraies restent a l'utilisateur
+	{
+		const TSharedPtr<FLegendBook> Book = MakeShared<FLegendBook>(*LoadDefaultLegends());
+		for (int32 k = 0; k < Fake && k < Book->Legends.Num(); ++k) { Book->Legends[k].Name = FString::Printf(TEXT("Essai %d"), k + 1); Book->Legends[k].Power = (EPowerSource)(1 + k % ((int32)EPowerSource::Count - 1)); }
+		Config.Legends = Book;
+	}
 	Config.Realm.bCourts = !FParse::Param(*Params, TEXT("nocourt"));
 	Config.Realm.bPersecution = !FParse::Param(*Params, TEXT("nohunt"));
@@ -322,4 +331,6 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeRealm(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeSociety(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeLegends(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFeasts(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFraud(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeOrders(World));
```
