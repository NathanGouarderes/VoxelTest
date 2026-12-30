# Cours — phase 10A : biens, métiers, qualité, bêtes, besoins

## 1. Le modèle mental, avec un exemple suivi

Un habit, du mouton à l'armoire.

1. **La bête.** En juin, le troupeau d'un éleveur donne de la laine. Il entre dans son stock, comme tout le reste : une chose n'existe que dans une ligne de stock.
2. **La halle** l'achète. La phase 10B la remplacera ; ici, elle est encore le seul marchand.
3. **La tisserande** tisse, puis coud. À la fin de la séance, `CraftQuality` note la pièce : sa main, son outil, la laine de la semaine, un peu de chance.
4. **Le foyer** achète, parce que `HomeNeeds` dit qu'il manque un habit. Un bon habit coûte 1,4 fois plus cher et dure 1,3 fois plus longtemps.
5. **Sept cents jours plus tard**, il est usé. S'il n'est pas remplacé, l'hiver suivant la grippe entre plus facilement.

Chaque étape lit ce que la précédente a laissé, rien d'autre. C'est pour cela qu'une panne se voit loin de sa cause : trop peu de moutons en juin, et trop de grippe en janvier.

## 2. Les besoins d'une maison

Un habit n'est pas un objet par personne. C'est un **compteur d'usure par foyer** : 600 habitants × 6 objets feraient 3 600 lignes de stock de plus.
Le compteur monte chaque nuit du nombre de bouches. Plein, il lève un bit de manque ; un achat le baisse.

**Un manque ne tue jamais directement.** Il change une probabilité (grippe, maladie des anciens) ou un temps (cuisine). Seule la faim tue, comme avant.

## 3. Les bêtes : deux systèmes, un seul stock

Une grosse bête a une fiche : âge, sexe, mère. Une poule est un nombre. Mais le bœuf reste **aussi** une ligne de stock, car tout le code d'avant le lit là.

Deux endroits pour une même vérité, c'est dangereux. La règle : **seul `SimStock` touche aux fiches**, et `ValidateAnimals` compare les deux à chaque contrôle.

Le foin vient d'un pré commun. Trop de bêtes, et chacune mange moins : c'est la charge, en pour mille.

## 4. Le savoir-faire

`Vitesse = 1000 + 150 × A / (A + 5)`, avec A en années de pratique.

| Années | 0 | 1 | 5 | 10 | 20 | 30 |
|---|---|---|---|---|---|---|
| ‰ | 1000 | 1025 | 1075 | 1100 | 1120 | 1128 |

Une division qui sature est plus sûre qu'un plafond : aucun maître ne travaille dix fois plus vite, et personne n'atteint une valeur où apprendre ne sert plus à rien.

## 5. La qualité

`Note = Vitesse + Outil + Matière + Hasard`. Quatre niveaux, rangés dans la ligne de stock **et dans sa clé** : deux haches de qualité différente sont deux lignes.

`Common` vaut 0, et non `Poor`. Une vieille sauvegarde n'a pas ce champ : il sera donc à zéro, et tout y sera « ordinaire », ce qui est juste.

Le grain, le bois et la farine restent toujours ordinaires. Sinon chaque sac aurait sa ligne, et la vitesse s'effondrerait.

## 6. Changer de métier

`Attrait = Revenu cru × 400 + Prestige × 150 + Goût × 300 + Corps × 150 − Risque × Prudence`

**Cru** : il regarde six personnes au plus, qu'il connaît, et ce qui se voit de dehors : des bêtes, des haillons, la faim. Jamais leur bourse. Il peut donc se tromper, et choisir un métier ruiné parce que son seul ami boulanger est à l'aise.

On n'y pense que dans trois cas : deux mauvaises saisons, une séquelle, une place libre. Puis le nouveau métier doit valoir 1,3 fois l'ancien, après le coût du passage.

**Un changement de métier**, lu dans un village d'essai. L'habitant 263971 quitte la terre pour l'élevage après deux mauvaises saisons :

| | Éleveur | Paysan |
|---|---|---|
| Attrait | 734 | 404 |

Le passage lui coûte 158. Le détail du nouveau métier : revenu cru 605, prestige 450, goût 960, corps 1000, risque 80. Son goût a décidé, plus que l'argent.
Sur les villages mesurés, 0,9 à 1,4 adulte sur mille change chaque année. Le document visait 1 à 3 : le bas de la fourchette n'est donc pas toujours atteint.

**Un hiver sans foin.** Le foyer 56 entre dans l'hiver avec 2 548 kg de fourrage. Il lui en fallait 3 636. Il a parié au lieu de vendre une bête, et trois grosses bêtes sont mortes de faim.

## 7. Le tableau des gains (section 5.3)

Lu dans le vrai catalogue par un petit programme. Une journée de 408 minutes, valeurs de référence.

| Métier | Recette | Minutes | Gain par jour | Contre la nourriture de quatre personnes |
|---|---|---|---|---|
| Aubergiste | Brasser | 480 | 12.4 | 4.6 |
| Mineur | ExtraireMinerai | 240 | 27.1 | 10.1 |
| Forgeron | FondreFer | 240 | 1.6 | 0.6 **sous 1** |
| Forgeron | FondreEpee | 120 | -241.5 | -90.5 **sous 1** |
| Forgeron | ForgerEpee | 480 | 44.9 | 16.8 |
| Forgeron | ForgerArmure | 720 | 37.3 | 14.0 |
| Forgeron | ForgerMarteau | 240 | 10.1 | 3.8 |
| Forgeron | ForgerPince | 180 | 6.7 | 2.5 |
| Forgeron | ForgerPioche | 240 | 6.7 | 2.5 |
| Forgeron | ForgerHache | 240 | 6.7 | 2.5 |
| Forgeron | ForgerFaux | 240 | 6.7 | 2.5 |
| Forgeron | ForgerCharrue | 360 | 9.0 | 3.4 |
| Bûcheron | CouperBois | 240 | 40.7 | 15.2 |
| Bûcheron | FaireCharbon | 480 | 0.0 | 0.0 **sous 1** |
| Meunier | Moudre | 240 | 18.7 | 7.0 |
| Meunier | MoudreSeigle | 240 | 18.7 | 7.0 |
| Boulanger | CuireFournee | 300 | 258.4 | 96.8 |
| Boucher | AbattreVache | 240 | 1105.0 | 413.9 |
| Boucher | SalerViande | 240 | 51.0 | 19.1 |
| Éleveur | FaireFromage | 240 | 27.2 | 10.2 |
| Brasseur | BrasserEnCuve | 480 | 58.6 | 22.0 |
| Charpentier | ScierPlanches | 240 | 20.3 | 7.6 |
| Charpentier | FaireTonneau | 240 | 20.3 | 7.6 |
| Charpentier | FaireMeuble | 360 | 23.7 | 8.9 |
| Charpentier | FaireCharrette | 960 | 19.5 | 7.3 |
| Tisserand | Tisser | 480 | 23.8 | 8.9 |
| Tisserand | Coudre | 480 | 25.5 | 9.6 |
| Tanneur | Tanner | 480 | 21.2 | 8.0 |
| Cordonnier | FaireChaussures | 960 | 38.2 | 14.3 |
| Potier | ExtraireArgile | 120 | 34.0 | 12.7 |
| Potier | CuirePots | 480 | 22.1 | 8.3 |

**À lire avec prudence.** Trois recettes sont sous 1. Ce sont des étapes, pas des métiers : personne ne vit du fer brut ou du charbon, on les fait pour la suite, et leur prix monte quand ils manquent.
`FondreEpee` est un recyclage. Le boucher paraît très riche : la limite n'est pas son temps, c'est le nombre de vaches.

## 8. Choix écartés

- **Un objet par personne** pour les habits : trop de lignes de stock.
- **Toute l'usure des bêtes par le stock**, comme un outil : un bœuf ne s'use pas quand il laboure, il vieillit.
- **Ouvrir un atelier avec un nouveau bâtiment.** Il est dans la cour du foyer, à la même place. Le dessiner viendra avec les métiers voxel (10E).

## 9. Ce qui a raté

- **Des sommes sans unité.** Un atelier coûtait 150 deniers, une journée en rapporte 600 : tout le monde avait un « surplus ». Les règles disent maintenant leur unité, et pourquoi ce nombre.
- **Accuser sur un seul village.** La grippe avait doublé, et le guérisseur semblait la porter de maison en maison. Sur quatre villages, elle avait doublé **avant** lui : c'étaient les habits qui manquaient. Un village seul est une anecdote.
- **Deux fiches pour un bœuf.** En adoptant une vieille sauvegarde, on retirait une ligne et on la remettait, l'une après l'autre. Une ligne remise pouvait rejoindre une ligne pas encore lue. Il faut tout retirer, puis tout remettre.
- **Le blé moissonné en juin.** Celui qui fane travaille « sur la sole 0 », faute de mieux, et la vue ajoutait son travail au blé. Seul un essai écrit deux phases plus tôt l'a vu.
- **Un interrupteur ignoré.** Un essai relancé avec `-nocraft` donnait le même résultat : il ne lisait pas cette option. Avant de conclure, vérifie que ton témoin est bien différent.

## 10. Vérifications

**Essais.** Le premier passage a donné 154 réussites sur 158. Les quatre échecs venaient de la mise en scène de vieux essais, pas du code : 10A change l'ordre des habitants et la forme du village.
`Places.Valid`, `Outlaw.SaveLoadInTheMiddle`, `Tenure.Character` et `Utility.Personality` ont été corrigés, puis relancés seuls : ils passent. La suite entière n'a pas été relancée après cette correction, qui ne touche que ces quatre essais.

**Interrupteur.** `-nocraft` redonne la phase 9 ligne à ligne : neuf villages de vingt ans, 7 301 lignes et 42 colonnes chacun, neuf identiques sur neuf.

**Villages.** Neuf villages de vingt ans, avec et sans 10A : 5 735 habitants contre 5 744 au total, argent constant neuf fois sur neuf, aucun mort de faim.

**Temps de calcul.** Six paires alternées, un village, 2 000 jours, médianes : 37,4 s avec, 27,2 s sans, soit **+37,5 %**. La limite est de +15 % pour les parties A à D ensemble.
10A seule la dépasse donc. Avec le marché de 10B, encore en travail, le même village prend 28,2 s, soit +3,6 % (trois paires) : l'ancienne halle comptait trop, et 10B la remplace.

## 11. Pour aller plus loin

- `Docs/PNJ_phase10_journal.md` : les mesures et ce qui manque.
- Cours 7 à 9 : émotions, familles, conflits.
- « Structure of arrays » et « saturating functions » sont deux bons mots à chercher.

## 12. Chaque fichier

Quatre fichiers de données changent aussi, dans `Content/SimCatalog` : `Goods.json` (les biens), `Jobs.json` (qui sait faire quoi), `PlaceTypes.json` (les ateliers et leurs outils) et `Recipes.json` (les recettes).
On les lit sans compiler : c'est le meilleur endroit pour essayer un réglage.

### `Source/VoxelAISimulationModule/Private/Catalog/SimCatalog.cpp` (modifié)

Quatre biens sont lus par le code et par aucune recette (cheval, œufs, paille, argent de la mine). Sans cette liste, le contrôle du catalogue les croyait inutiles.

```diff
--- avant
+++ apres
@@ -559,6 +559,9 @@
 		}
 	}
+	// Lus directement par le code, sans recette : les betes et leurs produits (SimAnimals), l'argent de la mine (le seigneur, phase 10C).
+	static const FName ReadByCode[] = { TEXT("Cheval"), TEXT("Oeufs"), TEXT("Paille"), TEXT("MineraiArgent") };
 	for (const FSimGoodDef& G : Out.Goods)
 	{
+		if (MakeArrayView(ReadByCode).Contains(G.Id)) { continue; }
 		if (G.ProducedBy.Num() == 0 && G.ConsumedBy.Num() == 0 && G.ToolMask == 0)
 		{
```

### `Source/VoxelAISimulationModule/Private/Sim/SimAnimals.cpp` (nouveau fichier)

Les bêtes : naître, vieillir, manger, mourir. Et la vue que l'affichage lira plus tard.

```diff
--- avant
+++ apres
@@ -0,0 +1,693 @@
+#include "Sim/SimAnimals.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimTenure.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// =====================================================================
+//  Outils prives. Noms prefixes "Bea" : uniques dans le build unity.
+// =====================================================================
+namespace
+{
+	constexpr int32 BeaOne = 1000;
+
+	int32 BeaToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 BeaDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Animals), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	uint64 BeaFlockKey(FLocationId Home, int32 Species) { return ((uint64)Home.Value << 8) | (uint64)Species; }
+	uint64 BeaKeyOf(const FSimFlock& F) { return BeaFlockKey(F.Home, F.Species); }
+
+	int32 BeaFind(const FSimWorld& World, uint32 Id)
+	{
+		const int32 At = Algo::LowerBoundBy(World.Animals, Id, [](const FSimAnimal& A) { return A.Id; });
+		return World.Animals.IsValidIndex(At) && World.Animals[At].Id == Id ? At : INDEX_NONE;
+	}
+
+	FSimFlock& BeaFlock(FSimWorld& World, FLocationId Home, int32 Species)
+	{
+		const uint64 Key = BeaFlockKey(Home, Species);
+		const int32 At = Algo::LowerBoundBy(World.Flocks, Key, BeaKeyOf);
+		if (!World.Flocks.IsValidIndex(At) || BeaKeyOf(World.Flocks[At]) != Key)
+		{
+			FSimFlock New;
+			New.Home = Home;
+			New.Species = (uint8)Species;
+			World.Flocks.Insert(New, At);
+		}
+		return World.Flocks[At];
+	}
+
+	// La plus vieille d'abord : c'est elle que l'on vend et que l'on tue. A egalite, le plus petit numero.
+	int32 BeaOldest(const FSimWorld& World, FLocationId Home, int32 Species)
+	{
+		int32 Best = INDEX_NONE;
+		for (int32 i = 0; i < World.Animals.Num(); ++i)
+		{
+			const FSimAnimal& A = World.Animals[i];
+			if (A.Home != Home || A.Species != Species || A.State != (uint8)EBeastState::Adult) { continue; }
+			if (Best == INDEX_NONE || A.BirthDay < World.Animals[Best].BirthDay) { Best = i; }
+		}
+		return Best;
+	}
+
+	void BeaGive(FSimWorld& World, FSimLocation& L, FGoodIndex Good, int32 Quantity)
+	{
+		if (!Good.IsValid() || Quantity <= 0) { return; }
+		SimStock::Add(World, L, Good, Quantity);
+		if (FSimGoodLedger* Ledger = SimStock::Ledger(World, Good)) { Ledger->Initial += Quantity; }
+	}
+
+	bool BeaIsWinter(int32 Month) { return Month >= 10 || Month <= 2; }   // novembre a mars : 150 jours
+
+	// Repas d'hiver encore a venir : le 1er de novembre, decembre, janvier, fevrier et mars.
+	int32 BeaMealsLeft(int32 Month) { return Month >= 10 ? 14 - Month : (Month <= 2 ? 2 - Month : 5); }
+
+	// Ce que mange une maison en un mois, en kg. Une jeune bete mange la moitie.
+	struct FBeaHerd { int32 WinterKg = 0, SummerKg = 0; };
+	void BeaCount(const FSimWorld& World, const FSimAnimal& A, FBeaHerd& H)
+	{
+		const FSpeciesDef& D = World.Beasts.Species[A.Species];
+		const int32 Halves = A.State == (uint8)EBeastState::Adult ? 2 : 1;
+		H.WinterKg += D.WinterFoodDg * 30 * Halves / 20;
+		H.SummerKg += D.SummerFoodDg * 30 * Halves / 20;
+	}
+	void BeaCount(const FSimWorld& World, const FSimFlock& F, FBeaHerd& H)
+	{
+		const FSpeciesDef& D = World.Beasts.Species[F.Species];
+		H.WinterKg += (2 * F.Adults + F.Young) * D.WinterFoodDg * 30 / 20;
+		H.SummerKg += (2 * F.Adults + F.Young) * D.SummerFoodDg * 30 / 20;
+	}
+
+	// La ration de la maison suit chaque arrivee et chaque depart ; le reste est recompte le 1er du mois.
+	void BeaRation(FSimWorld& World, const FSimAnimal& A, int32 Sign)
+	{
+		FBeaHerd H;
+		BeaCount(World, A, H);
+		World.HerdWinterKg.FindOrAdd(A.Home.Value) += Sign * H.WinterKg;
+	}
+
+	void BeaHerds(const FSimWorld& World, TMap<uint32, FBeaHerd>& Out)
+	{
+		for (const FSimAnimal& A : World.Animals) { BeaCount(World, A, Out.FindOrAdd(A.Home.Value)); }
+		for (const FSimFlock& F : World.Flocks) { BeaCount(World, F, Out.FindOrAdd(F.Home.Value)); }
+	}
+
+	// Une bete tuee : la peau, et la viande si elle se mange. Le sel d'abord : ce qui n'est pas sale se perdra.
+	void BeaMeat(FSimWorld& World, FSimLocation& L, int32 Species, int32 Count, bool bEat)
+	{
+		const FSpeciesDef& D = World.Beasts.Species[Species];
+		SimStock::Produce(World, L, World.Eco.Hide, D.Hides * Count);
+		const int32 Portions = bEat ? D.MeatPortions * Count : 0;
+		const int32 Per = FMath::Max(1, World.Beasts.SaltPerPortions);
+		const int32 Salt = SimStock::Consume(World, L, World.Eco.Salt, Portions / Per);
+		SimStock::Produce(World, L, World.Eco.SaltMeat, Salt * Per);
+		SimStock::Produce(World, L, World.Eco.Meat, Portions - Salt * Per);
+	}
+
+	// Les terres libres autour de la halle : prairies, landes, friches. La carte ne connait que les tuiles utiles :
+	// on prend la part libre de ce qu'elle connait, et on l'etend a tout le cercle. Sans carte : la moitie.
+	int32 BeaCommonsHa(const FSimWorld& World)
+	{
+		const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
+		if (!Hall) { return 0; }
+		const int64 R = World.Beasts.CommonsRadiusM;
+		int64 Known = 0, Free = 0;
+		for (int32 t = 0; World.Land.IsValid() && t < World.Land->Tiles.Num(); ++t)
+		{
+			const FSimLandTile& T = World.Land->Tiles[t];
+			for (int32 c = 0; c < SimLand::TileCells * SimLand::TileCells; ++c)
+			{
+				const int64 DX = ((int64)T.Tile.X * SimLand::TileCells + c % SimLand::TileCells) * SimLand::CellMeters - Hall->PositionMeters.X;
+				const int64 DY = ((int64)T.Tile.Y * SimLand::TileCells + c / SimLand::TileCells) * SimLand::CellMeters - Hall->PositionMeters.Y;
+				if (DX * DX + DY * DY > R * R) { continue; }
+				++Known;
+				Free += T.Cells[c].Use == ELandUse::Free ? 1 : 0;
+			}
+		}
+		const int64 CircleHa = R * R * 355 / 113 / 10000;
+		return (int32)(Known > 0 ? CircleHa * Free / Known : CircleHa / 2);
+	}
+
+	void BeaMeasureCommons(FSimWorld& World)
+	{
+		FSimCommons& C = World.Commons;
+		C.AreaHa = BeaCommonsHa(World);
+		C.HayLeftKg = (int32)FMath::Min<int64>((int64)C.AreaHa * World.Beasts.MeadowPerMille * World.Beasts.HayPerHa / BeaOne, MAX_int32);
+		C.Year = (int32)(World.Now / SimTime::Year);
+	}
+
+	// Une grosse bete meurt : fiche et stock ensemble.
+	void BeaDie(FSimWorld& World, uint32 Id, bool bEat)
+	{
+		const int32 At = BeaFind(World, Id);
+		if (At == INDEX_NONE) { return; }
+		const FSimAnimal Dead = World.Animals[At];
+		FSimLocation* L = SimStock::Find(World, Dead.Home);
+		if (Dead.State == (uint8)EBeastState::Adult && L)
+		{
+			World.Animals[At].BirthDay = MIN_int32;            // Destroy retire la plus vieille : c'est elle
+			SimStock::Destroy(World, *L, World.Eco.BeastGood[Dead.Species], 1);
+		}
+		else { World.Animals.RemoveAt(At); }
+		if (L && L->Kind == ELocationKind::House && L->Mouths > 0) { BeaMeat(World, *L, Dead.Species, 1, bEat); }
+	}
+
+	// Un repas d'un mois. De la paille pour moitie, du foin, puis le reste de la paille, et l'avoine en dernier.
+	void BeaFeed(FSimWorld& World)
+	{
+		const FAnimalRules& Rules = World.Beasts;
+		TMap<uint32, FBeaHerd> Herds;                           // recherche seulement : le parcours suit World.Locations
+		BeaHerds(World, Herds);
+		const FGoodIndex Oats = World.Eco.Crop[(int32)ECrop::Oats];
+		TMap<uint32, int32> Loss;                               // maison -> sante perdue
+		for (FSimLocation& L : World.Locations)
+		{
+			const FBeaHerd* H = Herds.Find(L.Id.Value);
+			if (!H || H->WinterKg <= 0 || L.Id == World.Eco.Hall) { continue; }   // a la halle, les gens du seigneur s'en chargent
+			int32 Need = H->WinterKg;
+			Need -= SimStock::Consume(World, L, World.Eco.Straw, Need * Rules.StrawMaxPerMille / BeaOne);
+			Need -= SimStock::Consume(World, L, World.Eco.Hay, Need);
+			Need -= SimStock::Consume(World, L, World.Eco.Straw, Need);
+			if (Need > 0)
+			{
+				const int32 Kg = SimStock::Consume(World, L, Oats, (Need * BeaOne + Rules.OatsWorthPerMille - 1) / Rules.OatsWorthPerMille);
+				Need = FMath::Max(0, Need - Kg * Rules.OatsWorthPerMille / BeaOne);
+			}
+			World.AnimalStats.FodderEatenKg += H->WinterKg - Need;
+			World.AnimalStats.MissingKg += Need;
+			World.AnimalStats.ShortHomes += Need * 20 > H->WinterKg ? 1 : 0;
+			Loss.Add(L.Id.Value, Need > 0 ? FMath::Max(1, Rules.StarveHealthMonth * Need / H->WinterKg) : -Rules.RecoverMonth);
+		}
+		TArray<uint32> Dead;
+		for (FSimAnimal& A : World.Animals)
+		{
+			const int32* Lost = Loss.Find(A.Home.Value);
+			if (!Lost) { continue; }
+			A.Health = (uint8)FMath::Clamp((int32)A.Health - *Lost, 0, 100);
+			if (A.Health == 0) { Dead.Add(A.Id); }
+		}
+		for (const uint32 Id : Dead)
+		{
+			FAnimalStats& S = World.AnimalStats;
+			if (World.Animals[BeaFind(World, Id)].Home == S.StoryHome && BeaToday(World) - S.StoryDay < 180) { ++S.StoryDead; }
+			++S.Starved;
+			BeaDie(World, Id, true);
+		}
+		for (FSimFlock& F : World.Flocks)
+		{
+			const int32* Lost = World.Beasts.Species[F.Species].WinterFoodDg > 0 ? Loss.Find(F.Home.Value) : nullptr;
+			if (!Lost) { continue; }
+			F.Health = (uint8)FMath::Clamp((int32)F.Health - *Lost, 0, 100);
+			if (F.Health > 0) { continue; }
+			const int32 Half = (F.Adults + 1) / 2;                 // un troupeau meurt par moities
+			World.AnimalStats.FlockStarved += Half + F.Young;
+			F.Adults = (uint16)(F.Adults - Half);
+			F.Young = 0;
+			F.Health = 30;
+		}
+	}
+
+	// La belle saison. Trop de betes affaiblit celles de TOUT LE MONDE, meme de qui n'en a qu'une.
+	void BeaPasture(FSimWorld& World)
+	{
+		const FAnimalRules& Rules = World.Beasts;
+		FBeaHerd All;
+		for (const FSimAnimal& A : World.Animals) { BeaCount(World, A, All); }
+		for (const FSimFlock& F : World.Flocks) { BeaCount(World, F, All); }
+		int64 FallowM2 = 0;
+		for (const FSimParcel& P : World.Parcels) { FallowM2 += P.AreaM2() / 3; }
+		const int64 Grass = (int64)World.Commons.AreaHa * (BeaOne - Rules.MeadowPerMille) / BeaOne * Rules.GrassPerHa + FallowM2 * Rules.FallowGrassPerHa / 10000;
+		World.Commons.LoadPerMille = (int32)FMath::Min<int64>((int64)All.SummerKg * 7 * BeaOne / FMath::Max<int64>(1, Grass), 100000);   // sept mois d'herbe
+		World.AnimalStats.WorstLoad = FMath::Max(World.AnimalStats.WorstLoad, World.Commons.LoadPerMille);
+		const int32 Over = World.Commons.LoadPerMille - BeaOne;
+		const int32 Change = Over > 0 ? -FMath::Min(Rules.OvergrazedHealth, Rules.OvergrazedHealth * Over / BeaOne) : Rules.RecoverMonth;
+		// L'herbe rase n'en tue aucune : l'ete, la sante ne descend pas sous 20.
+		for (FSimAnimal& A : World.Animals) { A.Health = (uint8)FMath::Clamp(A.Health + Change, FMath::Min(20, (int32)A.Health), 100); }
+		for (FSimFlock& F : World.Flocks) { F.Health = (uint8)FMath::Clamp(F.Health + Change, FMath::Min(20, (int32)F.Health), 100); }
+	}
+
+	void BeaProducts(FSimWorld& World, int32 Month)
+	{
+		const bool bGrass = !BeaIsWinter(Month);
+		const int32 Milk = BeaOne * BeaOne / FMath::Max(BeaOne, World.Commons.LoadPerMille) * (bGrass ? 4 : 1) / 4;
+		for (const FSimAnimal& A : World.Animals)
+		{
+			const FSpeciesDef& D = World.Beasts.Species[A.Species];
+			if (A.State != (uint8)EBeastState::Adult || A.Sex != 0 || D.CheesePerMonth <= 0) { continue; }
+			FSimLocation* L = SimStock::Find(World, A.Home);
+			if (L && L->Kind == ELocationKind::House) { SimStock::Produce(World, *L, World.Eco.Cheese, D.CheesePerMonth * Milk / BeaOne * A.Health / 100); }
+		}
+		for (const FSimFlock& F : World.Flocks)
+		{
+			const FSpeciesDef& D = World.Beasts.Species[F.Species];
+			FSimLocation* L = SimStock::Find(World, F.Home);
+			if (!L || L->Mouths == 0) { continue; }
+			if (Month == 5) { SimStock::Produce(World, *L, World.Eco.Wool, F.Adults * D.WoolPerYear); }
+			SimStock::Produce(World, *L, World.Eco.Eggs, F.Adults * D.EggsPerMonth * (bGrass ? 2 : 1) / 2);
+		}
+		// Ce qui ne se garde pas. En plein hiver, la viande tient au froid.
+		for (FSimLocation& L : World.Locations)
+		{
+			SimStock::Destroy(World, L, World.Eco.Eggs, SimStock::Count(L, World.Eco.Eggs) / 2);
+			if (Month >= 2 && Month <= 10) { SimStock::Destroy(World, L, World.Eco.Meat, (SimStock::Count(L, World.Eco.Meat) + 1) / 2); }
+			if (Month == 4) { SimStock::Destroy(World, L, World.Eco.Straw, SimStock::Count(L, World.Eco.Straw)); }   // la litiere de l'an dernier
+		}
+	}
+
+	void BeaSpring(FSimWorld& World)
+	{
+		const int32 Today = BeaToday(World);
+		const int32 Existing = World.Animals.Num();
+		for (int32 i = 0; i < Existing; ++i)
+		{
+			const FSimAnimal Mother = World.Animals[i];
+			const FSpeciesDef& D = World.Beasts.Species[Mother.Species];
+			if (Mother.Sex != 0 || Mother.State != (uint8)EBeastState::Adult || Mother.Home == World.Eco.Hall) { continue; }
+			if (BeaDraw(World, 1, Mother.Id, Today) >= D.BirthPerMille * Mother.Health / 100) { continue; }
+			FSimAnimal Calf;
+			Calf.Id = ++World.NextAnimalId;
+			Calf.Home = Mother.Home;
+			Calf.BirthDay = Today;
+			Calf.Sex = (uint8)BeaDraw(World, 2, Mother.Id, Today, 1);
+			Calf.Species = Calf.Sex == 1 && D.MaleSpecies != INDEX_NONE ? (uint8)D.MaleSpecies : Mother.Species;
+			Calf.State = (uint8)EBeastState::Young;
+			World.Animals.Add(Calf);
+			++World.AnimalStats.Births;
+		}
+		for (FSimFlock& F : World.Flocks)
+		{
+			// Il faut deux betes. Les fractions attendent dans Carry : trois brebis a 700 pour mille font deux agneaux, et le reste compte l'an prochain.
+			const int32 Born = F.Adults < 2 ? 0 : F.Adults * World.Beasts.Species[F.Species].BirthPerMille * F.Health / 100 + F.Carry;
+			F.Young = (uint16)FMath::Min(F.Young + Born / BeaOne, 1000);
+			F.Carry = (uint16)(Born % BeaOne);
+		}
+	}
+
+	bool BeaHasJob(const FSimWorld& World, const FNpcRecord& R, const TCHAR* Name)
+	{
+		const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
+		return Job && Job->Name == FName(Name);
+	}
+
+	// Le 1er novembre, avant le premier repas d'hiver.
+	void BeaAutumn(FSimWorld& World)
+	{
+		const FAnimalRules& Rules = World.Beasts;
+		for (FSimFlock& F : World.Flocks) { F.Adults = (uint16)(F.Adults + F.Young); F.Young = 0; }
+		World.Flocks.RemoveAll([](const FSimFlock& F) { return F.Adults == 0; });
+		RebuildHerds(World);
+		TSet<uint32> Breeders;
+		for (const FNpcRecord& R : World.Population) { if (BeaHasJob(World, R, TEXT("Breeder"))) { Breeders.Add(R.State.Home.Value); } }
+
+		for (FSimLocation& L : World.Locations)
+		{
+			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
+			auto Cull = [&](int32 Species, int32 KeepCount)
+			{
+				const FGoodIndex Good = World.Eco.BeastGood[Species];
+				const int32 Extra = (Good.IsValid() ? SimStock::Count(L, Good) : FlockCount(World, L.Id, Species)) - KeepCount;
+				if (Extra <= 0) { return; }
+				if (Good.IsValid()) { SimStock::Consume(World, L, Good, Extra); World.AnimalStats.Culled += Extra; }
+				else
+				{
+					BeaFlock(World, L.Id, Species).Adults = (uint16)KeepCount;
+					World.HerdWinterKg.FindOrAdd(L.Id.Value) -= Extra * World.Beasts.Species[Species].WinterFoodDg * 3;
+					World.AnimalStats.FlockCulled += Extra;
+				}
+				BeaMeat(World, L, Species, Extra, true);
+			};
+			// 1) La croissance de l'annee : on ne garde pas plus de betes que d'habitude.
+			for (int32 s = 0; s < Rules.Species.Num(); ++s)
+			{
+				Cull(s, s == EBeast::Sheep && Breeders.Contains(L.Id.Value) ? Rules.BreederFlock : Rules.Species[s].Keep);
+			}
+			// 2) Le foin suffira-t-il ? Chacun compare, et parie selon son caractere.
+			auto Ratio = [&]()
+			{
+				const int32 Need = WinterFodderKg(World, L.Id);
+				if (Need <= 0) { return 10 * BeaOne; }
+				const int32 Straw = FMath::Min(SimStock::Count(L, World.Eco.Straw), Need * Rules.StrawMaxPerMille / BeaOne);
+				return (int32)((int64)(SimStock::Count(L, World.Eco.Hay) + Straw) * BeaOne / Need);
+			};
+			const int32 First = Ratio();
+			if (First >= 900) { continue; }
+			const int32 Line = Rules.CullFloorPerMille + Rules.CullCautionPerMille * FMath::Clamp(HouseholdPrudence(World, L.Id), 0, 2000) / 2000;
+			if (First >= Line)
+			{
+				FAnimalStats& S = World.AnimalStats;
+				++S.Bets;
+				if (S.StoryDead == 0)
+				{
+					S.StoryHome = L.Id;
+					S.StoryDay = BeaToday(World);
+					S.StoryNeed = WinterFodderKg(World, L.Id);
+					S.StoryHave = (int32)((int64)S.StoryNeed * First / BeaOne);
+				}
+				continue;
+			}
+			Cull(EBeast::Sheep, 2);
+			for (int32 Guard = 0; Guard < 8 && Ratio() < Line; ++Guard)
+			{
+				// Une vache avant l'attelage. La derniere bete reste, a la grace de Dieu.
+				const int32 Cows = SimStock::Count(L, World.Eco.BeastGood[EBeast::Cow]), Oxen = SimStock::Count(L, World.Eco.BeastGood[EBeast::Ox]);
+				if (Cows > 1) { Cull(EBeast::Cow, Cows - 1); }
+				else if (Oxen > 1) { Cull(EBeast::Ox, Oxen - 1); }
+				else { break; }
+			}
+		}
+	}
+
+	void BeaAge(FSimWorld& World, int32 Month)
+	{
+		const int32 Today = BeaToday(World);
+		TArray<uint32> Old, Grown;
+		for (const FSimAnimal& A : World.Animals)
+		{
+			const FSpeciesDef& D = World.Beasts.Species[A.Species];
+			if (A.State == (uint8)EBeastState::Young) { if (Today - A.BirthDay >= D.MatureDays) { Grown.Add(A.Id); } continue; }
+			const int32 Life = (D.LifeYears - 2) * SimCalendar::DaysPerYear + BeaDraw(World, 3, A.Id, 0, 4 * SimCalendar::DaysPerYear);
+			if (Today - A.BirthDay >= Life) { Old.Add(A.Id); }
+		}
+		for (const uint32 Id : Grown)
+		{
+			// La jeune fiche laisse la place a une fiche adulte, creee avec sa ligne de stock par le seul chemin.
+			const int32 At = BeaFind(World, Id);
+			const FSimAnimal A = World.Animals[At];
+			World.Animals.RemoveAt(At);
+			FSimLocation* L = SimStock::Find(World, A.Home);
+			if (!L) { continue; }
+			SimStock::Produce(World, *L, World.Eco.BeastGood[A.Species], 1);
+			FSimAnimal& New = World.Animals.Last();
+			New.BirthDay = A.BirthDay;
+			New.Sex = A.Sex;
+			New.Health = A.Health;
+		}
+		for (const uint32 Id : Old) { ++World.AnimalStats.OldAge; BeaDie(World, Id, true); }
+
+		if (Month == 7 && BeaDraw(World, 4, 0, Today) < World.Beasts.PlaguePerMille)
+		{
+			TArray<uint32> Sick;
+			for (const FSimAnimal& A : World.Animals) { if (BeaDraw(World, 5, A.Id, Today) < World.Beasts.PlagueKillsPerMille) { Sick.Add(A.Id); } }
+			for (const uint32 Id : Sick) { ++World.AnimalStats.Plague; BeaDie(World, Id, false); }   // on n'en mange pas la viande
+		}
+	}
+}
+
+// =====================================================================
+//  Regles
+// =====================================================================
+FAnimalRules::FAnimalRules()
+{
+	auto Add = [this](const TCHAR* Name, const TCHAR* Good, int32 Weight, int32 Winter, int32 Summer, int32 Birth, int32 Life, int32 Meat, int32 Hides, int32 Keep, int32 StartPerMille, int32 StartCount) -> FSpeciesDef&
+	{
+		FSpeciesDef& D = Species.AddDefaulted_GetRef();
+		D.Name = Name;
+		D.Good = Good;                                          // TEXT("") : aucune marchandise
+		D.WeightKg = Weight;
+		D.WinterFoodDg = Winter;
+		D.SummerFoodDg = Summer;
+		D.BirthPerMille = Birth;
+		D.LifeYears = Life;
+		D.MeatPortions = Meat;
+		D.Hides = Hides;
+		D.Keep = Keep;
+		D.StartPerMille = StartPerMille;
+		D.StartCount = StartCount;
+		return D;
+	};
+	// Dans l'ordre de EBeast. Rations [P] : 8,5 kg de foin pour une grosse bete, 1,2 kg pour un mouton. Porcs et poules vivent de restes.
+	Add(TEXT("boeuf"), TEXT("Boeuf"), 400, 85, 100, 0, 15, 240, 4, 2, 0, 0).SpeedPerMille = 700;   // ceux du depart : FFarmRules::StartTeamPerMille
+	FSpeciesDef& Cow = Add(TEXT("vache"), TEXT("Vache"), 300, 85, 100, 700, 15, 240, 4, 2, 600, 1);
+	Cow.MaleSpecies = EBeast::Ox;
+	Cow.CheesePerMonth = 20;
+	FSpeciesDef& Horse = Add(TEXT("cheval"), TEXT("Cheval"), 400, 90, 100, 300, 20, 0, 4, 2, 0, 0);
+	Horse.MatureDays = 3 * SimCalendar::DaysPerYear;
+	Horse.SpeedPerMille = 1500;
+	Add(TEXT("mouton"), TEXT(""), 40, 12, 14, 700, 8, 40, 1, 4, 600, 3).WoolPerYear = 3;
+	Add(TEXT("porc"), TEXT(""), 80, 0, 0, 2000, 8, 100, 1, 2, 500, 2);
+	Add(TEXT("poule"), TEXT(""), 2, 0, 0, 1500, 5, 3, 0, 6, 800, 5).EggsPerMonth = 4;
+}
+
+bool AnimalsOn(const FSimWorld& World) { return CraftOn(World) && World.Beasts.bEnabled && World.Eco.BeastGood.Num() > 0; }
+
+int32 BeastOf(const FSimWorld& World, FGoodIndex Good)
+{
+	return Good.IsValid() && AnimalsOn(World) ? World.Eco.BeastGood.IndexOfByKey(Good) : INDEX_NONE;
+}
+
+void SimAnimals::Add(FSimWorld& World, FLocationId Home, int32 Species, int32 Count, int32 AgeDays)
+{
+	for (int32 k = 0; k < Count; ++k)
+	{
+		FSimAnimal A;
+		A.Id = ++World.NextAnimalId;
+		A.Home = Home;
+		A.BirthDay = BeaToday(World) - AgeDays;
+		A.Species = (uint8)Species;
+		A.Sex = Species == EBeast::Ox ? 1 : Species == EBeast::Cow ? 0 : (uint8)(A.Id & 1);
+		World.Animals.Add(A);                                   // numeros croissants : le tableau reste trie
+		BeaRation(World, A, +1);
+	}
+}
+
+void SimAnimals::Remove(FSimWorld& World, FLocationId Home, int32 Species, int32 Count)
+{
+	for (int32 k = 0; k < Count; ++k)
+	{
+		const int32 At = BeaOldest(World, Home, Species);
+		if (At == INDEX_NONE) { return; }
+		BeaRation(World, World.Animals[At], -1);
+		World.Animals.RemoveAt(At);
+	}
+}
+
+void SimAnimals::MoveHome(FSimWorld& World, FLocationId From, FLocationId To, int32 Species, int32 Count)
+{
+	for (int32 k = 0; k < Count; ++k)
+	{
+		const int32 At = BeaOldest(World, From, Species);
+		if (At == INDEX_NONE) { return; }
+		BeaRation(World, World.Animals[At], -1);
+		World.Animals[At].Home = To;
+		BeaRation(World, World.Animals[At], +1);
+	}
+}
+
+void RebuildHerds(FSimWorld& World)
+{
+	World.HerdWinterKg.Reset();
+	if (World.Animals.Num() + World.Flocks.Num() == 0) { return; }
+	TMap<uint32, FBeaHerd> Herds;
+	BeaHerds(World, Herds);
+	for (const TPair<uint32, FBeaHerd>& H : Herds) { if (H.Value.WinterKg > 0) { World.HerdWinterKg.Add(H.Key, H.Value.WinterKg); } }
+}
+
+int32 FlockCount(const FSimWorld& World, FLocationId Home, int32 Species)
+{
+	const uint64 Key = BeaFlockKey(Home, Species);
+	const int32 At = Algo::LowerBoundBy(World.Flocks, Key, BeaKeyOf);
+	return World.Flocks.IsValidIndex(At) && BeaKeyOf(World.Flocks[At]) == Key ? World.Flocks[At].Adults : 0;
+}
+
+int32 WinterFodderKg(const FSimWorld& World, FLocationId Home)
+{
+	return World.HerdWinterKg.FindRef(Home.Value) * BeaMealsLeft(SimCalendar::ToDate(World.Now).Month);
+}
+
+int32 HayMissingKg(const FSimWorld& World, const FSimLocation& Home)
+{
+	if (!AnimalsOn(World)) { return 0; }
+	const FAnimalRules& Rules = World.Beasts;
+	const int32 Need = (int32)((int64)WinterFodderKg(World, Home.Id) * Rules.HayMarginPerMille / BeaOne);
+	if (Need <= 0) { return 0; }
+	// Avant la moisson, on compte sur autant de paille que l'an dernier.
+	const FSimParcel* P = FindParcel(World, Home.Id);
+	const int32 Month = SimCalendar::ToDate(World.Now).Month;
+	const int32 Coming = P && Month >= 4 && Month <= 8 ? P->LastHarvest * Rules.StrawPerMilleGrain / BeaOne : 0;
+	const int32 Straw = FMath::Min(FMath::Max(Coming, SimStock::Count(Home, World.Eco.Straw)), Need * Rules.StrawMaxPerMille / BeaOne);
+	return FMath::Max(0, Need - Straw - SimStock::Count(Home, World.Eco.Hay));
+}
+
+int32 ManureBeasts(const FSimWorld& World, const FSimLocation& Home)
+{
+	int32 N = FlockCount(World, Home.Id, EBeast::Sheep) / 6;
+	for (const FGoodIndex Good : World.Eco.BeastGood) { if (Good.IsValid()) { N += SimStock::Count(Home, Good); } }
+	return N;
+}
+
+void SeedAnimals(FSimWorld& World)
+{
+	if (!AnimalsOn(World)) { return; }
+	const FAnimalRules& Rules = World.Beasts;
+	const int32 Today = BeaToday(World);
+	if (World.NextAnimalId == 0)
+	{
+		// Une vieille sauvegarde n'a que des lignes de stock : l'usure du boeuf devient son age, une seule fois.
+		for (FSimLocation& L : World.Locations)
+		{
+			// D'abord tout retirer, ensuite tout remettre : une ligne remise pourrait rejoindre une ligne pas encore lue, et compter deux fois.
+			TArray<FSimStockLine> Beasts;
+			for (int32 i = L.Stock.Num() - 1; i >= 0; --i)
+			{
+				if (BeastOf(World, L.Stock[i].GoodIndex) == INDEX_NONE) { continue; }
+				Beasts.Add(L.Stock[i]);
+				L.Stock.RemoveAt(i);
+			}
+			for (const FSimStockLine& Line : Beasts) { SimStock::AddWorn(World, L, Line.GoodIndex, Line.Quantity, Line.Durability); }
+		}
+	}
+	World.Flocks.Empty();
+	TSet<uint32> Breeders, Riders;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (BeaHasJob(World, R, TEXT("Breeder"))) { Breeders.Add(R.State.Home.Value); }
+		if (BeaHasJob(World, R, TEXT("Carter")) || BeaHasJob(World, R, TEXT("Merchant"))) { Riders.Add(R.State.Home.Value); }
+	}
+	for (FSimLocation& L : World.Locations)
+	{
+		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
+		const bool bBreeder = Breeders.Contains(L.Id.Value), bLand = bBreeder || FindParcel(World, L.Id) != nullptr;
+		for (int32 s = 0; s < Rules.Species.Num(); ++s)
+		{
+			const FSpeciesDef& D = Rules.Species[s];
+			int32 Chance = bLand ? D.StartPerMille : (s == EBeast::Hen ? Rules.LandlessHensPerMille : 0);
+			int32 Count = D.StartCount;
+			if (s == EBeast::Sheep && bBreeder) { Chance = BeaOne; Count = Rules.BreederFlock; }
+			if (s == EBeast::Horse && Riders.Contains(L.Id.Value)) { Chance = BeaOne; Count = 1; }
+			if (Count <= 0 || BeaDraw(World, 6 + s, L.Id.Value, 0) >= Chance) { continue; }
+			if (!World.Eco.BeastGood[s].IsValid()) { BeaFlock(World, L.Id, s).Adults = (uint16)Count; continue; }
+			BeaGive(World, L, World.Eco.BeastGood[s], Count);
+			for (int32 k = 1; k <= Count; ++k)
+			{
+				FSimAnimal& A = World.Animals[World.Animals.Num() - k];   // de tous les ages
+				A.BirthDay = Today - SimCalendar::DaysPerYear * 2 - BeaDraw(World, 20, A.Id, 0, (D.LifeYears - 4) * SimCalendar::DaysPerYear);
+			}
+		}
+	}
+	RebuildHerds(World);
+	for (FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House) { BeaGive(World, L, World.Eco.Hay, BeaIsWinter(SimCalendar::ToDate(World.Now).Month) ? WinterFodderKg(World, L.Id) : 0); } }
+	BeaMeasureCommons(World);
+}
+
+// =====================================================================
+//  Chaque nuit
+// =====================================================================
+void AnimalVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!AnimalsOn(World)) { return; }
+	if (World.Commons.Year < 0) { SeedAnimals(World); }        // une vieille sauvegarde
+	if (Date.DayOfMonth != 1) { return; }
+
+	// Une maison vide : les grosses betes adultes sont parties avec le stock (EmptyDeadHomes), les jeunes les suivent.
+	for (FSimAnimal& A : World.Animals)
+	{
+		const FSimLocation* L = A.State == (uint8)EBeastState::Young ? FindLocation(World, A.Home) : nullptr;
+		if (L && L->Kind == ELocationKind::House && L->Mouths == 0) { A.Home = World.Eco.Hall; }
+	}
+	World.Flocks.RemoveAll([&](const FSimFlock& F) { const FSimLocation* L = FindLocation(World, F.Home); return !L || L->Mouths == 0; });
+	RebuildHerds(World);
+
+	BeaAge(World, Date.Month);
+	if (Date.Month == 3) { BeaSpring(World); }
+	if (Date.Month == 5) { BeaMeasureCommons(World); }
+	if (Date.Month == 10) { BeaAutumn(World); RebuildHerds(World); }
+	if (BeaIsWinter(Date.Month)) { BeaFeed(World); } else { BeaPasture(World); }
+	BeaProducts(World, Date.Month);
+	RebuildHerds(World);
+
+	// Le sel : personne n'en fait au village. PROVISOIRE, voir FAnimalRules::SaltCarried.
+	if (FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall))
+	{
+		SimStock::Produce(World, *Hall, World.Eco.Salt, World.MouthsTotal * World.Beasts.SaltCarried / 100 + 1 - SimStock::Count(*Hall, World.Eco.Salt));
+	}
+}
+
+FIntPoint AnimalPosition(const FSimWorld& World, const FSimAnimal& Animal)
+{
+	const FSimLocation* Home = FindLocation(World, Animal.Home);
+	if (!Home) { return FIntPoint::ZeroValue; }
+	const FIntPoint At(Home->PositionMeters.X, Home->PositionMeters.Y);
+	const FSimDate Date = SimCalendar::ToDate(World.Now);
+	if (BeaIsWinter(Date.Month) || Date.Hour < 6 || Date.Hour >= 20) { return At; }
+	const FSimParcel* P = FindParcel(World, Animal.Home);
+	const FIntPoint Pasture = P ? P->CenterMeters() : At;
+	return Pasture + FIntPoint(BeaDraw(World, 30, Animal.Id, Date.Hour, 60) - 30, BeaDraw(World, 31, Animal.Id, Date.Hour, 60) - 30);
+}
+
+// =====================================================================
+//  Controle, bilan, sauvegarde
+// =====================================================================
+bool ValidateAnimals(const FSimWorld& World, FString& OutError)
+{
+	if (!AnimalsOn(World) || World.Commons.Year < 0) { return true; }
+	TMap<uint64, int32> Cards;
+	uint32 Last = 0;
+	for (const FSimAnimal& A : World.Animals)
+	{
+		if (A.Id <= Last || A.Id > World.NextAnimalId || A.Species >= World.Beasts.Species.Num() || !FindLocation(World, A.Home))
+		{
+			OutError = FString::Printf(TEXT("Bete %u : numero hors d'ordre, espece ou maison inconnue"), A.Id);
+			return false;
+		}
+		Last = A.Id;
+		if (A.State == (uint8)EBeastState::Adult) { ++Cards.FindOrAdd(BeaFlockKey(A.Home, A.Species)); }
+	}
+	for (const FSimLocation& L : World.Locations)
+	{
+		for (int32 s = 0; s < World.Eco.BeastGood.Num(); ++s)
+		{
+			if (!World.Eco.BeastGood[s].IsValid()) { continue; }
+			const int32 Have = Cards.FindRef(BeaFlockKey(L.Id, s)), Stock = SimStock::Count(L, World.Eco.BeastGood[s]);
+			if (Have != Stock)
+			{
+				OutError = FString::Printf(TEXT("Betes : lieu %u, espece %d, %d fiches mais %d en stock"), L.Id.Value, s, Have, Stock);
+				return false;
+			}
+		}
+	}
+	for (int32 i = 1; i < World.Flocks.Num(); ++i)
+	{
+		if (BeaKeyOf(World.Flocks[i - 1]) >= BeaKeyOf(World.Flocks[i])) { OutError = TEXT("Troupeaux hors d'ordre"); return false; }
+	}
+	return true;
+}
+
+FString DescribeAnimals(const FSimWorld& World)
+{
+	if (!AnimalsOn(World)) { return TEXT("Betes : coupees"); }
+	const FAnimalStats& S = World.AnimalStats;
+	FString T = TEXT("Betes :");
+	for (int32 s = 0; s < World.Beasts.Species.Num(); ++s)
+	{
+		int32 Adults = 0, Young = 0;
+		for (const FSimAnimal& A : World.Animals)
+		{
+			if (A.Species != s) { continue; }
+			if (A.State == (uint8)EBeastState::Adult) { ++Adults; } else { ++Young; }
+		}
+		for (const FSimFlock& F : World.Flocks) { if (F.Species == s) { Adults += F.Adults; Young += F.Young; } }
+		T += FString::Printf(TEXT(" %s %d et %d jeunes ;"), *World.Beasts.Species[s].Name.ToString(), Adults, Young);
+	}
+	T += FString::Printf(TEXT(" naissances %d, vieillesse %d, faim %d, epidemie %d, abattues %d ; petites : abattues %d, faim %d"),
+		S.Births, S.OldAge, S.Starved, S.Plague, S.Culled, S.FlockCulled, S.FlockStarved);
+	T += FString::Printf(TEXT("\nFourrage : communaux %d ha, charge %d (pire %d) pour mille ; foin fauche %lld t, mange %lld t, manque %lld t ; %d foyers-mois a court ; %d paris"),
+		World.Commons.AreaHa, World.Commons.LoadPerMille, S.WorstLoad, (long long)(S.HayCutKg / 1000), (long long)(S.FodderEatenKg / 1000), (long long)(S.MissingKg / 1000), S.ShortHomes, S.Bets);
+	if (S.StoryDead > 0)
+	{
+		T += FString::Printf(TEXT("\nHistoire : le foyer %u a parie le jour %d avec %d kg de fourrage pour %d ; %d grosses betes mortes de faim"),
+			S.StoryHome.Value, S.StoryDay, S.StoryHave, S.StoryNeed, S.StoryDead);
+	}
+	return T;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimAnimal& A) { return Ar << A.Id << A.Home << A.BirthDay << A.Species << A.Sex << A.Health << A.State; }
+FArchive& operator<<(FArchive& Ar, FSimFlock& F) { return Ar << F.Home << F.Adults << F.Young << F.Species << F.Health << F.Carry; }
+FArchive& operator<<(FArchive& Ar, FSimCommons& C) { return Ar << C.AreaHa << C.HayLeftKg << C.LoadPerMille << C.Year; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimConflict.cpp` (modifié)

L'envie compte les bêtes d'un voisin. Elle lit maintenant tout le troupeau, plus seulement les bœufs.

```diff
--- avant
+++ apres
@@ -93,5 +93,5 @@
 		const int32 Mouths = FMath::Max(1, (int32)Home.Mouths);
 		if (const FSimParcel* P = FindParcel(World, Home.Id)) { W.Harvest = P->LastHarvest / Mouths; W.Land = P->AreaM2() / Mouths; }
-		if (World.Eco.Team.IsValid()) { W.Beasts = SimStock::Count(Home, World.Eco.Team); }
+		if (World.Eco.Team.IsValid()) { W.Beasts = AnimalsOn(World) ? ManureBeasts(World, Home) : SimStock::Count(Home, World.Eco.Team); }
 		return W;
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCraft.cpp` (nouveau fichier)

Les places par métier, et ce qui s'use dans une maison.

```diff
--- avant
+++ apres
@@ -0,0 +1,250 @@
+#include "Sim/SimCraft.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimWeather.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Noms prefixes "Craft" : uniques dans le build unity.
+
+bool CraftOn(const FSimWorld& World) { return World.Craft.bEnabled; }
+
+bool IsJobOpen(const FSimWorld& World, int32 JobIndex)
+{
+	return World.Jobs.IsValidIndex(JobIndex) && (CraftOn(World) || JobIndex < CraftOldJobs);
+}
+
+int32 NumOpenJobs(const FSimWorld& World)
+{
+	if (!CraftOn(World)) { return FMath::Min(World.Jobs.Num(), CraftOldJobs); }
+	int32 N = World.Jobs.Num();
+	// Ni l'aventurier (on le devient) ni le journalier (faute de mieux) : personne n'en fait l'apprentissage ni le reve.
+	while (N > 0 && (World.Jobs[N - 1].WorkersPerThousand <= 0 || World.Jobs[N - 1].bLabourer)) { --N; }
+	return N;
+}
+
+int32 LabourerJob(const FSimWorld& World)
+{
+	return CraftOn(World) ? World.Jobs.IndexOfByPredicate([](const FSimJobDef& J) { return J.bLabourer; }) : INDEX_NONE;
+}
+
+void CountJobPlaces(const FSimWorld& World, int32 Inhabitants, TArray<int32>& Out)
+{
+	Out.SetNumZeroed(World.Jobs.Num());
+	const bool bOn = CraftOn(World);
+	for (int32 j = 0; j < World.Jobs.Num(); ++j)
+	{
+		if (!IsJobOpen(World, j)) { continue; }
+		const FSimJobDef& Job = World.Jobs[j];
+		// Coupee : la division tronquee d'avant. Allumee : au pour mille, au plus proche.
+		Out[j] = bOn ? (Inhabitants * FMath::Max(0, Job.WorkersPerThousand) + 500) / 1000 : Inhabitants * FMath::Max(0, Job.WorkersPerHundred) / 100;
+	}
+	const int32 Labourer = LabourerJob(World);
+	if (Labourer == INDEX_NONE || Inhabitants < World.Craft.EssentialFrom) { return; }
+	for (int32 j = 0; j < World.Jobs.Num(); ++j)
+	{
+		if (!World.Jobs[j].bEssential || Out[j] > 0) { continue; }
+		Out[j] = 1;                                                // pris sur les journaliers
+		Out[Labourer] = FMath::Max(0, Out[Labourer] - 1);
+	}
+}
+
+// =====================================================================
+//  Les besoins de la maison (section 8)
+// =====================================================================
+namespace
+{
+	int32 CraftNeedsAt(const FSimWorld& World, FLocationId Home)
+	{
+		return Algo::LowerBoundBy(World.HomeNeeds, Home.Value, [](const FSimHomeNeeds& N) { return N.Home.Value; });
+	}
+}
+
+const FSimHomeNeeds* FindHomeNeeds(const FSimWorld& World, FLocationId Home)
+{
+	const int32 At = CraftNeedsAt(World, Home);
+	return World.HomeNeeds.IsValidIndex(At) && World.HomeNeeds[At].Home == Home ? &World.HomeNeeds[At] : nullptr;
+}
+
+uint8 FoodGroupOf(const FSimWorld& World, FGoodIndex Good)
+{
+	const FSimEconomyIndex& E = World.Eco;
+	if (!Good.IsValid()) { return 0; }
+	if (Good == E.Soup) { return FoodGroup::Vegetable; }
+	if (Good == E.Meat || Good == E.SaltMeat || Good == E.Eggs) { return FoodGroup::Meat; }
+	if (Good == E.Cheese) { return FoodGroup::Dairy; }
+	return FoodGroup::Grain;
+}
+
+FGoodIndex CraftChooseFood(const FSimWorld& World, const FSimLocation& Home)
+{
+	const FSimHomeNeeds* N = CraftOn(World) ? FindHomeNeeds(World, Home.Id) : nullptr;
+	if (!N) { return FGoodIndex(); }
+	for (const FGoodIndex Food : World.Eco.Foods)
+	{
+		if ((N->Week & FoodGroupOf(World, Food)) == 0 && SimStock::Count(Home, Food) > 0) { return Food; }
+	}
+	return FGoodIndex();
+}
+
+void CraftNoteFood(FSimWorld& World, FLocationId Home, uint8 Group)
+{
+	if (!CraftOn(World)) { return; }
+	const int32 At = CraftNeedsAt(World, Home);
+	if (World.HomeNeeds.IsValidIndex(At) && World.HomeNeeds[At].Home == Home) { World.HomeNeeds[At].Week |= Group; }
+}
+
+void CraftVillageDay(FSimWorld& World)
+{
+	if (!CraftOn(World) || !World.Eco.IsReady()) { return; }
+	const FCraftRules& C = World.Craft;
+	const int64 Day = World.Now / SimTime::Day;
+	const bool bCold = World.Weather.IsValid() && World.Weather->DayAt(Day).MinTempDeciC < C.HeatBelowDeciC;
+	World.CraftStats.HeatDays += bCold ? 1 : 0;
+	World.HomeNeeds.RemoveAll([&](const FSimHomeNeeds& N) { const FSimLocation* L = FindLocation(World, N.Home); return !L || L->Mouths == 0; });
+	for (FSimLocation& L : World.Locations)                        // par Id croissant : le tableau reste trie
+	{
+		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
+		const int32 At = CraftNeedsAt(World, L.Id);
+		if (!World.HomeNeeds.IsValidIndex(At) || World.HomeNeeds[At].Home != L.Id)
+		{
+			// Une maison nouvelle : ses affaires ont deja servi. Un depart different par maison, sinon tout le village rachete le meme jour.
+			FSimHomeNeeds New;
+			New.Home = L.Id;
+			const uint64 H = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::CraftNeeds), L.Id.Value);
+			New.Cloth = (uint16)(H % C.ClothDays);
+			New.Shoes = (uint16)((H >> 16) % C.ShoeDays);
+			New.Days = (uint16)((H >> 32) % C.FurnitureDays);
+			New.LastWeek = FoodGroup::Grain | FoodGroup::Vegetable;
+			World.HomeNeeds.Insert(New, At);
+		}
+		FSimHomeNeeds& N = World.HomeNeeds[At];
+
+		uint8 Due = 0;
+		N.Cloth = (uint16)FMath::Min<int32>(N.Cloth + L.Mouths, MAX_uint16);
+		N.Shoes = (uint16)FMath::Min<int32>(N.Shoes + L.Mouths, MAX_uint16);
+		if (N.Cloth >= C.ClothDays) { N.Cloth = (uint16)(N.Cloth - C.ClothDays); Due |= HomeLack::Cloth; }
+		if (N.Shoes >= C.ShoeDays) { N.Shoes = (uint16)(N.Shoes - C.ShoeDays); Due |= HomeLack::Shoes; }
+		N.Days = (uint16)((N.Days + 1) % C.FurnitureDays);
+		if (N.Days % C.PotDays == 0) { Due |= HomeLack::Pot; }
+		if (N.Days % C.BarrelDays == 0) { Due |= HomeLack::Barrel; }
+		if (N.Days == 0) { Due |= HomeLack::Furniture; }
+		// Un bon habit dure plus longtemps : le jour ou il devrait etre use, il tient encore, plus ou moins souvent selon sa qualite.
+		for (int32 k = 0; Due != 0 && k < 4; ++k)
+		{
+			const int32 Life = World.Trade.Quality[(N.Made >> (2 * k)) & 3].LifePerMille;
+			if ((Due & (1 << k)) == 0 || Life <= 1000) { continue; }
+			const uint64 H = SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::CraftNeeds), L.Id.Value), (uint64)(Day * 8 + k));
+			FSimRandom Rng(H);
+			if (!Rng.ChancePerMille(1000000 / Life)) { Due &= (uint8)~(1 << k); }
+		}
+		N.Lack |= Due;
+		for (int32 k = 0; k < 5; ++k)
+		{
+			const uint8 Bit = (uint8)(1 << k);
+			World.CraftStats.Lacked[k] += (Due & Bit) ? 1 : 0;
+			const FSimStockLine* New = (N.Lack & Bit) && World.Eco.LackGood[k].IsValid()
+				? L.Stock.FindByPredicate([&](const FSimStockLine& S) { return S.GoodIndex == World.Eco.LackGood[k] && S.Quantity > 0; }) : nullptr;
+			const uint8 Quality = New ? New->Quality : 0;
+			if (New && SimStock::Consume(World, L, World.Eco.LackGood[k], 1) > 0)
+			{
+				if (k < 4) { N.Made = (uint8)((N.Made & ~(3 << (2 * k))) | (Quality << (2 * k))); }
+				if (Quality == (uint8)EQuality::Poor)               // un mauvais habit a deja vecu un tiers de sa vie
+				{
+					if (k == 0) { N.Cloth = (uint16)(N.Cloth + C.ClothDays * 3 / 10); }
+					if (k == 1) { N.Shoes = (uint16)(N.Shoes + C.ShoeDays * 3 / 10); }
+				}
+				N.Lack &= (uint8)~Bit;                             // le neuf remplace l'use
+				++World.CraftStats.Worn[k];
+			}
+		}
+
+		if (bCold)
+		{
+			// On garde toujours de quoi cuire : manger passe avant se chauffer.
+			const bool bFire = SimStock::Count(L, World.Eco.Wood) >= C.HeatWood + World.Economy.WoodPerCooking;
+			if (bFire) { World.CraftStats.HeatWood += SimStock::Consume(World, L, World.Eco.Wood, C.HeatWood); }
+			N.Cold = bFire ? 0 : (uint8)FMath::Min(255, N.Cold + 1);
+			World.CraftStats.ColdHomes += bFire ? 0 : 1;
+		}
+		else { N.Cold = 0; }
+
+		if (Day % 7 == 0)
+		{
+			const bool bPoor = FMath::CountBits((uint64)N.Week) <= 1;
+			N.PoorWeeks = bPoor ? (uint8)FMath::Min(255, N.PoorWeeks + 1) : 0;
+			World.CraftStats.PoorHomeWeeks += bPoor ? 1 : 0;
+			++World.CraftStats.HomeWeeks;
+			N.LastWeek = N.Week;
+			N.Week = 0;
+		}
+	}
+
+	if (SimCalendar::ToDate(World.Now).DayOfMonth != 1) { return; }
+	TArray<FNpcId> Sad;                                            // une emotion peut changer des tableaux : on choisit d'abord
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 12) { continue; }
+		const FSimHomeNeeds* N = FindHomeNeeds(World, R.State.Home);
+		if (N && (N->PoorWeeks >= C.PoorWeeks || (N->Cold >= C.ColdNights) || (bCold && (N->Lack & HomeLack::Cloth)))) { Sad.Add(R.Identity.Id); }
+	}
+	for (const FNpcId Id : Sad) { AddFeeling(World, Id, EEmotion::Grief, C.LackSadness, EFeelingCause::Lacking, 0); }
+}
+
+int32 CraftFrailPerMille(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimHomeNeeds* N = CraftOn(World) ? FindHomeNeeds(World, R.State.Home) : nullptr;
+	if (!N) { return 1000; }
+	const int32 Age = R.GetAgeYears(World.Now);
+	int32 P = 1000;
+	if (N->PoorWeeks >= World.Craft.PoorWeeks) { P = P * World.Craft.PoorFoodPerMille / 1000; }
+	if (N->Cold >= World.Craft.ColdNights && (Age < 5 || Age > 60)) { P = P * World.Craft.ColdFrailPerMille / 1000; }
+	return P;
+}
+
+int32 CraftFluPerMille(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimHomeNeeds* N = CraftOn(World) ? FindHomeNeeds(World, R.State.Home) : nullptr;
+	return N && (N->Lack & (HomeLack::Cloth | HomeLack::Shoes)) ? World.Craft.RagsFluPerMille : 1000;
+}
+
+int32 CraftCookPerMille(const FSimWorld& World, FLocationId Home)
+{
+	const FSimHomeNeeds* N = CraftOn(World) ? FindHomeNeeds(World, Home) : nullptr;
+	return N && (N->Lack & HomeLack::Pot) ? World.Craft.NoPotCookPerMille : 1000;
+}
+
+FString DescribeCraft(const FSimWorld& World)
+{
+	if (!CraftOn(World)) { return TEXT("Travail : phase 10A coupee"); }
+	const FCraftStats& S = World.CraftStats;
+	static const TCHAR* Names[5] = { TEXT("habits"), TEXT("chaussures"), TEXT("pots"), TEXT("tonneaux"), TEXT("meubles") };
+	FString T = TEXT("Besoins :");
+	for (int32 k = 0; k < 5; ++k)
+	{
+		int32 Now = 0;
+		for (const FSimHomeNeeds& N : World.HomeNeeds) { Now += (N.Lack >> k) & 1; }
+		T += FString::Printf(TEXT(" %s %lld remplaces sur %lld uses (%d foyers sur %d en manquent) ;"), Names[k], (long long)S.Worn[k], (long long)S.Lacked[k], Now, World.HomeNeeds.Num());
+	}
+	return T + FString::Printf(TEXT("\nFeu : %lld nuits froides, %lld buches, %lld foyers-nuits sans feu ; nourriture : %lld semaines pauvres sur %lld"),
+		(long long)S.HeatDays, (long long)S.HeatWood, (long long)S.ColdHomes, (long long)S.PoorHomeWeeks, (long long)S.HomeWeeks);
+}
+
+bool ValidateCraft(const FSimWorld& World, FString& OutError)
+{
+	for (int32 i = 0; i < World.HomeNeeds.Num(); ++i)
+	{
+		const FSimLocation* L = FindLocation(World, World.HomeNeeds[i].Home);
+		if (!L || L->Kind != ELocationKind::House || (i > 0 && World.HomeNeeds[i - 1].Home.Value >= World.HomeNeeds[i].Home.Value))
+		{
+			OutError = FString::Printf(TEXT("Besoins : ligne %d hors d'ordre ou sans maison"), i);
+			return false;
+		}
+	}
+	return true;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimHomeNeeds& N)
+{
+	return Ar << N.Home << N.Cloth << N.Shoes << N.Days << N.Lack << N.Week << N.LastWeek << N.PoorWeeks << N.Cold << N.Made;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

La fin d'une séance : la qualité de la pièce, l'expérience gagnée, la vitesse aux champs.

```diff
--- avant
+++ apres
@@ -3,4 +3,5 @@
 #include "Sim/SimBond.h"
 #include "Sim/SimWorld.h"
+#include "Sim/SimCraft.h"
 #include "Sim/SimUtility.h"
 #include "Sim/SimMind.h"
@@ -392,4 +393,9 @@
 				int32 Minutes = EmotionWorkMinutes(World, *R, A.Start, (int32)((A.End - A.Arrive) / DLMinute));
 				Minutes = (int32)((int64)Minutes * FamilyWorkPerMille(World, *R) / 1000);   // phase 8 : age, garde des petits, maladie
+				Minutes = (int32)((int64)Minutes * FieldSkillPerMille(World, *R) / 1000);   // phase 10A : un vieux paysan va plus vite
+				if (const FSimJobDef* Trade = FindJob(World, R->State.Job); Trade && Trade->bWorksLand)
+				{
+					TradePractice(World, *R, (int32)((A.End - A.Arrive) / DLMinute));
+				}
 				const FSimParcel* Field = FindParcel(World, A.Location);
 				const FLocationId FieldHome = Field ? Field->Home : FLocationId();
@@ -406,5 +412,9 @@
 			const bool bShop = Loc->Kind == ELocationKind::Workplace && World.Eco.IsReady();
 			const int64 Gain = bShop ? RecipeGain(World, *Loc, Recipe) : 0;   // avant de poser les sorties : elles pesent sur le prix
-			for (const FSimQuantity& Out : Recipe.Outputs) { SimStock::Produce(World, *Loc, Out.Good, Out.Quantity); }
+			for (const FSimQuantity& Out : Recipe.Outputs)
+			{
+				SimStock::ProduceMade(World, *Loc, Out.Good, Out.Quantity, bShop ? (uint8)CraftQuality(World, *Loc, *R, Recipe, Out.Good) : 0);
+			}
+			if (bShop) { TradePractice(World, *R, Recipe.DurationMinutes); TradeShopGain(World, Loc->Id); }
 			for (const FSimToolNeed& Tool : Recipe.Tools)      // outils uses, PAS consommes. L'outil a pu casser entre-temps : rien a user.
 			{
@@ -423,5 +433,10 @@
 
 	case ENpcActivity::Eat:
-		for (const FGoodIndex Food : World.Eco.Foods)          // du pain, sinon du potage
+	{
+		// Phase 10A : on varie quand on peut. Le reste de la liste sert si le premier choix manque.
+		TArray<FGoodIndex, TInlineAllocator<8>> Menu;
+		if (const FGoodIndex First = Loc && Loc->Kind == ELocationKind::House ? CraftChooseFood(World, *Loc) : FGoodIndex(); First.IsValid()) { Menu.Add(First); }
+		Menu.Append(World.Eco.Foods);
+		for (const FGoodIndex Food : Menu)                     // du pain, sinon du potage
 		{
 			if (!Loc || SimStock::Consume(World, *Loc, Food, 1) == 0) { continue; }
@@ -431,7 +446,9 @@
 			R->State.HungryDays = R->State.HungryDays > 0 ? R->State.HungryDays - 1 : 0;
 			Detail = 1;                                        // 0 = rien a manger : la faim reste
+			CraftNoteFood(World, R->State.Home, FoodGroupOf(World, Food));
 			break;
 		}
 		break;
+	}
 
 	case ENpcActivity::Relax:
@@ -445,4 +462,5 @@
 			PayMoney(*Home, *Loc, Price);
 			SimStock::Consume(World, *Loc, World.DrinkGood, 1);
+			CraftNoteFood(World, R->State.Home, FoodGroup::Drink);
 			FNpcNeed& Stress = R->Needs[(int32)ENeed::Stress];
 			Stress.SetValue(Stress.ValueAt(World.Now) - World.DailyLife.StressAfterBeer, World.Now);
@@ -637,4 +655,8 @@
 			// et les foyers ont change : on recommence, a la date d'aujourd'hui.
 			for (FSimLocation& L : World.Locations) { L.Stock.Empty(); L.Money = 0; }
+			World.Animals.Empty();
+			World.Flocks.Empty();
+			World.Commons = FSimCommons();
+			World.bTradesSeeded = false;
 			for (FSimGoodLedger& L : World.Ledger) { L.Initial = L.Produced = L.Consumed = L.Destroyed = 0; }
 			for (FSimParcel& P : World.Parcels) { InitParcelSoles(World, P, true); }
@@ -739,4 +761,7 @@
 	}
 
+	SeedAnimals(World);                                        // phase 10A
+	SeedTrades(World);
+
 	// 3) La halle : de quoi mener les foyers sans terre jusqu'a la moisson, et de tout un peu.
 	if (FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall))
@@ -895,5 +920,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidatePlayers(World, OutError)) { return false; }
+	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidatePlayers(World, OutError)) { return false; }
 
 	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp` (modifié)

La qualité entre dans la clé des lignes de stock et dans le prix. Une bête qui change de maison emmène sa fiche.

```diff
--- avant
+++ apres
@@ -2,4 +2,7 @@
 #include "Sim/SimWorld.h"
 #include "Sim/SimCalendar.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimAnimals.h"
+#include "Sim/SimTrade.h"
 
 
@@ -31,4 +34,7 @@
 }
 
+// La ligne seule, sans la fiche d'une bete : pour ce fichier.
+static void EcoAddLine(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, int32 Durability, uint8 Quality = 0);
+
 void SimStock::Add(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity)
 {
@@ -40,9 +46,21 @@
 {
 	if (!World.Catalog.IsValid() || !Good.IsValid() || Quantity <= 0) { return; }
+	// Phase 10A : une bete a aussi une fiche. Son usure devient son age, et sa ligne ne s'use plus.
+	if (const int32 Species = BeastOf(World, Good); Species != INDEX_NONE)
+	{
+		const int32 Max = World.Catalog->Good(Good).MaxDurability;
+		SimAnimals::Add(World, Location.Id, Species, Quantity, SimCalendar::DaysPerYear * (2 + FMath::Max(0, Max - Durability)));
+		Durability = Max;
+	}
+	EcoAddLine(World, Location, Good, Quantity, Durability);
+}
+
+void EcoAddLine(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, int32 Durability, uint8 Quality)
+{
 	// Une ligne par marchandise ET par usure. Une halle a des centaines d'outils neufs : une ligne chacun, et chaque prix
 	// demande coutait un parcours qui grandissait avec la ville (17 fois plus lent a mille foyers, vu au banc d'essai).
 	for (FSimStockLine& Line : Location.Stock)                 // ordre du tableau : deterministe
 	{
-		if (Line.GoodIndex == Good && Line.Durability == Durability)
+		if (Line.GoodIndex == Good && Line.Durability == Durability && Line.Quality == Quality)
 		{
 			Line.Quantity += Quantity;
@@ -55,4 +73,5 @@
 	Line.Quantity = Quantity;
 	Line.Durability = Durability;
+	Line.Quality = Quality;
 }
 
@@ -80,7 +99,16 @@
 }
 
+void SimStock::ProduceMade(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, uint8 Quality)
+{
+	if (Quality == 0 || !World.Catalog.IsValid() || !Good.IsValid() || Quantity <= 0) { Produce(World, Location, Good, Quantity); return; }
+	const int32 Max = World.Catalog->Good(Good).MaxDurability;
+	EcoAddLine(World, Location, Good, Quantity, Max > 0 ? FMath::Max(1, Max * World.Trade.Quality[Quality].LifePerMille / 1000) : Max, Quality);
+	if (FSimGoodLedger* L = Ledger(World, Good)) { L->Produced += Quantity; }
+}
+
 int32 SimStock::Consume(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity)
 {
 	const int32 Taken = Take(Location, Good, Quantity);
+	if (const int32 Species = Taken > 0 ? BeastOf(World, Good) : INDEX_NONE; Species != INDEX_NONE) { SimAnimals::Remove(World, Location.Id, Species, Taken); }
 	if (FSimGoodLedger* L = Ledger(World, Good)) { L->Consumed += Taken; }
 	return Taken;
@@ -90,4 +118,5 @@
 {
 	const int32 Taken = Take(Location, Good, Quantity);
+	if (const int32 Species = Taken > 0 ? BeastOf(World, Good) : INDEX_NONE; Species != INDEX_NONE) { SimAnimals::Remove(World, Location.Id, Species, Taken); }
 	if (FSimGoodLedger* L = Ledger(World, Good)) { L->Destroyed += Taken; }
 	return Taken;
@@ -104,5 +133,5 @@
 		if (Line.GoodIndex != Good) { ++i; continue; }
 		const int32 Part = FMath::Min(Line.Quantity, Quantity - Moved);
-		AddWorn(World, To, Good, Part, Line.Durability);       // To n'est pas From : Line reste valide
+		EcoAddLine(World, To, Good, Part, Line.Durability, Line.Quality);    // To n'est pas From : Line reste valide
 		Line.Quantity -= Part;
 		Moved += Part;
@@ -110,4 +139,5 @@
 		else { ++i; }
 	}
+	if (const int32 Species = Moved > 0 ? BeastOf(World, Good) : INDEX_NONE; Species != INDEX_NONE) { SimAnimals::MoveHome(World, From.Id, To.Id, Species, Moved); }
 	return Moved;
 }
@@ -127,5 +157,5 @@
 void SimStock::Wear(FSimWorld& World, FSimLocation& Location, int32 Line, int32 Amount, int32 Units)
 {
-	if (!Location.Stock.IsValidIndex(Line) || Amount <= 0 || Units <= 0) { return; }
+	if (!Location.Stock.IsValidIndex(Line) || Amount <= 0 || Units <= 0 || BeastOf(World, Location.Stock[Line].GoodIndex) != INDEX_NONE) { return; }   // une bete vieillit, elle ne s'use pas
 	if (Units < Location.Stock[Line].Quantity)
 	{
@@ -202,4 +232,9 @@
 
 	int32 EcoTeams(const FSimWorld& World, const FSimLocation& Home) { return SimStock::Count(Home, World.Eco.Team); }
+	// Une bete pour tirer la charrette : un boeuf, ou un cheval (phase 10A).
+	bool EcoHasCart(const FSimWorld& World, const FSimLocation& Home)
+	{
+		return EcoTeams(World, Home) > 0 || (AnimalsOn(World) && SimStock::Count(Home, World.Eco.BeastGood[EBeast::Horse]) > 0);
+	}
 
 	void EcoHomeWants(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, FEcoWants& Out)
@@ -223,12 +258,51 @@
 		// 2) Du bois pour le four.
 		const int32 Wood = SimStock::Count(Home, World.Eco.Wood);
-		const int32 WoodLow = 3 + Food.Mouths * E.WoodPer100MouthsDay * E.WoodLowDays / 100;
+		// Phase 10A : l'hiver, il faut aussi de quoi chauffer.
+		const int32 Month = CraftOn(World) ? SimCalendar::ToDate(World.Now).Month : 6;
+		const int32 HeatPerDay = Month <= 3 || Month >= 9 ? World.Craft.HeatWood : 0;
+		const int32 WoodLow = 3 + Food.Mouths * E.WoodPer100MouthsDay * E.WoodLowDays / 100 + (CraftOn(World) ? HeatPerDay * E.WoodLowDays : 0);
 		if (Wood < WoodLow && SimStock::Count(Hall, World.Eco.Wood) > 0)
 		{
 			FEcoWant& W = Out.AddDefaulted_GetRef();
 			W.Good = World.Eco.Wood;
-			W.Quantity = 3 + Food.Mouths * E.WoodPer100MouthsDay * E.WoodHighDays / 100 - Wood;
+			W.Quantity = 3 + Food.Mouths * E.WoodPer100MouthsDay * E.WoodHighDays / 100 + (CraftOn(World) ? HeatPerDay * E.WoodHighDays : 0) - Wood;
 			W.Urgency = 300 + 600 * (WoodLow - Wood) / WoodLow;   // sans credit : qui n'a pas d'argent ramasse du bois mort
 			W.Why = TEXT("acheter du bois");
+		}
+		// Phase 10A : apres le ventre et le feu, le reste. Jamais a credit, et la bourse doit rester pleine a moitie.
+		if (const FSimHomeNeeds* Needs = CraftOn(World) ? FindHomeNeeds(World, Home.Id) : nullptr)
+		{
+			auto Want = [&](FGoodIndex Good, int32 Quantity, int32 Urgency, int32 Keep, const TCHAR* Why)
+			{
+				if (!Good.IsValid() || SimStock::Count(Hall, Good) <= 0 || Purse < (int64)Keep * Quantity * EcoSellPrice(World, HallPrice(World, Good))) { return; }
+				FEcoWant& W = Out.AddDefaulted_GetRef();
+				W.Good = Good;
+				W.Quantity = Quantity;
+				W.Urgency = Urgency;
+				W.Why = Why;
+			};
+			if (!Parcel && Food.Portions < Food.Mouths * 2) { Want(World.Eco.Bread, Food.Mouths * 3, 700, 1, TEXT("acheter du pain")); }
+			static const int32 LackUrgency[5] = { 420, 400, 380, 260, 220 };
+			for (int32 k = 0; Needs->Lack != 0 && k < 5; ++k)
+			{
+				if (Needs->Lack & (1 << k)) { Want(World.Eco.LackGood[k], 1, LackUrgency[k], 2, TEXT("acheter pour la maison")); }
+			}
+			// Les betes : du foin avant et pendant l'hiver, du sel avant la Toussaint, une vache si la bourse est pleine.
+			if (Month >= 7 || Month <= 2)
+			{
+				if (const int32 Hay = HayMissingKg(World, Home); Hay > 0) { Want(World.Eco.Hay, Hay, 480, 0, TEXT("acheter du foin")); }
+			}
+			if ((Month == 8 || Month == 9) && SimStock::Count(Home, World.Eco.Salt) < 6 && FlockCount(World, Home.Id, EBeast::Pig) + FlockCount(World, Home.Id, EBeast::Sheep) > 0)
+			{
+				Want(World.Eco.Salt, 6, 350, 1, TEXT("acheter du sel"));
+			}
+			if (Parcel && AnimalsOn(World) && SimStock::Count(Home, World.Eco.BeastGood[EBeast::Cow]) == 0) 
+			{
+				const FSimHousePlan* Plan = FindHousePlan(World, Home.Id);
+				const bool bSaved = Plan && Plan->Saving == ESaving::Beast;   // il a mis de cote pour cela
+				Want(World.Eco.BeastGood[EBeast::Cow], 1, bSaved ? 450 : 240, bSaved ? 1 : 3, TEXT("acheter une vache"));
+			}
+			if (((Needs->Week | Needs->LastWeek) & FoodGroup::Meat) == 0) { Want(World.Eco.Meat, Food.Mouths, 200, 4, TEXT("acheter de la viande")); }
+			if (((Needs->Week | Needs->LastWeek) & FoodGroup::Dairy) == 0) { Want(World.Eco.Cheese, Food.Mouths, 200, 4, TEXT("acheter du fromage")); }
 		}
 		if (!Parcel) { return; }
@@ -363,5 +437,6 @@
 		if (WeightG > 0) { Q = FMath::Min(Q, RoomG / WeightG); }
 		if (Q <= 0) { return 0; }
-		const int64 Unit = EcoSellPrice(World, HallPrice(World, Good, -Q / 2));   // prix au milieu de l'achat
+		// Prix au milieu de l'achat. Phase 10A : une bonne faux vaut plus cher qu'une mauvaise.
+		const int64 Unit = FMath::Max<int64>(1, EcoSellPrice(World, HallPrice(World, Good, -Q / 2)) * QualityPricePerMille(World, Hall, Good, Q) / EcoOne);
 		Q = (int32)FMath::Min<int64>(Q, (To.Money + Credit) / Unit);
 		if (Q <= 0) { return 0; }
@@ -377,5 +452,5 @@
 		if (WeightG > 0) { Q = FMath::Min(Q, RoomG / WeightG); }
 		if (Q <= 0) { return 0; }
-		const int64 Unit = EcoBuyPrice(World, HallPrice(World, Good, Q / 2));
+		const int64 Unit = EcoBuyPrice(World, HallPrice(World, Good, Q / 2)) * QualityPricePerMille(World, From, Good, Q) / EcoOne;
 		if (Unit <= 0) { return 0; }                           // la halle n'en veut plus
 		Q = (int32)FMath::Min<int64>(Q, FMath::Max<int64>(0, Hall.Money) / Unit);
@@ -407,4 +482,14 @@
 		const int32 ExtraTeams = EcoTeams(World, Home) - World.Farm.KeepAnimals;
 		if (ExtraTeams > 0) { EcoSell(World, Home, Hall, World.Eco.Team, ExtraTeams, Room); }
+		if (AnimalsOn(World))
+		{
+			const int32 ExtraCows = SimStock::Count(Home, World.Eco.BeastGood[EBeast::Cow]) - 1;
+			if (ExtraCows > 0) { EcoSell(World, Home, Hall, World.Eco.BeastGood[EBeast::Cow], ExtraCows, Room); }
+			for (const FGoodIndex Good : { World.Eco.Wool, World.Eco.Hide }) { Room -= EcoSell(World, Home, Hall, Good, SimStock::Count(Home, Good), Room); }
+			for (const FGoodIndex Good : { World.Eco.Cheese, World.Eco.Eggs, World.Eco.Meat, World.Eco.SaltMeat })
+			{
+				Room -= EcoSell(World, Home, Hall, Good, SimStock::Count(Home, Good) - 7 * Food.Mouths, Room);   // une semaine pour la maison
+			}
+		}
 		OutG += LoadG - Room;
 
@@ -568,4 +653,5 @@
 		const int32 PerHundred = World.Eco.HallTarget.IsValidIndex(Good.Value) ? World.Eco.HallTarget[Good.Value] : 0;
 		if (PerHundred <= 0) { return 0; }
+		Value = Value * World.Eco.HallValue[Good.Value] / EcoOne;
 		Target = (int64)PerHundred * World.MouthsTotal / 100;
 	}
@@ -620,5 +706,12 @@
 	FHomeFood F;
 	F.Mouths = FMath::Max<int32>(1, Home.Mouths);
-	for (const FGoodIndex Food : World.Eco.Foods) { F.Portions += SimStock::Count(Home, Food); }
+	int32 Grain[(int32)ECrop::Count] = {};
+	const TArray<int8>& Role = World.Eco.FoodRole;
+	for (const FSimStockLine& Line : Home.Stock)                // un seul parcours : cette fonction est la plus appelee de l'economie
+	{
+		const int8 K = Line.GoodIndex.IsValid() && Role.IsValidIndex(Line.GoodIndex.Value) ? Role[Line.GoodIndex.Value] : 0;
+		if (K == 10) { F.Portions += Line.Quantity; }
+		else if (K > 0) { Grain[K] += Line.Quantity; }
+	}
 
 	const FSimParcel* Parcel = FindParcel(World, Home.Id);
@@ -626,5 +719,5 @@
 	for (int32 c = 1; c < (int32)ECrop::Count; ++c)
 	{
-		const int32 Stock = SimStock::Count(Home, World.Eco.Crop[c]);
+		const int32 Stock = Grain[c];
 		int32 Reserve = Parcel ? SeedReserveKg(World, *Parcel, (ECrop)c) : 0;
 		if ((ECrop)c == ECrop::Oats) { Reserve += FeedReserveKg(World, Home); }
@@ -665,4 +758,10 @@
 	const FSimLocation* Home = FindLocation(World, Record.State.Home);
 	if (!World.Eco.IsReady() || !Home || Home->Occupants > 0) { return FRecipeIndex(); }   // quelqu'un est deja au four
+	// Phase 10A : une nuit sans feu, et toujours pas de buches. On va aux fagots, plus pres que la halle.
+	if (World.Eco.Faggots.IsValid() && CraftOn(World) && Record.GetAgeYears(World.Now) >= E.CookMinAge && SimStock::Count(*Home, World.Eco.Wood) < World.Craft.HeatWood + E.WoodPerCooking)
+	{
+		const FSimHomeNeeds* Needs = FindHomeNeeds(World, Home->Id);
+		if (Needs && Needs->Cold > 0) { return World.Eco.Faggots; }
+	}
 	if (Food.Portions * 10 >= Food.Mouths * E.CookBelowTenths || Record.GetAgeYears(World.Now) < E.CookMinAge) { return FRecipeIndex(); }
 	const FRecipeIndex Recipe = FindHomeRecipe(World, *Home, Food, false);
@@ -697,5 +796,5 @@
 	{
 		const FSimParcel* Parcel = FindParcel(World, Home->Id);
-		const int32 LoadG = EcoTeams(World, *Home) > 0 ? E.CartLoadG : E.PersonLoadG;
+		const int32 LoadG = EcoHasCart(World, *Home) ? E.CartLoadG : E.PersonLoadG;
 
 		// Rentrer le grain battu : une charge pleine, ou ce qu'il y a si la maison a faim ou si le battage est fini.
@@ -727,4 +826,8 @@
 				EcoConsider(Best, Hall->Id, Home->Id, 250, TEXT("vendre une bete"));
 			}
+			if (AnimalsOn(World) && SimStock::Count(*Home, World.Eco.Wool) + SimStock::Count(*Home, World.Eco.Hide) >= 3)
+			{
+				EcoConsider(Best, Hall->Id, Home->Id, 260, TEXT("vendre de la laine et des peaux"));
+			}
 		}
 	}
@@ -763,5 +866,5 @@
 	FSimLocation* To = SimStock::Find(World, Destination);
 	if (!World.Eco.IsReady() || !From || !To || From == To) { return 0; }
-	const int32 LoadG = To->Kind == ELocationKind::House && EcoTeams(World, *To) > 0 ? World.Economy.CartLoadG : World.Economy.PersonLoadG;
+	const int32 LoadG = To->Kind == ELocationKind::House && EcoHasCart(World, *To) ? World.Economy.CartLoadG : World.Economy.PersonLoadG;
 
 	int32 Grams = 0;
@@ -795,8 +898,32 @@
 	E.Wood = Cat->FindGood(TEXT("Bois"));
 	E.HallTarget.SetNumZeroed(Cat->Goods.Num());
-	for (const FHallTarget& T : World.Economy.HallTargets)
-	{
-		const FGoodIndex Good = Cat->FindGood(T.Good);
-		if (Good.IsValid()) { E.HallTarget[Good.Value] = T.PerHundredMouths; }
+	E.HallValue.Init(EcoOne, Cat->Goods.Num());
+	auto AddTargets = [&](const TArray<FHallTarget>& Targets)
+	{
+		for (const FHallTarget& T : Targets)
+		{
+			const FGoodIndex Good = Cat->FindGood(T.Good);
+			if (Good.IsValid()) { E.HallTarget[Good.Value] = T.PerHundredMouths; E.HallValue[Good.Value] = T.ValuePerMille; }
+		}
+	};
+	AddTargets(World.Economy.HallTargets);
+	if (CraftOn(World))
+	{
+		AddTargets(World.Craft.HallTargets);
+		static const TCHAR* Lack[5] = { TEXT("Vetement"), TEXT("Chaussures"), TEXT("Pot"), TEXT("Tonneau"), TEXT("Meuble") };
+		for (int32 k = 0; k < 5; ++k) { E.LackGood[k] = Cat->FindGood(Lack[k]); }
+		E.Bread = Cat->FindGood(TEXT("Pain"));
+		E.Soup = Cat->FindGood(TEXT("Potage"));
+		E.Meat = Cat->FindGood(TEXT("Viande"));
+		E.SaltMeat = Cat->FindGood(TEXT("ViandeSalee"));
+		E.Cheese = Cat->FindGood(TEXT("Fromage"));
+		E.Eggs = Cat->FindGood(TEXT("Oeufs"));
+		E.Salt = Cat->FindGood(TEXT("Sel"));
+		E.Hay = Cat->FindGood(TEXT("Foin"));
+		E.Straw = Cat->FindGood(TEXT("Paille"));
+		E.Wool = Cat->FindGood(TEXT("Laine"));
+		E.Hide = Cat->FindGood(TEXT("Peau"));
+		E.BeastGood.Reset();
+		for (const FSpeciesDef& D : World.Beasts.Species) { E.BeastGood.Add(D.Good.IsNone() ? FGoodIndex() : Cat->FindGood(D.Good)); }
 	}
 
@@ -824,4 +951,5 @@
 			const FSimRecipeDef& R = Cat->Recipe(RI);
 			const bool bGivesWood = R.Outputs.ContainsByPredicate([&E](const FSimQuantity& Out) { return Out.Good == E.Wood; });
+			if (bGivesWood && Cat->Recipe(RI).Id == FName(TEXT("RamasserFagots"))) { E.Faggots = RI; continue; }
 			if (bGivesWood) { E.DeadWood = RI; }
 			else { E.HomeRecipes.Add(RI); }
@@ -832,4 +960,9 @@
 		for (const FSimQuantity& Out : Cat->Recipe(RI).Outputs) { E.Foods.AddUnique(Out.Good); }
 	}
+	for (const FGoodIndex Good : { E.Meat, E.SaltMeat, E.Cheese, E.Eggs }) { if (Good.IsValid()) { E.Foods.AddUnique(Good); } }   // phase 10A, apres le pain et le potage
+	E.FoodRole.Init(0, Cat->Goods.Num());
+	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { if (E.Crop[c].IsValid()) { E.FoodRole[E.Crop[c].Value] = (int8)c; } }
+	for (const FGoodIndex Food : E.Foods) { E.FoodRole[Food.Value] = 10; }
+	RebuildHerds(World);
 	for (const FSimLocation& L : World.Locations)
 	{
@@ -895,5 +1028,5 @@
 			const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
 			FSimLocation* Home = SimStock::Find(World, R.State.Home);
-			if (!Job || Job->CatalogJobIndex.IsValid() || Job->bWorksLand || !Home) { continue; }
+			if (!Job || !Job->bTownPaid || !Home) { continue; }
 			PayMoney(*Hall, *Home, FMath::Min(Wage, FMath::Max<int64>(0, Hall->Money)));
 		}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp` (modifié)

Le nom d'une tristesse nouvelle : « il manque de tout ».

```diff
--- avant
+++ apres
@@ -265,4 +265,5 @@
 		case EFeelingCause::HouseBurnt:       return World.Conflict.Fire.MinDays;
 		case EFeelingCause::TookLife:         return World.Conflict.Plot.GuiltDays;
+		case EFeelingCause::Lacking:          return 30;
 		case EFeelingCause::Contagion:
 			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
@@ -1857,5 +1858,5 @@
 		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
 		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation"), TEXT("le jeu"), TEXT("un metier refuse"),
-		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un") };
+		TEXT("la conversation d'un ami"), TEXT("croit a une liaison"), TEXT("un acte qui le degoute"), TEXT("la reussite d'un autre"), TEXT("une menace"), TEXT("on l'a vole ou saccage"), TEXT("sa maison a brule"), TEXT("a tue quelqu'un"), TEXT("il manque de tout") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
 	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFamily.cpp` (modifié)

Un accouchement est moins dangereux s'il y a un guérisseur debout au village.

```diff
--- avant
+++ apres
@@ -286,5 +286,5 @@
 			int32 Job = INDEX_NONE, BestTaste = Now;
 			FNpcId Master;
-			for (int32 J = 0; J < World.Jobs.Num(); ++J)
+			for (int32 J = 0; J < NumOpenJobs(World); ++J)
 			{
 				const int32 Taste = TradeTaste(World, R, J) * (J == Passion ? 3 : 1);
@@ -401,4 +401,5 @@
 	if (FamHungry(*M)) { Risk = Risk / 1000 * World.Family.MotherHungryPerMille; }
 	if (FamMidwife(World, *M)) { Risk = Risk / 1000 * World.Family.MidwifePerMille; }
+	if (HasHealer(World)) { Risk = Risk / 1000 * World.Trade.HealerBirthPerMille; }   // phase 10A
 	if (FamDraw(World.WorldSeed, 2, IdM.Value, IdChild.Value, 999999) < Risk)
 	{
@@ -640,6 +641,6 @@
 int32 PassionJob(const FSimWorld& World, const FNpcRecord& R)
 {
-	if (World.Jobs.Num() == 0 || FamDraw(R.Identity.Seed, 5, 0, 0) >= World.Family.PassionPerMille) { return INDEX_NONE; }
-	return FamDraw(R.Identity.Seed, 6, 0, 0, World.Jobs.Num() - 1);
+	if (NumOpenJobs(World) == 0 || FamDraw(R.Identity.Seed, 5, 0, 0) >= World.Family.PassionPerMille) { return INDEX_NONE; }
+	return FamDraw(R.Identity.Seed, 6, 0, 0, NumOpenJobs(World) - 1);
 }
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

L'ordre de la nuit : métiers, besoins, bêtes. Et la paille à la moisson, le foin en été.

```diff
--- avant
+++ apres
@@ -2,4 +2,6 @@
 #include "Sim/SimWorld.h"
 #include "Sim/SimTenure.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimAnimals.h"
 #include "Sim/SimBond.h"
 #include "Sim/SimArchive.h"
@@ -107,5 +109,6 @@
 		{
 			// Fin de la jachere : la terre s'est reposee, et le fumier des betes du foyer s'y ajoute.
-			const int32 Animals = FMath::Min(FarmTeams(World, FindLocation(World, P.Home)), Rules.MaxManureAnimals);
+			const FSimLocation* ManureHome = FindLocation(World, P.Home);
+			const int32 Animals = FMath::Min(ManureHome && AnimalsOn(World) ? ManureBeasts(World, *ManureHome) : FarmTeams(World, ManureHome), Rules.MaxManureAnimals);
 			const int32 Manure = (Rules.ManureGain + Animals * Rules.ManureGainPerAnimal) * S.Done / FarmOne;
 			S.Soil = (uint16)FMath::Min(FarmOne, S.Soil + (FarmOne - S.Soil) * Rules.RestPerMille / FarmOne + Manure);
@@ -169,4 +172,5 @@
 		const FGoodIndex Team = World.Eco.Team;
 		if (!Team.IsValid()) { return; }
+		if (AnimalsOn(World)) { AnimalVillageDay(World, Date); return; }   // phase 10A : des fiches, du foin
 		const FFarmRules& Rules = World.Farm;
 		const bool bFeed = Date.DayOfMonth == 1 && (Date.Month >= 10 || Date.Month <= 2);
@@ -255,4 +259,22 @@
 			if (bOwner) { Consider(0, EFarmStep::Clear, 1, Rules.Steps[(int32)EFarmStep::Clear].StakePerMille); }
 			return;
+		}
+		if (bOwner && !bLight && AnimalsOn(World) && Day >= World.Beasts.HayFirstDay && Day <= World.Beasts.HayLastDay && World.Commons.HayLeftKg > 0)
+		{
+			// La fenaison. Ce qui manque pour l'hiver, au plus ce qui reste sur pied.
+			const FRecipeIndex Recipe = World.Eco.FarmRecipe[(int32)EFarmStep::Hay];
+			const int32 Kg = Recipe.IsValid() ? FMath::Min(HayMissingKg(World, *Owner), World.Commons.HayLeftKg) : 0;
+			const int32 Session = Kg > 0 ? World.Catalog->Recipe(Recipe).DurationMinutes : 0;
+			const int32 Left = Kg > 0 ? (int32)((int64)Kg * World.Beasts.HayMinutesPerHa / World.Beasts.HayPerHa * FarmOne / FMath::Max(1, FarmSpeed(World, Recipe, Where))) : 0;
+			if (Left > Place->Occupants * Session && World.Beasts.HayUrgency > Best.Urgency)
+			{
+				Best.Place = P.Place;
+				Best.Step = EFarmStep::Hay;
+				Best.Recipe = Recipe;
+				Best.Minutes = FMath::Clamp(Left, 60, Session);
+				Best.Urgency = World.Beasts.HayUrgency;
+				Best.bHelp = false;
+				Best.Owner = P.Home;
+			}
 		}
 		for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
@@ -370,5 +392,5 @@
 int32 FeedReserveKg(const FSimWorld& World, const FSimLocation& Home)
 {
-	const int32 Animals = FarmTeams(World, &Home);
+	const int32 Animals = AnimalsOn(World) ? 0 : FarmTeams(World, &Home);   // phase 10A : du foin et de la paille
 	if (Animals == 0) { return 0; }
 	// Repas d'hiver encore a venir : le 1er de novembre, decembre, janvier, fevrier, mars. Reserve constituee des la moisson.
@@ -518,4 +540,17 @@
 	}
 
+	if (Step == EFarmStep::Hay)
+	{
+		if (!bOwner || !AnimalsOn(World)) { return false; }
+		const int64 Useful = (int64)Minutes * FarmSpeed(World, Recipe, Look) / FarmOne;
+		const int32 Kg = (int32)FMath::Min<int64>(World.Commons.HayLeftKg, Useful * World.Beasts.HayPerHa / FMath::Max(1, World.Beasts.HayMinutesPerHa));
+		if (Kg <= 0) { return false; }
+		World.Commons.HayLeftKg -= Kg;
+		World.AnimalStats.HayCutKg += Kg;
+		SimStock::Produce(World, *Owner, World.Eco.Hay, Kg);
+		WearTools();
+		return true;
+	}
+
 	const int32 Sole = FarmSoleFor(World, P, Step, Day);
 	if (Sole == INDEX_NONE) { return false; }                  // fini par un autre pendant ce temps
@@ -529,4 +564,5 @@
 		S.SheafKg = (uint16)(S.SheafKg - Kg);
 		SimStock::Produce(World, *Place, World.Eco.Crop[(int32)S.SheafCrop], Kg);
+		if (AnimalsOn(World)) { SimStock::Produce(World, *Owner, World.Eco.Straw, Kg * World.Beasts.StrawPerMilleGrain / FarmOne); }
 	}
 	else
@@ -724,4 +760,6 @@
 	OutlawVillageDay(World);                                   // phase 9C : haro, camps
 	ConflictVillageDay(World);                                 // phase 9 : le premier du mois, envies et griefs
+	TradeVillageDay(World, Date);                              // phase 10A : metiers, ateliers, projets
+	CraftVillageDay(World);                                    // phase 10A : ce qui s'use, le feu, le manque
 	EmptyDeadHomes(World);
 
@@ -768,4 +806,5 @@
 	case EFarmStep::Rest:    return TEXT("repos");
 	case EFarmStep::Clear:   return TEXT("defrichage");
+	case EFarmStep::Hay:     return TEXT("fenaison");
 	default:                 return TEXT("?");
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFieldView.cpp` (modifié)

Ce que le joueur voit d'un champ. Deux corrections : la vitesse d'un vieux paysan, et le foin qui faisait paraître le blé moissonné.

```diff
--- avant
+++ apres
@@ -102,5 +102,5 @@
 		const FSimParcel* P = ::FindParcel(World, A.Location);
 		if (!P) { continue; }
-		const int32 Sole = Step == EFarmStep::Clear ? 0 : FarmSoleFor(World, *P, Step, Day);
+		const int32 Sole = Step == EFarmStep::Clear || Step == EFarmStep::Hay ? 0 : FarmSoleFor(World, *P, Step, Day);
 		if (Sole == INDEX_NONE) { continue; }               // plus rien a faire la-bas : la seance finira sans rien changer
 		FSimFieldWorkerView& W = New.Workers.AddDefaulted_GetRef();
@@ -110,5 +110,6 @@
 		W.Place = P->Place.Value;
 		W.Look = R.Identity.AppearanceSeed;
-		W.Rate = FarmWorkRatePerMinute(World, R, A.RecipeIndex, *P, Sole, Step);
+		W.Rate = (int32)((int64)FarmWorkRatePerMinute(World, R, A.RecipeIndex, *P, Sole, Step) * FieldSkillPerMille(World, R) / 1000);   // un vieux paysan va plus vite
+		if (Step == EFarmStep::Hay) { W.Rate = 0; }            // phase 10A : il fauche le pre commun. Sans cela, son ble paraissait moissonne en juin
 		W.Step = Step;
 		W.Sole = (uint8)Sole;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHealth.cpp` (modifié)

Le guérisseur : six visites par jour, payées, et il reste chez lui s'il est malade. La grippe préfère ceux qui n'ont pas d'habits.

```diff
--- avant
+++ apres
@@ -80,5 +80,6 @@
 		const FDiseaseDef& D = World.Health.Diseases[Disease];
 		if (!HeaInSeason(D, SimCalendar::ToDate(World.Now).DayOfYear)) { return; }   // la dysenterie s'arrete avec l'ete, la grippe avec l'hiver
-		const int32 Chance = (bHome ? D.HomePerMille : D.MeetPerMille) * Scale / 1000;
+		int32 Chance = (bHome ? D.HomePerMille : D.MeetPerMille) * Scale / 1000;
+		if (Disease == 0) { Chance = Chance * CraftFluPerMille(World, *World.FindNpc(Healthy)) / 1000; }   // phase 10A : la grippe aime ceux qui n'ont pas d'habits
 		if (HeaDraw(World, Use, SimSeed::Combine(Healthy.Value, Sick.Value), (uint64)HeaToday(World)) < Chance) { CatchDisease(World, Healthy, Disease, Sick); }
 	}
@@ -285,5 +286,6 @@
 	const FSimIllness I = World.Illnesses[At];
 	const FDiseaseDef& D = World.Health.Diseases[I.Disease];
-	const int32 L = IllnessLethality(World.Health, D, R->GetAgeYears(World.Now), R->State.HungryDays > 0, I.CareHours, D.DurationDays * World.Health.CareHoursPerDay);
+	const int32 L = FMath::Min(World.Health.LethalMaxPerMille, CraftFrailPerMille(World, *R)   // phase 10A : le froid, une nourriture pauvre
+		* IllnessLethality(World.Health, D, R->GetAgeYears(World.Now), R->State.HungryDays > 0, I.CareHours, D.DurationDays * World.Health.CareHoursPerDay) / 1000);
 	if (HeaDraw(World, 31, Id.Value, (uint64)I.StartMinute) < L)
 	{
@@ -322,5 +324,6 @@
 	if (R.GetAgeYears(World.Now) < 12) { return; }
 	const FSimLocation* Home = FindLocation(World, R.State.Home);
-	if (!Home) { return; }
+	if (!Home || !HealerCanVisit(World, R)) { return; }          // phase 10A : six malades par jour, pas plus
+	const bool bHealer = IsHealer(World, R);
 	const int32 N = World.Illnesses.Num();
 	const int32 Start = (int32)(SimSeed::Combine(R.Identity.Id.Value, (uint64)HeaToday(World)) % (uint64)N);
@@ -332,12 +335,12 @@
 		const FNpcRecord* S = World.FindNpc(I.Npc);
 		if (!S || I.Npc == R.Identity.Id || I.CareToday >= H.CareHoursPerDay || !HeaVisible(World, I) || I.Severity == (uint8)EIllnessSeverity::Light) { continue; }
-		if (TalkOn(World) && S->State.Home != R.State.Home && !KnowsSick(World, R.Identity.Id, I.Npc)) { continue; }   // phase 8C : on ne soigne que ce que l'on sait
+		if (!bHealer && TalkOn(World) && S->State.Home != R.State.Home && !KnowsSick(World, R.Identity.Id, I.Npc)) { continue; }   // phase 8C : on ne soigne que ce que l'on sait
 		const FSimLocation* At = FindLocation(World, S->State.Home);
 		const int32 Opinion = GetOpinion(World, R.Identity.Id, I.Npc, World.Now);
-		if (!At || Opinion <= 0) { continue; }
+		if (!At || (Opinion <= 0 && !bHealer)) { continue; }          // le guerisseur, on vient le chercher
 		// Aucun ordre « famille, puis voisins » : l'opinion et la distance suffisent.
 		const FIntVector D = At->PositionMeters - Home->PositionMeters;
 		const int32 Meters = FMath::Abs(D.X) + FMath::Abs(D.Y);
-		int64 Pull = FMath::Min(One, Opinion * H.CarePerOpinion);
+		int64 Pull = bHealer ? One : FMath::Min(One, Opinion * H.CarePerOpinion);
 		if (I.Severity == (uint8)EIllnessSeverity::Strong) { Pull = Pull * 700 / 1000; }
 		Pull = Pull * H.CareDistanceMeters / (H.CareDistanceMeters + Meters);
@@ -406,5 +409,7 @@
 		}
 	}
-	{ World.Illnesses[Best].CareHours = (uint8)FMath::Min(255, World.Illnesses[Best].CareHours + (bFed ? Hours : Hours / 2)); }
+	{ World.Illnesses[Best].CareHours = (uint8)FMath::Min(255, World.Illnesses[Best].CareHours + (bFed ? Hours : Hours / 2) * (IsHealer(World, *C) ? World.Trade.HealerCarePerMille : 1000) / 1000); }
+	const bool bHealer = IsHealer(World, *C);
+	NoteHealerVisit(World, *C, S->State.Home);
 
 	++World.HealthStats.CareGiven;
@@ -416,5 +421,5 @@
 	// Une visite de deux heures est une rencontre. Au taux « meme maison », les parents qui soignent portaient la peste de maison
 	// en maison : 32 % de morts dans un cas sur dix, meme avec 6 pour mille par rencontre. Ceux de la maison sont deja exposes la nuit.
-	if (bGuest) { HeaExpose(World, Carer, Patient, 32, false, 1000); }
+	if (bGuest) { HeaExpose(World, Carer, Patient, 32, false, bHealer ? World.Trade.HealerExposePerMille : 1000); }
 	return true;
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp` (modifié)

La fiche montre le métier, la vitesse, l'atelier, la fonction et le projet du foyer.

```diff
--- avant
+++ apres
@@ -185,4 +185,5 @@
 	if (World.Bond.bEnabled) { Text += FormatBondSheet(World, Id) + TEXT("\n") + FormatCoupleSheet(World, Id) + TEXT("\n"); }   // phase 8
 	if (FamilyOn(World)) { Text += FormatFamilySheet(World, Id) + TEXT("\n"); }
+	Text += FormatTradeSheet(World, Id);                       // phase 10A ; vide si elle est coupee
 	if (HealthOn(World)) { Text += FormatHealthSheet(World, Id) + TEXT("\n"); }
 	if (TalkOn(World)) { Text += FormatTalkSheet(World, Id) + TEXT("\n"); }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlaces.cpp` (modifié)

Le tableau des 24 métiers, et les ateliers qu'une vieille sauvegarde n'a pas.

```diff
--- avant
+++ apres
@@ -2,4 +2,5 @@
 #include "Sim/SimWorld.h"
 #include "Sim/SimOutlaw.h"
+#include "Sim/SimCraft.h"
 #include "Sim/SimArchive.h"
 
@@ -107,5 +108,5 @@
 	// CatalogJob : la ligne du catalogue (Content/SimCatalog/Jobs.json) qui donne les recettes.
 	// NAME_None : metier sans recette pour l'instant (le marchand attend la phase C, le garde la phase F).
-	auto AddJob = [&Jobs](const TCHAR* Name, int32 WorkersPerHundred, FName CatalogJob, FName PlaceType)
+	auto AddJob = [&Jobs](const TCHAR* Name, int32 WorkersPerHundred, int32 WorkersPerThousand, FName CatalogJob, FName PlaceType)
 		{
 			FSimJobDef Job;
@@ -113,4 +114,5 @@
 			Job.Name = Name;
 			Job.WorkersPerHundred = WorkersPerHundred;
+			Job.WorkersPerThousand = WorkersPerThousand;
 			Job.CatalogJob = CatalogJob;
 			Job.PlaceType = PlaceType;
@@ -120,13 +122,53 @@
 	// Presque tout le monde cultive. Les autres sont ce que la ville peut occuper : une faux dure neuf ans, un forgeron en nourrit beaucoup.
 	// ORDRE FIGE : les Id sont sauvegardes dans les dossiers. Ajouter a la FIN uniquement.
-	AddJob(TEXT("Farmer"), 45, TEXT("Farmer"), TEXT("Farm"));
+	AddJob(TEXT("Farmer"), 45, 450, TEXT("Farmer"), TEXT("Farm"));
 	Jobs.Last().bWorksLand = true;
-	AddJob(TEXT("Woodcutter"), 4, TEXT("Woodcutter"), TEXT("WoodCamp"));
-	AddJob(TEXT("Smith"), 2, TEXT("Smith"), TEXT("Forge"));
-	AddJob(TEXT("Merchant"), 3, NAME_None, TEXT("Market"));
-	AddJob(TEXT("Guard"), 3, NAME_None, TEXT("Barracks"));
+	AddJob(TEXT("Woodcutter"), 4, 30, TEXT("Woodcutter"), TEXT("WoodCamp"));
+	AddJob(TEXT("Smith"), 2, 12, TEXT("Smith"), TEXT("Forge"));
+	Jobs.Last().bEssential = true;
+	AddJob(TEXT("Merchant"), 3, 8, NAME_None, TEXT("Market"));
+	Jobs.Last().bTownPaid = true;
+	AddJob(TEXT("Guard"), 3, 20, NAME_None, TEXT("Barracks"));
+	Jobs.Last().bTownPaid = true;
 	// Ajoutes pour le catalogue de la phase 0 (a la FIN : les Id 1 a 5 ne bougent pas).
-	AddJob(TEXT("Miner"), 2, TEXT("Miner"), TEXT("Mine"));
-	AddJob(TEXT("Innkeeper"), 2, TEXT("Innkeeper"), TEXT("Tavern"));
+	AddJob(TEXT("Miner"), 2, 15, TEXT("Miner"), TEXT("Mine"));
+	AddJob(TEXT("Innkeeper"), 2, 8, TEXT("Innkeeper"), TEXT("Tavern"));
+	// Phase 10A : les metiers qui font vivre un village. 0 pour cent : ils n'existent pas si la phase est coupee.
+	auto AddCraft = [&AddJob](const TCHAR* Name, int32 PerThousand, FName PlaceType) { AddJob(Name, 0, PerThousand, Name, PlaceType); };
+	AddCraft(TEXT("Miller"), 3, TEXT("Mill"));
+	Jobs.Last().bEssential = true;
+	AddCraft(TEXT("Baker"), 4, TEXT("Bakery"));
+	AddCraft(TEXT("Butcher"), 2, TEXT("Butchery"));
+	AddCraft(TEXT("Breeder"), 8, TEXT("Barn"));
+	AddCraft(TEXT("Brewer"), 3, TEXT("Brewery"));
+	AddCraft(TEXT("Carpenter"), 6, TEXT("Carpentry"));
+	AddCraft(TEXT("Weaver"), 10, TEXT("Weavery"));
+	AddCraft(TEXT("Tanner"), 2, TEXT("Tannery"));
+	AddCraft(TEXT("Cobbler"), 3, TEXT("Cobblery"));
+	AddCraft(TEXT("Potter"), 2, TEXT("Pottery"));
+	auto AddPaid = [&AddJob, &Jobs](const TCHAR* Name, int32 PerThousand, FName PlaceType) { AddJob(Name, 0, PerThousand, NAME_None, PlaceType); Jobs.Last().bTownPaid = true; };
+	AddPaid(TEXT("Healer"), 2, TEXT("Infirmary"));
+	Jobs.Last().bEssential = true;
+	AddPaid(TEXT("Teacher"), 1, TEXT("School"));
+	AddPaid(TEXT("Carter"), 5, TEXT("Stable"));
+	AddPaid(TEXT("Peddler"), 2, NAME_None);
+	AddPaid(TEXT("Soldier"), 3, NAME_None);
+	AddJob(TEXT("Labourer"), 0, 11, NAME_None, NAME_None);         // il travaille aux champs des autres
+	Jobs.Last().bLabourer = true;
+	AddJob(TEXT("Adventurer"), 0, 0, NAME_None, NAME_None);        // zero place : on le devient (phase 10D). TOUJOURS le dernier a zero place
+	// Ce que l'on pense d'un metier, ce que l'on en craint, et s'il faut des bras.
+	struct FView { const TCHAR* Name; int32 Prestige; int32 Risk; bool bHard; };
+	static const FView Views[] = {
+		{ TEXT("Farmer"), 450, 60, true }, { TEXT("Woodcutter"), 300, 250, true }, { TEXT("Smith"), 700, 150, true }, { TEXT("Merchant"), 700, 100, false },
+		{ TEXT("Guard"), 550, 350, true }, { TEXT("Miner"), 250, 450, true }, { TEXT("Innkeeper"), 550, 80, false }, { TEXT("Miller"), 600, 100, true },
+		{ TEXT("Baker"), 600, 40, false }, { TEXT("Butcher"), 500, 80, true }, { TEXT("Breeder"), 450, 80, true }, { TEXT("Brewer"), 550, 40, false },
+		{ TEXT("Carpenter"), 600, 150, true }, { TEXT("Weaver"), 450, 20, false }, { TEXT("Tanner"), 250, 100, true }, { TEXT("Cobbler"), 450, 20, false },
+		{ TEXT("Potter"), 400, 30, false }, { TEXT("Healer"), 800, 200, false }, { TEXT("Teacher"), 800, 10, false }, { TEXT("Carter"), 400, 200, true },
+		{ TEXT("Peddler"), 300, 250, false }, { TEXT("Soldier"), 500, 500, true }, { TEXT("Labourer"), 150, 100, true }, { TEXT("Adventurer"), 500, 700, true },
+	};
+	for (FSimJobDef& J : Jobs)
+	{
+		for (const FView& V : Views) { if (J.Name == V.Name) { J.Prestige = V.Prestige; J.Risk = V.Risk; J.bHard = V.bHard; } }
+	}
 	return Jobs;
 }
@@ -176,5 +218,9 @@
 	const FSimJobDef* Job = FindJob(World, Record.State.Job);
 	if (Job == nullptr) { return FLocationId(); }
-	if (!Job->bWorksLand) { return FindWorkplace(World, Job->Id); }
+	if (!Job->bWorksLand)
+	{
+		if (const FSimShop* Mine = World.Shops.Num() > 0 ? FindShopOf(World, Record) : nullptr) { return Mine->Place; }   // phase 10A : l'atelier de la maison
+		return FindWorkplace(World, Job->Id);
+	}
 	const FSimParcel* Parcel = FindParcel(World, Record.State.Home);
 	return Parcel ? Parcel->Place : FLocationId();
@@ -197,7 +243,9 @@
 	for (int32 JobIndex = 0; JobIndex < World.Jobs.Num(); ++JobIndex)
 	{
-		if (World.Jobs[JobIndex].bWorksLand) { continue; }
-		const FIntVector Position = Town.OriginMeters
-			+ FIntVector(JobIndex * Town.WorkplaceSpacingMeters, Town.WorkplaceRowOffsetMeters, 0);
+		if (World.Jobs[JobIndex].bWorksLand || !IsJobOpen(World, JobIndex)) { continue; }
+		if (JobIndex >= CraftOldJobs && World.Jobs[JobIndex].PlaceType.IsNone()) { continue; }   // colporteur, soldat, journalier : pas de lieu a eux
+		// Sept lieux par rangee : a la suite, le dernier serait a un kilometre du premier.
+		const FIntVector Position = Town.OriginMeters + FIntVector((JobIndex % CraftOldJobs) * Town.WorkplaceSpacingMeters,
+			Town.WorkplaceRowOffsetMeters - (JobIndex / CraftOldJobs) * Town.WorkplaceSpacingMeters, 0);
 		const FLocationId Workplace = PlacesAddLocation(World, ELocationKind::Workplace, Position, World.Jobs[JobIndex].Id);
 		World.Locations[(int32)Workplace.Value - 1].PlaceType = World.Jobs[JobIndex].PlaceType;
@@ -224,4 +272,21 @@
 		Record.State.Home = Home;
 		Record.State.CurrentLocation = Home;          // au depart, tout le monde est chez soi
+	}
+}
+
+void AddMissingWorkplaces(FSimWorld& World)
+{
+	const FSimTownLayout& Town = World.Town;
+	for (int32 J = CraftOldJobs; J < World.Jobs.Num(); ++J)
+	{
+		const FSimJobDef& Job = World.Jobs[J];
+		if (!IsJobOpen(World, J) || Job.bWorksLand || Job.PlaceType.IsNone() || FindWorkplace(World, Job.Id).IsValid()) { continue; }
+		const FIntVector Position = Town.OriginMeters + FIntVector((J % CraftOldJobs) * Town.WorkplaceSpacingMeters,
+			Town.WorkplaceRowOffsetMeters - (J / CraftOldJobs) * Town.WorkplaceSpacingMeters, 0);
+		const FLocationId Id = PlacesAddLocation(World, ELocationKind::Workplace, Position, Job.Id);
+		FSimLocation& L = World.Locations[(int32)Id.Value - 1];
+		L.PlaceType = Job.PlaceType;
+		L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(Job.PlaceType) : FPlaceTypeIndex();
+		if (FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall)) { PayMoney(*Hall, L, FMath::Clamp<int64>(World.Economy.StartShopBox, 0, FMath::Max<int64>(0, Hall->Money) / 20)); }
 	}
 }
@@ -305,4 +370,5 @@
 {
 	const int32 N = World.Locations.Num();
+	const int32 Labourer = LabourerJob(World);                 // un journalier seul ne fait pas vivre une maison
 	TArray<uint8> Living;                                      // 1 : cette maison a une terre ou quelqu'un qui a un metier
 	Living.SetNumZeroed(N);
@@ -314,5 +380,5 @@
 	{
 		const int32 Index = (int32)R.State.Home.Value - 1;
-		if (IsSimulatedNpc(R) && R.State.Job.IsValid() && Living.IsValidIndex(Index)) { Living[Index] = 1; }
+		if (IsSimulatedNpc(R) && R.State.Job.IsValid() && (int32)R.State.Job.Value - 1 != Labourer && Living.IsValidIndex(Index)) { Living[Index] = 1; }
 	}
 
@@ -375,10 +441,7 @@
 	TArray<int32> Capacity;
 	TArray<int32> Workers;
-	Capacity.SetNumZeroed(NumJobs);
+	CountJobPlaces(World, Inhabitants, Capacity);
 	Workers.SetNumZeroed(NumJobs);
-	for (int32 JobIndex = 0; JobIndex < NumJobs; ++JobIndex)
-	{
-		Capacity[JobIndex] = Inhabitants * FMath::Max(0, World.Jobs[JobIndex].WorkersPerHundred) / 100;
-	}
+	const int32 Labourer = LabourerJob(World);
 
 	// 1) Retraites et decompte des postes occupes.
@@ -391,5 +454,6 @@
 		}
 		const FSimJobDef* Job = FindJob(World, Record.State.Job);
-		if (Job == nullptr || !PlacesIsEligible(*Job, Record.GetAgeYears(Now)))
+		// Un journalier se represente chaque annee : une vraie place a pu se liberer.
+		if (Job == nullptr || !PlacesIsEligible(*Job, Record.GetAgeYears(Now)) || (int32)Job->Id.Value - 1 == Labourer)
 		{
 			Record.State.Job = FJobId();              // retraite (ou metier inconnu)
@@ -433,4 +497,6 @@
 		if (Open.Num() == 0)
 		{
+			// Phase 10A : sans place, il se loue a la journee.
+			if (Labourer != INDEX_NONE && PlacesIsEligible(World.Jobs[Labourer], Age)) { Record.State.Job = World.Jobs[Labourer].Id; ++Workers[Labourer]; }
 			continue;
 		}
@@ -535,4 +601,6 @@
 	}
 
+	TArray<int32> Places;
+	CountJobPlaces(World, Alive, Places);
 	int32 Houses = 0;
 	int32 MaxOccupants = 0;
@@ -550,7 +618,8 @@
 	for (int32 JobIndex = 0; JobIndex < World.Jobs.Num(); ++JobIndex)
 	{
+		if (!IsJobOpen(World, JobIndex)) { continue; }
 		const FSimJobDef& Job = World.Jobs[JobIndex];
 		Text += FString::Printf(TEXT("  %-12s %4d (capacite %d)\n"),
-			*Job.Name, Workers[JobIndex], Alive * FMath::Max(0, Job.WorkersPerHundred) / 100);
+			*Job.Name, Workers[JobIndex], Places[JobIndex]);
 	}
 	Text += FString::Printf(TEXT("  Adultes sans metier (16-60 ans) : %d\n"), JoblessAdults);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTrade.cpp` (nouveau fichier)

Le savoir-faire, la qualité, le changement de métier, l'atelier chez soi, l'épargne, les petites fonctions.

```diff
--- avant
+++ apres
@@ -0,0 +1,767 @@
+#include "Sim/SimTrade.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimFamily.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimTenure.h"
+#include "Sim/SimOutlaw.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// =====================================================================
+//  Outils prives. Noms prefixes "Trd".
+// =====================================================================
+namespace
+{
+	constexpr int32 TrdOne = 1000;
+
+	int32 TrdToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 TrdDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Trade), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	int32 TrdJobIndex(const FNpcRecord& R) { return (int32)R.State.Job.Value - 1; }
+
+	FSkillId TrdSkill(FJobId Job)                               // la competence d'un metier porte le numero du metier
+	{
+		FSkillId S;
+		S.Value = Job.Value;
+		return S;
+	}
+
+	bool TrdKnows(const FSimWorld& World, const FNpcRecord& Me, const FNpcRecord& Other)
+	{
+		return Me.State.Home == Other.State.Home || SharedTimeOf(World, Me.Identity.Id, Other.Identity.Id) > 0
+			|| GetOpinion(World, Me.Identity.Id, Other.Identity.Id, World.Now) != 0;
+	}
+
+	// Ce que l'on voit d'une maison de l'exterieur : des betes, une table garnie ou non. Jamais la bourse.
+	int32 TrdLooksRich(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FSimLocation* Home = FindLocation(World, R.State.Home);
+		if (!Home) { return 0; }
+		int32 Score = 450;
+		Score += 80 * FMath::Min(4, AnimalsOn(World) ? ManureBeasts(World, *Home) : 0);
+		Score -= FMath::Min(400, 40 * (int32)R.State.HungryDays);
+		if (const FSimHomeNeeds* N = FindHomeNeeds(World, Home->Id)) { Score -= 50 * FMath::CountBits((uint64)N->Lack); }   // des haillons, pas de chaussures
+		return FMath::Clamp(Score, 0, TrdOne);
+	}
+
+	// Force et agilite : jamais remplies avant la phase 10A, donc le plus fort n'avait aucun avantage dans un combat.
+	void TrdGiveBodies(FSimWorld& World)
+	{
+		for (FNpcRecord& R : World.Population)
+		{
+			uint16& Strength = R.State.Attributes[(int32)EPhysicalAttribute::Strength];
+			uint16& Agility = R.State.Attributes[(int32)EPhysicalAttribute::Agility];
+			if (Strength != 0 || !IsSimulatedNpc(R)) { continue; }
+			// Deux tirages chacun : beaucoup de gens moyens, peu de colosses. De 300 a 700.
+			Strength = (uint16)(300 + TrdDraw(World, 40, R.Identity.Seed, 0, 200) + TrdDraw(World, 40, R.Identity.Seed, 1, 200));
+			Agility = (uint16)(300 + TrdDraw(World, 41, R.Identity.Seed, 0, 200) + TrdDraw(World, 41, R.Identity.Seed, 1, 200));
+		}
+	}
+
+	// L'attrait d'un metier aux yeux d'une personne. Ne lit que des gens qu'elle connait.
+	struct FTrdPull { int32 Total = 0, Income = 0, Prestige = 0, Taste = 0, Body = 0, Risk = 0; };
+	FTrdPull TrdAttraction(const FSimWorld& World, const FNpcRecord& R, int32 J, int32 Fallback)
+	{
+		const FTradeRules& T = World.Trade;
+		const FSimJobDef& Job = World.Jobs[J];
+		FTrdPull P;
+		int32 Seen = 0, Sum = 0, Hurt = 0;
+		const int32 N = World.Population.Num();
+		const int32 Start = TrdDraw(World, 1, R.Identity.Id.Value, (uint64)J, FMath::Max(1, N) - 1);
+		for (int32 k = 0; k < N && Seen < T.Samples; ++k)
+		{
+			const FNpcRecord& O = World.Population[(Start + k) % N];
+			if (TrdJobIndex(O) != J || O.Identity.Id == R.Identity.Id || !IsSimulatedNpc(O) || !TrdKnows(World, R, O)) { continue; }
+			++Seen;
+			Sum += TrdLooksRich(World, O);
+			Hurt += InjuryWorkPerMille(World, O.Identity.Id) < TrdOne ? 1 : 0;
+		}
+		P.Income = Seen > 0 ? Sum / Seen : Fallback;
+		P.Prestige = Job.Prestige;
+		P.Taste = FMath::Min(TrdOne, TradeTaste(World, R, J) * (PassionJob(World, R) == J ? 3 : 1));
+		const int32 Age = R.GetAgeYears(World.Now);
+		const int32 Build = 500 + (R.State.Attributes[(int32)EPhysicalAttribute::Strength] + R.State.Attributes[(int32)EPhysicalAttribute::Agility]) / 2;   // 1000 : quelqu'un de moyen
+		const int32 Fit = FMath::Min(TrdOne, FMath::Clamp(TrdOne - 15 * FMath::Max(0, Age - 35), 300, TrdOne) * Build / TrdOne) * InjuryWorkPerMille(World, R.Identity.Id) / TrdOne;
+		P.Body = Job.bHard ? Fit : (TrdOne + Fit) / 2;
+		P.Risk = FMath::Min(TrdOne, Job.Risk + (Seen > 0 ? 500 * Hurt / Seen : 0));
+		const int32 Courage = PersonalityAt(World, R, EPersonalityAxis::Courage);
+		const int32 Caution = FMath::Clamp(T.MaxCaution / 2 - Courage * T.MaxCaution / 200, 0, T.MaxCaution);
+		P.Total = (P.Income * T.WeightIncome + P.Prestige * T.WeightPrestige + P.Taste * T.WeightTaste + P.Body * T.WeightBody - P.Risk * Caution) / TrdOne;
+		return P;
+	}
+
+	int32 TrdPlanAt(const FSimWorld& World, FLocationId Home)
+	{
+		return Algo::LowerBoundBy(World.HousePlans, Home.Value, [](const FSimHousePlan& P) { return P.Home.Value; });
+	}
+
+	int64 TrdRef(const FSimWorld& World, int64 Reference) { return Reference * PriceLevel(World) / TrdOne; }
+
+	// ---------- Les ateliers ----------
+	bool TrdHomeShop(const FSimWorld& World, FLocationId Home)
+	{
+		for (const FSimShop& S : World.Shops)
+		{
+			const FNpcRecord* O = S.Owner.IsValid() ? World.FindNpc(S.Owner) : nullptr;
+			if (O && O->State.Home == Home) { return true; }
+		}
+		return false;
+	}
+
+	// Vrai : l'atelier est ouvert. Le village decide (le seigneur le fera en 10C) : une place manque, et l'on pense du bien de lui.
+	bool TrdOpenShop(FSimWorld& World, FNpcRecord& R)
+	{
+		const FTradeRules& T = World.Trade;
+		const FSimJobDef* Job = FindJob(World, R.State.Job);
+		FSimLocation* Home = SimStock::Find(World, R.State.Home);
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		if (!Job || Job->bWorksLand || Job->PlaceType.IsNone() || !Job->CatalogJobIndex.IsValid() || !Home || !Hall) { return false; }
+		const int64 Cost = TrdRef(World, T.ShopCost);
+		if (TradeYears(World, R, Job->Id) < T.ShopYears || Home->Money < 3 * Cost || TrdHomeShop(World, Home->Id)) { return false; }
+		int32 Open = 0, Vacant = INDEX_NONE, Workers = 0, Liked = 0, Asked = 0;
+		for (int32 i = 0; i < World.Shops.Num(); ++i)
+		{
+			const FSimLocation* L = FindLocation(World, World.Shops[i].Place);
+			if (!L || L->Job != Job->Id) { continue; }
+			if (World.Shops[i].Owner.IsValid()) { ++Open; } else if (Vacant == INDEX_NONE) { Vacant = i; }
+		}
+		for (const FNpcRecord& O : World.Population)
+		{
+			if (!IsSimulatedNpc(O) || O.Identity.Id == R.Identity.Id) { continue; }
+			Workers += O.State.Job == Job->Id ? 1 : 0;
+			const int32 Opinion = Asked < 40 ? GetOpinion(World, O.Identity.Id, R.Identity.Id, World.Now) : 0;
+			if (Opinion != 0) { ++Asked; Liked += Opinion; }
+		}
+		if (Open >= T.MaxShopsPerJob || Workers < 2 * (Open + 1) || Liked < 0) { ++World.TradeStats.ShopsRefused; return false; }
+
+		const FIntVector At = Home->PositionMeters;
+		const FLocationId HomeId = Home->Id;
+		FLocationId Place;
+		if (Vacant != INDEX_NONE)
+		{
+			Place = World.Shops[Vacant].Place;
+			SimStock::Find(World, Place)->PositionMeters = At;
+		}
+		else
+		{
+			// Un lieu de plus : les pointeurs vers World.Locations ne valent plus rien apres cette ligne.
+			FSimLocation& L = World.Locations.AddDefaulted_GetRef();
+			L.Id.Value = (uint32)World.Locations.Num();
+			L.Kind = ELocationKind::Workplace;
+			L.PositionMeters = At;                                  // chez lui : la forge est dans la cour
+			L.Job = Job->Id;
+			L.PlaceType = Job->PlaceType;
+			L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(Job->PlaceType) : FPlaceTypeIndex();
+			Place = L.Id;
+			Vacant = World.Shops.AddDefaulted();
+		}
+		FSimShop& S = World.Shops[Vacant];
+		S.Place = Place;
+		S.Owner = R.Identity.Id;
+		S.SinceDay = S.LastGainDay = TrdToday(World);
+		// Le bois et le droit de s'installer vont a la halle, le reste est la caisse du nouvel atelier.
+		PayMoney(*SimStock::Find(World, HomeId), *SimStock::Find(World, World.Eco.Hall), Cost);
+		PayMoney(*SimStock::Find(World, HomeId), *SimStock::Find(World, Place), Cost);
+		++World.TradeStats.ShopsOpened;
+		return true;
+	}
+
+	void TrdCloseShops(FSimWorld& World)
+	{
+		for (FSimShop& S : World.Shops)
+		{
+			if (!S.Owner.IsValid()) { continue; }
+			const FNpcRecord* O = World.FindNpc(S.Owner);
+			FSimLocation* Place = SimStock::Find(World, S.Place);
+			const bool bKeeps = O && IsSimulatedNpc(*O) && Place && O->State.Job == Place->Job;
+			if (bKeeps && TrdToday(World) - S.LastGainDay < World.Trade.ShopIdleDays) { continue; }
+			if (Place && Place->Occupants > 0) { continue; }        // quelqu'un y finit son travail : on verra demain
+			FSimLocation* Home = O ? SimStock::Find(World, O->State.Home) : nullptr;
+			FSimLocation* To = Home && Home->Kind == ELocationKind::House && Home->Mouths > 0 ? Home : SimStock::Find(World, World.Eco.Hall);
+			while (Place && To && Place->Stock.Num() > 0)
+			{
+				const FSimStockLine Line = Place->Stock[0];
+				if (!Line.GoodIndex.IsValid() || SimStock::Move(World, *Place, *To, Line.GoodIndex, Line.Quantity) == 0) { break; }
+			}
+			if (Place && To) { To->Money += Place->Money; Place->Money = 0; }
+			S.Owner = FNpcId();
+			++World.TradeStats.ShopsClosed;
+		}
+	}
+
+	// ---------- Une fois par saison ----------
+	void TrdHardship(FSimWorld& World)
+	{
+		TSet<uint32> Hungry;
+		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.HungryDays > 0) { Hungry.Add(R.State.Home.Value); } }
+		World.HousePlans.RemoveAll([&](const FSimHousePlan& P) { const FSimLocation* L = FindLocation(World, P.Home); return !L || L->Mouths == 0; });
+		for (const FSimLocation& L : World.Locations)
+		{
+			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
+			const int32 Purse = (int32)FMath::Clamp<int64>(L.Money, MIN_int32, MAX_int32);
+			const int32 At = TrdPlanAt(World, L.Id);
+			if (!World.HousePlans.IsValidIndex(At) || World.HousePlans[At].Home != L.Id)
+			{
+				FSimHousePlan New;
+				New.Home = L.Id;
+				New.Purse = Purse;
+				World.HousePlans.Insert(New, At);
+				continue;
+			}
+			FSimHousePlan& P = World.HousePlans[At];
+			// Perdre de l'argent quand on en a beaucoup n'est pas un malheur.
+			const bool bBad = Hungry.Contains(L.Id.Value) || (Purse < P.Purse && Purse < TrdRef(World, World.Trade.PoorPerMouth) * L.Mouths);
+			P.BadSeasons = bBad ? (uint8)FMath::Min(255, P.BadSeasons + 1) : 0;
+			P.Purse = Purse;
+		}
+	}
+
+	void TrdChangeJobs(FSimWorld& World)
+	{
+		const FTradeRules& T = World.Trade;
+		TArray<int32> Capacity, Workers;
+		int32 Inhabitants = 0;
+		Workers.SetNumZeroed(World.Jobs.Num());
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!R.State.bAlive || R.Identity.Kind != ENpcKind::Npc) { continue; }
+			++Inhabitants;
+			if (Workers.IsValidIndex(TrdJobIndex(R))) { ++Workers[TrdJobIndex(R)]; }
+		}
+		CountJobPlaces(World, Inhabitants, Capacity);
+		const int32 Labourer = LabourerJob(World), Today = TrdToday(World), NumJobs = NumOpenJobs(World);
+		for (FNpcRecord& R : World.Population)
+		{
+			const int32 Mine = TrdJobIndex(R), Age = R.GetAgeYears(World.Now);
+			if (!IsSimulatedNpc(R) || !World.Jobs.IsValidIndex(Mine) || Mine == Labourer || FindOutlaw(World, R.Identity.Id)) { continue; }
+			World.TradeStats.AdultDays += SimCalendar::DaysPerYear / 4;
+			if (Age < T.MinAge || Age > T.MaxAge) { continue; }
+			const FSimHousePlan* Plan = FindHousePlan(World, R.State.Home);
+			ETradeCause Cause = ETradeCause::None;
+			if (InjuryWorkPerMille(World, R.Identity.Id) < T.InjuredBelow && World.Jobs[Mine].bHard) { Cause = ETradeCause::Injury; }
+			else if (Plan && Plan->BadSeasons >= T.BadSeasons) { Cause = ETradeCause::Hardship; }
+			else if (TrdDraw(World, 2, R.Identity.Id.Value, (uint64)Today) < T.OfferPerMille) { Cause = ETradeCause::Offer; }
+			if (Cause == ETradeCause::None) { continue; }
+			++World.TradeStats.Thought;
+			const FTrdPull Old = TrdAttraction(World, R, Mine, 450);
+			FTrdPull Best;
+			int32 To = INDEX_NONE;
+			for (int32 J = 0; J < NumJobs; ++J)
+			{
+				if (J == Mine || Workers[J] >= Capacity[J] || World.Jobs[J].WorkersPerThousand <= 0) { continue; }
+				if (World.Jobs[J].bWorksLand && !FindParcel(World, R.State.Home)) { continue; }   // pas de terre : pas de paysan
+				const FTrdPull P = TrdAttraction(World, R, J, Old.Income);   // il ne connait personne : il croit que c'est comme chez lui
+				if (To == INDEX_NONE || P.Total > Best.Total) { Best = P; To = J; }
+			}
+			if (To == INDEX_NONE) { continue; }
+			// Ce qu'il perd : son savoir-faire, ses annees, et la paix a la maison.
+			const FNpcSkill* Before = R.FindSkill(TrdSkill(World.Jobs[To].Id));
+			const int32 Start = Before ? TradeSpeed(T, Before->Experience, Before->Mastery != 0) : T.LateStart;
+			const int32 Cost = FMath::Max(0, TradeSpeedOf(World, R) - Start) / FMath::Max(1, T.LostSkillShare) + T.CostPerYearOver20 * (Age - T.MinAge)
+				+ (HouseholdHead(World, R.State.Home) != R.Identity.Id ? T.FamilyCost : 0);
+			if ((Best.Total - Cost) * TrdOne <= Old.Total * T.MustBeat) { continue; }
+
+			if (!Before)
+			{
+				FNpcSkill& New = R.State.Skills.AddDefaulted_GetRef();
+				New.Skill = TrdSkill(World.Jobs[To].Id);
+				New.Mastery = 1;                                    // venu sur le tard
+			}
+			FSimTradeChange C;
+			C.Npc = R.Identity.Id;
+			C.Day = Today;
+			C.From = (uint8)Mine;
+			C.To = (uint8)To;
+			C.Cause = Cause;
+			C.Old = (int16)Old.Total;
+			C.New = (int16)Best.Total;
+			C.Cost = (int16)Cost;
+			C.Income = (int16)Best.Income;
+			C.Prestige = (int16)Best.Prestige;
+			C.Taste = (int16)Best.Taste;
+			C.Body = (int16)Best.Body;
+			C.Risk = (int16)Best.Risk;
+			if (World.TradeStats.Log.Num() < 20) { World.TradeStats.Log.Add(C); }
+			++World.TradeStats.Changes;
+			++World.TradeStats.ByCause[(int32)Cause];
+			--Workers[Mine];
+			++Workers[To];
+			RemovePausedWork(World, R.Identity.Id);
+			R.State.Job = World.Jobs[To].Id;                        // l'ancien savoir reste : s'il y revient, il ne repart pas de zero
+		}
+	}
+
+	// Le surplus. Le projet le plus fort l'emporte ; son poids vient des valeurs du chef de maison.
+	void TrdSavings(FSimWorld& World)
+	{
+		const FTradeRules& T = World.Trade;
+		const int32 Today = TrdToday(World);
+		const int32 Existing = World.HousePlans.Num();
+		for (int32 i = 0; i < Existing; ++i)
+		{
+			const FLocationId Id = World.HousePlans[i].Home;
+			FSimLocation* L = SimStock::Find(World, Id);
+			FNpcRecord* Head = World.FindNpc(HouseholdHead(World, Id));
+			const int64 Floor = TrdRef(World, T.SaveFromPerMouth) * (L ? L->Mouths : 0);
+			if (!L || !Head || L->Money <= Floor) { World.HousePlans[i].Saving = ESaving::None; continue; }
+			const int64 Surplus = L->Money - Floor;
+
+			bool bGrown = false, bChild = false;
+			for (const FNpcRecord& R : World.Population)
+			{
+				if (R.State.Home != Id || !IsSimulatedNpc(R)) { continue; }
+				const int32 Age = R.GetAgeYears(World.Now);
+				bGrown |= Age >= 14 && Age < 25 && !R.State.Spouse.IsValid();
+				bChild |= Age >= 7 && Age < 12;
+			}
+			const int32 Honour = ValueAt(World, *Head, ESimValue::Honour), Faith = ValueAt(World, *Head, ESimValue::Faith);
+			const int32 Family = ValueAt(World, *Head, ESimValue::Family), Money = ValueAt(World, *Head, ESimValue::Money);
+			const bool bLand = FindParcel(World, Id) != nullptr;
+			int32 W[(int32)ESaving::Count] = {};
+			uint8 Why[(int32)ESaving::Count] = {};
+			auto Put = [&](ESaving S, int32 Weight, int32 Value) { W[(int32)S] = Weight; Why[(int32)S] = (uint8)Value; };
+			Put(ESaving::Reserve, 250 + HouseholdPrudence(World, Id) / 5, 0);
+			if (bLand && AnimalsOn(World) && SimStock::Count(*L, World.Eco.BeastGood[EBeast::Cow]) == 0) { Put(ESaving::Beast, 600, 0); }
+			if (!bLand) { Put(ESaving::Land, 200 + 4 * Family, (int32)ESimValue::Family + 1); }
+			const FSimJobDef* Job = FindJob(World, Head->State.Job);
+			if (Job && !Job->bWorksLand && !Job->PlaceType.IsNone() && Job->CatalogJobIndex.IsValid() && !TrdHomeShop(World, Id) && TradeYears(World, *Head, Job->Id) >= T.ShopYears)
+			{
+				Put(ESaving::Workshop, 300 + 5 * Money, (int32)ESimValue::Money + 1);
+			}
+			if (bGrown) { Put(ESaving::Dowry, 250 + 4 * Family, (int32)ESimValue::Family + 1); }
+			if (bChild) { Put(ESaving::School, 100 + 4 * Family, (int32)ESimValue::Family + 1); }
+			Put(ESaving::Gift, 7 * Faith, (int32)ESimValue::Faith + 1);
+			Put(ESaving::Feast, 3 * Honour + 3 * PersonalityAt(World, *Head, EPersonalityAxis::Sociability), (int32)ESimValue::Honour + 1);
+			Put(ESaving::Treasure, 7 * Money, (int32)ESimValue::Money + 1);
+			int32 Best = 0;
+			for (int32 s = 1; s < (int32)ESaving::Count; ++s)
+			{
+				if (W[s] <= 0) { continue; }
+				W[s] += TrdDraw(World, 10 + s, Id.Value, (uint64)Today, 200) - 100;
+				if (Best == 0 || W[s] > W[Best]) { Best = s; }
+			}
+			FSimHousePlan& P = World.HousePlans[i];
+			if (P.Saving != (ESaving)Best) { P.Saving = (ESaving)Best; P.SinceDay = Today; }
+			P.Reason = Why[Best];
+			++World.TradeStats.Saving[Best];
+
+			if (P.Saving == ESaving::Workshop) { TrdOpenShop(World, *Head); }
+			else if (P.Saving == ESaving::Gift)
+			{
+				// Au plus pauvre de ceux qu'il connait.
+				FLocationId Poor;
+				int64 Least = 0;
+				for (const FNpcRecord& O : World.Population)
+				{
+					const FSimLocation* H = IsSimulatedNpc(O) && O.State.Home != Id ? FindLocation(World, O.State.Home) : nullptr;
+					if (H && H->Kind == ELocationKind::House && H->Money < Least && TrdKnows(World, *Head, O)) { Least = H->Money; Poor = H->Id; }
+				}
+				if (FSimLocation* To = Poor.IsValid() ? SimStock::Find(World, Poor) : nullptr)
+				{
+					PayMoney(*L, *To, Surplus * T.SpendPerMille / TrdOne);
+					const FNpcId Thankful = HouseholdHead(World, Poor);
+					if (Thankful.IsValid()) { AddFeeling(World, Thankful, EEmotion::Gratitude, 300, EFeelingCause::HelpReceived, Head->Identity.Id.Value); }
+					++World.TradeStats.Gifts;
+				}
+			}
+			else if (P.Saving == ESaving::Feast)
+			{
+				FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+				const int64 Price = Hall && World.DrinkGood.IsValid() ? FMath::Max<int64>(1, HallPrice(World, World.DrinkGood)) : 0;
+				const int32 Mugs = Price > 0 ? (int32)FMath::Min<int64>(SimStock::Count(*Hall, World.DrinkGood), Surplus * T.SpendPerMille / TrdOne / Price) : 0;
+				if (Mugs >= L->Mouths)
+				{
+					SimStock::Consume(World, *Hall, World.DrinkGood, Mugs);
+					PayMoney(*L, *Hall, Mugs * Price);
+					for (FNpcRecord& R : World.Population)
+					{
+						if (R.State.Home == Id && IsSimulatedNpc(R)) { R.Needs[(int32)ENeed::Stress].SetValue(R.Needs[(int32)ENeed::Stress].ValueAt(World.Now) / 2, World.Now); }
+					}
+					++World.TradeStats.Feasts;
+				}
+			}
+		}
+	}
+
+	// ---------- Les petites fonctions ----------
+	void TrdOffices(FSimWorld& World)
+	{
+		World.TownDuties.RemoveAll([&](const FSimTownDuty& O)
+		{
+			const FNpcRecord* R = World.FindNpc(O.Holder);
+			return O.Kind == ETownDuty::HealerDay || !R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) > 65 || FindOutlaw(World, O.Holder);
+		});
+		if (World.MouthsTotal < World.Craft.EssentialFrom) { return; }
+		for (int32 k = 0; k <= (int32)ETownDuty::Crier; ++k)
+		{
+			const ETownDuty Kind = (ETownDuty)k;
+			FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+			if (!DutyHolder(World, Kind).IsValid())
+			{
+				// Le crieur aime le monde ; le bourreau est celui que cela derange le moins ; le fossoyeur a besoin d'argent.
+				const FNpcRecord* Best = nullptr;
+				int32 BestScore = MIN_int32;
+				for (const FNpcRecord& R : World.Population)
+				{
+					const int32 Age = R.GetAgeYears(World.Now);
+					if (!IsSimulatedNpc(R) || Age < 20 || Age > 60 || FindOutlaw(World, R.Identity.Id)) { continue; }
+					if (World.TownDuties.ContainsByPredicate([&](const FSimTownDuty& O) { return O.Holder == R.Identity.Id; })) { continue; }
+					const FSimLocation* Home = FindLocation(World, R.State.Home);
+					int32 Score = Home && Home->Money < 0 ? 100 : 0;
+					if (Kind == ETownDuty::Crier) { Score += 2 * PersonalityAt(World, R, EPersonalityAxis::Sociability); }
+					else if (Kind == ETownDuty::Executioner) { Score += 2 * PersonalityAt(World, R, EPersonalityAxis::Aggressiveness); }
+					else { Score += PersonalityAt(World, R, EPersonalityAxis::Discipline); }
+					if (Score > BestScore) { BestScore = Score; Best = &R; }
+				}
+				if (!Best) { continue; }
+				FSimTownDuty O;
+				O.Holder = Best->Identity.Id;
+				O.Day = TrdToday(World);
+				O.Kind = Kind;
+				World.TownDuties.Add(O);
+			}
+			const FNpcRecord* R = World.FindNpc(DutyHolder(World, Kind));
+			FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
+			if (Hall && Home) { PayMoney(*Hall, *Home, FMath::Clamp<int64>(TrdRef(World, (int64)World.Economy.TownWagePerDay * World.Trade.OfficePayDays), 0, FMath::Max<int64>(0, Hall->Money))); }
+		}
+	}
+}
+
+// =====================================================================
+//  Le savoir-faire
+// =====================================================================
+bool TradeOn(const FSimWorld& World) { return CraftOn(World) && World.Trade.bEnabled; }
+
+int32 TradeSpeed(const FTradeRules& T, int64 Minutes, bool bLate)
+{
+	const int64 Year = FMath::Max(1, T.MinutesPerYear);
+	if (bLate)
+	{
+		// Venu sur le tard : 700, puis 100 par an, jusqu'au niveau d'un debutant forme.
+		const int64 Behind = (int64)(TrdOne - T.LateStart) * Year / FMath::Max(1, T.LateYearly);
+		if (Minutes < Behind) { return T.LateStart + (int32)(Minutes * T.LateYearly / Year); }
+		Minutes -= Behind;
+	}
+	return TrdOne + (int32)(T.GainPerMille * Minutes / (Minutes + T.HalfYears * Year));
+}
+
+int32 TradeSpeedOf(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FNpcSkill* S = TradeOn(World) && R.State.Job.IsValid() ? R.FindSkill(TrdSkill(R.State.Job)) : nullptr;
+	return S ? TradeSpeed(World.Trade, S->Experience, S->Mastery != 0) : TrdOne;
+}
+
+int32 FieldSkillPerMille(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimJobDef* Job = FindJob(World, R.State.Job);
+	return Job && Job->bWorksLand ? TradeSpeedOf(World, R) : TrdOne;
+}
+
+int32 TradeYears(const FSimWorld& World, const FNpcRecord& R, FJobId Job)
+{
+	const FNpcSkill* S = Job.IsValid() ? R.FindSkill(TrdSkill(Job)) : nullptr;
+	return S ? (int32)(S->Experience / (uint32)FMath::Max(1, World.Trade.MinutesPerYear)) : 0;
+}
+
+void TradePractice(FSimWorld& World, FNpcRecord& R, int32 Minutes)
+{
+	if (!TradeOn(World) || !R.State.Job.IsValid() || Minutes <= 0) { return; }
+	FNpcSkill* S = R.FindSkill(TrdSkill(R.State.Job));
+	if (!S)
+	{
+		S = &R.State.Skills.AddDefaulted_GetRef();
+		S->Skill = TrdSkill(R.State.Job);
+	}
+	S->Experience = (uint32)FMath::Min<uint64>((uint64)S->Experience + (uint64)Minutes, MAX_int32);
+}
+
+void SeedTrades(FSimWorld& World)
+{
+	if (!TradeOn(World) || World.bTradesSeeded) { return; }
+	World.bTradesSeeded = true;
+	TrdGiveBodies(World);
+	for (FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || !R.State.Job.IsValid()) { continue; }
+		const int32 Years = FMath::Clamp(R.GetAgeYears(World.Now) - 16, 0, 44);
+		if (FNpcSkill* Old = R.FindSkill(TrdSkill(R.State.Job))) { Old->Experience = 0; }   // l'histoire recommence
+		TradePractice(World, R, Years * World.Trade.MinutesPerYear);
+	}
+}
+
+// =====================================================================
+//  La qualite
+// =====================================================================
+EQuality QualityFromNote(const FTradeRules& T, int32 Note)
+{
+	return Note >= T.ExcellentFrom ? EQuality::Excellent : Note >= T.GoodFrom ? EQuality::Good : Note < T.PoorBelow ? EQuality::Poor : EQuality::Common;
+}
+
+EQuality CraftQuality(FSimWorld& World, const FSimLocation& Shop, const FNpcRecord& Maker, const FSimRecipeDef& Recipe, FGoodIndex Good)
+{
+	if (!TradeOn(World) || !Good.IsValid() || BeastOf(World, Good) != INDEX_NONE) { return EQuality::Common; }
+	// Ce qui s'use porte une qualite : les outils, et ce qu'une maison remplace. Le grain, le bois et la farine jamais.
+	bool bMade = World.Catalog->Good(Good).MaxDurability > 0;
+	for (const FGoodIndex G : World.Eco.LackGood) { bMade |= G == Good; }
+	if (!bMade) { return EQuality::Common; }
+
+	const FTradeRules& T = World.Trade;
+	int32 Tool = 0;
+	for (const FSimToolNeed& Need : Recipe.Tools)
+	{
+		const int32 Line = SimStock::FindTool(World, Shop, Need.TagBit);
+		if (Line != INDEX_NONE) { Tool += T.Quality[Shop.Stock[Line].Quality].ToolBonus; }
+	}
+	Tool = Recipe.Tools.Num() > 0 ? Tool / Recipe.Tools.Num() : 0;
+	const int32 Today = TrdToday(World);
+	const uint64 Piece = SimSeed::Combine(SimSeed::Combine(Good.Value, (uint64)World.Now), Maker.Identity.Id.Value);
+	const int32 Stuff = TrdDraw(World, 30, Shop.Id.Value, (uint64)(Today / 7), 2 * T.Stuff) - T.Stuff;   // le lot de la semaine
+	const int32 Luck = TrdDraw(World, 31, Shop.Id.Value, Piece, 2 * T.Luck) - T.Luck;
+	const EQuality Q = QualityFromNote(T, TradeSpeedOf(World, Maker) + Tool + Stuff + Luck);
+	++World.TradeStats.Made[(int32)Q];
+	return Q;
+}
+
+int32 QualityPricePerMille(const FSimWorld& World, const FSimLocation& Location, FGoodIndex Good, int32 Quantity)
+{
+	if (!TradeOn(World) || Quantity <= 0) { return TrdOne; }
+	int64 Sum = 0;
+	int32 Left = Quantity;
+	for (const FSimStockLine& Line : Location.Stock)
+	{
+		if (Line.GoodIndex != Good || Left <= 0) { continue; }
+		const int32 Part = FMath::Min(Left, Line.Quantity);
+		Sum += (int64)Part * World.Trade.Quality[Line.Quality].PricePerMille;
+		Left -= Part;
+	}
+	return (int32)((Sum + (int64)Left * TrdOne) / Quantity);
+}
+
+const TCHAR* QualityName(EQuality Quality)
+{
+	switch (Quality)
+	{
+	case EQuality::Poor:      return TEXT("mauvais");
+	case EQuality::Good:      return TEXT("bon");
+	case EQuality::Excellent: return TEXT("excellent");
+	default:                  return TEXT("ordinaire");
+	}
+}
+
+// =====================================================================
+//  Atelier, foyer, guerisseur
+// =====================================================================
+const FSimShop* FindShopOf(const FSimWorld& World, const FNpcRecord& R)
+{
+	for (const FSimShop& S : World.Shops)
+	{
+		if (!S.Owner.IsValid()) { continue; }
+		const FSimLocation* L = FindLocation(World, S.Place);
+		if (!L || L->Job != R.State.Job) { continue; }
+		const FNpcRecord* Owner = S.Owner == R.Identity.Id ? &R : World.FindNpc(S.Owner);
+		if (Owner && Owner->State.Home == R.State.Home) { return &S; }
+	}
+	return nullptr;
+}
+
+const FSimHousePlan* FindHousePlan(const FSimWorld& World, FLocationId Home)
+{
+	const int32 At = TrdPlanAt(World, Home);
+	return World.HousePlans.IsValidIndex(At) && World.HousePlans[At].Home == Home ? &World.HousePlans[At] : nullptr;
+}
+
+void TradeShopGain(FSimWorld& World, FLocationId Shop)
+{
+	for (FSimShop& S : World.Shops) { if (S.Place == Shop) { S.LastGainDay = TrdToday(World); return; } }
+}
+
+bool IsHealer(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimJobDef* Job = TradeOn(World) ? FindJob(World, R.State.Job) : nullptr;
+	return Job && Job->Name == TEXT("Healer");
+}
+
+bool HealerCanVisit(const FSimWorld& World, const FNpcRecord& R)
+{
+	if (!IsHealer(World, R)) { return true; }
+	if (FindVisibleIllness(World, R.Identity.Id)) { return false; }   // malade lui-meme : il ne porte pas la grippe de maison en maison
+	for (const FSimTownDuty& O : World.TownDuties)
+	{
+		if (O.Kind == ETownDuty::HealerDay && O.Holder == R.Identity.Id && O.Day == TrdToday(World)) { return O.Count < World.Trade.HealerVisits; }
+	}
+	return true;
+}
+
+bool HasHealer(const FSimWorld& World)
+{
+	if (!TradeOn(World)) { return false; }
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (IsSimulatedNpc(R) && IsHealer(World, R) && !FindVisibleIllness(World, R.Identity.Id) && !IsBedridden(World, R.Identity.Id)) { return true; }
+	}
+	return false;
+}
+
+void NoteHealerVisit(FSimWorld& World, const FNpcRecord& R, FLocationId PatientHome)
+{
+	if (!IsHealer(World, R)) { return; }
+	++World.TradeStats.HealerVisits;
+	if (PatientHome != R.State.Home)
+	{
+		FSimLocation* From = SimStock::Find(World, PatientHome);
+		FSimLocation* To = SimStock::Find(World, R.State.Home);
+		const int64 Fee = TrdRef(World, World.Trade.HealerFee);
+		if (From && To && From->Money >= 3 * Fee) { PayMoney(*From, *To, Fee); ++World.TradeStats.HealerPaid; }
+		else if (From && To)
+		{
+			for (const FGoodIndex Food : World.Eco.Foods) { if (SimStock::Move(World, *From, *To, Food, 1) > 0) { ++World.TradeStats.HealerFed; break; } }
+		}
+	}
+	const int32 Today = TrdToday(World);
+	for (FSimTownDuty& O : World.TownDuties)
+	{
+		if (O.Kind != ETownDuty::HealerDay || O.Holder != R.Identity.Id) { continue; }
+		O.Count = O.Day == Today ? (uint8)(O.Count + 1) : 1;
+		O.Day = Today;
+		return;
+	}
+	FSimTownDuty New;
+	New.Holder = R.Identity.Id;
+	New.Day = Today;
+	New.Kind = ETownDuty::HealerDay;
+	New.Count = 1;
+	World.TownDuties.Add(New);
+}
+
+FNpcId DutyHolder(const FSimWorld& World, ETownDuty Kind)
+{
+	for (const FSimTownDuty& O : World.TownDuties) { if (O.Kind == Kind) { return O.Holder; } }
+	return FNpcId();
+}
+
+void TradeVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!TradeOn(World) || !World.Eco.IsReady()) { return; }
+	if (!World.bTradesSeeded)                                   // une vieille sauvegarde : ni savoir-faire, ni ateliers des metiers nouveaux
+	{
+		AddMissingWorkplaces(World);
+		SeedTrades(World);
+	}
+	TrdCloseShops(World);
+	if (Date.DayOfMonth == 1) { TrdOffices(World); }
+	if (Date.DayOfSeason != 0) { return; }
+	TrdGiveBodies(World);                                      // les nouveau-nes et les nouveaux venus de la saison
+	TrdHardship(World);
+	TrdChangeJobs(World);
+	TrdSavings(World);
+}
+
+// =====================================================================
+//  Bilan, controle, sauvegarde
+// =====================================================================
+const TCHAR* SavingName(ESaving Saving)
+{
+	static const TCHAR* Names[] = { TEXT("rien"), TEXT("une reserve"), TEXT("une bete"), TEXT("de la terre"), TEXT("un atelier"), TEXT("une dot"),
+		TEXT("des dons"), TEXT("l'ecole d'un enfant"), TEXT("une fete"), TEXT("un tresor cache") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)ESaving::Count, "un nom par projet");
+	return Saving < ESaving::Count ? Names[(int32)Saving] : TEXT("?");
+}
+
+namespace
+{
+	const TCHAR* TrdCauseName(ETradeCause C)
+	{
+		switch (C)
+		{
+		case ETradeCause::Hardship: return TEXT("deux mauvaises saisons");
+		case ETradeCause::Injury:   return TEXT("une sequelle");
+		case ETradeCause::Offer:    return TEXT("une place libre");
+		default:                    return TEXT("?");
+		}
+	}
+
+	FString TrdFormatChange(const FSimWorld& World, const FSimTradeChange& C)
+	{
+		return FString::Printf(TEXT("%u quitte %s pour %s le jour %d (%s) : attrait %d contre %d, cout %d ; revenu cru %d, prestige %d, gout %d, corps %d, risque %d"),
+			C.Npc.Value, *World.Jobs[C.From].Name, *World.Jobs[C.To].Name, C.Day, TrdCauseName(C.Cause), C.New, C.Old, C.Cost, C.Income, C.Prestige, C.Taste, C.Body, C.Risk);
+	}
+}
+
+FString DescribeTrades(const FSimWorld& World)
+{
+	if (!TradeOn(World)) { return TEXT("Metiers : coupes"); }
+	const FTradeStats& S = World.TradeStats;
+	const int64 Years = FMath::Max<int64>(1, S.AdultDays / SimCalendar::DaysPerYear);
+	const int32 Made = FMath::Max(1, S.Made[0] + S.Made[1] + S.Made[2] + S.Made[3]);
+	FString T = FString::Printf(TEXT("Metiers : %d changements (%lld pour 100 000 adultes par an ; malheur %d, sequelle %d, place %d), %d y ont pense ; ateliers ouverts %d, fermes %d, refuses %d ; visites du guerisseur %d, %d payees, %d nourries"),
+		S.Changes, (long long)(S.Changes * 100000LL / Years), S.ByCause[1], S.ByCause[2], S.ByCause[3], S.Thought, S.ShopsOpened, S.ShopsClosed, S.ShopsRefused, S.HealerVisits, S.HealerPaid, S.HealerFed);
+	T += FString::Printf(TEXT("\nQualite : %d pieces, pour mille : mauvais %lld, ordinaire %lld, bon %lld, excellent %lld ; dons %d, fetes %d ; projets :"), Made,
+		(long long)S.Made[(int32)EQuality::Poor] * 1000 / Made, (long long)S.Made[(int32)EQuality::Common] * 1000 / Made,
+		(long long)S.Made[(int32)EQuality::Good] * 1000 / Made, (long long)S.Made[(int32)EQuality::Excellent] * 1000 / Made, S.Gifts, S.Feasts);
+	for (int32 s = 1; s < (int32)ESaving::Count; ++s) { T += FString::Printf(TEXT(" %s %d ;"), SavingName((ESaving)s), S.Saving[s]); }
+	for (int32 i = 0; i < FMath::Min(3, S.Log.Num()); ++i) { T += TEXT("\nMetier : ") + TrdFormatChange(World, S.Log[i]); }
+	return T;
+}
+
+FString FormatTradeSheet(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R || !TradeOn(World)) { return FString(); }
+	FString T;
+	if (const FSimJobDef* Job = FindJob(World, R->State.Job))
+	{
+		const FTrdPull P = TrdAttraction(World, *R, TrdJobIndex(*R), 450);
+		T += FString::Printf(TEXT("Metier : %s, %d ans de pratique, vitesse %d ; attrait %d (revenu cru %d, prestige %d, gout %d, corps %d, risque %d)\n"),
+			*Job->Name, TradeYears(World, *R, Job->Id), TradeSpeedOf(World, *R), P.Total, P.Income, P.Prestige, P.Taste, P.Body, P.Risk);
+	}
+	if (const FSimShop* S = FindShopOf(World, *R)) { T += FString::Printf(TEXT("Atelier a la maison : lieu %u, ouvert le jour %d\n"), S->Place.Value, S->SinceDay); }
+	for (const FSimTownDuty& O : World.TownDuties)
+	{
+		if (O.Holder != Id || O.Kind == ETownDuty::HealerDay) { continue; }
+		T += FString::Printf(TEXT("Fonction : %s\n"), O.Kind == ETownDuty::Gravedigger ? TEXT("fossoyeur") : O.Kind == ETownDuty::Executioner ? TEXT("bourreau") : TEXT("crieur"));
+	}
+	if (const FSimHousePlan* P = FindHousePlan(World, R->State.Home))
+	{
+		static const TCHAR* Values[] = { TEXT("par prudence ou par besoin"), TEXT("par honneur"), TEXT("par foi"), TEXT("pour la famille"), TEXT("par gout de l'argent") };
+		if (P->Saving != ESaving::None) { T += FString::Printf(TEXT("Le foyer met de cote pour %s, %s, depuis le jour %d\n"), SavingName(P->Saving), Values[FMath::Min<int32>(P->Reason, 4)], P->SinceDay); }
+		if (P->BadSeasons > 0) { T += FString::Printf(TEXT("Mauvaises saisons de suite : %d\n"), P->BadSeasons); }
+	}
+	if (const FSimHomeNeeds* N = FindHomeNeeds(World, R->State.Home))
+	{
+		T += FString::Printf(TEXT("Maison : manque%s%s%s%s%s%s ; nuits sans feu %d ; semaines de nourriture pauvre %d\n"), N->Lack == 0 ? TEXT(" rien") : TEXT(""),
+			N->Lack & HomeLack::Cloth ? TEXT(" des habits") : TEXT(""), N->Lack & HomeLack::Shoes ? TEXT(" des chaussures") : TEXT(""), N->Lack & HomeLack::Pot ? TEXT(" un pot") : TEXT(""),
+			N->Lack & HomeLack::Barrel ? TEXT(" un tonneau") : TEXT(""), N->Lack & HomeLack::Furniture ? TEXT(" un meuble") : TEXT(""), N->Cold, N->PoorWeeks);
+	}
+	return T;
+}
+
+bool ValidateTrades(const FSimWorld& World, FString& OutError)
+{
+	for (int32 i = 1; i < World.HousePlans.Num(); ++i)
+	{
+		if (World.HousePlans[i - 1].Home.Value >= World.HousePlans[i].Home.Value) { OutError = TEXT("Projets des foyers hors d'ordre"); return false; }
+	}
+	for (const FSimShop& S : World.Shops)
+	{
+		const FSimLocation* L = FindLocation(World, S.Place);
+		if (!L || L->Kind != ELocationKind::Workplace) { OutError = FString::Printf(TEXT("Atelier sans lieu : %u"), S.Place.Value); return false; }
+	}
+	for (const FSimLocation& L : World.Locations)
+	{
+		for (const FSimStockLine& Line : L.Stock) { if (Line.Quality >= (uint8)EQuality::Count) { OutError = TEXT("Qualite inconnue"); return false; } }
+	}
+	return true;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimHousePlan& P) { return Ar << P.Home << P.Purse << P.SinceDay << P.Saving << P.BadSeasons << P.Reason; }
+FArchive& operator<<(FArchive& Ar, FSimShop& S) { return Ar << S.Place << S.Owner << S.SinceDay << S.LastGainDay; }
+FArchive& operator<<(FArchive& Ar, FSimTownDuty& O) { return Ar << O.Holder << O.Day << O.Kind << O.Count; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

Un artisan rapide finit sa séance plus tôt. Les options de fagots et de foin.

```diff
--- avant
+++ apres
@@ -130,5 +130,5 @@
 				O.Choice.Recipe = Recipe;
 				// Phase 8 : malade, apprenti ou de garde, il met plus longtemps a faire la meme chose.
-				O.Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes * One / FMath::Max(200, FamilyWorkPerMille(World, R));
+				O.Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes * One / FMath::Max(200, FamilyWorkPerMille(World, R) * TradeSpeedOf(World, R) / One);   // phase 10A : et la main
 			}
 		}
@@ -181,5 +181,5 @@
 			O.Choice.Location = R.State.Home;
 			O.Choice.Recipe = Recipe;
-			O.Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes;
+			O.Choice.DurationMinutes = (int32)((int64)World.Catalog->Recipe(Recipe).DurationMinutes * CraftCookPerMille(World, R.State.Home) / One);
 			O.Score = Combine(C, UE_ARRAY_COUNT(C));
 			O.AddTerm(EScoreTerm::Food, C[0]);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

Version 17. Son bloc a sa propre fonction, pour qu'un essai puisse le retirer et fabriquer une vieille sauvegarde.

```diff
--- avant
+++ apres
@@ -41,4 +41,5 @@
 		SimWorldJustice = 15,                                 // + indices, prevot, affaires, peines
 		SimWorldOutlaw = 16,                                  // + hors-la-loi, argent parti
+		SimWorldCraft = 17,                                   // + ce qui s'use dans les maisons
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -392,4 +393,7 @@
 	World.Outlaw = Config.Outlaw;
 	World.Players = Config.Players;
+	World.Craft = Config.Craft;
+	World.Beasts = Config.Beasts;
+	World.Trade = Config.Trade;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
@@ -574,4 +578,12 @@
 static FArchive& operator<<(FArchive& Ar, FSimHiddenDeath& H) { return Ar << H.Npc << H.Day << H.Cause; }
 
+void SerializeCraftBlock(FArchive& Ar, FSimWorld& World)
+{
+	Ar << World.HomeNeeds << World.Animals << World.Flocks << World.Commons << World.NextAnimalId;
+	Ar << World.HousePlans << World.Shops << World.TownDuties << World.bTradesSeeded;
+	// La qualite, a part : le format des lignes de stock n'a pas change depuis la version 3.
+	for (FSimLocation& L : World.Locations) { for (FSimStockLine& Line : L.Stock) { Ar << Line.Quality; } }
+}
+
 bool SerializeSimWorld(FArchive& Ar, FSimWorld& World)
 {
@@ -879,4 +891,11 @@
 	else if (Ar.IsLoading()) { World.Outlaws.Empty(); World.MoneyAway = 0; World.PlayerLaw.Empty(); World.PlayerGoods.Empty(); }
 
+	// --- Version 17 : la phase 10A. Plus ancien : chacun a de bons habits, ils s'useront. ---
+	if (Version >= SimWorldCraft)
+	{
+		SerializeCraftBlock(Ar, World);
+	}
+	else if (Ar.IsLoading()) { World.HomeNeeds.Empty(); World.Animals.Empty(); World.Flocks.Empty(); World.Commons = FSimCommons(); World.NextAnimalId = 0; World.HousePlans.Empty(); World.Shops.Empty(); World.TownDuties.Empty(); World.bTradesSeeded = false; }
+
 	if (Ar.IsLoading() && !Ar.IsError())
 	{
@@ -903,4 +922,9 @@
 		RebuildLandDerived(World);
 		RebuildDailyLifeDerived(World);
+		if (Version < SimWorldCraft && World.bStocksSeeded && World.Eco.IsReady())   // tout de suite : un boeuf vendu avant la premiere nuit n'aurait pas de fiche
+		{
+			if (AnimalsOn(World)) { SeedAnimals(World); }
+			if (TradeOn(World)) { AddMissingWorkplaces(World); SeedTrades(World); }
+		}
 		if (World.Emotion.bEnabled && !World.Cemetery.IsValid()) { EnsureCemetery(World); }   // ancienne sauvegarde : le village se donne un cimetiere
 		if (Version < SimWorldFarm)
```

### `Source/VoxelAISimulationModule/Private/Test/SimCraftTest.cpp` (nouveau fichier)

Sept essais : vitesse, qualité, métiers, un an et sauvegarde, vieille sauvegarde, changement de métier, guérisseur.

```diff
--- avant
+++ apres
@@ -0,0 +1,256 @@
+#include "Misc/AutomationTest.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimFamily.h"
+#include "Sim/SimHealth.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 10A : besoins, betes, savoir-faire, qualite, changements de metier, ateliers. Noms prefixes "CrfTest".
+namespace
+{
+	void CrfTestWorld(FSimWorld& World, uint64 Seed, int32 Homes, bool bCraft = true)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 10;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Craft.bEnabled = bCraft;
+		CreateSimWorld(World, P, FSimRules(), Homes, Config);
+		EnableDailyLife(World);
+	}
+
+	void CrfTestSave(FSimWorld& World, TArray<uint8>& Bytes)
+	{
+		FMemoryWriter Ar(Bytes, true);
+		SerializeSimWorld(Ar, World);
+	}
+
+	int64 CrfTestBeasts(const FSimWorld& World)
+	{
+		int64 N = 0;
+		for (const FSimLocation& L : World.Locations) { for (const FSimStockLine& S : L.Stock) { N += BeastOf(World, S.GoodIndex) != INDEX_NONE ? S.Quantity : 0; } }
+		return N;
+	}
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftSpeedTest, "VoxelSim.Craft.Speed", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCraftSpeedTest::RunTest(const FString&)
+{
+	// Le tableau du brief, section 6.1.
+	const FTradeRules T;
+	const int32 Years[] = { 0, 1, 5, 10, 20, 30 }, Want[] = { 1000, 1025, 1075, 1100, 1120, 1128 };
+	for (int32 i = 0; i < 6; ++i) { TestEqual(*FString::Printf(TEXT("%d ans"), Years[i]), TradeSpeed(T, (int64)Years[i] * T.MinutesPerYear, false), Want[i]); }
+	// Venu sur le tard : 700, 800 au bout d'un an, 1000 au bout de trois.
+	TestEqual(TEXT("tard, premier jour"), TradeSpeed(T, 0, true), 700);
+	TestEqual(TEXT("tard, un an"), TradeSpeed(T, T.MinutesPerYear, true), 800);
+	TestEqual(TEXT("tard, trois ans"), TradeSpeed(T, 3 * (int64)T.MinutesPerYear, true), 1000);
+	int32 Last = 0;
+	for (int64 M = 0; M < 40 * (int64)T.MinutesPerYear; M += 20000)
+	{
+		const int32 S = TradeSpeed(T, M, true);
+		if (S < Last || S > 1150) { AddError(TEXT("la vitesse ne monte pas toujours, ou depasse le plafond")); break; }
+		Last = S;
+	}
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftQualityTest, "VoxelSim.Craft.Quality", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCraftQualityTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	CrfTestWorld(World, 1001, 20);
+	const FTradeRules& T = World.Trade;
+	TestTrue(TEXT("mauvais"), QualityFromNote(T, T.PoorBelow - 1) == EQuality::Poor);
+	TestTrue(TEXT("ordinaire"), QualityFromNote(T, T.PoorBelow) == EQuality::Common && QualityFromNote(T, T.GoodFrom - 1) == EQuality::Common);
+	TestTrue(TEXT("bon"), QualityFromNote(T, T.GoodFrom) == EQuality::Good);
+	TestTrue(TEXT("excellent"), QualityFromNote(T, T.ExcellentFrom) == EQuality::Excellent);
+
+	const FGoodIndex Axe = World.Catalog->FindGood(TEXT("Hache"));
+	if (!TestTrue(TEXT("la hache existe"), Axe.IsValid())) { return false; }
+	FSimLocation& Shop = *SimStock::Find(World, FindWorkplace(World, World.Jobs[2].Id));
+	FSimLocation& Home = *SimStock::Find(World, World.Population[0].State.Home);
+	SimStock::Take(Shop, Axe, 1000000);
+	SimStock::Take(Home, Axe, 1000000);
+	const int32 Lines = Shop.Stock.Num();
+	SimStock::ProduceMade(World, Shop, Axe, 1, (uint8)EQuality::Common);
+	SimStock::ProduceMade(World, Shop, Axe, 1, (uint8)EQuality::Excellent);
+	SimStock::ProduceMade(World, Shop, Axe, 1, (uint8)EQuality::Excellent);
+	TestEqual(TEXT("deux qualites, deux lignes"), Shop.Stock.Num(), Lines + 2);
+	TestEqual(TEXT("prix moyen des deux premieres"), QualityPricePerMille(World, Shop, Axe, 2), (1000 + 2200) / 2);
+	const FSimStockLine& Best = Shop.Stock.Last();
+	TestEqual(TEXT("une excellente hache dure 1,7 fois plus"), Best.Durability, World.Catalog->Good(Axe).MaxDurability * 1700 / 1000);
+	TestEqual(TEXT("tout part"), SimStock::Move(World, Shop, Home, Axe, 3), 3);
+	int32 Excellent = 0;
+	for (const FSimStockLine& L : Home.Stock) { Excellent += L.GoodIndex == Axe && L.Quality == (uint8)EQuality::Excellent ? L.Quantity : 0; }
+	TestEqual(TEXT("la qualite voyage avec la chose"), Excellent, 2);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftJobsTest, "VoxelSim.Craft.Jobs", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCraftJobsTest::RunTest(const FString&)
+{
+	FSimWorld World, Old;
+	CrfTestWorld(World, 1002, 60);
+	CrfTestWorld(Old, 1002, 60, false);
+	// 22 metiers s'apprennent. Le journalier (faute de mieux) et l'aventurier (on le devient) ne s'apprennent pas.
+	TestEqual(TEXT("24 metiers"), World.Jobs.Num(), 24);
+	TestEqual(TEXT("22 s'apprennent"), NumOpenJobs(World), 22);
+	TestEqual(TEXT("coupee : les sept metiers d'avant"), NumOpenJobs(Old), CraftOldJobs);
+	TArray<int32> Places;
+	CountJobPlaces(World, 600, Places);
+	for (int32 J = 0; J < World.Jobs.Num(); ++J)
+	{
+		if (World.Jobs[J].bEssential) { TestTrue(*FString::Printf(TEXT("%s : au moins un"), *World.Jobs[J].Name), Places[J] >= 1); }
+	}
+	for (const FNpcRecord& R : Old.Population) { if ((int32)R.State.Job.Value > CraftOldJobs) { AddError(TEXT("phase coupee : un metier nouveau est donne")); break; } }
+	TestTrue(TEXT("phase coupee : aucune donnee nouvelle"), Old.HomeNeeds.Num() == 0 && Old.Animals.Num() == 0 && Old.HousePlans.Num() == 0 && Old.TownDuties.Num() == 0 && !Old.bTradesSeeded);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftYearTest, "VoxelSim.Craft.YearAndSave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCraftYearTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	CrfTestWorld(World, 1003, 60);
+	const int64 Money = TotalMoney(World);
+	FString Error;
+	for (int32 m = 0; m < 14; ++m)
+	{
+		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+		if (!CheckSimInvariants(World, Error)) { AddError(FString::Printf(TEXT("mois %d : %s"), m, *Error)); return false; }
+	}
+	TestEqual(TEXT("l'argent ne bouge pas"), TotalMoney(World), Money);
+	TestTrue(TEXT("les maisons usent des choses"), World.HomeNeeds.Num() > 0);
+	TestTrue(TEXT("il y a des betes"), CrfTestBeasts(World) > 0 && World.Animals.Num() > 0);
+	TestTrue(TEXT("chaque foyer a sa bourse en memoire"), World.HousePlans.Num() > 30);
+	int32 Strong = 0;
+	for (const FNpcRecord& R : World.Population) { Strong += IsSimulatedNpc(R) && R.State.Attributes[(int32)EPhysicalAttribute::Strength] >= 300 ? 1 : 0; }
+	TestTrue(TEXT("les gens ont une force"), Strong > 100);
+	AddInfo(DescribeTrades(World));
+
+	TArray<uint8> Bytes, Bytes2;
+	CrfTestSave(World, Bytes);
+	FSimWorld Again;
+	CrfTestWorld(Again, 1003, 60);
+	{ FMemoryReader Ar(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(Ar, Again)); TestEqual(TEXT("jusqu'au bout"), Ar.Tell(), Ar.TotalSize()); }
+	CrfTestSave(Again, Bytes2);
+	TestTrue(TEXT("la sauvegarde relue est la meme"), Bytes == Bytes2);
+	AdvanceSimTo(World, World.Now + 100 * SimTime::Day);
+	AdvanceSimTo(Again, Again.Now + 100 * SimTime::Day);
+	TestEqual(TEXT("cent jours plus tard : meme empreinte"), ComputeSimWorldFingerprint(Again), ComputeSimWorldFingerprint(World));
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftOldSaveTest, "VoxelSim.Craft.OldSave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCraftOldSaveTest::RunTest(const FString&)
+{
+	// Un village de la phase 9 : la phase 10A n'existe pas encore. On retire son bloc et on remet le numero 16.
+	FSimWorld Before;
+	CrfTestWorld(Before, 1004, 60, false);
+	AdvanceSimTo(Before, Before.Now + 40 * SimTime::Day);
+	const int64 Money = TotalMoney(Before);
+	TArray<uint8> Bytes, Tail;
+	CrfTestSave(Before, Bytes);
+	{ FMemoryWriter Ar(Tail, true); SerializeCraftBlock(Ar, Before); }
+	Bytes.SetNum(Bytes.Num() - Tail.Num());
+	const int32 V16 = 16;
+	FMemory::Memcpy(Bytes.GetData() + 4, &V16, sizeof(int32));
+
+	FSimWorld World;
+	CrfTestWorld(World, 1004, 60);
+	{ FMemoryReader Ar(Bytes, true); if (!TestTrue(TEXT("version 16 relue"), SerializeSimWorld(Ar, World))) { return false; } }
+	TestEqual(TEXT("le meme argent"), TotalMoney(World), Money);
+	FString Error;
+	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+	if (!CheckSimInvariants(World, Error)) { AddError(Error); }
+	TestEqual(TEXT("les ateliers neufs ne creent pas d'argent"), TotalMoney(World), Money);
+	int32 Missing = 0;
+	for (int32 J = 0; J < World.Jobs.Num(); ++J)
+	{
+		Missing += IsJobOpen(World, J) && !World.Jobs[J].bWorksLand && !World.Jobs[J].PlaceType.IsNone() && !FindWorkplace(World, World.Jobs[J].Id).IsValid() ? 1 : 0;
+	}
+	TestEqual(TEXT("chaque metier a son lieu"), Missing, 0);
+	TestTrue(TEXT("les betes ont une fiche"), World.Animals.Num() > 0);
+	TestTrue(TEXT("les savoir-faire viennent de l'age"), World.bTradesSeeded);
+	AdvanceSimTo(World, World.Now + 380 * SimTime::Day);
+	TestEqual(TEXT("un an apres : le meme argent"), TotalMoney(World), Money);
+	int32 Fresh = 0;
+	for (const FNpcRecord& R : World.Population) { Fresh += IsSimulatedNpc(R) && (int32)R.State.Job.Value > CraftOldJobs ? 1 : 0; }
+	TestTrue(TEXT("les metiers nouveaux trouvent preneur"), Fresh > 0);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftChangeTest, "VoxelSim.Craft.ChangeJob", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCraftChangeTest::RunTest(const FString&)
+{
+	// Personne n'y pense : personne ne change. Tout le monde y pense et le nouveau n'a pas a valoir mieux : on change.
+	int32 Changes[2] = {};
+	for (int32 k = 0; k < 2; ++k)
+	{
+		FSimWorld World;
+		CrfTestWorld(World, 1005, 60);
+		World.Trade.OfferPerMille = k == 0 ? 0 : 1000;
+		World.Trade.BadSeasons = k == 0 ? 1000 : 2;
+		World.Trade.InjuredBelow = k == 0 ? 0 : 700;
+		if (k == 1)
+		{
+			World.Trade.MustBeat = 700;
+			for (FSimJobDef& J : World.Jobs) { if (J.Name == TEXT("Weaver") || J.Name == TEXT("Miller")) { J.WorkersPerThousand = 200; } }   // des places libres
+		}
+		const int64 Money = TotalMoney(World);
+		AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
+		Changes[k] = World.TradeStats.Changes;
+		TestEqual(TEXT("l'argent ne bouge pas"), TotalMoney(World), Money);
+		if (k == 0) { continue; }
+		int32 Kept = 0, Late = 0;
+		for (const FSimTradeChange& C : World.TradeStats.Log)
+		{
+			const FNpcRecord* R = World.FindNpc(C.Npc);
+			if (!R) { continue; }
+			FSkillId OldSkill, NewSkill;
+			OldSkill.Value = World.Jobs[C.From].Id.Value;
+			NewSkill.Value = World.Jobs[C.To].Id.Value;
+			const FNpcSkill* A = R->FindSkill(OldSkill);
+			const FNpcSkill* B = R->FindSkill(NewSkill);
+			Kept += A && A->Experience > 0 ? 1 : 0;
+			Late += B && B->Mastery == 1 ? 1 : 0;
+		}
+		TestTrue(TEXT("l'ancien savoir reste"), Kept > 0);
+		TestTrue(TEXT("le nouveau part de 700"), Late > 0);
+	}
+	TestEqual(TEXT("sans raison d'y penser, aucun changement"), Changes[0], 0);
+	TestTrue(TEXT("avec une raison, des changements"), Changes[1] > 0);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftHealerTest, "VoxelSim.Craft.Healer", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCraftHealerTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	CrfTestWorld(World, 1006, 60);
+	FNpcRecord* Healer = nullptr;
+	for (FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 20) { Healer = &R; break; } }
+	for (const FSimJobDef& J : World.Jobs) { if (J.Name == TEXT("Healer")) { Healer->State.Job = J.Id; } }
+	const FNpcRecord* Patient = nullptr;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home != Healer->State.Home) { Patient = &R; break; } }
+	const int64 Money = TotalMoney(World);
+	for (int32 k = 0; k < World.Trade.HealerVisits; ++k)
+	{
+		TestTrue(TEXT("encore une visite"), HealerCanVisit(World, *Healer));
+		NoteHealerVisit(World, *Healer, Patient->State.Home);
+	}
+	TestFalse(TEXT("six, pas sept"), HealerCanVisit(World, *Healer));
+	TestEqual(TEXT("payee ou nourrie, sans creer d'argent"), TotalMoney(World), Money);
+	World.Now += SimTime::Day;
+	TestTrue(TEXT("demain, il recommence"), HealerCanVisit(World, *Healer));
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimDailyLifeTest.cpp` (modifié)

**Test existant modifié.** Une maison neuve a des courses à faire, et elles passent avant la taverne. L'essai prend quelqu'un que rien n'attend.

```diff
--- avant
+++ apres
@@ -384,4 +384,11 @@
 		return Relax;
 	};
+	// Phase 10A : une maison neuve a des courses a faire. On prend quelqu'un que rien n'attend ce soir-la.
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
+		Base = &R;
+		if (CountRelax(100) > 0) { break; }
+	}
 	const int32 Social = CountRelax(100);
 	const int32 Shy = CountRelax(-100);
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

**Test existant modifié.** La vieille sauvegarde retire aussi le bloc de la 10A, dont la taille dépend des stocks.

```diff
--- avant
+++ apres
@@ -694,4 +694,10 @@
 		TestTrue(TEXT("sauvegarde phase 6"), SerializeSimWorld(Writer, P6));
 	}
+	{
+		TArray<uint8> Tail;                                       // d'abord la phase 10A : sa taille depend du nombre de lignes de stock
+		FMemoryWriter Writer(Tail, true);
+		SerializeCraftBlock(Writer, P6);
+		Bytes.SetNum(Bytes.Num() - Tail.Num());
+	}
 	bool bZeros = Bytes.Num() > 204;
 	for (int32 i = Bytes.Num() - 204; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
```

### `Source/VoxelAISimulationModule/Private/Test/SimFarmTest.cpp` (modifié)

**Test existant modifié.** L'essai des semences mangées compare deux moissons à 10 % près : la 10A y est coupée.

```diff
--- avant
+++ apres
@@ -29,5 +29,5 @@
 	};
 
-	void FarmTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bMild, TSharedPtr<FSimLandMap> Land = nullptr, int32 FloodExposedDm = -1)
+	void FarmTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bMild, TSharedPtr<FSimLandMap> Land = nullptr, int32 FloodExposedDm = -1, bool bCraft = true)
 	{
 		FPopulationGenParams P;
@@ -46,4 +46,5 @@
 			Config.Belief.InitialFloodSpreadPerMille = 0;
 		}
+		Config.Craft.bEnabled = bCraft;
 		CreateSimWorld(World, P, FSimRules(), Households, Config);
 		EnableDailyLife(World);
@@ -128,8 +129,6 @@
 	// B est seul au monde : ni aumone de la halle, ni don des voisins (phase 8). La halle de C fait l'aumone. D n'a que ses voisins.
 	FSimWorld A, B, C, D;
-	FarmTestMakeWorld(A, 2026, 20, true);
-	FarmTestMakeWorld(B, 2026, 20, true);
-	FarmTestMakeWorld(C, 2026, 20, true);
-	FarmTestMakeWorld(D, 2026, 20, true);
+	// Sans la phase 10A : l'essai compare deux moissons a 10 % pres, et ses betes, son foin et ses metiers font bouger les bras d'un village a l'autre.
+	for (FSimWorld* W : { &A, &B, &C, &D }) { FarmTestMakeWorld(*W, 2026, 20, true, nullptr, -1, false); }
 	B.Economy.AlmsFromPerMille = MAX_int32;
 	D.Economy.AlmsFromPerMille = MAX_int32;
```

### `Source/VoxelAISimulationModule/Private/Test/SimLifeTest.cpp` (modifié)

**Test existant modifié.** Quatre métiers n'ont pas de lieu à eux : colporteur, soldat, journalier, aventurier. L'essai vérifie maintenant qu'ils n'en ont vraiment pas.

```diff
--- avant
+++ apres
@@ -286,4 +286,10 @@
 	for (const FSimJobDef& Job : World.Jobs)
 	{
+		// Phase 10A : le colporteur, le soldat, le journalier et l'aventurier n'ont pas d'atelier, par choix.
+		if (Job.PlaceType.IsNone())
+		{
+			TestFalse(*FString::Printf(TEXT("%s : pas de lieu a lui"), *Job.Name), FindWorkplace(World, Job.Id).IsValid());
+			continue;
+		}
 		const FSimLocation* Workplace = FindLocation(World, FindWorkplace(World, Job.Id));
 		TestTrue(*FString::Printf(TEXT("Lieu de travail de %s"), *Job.Name),
```

### `Source/VoxelAISimulationModule/Private/Test/SimOutlawTest.cpp` (modifié)

**Test existant modifié.** L'ordre des habitants a changé, et les deux premiers n'avaient pas le droit de se tuer. L'essai choisit une cible permise et vérifie que le projet commence.

```diff
--- avant
+++ apres
@@ -108,10 +108,12 @@
 	World.Conflict.Plot.TavernBlowsPerMillion = 20000;
 	AdvanceSimTo(World, World.Now + 90 * SimTime::Day);
-	const TArray<FNpcId> P = OutTestAdults(World, 12);
+	TArray<FNpcId> P = OutTestAdults(World, 12);
 	if (!TestTrue(TEXT("douze adultes"), P.Num() == 12)) { return false; }
+	// La cible doit etre permise : ni un proche, ni son conjoint. On prend la premiere qui l'est.
+	for (int32 k = 1; k < P.Num(); ++k) { if (IsAllowedTarget(World, P[0], P[k], EViolenceKind::Kill)) { P.Swap(1, k); break; } }
 	const FNpcId Player = OutTestPlayer(World, 1);
 	const int32 Today = (int32)(World.Now / SimTime::Day);
 	AddGrievance(World, P[0], P[1], EGrievanceCause::KinKilled, 1000);
-	StartPlot(World, P[0], P[1], (uint8)EGrievanceCause::KinKilled);
+	TestTrue(TEXT("le projet commence"), StartPlot(World, P[0], P[1], (uint8)EGrievanceCause::KinKilled));
 	AddInjury(World, P[2], EFightPart::Leg, EWoundSeverity::Grave, EFightWeapon::Knife);
 	const uint32 Case = OpenCase(World, EFactType::Struck, P[2], P[2], FLocationId(), FIntPoint(100000, 100000), Today, 0, false);
```

### `Source/VoxelAISimulationModule/Private/Test/SimPlotTest.cpp` (modifié)

**Test existant modifié.** Plus de graines : avec 24 métiers, moins d'agresseurs ont un outil chez eux et moins d'attaques tuent. Et `-nocraft`, pour comparer.

```diff
--- avant
+++ apres
@@ -1,3 +1,5 @@
 #include "Misc/AutomationTest.h"
+#include "Misc/CommandLine.h"
+#include "Misc/Parse.h"
 #include "Sim/SimWorld.h"
 #include "Sim/SimPlot.h"
@@ -24,4 +26,5 @@
 		Config.Catalog = LoadDefaultSimCatalog();
 		Config.DailyLife.bUseUtility = true;
+		Config.Craft.bEnabled = !FParse::Param(FCommandLine::Get(), TEXT("nocraft"));   // -nocraft : pour comparer avec la phase 9
 		CreateSimWorld(World, P, FSimRules(), 60, Config);
 		EnableDailyLife(World);
@@ -71,5 +74,5 @@
 {
 	int32 Attempts = 0, Dead = 0, Hidden = 0, Found = 0;
-	for (uint64 Seed = 921; Seed < 951 && Dead < 4; ++Seed)
+	for (uint64 Seed = 2000; Seed < 2200 && Dead < 4; ++Seed)
 	{
 		FSimWorld World;
```

### `Source/VoxelAISimulationModule/Private/Test/SimTenureTest.cpp` (modifié)

**Test existant modifié.** La maison choisie était au centre : le limon de l'essai tombait sous les maisons. Il prend la ferme la plus à l'ouest.

```diff
--- avant
+++ apres
@@ -103,5 +103,12 @@
 	FSimWorld Probe;
 	TenureTestMakeWorld(Probe, 31, 30, TenureTestMap(Built), FTenureRules(), false);
-	const FLocationId Home = TenureTestPeasantHome(Probe);
+	// Le foyer paysan le plus a l'ouest : la riviere passe a l'ouest de chez lui, donc hors du village. Au centre, le limon serait sous les maisons.
+	const FSimJobDef* LandJob = Probe.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.bWorksLand; });
+	FLocationId Home;
+	for (const FNpcRecord& R : Probe.Population)
+	{
+		const FSimLocation* L = LandJob && IsSimulatedNpc(R) && R.State.Job == LandJob->Id ? FindLocation(Probe, R.State.Home) : nullptr;
+		if (L && (!Home.IsValid() || L->PositionMeters.X < FindLocation(Probe, Home)->PositionMeters.X)) { Home = L->Id; }
+	}
 	if (!TestTrue(TEXT("Un foyer paysan"), Home.IsValid())) { return false; }
 	const FIntVector HomeM = FindLocation(Probe, Home)->PositionMeters;
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Quatre domaines de hasard à part : un tirage de plus ici ne change aucun tirage ailleurs.

```diff
--- avant
+++ apres
@@ -66,4 +66,8 @@
 	Justice = 27,            // phase 9B : temoins, enquete, peines
 	Outlaw = 28,             // phase 9C : bannis
+	CraftNeeds = 29,         // phase 10A : usure de depart des affaires d'une maison
+	CraftWork = 30,          // phase 10A : qualite d'une piece
+	Animals = 31,            // phase 10A : betes
+	Trade = 32,              // phase 10A : choix du metier
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimAnimals.h` (nouveau fichier)

Une fiche de 16 octets par grosse bête, un compte de 12 octets par petit troupeau.

```diff
--- avant
+++ apres
@@ -0,0 +1,175 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+struct FSimLocation;
+struct FSimDate;
+
+// =====================================================================
+//  Les betes (phase 10A, section 7)
+//
+//  Une GROSSE bete (boeuf, vache, cheval) a deux ecritures :
+//    - la ligne de stock dit COMBIEN il y en a : le labour, la halle et le boucher s'en servent ;
+//    - la fiche FSimAnimal dit LAQUELLE : son age, son sexe, sa sante.
+//  Deux ecritures finissent toujours par se contredire si chacun peut en changer une seule. Ici, personne ne le peut :
+//  SimStock (Add, Move, Consume, Destroy) appelle ce fichier des que la marchandise est une bete. ValidateAnimals recompte.
+//
+//  Les PETITES betes (moutons, porcs, poules) sont seulement comptees, par maison.
+//
+//  Une naissance : la jeune bete a une fiche, mais n'entre dans le stock qu'adulte. On ne laboure pas avec un veau.
+// =====================================================================
+
+// Place dans FAnimalRules::Species. SAUVEGARDE : ne jamais renumeroter.
+namespace EBeast { constexpr uint8 Ox = 0, Cow = 1, Horse = 2, Sheep = 3, Pig = 4, Hen = 5; }
+enum class EBeastState : uint8 { Young = 0, Adult = 1 };
+
+// Une grosse bete. 16 octets, triees par numero.
+struct FSimAnimal
+{
+	uint32      Id = 0;
+	FLocationId Home;
+	int32       BirthDay = 0;            // jours depuis l'an 0
+	uint8       Species = 0;
+	uint8       Sex = 0;                 // 0 = femelle, 1 = male
+	uint8       Health = 100;
+	uint8       State = (uint8)EBeastState::Adult;
+};
+static_assert(sizeof(FSimAnimal) == 16, "FSimAnimal : 16 octets");
+
+// Les petites betes d'une maison, pour une espece. 12 octets, triees par maison puis par espece.
+struct FSimFlock
+{
+	FLocationId Home;
+	uint16 Adults = 0;
+	uint16 Young = 0;
+	uint8  Species = 0;
+	uint8  Health = 100;
+	uint16 Carry = 0;                    // fractions de naissances, en pour mille
+};
+static_assert(sizeof(FSimFlock) == 12, "FSimFlock : 12 octets");
+
+// Une espece. Des DONNEES : en ajouter une a la fin du tableau ne demande aucun code.
+struct FSpeciesDef
+{
+	FName Name;
+	FName Good;                          // marchandise du catalogue. Vide : une petite bete, seulement comptee
+	bool  bDomestic = true;              // faux : sauvage (plus tard), jamais dans une maison
+	int32 WeightKg = 0;
+	int32 WinterFoodDg = 0;              // fourrage par jour d'hiver, en centaines de grammes
+	int32 SummerFoodDg = 0;              // herbe par jour
+	int32 BirthPerMille = 0;             // petits par femelle (petites betes : par adulte) et par an
+	int32 MaleSpecies = INDEX_NONE;      // ce que devient un petit male : le veau d'une vache fait un boeuf
+	int32 MatureDays = 730;
+	int32 LifeYears = 15;
+	int32 MeatPortions = 0;
+	int32 Hides = 0;
+	int32 WoolPerYear = 0;
+	int32 CheesePerMonth = 0;            // par femelle, a la belle saison
+	int32 EggsPerMonth = 0;
+	int32 SpeedPerMille = 1000;          // attelee, par rapport a un homme a pied
+	int32 Keep = 0;                      // adultes qu'une maison garde au plus en entrant dans l'hiver
+	int32 StartPerMille = 0;             // part des foyers paysans qui en ont au depart
+	int32 StartCount = 0;
+};
+
+struct FAnimalRules
+{
+	bool bEnabled = true;                // coupe aussi quand FCraftRules l'est
+	TArray<FSpeciesDef> Species;
+	VOXELAISIMULATIONMODULE_API FAnimalRules();
+	int32 BreederFlock = 40;             // un eleveur garde un vrai troupeau. A 15, plus de la moitie des foyers manquaient d'habits
+	int32 LandlessHensPerMille = 500;
+	// --- Le fourrage ---
+	int32 StrawPerMilleGrain = 1000;     // un kilo de paille par kilo de grain battu
+	int32 StrawMaxPerMille = 500;        // la paille nourrit mal : la moitie de la ration au plus
+	int32 OatsWorthPerMille = 2000;      // un kilo d'avoine remplace deux kilos de foin
+	int32 HayPerHa = 1500;               // [P]
+	int32 GrassPerHa = 3000;             // ce que les communaux donnent a paitre d'avril a octobre [P]
+	int32 FallowGrassPerHa = 1000;
+	int32 MeadowPerMille = 300;          // part des communaux que l'on fauche
+	int32 CommonsRadiusM = 1500;         // autour de la halle
+	int32 HayFirstDay = 152, HayLastDay = 190;   // juin et debut juillet, avant la moisson
+	int32 HayMinutesPerHa = 2400;
+	int32 HayUrgency = 550;
+	int32 HayMarginPerMille = 1100;
+	// --- La sante ---
+	int32 StarveHealthMonth = 60;        // un mois sans rien : 60 points sur 100
+	int32 RecoverMonth = 20;
+	int32 OvergrazedHealth = 20;
+	// --- L'automne ---
+	int32 CullFloorPerMille = 500;       // le plus temeraire parie encore avec la moitie du foin
+	int32 CullCautionPerMille = 400;     // le plus prudent tue des qu'il en manque un dixieme
+	int32 SaltPerPortions = 20;
+	int32 PlaguePerMille = 30;           // par an
+	int32 PlagueKillsPerMille = 250;
+	int32 SaltCarried = 5;               // sel pour 100 bouches, apporte par les colporteurs. PROVISOIRE : la phase 10D le fera venir par la route
+};
+
+// Les communaux, mesures une fois par an. ETAT sauvegarde.
+struct FSimCommons
+{
+	int32 AreaHa = 0;
+	int32 HayLeftKg = 0;                 // foin encore sur pied
+	int32 LoadPerMille = 0;              // besoin / herbe
+	int32 Year = -1;
+};
+
+struct FAnimalStats
+{
+	int32 Births = 0, OldAge = 0, Starved = 0, Plague = 0, Culled = 0, FlockCulled = 0, FlockStarved = 0, ShortHomes = 0, Bets = 0, WorstLoad = 0;
+	int64 HayCutKg = 0, FodderEatenKg = 0, MissingKg = 0;
+	// Un foyer qui a parie et perdu : une histoire a raconter.
+	FLocationId StoryHome;
+	int32 StoryDay = 0, StoryHave = 0, StoryNeed = 0, StoryDead = 0;
+};
+
+VOXELAISIMULATIONMODULE_API bool AnimalsOn(const FSimWorld& World);
+/** L'espece de cette marchandise. INDEX_NONE : pas une bete, ou les betes sont coupees. */
+VOXELAISIMULATIONMODULE_API int32 BeastOf(const FSimWorld& World, FGoodIndex Good);
+
+// Le seul chemin. SimStock s'en charge : personne d'autre n'a a appeler ces trois fonctions.
+namespace SimAnimals
+{
+	VOXELAISIMULATIONMODULE_API void Add(FSimWorld& World, FLocationId Home, int32 Species, int32 Count, int32 AgeDays);
+	VOXELAISIMULATIONMODULE_API void Remove(FSimWorld& World, FLocationId Home, int32 Species, int32 Count);
+	VOXELAISIMULATIONMODULE_API void MoveHome(FSimWorld& World, FLocationId From, FLocationId To, int32 Species, int32 Count);
+}
+
+VOXELAISIMULATIONMODULE_API int32 FlockCount(const FSimWorld& World, FLocationId Home, int32 Species);
+/** Les betes de depart, et celles d'une vieille sauvegarde qui n'avait que des lignes de stock. */
+VOXELAISIMULATIONMODULE_API void  SeedAnimals(FSimWorld& World);
+/** Recompte les rations de chaque maison (derive). */
+VOXELAISIMULATIONMODULE_API void  RebuildHerds(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  AnimalVillageDay(FSimWorld& World, const FSimDate& Date);
+/** Fourrage que ce foyer donnera d'ici la fin de l'hiver, en kg. */
+VOXELAISIMULATIONMODULE_API int32 WinterFodderKg(const FSimWorld& World, FLocationId Home);
+/** Foin qu'il lui reste a faucher ou a acheter, la paille deduite. */
+VOXELAISIMULATIONMODULE_API int32 HayMissingKg(const FSimWorld& World, const FSimLocation& Home);
+/** Ce que ces betes donnent de fumier, en « betes de trait ». */
+VOXELAISIMULATIONMODULE_API int32 ManureBeasts(const FSimWorld& World, const FSimLocation& Home);
+VOXELAISIMULATIONMODULE_API FString DescribeAnimals(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool  ValidateAnimals(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimAnimal& A);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFlock& F);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCommons& C);
+
+// ---------- Pour l'affichage, plus tard ----------
+struct FAnimalView
+{
+	uint32    Id = 0;
+	uint8     Species = 0;
+	bool      bYoung = false;
+	FIntPoint Meters = FIntPoint::ZeroValue;
+};
+
+class IAnimalView
+{
+public:
+	virtual ~IAnimalView() = default;
+	virtual void ShowAnimals(const TArray<FAnimalView>& Animals) = 0;
+};
+
+/** Ou se tient cette bete : au pre le jour a la belle saison, sinon chez elle. Calcule, jamais garde. */
+VOXELAISIMULATIONMODULE_API FIntPoint AnimalPosition(const FSimWorld& World, const FSimAnimal& Animal);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCraft.h` (nouveau fichier)

L'interrupteur de la 10A et les 16 octets de besoins d'un foyer.

```diff
--- avant
+++ apres
@@ -0,0 +1,88 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimEconomy.h"
+
+struct FSimWorld;
+struct FSimJobDef;
+
+// =====================================================================
+//  Phase 10A : de quoi vivre.
+//  Metiers au pour mille, savoir-faire, qualite, betes, besoins nouveaux, choix du metier.
+//  Coupee (bEnabled = false) : l'ancien tirage des metiers, et tout le reste de la phase 9, au bit pres.
+// =====================================================================
+struct FCraftRules
+{
+	bool  bEnabled = true;
+	int32 EssentialFrom = 300;             // des 300 habitants : au moins un meunier, un forgeron, un guerisseur
+
+	// --- Les besoins (section 8). Aucun ne tue directement : seule la faim le fait ---
+	int32 ClothDays = 700, ShoeDays = 400; // un vetement, une paire, par personne
+	int32 PotDays = 200, BarrelDays = 1500, FurnitureDays = 3000;   // par foyer
+	int32 HeatBelowDeciC = 50;             // sous 5 degres, on chauffe
+	int32 HeatWood = 2;
+	int32 ColdNights = 3;                  // a partir de la, les petits et les vieux en souffrent
+	int32 ColdFrailPerMille = 1200;        // letalite d'une maladie, moins de 5 ans et plus de 60
+	int32 RagsFluPerMille = 1500;          // risque de grippe sans habits ni chaussures
+	int32 PoorWeeks = 4;                   // un seul groupe d'aliments pendant un mois
+	int32 PoorFoodPerMille = 1050;         // letalite d'une maladie
+	int32 NoPotCookPerMille = 1200;        // la cuisine dure plus longtemps
+	int32 LackSadness = 60;                // une fois par mois, pour les plus de 12 ans
+
+	// Ce que la halle aime avoir en reserve, en plus de FEconomyRules::HallTargets. Valeur : pour mille de la reference du catalogue.
+	TArray<FHallTarget> HallTargets = {
+		{ TEXT("Farine"), 60, 900 }, { TEXT("Pain"), 60, 233 }, { TEXT("Viande"), 40, 300 }, { TEXT("ViandeSalee"), 20, 400 }, { TEXT("Fromage"), 40, 300 },
+		{ TEXT("Foin"), 100, 100 }, { TEXT("Vache"), 1, 1000 }, { TEXT("Laine"), 15, 1000 }, { TEXT("Peau"), 2, 1000 }, { TEXT("Cuir"), 3, 1000 },
+		{ TEXT("Argile"), 10, 1000 }, { TEXT("Planche"), 15, 1000 }, { TEXT("Drap"), 5, 1000 }, { TEXT("Vetement"), 6, 1000 }, { TEXT("Chaussures"), 8, 1000 },
+		{ TEXT("Pot"), 6, 1000 }, { TEXT("Tonneau"), 2, 1000 }, { TEXT("Meuble"), 2, 1000 }, { TEXT("Sel"), 5, 1000 },
+	};
+};
+
+namespace HomeLack { constexpr uint8 Cloth = 1, Shoes = 2, Pot = 4, Barrel = 8, Furniture = 16; }
+namespace FoodGroup { constexpr uint8 Grain = 1, Vegetable = 2, Meat = 4, Dairy = 8, Drink = 16; }
+
+// Ce qui s'use et manque dans une maison habitee. 16 octets, triees par maison.
+struct FSimHomeNeeds
+{
+	FLocationId Home;
+	uint16 Cloth = 0;                      // jours-personne depuis le dernier vetement use
+	uint16 Shoes = 0;
+	uint16 Days = 0;                       // jours, pour les pots, les tonneaux et les meubles
+	uint8  Lack = 0;                       // HomeLack : ce qu'il faudrait racheter
+	uint8  Week = 0;                       // FoodGroup : ce qui a ete mange cette semaine
+	uint8  LastWeek = 0;
+	uint8  PoorWeeks = 0;                  // semaines de suite avec un seul groupe
+	uint8  Cold = 0;                       // nuits de suite sans feu, par grand froid
+	uint8  Made = 0;                       // qualite (EQuality) des quatre premiers objets, deux bits chacun
+};
+static_assert(sizeof(FSimHomeNeeds) == 16, "FSimHomeNeeds : 16 octets");
+
+struct FCraftStats { int64 Worn[5] = {}, Lacked[5] = {}, HeatWood = 0, ColdHomes = 0, HeatDays = 0, PoorHomeWeeks = 0, HomeWeeks = 0; };
+
+inline constexpr int32 CraftOldJobs = 7;   // les metiers d'avant la phase 10 : les sept premiers, ordre fige
+
+VOXELAISIMULATIONMODULE_API bool  CraftOn(const FSimWorld& World);
+/** Ce metier existe-t-il dans ce monde ? Les metiers de la phase 10 n'existent pas si elle est coupee. */
+VOXELAISIMULATIONMODULE_API bool  IsJobOpen(const FSimWorld& World, int32 JobIndex);
+/** Combien de metiers on peut apprendre ou rever de faire : les premiers de la table. L'aventurier (0 place) n'en est pas. */
+VOXELAISIMULATIONMODULE_API int32 NumOpenJobs(const FSimWorld& World);
+/** Les places de chaque metier pour ce nombre d'habitants vivants. */
+VOXELAISIMULATIONMODULE_API void  CountJobPlaces(const FSimWorld& World, int32 Inhabitants, TArray<int32>& OutPlaces);
+VOXELAISIMULATIONMODULE_API const FSimHomeNeeds* FindHomeNeeds(const FSimWorld& World, FLocationId Home);
+/** Chaque nuit : on use, on chauffe, on compte. */
+VOXELAISIMULATIONMODULE_API void  CraftVillageDay(FSimWorld& World);
+/** Un repas chez soi : ce qui n'a pas encore ete mange cette semaine d'abord. Invalide : la phase est coupee, ou plus rien. */
+VOXELAISIMULATIONMODULE_API FGoodIndex CraftChooseFood(const FSimWorld& World, const FSimLocation& Home);
+VOXELAISIMULATIONMODULE_API void  CraftNoteFood(FSimWorld& World, FLocationId Home, uint8 Group);
+VOXELAISIMULATIONMODULE_API uint8 FoodGroupOf(const FSimWorld& World, FGoodIndex Good);
+/** Letalite d'une maladie, en pour mille : froid, nourriture pauvre. 1000 si la phase est coupee. */
+VOXELAISIMULATIONMODULE_API int32 CraftFrailPerMille(const FSimWorld& World, const FNpcRecord& R);
+/** Risque d'attraper la grippe : sans habits, plus fort. */
+VOXELAISIMULATIONMODULE_API int32 CraftFluPerMille(const FSimWorld& World, const FNpcRecord& R);
+VOXELAISIMULATIONMODULE_API int32 CraftCookPerMille(const FSimWorld& World, FLocationId Home);
+VOXELAISIMULATIONMODULE_API FString DescribeCraft(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool  ValidateCraft(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimHomeNeeds& N);
+/** Le journalier : celui qui n'a pas de place ailleurs. INDEX_NONE si la phase est coupee. */
+VOXELAISIMULATIONMODULE_API int32 LabourerJob(const FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEconomy.h` (modifié)

`ProduceMade` : produire une pièce d'une qualité donnée.

```diff
--- avant
+++ apres
@@ -25,5 +25,5 @@
 // =====================================================================
 
-struct FHallTarget { FName Good; int32 PerHundredMouths = 0; };   // ce que la halle aime avoir en reserve
+struct FHallTarget { FName Good; int32 PerHundredMouths = 0; int32 ValuePerMille = 1000; };   // ce que la halle aime avoir en reserve
 
 // Reglages. Configuration : non sauvegardee. L'argent est en DENIERS : 100 deniers = 1 de ReferenceValue du catalogue.
@@ -93,8 +93,14 @@
 	TArray<FGoodIndex>   Foods;          // ce qui se mange tel quel, dans l'ordre de preference
 	TArray<FRecipeIndex> HomeRecipes;    // ce qu'on cuisine chez soi (metier « Foyer » du catalogue)
+	FRecipeIndex Faggots;                // phase 10A : le bois mort pour se chauffer
 	FRecipeIndex DeadWood;               // ramasser du bois mort : pour qui a du grain mais pas de quoi acheter une buche
 	TArray<FGoodIndex>   FarmTools;      // outils que le travail des champs use
 	FRecipeIndex FarmRecipe[(int32)EFarmStep::Count];
 	TArray<int32> HallTarget;            // par marchandise : reserve voulue pour 100 bouches
+	TArray<int32> HallValue;             // par marchandise : valeur, en pour mille de la reference du catalogue
+	FGoodIndex   LackGood[5];            // phase 10A : dans l'ordre des bits de HomeLack
+	FGoodIndex   Bread, Meat, SaltMeat, Cheese, Eggs, Soup, Salt, Hay, Straw, Wool, Hide;
+	TArray<int8> FoodRole;               // par marchandise : 0 rien, 1 a 4 un grain (ECrop), 10 un plat pret. Un seul parcours du stock suffit
+	TArray<FGoodIndex> BeastGood;        // phase 10A : la marchandise de chaque espece (invalide : une petite bete). Vide : phase coupee
 	int32        TeamBit = INDEX_NONE;   // bit d'outil « attelage »
 	FLocationId  Hall;
@@ -114,4 +120,6 @@
 	/** Pareil, a l'usure donnee. Les outils de meme usure partagent une ligne. */
 	VOXELAISIMULATIONMODULE_API void  AddWorn(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, int32 Durability);
+	/** Une piece faite ici : sa qualite change sa duree de vie. Compte comme Produce. Quality : EQuality. */
+	VOXELAISIMULATIONMODULE_API void  ProduceMade(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, uint8 Quality);
 	/** Retire jusqu'a Quantity, sans compteur ; renvoie ce qui a vraiment ete retire. */
 	VOXELAISIMULATIONMODULE_API int32 Take(FSimLocation& Location, FGoodIndex Good, int32 Quantity);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h` (modifié)

Cette cause, à la fin de la liste sauvegardée.

```diff
--- avant
+++ apres
@@ -70,4 +70,5 @@
 	HouseBurnt = 37,     // phase 9 : sa maison a brule
 	TookLife = 38,       // phase 9 : il a tue CauseId
+	Lacking = 39,        // phase 10A : froid, haillons ou toujours le meme pain
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFarm.h` (modifié)

L'étape « faner », à la fin.

```diff
--- avant
+++ apres
@@ -50,4 +50,5 @@
 	Rest,          // aucun geste : la jachere passe l'hiver. Sans cette attente, une sole glanee tot serait fumee le meme ete.
 	Clear,         // preparer une terre neuve : retourner la prairie, defricher, batir les terrasses (SimTenure.h). Hors calendrier.
+	Hay,           // phase 10A : la fenaison, sur les communaux. Hors des soles : le foyer fauche ce que ses betes mangeront.
 	Count
 };
@@ -132,4 +133,5 @@
 		{ NAME_None,             0,    0 },    // le repos : aucun geste
 		{ TEXT("Defricher"),     0,  600 },    // la duree vient de la parcelle (PrepMinutesLeft) ; urgence fixe : sans lui, pas de recolte
+		{ TEXT("Faner"),         0,  550 },    // FAnimalRules
 	};
 	// La suite des etapes. Les fins de dates sont croissantes dans chaque culture : une etape fermee ne revient pas avant trois ans.
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlaces.h` (modifié)

La qualité dans une ligne de stock ; prestige, risque et force dans un métier.

```diff
--- avant
+++ apres
@@ -37,4 +37,5 @@
 	int32      Durability = 0;
 	FGoodIndex GoodIndex;          // derive, non sauvegarde
+	uint8      Quality = 0;        // phase 10A : EQuality (SimTrade.h). 0 = ordinaire. Fait partie de la cle de regroupement
 };
 
@@ -65,9 +66,16 @@
 	FJobId  Id;                                     // = position dans World.Jobs + 1
 	FString Name;
-	int32   WorkersPerHundred = 0;                  // postes pour 100 habitants vivants
+	int32   WorkersPerHundred = 0;                  // postes pour 100 habitants vivants : l'ancien tirage, si la phase 10A est coupee
+	int32   WorkersPerThousand = 0;                 // phase 10A : postes pour 1000 habitants vivants
 	int32   MinAgeYears = 16;
 	int32   MaxAgeYears = 60;                       // au-dela : retraite au menage annuel suivant
 	FName   CatalogJob;                             // ligne de la table Jobs du catalogue (recettes). None = pas de recette.
 	FName   PlaceType;                              // type du lieu de travail cree pour ce metier
+	bool    bTownPaid = false;                      // ne fabrique rien : la halle le paie a la semaine
+	bool    bEssential = false;                     // phase 10A : au moins un des 300 habitants
+	bool    bLabourer = false;                      // phase 10A : celui qui n'a pas de place ailleurs
+	int32   Prestige = 400;                         // phase 10A : ce que le village en pense, 0 a 1000
+	int32   Risk = 50;                              // phase 10A : ce que tout le monde sait du danger, 0 a 1000
+	bool    bHard = false;                          // phase 10A : un metier de force
 	bool    bWorksLand = false;                     // paysan : pas d'atelier commun, chaque FOYER a son champ (SimLand.h)
 	// PAS d'heures de debut et de fin : l'heure de travail est un CALCUL (tuto Phase 0, "definition / etat / calcul").
@@ -109,4 +117,6 @@
 VOXELAISIMULATIONMODULE_API void SetHome(FSimWorld& World, FNpcRecord& Record, FLocationId Home);
 /** Les jeunes maries : chez lui, chez elle, ou dans une maison vide. La ou il y aura le plus de terre par bouche. */
+/** Phase 10A : une vieille sauvegarde n'a pas les ateliers des metiers nouveaux. Leur caisse vient de la halle. */
+VOXELAISIMULATIONMODULE_API void AddMissingWorkplaces(FSimWorld& World);
 /** Une maison sans champ ni metier (vieillards, orphelins) : ses habitants rejoignent un proche qui a de quoi vivre. Mouths doit etre a jour. */
 VOXELAISIMULATIONMODULE_API void JoinKin(FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTrade.h` (nouveau fichier)

Leurs règles et leurs données.

```diff
--- avant
+++ apres
@@ -0,0 +1,165 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+struct FSimLocation;
+struct FSimDate;
+struct FSimRecipeDef;
+
+// =====================================================================
+//  Le metier (phase 10A, sections 5.2, 5.4, 6, 8.1 et 9)
+//
+//  - Le savoir-faire : des minutes de travail, par personne et par metier. Il rend plus rapide, vite au debut, presque plus ensuite.
+//  - La qualite : quatre niveaux. Elle vient de la main, de l'outil, de la matiere et d'un peu de chance.
+//  - Changer de metier : rare. On n'y pense que dans trois cas, et on ne voit que ce que l'on voit chez les gens que l'on connait.
+//  - Ouvrir un atelier chez soi, avec l'accord du village.
+//  - Le projet d'epargne d'un foyer, choisi par ses valeurs.
+//  - Les petites fonctions : fossoyeur, bourreau, crieur. Et le guerisseur, qui ne peut pas etre partout.
+// =====================================================================
+
+enum class EQuality : uint8 { Common = 0, Poor = 1, Good = 2, Excellent = 3, Count };   // SAUVEGARDE. Common = 0 : une vieille sauvegarde n'a que de l'ordinaire
+
+struct FQualityDef { int32 LifePerMille = 1000; int32 PricePerMille = 1000; int32 ToolBonus = 0; };
+
+// Les sommes sont en deniers de reference : une journee de travail en vaut 600 (Economy.TownWagePerDay), avant PriceLevel.
+struct FTradeRules
+{
+	bool bEnabled = true;                // coupe aussi quand FCraftRules l'est
+	// --- Le savoir-faire ---
+	int32 MinutesPerYear = 100000;       // une annee de metier : environ 210 journees pleines
+	int32 GainPerMille = 150, HalfYears = 5;   // vitesse = 1000 + 150 x A / (A + 5)
+	int32 LateStart = 700, LateYearly = 100;   // un adulte qui change : 700, puis +100 par an
+	// --- La qualite ---
+	int32 GoodFrom = 1150, ExcellentFrom = 1235, PoorBelow = 960;
+	int32 Luck = 100, Stuff = 30;
+	FQualityDef Quality[(int32)EQuality::Count] = { { 1000, 1000, 0 }, { 700, 600, -50 }, { 1300, 1400, 30 }, { 1700, 2200, 40 } };
+	// --- Changer de metier ---
+	int32 WeightIncome = 400, WeightPrestige = 150, WeightTaste = 300, WeightBody = 150, MaxCaution = 300;
+	int32 MustBeat = 1300;               // le nouveau doit valoir 1,3 fois l'ancien
+	int32 BadSeasons = 2;
+	int32 PoorPerMouth = 1800;           // perdre de l'argent n'inquiete qu'en dessous de trois journees par bouche
+	int32 OfferPerMille = 60;            // par saison : une place se libere chez quelqu'un qu'il connait, et il y pense
+	int32 InjuredBelow = 700;
+	int32 Samples = 6;
+	int32 LostSkillShare = 8;            // la vitesse perdue, divisee par ceci : c'est le cout du savoir-faire
+	int32 CostPerYearOver20 = 2;
+	int32 FamilyCost = 30;
+	int32 MinAge = 20, MaxAge = 50;
+	// --- L'atelier ---
+	int32 ShopYears = 5, ShopCost = 9000, ShopIdleDays = 365;   // quinze journees pour s'installer, et autant pour la premiere caisse
+	int32 MaxShopsPerJob = 3;
+	// --- L'epargne ---
+	int32 SaveFromPerMouth = 4800;       // par bouche : huit journees, soit de quoi remplacer habits et chaussures. Au-dela, c'est du surplus
+	int32 SpendPerMille = 100;           // un don, une fete : la part du surplus
+	// --- Les petites fonctions et le guerisseur ---
+	int32 OfficePayDays = 5;             // par mois, en journees payees par la halle
+	int32 HealerVisits = 6;
+	int32 HealerCarePerMille = 1500;
+	int32 HealerExposePerMille = 1000;   // il attrape les maladies comme n'importe quel visiteur
+	int32 HealerBirthPerMille = 750;     // il y a un guerisseur valide : la mere risque un quart de moins
+	int32 HealerFee = 200;               // en valeur de reference, par visite. Pauvre : une portion de nourriture
+};
+
+// Le projet d'un foyer. Valeurs SAUVEGARDEES : ajouter avant Count.
+enum class ESaving : uint8 { None = 0, Reserve, Beast, Land, Workshop, Dowry, Gift, School, Feast, Treasure, Count };
+
+// Un foyer et son argent, d'une saison a l'autre. 16 octets, tries par maison.
+struct FSimHousePlan
+{
+	FLocationId Home;
+	int32       Purse = 0;               // la bourse au dernier changement de saison
+	int32       SinceDay = 0;            // le projet date de ce jour
+	ESaving     Saving = ESaving::None;
+	uint8       BadSeasons = 0;          // saisons de suite avec faim, ou avec une bourse en baisse
+	uint8       Reason = 0;              // ESimValue + 1 de la valeur qui a decide ; 0 : la prudence ou un besoin
+	uint8       Pad = 0;
+};
+static_assert(sizeof(FSimHousePlan) == 16, "FSimHousePlan : 16 octets");
+
+// Un atelier ouvert chez soi. 16 octets.
+struct FSimShop
+{
+	FLocationId Place;
+	FNpcId      Owner;                   // invalide : ferme, le lieu attend un repreneur
+	int32       SinceDay = 0;
+	int32       LastGainDay = 0;
+};
+static_assert(sizeof(FSimShop) == 16, "FSimShop : 16 octets");
+
+enum class ETownDuty : uint8 { Gravedigger = 0, Executioner = 1, Crier = 2, HealerDay = 3 };   // HealerDay : les visites d'un guerisseur ce jour-la
+
+struct FSimTownDuty
+{
+	FNpcId  Holder;
+	int32   Day = 0;
+	ETownDuty Kind = ETownDuty::Gravedigger;
+	uint8   Count = 0;
+	uint16  Pad = 0;
+};
+static_assert(sizeof(FSimTownDuty) == 12, "FSimTownDuty : 12 octets");
+
+enum class ETradeCause : uint8 { None = 0, Hardship = 1, Injury = 2, Offer = 3 };
+
+// Un changement de metier, avec ses quatre termes : une histoire a raconter.
+struct FSimTradeChange
+{
+	FNpcId Npc;
+	int32  Day = 0;
+	uint8  From = 0, To = 0;             // indices de World.Jobs
+	ETradeCause Cause = ETradeCause::None;
+	int16  Old = 0, New = 0, Cost = 0;
+	int16  Income = 0, Prestige = 0, Taste = 0, Body = 0, Risk = 0;
+};
+
+struct FTradeStats
+{
+	int32 Changes = 0, ByCause[4] = {}, Thought = 0, ShopsOpened = 0, ShopsClosed = 0, ShopsRefused = 0, HealerVisits = 0, HealerPaid = 0, HealerFed = 0, Gifts = 0, Feasts = 0;
+	int64 AdultDays = 0;
+	int32 Made[(int32)EQuality::Count] = {};
+	int32 Saving[(int32)ESaving::Count] = {};
+	TArray<FSimTradeChange> Log;         // les vingt premiers
+};
+
+VOXELAISIMULATIONMODULE_API bool  TradeOn(const FSimWorld& World);
+
+// ---------- Le savoir-faire ----------
+VOXELAISIMULATIONMODULE_API int32 TradeSpeed(const FTradeRules& Rules, int64 Minutes, bool bLate);
+VOXELAISIMULATIONMODULE_API int32 TradeSpeedOf(const FSimWorld& World, const FNpcRecord& R);           // dans son metier. 1000 si la phase est coupee
+/** Le savoir-faire aux champs : celui du paysan ; 1000 pour les autres. La simulation et la vue du joueur lisent le meme. */
+VOXELAISIMULATIONMODULE_API int32 FieldSkillPerMille(const FSimWorld& World, const FNpcRecord& R);
+VOXELAISIMULATIONMODULE_API int32 TradeYears(const FSimWorld& World, const FNpcRecord& R, FJobId Job);
+VOXELAISIMULATIONMODULE_API void  TradePractice(FSimWorld& World, FNpcRecord& R, int32 Minutes);
+/** Les adultes du depart ont deja exerce : leurs annees viennent de leur age. Une seule fois. */
+VOXELAISIMULATIONMODULE_API void  SeedTrades(FSimWorld& World);
+
+// ---------- La qualite ----------
+VOXELAISIMULATIONMODULE_API EQuality QualityFromNote(const FTradeRules& Rules, int32 Note);
+/** La qualite de cette piece. Toujours Common pour ce qui se vend en vrac. */
+VOXELAISIMULATIONMODULE_API EQuality CraftQuality(FSimWorld& World, const FSimLocation& Shop, const FNpcRecord& Maker, const FSimRecipeDef& Recipe, FGoodIndex Good);
+/** Prix moyen, en pour mille, des Quantity premieres unites de cette marchandise ici : celles que Move prendrait. */
+VOXELAISIMULATIONMODULE_API int32 QualityPricePerMille(const FSimWorld& World, const FSimLocation& Location, FGoodIndex Good, int32 Quantity);
+VOXELAISIMULATIONMODULE_API const TCHAR* QualityName(EQuality Quality);
+
+// ---------- Metier, atelier, epargne ----------
+VOXELAISIMULATIONMODULE_API const FSimShop* FindShopOf(const FSimWorld& World, const FNpcRecord& R);   // le sien, ou celui de sa maison
+VOXELAISIMULATIONMODULE_API const FSimHousePlan* FindHousePlan(const FSimWorld& World, FLocationId Home);
+VOXELAISIMULATIONMODULE_API void  TradeShopGain(FSimWorld& World, FLocationId Shop);
+VOXELAISIMULATIONMODULE_API void  TradeVillageDay(FSimWorld& World, const FSimDate& Date);
+/** Un guerisseur peut-il encore faire une visite aujourd'hui ? Vrai pour les autres. */
+VOXELAISIMULATIONMODULE_API bool  HealerCanVisit(const FSimWorld& World, const FNpcRecord& R);
+VOXELAISIMULATIONMODULE_API bool  IsHealer(const FSimWorld& World, const FNpcRecord& R);
+/** La visite : comptee, et payee par la maison du malade, en argent ou en nourriture. */
+VOXELAISIMULATIONMODULE_API void  NoteHealerVisit(FSimWorld& World, const FNpcRecord& R, FLocationId PatientHome);
+/** Un guerisseur debout dans le village ? */
+VOXELAISIMULATIONMODULE_API bool  HasHealer(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FNpcId DutyHolder(const FSimWorld& World, ETownDuty Kind);
+
+VOXELAISIMULATIONMODULE_API const TCHAR* SavingName(ESaving Saving);
+VOXELAISIMULATIONMODULE_API FString DescribeTrades(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatTradeSheet(const FSimWorld& World, FNpcId Id);
+VOXELAISIMULATIONMODULE_API bool  ValidateTrades(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimHousePlan& P);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimShop& S);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimTownDuty& O);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les tableaux sauvegardés.

```diff
--- avant
+++ apres
@@ -27,4 +27,7 @@
 #include "Sim/SimPlayerCrime.h"
 #include "Sim/SimCrimeBook.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimAnimals.h"
+#include "Sim/SimTrade.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -73,4 +76,7 @@
 	FOutlawRules       Outlaw;
 	FPlayerRules       Players;
+	FCraftRules        Craft;
+	FAnimalRules       Beasts;
+	FTradeRules        Trade;
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
@@ -144,4 +150,7 @@
 	FOutlawRules         Outlaw;
 	FPlayerRules         Players;
+	FCraftRules          Craft;
+	FAnimalRules         Beasts;
+	FTradeRules          Trade;
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
@@ -228,4 +237,14 @@
 	TArray<FSimPlayerLaw>        PlayerLaw;         // phase 9C : joueurs sommes, au cachot ou hors-la-loi
 	TArray<FSimPlayerGood>       PlayerGoods;       // phase 9C : ce que les joueurs portent
+	TArray<FSimAnimal>           Animals;           // phase 10A : les grosses betes, triees par numero
+	TArray<FSimFlock>            Flocks;            // phase 10A : les petites, par maison et par espece
+	FSimCommons                  Commons;
+	uint32                       NextAnimalId = 0;
+	TArray<FSimHousePlan>        HousePlans;        // phase 10A : la bourse et le projet de chaque foyer, tries par maison
+	TArray<FSimShop>             Shops;             // phase 10A : les ateliers ouverts chez soi
+	TArray<FSimTownDuty>         TownDuties;        // phase 10A : fossoyeur, bourreau, crieur, visites du guerisseur
+	bool                         bTradesSeeded = false;
+	TMap<uint32, int32>          HerdWinterKg;      // DERIVE : ration d'un mois d'hiver, par maison. Recherche seulement
+	TArray<FSimHomeNeeds>        HomeNeeds;         // phase 10A : ce qui s'use et manque, trie par maison
 	int64                        MoneyAway = 0;     // phase 9C : l'argent emporte par ceux qui sont partis
 	FSimCrimeBook                Crimes;            // phase 9 : la verite, fermee (SimCrimeTruth.h)
@@ -292,4 +311,7 @@
 	FJusticeStats                JusticeStats;
 	FOutlawStats                 OutlawStats;
+	FCraftStats                  CraftStats;
+	FAnimalStats                 AnimalStats;
+	FTradeStats                  TradeStats;
 	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
 	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
@@ -324,4 +346,6 @@
 inline bool IsBelievedAlive(const FSimWorld& World, const FNpcRecord& R) { return R.State.bAlive || (World.HiddenDeaths.Num() > 0 && IsDeathHidden(World, R.Identity.Id)); }
 inline bool IsBelievedNpc(const FSimWorld& World, const FNpcRecord& R) { return R.Identity.Kind == ENpcKind::Npc && IsBelievedAlive(World, R); }
+/** Le bloc de la version 17, le dernier du fichier. A part : un essai fabrique de vieilles sauvegardes en le retirant. */
+VOXELAISIMULATIONMODULE_API void SerializeCraftBlock(FArchive& Ar, FSimWorld& World);
 VOXELAISIMULATIONMODULE_API bool    SerializeSimWorld(FArchive& Ar, FSimWorld& World);
 VOXELAISIMULATIONMODULE_API FString FormatChronicle(const FSimWorld& World, int32 MaxLines);
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-nocraft`, et les lignes de bilan de la 10A.

```diff
--- avant
+++ apres
@@ -114,4 +114,5 @@
 	Config.Conflict.bEnabled = !FParse::Param(*Params, TEXT("noconflict"));        // -noconflict : la phase 9A coupee (doit refaire la 8D)
 	Config.Justice.bEnabled = !FParse::Param(*Params, TEXT("nojustice"));          // -nojustice : la phase 9B coupee (doit refaire la 9A)
+	Config.Craft.bEnabled = !FParse::Param(*Params, TEXT("nocraft"));              // -nocraft : la phase 10A coupee (doit refaire la 9)
 	Config.Outlaw.bEnabled = !FParse::Param(*Params, TEXT("nooutlaw"));            // -nooutlaw : la phase 9C coupee (doit refaire la 9B)
 	Config.Talk.bAffairs = !FParse::Param(*Params, TEXT("noaffair"));
@@ -246,4 +247,7 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeJustice(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeOutlaws(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeCraft(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeAnimals(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeTrades(World));
 		UE_LOG(LogSimBench, Display, TEXT("Verdicts : %lld justes, %lld innocents condamnes ; tavernes %lld, morts de plaies nommees %lld"), (long long)World.PlotStats.RightVerdicts, (long long)World.PlotStats.WrongVerdicts, (long long)World.PlotStats.Tavern, (long long)World.PlotStats.WoundDeaths);
 		if (Config.Talk.bRecordTalks) { UE_LOG(LogSimBench, Display, TEXT("%s"), *ListRumours(World, 30)); }
```
