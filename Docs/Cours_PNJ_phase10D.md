# Cours — phase 10D : les villes voisines, les voyages, les aventuriers

## 1. Le modèle mental, avec un exemple suivi

Un marchand, du départ au retour.

1. **Il écoute à l'auberge.** On y parle d'une ville et de trois biens. Le prix entendu est faux de 20 % au plus, et il n'y croit qu'à moitié.
2. **Il compte.** Ce que j'en tirerais, moins ce que cela me coûte ici, moins la nourriture des bêtes, le péage et la peur des bandits.
3. **Il part s'il y gagne** une journée de travail au moins. Il met la moitié de sa bourse dans la charrette. Il achète aux voisins, du moins cher au plus cher.
4. **La route prend le temps qu'elle prend** : 28 km par jour, de 6 h à 18 h, moins sous la pluie.
5. **À la ville**, il paie le péage, vend, nourrit ses bêtes, et regarde les vrais prix.
6. **Il rapporte** ce qui manque au village, jamais plus que deux mois de besoin.

> Jour 365000 : 262499 arrive à la ville 1004 après 15 km et vend 33 Pot pour 4290 deniers. Il en repart avec 800 Avoine, payés 24000 deniers.

## 2. Une position qui n'est écrite nulle part

Où est la charrette à 9 h 12 ? Deux façons de le savoir.

- **La ranger** : 60 fois par seconde, pour chaque charrette, et l'envoyer à chaque joueur.
- **La calculer** : on connaît le départ, l'arrivée et la route.

```cpp
int32 JourneyMeters(Rules, Depart, Arrive, RoadM, Now);
```

Le serveur et les joueurs font le même calcul, donc trouvent le même endroit, **sans rien s'envoyer**. Après un chargement, rien à retrouver non plus. Deux nombres remplacent des milliers de messages.

Cela marche parce que le trajet est décidé d'avance. S'il devait changer en chemin, il faudrait envoyer le changement.

## 3. Une ville sans habitants

Simuler dix villes coûterait dix villages. Une ville voisine n'est qu'un résumé : une population, une caisse, un stock et un prix par bien. Une fois par jour, elle fabrique, mange et échange avec ses trois voisines.

**Rien n'est magique pour autant.** Ses biens passent par le même registre que ceux du village, et sa caisse compte dans le total de l'argent. Une ville ruinée n'achète plus rien.

Le marchand passe par `ITownMarket`, une **interface** : une liste de questions, sans dire qui répond.

```cpp
virtual int64 AskOf(FGoodIndex Good) const = 0;
virtual int32 SellTo(FSimLocation& Cart, FGoodIndex Good, int32 Quantity) = 0;
```

Aujourd'hui, `FSummaryTownMarket` répond. Le jour où une vraie ville sera simulée, elle répondra à sa place, et le marchand ne verra pas la différence.

## 4. Croire un prix, et l'oublier

`FSimPriceBelief` range ce qu'un marchand croit, et **à quel point il en est sûr**. Un prix vu de ses yeux vaut 1000. Un prix entendu vaut 500. Chaque jour, la certitude perd 10 pour mille.

Le gain espéré est multiplié par cette certitude. Personne n'a écrit « un marchand prudent préfère les villes qu'il connaît » : cela sort du calcul.

Il en retient vingt au plus. À la vingt et unième, la moins sûre s'oublie.

## 5. La bande au bord de la route

Un camp ne voit que la route qui passe à moins de 300 m. Il compte ceux qui passent, et devine le chargement, toujours mal. Trois issues : il laisse passer, on paie un tiers, ou on se bat.

> Jour 365157 : 2621446, avec un chargement de 84360 deniers et 0 compagnon(s), passe près du camp 191 où ils sont 6. Il paie un tiers et passe.

Dans les neuf villages du banc, cela n'est **jamais** arrivé. Le banc disait « camps croisés 0 ». Il fallait savoir si c'était un défaut. La réponse était dans un autre compteur : « 0 banni ». Sans banni, pas de camp. Un essai à part installe un camp au
bord de la route : 389 passages, 50 laissés tranquilles, 291 paient, 48 se battent.

**Un zéro est une question, pas une réponse.**

## 6. Des contrats, pas des héros

Un aventurier n'a ni terre, ni petit enfant, et il a du courage. Il vend une promesse : escorter, porter une lettre, chercher un disparu, chasser une bande.

Une avance le premier jour, le reste quand c'est fait. S'il échoue, le reste n'est jamais payé. Le contrat dit **qui paie** et **quand** : c'est tout ce qu'il faut pour qu'aucun denier ne naisse.

La guilde n'ouvre que si le pays la permet et compte vingt aventuriers. Elle prend un dixième, et aide les blessés et les veuves.

Aucun n'entre dans un donjon. `IAdventureSite` attend les vrais.

## 7. Les erreurs que j'ai faites

- **Un pointeur vers une liste qui grandit.** Une charrette neuve s'ajoute aux lieux. Le tableau peut alors déménager en mémoire, et l'adresse du foyer que je gardais ne vaut plus rien. On relit après l'ajout. C'est l'exercice 3.
- **Des villes nées trop tôt.** Le village commence par mille ans de généalogie. Créées avant, les villes vivaient ces mille ans, et finissaient sans blé. Elles naissent maintenant avec la vie quotidienne.
- **Trop bien approvisionner.** Un marchand rapportait autant de sel que sa charrette en contenait. Il en vendait pour des années, et le potier d'à côté n'avait plus de clients. D'où la limite de deux mois.

## 8. Vérifications

| Question | Réponse |
|---|---|
| Sans villes, rien ne change ? | neuf villages sur neuf identiques à la 10C, vingt ans, 70 colonnes |
| Rien ne se perd ? | biens et argent constants, villes et guilde comprises |
| Les gens voyagent ? | 2 267 à 3 170 voyages par village en vingt ans, tous rentrés |
| Dans le vrai jeu ? | 24 vraies villes, 13 départs en deux mois |
| Soixante ans, vingt villages | population entre 1,36 et 1,73 fois le départ (20 sur 20) ; 0 mort de faim ; blé entre 0,55 et 0,95 fois son prix normal (0,40 à 0,83 en 10C) ; 7 émeutes en tout, soit 0,6 par siècle et par village |
| Coût des parties A à D | +10,8 % par rapport à la phase 9 (30,60 s contre 27,61 s pour 2000 jours, médianes de six paires alternées ; limite pour A à D : +15 %) |

## 9. Choix écartés

- **Envoyer la position des charrettes** : voir le chapitre 2.
- **Un prix unique pour tout le pays** : plus aucune raison de voyager.
- **Contourner un péage** : non fait. La route est toujours la plus courte.

## 10. Pour aller plus loin

- `Docs/PNJ_phase10_journal.md` : les mesures et ce qui manque.
- À chercher : « dead reckoning » (calculer une position au lieu de l'envoyer), « iterator invalidation ».

## 11. Chaque fichier

### `Source/VoxelAIModule/Private/NpcLandSubsystem.cpp` (modifié)

Donne la liste des villes au village, à sa création.

```diff
--- avant
+++ apres
@@ -2,7 +2,10 @@
 #include "VoxelAIModule.h"
 #include "NpcFieldViewActor.h"
+#include "NpcTownRoads.h"
+#include "Components/InstancedStaticMeshComponent.h"   // ChunckManager.h le nomme sans le declarer
 #include "ChunckManager.h"
 #include "Clock/WorldClockSubsystem.h"
 #include "Settlement/FSettlementPlan.h"
+#include "Settlement/SettlementGrowth.h"
 #include "Structs/FTerrainGenerator.h"
 #include "Structs/FTreeScatter.h"
@@ -318,4 +321,5 @@
 
 	const FIntPoint CenterM(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y);
+	Config.TownSeeds = MakeTownSeeds(*Plan, Site->Id, CenterM, VoxCm, FSettlementGrowthParams().PersonsPerHousehold);   // phase 10D : les autres villes et leurs routes
 	const int32 LandRadiusM = Config.LandRules.MaxParcelDistanceM + SimLand::TileMeters;   // un peu plus : le centre des maisons n'est pas celui du site
 	const int32 ReachM = LandRadiusM + SimLand::TileMeters + FMath::Max(Config.LandRules.FarWaterM, Config.LandRules.FloodReachM);
```

### `Source/VoxelAIModule/Private/NpcTownRoads.cpp` (nouveau fichier)

Lit le plan du monde, sans jamais le changer. Les routes tracées par le générateur servent telles quelles.

```diff
--- avant
+++ apres
@@ -0,0 +1,90 @@
+#include "NpcTownRoads.h"
+#include "Settlement/FSettlementPlan.h"
+#include "Settlement/SettlementGrowth.h"
+
+namespace
+{
+	constexpr int32 RoadsStepM = 100;                              // un point tous les cent metres suffit pour suivre une route
+
+	FIntPoint RoadsToMeters(FIntPoint Vox, int32 VoxCm) { return FIntPoint((int32)FMath::FloorToInt64((double)Vox.X * VoxCm / 100.0), (int32)FMath::FloorToInt64((double)Vox.Y * VoxCm / 100.0)); }
+	double RoadsApart(FIntPoint A, FIntPoint B) { const double X = (double)A.X - B.X, Y = (double)A.Y - B.Y; return FMath::Sqrt(X * X + Y * Y); }
+
+	struct FRoadsLink { int32 A = INDEX_NONE, B = INDEX_NONE, Road = INDEX_NONE; double Meters = 0.0; };
+}
+
+TArray<FTownSeed> MakeTownSeeds(const FSettlementPlan& Plan, int32 HomeSiteId, FIntPoint HomeMeters, int32 VoxCm, int32 PersonsPerHousehold, int32 MaxTowns, int32 MaxRoadM)
+{
+	TArray<FTownSeed> Out;
+	TMap<int32, int32> SiteAt;                                     // lecture seulement : jamais parcourue
+	for (int32 i = 0; i < Plan.Sites.Num(); ++i) { SiteAt.Add(Plan.Sites[i].Id, i); }
+	const int32* Home = SiteAt.Find(HomeSiteId);
+	if (!Home || VoxCm <= 0) { return Out; }
+
+	TArray<int32> People;
+	People.SetNumZeroed(Plan.Sites.Num());
+	for (const FBuildingDesc& B : Plan.Buildings) { if (const int32* At = SiteAt.Find(B.SettlementId)) { People[*At] += FSettlementGrowthSim::CapacityOf(B, PersonsPerHousehold); } }
+
+	TArray<FRoadsLink> Links;
+	for (int32 r = 0; r < Plan.Roads.Num(); ++r)
+	{
+		const FRoadPath& Road = Plan.Roads[r];
+		const int32* A = SiteAt.Find(Road.SiteA);
+		const int32* B = SiteAt.Find(Road.SiteB);
+		if (!A || !B || *A == *B || Road.PointsXY.Num() < 2) { continue; }
+		FRoadsLink& L = Links.AddDefaulted_GetRef();
+		L.A = *A;
+		L.B = *B;
+		L.Road = r;
+		for (int32 i = 1; i < Road.PointsXY.Num(); ++i) { L.Meters += RoadsApart(Road.PointsXY[i - 1], Road.PointsXY[i]) * VoxCm / 100.0; }
+	}
+
+	// Le plus court chemin (Dijkstra), depuis le village. A egalite, le premier du plan : toujours le meme resultat.
+	TArray<double> Far;
+	TArray<int32> Via;
+	TArray<bool> bDone;
+	Far.Init(TNumericLimits<double>::Max(), Plan.Sites.Num());
+	Via.Init(INDEX_NONE, Plan.Sites.Num());
+	bDone.Init(false, Plan.Sites.Num());
+	Far[*Home] = 0.0;
+	TArray<int32> Order;
+	while (true)
+	{
+		int32 At = INDEX_NONE;
+		for (int32 i = 0; i < Far.Num(); ++i) { if (!bDone[i] && Far[i] <= MaxRoadM && (At == INDEX_NONE || Far[i] < Far[At])) { At = i; } }
+		if (At == INDEX_NONE) { break; }
+		bDone[At] = true;
+		if (At != *Home && People[At] > 0) { Order.Add(At); }
+		if (Order.Num() >= MaxTowns) { break; }
+		for (int32 l = 0; l < Links.Num(); ++l)
+		{
+			const int32 To = Links[l].A == At ? Links[l].B : Links[l].B == At ? Links[l].A : INDEX_NONE;
+			if (To != INDEX_NONE && Far[At] + Links[l].Meters < Far[To]) { Far[To] = Far[At] + Links[l].Meters; Via[To] = l; }
+		}
+	}
+
+	for (const int32 Town : Order)
+	{
+		TArray<int32> Steps;                                       // de la ville au village, puis on relit a l'envers
+		for (int32 At = Town; At != *Home; At = Links[Via[At]].A == At ? Links[Via[At]].B : Links[Via[At]].A) { Steps.Add(Via[At]); }
+		FTownSeed& T = Out.AddDefaulted_GetRef();
+		T.Id = Plan.Sites[Town].Id + 1;                            // comme le village : 0 veut dire « aucune »
+		T.Meters = RoadsToMeters(Plan.Sites[Town].CenterVox, VoxCm);
+		T.People = People[Town];
+		T.Road.Add(HomeMeters);
+		int32 From = *Home;
+		for (int32 s = Steps.Num() - 1; s >= 0; --s)
+		{
+			const FRoadsLink& L = Links[Steps[s]];
+			const TArray<FIntPoint>& Points = Plan.Roads[L.Road].PointsXY;
+			const bool bForward = L.A == From;
+			for (int32 i = 0; i < Points.Num(); ++i)
+			{
+				const FIntPoint P = RoadsToMeters(Points[bForward ? i : Points.Num() - 1 - i], VoxCm);
+				if (RoadsApart(T.Road.Last(), P) >= RoadsStepM || i + 1 == Points.Num()) { T.Road.Add(P); }
+			}
+			From = bForward ? L.B : L.A;
+		}
+		T.Road.Add(T.Meters);
+	}
+	return Out;
+}
```

### `Source/VoxelAIModule/Private/NpcTownRoads.h` (nouveau fichier)

Les vraies villes du monde et leurs routes, mises à la mesure du village.

```diff
--- avant
+++ apres
@@ -0,0 +1,11 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Sim/SimTown.h"
+
+struct FSettlementPlan;
+
+/** Phase 10D : les autres villes du plan, vues du village simule.
+ *  La route de chacune est le plus court chemin sur les VRAIES routes du generateur, copiee une fois en metres.
+ *  Une ville sans route jusqu'au village (une ile) est laissee de cote. Lit le plan, ne le change jamais. */
+VOXELAIMODULE_API TArray<FTownSeed> MakeTownSeeds(const FSettlementPlan& Plan, int32 HomeSiteId, FIntPoint HomeMeters, int32 VoxCm, int32 PersonsPerHousehold, int32 MaxTowns = 24, int32 MaxRoadM = 150000);
```

### `Source/VoxelAIModule/Private/NpcTradeCommands.cpp` (modifié)

`VoxelAI.Towns` et `VoxelAI.Trips`.

```diff
--- avant
+++ apres
@@ -53,4 +53,23 @@
 	}
 
+	void NpcTradeTowns(const TArray<FString>&, UWorld* World)
+	{
+		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTrade, Display, TEXT("%s"), *DescribeTowns(*V)); });
+	}
+
+	void NpcTradeTrips(const TArray<FString>&, UWorld* World)
+	{
+		NpcTradeRun(World, [](FSimWorld* V)
+		{
+			UE_LOG(LogNpcTrade, Display, TEXT("%s\n%s"), *DescribeJourneys(*V), *DescribeAdventure(*V));
+			for (const FSimJourney& J : V->Journeys)
+			{
+				const FIntPoint P = JourneyPosition(*V, J, V->Now);
+				UE_LOG(LogNpcTrade, Display, TEXT("  %u : ville %d, %s, en (%d ; %d) m, arrive le jour %lld"), J.Npc.Value, J.Town,
+					J.State == EJourneyState::Going ? TEXT("aller") : J.State == EJourneyState::Back ? TEXT("retour") : TEXT("rentre, il vend"), P.X, P.Y, (long long)(J.Arrive / SimTime::Day));
+			}
+		});
+	}
+
 	void NpcTradeJobs(const TArray<FString>&, UWorld* World)
 	{
@@ -68,4 +87,8 @@
 	FAutoConsoleCommandWithWorldAndArgs GNpcShortageCommand(TEXT("VoxelAI.Shortage"), TEXT("Phase 10C : le seigneur, les taxes, la peur de manquer, le pays, l'ecole (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeShortage));
+	FAutoConsoleCommandWithWorldAndArgs GNpcTownsCommand(TEXT("VoxelAI.Towns"), TEXT("Phase 10D : les autres villes, leurs habitants, leur caisse et leurs prix (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeTowns));
+	FAutoConsoleCommandWithWorldAndArgs GNpcTripsCommand(TEXT("VoxelAI.Trips"), TEXT("Phase 10D : les voyages, les aventuriers, et ou chacun se trouve (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeTrips));
 	FAutoConsoleCommandWithWorldAndArgs GNpcJobsCommand(TEXT("VoxelAI.Jobs"), TEXT("Phase 10 : les metiers, les places, l'embauche et les salaires par mois (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeJobs));
```

### `Source/VoxelAIModule/Private/Test/NpcTownRoadsTest.cpp` (nouveau fichier)

Une route va bien du village à la ville, et sa longueur est la bonne.

```diff
--- avant
+++ apres
@@ -0,0 +1,34 @@
+#include "Misc/AutomationTest.h"
+#include "../NpcTownRoads.h"
+#include "Settlement/FSettlementPlan.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcTownRoadsTest, "VoxelSim.Trips.RealRoads", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FNpcTownRoadsTest::RunTest(const FString&)
+{
+	// Quatre sites, voxels de 20 cm. 7 est le village ; 3 en est loin par la route directe, plus pres en passant par 5 ; 9 est une ile.
+	FSettlementPlan Plan;
+	auto Site = [&Plan](int32 Id, FIntPoint At) { FSettlementSite S; S.Id = Id; S.CenterVox = At; Plan.Sites.Add(S); FBuildingDesc B; B.SettlementId = Id; B.Type = EBuildingType::House; B.Floors = 2; Plan.Buildings.Add(B); };
+	Site(3, FIntPoint(100000, 0));
+	Site(5, FIntPoint(50000, 0));
+	Site(7, FIntPoint(0, 0));
+	Site(9, FIntPoint(0, 90000));
+	auto Road = [&Plan](int32 A, int32 B, TArray<FIntPoint> Points) { FRoadPath R; R.SiteA = A; R.SiteB = B; R.PointsXY = MoveTemp(Points); Plan.Roads.Add(R); };
+	Road(7, 3, { FIntPoint(0, 0), FIntPoint(50000, 90000), FIntPoint(100000, 0) });
+	Road(5, 7, { FIntPoint(50000, 0), FIntPoint(25000, 1000), FIntPoint(0, 0) });   // ecrite dans l'autre sens
+	Road(5, 3, { FIntPoint(50000, 0), FIntPoint(100000, 0) });
+
+	const TArray<FTownSeed> Towns = MakeTownSeeds(Plan, 7, FIntPoint(0, 0), 20, 5);
+	if (!TestEqual(TEXT("deux villes ; l'ile n'a pas de route"), Towns.Num(), 2)) { return false; }
+	TestEqual(TEXT("la plus proche d'abord"), Towns[0].Id, 6);
+	TestEqual(TEXT("puis l'autre"), Towns[1].Id, 4);
+	TestEqual(TEXT("ses habitants viennent de ses maisons"), Towns[1].People, 10);
+	TestTrue(TEXT("en metres"), Towns[1].Meters == FIntPoint(20000, 0) && Towns[1].Road.Last() == FIntPoint(20000, 0));
+	TestTrue(TEXT("par la route la plus courte, relue dans le bon sens"), Towns[1].Road.Contains(FIntPoint(5000, 200)) && Towns[1].Road.Contains(FIntPoint(10000, 0)));
+	TestTrue(TEXT("elle part du village"), Towns[1].Road[0] == FIntPoint(0, 0));
+	TestEqual(TEXT("un village inconnu : aucune ville"), MakeTownSeeds(Plan, 99, FIntPoint(0, 0), 20, 5).Num(), 0);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Sim/SimAdventure.cpp` (nouveau fichier)

S'engager, former un groupe, signer un contrat, toucher l'avance puis le reste, renoncer.

```diff
--- avant
+++ apres
@@ -0,0 +1,587 @@
+#include "Sim/SimAdventure.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimCountry.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimHire.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimJourney.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimLand.h"
+#include "Sim/SimMarket.h"
+#include "Sim/SimOutlaw.h"
+#include "Sim/SimPlot.h"
+#include "Sim/SimSocial.h"
+#include "Sim/SimTown.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 10D : les aventuriers. Noms prefixes "Adv".
+namespace
+{
+	constexpr int32 AdvOne = 1000;
+	int32 AdvToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 AdvDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Journey), 500 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	int32 AdvAt(const FSimWorld& World, FNpcId Npc) { return Algo::BinarySearchBy(World.Adventurers, Npc.Value, [](const FSimAdventurer& A) { return A.Npc.Value; }); }
+	const FSimJobDef* AdvJob(const FSimWorld& World) { return World.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.Name == TEXT("Adventurer"); }); }
+	int64 AdvPrice(const FSimWorld& World, int32 Reference) { return FMath::Max<int64>(1, (int64)Reference * World.MarketLevel / AdvOne); }
+
+	bool AdvReady(const FSimWorld& World, FNpcId Npc)
+	{
+		const FNpcRecord* R = World.FindNpc(Npc);
+		return R && IsSimulatedNpc(*R) && !IsTravelling(World, Npc) && !FindHire(World, Npc) && !IsBedridden(World, Npc) && !FindHeld(World, Npc) && !FindOutlaw(World, Npc);
+	}
+
+	// Qui, dans ce groupe, peut y aller maintenant.
+	TArray<FNpcId> AdvReadyOf(const FSimWorld& World, uint32 Group)
+	{
+		TArray<FNpcId> Out;
+		for (const FSimAdventurer& A : World.Adventurers) { if (A.Group == Group && AdvReady(World, A.Npc)) { Out.Add(A.Npc); } }
+		return Out;
+	}
+
+	// Les groupes, le mieux vu d'abord : ce qu'ils ont tenu, moins ce qu'ils ont manque.
+	TArray<uint32> AdvGroups(const FSimWorld& World)
+	{
+		TMap<uint32, int32> Name;
+		TArray<uint32> Out;
+		for (const FSimAdventurer& A : World.Adventurers)
+		{
+			Out.AddUnique(A.Group);
+			Name.FindOrAdd(A.Group) += (int32)A.Kept - 2 * (int32)A.Failed;
+		}
+		Out.Sort([&Name](uint32 A, uint32 B) { const int32 NA = Name[A], NB = Name[B]; return NA != NB ? NA > NB : A < B; });
+		return Out;
+	}
+
+	bool AdvBusy(const FSimWorld& World, uint32 Group) { return World.Contracts.ContainsByPredicate([Group](const FSimContract& C) { return C.Group == Group; }); }
+
+	// De l'argent passe d'une caisse a une bourse. La guilde prend sa part.
+	void AdvPay(FSimWorld& World, FLocationId From, FNpcId To, int64 Deniers)
+	{
+		const FNpcRecord* R = World.FindNpc(To);
+		FSimLocation* A = SimStock::Find(World, From);
+		FSimLocation* B = R ? SimStock::Find(World, R->State.Home) : nullptr;
+		if (!A || !B || A == B) { return; }
+		int64 Sum = FMath::Min(Deniers, FMath::Max<int64>(0, A->Money));
+		if (Sum <= 0) { return; }
+		World.AdventureStats.Paid += Sum;
+		if (!World.Guild.Country.IsNone())
+		{
+			const int64 Share = Sum * World.Adventure.GuildShare / AdvOne;
+			A->Money -= Share;
+			World.Guild.Money += Share;
+			World.AdventureStats.GuildTook += Share;
+			Sum -= Share;
+		}
+		PayMoney(*A, *B, Sum);
+	}
+
+	void AdvNote(FSimWorld& World, uint32 Group, EContract Kind, bool bKept)
+	{
+		(bKept ? World.AdventureStats.Kept : World.AdventureStats.Failed)[(int32)Kind]++;
+		for (FSimAdventurer& A : World.Adventurers)
+		{
+			if (A.Group != Group) { continue; }
+			A.LastDay = AdvToday(World);
+			uint16& Count = bKept ? A.Kept : A.Failed;
+			Count = (uint16)FMath::Min<int32>(MAX_uint16, Count + 1);
+		}
+	}
+
+	FLocationId AdvHomeOf(const FSimWorld& World, FNpcId Npc) { const FNpcRecord* R = World.FindNpc(Npc); return R ? R->State.Home : FLocationId(); }
+
+	void AdvStory(FSimWorld& World, const FString& Text) { if (World.AdventureStats.Story.Len() < 700) { World.AdventureStats.Story += TEXT(" ") + Text; } }
+
+	bool AdvHasSmallChild(const FSimWorld& World, FNpcId Npc)
+	{
+		const TArray<uint32>* Children = World.ChildrenByParent.Find(Npc.Value);
+		if (!Children) { return false; }
+		for (const uint32 C : *Children)
+		{
+			FNpcId Id;
+			Id.Value = C;
+			const FNpcRecord* R = World.FindNpc(Id);
+			if (R && R->State.bAlive && R->GetAgeYears(World.Now) < 16) { return true; }
+		}
+		return false;
+	}
+
+	// Des metiers dont le village n'a qu'un ou deux.
+	bool AdvIsNeeded(const FString& Job)
+	{
+		static const TCHAR* Names[] = { TEXT("Teacher"), TEXT("Healer"), TEXT("Priest"), TEXT("Innkeeper"), TEXT("Guard"), TEXT("Merchant"), TEXT("Miller"), TEXT("Smith") };
+		for (const TCHAR* N : Names) { if (Job == N) { return true; } }
+		return false;
+	}
+
+	// Rien ne le retient : ni charge, ni atelier a lui, ni terre a lui, ni petit enfant.
+	bool AdvMay(const FSimWorld& World, FNpcId Npc)
+	{
+		const FNpcRecord* R = World.FindNpc(Npc);
+		if (!R || !AdvReady(World, Npc) || FindAdventurer(World, Npc)) { return false; }
+		const int32 Age = R->GetAgeYears(World.Now);
+		if (Age < FMath::Max(16, World.Adventure.MinAge) || Age > World.Adventure.MaxAge) { return false; }
+		// Un valet quitte sa place ; un maitre d'atelier, le prevot, ses gens, le seigneur, le maitre d'ecole, non.
+		if (World.Shops.ContainsByPredicate([Npc](const FSimShop& S) { return S.Owner == Npc; })) { return false; }
+		for (int32 o = 1; o < (int32)EOffice::Count; ++o) { if (FindOffice(World, (EOffice)o) == Npc) { return false; } }
+		const FNpcRecord* Lord = World.FindNpc(World.Domain.Head);
+		if (Lord && Lord->State.Home == R->State.Home) { return false; }
+		const int32 At = (int32)R->State.Job.Value - 1;
+		if (World.Jobs.IsValidIndex(At) && AdvIsNeeded(World.Jobs[At].Name)) { return false; }
+		// La terre est au chef du foyer et a son conjoint. Le cadet de la ferme, lui, n'aura rien.
+		const FNpcId Head = HouseholdHead(World, R->State.Home);
+		if (FindParcel(World, R->State.Home) && (Npc == Head || R->State.Spouse == Head)) { return false; }
+		return !AdvHasSmallChild(World, Npc);
+	}
+
+	// Avec qui ? Un groupe ou il reste de la place, et ou personne ne lui deplait.
+	uint32 AdvPickGroup(const FSimWorld& World, FNpcId Npc)
+	{
+		uint32 Best = Npc.Value;                                   // personne : il commence seul
+		int32 Most = 0;
+		for (const uint32 Group : AdvGroups(World))
+		{
+			int32 Count = 0, Sum = 0, Worst = 0;
+			for (const FSimAdventurer& A : World.Adventurers)
+			{
+				if (A.Group != Group || A.Npc == Npc) { continue; }
+				const int32 Like = FMath::Min(GetOpinion(World, Npc, A.Npc, World.Now), GetOpinion(World, A.Npc, Npc, World.Now));
+				++Count;
+				Sum += Like;
+				Worst = FMath::Min(Worst, Like);
+			}
+			if (Count == 0 || Count >= World.Adventure.GroupMax || Worst < -10) { continue; }
+			const int32 Score = 30 + Sum / Count;                  // a plusieurs, on trouve plus d'ouvrage
+			if (Score > Most) { Most = Score; Best = Group; }
+		}
+		return Best;
+	}
+
+	// ---------- Les contrats du village ----------
+	void AdvOfferHunt(FSimWorld& World, uint32 Group)
+	{
+		const TArray<FNpcId> Men = AdvReadyOf(World, Group);
+		const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
+		if (Men.Num() < World.Adventure.HuntGroupMin || !Hall) { return; }
+		for (const FSimLocation& L : World.Locations)
+		{
+			if (L.Kind != ELocationKind::Camp) { continue; }
+			int32 Band = 0, Seen = 0;
+			for (const FSimOutlaw& O : World.Outlaws) { if (O.Camp == L.Id) { ++Band; Seen += O.SeenCount; } }
+			const int64 Prize = AdvPrice(World, World.Adventure.HuntPrize) * Band;
+			if (Band == 0 || Seen == 0 || Band > Men.Num() + 1 || Hall->Money < 4 * Prize) { continue; }   // on ne chasse que ce qu'on a vu, et pas a un contre deux
+			if (World.Contracts.ContainsByPredicate([&L](const FSimContract& C) { return C.Kind == EContract::Hunt && C.Camp == L.Id; })) { continue; }
+			FSimContract C;
+			C.Kind = EContract::Hunt;
+			C.Group = Group;
+			C.Camp = L.Id;
+			C.Price = (int32)Prize;
+			C.Advance = (int32)(Prize * World.Adventure.AdvancePerMille / AdvOne);
+			C.Day = AdvToday(World);
+			C.DueDay = C.Day + 1 + AdvDraw(World, 1, Group, (uint64)C.Day, 5);
+			World.Contracts.Add(C);
+			++World.AdventureStats.Offered[(int32)EContract::Hunt];
+			AdvPay(World, World.Eco.Hall, Men[0], C.Advance);
+			return;
+		}
+	}
+
+	void AdvOfferFind(FSimWorld& World, uint32 Group)
+	{
+		const TArray<FNpcId> Men = AdvReadyOf(World, Group);
+		if (Men.Num() == 0) { return; }
+		for (const FSimHiddenDeath& H : World.HiddenDeaths)       // pour le village : quelqu'un qui n'est pas rentre
+		{
+			const FNpcRecord* Lost = World.FindNpc(H.Npc);
+			if (!Lost || AdvToday(World) - H.Day < 3) { continue; }
+			if (World.Contracts.ContainsByPredicate([&H](const FSimContract& C) { return C.Kind == EContract::Find && C.Target == H.Npc; })) { continue; }
+			const FNpcId Giver = HouseholdHead(World, Lost->State.Home);
+			const FSimLocation* Home = FindLocation(World, Lost->State.Home);
+			const int64 Prize = AdvPrice(World, World.Adventure.FindPrize);
+			if (!Giver.IsValid() || Giver == H.Npc || !Home || Home->Money < 2 * Prize) { continue; }
+			FSimContract C;
+			C.Kind = EContract::Find;
+			C.Group = Group;
+			C.Giver = Giver;
+			C.Target = H.Npc;
+			C.Price = (int32)Prize;
+			C.Advance = (int32)(Prize * World.Adventure.AdvancePerMille / AdvOne);
+			C.Day = AdvToday(World);
+			C.DueDay = C.Day + World.Adventure.FindDays;
+			World.Contracts.Add(C);
+			++World.AdventureStats.Offered[(int32)EContract::Find];
+			AdvPay(World, Home->Id, Men[0], C.Advance);
+			return;
+		}
+	}
+
+	void AdvOfferLetter(FSimWorld& World, uint32 Group)
+	{
+		const TArray<FNpcId> Men = AdvReadyOf(World, Group);
+		if (Men.Num() == 0 || World.Towns.Num() == 0 || !JourneysOn(World)) { return; }
+		const int64 Price = AdvPrice(World, World.Adventure.LetterPrice);
+		FNpcId Giver;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 18 || (int32)(R.Identity.Id.Value % 7) != AdvToday(World) % 7) { continue; }
+			const FSimLocation* Home = FindLocation(World, R.State.Home);
+			if (!Home || Home->Money < 10 * Price || FindAdventurer(World, R.Identity.Id)) { continue; }
+			if (AdvDraw(World, 2, R.Identity.Id.Value, (uint64)AdvToday(World)) < World.Adventure.LettersPerMille) { Giver = R.Identity.Id; break; }
+		}
+		if (!Giver.IsValid()) { return; }
+		const int32 Town = World.Towns[AdvDraw(World, 3, Giver.Value, (uint64)AdvToday(World), World.Towns.Num() - 1)].Id;
+		if (!SendWalker(World, Men[0], Town)) { return; }
+		FSimContract C;
+		C.Kind = EContract::Letter;
+		C.Group = Group;
+		C.Giver = Giver;
+		C.Target = Men[0];
+		C.Price = (int32)Price;
+		C.Advance = (int32)(Price * World.Adventure.AdvancePerMille / AdvOne);
+		C.Day = AdvToday(World);
+		C.DueDay = C.Day + 60;
+		World.Contracts.Add(C);
+		++World.AdventureStats.Offered[(int32)EContract::Letter];
+		AdvPay(World, AdvHomeOf(World, Giver), Men[0], C.Advance);
+	}
+
+	// ---------- Le jour venu. Vrai : le contrat est fini ----------
+	bool AdvHunt(FSimWorld& World, const FSimContract& C)
+	{
+		if (AdvToday(World) < C.DueDay) { return false; }
+		TArray<FNpcId> Prey;
+		for (const FSimOutlaw& O : World.Outlaws) { if (O.Camp == C.Camp) { Prey.Add(O.Npc); } }
+		int32 Caught = 0;
+		for (const FNpcId Man : AdvReadyOf(World, C.Group))
+		{
+			if (Prey.Num() == 0) { break; }
+			const FNpcId Wanted = Prey.Pop();
+			if (!IsAllowedTarget(World, Man, Wanted, EViolenceKind::Imprison)) { continue; }
+			const EFightEnd End = FightNow(World, Man, Wanted, C.Camp, EFightIntent::Arrest, EFightWeapon::Knife, EFightWeapon::Stick, false);
+			const FNpcRecord* R = World.FindNpc(Wanted);
+			if (!R || !IsSimulatedNpc(*R)) { ++Caught; continue; }
+			if (End == EFightEnd::BYielded || End == EFightEnd::BDown) { OutlawCaught(World, Wanted); ++Caught; }
+		}
+		World.AdventureStats.Outlaws += Caught;
+		const int64 Won = FMath::Min<int64>(C.Price, AdvPrice(World, World.Adventure.HuntPrize) * Caught) - C.Advance;
+		const TArray<FNpcId> After = AdvReadyOf(World, C.Group);
+		for (const FNpcId Man : After) { AdvPay(World, World.Eco.Hall, Man, Won / After.Num()); }
+		AdvNote(World, C.Group, EContract::Hunt, Caught > 0);
+		AdvStory(World, FString::Printf(TEXT("Jour %d : le groupe de %u chasse la bande du camp %u pour %d deniers et ramene %d hors-la-loi."), AdvToday(World), C.Group, C.Camp.Value, C.Price, Caught));
+		return true;
+	}
+
+	bool AdvFind(FSimWorld& World, const FSimContract& C)
+	{
+		const TArray<FNpcId> Men = AdvReadyOf(World, C.Group);
+		if (!IsDeathHidden(World, C.Target)) { AdvNote(World, C.Group, EContract::Find, false); return true; }   // un autre l'a trouve
+		if (Men.Num() > 0 && AdvDraw(World, 4, C.Target.Value, (uint64)AdvToday(World)) < World.Adventure.FindPerMille * Men.Num())
+		{
+			const FLocationId Purse = AdvHomeOf(World, C.Giver);
+			if (World.Corpses.ContainsByPredicate([&C](const FSimCorpse& B) { return B.Npc == C.Target; })) { ExecuteCorpseFound(World, Men[0], C.Target); }
+			else { RevealDeath(World, C.Target, Men[0]); }
+			for (const FNpcId Man : Men) { AdvPay(World, Purse, Man, (C.Price - C.Advance) / Men.Num()); }
+			AdvNote(World, C.Group, EContract::Find, true);
+			AdvStory(World, FString::Printf(TEXT("Jour %d : %u demandait des nouvelles de %u ; %u retrouve son corps."), AdvToday(World), C.Giver.Value, C.Target.Value, Men[0].Value));
+			return true;
+		}
+		if (AdvToday(World) < C.DueDay) { return false; }
+		AdvNote(World, C.Group, EContract::Find, false);
+		return true;
+	}
+
+	bool AdvLetter(FSimWorld& World, const FSimContract& C)
+	{
+		const FNpcRecord* R = World.FindNpc(C.Target);
+		const FSimJourney* J = FindJourney(World, C.Target);
+		const bool bLost = !R || !IsSimulatedNpc(*R);
+		if (!bLost && J && J->State != EJourneyState::Selling) { return false; }
+		if (!bLost) { AdvPay(World, AdvHomeOf(World, C.Giver), C.Target, C.Price - C.Advance); }
+		AdvNote(World, C.Group, EContract::Letter, !bLost);
+		return true;
+	}
+
+	void AdvGuild(FSimWorld& World)
+	{
+		FSimGuild& G = World.Guild;
+		if (G.Country.IsNone())
+		{
+			if (!CountryOf(World).bAdventurerGuild || AdventurersInCountry(World) < World.Adventure.GuildFrom) { return; }
+			int32 Best = INDEX_NONE;
+			for (int32 i = 0; i < World.Towns.Num(); ++i) { if (World.Towns[i].Country == World.Country && (Best == INDEX_NONE || World.Towns[i].People > World.Towns[Best].People)) { Best = i; } }
+			if (Best == INDEX_NONE) { return; }                    // pas de grande ville ou poser sa maison
+			G.Country = World.Country;
+			G.Town = World.Towns[Best].Id;
+			G.SinceDay = AdvToday(World);
+			AdvStory(World, FString::Printf(TEXT("Jour %d : %d aventuriers dans le pays ; la guilde ouvre sa maison a la ville %d."), G.SinceDay, AdventurersInCountry(World), G.Town));
+		}
+		// Les blesses : de quoi vivre pendant qu'ils sont couches.
+		for (const FSimAdventurer& A : World.Adventurers)
+		{
+			if (!IsBedridden(World, A.Npc)) { continue; }
+			FSimLocation* Home = SimStock::Find(World, AdvHomeOf(World, A.Npc));
+			const int64 Help = FMath::Min(G.Money, AdvPrice(World, World.Adventure.GuildHelp));
+			if (!Home || Help <= 0 || Home->Money > 2 * Help) { continue; }
+			G.Money -= Help;
+			Home->Money += Help;
+			World.AdventureStats.GuildGave += Help;
+		}
+	}
+}
+
+// =====================================================================
+//  Le devenir
+// =====================================================================
+bool AdventureOn(const FSimWorld& World) { return World.Adventure.bEnabled && TownsOn(World) && LabourerJob(World) != INDEX_NONE; }
+
+const FSimAdventurer* FindAdventurer(const FSimWorld& World, FNpcId Npc)
+{
+	const int32 At = World.Adventurers.Num() > 0 ? AdvAt(World, Npc) : INDEX_NONE;
+	return At != INDEX_NONE ? &World.Adventurers[At] : nullptr;
+}
+
+int32 AdventureScore(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimLocation* Home = FindLocation(World, R.State.Home);
+	int32 Score = 3 * FMath::Clamp(PersonalityAt(World, R, EPersonalityAxis::Courage), -100, 100);
+	Score += !R.State.Spouse.IsValid() ? 100 : 0;                 // celibataire ou veuf
+	Score += Home && Home->Mouths <= 1 ? 100 : 0;                 // et seul chez lui
+	Score += EmotionLevel(World, R, EEmotion::Grief) >= 300 ? 200 : 0;
+	Score += !World.ChildrenByParent.Contains(R.Identity.Id.Value) ? 80 : 0;
+	return Score;
+}
+
+bool BecomeAdventurer(FSimWorld& World, FNpcId Npc)
+{
+	FNpcRecord* R = World.FindNpc(Npc);
+	const FSimJobDef* Job = AdvJob(World);
+	if (!Job || !AdvMay(World, Npc)) { return false; }
+	FSimAdventurer A;
+	A.Npc = Npc;
+	A.Group = AdvPickGroup(World, Npc);
+	A.SinceDay = A.LastDay = AdvToday(World);
+	World.Adventurers.Insert(A, Algo::LowerBoundBy(World.Adventurers, Npc.Value, [](const FSimAdventurer& X) { return X.Npc.Value; }));
+	R->State.Job = Job->Id;
+	++World.AdventureStats.Joined;
+	return true;
+}
+
+int32 AdventurersInCountry(const FSimWorld& World)
+{
+	int64 People = 0;
+	for (const FSimTown& T : World.Towns) { People += T.Country == World.Country ? T.People : 0; }
+	return World.Adventurers.Num() + (int32)(People * World.Adventure.TownPerThousand / AdvOne);
+}
+
+// =====================================================================
+//  L'escorte
+// =====================================================================
+void HireEscort(FSimWorld& World, FSimJourney& J, int32 Days)
+{
+	if (!AdventureOn(World) || World.Adventurers.Num() == 0) { return; }
+	const FSimLocation* Cart = FindLocation(World, J.Cart);
+	if (!Cart) { return; }
+	int64 Worth = Cart->Money;
+	for (const FSimStockLine& L : Cart->Stock) { if (L.GoodIndex.IsValid()) { Worth += (int64)L.Quantity * GoingPrice(World, L.GoodIndex); } }
+	const int64 PerGuard = AdvPrice(World, World.Adventure.EscortPerDay) * Days;
+	const int32 Want = (int32)FMath::Min<int64>(2, Worth * World.Adventure.EscortPerMille / AdvOne / FMath::Max<int64>(1, PerGuard));
+	if (Want <= 0 || Cart->Money < PerGuard * Want / 2) { return; }
+	for (const uint32 Group : AdvGroups(World))
+	{
+		const TArray<FNpcId> Men = AdvReadyOf(World, Group);
+		if (Men.Num() == 0 || Men.Contains(J.Npc) || AdvBusy(World, Group)) { continue; }
+		const int32 Count = FMath::Min(Want, Men.Num());
+		FSimContract C;
+		C.Kind = EContract::Escort;
+		C.Group = Group;
+		C.Giver = C.Target = J.Npc;
+		C.Price = (int32)(PerGuard * Count);
+		C.Advance = (int32)((int64)C.Price * World.Adventure.AdvancePerMille / AdvOne);
+		C.Day = AdvToday(World);
+		C.DueDay = C.Day + Days;
+		World.Contracts.Add(C);
+		++World.AdventureStats.Offered[(int32)EContract::Escort];
+		for (int32 i = 0; i < Count; ++i)
+		{
+			J.Guards[i] = Men[i];
+			AdvPay(World, J.Cart, Men[i], C.Advance / Count);
+		}
+		AdvStory(World, FString::Printf(TEXT("Jour %d : %u engage %d garde(s) du groupe de %u pour %d deniers, dont %d d'avance."), C.Day, J.Npc.Value, Count, Group, C.Price, C.Advance));
+		return;
+	}
+}
+
+void EndEscort(FSimWorld& World, const FSimJourney& J, bool bSafe)
+{
+	const int32 At = World.Contracts.IndexOfByPredicate([&J](const FSimContract& C) { return C.Kind == EContract::Escort && C.Target == J.Npc; });
+	if (At == INDEX_NONE) { return; }
+	const FSimContract C = World.Contracts[At];
+	World.Contracts.RemoveAt(At);
+	if (bSafe)
+	{
+		const int32 Count = FMath::Max(1, (J.Guards[0].IsValid() ? 1 : 0) + (J.Guards[1].IsValid() ? 1 : 0));
+		const int64 Each = (C.Price - C.Advance) / Count;
+		const FLocationId Home = AdvHomeOf(World, J.Npc);
+		for (const FNpcId G : J.Guards)
+		{
+			const FNpcRecord* R = World.FindNpc(G);
+			if (!R || !IsSimulatedNpc(*R)) { continue; }
+			const FSimLocation* Cart = FindLocation(World, J.Cart);
+			const int64 There = FMath::Clamp<int64>((Cart ? Cart->Money : 0) - J.HallMoney, 0, Each);   // jamais avec l'argent du domaine
+			AdvPay(World, J.Cart, G, There);
+			AdvPay(World, Home, G, Each - There);
+		}
+	}
+	AdvNote(World, C.Group, EContract::Escort, bSafe);
+}
+
+// =====================================================================
+//  Chaque nuit
+// =====================================================================
+void AdventureVillageDay(FSimWorld& World)
+{
+	if (!AdventureOn(World)) { return; }
+	const int32 Today = AdvToday(World);
+	const FSimJobDef* Job = AdvJob(World);
+	if (!Job) { return; }
+	// 1) Les morts, les partis, et ceux qui ont pris un autre metier.
+	for (int32 i = World.Adventurers.Num() - 1; i >= 0; --i)
+	{
+		const FSimAdventurer A = World.Adventurers[i];
+		FNpcRecord* R = World.FindNpc(A.Npc);
+		const bool bGone = !R || !IsSimulatedNpc(*R) || FindOutlaw(World, A.Npc);
+		const bool bTired = !bGone && !IsTravelling(World, A.Npc) && (Today - A.LastDay > World.Adventure.IdleDays || R->GetAgeYears(World.Now) > World.Adventure.MaxAge);
+		if (!bGone && !bTired && R->State.Job == Job->Id) { continue; }
+		if (bGone && R && !R->State.bAlive)
+		{
+			++World.AdventureStats.Dead;
+			FSimLocation* Home = SimStock::Find(World, R->State.Home);   // la guilde aide la veuve
+			const int64 Help = FMath::Min(World.Guild.Money, 2 * AdvPrice(World, World.Adventure.GuildHelp));
+			if (Home && Home->Mouths > 0 && Help > 0) { World.Guild.Money -= Help; Home->Money += Help; World.AdventureStats.GuildGave += Help; }
+		}
+		else { ++World.AdventureStats.LeftIt; }
+		if (bTired && R->State.Job == Job->Id) { R->State.Job = World.Jobs[LabourerJob(World)].Id; }
+		World.Adventurers.RemoveAt(i);
+	}
+	// 2) Une fois par mois, l'envie de partir.
+	if (SimCalendar::ToDate(World.Now).DayOfMonth == 1)
+	{
+		TArray<FNpcId> Who;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 18 || AdventureScore(World, R) < World.Adventure.JoinScore) { continue; }
+			if (AdvDraw(World, 5, R.Identity.Id.Value, (uint64)Today) < World.Adventure.JoinPerMille) { Who.Add(R.Identity.Id); }
+		}
+		for (const FNpcId Id : Who) { BecomeAdventurer(World, Id); }
+		// Celui qui est reste seul regarde de nouveau autour de lui.
+		for (int32 i = 0; i < World.Adventurers.Num(); ++i)
+		{
+			const FSimAdventurer A = World.Adventurers[i];
+			const bool bAlone = !World.Adventurers.ContainsByPredicate([&A](const FSimAdventurer& B) { return B.Npc != A.Npc && B.Group == A.Group; });
+			if (bAlone && !AdvBusy(World, A.Group)) { World.Adventurers[i].Group = AdvPickGroup(World, A.Npc); }
+		}
+	}
+	// 3) Les contrats en cours.
+	for (int32 i = 0; i < World.Contracts.Num(); )
+	{
+		const FSimContract C = World.Contracts[i];
+		const bool bNobody = !World.Adventurers.ContainsByPredicate([&C](const FSimAdventurer& A) { return A.Group == C.Group; });
+		bool bDone = bNobody;                                      // plus personne pour le tenir : l'avance est perdue
+		if (bNobody) { ++World.AdventureStats.Failed[(int32)C.Kind]; }
+		else if (C.Kind == EContract::Escort) { if (!FindJourney(World, C.Target)) { AdvNote(World, C.Group, C.Kind, false); bDone = true; } }   // regle par le voyage lui-meme
+		else { bDone = C.Kind == EContract::Hunt ? AdvHunt(World, C) : C.Kind == EContract::Find ? AdvFind(World, C) : AdvLetter(World, C); }
+		if (bDone) { World.Contracts.RemoveAt(i); } else { ++i; }
+	}
+	// 4) Les groupes libres cherchent de l'ouvrage. Un contrat a la fois.
+	for (const uint32 Group : AdvGroups(World))
+	{
+		if (!AdvBusy(World, Group)) { AdvOfferHunt(World, Group); }
+		if (!AdvBusy(World, Group)) { AdvOfferFind(World, Group); }
+		if (!AdvBusy(World, Group)) { AdvOfferLetter(World, Group); }
+	}
+	if (Today % 7 == 0) { AdvGuild(World); }
+}
+
+// =====================================================================
+//  Texte, controle, sauvegarde
+// =====================================================================
+const TCHAR* ContractName(EContract Kind)
+{
+	static const TCHAR* Names[] = { TEXT("escorte"), TEXT("chasse"), TEXT("recherche"), TEXT("lettre") };
+	return (int32)Kind < (int32)EContract::Count ? Names[(int32)Kind] : TEXT("?");
+}
+
+FString DescribeAdventure(const FSimWorld& World)
+{
+	const FAdventureStats& S = World.AdventureStats;
+	FString Text = FString::Printf(TEXT("Aventuriers : %d ici en %d groupe(s), %d dans le pays ; engages %lld, partis %lld, morts %lld ; contrats"),
+		World.Adventurers.Num(), AdvGroups(World).Num(), AdventurersInCountry(World), (long long)S.Joined, (long long)S.LeftIt, (long long)S.Dead);
+	for (int32 k = 0; k < (int32)EContract::Count; ++k)
+	{
+		Text += FString::Printf(TEXT(" %s %lld (tenus %lld, manques %lld)"), ContractName((EContract)k), (long long)S.Offered[k], (long long)S.Kept[k], (long long)S.Failed[k]);
+	}
+	Text += FString::Printf(TEXT(" ; paye %lld deniers, %lld hors-la-loi pris. "), (long long)S.Paid, (long long)S.Outlaws);
+	Text += World.Guild.Country.IsNone() ? FString(TEXT("Pas de guilde.")) : FString::Printf(TEXT("Guilde de %s a la ville %d : caisse %lld, pris %lld, donne %lld."),
+		*World.Guild.Country.ToString(), World.Guild.Town, (long long)World.Guild.Money, (long long)S.GuildTook, (long long)S.GuildGave);
+	int32 Free = 0, Tempted = 0, Best = -1000;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || !AdvMay(World, R.Identity.Id)) { continue; }
+		const int32 Score = AdventureScore(World, R);
+		++Free;
+		Tempted += Score >= World.Adventure.JoinScore ? 1 : 0;
+		Best = FMath::Max(Best, Score);
+	}
+	Text += FString::Printf(TEXT(" Rien ne retient %d personnes ; %d y pensent (il faut %d ; le plus tente : %d)."), Free, Tempted, World.Adventure.JoinScore, Best);
+	return Text + S.Story;
+}
+
+bool ValidateAdventure(const FSimWorld& World, FString& OutError)
+{
+	for (int32 i = 0; i < World.Adventurers.Num(); ++i)
+	{
+		const FNpcRecord* R = World.FindNpc(World.Adventurers[i].Npc);
+		if (i > 0 && World.Adventurers[i - 1].Npc.Value >= World.Adventurers[i].Npc.Value) { OutError = TEXT("Aventuriers : ordre ou doublon"); return false; }
+		if (!R || (R->State.bAlive && R->GetAgeYears(World.Now) < 16)) { OutError = TEXT("Aventuriers : inconnu, ou moins de seize ans"); return false; }
+	}
+	for (const FSimContract& C : World.Contracts) { if (C.Price < C.Advance || C.Advance < 0 || C.Kind >= EContract::Count) { OutError = TEXT("Contrat impossible"); return false; } }
+	if (World.Guild.Money < 0) { OutError = TEXT("La caisse de la guilde est sous zero"); return false; }
+	return true;
+}
+
+void SerializeAdventureBlock(FArchive& Ar, FSimWorld& World)
+{
+	int32 People = World.Adventurers.Num(), Num = World.Contracts.Num(), Allies = World.Guild.Allies.Num();
+	Ar << People << Num << Allies;
+	if (Ar.IsLoading())
+	{
+		if (People < 0 || People > 1000000 || Num < 0 || Num > 100000 || Allies < 0 || Allies > 1000) { Ar.SetError(); return; }
+		World.Adventurers.Reset();
+		World.Adventurers.SetNum(People);
+		World.Contracts.Reset();
+		World.Contracts.SetNum(Num);
+		World.Guild = FSimGuild();
+		World.Guild.Allies.SetNum(Allies);
+	}
+	for (FSimAdventurer& A : World.Adventurers) { Ar << A.Npc << A.Group << A.SinceDay << A.LastDay << A.Kept << A.Failed; }
+	for (FSimContract& C : World.Contracts)
+	{
+		uint8 Kind = (uint8)C.Kind;
+		Ar << Kind << C.Group << C.Giver << C.Target << C.Camp << C.Price << C.Advance << C.Day << C.DueDay;
+		if (Ar.IsLoading()) { C.Kind = (EContract)Kind; }
+	}
+	SimArchive::SerializeName(Ar, World.Guild.Country);
+	Ar << World.Guild.Town << World.Guild.SinceDay << World.Guild.Money;
+	for (FName& N : World.Guild.Allies) { SimArchive::SerializeName(Ar, N); }
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimAnimals.cpp` (modifié)

Les habits, pots et outils peuvent maintenant venir d'une ville : le colporteur ne les crée plus.

```diff
--- avant
+++ apres
@@ -605,5 +605,5 @@
 
 	// Le sel : personne n'en fait au village. PROVISOIRE, voir FAnimalRules::SaltCarried.
-	if (FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall))
+	if (FSimLocation* Hall = JourneysOn(World) ? nullptr : SimStock::Find(World, World.Eco.Hall))   // phase 10D : les marchands l'apportent
 	{
 		SimStock::Produce(World, *Hall, World.Eco.Salt, World.MouthsTotal * World.Beasts.SaltCarried / 100 + 1 - SimStock::Count(*Hall, World.Eco.Salt));
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCrisis.cpp` (modifié)

Une famille ne quitte pas le village tant que l'un des siens est sur la route.

```diff
--- avant
+++ apres
@@ -2,4 +2,5 @@
 #include "Sim/SimWorld.h"
 #include "Sim/SimHealth.h"
+#include "Sim/SimJourney.h"
 #include "Sim/SimCalendar.h"
 #include "Sim/SimCraft.h"
@@ -361,5 +362,5 @@
 		for (const FSimOffice& O : World.Offices) { if (O.Npc == R.Identity.Id) { return false; } }   // le prevot ne deserte pas
 		for (const FSimSentence& S : World.Sentences) { if (S.Npc == R.Identity.Id) { return false; } }
-		if (FindOutlaw(World, R.Identity.Id)) { return false; }
+		if (FindOutlaw(World, R.Identity.Id) || FindJourney(World, R.Identity.Id)) { return false; }   // on attend celui qui est sur la route
 		Who.Add(R.Identity.Id);
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

Voyager est une activité, et la roue des événements appelle les étapes d'un voyage.

```diff
--- avant
+++ apres
@@ -361,4 +361,5 @@
 	const FSimActivityChoice Choice = World.Sentences.Num() > 0 && FindHeld(World, Id) ? HeldActivity(World, *R)   // phase 9B : il ne choisit plus
 		: World.Outlaws.Num() > 0 && FindOutlaw(World, Id) ? OutlawActivity(World, *R)   // phase 9C
+		: World.Journeys.Num() > 0 && IsTravelling(World, Id) ? JourneyActivity(World, *R)   // phase 10D
 		: World.DailyLife.bUseUtility
 		? ChooseActivityByUtility(World, *R, Rng)
@@ -528,4 +529,9 @@
 		break;
 
+	case ENpcActivity::Travel:
+		JourneyTravelEnd(World, Event.Primary);
+		Detail = 1;
+		break;
+
 	case ENpcActivity::Forage:
 		Detail = OutlawForageEnd(World, Event.Primary);
@@ -711,4 +717,5 @@
 	CoupleOnDailyLifeEnabled(World);                           // phase 8 : les recherches de conjoint avancent
 	HealthOnDailyLifeEnabled(World);                           // phase 8 : la variole a deja circule
+	TownOnDailyLifeEnabled(World);                             // phase 10D : les villes de la region
 	// Ordre du TABLEAU ; un flux par PNJ, derive de son Id : ajouter un PNJ ne change pas les autres.
 	for (int32 i = 0; i < World.Population.Num(); ++i)
@@ -938,4 +945,5 @@
 			if (Good.IsValid()) { Totals[Good.Value] += G.Quantity; }
 		}
+		for (const FSimTown& T : World.Towns) { for (int32 g = 0; g < FMath::Min(NumGoods, T.Stock.Num()); ++g) { Totals[g] += T.Stock[g]; } }   // phase 10D
 		for (int32 g = 0; g < NumGoods; ++g)
 		{
@@ -965,5 +973,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidatePlayers(World, OutError)) { return false; }
+	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidateTowns(World, OutError) || !ValidateJourneys(World, OutError) || !ValidateAdventure(World, OutError) || !ValidatePlayers(World, OutError)) { return false; }
 
 	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp` (modifié)

Ce qu'un marchand rapporte est à vendre dès son retour. Les caisses des villes et de la guilde comptent dans le total de l'argent.

```diff
--- avant
+++ apres
@@ -186,5 +186,5 @@
 int64 TotalMoney(const FSimWorld& World)
 {
-	int64 Total = World.MoneyAway + HoardedMoney(World);       // phase 9C : ceux qui sont partis ont emporte leur part ; 10C : l'argent enterre
+	int64 Total = World.MoneyAway + World.Guild.Money + TownMoney(World) + HoardedMoney(World);       // phase 9C : ceux qui sont partis ont emporte leur part ; 10C : l'argent enterre
 	for (const FNpcRecord& R : World.Population) { Total += R.State.Money; }
 	for (const FSimLocation& L : World.Locations) { Total += L.Money; }
@@ -690,4 +690,11 @@
 		return;
 	}
+	if (L.Kind == ELocationKind::Cart)                          // phase 10D : ce qu'un marchand rapporte. En route, rien
+	{
+		const FSimJourney* J = JourneyOfCart(World, L.Id);
+		if (!J || J->State != EJourneyState::Selling) { return; }
+		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g) { Offer(FGoodIndex::Make(g), SimStock::Count(L, FGoodIndex::Make(g))); }
+		return;
+	}
 	const bool bHall = L.Id == World.Eco.Hall;
 	const FSimJobCatalogDef* Job = bHall ? nullptr : EcoShopJob(World, L);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

L'ordre de la nuit : villes, voyages, aventuriers.

```diff
--- avant
+++ apres
@@ -822,4 +822,7 @@
 	CrisisVillageDay(World, Date);                             // phase 10C : la peur, l'impot, l'emeute, les departs
 	MintVillageDay(World, Date);                               // phase 10C : la monnaie, les tresors
+	TownVillageDay(World, Date);                               // phase 10D : les autres villes
+	JourneyVillageDay(World);                                  // phase 10D : qui part, qui rentre
+	AdventureVillageDay(World);                                // apres : les gardes sont rentres avec lui
 	SchoolVillageDay(World, Date);                             // phase 10C : l'ecole
 	OutlawVillageDay(World);                                   // phase 9C : haro, camps
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHealth.cpp` (modifié)

Une épidémie arrive par un voyageur rentré depuis peu. S'il n'y en a pas, elle attend.

```diff
--- avant
+++ apres
@@ -238,4 +238,22 @@
 	}
 
+	// Phase 10D : une maladie tiree attend un voyageur rentre cette semaine ; soixante jours au plus.
+	for (int32 i = World.SickWaits.Num() - 1; i >= 0; --i)
+	{
+		const FSimSickWait W = World.SickWaits[i];
+		const FNpcId By = TravellerBack(World, 7);
+		const bool bGood = World.Health.Diseases.IsValidIndex(W.Disease);
+		const bool bBrings = bGood && By.IsValid() && !IsImmune(World, By, W.Disease) && !FindIllness(World, By);
+		if (!bBrings && bGood && Today - W.Day < World.JourneyRules.SickWaitDays) { continue; }
+		World.SickWaits.RemoveAt(i);
+		if (!bBrings) { ++World.JourneyStats.SickLost; continue; }
+		FSimOutbreak O;
+		O.Disease = W.Disease;
+		O.Day = Today;
+		World.HealthStats.Outbreaks.Add(O);
+		++World.JourneyStats.SickBrought;
+		CatchDisease(World, By, W.Disease);
+	}
+
 	// 2) Un voyageur l'apporte : la meme chance chaque jour de sa saison.
 	for (int32 d = 0; d < World.Health.Diseases.Num() && World.Population.Num() > 0; ++d)
@@ -244,5 +262,14 @@
 		if (D.ArrivalEveryDays <= 0 || (D.bPlague && !World.Health.bPlagueArrives) || !HeaInSeason(D, DayOfYear)) { continue; }
 		const int32 Days = (int32)((int64)D.ArrivalEveryDays * HeaSeasonDays(D) / SimCalendar::DaysPerYear);
-		if (HeaDraw(World, 5, (uint64)d, (uint64)Today, FMath::Max(1, Days) - 1) != 0) { continue; }
+		const bool bDrawn = HeaDraw(World, 5, (uint64)d, (uint64)Today, FMath::Max(1, Days) - 1) == 0;
+		if (bDrawn && JourneysOn(World))                           // phase 10D : la date reste celle du tirage, mais il faut quelqu'un pour l'apporter
+		{
+			FSimSickWait W;
+			W.Disease = d;
+			W.Day = Today;
+			World.SickWaits.Add(W);
+			continue;
+		}
+		if (!bDrawn) { continue; }
 		// Le premier malade : un adulte au hasard, vingt essais au plus.
 		for (int32 Try = 0; Try < 20; ++Try)
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHire.cpp` (modifié)

Celui qui est sur la route ne se loue pas.

```diff
--- avant
+++ apres
@@ -319,7 +319,7 @@
 		if (!Home || Home->Money > Wage * Rules.SeekBelowDays) { continue; }
 		const FSimJobDef* Job = FindJob(World, R.State.Job);
-		if ((Job && Job->bTownPaid) || IsNoble(World, R) || FindHire(World, R.Identity.Id) || FindHeld(World, R.Identity.Id) || FindOutlaw(World, R.Identity.Id) || IsBedridden(World, R.Identity.Id)) { continue; }
+		if ((Job && Job->bTownPaid) || IsNoble(World, R) || FindHire(World, R.Identity.Id) || FindHeld(World, R.Identity.Id) || FindOutlaw(World, R.Identity.Id) || IsTravelling(World, R.Identity.Id) || IsBedridden(World, R.Identity.Id)) { continue; }
 		int64 Otherwise = Wage * Rules.IdlePerMille / HirOne;
-		const bool bCraft = Job && !Job->bWorksLand && !Job->bLabourer;
+		const bool bCraft = Job && !Job->bWorksLand && !Job->bLabourer && !FindAdventurer(World, R.Identity.Id);   // entre deux contrats, un aventurier fait des journees
 		const bool bFree = !R.State.Spouse.IsValid() && !bCraft && (Age <= Rules.ServantMaxAge || !FindParcel(World, R.State.Home));
 		if (Job && !Job->bWorksLand && !Job->bLabourer)
```

### `Source/VoxelAISimulationModule/Private/Sim/SimJourney.cpp` (nouveau fichier)

Écouter, compter, charger, rouler, croiser une bande, vendre, revenir. Aucune position n'est rangée.

```diff
--- avant
+++ apres
@@ -0,0 +1,795 @@
+#include "Sim/SimJourney.h"
+#include "Sim/SimTown.h"
+#include "Sim/SimAdventure.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimMarket.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimOutlaw.h"
+#include "Sim/SimWeather.h"
+#include "Sim/SimDailyLife.h"
+#include "Catalog/SimCatalog.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 10D : les voyages. Noms prefixes "Jny".
+namespace
+{
+	constexpr int32 JnyOne = 1000;
+	int32 JnyToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 JnyDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Journey), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	int32 JnyAt(const FSimWorld& World, FNpcId Npc) { return Algo::BinarySearchBy(World.Journeys, Npc.Value, [](const FSimJourney& J) { return J.Npc.Value; }); }
+	int32 JnyTownAt(const FSimWorld& World, int32 Id) { return World.Towns.IndexOfByPredicate([Id](const FSimTown& T) { return T.Id == Id; }); }
+
+	// Ce que son metier lui permet de porter. 0 : il ne voyage pas.
+	int32 JnyRoomKg(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FSimJobDef* Job = FindJob(World, R.State.Job);
+		if (!Job) { return 0; }
+		return Job->Name == TEXT("Merchant") || Job->Name == TEXT("Carter") ? World.JourneyRules.CartKg : Job->Name == TEXT("Peddler") ? World.JourneyRules.BackpackKg : 0;
+	}
+
+	uint64 JnyKey(const FSimPriceBelief& B) { return ((uint64)B.Holder.Value << 32) | ((uint64)B.Town << 8) | B.Good; }
+
+	int32 JnySure(const FSimWorld& World, const FSimPriceBelief& B)
+	{
+		return (int32)((int64)B.Sure * 4 * FMath::Max(0, JnyOne - World.JourneyRules.SureLossPerDay * (JnyToday(World) - B.Day)) / JnyOne);
+	}
+
+	void JnyBelieve(FSimWorld& World, FNpcId Holder, int32 Town, int32 Good, int64 Price, int32 Sure)
+	{
+		FSimPriceBelief New;
+		New.Holder = Holder;
+		New.Town = (uint16)Town;
+		New.Good = (uint8)Good;
+		New.Price = (int32)FMath::Clamp<int64>(Price, 0, MAX_int32);
+		New.Day = JnyToday(World);
+		New.Sure = (uint8)FMath::Clamp(Sure / 4, 0, 250);
+		const int32 At = Algo::LowerBoundBy(World.PriceBeliefs, JnyKey(New), JnyKey);
+		if (World.PriceBeliefs.IsValidIndex(At) && JnyKey(World.PriceBeliefs[At]) == JnyKey(New))
+		{
+			if (JnySure(World, World.PriceBeliefs[At]) <= Sure) { World.PriceBeliefs[At] = New; }   // sinon, il a vu mieux lui-meme
+			return;
+		}
+		// Vingt au plus : le moins sur s'oublie.
+		int32 Count = 0, Worst = INDEX_NONE;
+		for (int32 i = Algo::LowerBoundBy(World.PriceBeliefs, (uint64)Holder.Value << 32, JnyKey); i < World.PriceBeliefs.Num() && World.PriceBeliefs[i].Holder == Holder; ++i)
+		{
+			++Count;
+			if (Worst == INDEX_NONE || JnySure(World, World.PriceBeliefs[i]) < JnySure(World, World.PriceBeliefs[Worst])) { Worst = i; }
+		}
+		if (Count >= World.JourneyRules.MaxBeliefs)
+		{
+			if (JnySure(World, World.PriceBeliefs[Worst]) > Sure) { return; }
+			World.PriceBeliefs.RemoveAt(Worst);
+		}
+		World.PriceBeliefs.Insert(New, Algo::LowerBoundBy(World.PriceBeliefs, JnyKey(New), JnyKey));
+	}
+
+	// Ce qui se dit d'une ville : les biens dont le prix y differe le plus du notre.
+	TArray<int32> JnyTalkedGoods(FSimWorld& World, int32 TownAt, int32 Most)
+	{
+		FSummaryTownMarket Market(World, TownAt);
+		TArray<TPair<int64, int32>> By;
+		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
+		{
+			const FGoodIndex Good = FGoodIndex::Make(g);
+			const int64 Here = GoingPrice(World, Good), There = Market.BidOf(Good);
+			if (Here <= 0 || There <= 0) { continue; }
+			By.Emplace(-FMath::Max(There * JnyOne / Here, Here * JnyOne / There), g);
+		}
+		By.Sort([](const TPair<int64, int32>& A, const TPair<int64, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
+		TArray<int32> Out;
+		for (int32 i = 0; i < FMath::Min(Most, By.Num()); ++i) { Out.Add(By[i].Value); }
+		return Out;
+	}
+
+	// Peut agrandir World.Locations : l'appelant ne garde aucun pointeur.
+	FLocationId JnyFreeCart(FSimWorld& World, FIntVector At)
+	{
+		for (const FSimLocation& L : World.Locations)
+		{
+			if (L.Kind == ELocationKind::Cart && L.Stock.Num() == 0 && L.Money == 0 && !JourneyOfCart(World, L.Id)) { return L.Id; }
+		}
+		FSimLocation& L = World.Locations.AddDefaulted_GetRef();   // a la fin : l'Id d'un lieu est sa position
+		L.Id.Value = (uint32)World.Locations.Num();
+		L.Kind = ELocationKind::Cart;
+		L.PositionMeters = At;                                     // l'endroit ou elle attend au village. En route : JourneyPosition
+		L.PlaceType = FName(TEXT("Market"));
+		L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(L.PlaceType) : FPlaceTypeIndex();
+		return L.Id;
+	}
+
+	// L'heure d'arrivee : jour apres jour, avec la pluie de chaque jour.
+	FSimTime JnyArrival(const FSimWorld& World, FSimTime Depart, int32 RoadM)
+	{
+		const FJourneyRules& Rules = World.JourneyRules;
+		const int64 Light = (int64)(Rules.ToHour - Rules.FromHour) * 3600;
+		int64 Left = RoadM;
+		for (int64 Day = Depart / SimTime::Day; ; ++Day)
+		{
+			const FSimTime Dawn = Day * SimTime::Day + (int64)Rules.FromHour * 3600;
+			const FSimTime From = FMath::Max<FSimTime>(Depart, Dawn);
+			const int64 Seconds = Dawn + Light - From;
+			if (Seconds <= 0) { continue; }
+			const bool bRain = World.Weather.IsValid() && World.Weather->DayAt(Day).RainMm >= Rules.RainMm;
+			const int64 Pace = FMath::Max<int64>(1000, (int64)Rules.MetersPerDay * (bRain ? Rules.RainPace : JnyOne) / JnyOne);
+			const int64 Can = Pace * Seconds / Light;
+			if (Can >= Left) { return From + FMath::Max<int64>(60, Left * Light / Pace); }
+			Left -= Can;
+		}
+	}
+
+	int32 JnyDays(const FSimWorld& World, int32 RoadM) { return 1 + RoadM / FMath::Max(1, World.JourneyRules.MetersPerDay); }
+
+	// Ou un camp voit passer la route. INDEX_NONE : trop loin.
+	int32 JnyCampMeters(const FSimWorld& World, const FSimTown& T, const FSimLocation& Camp)
+	{
+		const FIntPoint C(Camp.PositionMeters.X, Camp.PositionMeters.Y);
+		const int64 Reach = World.JourneyRules.RoadM;
+		for (int32 M = 0; M <= FMath::Min(T.RoadM, 6000); M += 100)   // les camps sont a moins de deux kilometres du village
+		{
+			const FIntPoint P = PointOnRoad(T.Road, M);
+			const int64 X = P.X - C.X, Y = P.Y - C.Y;
+			if (X * X + Y * Y <= Reach * Reach) { return M; }
+		}
+		return INDEX_NONE;
+	}
+
+	int32 JnyBand(const FSimWorld& World, FLocationId Camp) { int32 N = 0; for (const FSimOutlaw& O : World.Outlaws) { N += O.Camp == Camp ? 1 : 0; } return N; }
+
+	// Le prochain evenement : un camp a passer, ou l'arrivee. Au retour, la route se lit a l'envers.
+	void JnySchedule(FSimWorld& World, FSimJourney& J)
+	{
+		const int32 At = JnyTownAt(World, J.Town);
+		if (At == INDEX_NONE) { return; }
+		const FSimTown& T = World.Towns[At];
+		int32 Next = T.RoadM;
+		for (const FSimLocation& L : World.Locations)
+		{
+			if (L.Kind != ELocationKind::Camp || JnyBand(World, L.Id) == 0) { continue; }
+			const int32 M = JnyCampMeters(World, T, L);
+			if (M == INDEX_NONE) { continue; }
+			const int32 Along = J.State == EJourneyState::Back ? T.RoadM - M : M;
+			if (Along > J.PassedM) { Next = FMath::Min(Next, Along); }
+		}
+		FSimTime When = J.Arrive;
+		if (Next < T.RoadM)                                        // l'heure ou il y sera, a la minute
+		{
+			FSimTime Low = FMath::Max(J.Depart, World.Now), High = J.Arrive;
+			while (High - Low > 60)
+			{
+				const FSimTime Mid = (Low + High) / 2;
+				if (JourneyMeters(World.JourneyRules, J.Depart, J.Arrive, T.RoadM, Mid) >= Next) { High = Mid; } else { Low = Mid; }
+			}
+			When = High;
+		}
+		J.StepSeq = ScheduleEvent(World, FMath::Max(When, World.Now + 60), ESimEventType::TripStep, J.Npc);
+	}
+
+	struct FJnyPlan { int32 Town = INDEX_NONE; FGoodIndex Out, Back; int64 Gain = 0; };
+
+	// Gain cru = vente crue x certitude - achat - transport - peages - risque cru x valeur.
+	FJnyPlan JnyChoose(const FSimWorld& World, const FNpcRecord& R, int64 Stake, int32 RoomKg)
+	{
+		const FJourneyRules& Rules = World.JourneyRules;
+		const int64 DayCost = Rules.FoodKgPerDay * GoingPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]) * RoomKg / FMath::Max(1, Rules.CartKg);
+		const int32 Risk = Rules.RiskPerMille * (150 - FMath::Clamp(PersonalityAt(World, R, EPersonalityAxis::Courage), -100, 100)) / 100;
+		struct FBest { int32 Town = INDEX_NONE; int64 Out = 0, Back = 0; FGoodIndex OutGood, BackGood; };
+		TArray<FBest> Bests;
+		for (int32 i = Algo::LowerBoundBy(World.PriceBeliefs, (uint64)R.Identity.Id.Value << 32, JnyKey); i < World.PriceBeliefs.Num() && World.PriceBeliefs[i].Holder == R.Identity.Id; ++i)
+		{
+			const FSimPriceBelief& B = World.PriceBeliefs[i];
+			const int32 TownAt = JnyTownAt(World, B.Town), Weight = World.Catalog->Goods[B.Good].WeightG;
+			const FGoodIndex Good = FGoodIndex::Make(B.Good);
+			const int64 Here = GoingPrice(World, Good);
+			if (TownAt == INDEX_NONE || Weight <= 0 || Here <= 0 || B.Price <= 0) { continue; }
+			if (Bests.Num() == 0 || Bests.Last().Town != TownAt) { Bests.AddDefaulted_GetRef().Town = TownAt; }
+			FBest& Best = Bests.Last();
+			const int64 Fit = (int64)RoomKg * 1000 / Weight;
+			const int64 OutN = World.Eco.CropOf(Good) != ECrop::None ? Fit : FMath::Min(Fit, Stake / Here);   // le grain : le domaine lui en confie
+			const int64 OutGain = ((int64)B.Price * JnySure(World, B) / JnyOne - Here) * OutN;
+			if (OutGain > Best.Out) { Best.Out = OutGain; Best.OutGood = Good; }
+			const int64 Ask = FMath::Max<int64>(1, (int64)B.Price * (JnyOne + 2 * World.Economy.HallMarginPerMille) / JnyOne);
+			const int64 BackGain = (Here * JnySure(World, B) / JnyOne - Ask) * FMath::Min(Fit, Stake / Ask);
+			if (BackGain > Best.Back) { Best.Back = BackGain; Best.BackGood = Good; }
+		}
+		// Trois destinations au plus : celles dont il a entendu les plus belles choses.
+		Bests.Sort([&World](const FBest& A, const FBest& B)
+		{
+			const int64 GA = A.Out + A.Back, GB = B.Out + B.Back;
+			return GA != GB ? GA > GB : World.Towns[A.Town].Id < World.Towns[B.Town].Id;
+		});
+		FJnyPlan Plan;
+		for (int32 k = 0; k < FMath::Min(Bests.Num(), Rules.Destinations); ++k)
+		{
+			const FSimTown& T = World.Towns[Bests[k].Town];
+			const int64 Toll = Stake * (T.Country != World.Country ? CountryOf(World).Toll : 0) / JnyOne;
+			const int64 Gain = Bests[k].Out + Bests[k].Back - DayCost * 2 * JnyDays(World, T.RoadM) - Toll - Stake * Risk / JnyOne;
+			if (Gain > Plan.Gain) { Plan.Gain = Gain; Plan.Town = Bests[k].Town; Plan.Out = Bests[k].OutGood; Plan.Back = Bests[k].BackGood; }
+		}
+		return Plan;
+	}
+
+	// Il achete aux gens, du moins cher au plus cher, tant que cela vaut le voyage.
+	void JnyLoad(FSimWorld& World, FSimJourney& J, FGoodIndex Good, int64 MaxPrice, int32 RoomKg)
+	{
+		FSimLocation* Cart = SimStock::Find(World, J.Cart);
+		if (!Good.IsValid() || !Cart) { return; }
+		const int32 Weight = FMath::Max(1, World.Catalog->Goods[Good.Value].WeightG);
+		int32 Room = (int32)((int64)RoomKg * 1000 / Weight);
+		TArray<TPair<int32, int32>> From;                          // prix, position
+		for (int32 i = 0; i < World.Sellers.Num(); ++i)
+		{
+			const FSimSellerPrice& P = World.Sellers[i];
+			if (P.Good == Good && P.Offer > 0 && P.Price > 0 && P.Price < MaxPrice && P.Place != J.Cart) { From.Emplace(P.Price, i); }
+		}
+		From.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
+		for (const TPair<int32, int32>& F : From)
+		{
+			FSimSellerPrice& P = World.Sellers[F.Value];
+			FSimLocation* Place = SimStock::Find(World, P.Place);
+			const int32 Wish = (int32)FMath::Min3<int64>(Room, P.Offer, Cart->Money / P.Price);
+			if (!Place || Wish <= 0) { continue; }
+			const int32 Got = SimStock::Move(World, *Place, *Cart, Good, Wish);
+			PayMoney(*Cart, *Place, (int64)Got * P.Price);
+			P.Sold = (uint16)FMath::Min<int32>(MAX_uint16, P.Sold + Got);
+			P.Offer -= Got;
+			Room -= Got;
+			World.JourneyStats.OutKg += (int64)Got * Weight / 1000;
+		}
+		// Le reste de la place : du grain que le domaine a en trop. Il n'avance pas l'argent, il partage la vente.
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		if (World.Eco.CropOf(Good) == ECrop::None || !Hall || Room <= 0) { return; }
+		const int64 Spare = DomainGrainKg(World) - (int64)World.MouthsTotal * World.Economy.FoodGramsPerDay * World.JourneyRules.HallKeepDays / 1000;
+		J.HallKg = Spare > 0 ? SimStock::Move(World, *Hall, *Cart, Good, (int32)FMath::Min<int64>(Room, Spare)) : 0;
+		World.JourneyStats.HallKg += J.HallKg;
+		World.JourneyStats.OutKg += J.HallKg;
+	}
+
+	void JnyEmptyInto(FSimWorld& World, FLocationId From, FLocationId To)
+	{
+		FSimLocation* A = SimStock::Find(World, From);
+		FSimLocation* B = SimStock::Find(World, To);
+		if (!A || !B) { return; }
+		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
+		{
+			const int32 Have = SimStock::Count(*A, FGoodIndex::Make(g));
+			if (Have > 0) { SimStock::Move(World, *A, *B, FGoodIndex::Make(g), Have); }
+		}
+	}
+
+	// Il rend ce qui n'est pas a lui, et rapporte le reste chez lui.
+	void JnySettle(FSimWorld& World, FSimJourney& J)
+	{
+		FSimLocation* Cart = SimStock::Find(World, J.Cart);
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		const FNpcRecord* R = World.FindNpc(J.Npc);
+		FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
+		if (!Cart || Cart->Money <= 0) { return; }
+		if (Hall && J.HallMoney > 0)
+		{
+			const int64 Due = FMath::Min(J.HallMoney, Cart->Money);
+			PayMoney(*Cart, *Hall, Due);
+			World.JourneyStats.HallMoney += Due;
+			J.HallMoney -= Due;
+		}
+		if (FSimLocation* To = Home ? Home : Hall) { PayMoney(*Cart, *To, Cart->Money); }
+	}
+
+	void JnyHome(FSimWorld& World, FNpcId Npc)
+	{
+		const FNpcRecord* R = World.FindNpc(Npc);
+		if (!R || !IsSimulatedNpc(*R) || FindHeld(World, Npc)) { return; }
+		InterruptActivity(World, Npc);
+		FSimActivityChoice C;
+		C.Location = World.FindNpc(Npc)->State.Home;
+		C.DurationMinutes = 60;
+		BeginChosenActivity(World, Npc, C);
+	}
+
+	int64 JnyWorth(const FSimWorld& World, const FSimLocation& Cart)
+	{
+		int64 Worth = Cart.Money;
+		for (const FSimStockLine& L : Cart.Stock) { if (L.GoodIndex.IsValid()) { Worth += (int64)L.Quantity * GoingPrice(World, L.GoodIndex); } }
+		return Worth;
+	}
+
+	// Une bande au bord de la route. Elle regarde combien ils sont, et ce qu'on dit du chargement.
+	void JnyAmbush(FSimWorld& World, FNpcId Npc, FLocationId Camp)
+	{
+		const int32 At = JnyAt(World, Npc);
+		const FNpcRecord* R = World.FindNpc(Npc);
+		if (At == INDEX_NONE || !R || !IsSimulatedNpc(*R)) { return; }
+		const FLocationId CartId = World.Journeys[At].Cart;
+		TArray<FNpcId> Band;
+		for (const FSimOutlaw& O : World.Outlaws) { const FNpcRecord* B = World.FindNpc(O.Npc); if (O.Camp == Camp && B && IsSimulatedNpc(*B)) { Band.Add(O.Npc); } }
+		if (Band.Num() == 0) { return; }
+		FJourneyStats& S = World.JourneyStats;
+		++S.Ambushes;
+		int32 Friends = 1;
+		for (const FNpcId G : World.Journeys[At].Guards) { Friends += G.IsValid() ? 1 : 0; }
+		const int64 Worth = JnyWorth(World, *SimStock::Find(World, CartId));
+		const uint64 When = (uint64)(World.Now / 60);
+		const int32 Heard = JnyDraw(World, 1, Npc.Value, When, 600) + 700;   // ce qu'ils en ont entendu : jamais juste
+		const int32 Dare = 300 + 250 * (Band.Num() - 2 * Friends) + (int32)FMath::Min<int64>(600, Worth * Heard / JnyOne / 100);
+		if (JnyDraw(World, 2, Npc.Value, When) >= Dare) { ++S.LetPass; return; }
+
+		const int32 Courage = FMath::Clamp(PersonalityAt(World, *R, EPersonalityAxis::Courage), -100, 100);
+		const TCHAR* What = TEXT("paie un tiers et passe");
+		if (Friends > 1 || JnyDraw(World, 3, Npc.Value, When) < 200 + 4 * Courage)
+		{
+			++S.Fought;
+			const FNpcId Defender = World.Journeys[At].Guards[0].IsValid() ? World.Journeys[At].Guards[0] : Npc;
+			const EFightEnd End = FightNow(World, Band[0], Defender, FLocationId(), EFightIntent::Rob, EFightWeapon::Knife, EFightWeapon::Stick, Defender == Npc);
+			if (End == EFightEnd::AFled || End == EFightEnd::AYielded || End == EFightEnd::ADown || End == EFightEnd::ADead) { ++S.Escaped; What = TEXT("se bat et passe"); }
+			else
+			{
+				++S.Robbed;
+				What = TEXT("se bat et perd tout");
+				World.Journeys[JnyAt(World, Npc)].bRobbed = 1;
+				FSimLocation* Cart = SimStock::Find(World, CartId);
+				PayMoney(*Cart, *SimStock::Find(World, Camp), FMath::Max<int64>(0, Cart->Money));
+				JnyEmptyInto(World, CartId, Camp);
+			}
+		}
+		else
+		{
+			++S.Paid;
+			FSimLocation* Cart = SimStock::Find(World, CartId);
+			FSimLocation* Den = SimStock::Find(World, Camp);
+			PayMoney(*Cart, *Den, FMath::Max<int64>(0, Cart->Money) / 3);
+			for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
+			{
+				const int32 Part = SimStock::Count(*Cart, FGoodIndex::Make(g)) / 3;
+				if (Part > 0) { SimStock::Move(World, *Cart, *Den, FGoodIndex::Make(g), Part); }
+			}
+		}
+		if (S.RobStory.IsEmpty())
+		{
+			S.RobStory = FString::Printf(TEXT("Jour %d : %u, avec un chargement de %lld deniers et %d compagnon(s), passe pres du camp %u ou ils sont %d. Il %s."),
+				JnyToday(World), Npc.Value, (long long)Worth, Friends - 1, Camp.Value, Band.Num(), What);
+		}
+	}
+
+	void JnyWet(FSimWorld& World, const FSimJourney& J)
+	{
+		if (!World.Weather.IsValid()) { return; }
+		int32 Days = 0;
+		for (int64 D = J.Depart / SimTime::Day; D <= World.Now / SimTime::Day; ++D) { Days += World.Weather->DayAt(D).RainMm >= World.JourneyRules.WetMm ? 1 : 0; }
+		FSimLocation* Cart = SimStock::Find(World, J.Cart);
+		for (int32 c = 1; Days > 0 && Cart && c < (int32)ECrop::Count; ++c)
+		{
+			const int32 Wet = SimStock::Count(*Cart, World.Eco.Crop[c]) * World.JourneyRules.WetPerMille * Days / JnyOne;
+			if (Wet > 0) { World.JourneyStats.WetKg += SimStock::Destroy(World, *Cart, World.Eco.Crop[c], Wet); }
+		}
+	}
+
+	// Le village n'en prendra pas plus que deux mois de besoin.
+	int64 JnyVillageUse(const FSimWorld& World, int32 g) { return FMath::Max<int64>(1, (int64)TownNeedPerThousand(World.Catalog->Goods[g].Id) * World.MouthsTotal / 1000 / 6); }
+
+	void JnyReachTown(FSimWorld& World, FSimJourney& J, int32 TownAt)
+	{
+		FJourneyStats& S = World.JourneyStats;
+		++S.Reached;
+		FSimTown& T = World.Towns[TownAt];
+		JnyWet(World, J);
+		FSimLocation* Cart = SimStock::Find(World, J.Cart);
+		FSummaryTownMarket Market(World, TownAt);
+		if (T.Country != World.Country)                            // le peage : une part de la charge, en argent, s'il en a
+		{
+			int64 Worth = 0;
+			for (const FSimStockLine& L : Cart->Stock) { if (L.GoodIndex.IsValid()) { Worth += L.Quantity * Market.BidOf(L.GoodIndex); } }
+			const TSharedPtr<const FCountryBook> Book = World.Countries.IsValid() ? World.Countries : LoadDefaultCountries();
+			const FCountryDef* Def = Book.IsValid() ? Book->List.FindByPredicate([&T](const FCountryDef& C) { return C.Id == T.Country; }) : nullptr;
+			const int64 Toll = FMath::Clamp<int64>(Worth * (Def ? Def->Toll : 0) / JnyOne, 0, FMath::Max<int64>(0, Cart->Money));
+			Cart->Money -= Toll;
+			T.Money += Toll;
+			S.Tolls += Toll;
+		}
+		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
+		{
+			const FGoodIndex Good = FGoodIndex::Make(g);
+			const int32 Have = SimStock::Count(*Cart, Good);
+			if (Have <= 0) { continue; }
+			const int64 Before = Cart->Money;
+			const int32 Sold = Market.SellTo(*Cart, Good, Have);
+			if (World.Eco.CropOf(Good) != ECrop::None && J.HallKg > 0)
+			{
+				J.HallMoney += (Cart->Money - Before) * FMath::Min(J.HallKg, Have) / Have * World.JourneyRules.HallShare / JnyOne;
+				J.HallKg = 0;
+			}
+			if (S.Story.IsEmpty() && Sold > 0)
+			{
+				S.Story = FString::Printf(TEXT("Jour %d : %u arrive a la ville %d apres %d km et vend %d %s pour %lld deniers."), JnyToday(World), J.Npc.Value, T.Id, T.RoadM / 1000, Sold, *World.Catalog->Goods[g].Id.ToString(), (long long)(Cart->Money - Before));
+			}
+		}
+		// Ce qu'il voit de ses yeux.
+		for (const int32 g : JnyTalkedGoods(World, TownAt, 6)) { JnyBelieve(World, J.Npc, T.Id, g, Market.BidOf(FGoodIndex::Make(g)), JnyOne); }
+		// La nourriture, la sienne et celle des betes, pour l'aller et le retour.
+		const FNpcRecord* R = World.FindNpc(J.Npc);
+		const int32 RoomKg = R ? JnyRoomKg(World, *R) : 0;
+		const int64 Food = FMath::Clamp<int64>(Market.AskOf(World.Eco.Crop[(int32)ECrop::Wheat]) * World.JourneyRules.FoodKgPerDay * 2 * JnyDays(World, T.RoadM) * RoomKg / World.JourneyRules.CartKg, 0, FMath::Max<int64>(0, Cart->Money));
+		Cart->Money -= Food;
+		T.Money += Food;
+		// Et ce qu'il rapporte : ce qui laisse le plus, aux prix qu'il a maintenant sous les yeux. Jamais avec l'argent du domaine.
+		const int64 Purse = Cart->Money - J.HallMoney;
+		int32 Best = INDEX_NONE;
+		int64 Most = 0, BestN = 0;
+		for (int32 g = 0; Purse > 0 && g < World.Catalog->Goods.Num(); ++g)
+		{
+			const int32 Weight = World.Catalog->Goods[g].WeightG;
+			if (Weight <= 0 || TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
+			const int64 Ask = Market.AskOf(FGoodIndex::Make(g));
+			const int64 N = FMath::Min3<int64>((int64)RoomKg * 1000 / Weight, Purse / Ask, JnyVillageUse(World, g));
+			const int64 Gain = (GoingPrice(World, FGoodIndex::Make(g)) - Ask) * N;
+			if (Gain > Most) { Most = Gain; Best = g; BestN = N; }
+		}
+		if (Best != INDEX_NONE)
+		{
+			const int64 Before = Cart->Money;
+			J.Want = FGoodIndex::Make(Best);
+			const int32 Got = Market.BuyFrom(*Cart, J.Want, (int32)BestN);
+			S.BackKg += (int64)Got * World.Catalog->Goods[Best].WeightG / 1000;
+			if (Got > 0 && S.Story.Len() < 160) { S.Story += FString::Printf(TEXT(" Il en repart avec %d %s, payes %lld deniers."), Got, *World.Catalog->Goods[Best].Id.ToString(), (long long)(Before - Cart->Money)); }
+		}
+		J.State = EJourneyState::Back;
+		J.PassedM = 0;
+		J.Depart = ((World.Now / SimTime::Day) + 1) * SimTime::Day + (int64)World.JourneyRules.FromHour * 3600;   // une nuit a l'auberge
+		J.Arrive = JnyArrival(World, J.Depart, T.RoadM);
+	}
+
+	void JnyReachHome(FSimWorld& World, FSimJourney& J)
+	{
+		++World.JourneyStats.Returned;
+		JnyWet(World, J);
+		const int64 Won = JnyWorth(World, *FindLocation(World, J.Cart)) - J.HallMoney - J.Stake;
+		(Won >= 0 ? World.JourneyStats.Profit : World.JourneyStats.Losses) += FMath::Abs(Won);
+		J.State = EJourneyState::Selling;
+		J.HomeDay = JnyToday(World);
+		J.StepSeq = 0;
+		EndEscort(World, J, !J.bRobbed);                            // les gardes d'abord
+		J.Guards[0] = J.Guards[1] = FNpcId();
+		JnySettle(World, J);
+	}
+}
+
+// =====================================================================
+//  Fonctions pures
+// =====================================================================
+int64 RoadSeconds(const FJourneyRules& Rules, FSimTime From, FSimTime To)
+{
+	const int64 Dawn = (int64)Rules.FromHour * 3600, Light = (int64)(Rules.ToHour - Rules.FromHour) * 3600;
+	auto Upto = [Dawn, Light](FSimTime T) { return (T / SimTime::Day) * Light + FMath::Clamp<int64>(T % SimTime::Day - Dawn, 0, Light); };
+	return FMath::Max<int64>(0, Upto(To) - Upto(From));
+}
+
+int32 JourneyMeters(const FJourneyRules& Rules, FSimTime Depart, FSimTime Arrive, int32 RoadM, FSimTime Now)
+{
+	const int64 All = FMath::Max<int64>(1, RoadSeconds(Rules, Depart, Arrive));
+	return (int32)(RoadM * FMath::Clamp<int64>(RoadSeconds(Rules, Depart, FMath::Max(Depart, Now)), 0, All) / All);
+}
+
+FIntPoint PointOnRoad(TConstArrayView<FIntPoint> Road, int32 Meters)
+{
+	if (Road.Num() == 0) { return FIntPoint::ZeroValue; }
+	double Left = FMath::Max(0, Meters);
+	for (int32 i = 1; i < Road.Num(); ++i)
+	{
+		const double X = (double)Road[i].X - Road[i - 1].X, Y = (double)Road[i].Y - Road[i - 1].Y, Long = FMath::Sqrt(X * X + Y * Y);
+		if (Left <= Long && Long > 0.0) { return Road[i - 1] + FIntPoint((int32)(X * Left / Long), (int32)(Y * Left / Long)); }
+		Left -= Long;
+	}
+	return Road.Last();
+}
+
+// =====================================================================
+//  Lecture
+// =====================================================================
+bool JourneysOn(const FSimWorld& World) { return World.JourneyRules.bEnabled && TownsOn(World); }
+
+const FSimJourney* FindJourney(const FSimWorld& World, FNpcId Npc)
+{
+	const int32 At = World.Journeys.Num() > 0 ? JnyAt(World, Npc) : INDEX_NONE;
+	return At != INDEX_NONE ? &World.Journeys[At] : nullptr;
+}
+
+const FSimJourney* JourneyOfCart(const FSimWorld& World, FLocationId Cart) { return World.Journeys.FindByPredicate([Cart](const FSimJourney& J) { return J.Cart == Cart; }); }
+
+// Le sien, ou celui du marchand qu'il garde.
+static const FSimJourney* JourneyWith(const FSimWorld& World, FNpcId Npc)
+{
+	const FSimJourney* J = FindJourney(World, Npc);
+	if (J && J->State != EJourneyState::Selling) { return J; }
+	return World.Journeys.FindByPredicate([Npc](const FSimJourney& X) { return X.State != EJourneyState::Selling && (X.Guards[0] == Npc || X.Guards[1] == Npc); });
+}
+
+bool IsTravelling(const FSimWorld& World, FNpcId Npc) { return Npc.IsValid() && World.Journeys.Num() > 0 && JourneyWith(World, Npc) != nullptr; }
+
+FIntPoint JourneyPosition(const FSimWorld& World, const FSimJourney& J, FSimTime Now)
+{
+	const int32 At = JnyTownAt(World, J.Town);
+	if (At == INDEX_NONE || J.State == EJourneyState::Selling) { return World.VillageCenterMeters; }
+	const FSimTown& T = World.Towns[At];
+	const int32 M = JourneyMeters(World.JourneyRules, J.Depart, J.Arrive, T.RoadM, Now);
+	return PointOnRoad(T.Road, J.State == EJourneyState::Back ? T.RoadM - M : M);
+}
+
+FSimActivityChoice JourneyActivity(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimJourney* J = JourneyWith(World, R.Identity.Id);
+	const int32 Minute = (int32)((World.Now % SimTime::Day) / 60), From = World.JourneyRules.FromHour * 60, To = World.JourneyRules.ToHour * 60;
+	const bool bDay = Minute >= From && Minute < To;
+	FSimActivityChoice C;
+	C.Location = J ? J->Cart : R.State.Home;
+	C.Type = bDay ? ENpcActivity::Travel : ENpcActivity::Sleep;      // le soir : l'auberge, ou le bord de la route
+	C.DurationMinutes = bDay ? To - Minute : (Minute >= To ? 24 * 60 - Minute + From : From - Minute);
+	return C;
+}
+
+void JourneyTravelEnd(FSimWorld& World, FNpcId Npc)
+{
+	FNpcRecord* R = World.FindNpc(Npc);
+	if (!R) { return; }
+	FNpcNeed& Hunger = R->Needs[(int32)ENeed::Hunger];              // il mange ce qu'il a emporte ; c'est paye a la ville
+	Hunger.SetValue(FMath::Min(Hunger.ValueAt(World.Now), 200), World.Now);
+	R->State.HungryDays = R->State.HungryDays > 0 ? R->State.HungryDays - 1 : 0;
+}
+
+FNpcId TravellerBack(const FSimWorld& World, int32 Days)
+{
+	FNpcId Best;
+	int32 Last = JnyToday(World) - Days;
+	for (const FSimJourney& J : World.Journeys)
+	{
+		const FNpcRecord* R = World.FindNpc(J.Npc);
+		if (J.State == EJourneyState::Selling && J.HomeDay > Last && R && IsSimulatedNpc(*R)) { Last = J.HomeDay; Best = J.Npc; }
+	}
+	return Best;
+}
+
+// =====================================================================
+//  Partir, passer, arriver
+// =====================================================================
+bool StartJourney(FSimWorld& World, FNpcId Npc)
+{
+	const FNpcRecord* R = World.FindNpc(Npc);
+	const FSimLocation* Home = R ? FindLocation(World, R->State.Home) : nullptr;
+	const int32 RoomKg = R ? JnyRoomKg(World, *R) : 0;
+	if (!Home || RoomKg <= 0 || !JourneysOn(World) || FindJourney(World, Npc)) { return false; }
+	const FJourneyRules& Rules = World.JourneyRules;
+	const int64 Stake = FMath::Max<int64>(0, Home->Money) * Rules.StakePerMille / JnyOne;
+	const bool bFlood = World.Weather.IsValid() && World.Weather->DayAt(JnyToday(World)).FloodDm >= Rules.FloodDm;
+	const FJnyPlan Plan = JnyChoose(World, *R, Stake, RoomKg);
+	if (bFlood || Plan.Town == INDEX_NONE || Plan.Gain < (int64)Rules.MinGain * World.MarketLevel / JnyOne) { ++World.JourneyStats.Stayed; return false; }
+
+	const FLocationId HomeId = R->State.Home;
+	const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
+	FSimJourney J;
+	J.Npc = Npc;
+	J.Cart = JnyFreeCart(World, Hall ? Hall->PositionMeters : Home->PositionMeters);   // Home et Hall ne valent plus rien ensuite
+	J.Town = World.Towns[Plan.Town].Id;
+	J.Stake = Stake;
+	J.Want = Plan.Back;
+	PayMoney(*SimStock::Find(World, HomeId), *SimStock::Find(World, J.Cart), Stake);
+	int64 MaxPrice = 0;
+	const FSimPriceBelief* Seen = !Plan.Out.IsValid() ? nullptr : World.PriceBeliefs.FindByPredicate([&](const FSimPriceBelief& B) { return B.Holder == Npc && B.Town == J.Town && B.Good == Plan.Out.Value; });
+	if (Seen) { MaxPrice = (int64)Seen->Price * JnySure(World, *Seen) / JnyOne; }
+	JnyLoad(World, J, Plan.Out, MaxPrice, RoomKg);
+	J.Depart = (int64)JnyToday(World) * SimTime::Day + (int64)Rules.FromHour * 3600;
+	if (J.Depart < World.Now) { J.Depart += SimTime::Day; }
+	J.Arrive = JnyArrival(World, J.Depart, World.Towns[Plan.Town].RoadM);
+	HireEscort(World, J, 2 * JnyDays(World, World.Towns[Plan.Town].RoadM));
+	const int32 At = Algo::LowerBoundBy(World.Journeys, Npc.Value, [](const FSimJourney& X) { return X.Npc.Value; });
+	World.Journeys.Insert(J, At);
+	JnySchedule(World, World.Journeys[At]);
+	++World.JourneyStats.Left;
+	return true;
+}
+
+bool SendWalker(FSimWorld& World, FNpcId Npc, int32 Town)
+{
+	const int32 TownAt = JnyTownAt(World, Town);
+	const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
+	if (TownAt == INDEX_NONE || !Hall || !JourneysOn(World) || FindJourney(World, Npc) || IsTravelling(World, Npc)) { return false; }
+	FSimJourney J;
+	J.Npc = Npc;
+	J.Cart = JnyFreeCart(World, Hall->PositionMeters);
+	J.Town = Town;
+	J.Depart = ((int64)JnyToday(World) + (World.Now % SimTime::Day > (int64)World.JourneyRules.FromHour * 3600 ? 1 : 0)) * SimTime::Day + (int64)World.JourneyRules.FromHour * 3600;
+	J.Arrive = JnyArrival(World, J.Depart, World.Towns[TownAt].RoadM);
+	const int32 At = Algo::LowerBoundBy(World.Journeys, Npc.Value, [](const FSimJourney& X) { return X.Npc.Value; });
+	World.Journeys.Insert(J, At);
+	JnySchedule(World, World.Journeys[At]);
+	++World.JourneyStats.Left;
+	return true;
+}
+
+void ExecuteJourneyStep(FSimWorld& World, FNpcId Npc, uint64 Seq)
+{
+	int32 At = JnyAt(World, Npc);
+	if (At == INDEX_NONE || World.Journeys[At].StepSeq != Seq) { return; }
+	const int32 TownAt = JnyTownAt(World, World.Journeys[At].Town);
+	const FNpcRecord* R = World.FindNpc(Npc);
+	if (TownAt == INDEX_NONE || !R || !IsSimulatedNpc(*R)) { World.Journeys[At].StepSeq = 0; return; }   // la nuit rangera
+	const bool bBack = World.Journeys[At].State == EJourneyState::Back;
+	if (World.Now >= World.Journeys[At].Arrive)
+	{
+		if (bBack)
+		{
+			const FNpcId Guards[2] = { World.Journeys[At].Guards[0], World.Journeys[At].Guards[1] };
+			JnyReachHome(World, World.Journeys[At]);
+			JnyHome(World, Npc);
+			for (const FNpcId G : Guards) { if (G.IsValid()) { JnyHome(World, G); } }
+			return;
+		}
+		JnyReachTown(World, World.Journeys[At], TownAt);
+		JnySchedule(World, World.Journeys[At]);
+		return;
+	}
+	const FSimTown& T = World.Towns[TownAt];
+	const int32 M = JourneyMeters(World.JourneyRules, World.Journeys[At].Depart, World.Journeys[At].Arrive, T.RoadM, World.Now);
+	TArray<FLocationId> Camps;
+	for (const FSimLocation& L : World.Locations)
+	{
+		if (L.Kind != ELocationKind::Camp || JnyBand(World, L.Id) == 0) { continue; }
+		const int32 C = JnyCampMeters(World, T, L);
+		const int32 Along = C == INDEX_NONE ? INDEX_NONE : bBack ? T.RoadM - C : C;
+		if (Along != INDEX_NONE && Along > World.Journeys[At].PassedM && Along <= M) { Camps.Add(L.Id); }
+	}
+	World.Journeys[At].PassedM = FMath::Max(World.Journeys[At].PassedM, M);
+	for (const FLocationId C : Camps)
+	{
+		At = JnyAt(World, Npc);
+		if (At != INDEX_NONE && !World.Journeys[At].bRobbed) { JnyAmbush(World, Npc, C); }
+	}
+	At = JnyAt(World, Npc);
+	R = World.FindNpc(Npc);
+	if (At == INDEX_NONE || !R || !IsSimulatedNpc(*R)) { return; }
+	JnySchedule(World, World.Journeys[At]);
+}
+
+// =====================================================================
+//  Chaque nuit
+// =====================================================================
+void JourneyVillageDay(FSimWorld& World)
+{
+	if (!JourneysOn(World)) { return; }
+	const FJourneyRules& Rules = World.JourneyRules;
+	const int32 Today = JnyToday(World);
+	// 1) Ceux qui ne reviendront pas, et ceux qui ont fini de vendre.
+	for (int32 i = World.Journeys.Num() - 1; i >= 0; --i)
+	{
+		FSimJourney& J = World.Journeys[i];
+		const FNpcRecord* R = World.FindNpc(J.Npc);
+		const bool bGone = !R || !IsSimulatedNpc(*R);
+		if (J.State != EJourneyState::Selling)
+		{
+			if (!bGone) { continue; }
+			++World.JourneyStats.Dead;
+			EndEscort(World, J, false);
+		}
+		JnySettle(World, J);
+		const FSimLocation* Cart = FindLocation(World, J.Cart);
+		const int32 Days = Today - J.HomeDay;
+		if (!bGone && (Days < 7 || (Days < Rules.SellDays && Cart && Cart->Stock.Num() > 0))) { continue; }   // les betes se reposent ; il vend
+		JnyEmptyInto(World, J.Cart, World.Eco.Hall);               // un chariot retrouve, ou un invendu : au domaine
+		World.Journeys.RemoveAt(i);
+	}
+	World.PriceBeliefs.RemoveAll([&World](const FSimPriceBelief& B) { const FNpcRecord* R = World.FindNpc(B.Holder); return !R || !IsSimulatedNpc(*R) || JnySure(World, B) <= 0; });
+
+	// 2) Les autres : une fois par semaine, chacun son jour. Il ecoute a l'auberge, il compte, et il part ou il reste.
+	TArray<FNpcId> Who;
+	for (const FNpcRecord& R : World.Population)
+	{
+		const FNpcId Id = R.Identity.Id;
+		if (!IsSimulatedNpc(R) || (int32)(Id.Value % 7) != Today % 7 || JnyRoomKg(World, R) <= 0 || R.GetAgeYears(World.Now) < 18) { continue; }
+		if (FindJourney(World, Id) || FindHeld(World, Id) || FindOutlaw(World, Id) || IsBedridden(World, Id)) { continue; }
+		Who.Add(Id);
+	}
+	for (const FNpcId Id : Who)
+	{
+		const int32 TownAt = JnyDraw(World, 4, Id.Value, (uint64)Today, World.Towns.Num() - 1);
+		const TArray<int32> Talked = JnyTalkedGoods(World, TownAt, 6);
+		FSummaryTownMarket Market(World, TownAt);
+		for (int32 k = 0; k < FMath::Min(3, Talked.Num()); ++k)
+		{
+			const int32 g = Talked[JnyDraw(World, 5 + k, Id.Value, (uint64)Today, Talked.Num() - 1)];
+			const int32 Error = JnyDraw(World, 8 + k, Id.Value, (uint64)Today, 2 * Rules.InnError) - Rules.InnError;
+			JnyBelieve(World, Id, World.Towns[TownAt].Id, g, Market.BidOf(FGoodIndex::Make(g)) * (JnyOne + Error) / JnyOne, Rules.InnSure + 100 * k);
+		}
+		if (StartJourney(World, Id)) { continue; }
+		// Ruine : il n'a plus de quoi charger. Il prend un sac et vend de porte en porte.
+		FNpcRecord* R = World.FindNpc(Id);
+		const FSimJobDef* Job = FindJob(World, R->State.Job);
+		const FSimLocation* Home = FindLocation(World, R->State.Home);
+		if (Job && Job->Name == TEXT("Merchant") && Home && Home->Money * Rules.StakePerMille / JnyOne < (int64)Rules.MinStake * World.MarketLevel / JnyOne)
+		{
+			const FSimJobDef* Pack = World.Jobs.FindByPredicate([](const FSimJobDef& X) { return X.Name == TEXT("Peddler"); });
+			if (Pack) { R->State.Job = Pack->Id; ++World.JourneyStats.Ruined; }
+		}
+	}
+}
+
+// =====================================================================
+//  Texte, controle, sauvegarde
+// =====================================================================
+FString DescribeJourneys(const FSimWorld& World)
+{
+	const FJourneyStats& S = World.JourneyStats;
+	int32 OnRoad = 0;
+	for (const FSimJourney& J : World.Journeys) { OnRoad += J.State != EJourneyState::Selling ? 1 : 0; }
+	FString Text = FString::Printf(TEXT("Voyages : %lld departs (%lld fois reste), %lld arrives, %lld rentres, %d sur la route ; emporte %lld kg dont %lld du domaine (%lld deniers pour lui), rapporte %lld kg ; peages %lld, mouille %lld kg ; gain compte aux prix du village avant la vente %lld, perte %lld"),
+		(long long)S.Left, (long long)S.Stayed, (long long)S.Reached, (long long)S.Returned, OnRoad, (long long)S.OutKg, (long long)S.HallKg, (long long)S.HallMoney, (long long)S.BackKg, (long long)S.Tolls, (long long)S.WetKg, (long long)S.Profit, (long long)S.Losses);
+	Text += FString::Printf(TEXT(" ; camps croises %lld : laisse passer %lld, paye %lld, battu %lld (depouille %lld, echappe %lld) ; morts en route %lld ; ruines %lld ; maladies rapportees %lld, perdues faute de voyageur %lld. %s %s"),
+		(long long)S.Ambushes, (long long)S.LetPass, (long long)S.Paid, (long long)S.Fought, (long long)S.Robbed, (long long)S.Escaped, (long long)S.Dead, (long long)S.Ruined, (long long)S.SickBrought, (long long)S.SickLost, *S.Story, *S.RobStory);
+	return Text;
+}
+
+bool ValidateJourneys(const FSimWorld& World, FString& OutError)
+{
+	for (int32 i = 0; i < World.Journeys.Num(); ++i)
+	{
+		const FSimJourney& J = World.Journeys[i];
+		const FSimLocation* Cart = FindLocation(World, J.Cart);
+		if (i > 0 && World.Journeys[i - 1].Npc.Value >= J.Npc.Value) { OutError = TEXT("Voyages : ordre ou doublon"); return false; }
+		if (!Cart || Cart->Kind != ELocationKind::Cart || Cart->Money < 0) { OutError = FString::Printf(TEXT("Voyage de %u : charrette impossible"), J.Npc.Value); return false; }
+		if (J.State != EJourneyState::Selling && J.Arrive <= J.Depart) { OutError = FString::Printf(TEXT("Voyage de %u : il arrive avant de partir"), J.Npc.Value); return false; }
+	}
+	for (int32 i = 1; i < World.PriceBeliefs.Num(); ++i)
+	{
+		if (JnyKey(World.PriceBeliefs[i - 1]) >= JnyKey(World.PriceBeliefs[i])) { OutError = TEXT("Prix crus : ordre ou doublon"); return false; }
+	}
+	return true;
+}
+
+void SerializeJourneyBlock(FArchive& Ar, FSimWorld& World)
+{
+	auto Good = [&Ar, &World](int32& Index)                        // un bien se sauvegarde par son NOM
+	{
+		FName Name = Ar.IsSaving() && World.Catalog.IsValid() && World.Catalog->Goods.IsValidIndex(Index) ? World.Catalog->Goods[Index].Id : FName();
+		SimArchive::SerializeName(Ar, Name);
+		if (Ar.IsLoading()) { const FGoodIndex G = World.Catalog.IsValid() ? World.Catalog->FindGood(Name) : FGoodIndex(); Index = G.IsValid() ? (int32)G.Value : INDEX_NONE; }
+	};
+	int32 Num = World.Journeys.Num(), Beliefs = World.PriceBeliefs.Num(), Waits = World.SickWaits.Num();
+	Ar << Num << Beliefs << Waits;
+	if (Ar.IsLoading())
+	{
+		if (Num < 0 || Num > 100000 || Beliefs < 0 || Beliefs > 1000000 || Waits < 0 || Waits > 1000) { Ar.SetError(); return; }
+		World.Journeys.Reset();
+		World.Journeys.SetNum(Num);
+		World.PriceBeliefs.Reset();
+		World.PriceBeliefs.SetNum(Beliefs);
+		World.SickWaits.Reset();
+		World.SickWaits.SetNum(Waits);
+	}
+	for (FSimJourney& J : World.Journeys)
+	{
+		uint8 State = (uint8)J.State;
+		int32 Want = J.Want.IsValid() ? (int32)J.Want.Value : INDEX_NONE;
+		Ar << J.Npc << J.Cart << J.Town << J.Depart << J.Arrive << J.StepSeq << J.PassedM << J.HallKg << J.HallMoney << J.Stake << J.Guards[0] << J.Guards[1] << J.HomeDay << State << J.bRobbed;
+		Good(Want);
+		if (Ar.IsLoading()) { J.State = (EJourneyState)FMath::Min<uint8>(State, 2); J.Want = Want != INDEX_NONE ? FGoodIndex::Make(Want) : FGoodIndex(); }
+	}
+	for (FSimPriceBelief& B : World.PriceBeliefs)
+	{
+		int32 G = B.Good;
+		Ar << B.Holder << B.Price << B.Day << B.Town << B.Sure;
+		Good(G);
+		if (Ar.IsLoading()) { B.Good = (uint8)FMath::Max(0, G); if (G == INDEX_NONE) { B.Holder = FNpcId(); } }
+	}
+	for (FSimSickWait& W : World.SickWaits) { Ar << W.Disease << W.Day; }
+	if (Ar.IsLoading())
+	{
+		World.PriceBeliefs.RemoveAll([](const FSimPriceBelief& B) { return !B.Holder.IsValid(); });
+		World.PriceBeliefs.Sort([](const FSimPriceBelief& A, const FSimPriceBelief& B) { return JnyKey(A) < JnyKey(B); });   // le catalogue a pu changer d'ordre
+	}
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMarket.cpp` (modifié)

Un marchand rentré vend sa charrette comme un étal.

```diff
--- avant
+++ apres
@@ -27,4 +27,5 @@
 		if (!L || L->Id == World.Eco.Hall) { return nullptr; }
 		if (L->Kind == ELocationKind::House) { return World.FindNpc(HouseholdHead(World, Place)); }
+		if (L->Kind == ELocationKind::Cart) { const FSimJourney* J = JourneyOfCart(World, Place); return J ? World.FindNpc(J->Npc) : nullptr; }
 		const FSimShop* Shop = World.Shops.FindByPredicate([Place](const FSimShop& S) { return S.Place == Place; });
 		return Shop && Shop->Owner.IsValid() ? World.FindNpc(Shop->Owner) : nullptr;
@@ -762,5 +763,5 @@
 		const FEconomyRules& E = World.Economy;
 		const int64 Normal = FMath::Max<int64>(1, (int64)(E.StartPursePerMouth + E.StartHallPerMouth) * World.MouthsTotal);
-		const int32 Level = (int32)FMath::Clamp<int64>((TotalMoney(World) - World.MoneyAway - HoardedMoney(World)) * MktOne / Normal, Rules.LevelMin, Rules.LevelMax);
+		const int32 Level = (int32)FMath::Clamp<int64>((TotalMoney(World) - World.MoneyAway - TownMoney(World) - HoardedMoney(World)) * MktOne / Normal, Rules.LevelMin, Rules.LevelMax);
 		// Phase 10C : les gens mettent du temps a s'y faire. Une fois l'an, et de peu.
 		if (!LordOn(World) || bFirst) { World.MarketLevel = Level; }
@@ -913,5 +914,5 @@
 
 	// Le colporteur : une fois par mois, l'outil que plus personne ne vend. PROVISOIRE, comme le sel : les marchands de la phase 10D le remplacent.
-	if (SimCalendar::ToDate(World.Now).DayOfMonth == 1)
+	if (!JourneysOn(World) && SimCalendar::ToDate(World.Now).DayOfMonth == 1)
 	{
 		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
@@ -1011,5 +1012,5 @@
 	const int64 Total = TotalMoney(World);
 	FString T = FString::Printf(TEXT("Argent : %lld deniers en tout, dont %lld hors du village. Foyers %lld, ateliers %lld, domaine %lld, autres lieux %lld, sur les gens %lld. Le dixieme le plus riche tient %lld pour mille des bourses.\nLes plus riches :"),
-		(long long)Total, (long long)World.MoneyAway, (long long)Homes, (long long)Shops, (long long)Domain, (long long)Other, (long long)People, (long long)(Top * MktOne / FMath::Max<int64>(1, All)));
+		(long long)Total, (long long)(World.MoneyAway + TownMoney(World)), (long long)Homes, (long long)Shops, (long long)Domain, (long long)Other, (long long)People, (long long)(Top * MktOne / FMath::Max<int64>(1, All)));
 	for (int32 i = 0; i < FMath::Min(5, Purses.Num()); ++i) { T += FString::Printf(TEXT(" maison %u %lld ;"), Purses[i].Value, (long long)Purses[i].Key); }
 	return T;
@@ -1069,5 +1070,5 @@
 		int64 Top = 0;
 		for (int32 i = Purses.Num() - FMath::Max(1, Purses.Num() / 10); i < Purses.Num(); ++i) { Top += Purses[i]; }
-		const int64 Village = FMath::Max<int64>(1, TotalMoney(World) - World.MoneyAway);
+		const int64 Village = FMath::Max<int64>(1, TotalMoney(World) - World.MoneyAway - TownMoney(World));
 		T += FString::Printf(TEXT("\nBourses : la plus pauvre %lld, un quart %lld, mediane %lld, trois quarts %lld, la plus riche %lld (%lld pour mille du village) ; le dixieme le plus riche a %lld pour mille de l'argent des foyers ; domaine %lld pour mille ; %d foyers trop pauvres pour l'habit qui leur manque"),
 			Purses[0], Purses[Purses.Num() / 4], Purses[Purses.Num() / 2], Purses[Purses.Num() * 3 / 4], Purses.Last(), Purses.Last() * 1000 / Village, Top * 1000 / FMath::Max<int64>(1, All), FindLocation(World, World.Eco.Hall)->Money * 1000 / Village, Poor);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimOutlaw.cpp` (modifié)

Un chasseur de primes peut prendre un banni.

```diff
--- avant
+++ apres
@@ -319,4 +319,11 @@
 }
 
+void OutlawCaught(FSimWorld& World, FNpcId Npc)
+{
+	if (OutAt(World, Npc) == INDEX_NONE) { return; }
+	++World.OutlawStats.Caught;
+	OutReturn(World, Npc, true);
+}
+
 void OutlawVillageDay(FSimWorld& World)
 {
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTown.cpp` (nouveau fichier)

Fabriquer, manger, échanger avec les voisines, fixer un prix. Chaque bien passe par le registre du village.

```diff
--- avant
+++ apres
@@ -0,0 +1,389 @@
+#include "Sim/SimTown.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimMarket.h"
+#include "Sim/SimWeather.h"
+#include "Catalog/SimCatalog.h"
+#include "Random/SimSeed.h"
+
+// Phase 10D : les villes resumees. Noms prefixes "Twn".
+namespace
+{
+	constexpr int32 TwnOne = 1000;
+
+	int32 TwnDraw(uint64 Seed, uint64 Use, uint64 A, uint64 B, int32 Max)
+	{
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Seed, (uint64)ESeedDomain::Town), 1000 + Use), A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	int32 TwnDist(FIntPoint A, FIntPoint B)
+	{
+		const double X = (double)A.X - B.X, Y = (double)A.Y - B.Y;
+		return (int32)FMath::Sqrt(X * X + Y * Y);
+	}
+
+	int32 TwnLengthM(TConstArrayView<FIntPoint> Road)
+	{
+		int64 M = 0;
+		for (int32 i = 1; i < Road.Num(); ++i) { M += TwnDist(Road[i - 1], Road[i]); }
+		return (int32)FMath::Min<int64>(M, MAX_int32);
+	}
+
+	bool TwnIsGrain(const FSimWorld& World, int32 g) { return World.Eco.CropOf(FGoodIndex::Make(g)) != ECrop::None; }
+
+	int64 TwnYearNeed(const FSimWorld& World, const FSimTown& T, int32 g) { return (int64)TownNeedPerThousand(World.Catalog->Goods[g].Id) * T.People / 1000; }
+
+	int32 TwnDaysToHarvest(const FTownRules& Rules, int32 DayOfYear)
+	{
+		const int32 Year = SimCalendar::DaysPerYear;
+		return ((Rules.HarvestFirstDay + Rules.HarvestDays / 2 - DayOfYear) % Year + Year) % Year;
+	}
+
+	// Ce qu'une ville tranquille aurait en reserve ce jour-la.
+	int64 TwnNormal(const FSimWorld& World, const FSimTown& T, int32 g, int32 DayOfYear)
+	{
+		const FTownRules& Rules = World.TownRules;
+		const int32 Days = TwnIsGrain(World, g) ? TwnDaysToHarvest(Rules, DayOfYear) + Rules.GrainReserveDays : Rules.ReserveDays;
+		return FMath::Max<int64>(1, TwnYearNeed(World, T, g) * Days / SimCalendar::DaysPerYear);
+	}
+
+	int32 TwnWantedPrice(const FSimWorld& World, const FSimTown& T, int32 g, int32 DayOfYear)
+	{
+		const FTownRules& Rules = World.TownRules;
+		return (int32)FMath::Clamp<int64>(TwnNormal(World, T, g, DayOfYear) * TwnOne / FMath::Max(1, T.Stock[g]), Rules.PriceMin, Rules.PriceMax);
+	}
+
+	// Une petite quantite par jour a partir d'une grande par an : le reste tombe au bon jour, rien ne se perd.
+	int32 TwnShare(int64 PerYear, int64 Day, int32 Days) { const int64 K = Day % Days; return (int32)(PerYear * (K + 1) / Days - PerYear * K / Days); }
+
+	// L'argent d'une ville vaut moins quand elle en a trop.
+	int32 TwnLevel(const FSimWorld& World, const FSimTown& T)
+	{
+		return (int32)FMath::Clamp<int64>(T.Money * TwnOne / FMath::Max<int64>(1, (int64)T.People * World.TownRules.MoneyPerHead), World.TownRules.LevelMin, World.TownRules.LevelMax);
+	}
+
+	int64 TwnPrice(const FSimWorld& World, const FSimTown& T, int32 g)
+	{
+		const int64 Base = World.Eco.BasePrice.IsValidIndex(g) ? World.Eco.BasePrice[g] : 0;
+		return FMath::Max<int64>(1, Base * T.Price[g] / TwnOne * TwnLevel(World, T) / TwnOne);
+	}
+}
+
+bool TownsOn(const FSimWorld& World) { return World.TownRules.bEnabled && MarketOn(World) && LordOn(World) && World.Towns.Num() > 0; }
+
+int32 TownNeedPerThousand(FName Good)
+{
+	struct FNeed { const TCHAR* Good; int32 PerYear; };
+	static const FNeed Needs[] = {
+		{ TEXT("Ble"), 120000 }, { TEXT("Seigle"), 90000 }, { TEXT("Avoine"), 38000 }, { TEXT("Biere"), 60000 }, { TEXT("Fromage"), 10000 }, { TEXT("ViandeSalee"), 10000 }, { TEXT("Sel"), 8000 },
+		{ TEXT("Drap"), 500 }, { TEXT("Vetement"), 330 }, { TEXT("Chaussures"), 500 }, { TEXT("Cuir"), 300 }, { TEXT("Laine"), 1200 }, { TEXT("Pot"), 1000 }, { TEXT("Tonneau"), 50 }, { TEXT("Meuble"), 40 },
+		{ TEXT("Fer"), 1000 }, { TEXT("Charbon"), 30000 }, { TEXT("Faux"), 25 }, { TEXT("Hache"), 25 }, { TEXT("Marteau"), 10 }, { TEXT("Pioche"), 15 }, { TEXT("Pince"), 5 },
+		{ TEXT("Charrue"), 10 }, { TEXT("Charrette"), 5 }, { TEXT("Epee"), 5 }, { TEXT("Armure"), 2 },
+	};
+	static const TMap<FName, int32> ByName = [] { TMap<FName, int32> M; for (const FNeed& N : Needs) { M.Add(FName(N.Good), N.PerYear); } return M; }();
+	const int32* Found = ByName.Find(Good);
+	return Found ? *Found : 0;
+}
+
+// =====================================================================
+//  Au depart, et apres un chargement
+// =====================================================================
+void RebuildTowns(FSimWorld& World)
+{
+	for (int32 a = 0; a < World.Towns.Num(); ++a)
+	{
+		TArray<TPair<int32, int32>> By;
+		for (int32 b = 0; b < World.Towns.Num(); ++b) { if (b != a) { By.Emplace(TwnDist(World.Towns[a].Meters, World.Towns[b].Meters), b); } }
+		By.Sort([](const TPair<int32, int32>& L, const TPair<int32, int32>& R) { return L.Key != R.Key ? L.Key < R.Key : L.Value < R.Value; });
+		World.Towns[a].Near.Reset();
+		for (int32 k = 0; k < FMath::Min(By.Num(), World.TownRules.Neighbours); ++k) { World.Towns[a].Near.Add(By[k].Value); }
+	}
+}
+
+void SeedTowns(FSimWorld& World, TConstArrayView<FTownSeed> Seeds)
+{
+	if (!World.Catalog.IsValid() || World.Towns.Num() > 0) { return; }
+	if (World.Eco.BasePrice.Num() == 0) { RebuildBasePrices(World); }
+	const int32 DayOfYear = SimCalendar::ToDate(World.Now).DayOfYear;
+	const TSharedPtr<const FCountryBook> Book = World.Countries.IsValid() ? World.Countries : LoadDefaultCountries();
+	const int32 NumGoods = World.Catalog->Goods.Num();
+	for (const FTownSeed& S : Seeds)
+	{
+		if (S.People <= 0) { continue; }
+		FSimTown& T = World.Towns.AddDefaulted_GetRef();
+		T.Id = S.Id;
+		T.Meters = S.Meters;
+		T.People = S.People;
+		T.Road = S.Road;
+		if (T.Road.Num() < 2) { T.Road = { World.VillageCenterMeters, S.Meters }; }
+		T.RoadM = FMath::Max(1, TwnLengthM(T.Road));
+		const int32 At = Book.IsValid() && Book->List.Num() > 0 ? CountryOfTown(*Book, World.WorldSeed, S.Meters) : INDEX_NONE;
+		T.Country = Book.IsValid() && Book->List.IsValidIndex(At) ? Book->List[At].Id : World.Country;
+		T.Money = (int64)S.People * World.TownRules.MoneyPerHead;
+		World.InitialMoneyTotal += T.Money;                        // il existait deja ; on ne le comptait pas
+		T.Stock.SetNumZeroed(NumGoods);
+		T.Price.Init(TwnOne, NumGoods);
+		for (int32 g = 0; g < NumGoods; ++g)
+		{
+			if (TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
+			T.Stock[g] = (int32)(TwnNormal(World, T, g, DayOfYear) * (700 + TwnDraw(World.WorldSeed, 1, (uint64)S.Id, (uint64)g, 600)) / TwnOne);
+			T.Price[g] = TwnWantedPrice(World, T, g, DayOfYear);
+			if (FSimGoodLedger* L = SimStock::Ledger(World, FGoodIndex::Make(g))) { L->Initial += T.Stock[g]; }
+		}
+	}
+	RebuildTowns(World);
+}
+
+// =====================================================================
+//  Chaque nuit
+// =====================================================================
+// Des le premier jour ; et une fois encore la nuit, pour une sauvegarde d'avant la phase 10D.
+void TownOnDailyLifeEnabled(FSimWorld& World)
+{
+	if (World.TownRules.bEnabled && MarketOn(World) && LordOn(World) && World.Towns.Num() == 0) { SeedTowns(World, World.TownSeeds); }
+}
+
+void TownVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	TownOnDailyLifeEnabled(World);
+	if (!TownsOn(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_TownVillageDay);
+	const FTownRules& Rules = World.TownRules;
+	const int64 Today = World.Now / SimTime::Day;
+	const int32 Year = SimCalendar::DaysPerYear;
+	const int64 ThisYear = Today / Year;
+	const int32 NumGoods = World.Catalog->Goods.Num();
+
+	// Ceux qui sont partis du village avec leur bourse l'ont posee quelque part : dans la ville la plus proche.
+	if (World.MoneyAway > 0) { World.Towns[TownNearest(World)].Money += World.MoneyAway; World.MoneyAway = 0; }
+
+	const bool bHarvest = Date.DayOfYear >= Rules.HarvestFirstDay && Date.DayOfYear < Rules.HarvestFirstDay + Rules.HarvestDays;
+	const int32 Season = TwnDraw(World.WorldSeed, 2, 0, (uint64)ThisYear, 2 * Rules.YearSpread) - Rules.YearSpread;   // bonne ou mauvaise annee pour toute la region
+	for (FSimTown& T : World.Towns)
+	{
+		for (int32 g = 0; g < NumGoods; ++g)
+		{
+			const int64 Need = TwnYearNeed(World, T, g);
+			if (Need <= 0) { continue; }
+			FSimGoodLedger* L = SimStock::Ledger(World, FGoodIndex::Make(g));
+			if (!L) { continue; }
+			int32 Made = 0;
+			if (TwnIsGrain(World, g))
+			{
+				if (bHarvest)
+				{
+					const int32 Land = TwnOne - Rules.FieldSpread + TwnDraw(World.WorldSeed, 3, (uint64)T.Id, (uint64)g, 2 * Rules.FieldSpread);
+					const int32 Own = TwnDraw(World.WorldSeed, 4, (uint64)T.Id, (uint64)ThisYear, Rules.YearSpread) - Rules.YearSpread / 2;
+					Made = TwnShare(Need * Land / TwnOne * (TwnOne + Season + Own) / TwnOne, Date.DayOfYear - Rules.HarvestFirstDay, Rules.HarvestDays);
+				}
+			}
+			else
+			{
+				// Un artisan fait davantage de ce qui se vend cher : c'est ce qui empeche un stock de partir a l'infini.
+				const int32 Craft = TwnOne - Rules.CraftSpread + TwnDraw(World.WorldSeed, 3, (uint64)T.Id, (uint64)g, 2 * Rules.CraftSpread);
+				Made = TwnShare(Need * Craft / TwnOne * FMath::Clamp(T.Price[g], 500, 1800) / TwnOne, Date.DayOfYear, Year);
+			}
+			// Cher : on s'en passe un peu. Bon marche : on en use davantage.
+			const int32 Wish = TwnShare(Need * FMath::Clamp(TwnOne - (T.Price[g] - TwnOne) / 5, 500, 1100) / TwnOne, Date.DayOfYear, Year);
+			T.Stock[g] += Made;
+			const int32 Used = FMath::Min(Wish, T.Stock[g]);
+			T.Stock[g] -= Used;
+			L->Produced += Made;
+			L->Consumed += Used;
+			World.TownStats.Made += Made;
+			World.TownStats.Used += Used;
+			World.TownStats.HungryDays += TwnIsGrain(World, g) && Used < Wish ? 1 : 0;
+			// Les souris et l'humidite, comme au village.
+			if (Date.DayOfMonth == 1 && TwnIsGrain(World, g))
+			{
+				const int32 Lost = (int32)((int64)T.Stock[g] * World.Economy.GrainLossPerMilleMonth / TwnOne);
+				T.Stock[g] -= Lost;
+				L->Destroyed += Lost;
+			}
+			const int32 Gap = TwnWantedPrice(World, T, g, Date.DayOfYear) - T.Price[g];
+			T.Price[g] = FMath::Clamp(T.Price[g] + (FMath::Abs(Gap) < 10 ? Gap : Gap * Rules.PriceStep / TwnOne), Rules.PriceMin, Rules.PriceMax);
+		}
+	}
+
+	// Entre voisines : de la moins chere a la plus chere, si l'ecart paie la route.
+	const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
+	const int64 WheatPrice = Wheat.IsValid() && World.Eco.BasePrice.IsValidIndex(Wheat.Value) ? World.Eco.BasePrice[Wheat.Value] : 1;
+	for (int32 a = 0; a < World.Towns.Num(); ++a)
+	{
+		for (const int32 b : World.Towns[a].Near)
+		{
+			FSimTown& From = World.Towns[a];
+			FSimTown& To = World.Towns[b];
+			const int32 Km = FMath::Max(1, TwnDist(From.Meters, To.Meters) / 1000);
+			for (int32 g = 0; g < NumGoods; ++g)
+			{
+				if (From.Stock[g] <= 0 || TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
+				const int64 Here = TwnPrice(World, From, g), There = TwnPrice(World, To, g);
+				const int64 Haul = FMath::Max<int64>(1, WheatPrice * Rules.CarryPerMilleKm * Km / TwnOne * FMath::Max(1, World.Catalog->Goods[g].WeightG) / 1000);
+				if (There <= Here + Haul) { continue; }
+				const int64 Pay = (Here + There) / 2;
+				const int64 Most = TwnNormal(World, From, g, Date.DayOfYear) * Rules.FlowPerMille / TwnOne;
+				const int32 Moved = (int32)FMath::Min3<int64>(Most, From.Stock[g], To.Money / 20 / Pay);
+				if (Moved <= 0) { continue; }
+				From.Stock[g] -= Moved;
+				To.Stock[g] += Moved;
+				To.Money -= Moved * Pay;
+				From.Money += Moved * Pay;
+				++World.TownStats.Flows;
+				World.TownStats.FlowMoney += Moved * Pay;
+			}
+		}
+	}
+}
+
+int64 TownMoney(const FSimWorld& World)
+{
+	int64 Total = 0;
+	for (const FSimTown& T : World.Towns) { Total += T.Money; }
+	return Total;
+}
+
+int32 TownNearest(const FSimWorld& World)
+{
+	int32 Best = INDEX_NONE;
+	for (int32 i = 0; i < World.Towns.Num(); ++i) { if (Best == INDEX_NONE || World.Towns[i].RoadM < World.Towns[Best].RoadM) { Best = i; } }
+	return Best;
+}
+
+// =====================================================================
+//  La porte du commerce
+// =====================================================================
+int64 FSummaryTownMarket::AskOf(FGoodIndex Good) const
+{
+	return FMath::Max<int64>(1, TwnPrice(World, World.Towns[Town], Good.Value) * (TwnOne + World.Economy.HallMarginPerMille) / TwnOne);
+}
+
+int64 FSummaryTownMarket::BidOf(FGoodIndex Good) const
+{
+	return TownNeedPerThousand(World.Catalog->Goods[Good.Value].Id) > 0 ? TwnPrice(World, World.Towns[Town], Good.Value) * (TwnOne - World.Economy.HallMarginPerMille) / TwnOne : 0;
+}
+
+int32 FSummaryTownMarket::SellTo(FSimLocation& Cart, FGoodIndex Good, int32 Quantity)
+{
+	const int64 Price = BidOf(Good);
+	if (Price <= 0 || Quantity <= 0) { return 0; }
+	FSimTown& T = World.Towns[Town];
+	const int32 Sold = SimStock::Take(Cart, Good, (int32)FMath::Min<int64>(Quantity, T.Money / Price));
+	T.Stock[Good.Value] += Sold;
+	T.Money -= Sold * Price;
+	Cart.Money += Sold * Price;
+	return Sold;
+}
+
+int32 FSummaryTownMarket::BuyFrom(FSimLocation& Cart, FGoodIndex Good, int32 Quantity)
+{
+	FSimTown& T = World.Towns[Town];
+	const int64 Price = AskOf(Good);
+	const int32 Bought = (int32)FMath::Min3<int64>(Quantity, T.Stock[Good.Value] / 4, FMath::Max<int64>(0, Cart.Money) / Price);   // jamais plus d'un quart : la ville garde de quoi vivre
+	if (Bought <= 0) { return 0; }
+	T.Stock[Good.Value] -= Bought;
+	SimStock::Add(World, Cart, Good, Bought);
+	Cart.Money -= Bought * Price;
+	T.Money += Bought * Price;
+	return Bought;
+}
+
+// =====================================================================
+//  Essais, debug, sauvegarde
+// =====================================================================
+TArray<FTownSeed> MakeTestTowns(uint64 Seed, FIntPoint Center, int32 Count)
+{
+	TArray<FTownSeed> Out;
+	for (int32 i = 0; i < Count; ++i)
+	{
+		FTownSeed S;
+		S.Id = 1000 + i;
+		const double Angle = (i + TwnDraw(Seed, 5, (uint64)i, 0, 1000) / 1000.0) * 2.0 * UE_DOUBLE_PI / Count;
+		const int32 Far = 9000 + TwnDraw(Seed, 5, (uint64)i, 1, 26000);
+		S.Meters = Center + FIntPoint((int32)(FMath::Cos(Angle) * Far), (int32)(FMath::Sin(Angle) * Far));
+		S.People = 1200 + TwnDraw(Seed, 5, (uint64)i, 2, i == 0 ? 14000 : 5000);
+		const FIntPoint Mid = (Center + S.Meters) / 2 + FIntPoint(TwnDraw(Seed, 5, (uint64)i, 3, 3000) - 1500, TwnDraw(Seed, 5, (uint64)i, 4, 3000) - 1500);   // une route n'est jamais droite
+		S.Road = { Center, Mid, S.Meters };
+		Out.Add(MoveTemp(S));
+	}
+	return Out;
+}
+
+FString DescribeTowns(const FSimWorld& World)
+{
+	if (World.Towns.Num() == 0) { return TEXT("Aucune autre ville"); }
+	const FTownStats& S = World.TownStats;
+	FString Text = FString::Printf(TEXT("%d villes : %lld echanges entre elles (%lld deniers), %lld jours sans assez de grain"), World.Towns.Num(), (long long)S.Flows, (long long)S.FlowMoney, (long long)S.HungryDays);
+	const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
+	for (const FSimTown& T : World.Towns)
+	{
+		Text += FString::Printf(TEXT("\n  Ville %d (%s) : %d habitants, a %d km, caisse %lld ; ble a %d pour mille"), T.Id, *T.Country.ToString(), T.People, T.RoadM / 1000, (long long)T.Money, Wheat.IsValid() ? T.Price[Wheat.Value] : 0);
+		int32 Dear = INDEX_NONE, Cheap = INDEX_NONE;
+		for (int32 g = 0; World.Catalog.IsValid() && g < T.Price.Num(); ++g)
+		{
+			if (TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
+			if (Dear == INDEX_NONE || T.Price[g] > T.Price[Dear]) { Dear = g; }
+			if (Cheap == INDEX_NONE || T.Price[g] < T.Price[Cheap]) { Cheap = g; }
+		}
+		if (Dear != INDEX_NONE) { Text += FString::Printf(TEXT(" ; manque de %s (%d), a trop de %s (%d)"), *World.Catalog->Goods[Dear].Id.ToString(), T.Price[Dear], *World.Catalog->Goods[Cheap].Id.ToString(), T.Price[Cheap]); }
+	}
+	return Text;
+}
+
+bool ValidateTowns(const FSimWorld& World, FString& OutError)
+{
+	for (const FSimTown& T : World.Towns)
+	{
+		if (T.Money < 0) { OutError = FString::Printf(TEXT("Ville %d : caisse negative (%lld)"), T.Id, (long long)T.Money); return false; }
+		if (T.Road.Num() < 2 || T.RoadM <= 0) { OutError = FString::Printf(TEXT("Ville %d : pas de route"), T.Id); return false; }
+		for (const int32 Q : T.Stock) { if (Q < 0) { OutError = FString::Printf(TEXT("Ville %d : stock negatif"), T.Id); return false; } }
+	}
+	return true;
+}
+
+void SerializeTownBlock(FArchive& Ar, FSimWorld& World)
+{
+	int32 Num = World.Towns.Num();
+	Ar << Num;
+	if (Ar.IsLoading())
+	{
+		if (Num < 0 || Num > 4096) { Ar.SetError(); return; }
+		World.Towns.Reset();
+		World.Towns.SetNum(Num);
+	}
+	const int32 NumGoods = World.Catalog.IsValid() ? World.Catalog->Goods.Num() : 0;
+	for (FSimTown& T : World.Towns)
+	{
+		Ar << T.Id << T.Meters << T.People << T.Money << T.RoadM << T.Road;
+		SimArchive::SerializeName(Ar, T.Country);
+		int32 Lines = 0;                                           // par NOM : le catalogue peut changer d'ordre
+		if (Ar.IsLoading()) { T.Stock.SetNumZeroed(NumGoods); T.Price.Init(TwnOne, NumGoods); }
+		else { for (int32 g = 0; g < NumGoods; ++g) { Lines += TownNeedPerThousand(World.Catalog->Goods[g].Id) > 0 ? 1 : 0; } }
+		Ar << Lines;
+		if (Ar.IsLoading())
+		{
+			for (int32 k = 0; k < Lines && !Ar.IsError(); ++k)
+			{
+				FName Good;
+				int32 Quantity = 0, Price = 0;
+				SimArchive::SerializeName(Ar, Good);
+				Ar << Quantity << Price;
+				const FGoodIndex At = World.Catalog.IsValid() ? World.Catalog->FindGood(Good) : FGoodIndex();
+				if (At.IsValid()) { T.Stock[At.Value] = Quantity; T.Price[At.Value] = Price; }
+			}
+		}
+		else
+		{
+			for (int32 g = 0; g < NumGoods; ++g)
+			{
+				if (TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
+				FName Good = World.Catalog->Goods[g].Id;
+				SimArchive::SerializeName(Ar, Good);
+				Ar << T.Stock[g] << T.Price[g];
+			}
+		}
+	}
+	if (Ar.IsLoading() && !Ar.IsError()) { RebuildTowns(World); }
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

Version 20, dans sa propre fonction, et la caisse des villes dans le total de l'argent.

```diff
--- avant
+++ apres
@@ -44,4 +44,5 @@
 		SimWorldMarket = 18,                                  // + dettes
 		SimWorldLord = 19,                                    // + le seigneur, la crise, le pays
+		SimWorldTowns = 20,                                   // + les autres villes, les voyages
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -405,4 +406,8 @@
 	World.MintRules = Config.Mint;
 	World.School = Config.School;
+	World.TownRules = Config.OtherTowns;
+	World.JourneyRules = Config.Journey;
+	World.Adventure = Config.Adventure;
+	World.TownSeeds = Config.TownSeeds;
 	World.Countries = Config.Countries;
 	World.WorldSeed = Params.WorldSeed;
@@ -524,6 +529,7 @@
 	if (FSimLocation* Home = SimStock::Find(W, HomeId))
 	{
-		const int64 Purse = FMath::Clamp<int64>((int64)W.Economy.StartPursePerMouth * OutPeople * W.MarketLevel / 1000, 0, FMath::Max<int64>(0, W.MoneyAway));
-		W.MoneyAway -= Purse;
+		int64& From = TownsOn(W) ? W.Towns[TownNearest(W)].Money : W.MoneyAway;   // phase 10D : ils viennent de quelque part
+		const int64 Purse = FMath::Clamp<int64>((int64)W.Economy.StartPursePerMouth * OutPeople * W.MarketLevel / 1000, 0, FMath::Max<int64>(0, From));
+		From -= Purse;
 		Home->Money += Purse;
 	}
@@ -639,4 +645,5 @@
 		case ESimEventType::PlotStep:        ExecutePlotStep(World, Event.Primary);     break;
 		case ESimEventType::CorpseFound:     ExecuteCorpseFound(World, Event.Primary, Event.Secondary); break;
+		case ESimEventType::TripStep:        ExecuteJourneyStep(World, Event.Primary, Event.Seq); break;
 		case ESimEventType::Brawl:           ExecuteBrawl(World, Event.Primary, Event.Secondary, FLocationId()); break;
 		default:                             checkNoEntry();                            break;
@@ -1025,4 +1032,8 @@
 	if (Version >= SimWorldLord) { Ar << World.Domain; SerializeCrisisBlock(Ar, World); SerializeCountryBlock(Ar, World); }
 	else if (Ar.IsLoading()) { World.Domain = FSimLord(); World.Worry.Empty(); World.Withhold.Empty(); World.Crisis = FSimCrisis(); World.Country = FName(); World.Mint = FSimMint(); World.Hoards.Empty(); World.Pupils.Empty(); World.bSchoolSeeded = false; }
+
+	// --- Version 20 : la phase 10D. ---
+	if (Version >= SimWorldTowns) { SerializeTownBlock(Ar, World); SerializeJourneyBlock(Ar, World); SerializeAdventureBlock(Ar, World); }
+	else if (Ar.IsLoading()) { World.Towns.Empty(); World.Journeys.Empty(); World.PriceBeliefs.Empty(); World.SickWaits.Empty(); World.Adventurers.Empty(); World.Contracts.Empty(); World.Guild = FSimGuild(); }
 
 	if (Ar.IsLoading() && !Ar.IsError())
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

Cet essai fabrique à la main une vieille sauvegarde : il lui manquait les blocs de cette partie.

```diff
--- avant
+++ apres
@@ -10,4 +10,7 @@
 #include "Sim/SimUtility.h"
 #include "Sim/SimEconomy.h"
+#include "Sim/SimAdventure.h"
+#include "Sim/SimJourney.h"
+#include "Sim/SimTown.h"
 
 #if WITH_DEV_AUTOMATION_TESTS
@@ -702,4 +705,7 @@
 		SerializeCrisisBlock(Writer, P6);
 		SerializeCountryBlock(Writer, P6);
+		SerializeTownBlock(Writer, P6);                           // la 10D
+		SerializeJourneyBlock(Writer, P6);
+		SerializeAdventureBlock(Writer, P6);
 		Bytes.SetNum(Bytes.Num() - Tail.Num());
 	}
```

### `Source/VoxelAISimulationModule/Private/Test/SimJourneyTest.cpp` (nouveau fichier)

Huit essais, dont un camp installé au bord d'une route : aucun des neuf villages du banc n'en avait.

```diff
--- avant
+++ apres
@@ -0,0 +1,282 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimCountry.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimHealth.h"
+#include "Sim/SimMarket.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimOutlaw.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 10D : les villes, les voyages, les aventuriers. Noms prefixes "JnT".
+namespace
+{
+	void JnTWorld(FSimWorld& World, uint64 Seed, int32 Households = 80, int32 Towns = 6, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), Towns);
+		if (Tune) { Tune(Config); }
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+	bool JnTOk(FAutomationTestBase& T, const FSimWorld& World)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
+		return bOk;
+	}
+	FNpcId JnTJob(FSimWorld& World, const TCHAR* Name, int32 MinAge = 20)
+	{
+		const FSimJobDef* Job = World.Jobs.FindByPredicate([Name](const FSimJobDef& J) { return J.Name == Name; });
+		for (FNpcRecord& R : World.Population)
+		{
+			if (!Job || !IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < MinAge || R.GetAgeYears(World.Now) > 45 || FindJourney(World, R.Identity.Id) || FindAdventurer(World, R.Identity.Id)) { continue; }
+			R.State.Job = Job->Id;
+			return R.Identity.Id;
+		}
+		return FNpcId();
+	}
+	class FJnTSite : public IAdventureSite                         // un faux donjon : l'interface suffit
+	{
+	public:
+		virtual FIntPoint EntranceMeters() const override { return FIntPoint(300, 400); }
+		virtual int32 Danger() const override { return 600; }
+		virtual int64 TreasureLeft() const override { return 50000; }
+	};
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTPureTest, "VoxelSim.Trips.TripPositionIsPure", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FJnTPureTest::RunTest(const FString&)
+{
+	const FJourneyRules Rules;
+	const TArray<FIntPoint> Road = { FIntPoint(0, 0), FIntPoint(3000, 4000), FIntPoint(3000, 45000) };   // 5 km puis 41 km
+	const FSimTime Depart = 6 * 3600, Arrive = Depart + SimTime::Day + 7 * 3600;
+	TestTrue(TEXT("au premier coude"), PointOnRoad(Road, 5000) == FIntPoint(3000, 4000));
+	TestTrue(TEXT("au milieu du premier troncon"), PointOnRoad(Road, 2500) == FIntPoint(1500, 2000));
+	TestTrue(TEXT("jamais plus loin que la ville"), PointOnRoad(Road, 999999) == FIntPoint(3000, 45000));
+	int32 Before = 0;
+	for (FSimTime T = 0; T < 3 * SimTime::Day; T += 600)
+	{
+		const int32 M = JourneyMeters(Rules, Depart, Arrive, 46000, T);
+		if (M < Before || M > 46000 || M != JourneyMeters(Rules, Depart, Arrive, 46000, T)) { AddError(FString::Printf(TEXT("minute %lld : %d m apres %d"), (long long)(T / 60), M, Before)); return false; }
+		const int32 Hour = (int32)(T % SimTime::Day / 3600);
+		if ((Hour >= 19 || Hour < 6) && T > 600) { TestEqual(TEXT("la nuit, elle ne bouge pas"), M, JourneyMeters(Rules, Depart, Arrive, 46000, T - 600)); }
+		Before = M;
+	}
+	TestEqual(TEXT("elle arrive"), Before, 46000);
+
+	// Le monde ne garde rien : lire la position ne change rien, et deux lectures sont egales.
+	FSimWorld World;
+	JnTWorld(World, 2401);
+	const FNpcId Man = JnTJob(World, TEXT("Merchant"));
+	if (!TestTrue(TEXT("il part"), SendWalker(World, Man, World.Towns[0].Id))) { return false; }
+	const FSimJourney& J = *FindJourney(World, Man);
+	const FSimTime Noon = J.Depart + 5 * 3600;
+	TestTrue(TEXT("deux lectures, un seul endroit"), JourneyPosition(World, J, Noon) == JourneyPosition(World, J, Noon));
+	TestTrue(TEXT("il est sorti du village"), JourneyPosition(World, J, Noon) != JourneyPosition(World, J, J.Depart));
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTTradeTest, "VoxelSim.Trips.MerchantsTrade", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FJnTTradeTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	JnTWorld(World, 2402, 100);
+	const int64 Money = MoneyWithoutMint(World);
+	for (int32 m = 0; m < 24; ++m)
+	{
+		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+		if (!JnTOk(*this, World)) { return false; }
+		TestEqual(FString::Printf(TEXT("mois %d : l'argent, villes comprises"), m), MoneyWithoutMint(World), Money);
+	}
+	AddInfo(DescribeTowns(World));
+	AddInfo(DescribeJourneys(World));
+	AddInfo(DescribeAdventure(World));
+	const FJourneyStats& S = World.JourneyStats;
+	TestTrue(TEXT("des marchands sont partis"), S.Left > 0);
+	TestTrue(TEXT("et rentres"), S.Returned > 0 && S.Returned <= S.Left);
+	TestTrue(TEXT("ils ont vendu la-bas"), S.OutKg > 0);
+	TestTrue(TEXT("et rapporte quelque chose"), S.BackKg > 0);
+	TestTrue(TEXT("les villes ne meurent pas de faim"), !World.Towns.ContainsByPredicate([](const FSimTown& T) { return T.People <= 0; }));
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTSaveTest, "VoxelSim.Trips.SaveOnTheRoad", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FJnTSaveTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	JnTWorld(World, 2403);
+	const FNpcId Man = JnTJob(World, TEXT("Merchant"));
+	if (!TestTrue(TEXT("il part"), SendWalker(World, Man, World.Towns[0].Id))) { return false; }
+	AdvanceSimTo(World, FindJourney(World, Man)->Depart + 3 * 3600);   // au milieu de la route
+	if (!TestTrue(TEXT("il est en route"), IsTravelling(World, Man))) { return false; }
+	TArray<uint8> Bytes, A, B;
+	{ FMemoryWriter Writer(Bytes, true); SerializeSimWorld(Writer, World); }
+	FSimWorld Again;
+	JnTWorld(Again, 2403);
+	{ FMemoryReader Reader(Bytes, true); if (!TestTrue(TEXT("relue"), SerializeSimWorld(Reader, Again))) { return false; } }
+	TestTrue(TEXT("au meme endroit"), IsTravelling(Again, Man) && JourneyPosition(Again, *FindJourney(Again, Man), Again.Now) == JourneyPosition(World, *FindJourney(World, Man), World.Now));
+	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
+	AdvanceSimTo(Again, Again.Now + 40 * SimTime::Day);
+	{ FMemoryWriter Writer(A, true); SerializeSimWorld(Writer, World); }
+	{ FMemoryWriter Writer(B, true); SerializeSimWorld(Writer, Again); }
+	TestTrue(TEXT("quarante jours plus tard, le meme monde a l'octet pres"), A == B);
+	return JnTOk(*this, Again);
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTSickTest, "VoxelSim.Trips.EpidemicRateUnchanged", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FJnTSickTest::RunTest(const FString&)
+{
+	// La meme graine, les memes jours : chaque date tiree par la phase 8 doit se retrouver, ni plus ni moins.
+	FSimWorld With, Without;
+	JnTWorld(With, 2404, 40);
+	JnTWorld(Without, 2404, 40, 0);
+	int32 Drawn = 0, Seen = 0, Late = 0;
+	for (int32 d = 0; d < 30 * SimCalendar::DaysPerYear; ++d)
+	{
+		With.Now += SimTime::Day;                                  // sans vivre la journee : seul le tirage nous interesse
+		Without.Now += SimTime::Day;
+		const int32 Waits = With.SickWaits.Num();
+		const int64 Lost = With.JourneyStats.SickLost, Brought = With.JourneyStats.SickBrought;
+		const int32 Outbreaks = Without.HealthStats.Outbreaks.Num();
+		HealthVillageDay(With);
+		HealthVillageDay(Without);
+		Without.Illnesses.Empty();
+		Without.Immunities.Empty();
+		Seen += Without.HealthStats.Outbreaks.Num() - Outbreaks;
+		Drawn += With.SickWaits.Num() - Waits + (int32)(With.JourneyStats.SickLost - Lost) + (int32)(With.JourneyStats.SickBrought - Brought);
+		for (const FSimSickWait& W : With.SickWaits) { Late = FMath::Max(Late, (int32)(With.Now / SimTime::Day) - W.Day); }
+	}
+	AddInfo(FString::Printf(TEXT("30 ans : %d maladies tirees avec les voyages, %d sans"), Drawn, Seen));
+	TestTrue(TEXT("il y a eu des tirages"), Seen > 3);
+	TestEqual(TEXT("la frequence de la phase 8 n'a pas change"), Drawn, Seen);
+	TestTrue(TEXT("aucune n'attend plus de soixante jours"), Late <= With.JourneyRules.SickWaitDays);
+	TestEqual(TEXT("sans voyageur, personne ne l'apporte"), (int32)With.JourneyStats.SickBrought, 0);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTOffTest, "VoxelSim.Trips.NoTownNoTrip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FJnTOffTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	JnTWorld(World, 2405, 40, 0);
+	AdvanceSimTo(World, World.Now + 120 * SimTime::Day);
+	TestTrue(TEXT("aucune ville : ni voyage, ni prix cru, ni aventurier"), World.Towns.Num() == 0 && World.Journeys.Num() == 0 && World.PriceBeliefs.Num() == 0 && World.Adventurers.Num() == 0 && World.SickWaits.Num() == 0);
+	TestFalse(TEXT("aucune charrette"), World.Locations.ContainsByPredicate([](const FSimLocation& L) { return L.Kind == ELocationKind::Cart; }));
+	return JnTOk(*this, World);
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTAdventureTest, "VoxelSim.Trips.Adventurers", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FJnTAdventureTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	JnTWorld(World, 2406, 100, 6, [](FSimWorldConfig& C) { C.Adventure.JoinPerMille = 0; });   // personne ne s'engage de lui-meme : l'essai choisit
+	const int64 Money = MoneyWithoutMint(World);
+	const FJobId Labourer = World.Jobs[LabourerJob(World)].Id;
+	int32 Children = 0, Joined = 0;
+	TArray<FNpcId> All;
+	for (const FNpcRecord& R : World.Population) { All.Add(R.Identity.Id); }
+	for (const FNpcId Id : All)
+	{
+		FNpcRecord* R = World.FindNpc(Id);
+		const int32 Age = R->GetAgeYears(World.Now);
+		if (Age < 18) { Children += BecomeAdventurer(World, Id) ? 1 : 0; continue; }
+		if (Joined >= 4) { continue; }
+		const FJobId Old = R->State.Job;
+		R->State.Job = Labourer;
+		if (BecomeAdventurer(World, Id)) { ++Joined; } else { R->State.Job = Old; }
+	}
+	TestEqual(TEXT("aucun enfant"), Children, 0);
+	if (!TestTrue(TEXT("des adultes sans terre s'engagent"), Joined >= 2)) { return false; }
+	for (FSimAdventurer& A : World.Adventurers) { A.Group = World.Adventurers[0].Npc.Value; }
+
+	// Une lettre : payee en deux fois, portee pour de vrai sur la route.
+	World.Adventure.LettersPerMille = 1000;
+	AdvanceSimTo(World, World.Now + 90 * SimTime::Day);
+	AddInfo(DescribeAdventure(World));
+	TestTrue(TEXT("des lettres confiees"), World.AdventureStats.Offered[(int32)EContract::Letter] > 0);
+	TestTrue(TEXT("et portees"), World.AdventureStats.Kept[(int32)EContract::Letter] > 0);
+	TestTrue(TEXT("contre de l'argent"), World.AdventureStats.Paid > 0);
+	TestEqual(TEXT("aucun denier cree, caisse de la guilde comprise"), MoneyWithoutMint(World), Money);
+
+	const FJnTSite Site;
+	TestEqual(TEXT("un donjon, plus tard : sa distance"), Site.DistanceM(FIntPoint::ZeroValue), 500);
+	return JnTOk(*this, World);
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTGuildTest, "VoxelSim.Trips.GuildNeedsTwenty", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FJnTGuildTest::RunTest(const FString&)
+{
+	for (int32 Case = 0; Case < 3; ++Case)                         // le pays refuse ; trop peu ; assez
+	{
+		FSimWorld World;
+		JnTWorld(World, 2407, 40, 6, [Case](FSimWorldConfig& C)
+		{
+			TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
+			FCountryDef One;
+			One.Id = TEXT("Un"); One.Name = TEXT("Un");
+			One.bAdventurerGuild = Case > 0;
+			Book->List.Add(One);
+			C.Countries = Book;
+		});
+		for (FSimTown& T : World.Towns) { T.Country = World.Country; }
+		World.Adventure.GuildFrom = Case == 1 ? MAX_int32 : 1;
+		AdvanceSimTo(World, World.Now + 15 * SimTime::Day);
+		TestEqual(FString::Printf(TEXT("cas %d : une guilde ?"), Case), !World.Guild.Country.IsNone(), Case == 2);
+		if (!JnTOk(*this, World)) { return false; }
+	}
+	TestEqual(TEXT("vingt, comme demande"), FAdventureRules().GuildFrom, 20);
+	return true;
+}
+
+// Les camps de la phase 9 sont rares : cet essai en met un au bord de la route. Sinon, la regle ne tournerait jamais.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTCampTest, "VoxelSim.Trips.CampOnTheRoad", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FJnTCampTest::RunTest(const FString&)
+{
+	FJourneyStats All;
+	int32 Bands = 0;
+	for (uint64 Seed = 2601; Seed < 2605; ++Seed)
+	{
+		FSimWorld World;
+		JnTWorld(World, Seed, 80, 1);                              // une seule ville : une seule route
+		for (int32 k = 0; k < 3; ++k) { JnTJob(World, TEXT("Merchant")); }
+		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+		const int64 Money = MoneyWithoutMint(World);
+		TArray<FNpcId> Men;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (Men.Num() < 8 && IsSimulatedNpc(R) && R.Identity.Sex == ENpcSex::Male && R.GetAgeYears(World.Now) >= 20 && R.GetAgeYears(World.Now) <= 45 && !FindJourney(World, R.Identity.Id) && !FindAdventurer(World, R.Identity.Id) && !IsBedridden(World, R.Identity.Id) && !World.Jobs.ContainsByPredicate([&R](const FSimJobDef& J) { return J.Id == R.State.Job && J.Name == TEXT("Merchant"); })) { Men.Add(R.Identity.Id); }
+		}
+		for (const FNpcId Id : Men) { BanishNpc(World, Id, false); }
+		const FIntPoint Spot = PointOnRoad(World.Towns[0].Road, 1500);
+		int32 Band = 0;
+		for (FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::Camp) { L.PositionMeters.X = Spot.X + 50; L.PositionMeters.Y = Spot.Y; } }
+		for (const FSimOutlaw& O : World.Outlaws) { Band += O.Camp.IsValid() ? 1 : 0; }
+		Bands += Band;
+		AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
+		if (!JnTOk(*this, World)) { return false; }
+		TestEqual(TEXT("le butin change de mains, il ne disparait pas"), MoneyWithoutMint(World), Money);
+		const FJourneyStats& S = World.JourneyStats;
+		All.Ambushes += S.Ambushes; All.LetPass += S.LetPass; All.Paid += S.Paid; All.Fought += S.Fought; All.Escaped += S.Escaped; All.Robbed += S.Robbed;
+		AddInfo(FString::Printf(TEXT("graine %llu : bande de %d ; %s"), Seed, Band, *S.RobStory));
+	}
+	AddInfo(FString::Printf(TEXT("croises %lld, laisse passer %lld, paye %lld, battu %lld, echappe %lld, depouille %lld"), (long long)All.Ambushes, (long long)All.LetPass, (long long)All.Paid, (long long)All.Fought, (long long)All.Escaped, (long long)All.Robbed));
+	TestTrue(TEXT("des bandes se sont formees"), Bands > 0);
+	TestTrue(TEXT("elles voient passer des marchands"), All.Ambushes > 0);
+	TestTrue(TEXT("elles attaquent quelquefois, pas toujours"), All.Paid + All.Fought > 0 && All.LetPass > 0);
+	TestEqual(TEXT("chaque rencontre a une fin"), All.LetPass + All.Paid + All.Fought, All.Ambushes);
+	TestEqual(TEXT("chaque combat aussi"), All.Escaped + All.Robbed, All.Fought);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Un tirage à part pour les voyages.

```diff
--- avant
+++ apres
@@ -72,4 +72,5 @@
 	Debt = 33,               // phase 10B : dettes
 	Lord = 34,               // phase 10C : le seigneur, son prevot, les crises
+	Journey = 35,            // phase 10D : voyages
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimAdventure.h` (nouveau fichier)

Un aventurier, un contrat, la guilde. `IAdventureSite` attend les vrais donjons.

```diff
--- avant
+++ apres
@@ -0,0 +1,103 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimPlaces.h"
+
+struct FSimWorld;
+struct FSimJourney;
+
+// =====================================================================
+//  Les aventuriers (phase 10D) : des gens sans terre, courageux et seuls, qui vendent leurs bras pour ce que les autres n'osent pas.
+//
+//  Quatre contrats : escorter un marchand, chasser une bande, retrouver un disparu, porter une lettre. Aucun donjon.
+//  Un contrat est une promesse d'argent : une avance le premier jour, le reste quand c'est fait. Rien n'est cree.
+//  La guilde n'existe que si le pays la permet et s'il compte assez d'aventuriers. Elle prend un dixieme et aide les blesses et les veuves.
+// =====================================================================
+
+enum class EContract : uint8 { Escort = 0, Hunt = 1, Find = 2, Letter = 3, Count };   // SAUVEGARDE
+
+struct FAdventureRules
+{
+	bool  bEnabled = true;
+	int32 MinAge = 18, MaxAge = 50;
+	int32 JoinScore = 330;               // courage x 3, sans conjoint 100, seul chez lui 100, en deuil 200, sans enfant 80
+	int32 JoinPerMille = 25;             // par mois, pour celui qui les a
+	int32 GroupMax = 5, HuntGroupMin = 2;
+	int32 IdleDays = 540;                // sans contrat aussi longtemps, il renonce
+	int32 EscortPerDay = 900;            // en deniers de reference, par garde : une journee et demie
+	int32 EscortPerMille = 100;          // un marchand n'y met pas plus que cette part de sa charge
+	int32 HuntPrize = 6000;              // par hors-la-loi, paye par le domaine
+	int32 FindPrize = 4000, LetterPrice = 1500;
+	int32 AdvancePerMille = 300;
+	int32 FindDays = 20, FindPerMille = 120;   // la chance de trouver, par jour et par personne
+	int32 LettersPerMille = 20;          // par semaine : quelqu'un du village ecrit a la ville
+	int32 GuildFrom = 20;                // aventuriers dans le pays
+	int32 TownPerThousand = 3;           // ceux des villes resumees, comptes et jamais simules
+	int32 GuildShare = 100;              // pour mille de chaque contrat
+	int32 GuildHelp = 3000;
+};
+
+struct FSimAdventurer                    // World.Adventurers, tries par PNJ. 20 octets
+{
+	FNpcId Npc;
+	uint32 Group = 0;                    // le numero de celui qui l'a formee
+	int32  SinceDay = 0;
+	int32  LastDay = 0;                  // son dernier contrat
+	uint16 Kept = 0, Failed = 0;
+};
+static_assert(sizeof(FSimAdventurer) == 20, "FSimAdventurer : 20 octets");
+
+struct FSimContract                      // World.Contracts, par ordre d'arrivee
+{
+	EContract   Kind = EContract::Escort;
+	uint32      Group = 0;
+	FNpcId      Giver;                   // invalide : le domaine
+	FNpcId      Target;                  // Find : le disparu. Letter : le porteur. Escort : le marchand
+	FLocationId Camp;                    // Hunt
+	int32       Price = 0, Advance = 0;
+	int32       Day = 0, DueDay = 0;
+};
+
+struct FSimGuild
+{
+	FName  Country;                      // aucun : pas de guilde
+	int32  Town = 0;                     // la grande ville ou est sa maison
+	int32  SinceDay = 0;
+	int64  Money = 0;                    // compte dans TotalMoney
+	TArray<FName> Allies;                // vide jusqu'a la phase 14
+};
+
+struct FAdventureStats
+{
+	int64 Joined = 0, LeftIt = 0, Dead = 0, Offered[(int32)EContract::Count] = {}, Kept[(int32)EContract::Count] = {}, Failed[(int32)EContract::Count] = {}, Paid = 0, GuildTook = 0, GuildGave = 0, Outlaws = 0;
+	FString Story;
+};
+
+/** Un lieu dangereux qui cache un tresor. Aucune mise en oeuvre avant les vrais donjons, sauf une fausse pour les essais.
+ *  Ce qui en sortira passera par World.Mint.FromDungeons. */
+class IAdventureSite
+{
+public:
+	virtual ~IAdventureSite() = default;
+	virtual FIntPoint EntranceMeters() const = 0;
+	virtual int32 Danger() const = 0;                              // 0 a 1000
+	virtual int64 TreasureLeft() const = 0;                        // en deniers
+	int32 DistanceM(FIntPoint From) const { const double X = (double)EntranceMeters().X - From.X, Y = (double)EntranceMeters().Y - From.Y; return (int32)FMath::Sqrt(X * X + Y * Y); }
+};
+
+VOXELAISIMULATIONMODULE_API bool  AdventureOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const FSimAdventurer* FindAdventurer(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API int32 AdventureScore(const FSimWorld& World, const FNpcRecord& R);
+/** Il s'engage. Faux s'il a une terre, un petit enfant, ou s'il n'a pas l'age. */
+VOXELAISIMULATIONMODULE_API bool  BecomeAdventurer(FSimWorld& World, FNpcId Npc);
+/** Un marchand part : des gardes, s'il en trouve et si cela vaut le prix. L'avance sort de sa charrette. */
+VOXELAISIMULATIONMODULE_API void  HireEscort(FSimWorld& World, FSimJourney& J, int32 Days);
+/** Il est rentre, ou il ne rentrera pas. */
+VOXELAISIMULATIONMODULE_API void  EndEscort(FSimWorld& World, const FSimJourney& J, bool bSafe);
+VOXELAISIMULATIONMODULE_API int32 AdventurersInCountry(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  AdventureVillageDay(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const TCHAR* ContractName(EContract Kind);
+VOXELAISIMULATIONMODULE_API FString DescribeAdventure(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool    ValidateAdventure(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API void    SerializeAdventureBlock(FArchive& Ar, FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

L'étape d'un voyage, à la fin de la liste sauvegardée.

```diff
--- avant
+++ apres
@@ -22,4 +22,5 @@
 	CorpseFound = 13,      // phase 9 : Primary passe la ou git Secondary, et le voit
 	Brawl       = 14,      // phase 9 : une dispute tourne aux coups (hors de la decision en cours)
+	TripStep    = 15,      // phase 10D : Primary passe un camp, ou arrive. Perime si World.Journeys attend un autre numero
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimJourney.h` (nouveau fichier)

Un voyage, ce qu'un marchand croit d'un prix, et trois fonctions pures : le temps de route, les mètres faits, le point sur la route.

```diff
--- avant
+++ apres
@@ -0,0 +1,111 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimPlaces.h"
+
+struct FSimWorld;
+struct FSimActivityChoice;
+
+// =====================================================================
+//  Les voyages (phase 10D) : marchands, charretiers, colporteurs.
+//
+//  La position n'est ecrite nulle part : elle se CALCULE avec l'heure du depart, celle de l'arrivee et la route.
+//  Le serveur et chaque client trouvent donc le meme endroit, sans rien s'envoyer.
+//  La charrette est un vrai lieu, avec son stock et sa bourse. Elle sert de nouveau au voyage suivant.
+//
+//  (FSimTrip existait deja : les trajets a pied de la phase 8. D'ou « Journey ».)
+// =====================================================================
+
+enum class EJourneyState : uint8 { Going = 0, Back = 1, Selling = 2 };   // SAUVEGARDE. Selling : rentre, il vend ce qu'il rapporte
+
+struct FJourneyRules
+{
+	bool  bEnabled = true;
+	int32 MetersPerDay = 28000;          // deux chevaux, une charrette chargee. Les sources disent 24 a 40 km
+	int32 FromHour = 6, ToHour = 18;
+	int32 RainMm = 5, RainPace = 600;    // la boue
+	int32 WetMm = 10, WetPerMille = 10;  // du grain mouille, par jour de grosse pluie
+	int32 FloodDm = 15;                  // au-dela, les gues sont coupes : on ne part pas
+	int32 CartKg = 800, BackpackKg = 40;
+	int32 FoodKgPerDay = 18;             // lui et ses betes, en ble
+	int32 StakePerMille = 500;           // la part de la bourse du foyer qu'il risque
+	int32 MinStake = 1500;
+	int32 Destinations = 3;
+	int32 MaxBeliefs = 20;
+	int32 SureLossPerDay = 10;           // pour mille : un vieux prix ne vaut plus grand-chose
+	int32 InnSure = 500, InnError = 200;
+	int32 RiskPerMille = 20;             // ce qu'il croit perdre en route, avant son caractere
+	int32 MinGain = 600;                 // en deniers de reference : une journee de travail
+	int32 HallShare = 800;               // le domaine confie son grain : il garde cette part de la vente
+	int32 HallKeepDays = 200;            // et n'en confie que ce qui depasse tant de jours de vivres
+	int32 SellDays = 28;                 // apres quoi il laisse le reste au domaine
+	int32 RoadM = 300;                   // un camp plus loin que cela ne voit pas la route
+	int32 SickWaitDays = 60;
+};
+
+/** Ce qu'un marchand croit d'un prix ailleurs. 16 octets, tries par (qui, ville, bien). */
+struct FSimPriceBelief
+{
+	FNpcId     Holder;
+	int32      Price = 0;                // ce qu'on y donne pour une unite
+	int32      Day = 0;
+	uint16     Town = 0;                 // Id de la ville. 16 bits : le monde peut en compter plus de 255
+	uint8      Good = 0;                 // position au catalogue ; sauvegarde par nom
+	uint8      Sure = 0;                 // de 0 a 250, en 4 pour mille
+};
+static_assert(sizeof(FSimPriceBelief) == 16, "FSimPriceBelief : 16 octets");
+
+struct FSimJourney                       // World.Journeys, tries par PNJ
+{
+	FNpcId      Npc;
+	FLocationId Cart;
+	int32       Town = 0;                // Id de la ville
+	FSimTime    Depart = 0, Arrive = 0;  // de l'etape en cours : l'aller, ou le retour
+	uint64      StepSeq = 0;             // le prochain evenement ; un autre numero est perime
+	int32       PassedM = 0;             // jusqu'ou la route a deja ete jouee
+	int32       HallKg = 0;              // le grain confie par le domaine
+	int64       HallMoney = 0;           // et ce qu'il lui doit
+	int64       Stake = 0;               // ce qu'il a mis lui-meme
+	FNpcId      Guards[2];               // des aventuriers
+	FGoodIndex  Want;                    // ce qu'il rapporte
+	int32       HomeDay = 0;             // Selling : rentre ce jour-la
+	EJourneyState State = EJourneyState::Going;
+	uint8       bRobbed = 0;
+};
+
+struct FSimSickWait { int32 Disease = 0; int32 Day = 0; };   // une maladie tiree au sort, qui attend un vrai voyageur
+
+struct FJourneyStats                     // jamais sauvegarde
+{
+	int64 Left = 0, Reached = 0, Returned = 0, Stayed = 0, Ambushes = 0, LetPass = 0, Paid = 0, Fought = 0, Robbed = 0, Escaped = 0, Dead = 0;
+	int64 OutKg = 0, BackKg = 0, HallKg = 0, HallMoney = 0, Tolls = 0, WetKg = 0, Profit = 0, Losses = 0, SickBrought = 0, SickLost = 0, Ruined = 0;
+	FString Story, RobStory;
+};
+
+// ---------- Fonctions pures ----------
+/** Secondes de route entre deux moments : on ne roule que de jour. */
+VOXELAISIMULATIONMODULE_API int64 RoadSeconds(const FJourneyRules& Rules, FSimTime From, FSimTime To);
+/** Metres faits a cette heure, sur une route de RoadM. */
+VOXELAISIMULATIONMODULE_API int32 JourneyMeters(const FJourneyRules& Rules, FSimTime Depart, FSimTime Arrive, int32 RoadM, FSimTime Now);
+VOXELAISIMULATIONMODULE_API FIntPoint PointOnRoad(TConstArrayView<FIntPoint> Road, int32 Meters);
+
+VOXELAISIMULATIONMODULE_API bool  JourneysOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const FSimJourney* FindJourney(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API const FSimJourney* JourneyOfCart(const FSimWorld& World, FLocationId Cart);
+/** Sur la route en ce moment ? Rentre, il est au village. */
+VOXELAISIMULATIONMODULE_API bool  IsTravelling(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API FIntPoint JourneyPosition(const FSimWorld& World, const FSimJourney& J, FSimTime Now);
+VOXELAISIMULATIONMODULE_API FSimActivityChoice JourneyActivity(const FSimWorld& World, const FNpcRecord& R);
+VOXELAISIMULATIONMODULE_API void  JourneyTravelEnd(FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API void  ExecuteJourneyStep(FSimWorld& World, FNpcId Npc, uint64 Seq);
+VOXELAISIMULATIONMODULE_API void  JourneyVillageDay(FSimWorld& World);
+/** Le premier malade d'une epidemie : un voyageur rentre depuis moins de Days jours. Invalide : personne, il faut attendre. */
+VOXELAISIMULATIONMODULE_API FNpcId TravellerBack(const FSimWorld& World, int32 Days);
+/** Faux s'il ne part pas : rien a y gagner, ou les gues sont coupes. */
+VOXELAISIMULATIONMODULE_API bool  StartJourney(FSimWorld& World, FNpcId Npc);
+/** Une lettre a porter : il va a cette ville et revient, sans rien vendre. */
+VOXELAISIMULATIONMODULE_API bool  SendWalker(FSimWorld& World, FNpcId Npc, int32 Town);
+VOXELAISIMULATIONMODULE_API FString DescribeJourneys(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool    ValidateJourneys(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API void    SerializeJourneyBlock(FArchive& Ar, FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimOutlaw.h` (modifié)

La fonction qu'il appelle.

```diff
--- avant
+++ apres
@@ -54,4 +54,5 @@
 VOXELAISIMULATIONMODULE_API int32 OutlawForageEnd(FSimWorld& World, FNpcId Npc);
 VOXELAISIMULATIONMODULE_API void OutlawSeen(FSimWorld& World, FNpcId Npc);      // quelqu'un l'a reconnu
+VOXELAISIMULATIONMODULE_API void OutlawCaught(FSimWorld& World, FNpcId Npc);    // phase 10D : des aventuriers le ramenent, au cachot
 VOXELAISIMULATIONMODULE_API void OutlawVillageDay(FSimWorld& World);
 VOXELAISIMULATIONMODULE_API bool ValidateOutlaws(const FSimWorld& World, FString& OutError);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlaces.h` (modifié)

La charrette et ce que les autres fichiers doivent en savoir.

```diff
--- avant
+++ apres
@@ -20,4 +20,5 @@
 	Cemetery  = 2,                                  // phase 7 : le cimetiere (lieu simule, sans decor pour l'instant)
 	Camp      = 3,                                  // phase 9C : le camp des hors-la-loi
+	Cart      = 4,                                  // phase 10D : une charrette, ou un sac. Sa position en route est un calcul
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTown.h` (nouveau fichier)

Une ville résumée, ses réglages, et `ITownMarket`, la seule porte par laquelle un marchand la connaît.

```diff
--- avant
+++ apres
@@ -0,0 +1,101 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Sim/SimPlaces.h"
+
+struct FSimWorld;
+struct FSimDate;
+
+// =====================================================================
+//  Les autres villes, resumees (phase 10D) : une population, une caisse, un stock et un prix par bien.
+//
+//  Personne n'y est simule. Une ville fabrique, mange, et commerce avec ses voisines une fois par jour.
+//  Rien n'est magique : ses biens passent par le meme registre que ceux du village, son argent est compte dans TotalMoney.
+//  La liste vient de la configuration (le plan du monde, ou le banc). Vide : aucune ville, exactement la phase 10C.
+// =====================================================================
+
+struct FTownSeed                         // ce que le monde sait d'une ville a la creation
+{
+	int32     Id = 0;
+	FIntPoint Meters = FIntPoint::ZeroValue;
+	int32     People = 0;                // avec sa campagne, qui n'est pas affichee
+	TArray<FIntPoint> Road;              // du village a la ville, en metres. Vide : tout droit
+};
+
+struct FTownRules
+{
+	bool  bEnabled = true;
+	int32 MoneyPerHead = 18000;          // comme le village : 13 600 000 deniers pour 750 habitants
+	int32 FieldSpread = 150;             // une ville recolte de 850 a 1150 pour mille de ce qu'elle mange
+	int32 YearSpread = 200;              // et chaque annee, plus ou moins
+	int32 CraftSpread = 400;             // les objets : l'une en fait trop, l'autre pas assez
+	int32 ReserveDays = 90;              // un stock ordinaire, pour un objet
+	int32 GrainReserveDays = 120;        // du grain, en plus des jours jusqu'a la moisson
+	int32 HarvestFirstDay = 212, HarvestDays = 45;
+	int32 PriceMin = 400, PriceMax = 4000;
+	int32 PriceStep = 100;               // il fait un dixieme du chemin par jour
+	int32 LevelMin = 300, LevelMax = 2000;
+	int32 Neighbours = 3;
+	int32 CarryPerMilleKm = 3;           // ce que coute un kilometre, pour mille de la valeur du ble
+	int32 FlowPerMille = 20;             // par jour, de l'ecart de stock
+};
+
+struct FSimTown
+{
+	int32     Id = 0;
+	FIntPoint Meters = FIntPoint::ZeroValue;
+	int32     People = 0;
+	int64     Money = 0;
+	FName     Country;
+	int32     RoadM = 0;                 // longueur de la route jusqu'au village
+	TArray<FIntPoint> Road;
+	TArray<int32> Stock;                 // PARALLELE aux biens du catalogue. Sauvegarde par nom
+	TArray<int32> Price;                 // pour mille du prix ordinaire
+	// ---------- Derive ----------
+	TArray<int32> Near;                  // les villes les plus proches
+};
+
+struct FTownStats { int64 Made = 0, Used = 0, Flows = 0, FlowMoney = 0, HungryDays = 0; };
+
+VOXELAISIMULATIONMODULE_API bool  TownsOn(const FSimWorld& World);
+/** Ce que mille habitants usent ou mangent en un an. 0 : ce bien ne voyage pas. */
+VOXELAISIMULATIONMODULE_API int32 TownNeedPerThousand(FName Good);
+/** Une seule fois, quand le village a ses stocks. Compte tout dans le registre et dans InitialMoneyTotal. */
+/** Les villes naissent avec la vie quotidienne : leur argent et leurs greniers existaient deja. */
+void TownOnDailyLifeEnabled(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  SeedTowns(FSimWorld& World, TConstArrayView<FTownSeed> Seeds);
+VOXELAISIMULATIONMODULE_API void  RebuildTowns(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  TownVillageDay(FSimWorld& World, const FSimDate& Date);
+VOXELAISIMULATIONMODULE_API int64 TownMoney(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API int32 TownNearest(const FSimWorld& World);
+
+/** La porte du commerce. Une ville resumee en est une ; une vraie ville simulee en sera une autre (phase 14). Le marchand ne voit pas la difference. */
+class ITownMarket
+{
+public:
+	virtual ~ITownMarket() = default;
+	virtual int64 AskOf(FGoodIndex Good) const = 0;                    // ce que l'unite coute ici
+	virtual int64 BidOf(FGoodIndex Good) const = 0;                    // ce qu'on en donne ici
+	/** Du lieu vers la ville, ou l'inverse. Rend ce qui a vraiment change de mains : la caisse et le stock limitent. */
+	virtual int32 SellTo(FSimLocation& Cart, FGoodIndex Good, int32 Quantity) = 0;
+	virtual int32 BuyFrom(FSimLocation& Cart, FGoodIndex Good, int32 Quantity) = 0;
+};
+
+class VOXELAISIMULATIONMODULE_API FSummaryTownMarket : public ITownMarket
+{
+public:
+	FSummaryTownMarket(FSimWorld& InWorld, int32 InTown) : World(InWorld), Town(InTown) {}
+	virtual int64 AskOf(FGoodIndex Good) const override;
+	virtual int64 BidOf(FGoodIndex Good) const override;
+	virtual int32 SellTo(FSimLocation& Cart, FGoodIndex Good, int32 Quantity) override;
+	virtual int32 BuyFrom(FSimLocation& Cart, FGoodIndex Good, int32 Quantity) override;
+private:
+	FSimWorld& World;
+	int32 Town;
+};
+
+/** Des villes inventees, pour le banc et les essais : toujours les memes pour une graine. */
+VOXELAISIMULATIONMODULE_API TArray<FTownSeed> MakeTestTowns(uint64 Seed, FIntPoint Center, int32 Count);
+VOXELAISIMULATIONMODULE_API FString DescribeTowns(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool    ValidateTowns(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API void    SerializeTownBlock(FArchive& Ar, FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les nouveaux tableaux sauvegardés.

```diff
--- avant
+++ apres
@@ -33,4 +33,7 @@
 #include "Sim/SimHire.h"
 #include "Sim/SimLord.h"
+#include "Sim/SimTown.h"
+#include "Sim/SimJourney.h"
+#include "Sim/SimAdventure.h"
 #include "Sim/SimCrisis.h"
 #include "Sim/SimCountry.h"
@@ -90,4 +93,8 @@
 	FMintRules         Mint;
 	FSchoolRules       School;
+	FTownRules         OtherTowns;
+	FJourneyRules      Journey;
+	FAdventureRules    Adventure;
+	TArray<FTownSeed>  TownSeeds;               // phase 10D : les autres villes. Vide : aucune, et personne ne voyage
 	TSharedPtr<const FCountryBook> Countries;   // nul : le fichier livre
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
@@ -171,4 +178,8 @@
 	FMintRules           MintRules;
 	FSchoolRules         School;
+	FTownRules           TownRules;
+	FJourneyRules        JourneyRules;
+	FAdventureRules      Adventure;
+	TArray<FTownSeed>    TownSeeds;                 // configuration, jamais sauvegarde : ne sert qu'une fois
 	TSharedPtr<const FCountryBook> Countries;  // les fiches ; le monde sauve le NOM du sien
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
@@ -288,4 +299,14 @@
 	FSchoolStats                 SchoolStats;       // jamais sauvegarde
 	bool                         bSchoolSeeded = false;
+	TArray<FSimTown>             Towns;             // phase 10D : les autres villes, resumees
+	FTownStats                   TownStats;         // jamais sauvegarde
+	TArray<FSimJourney>          Journeys;          // phase 10D : tries par PNJ
+	TArray<FSimPriceBelief>      PriceBeliefs;      // phase 10D : tries par (qui, ville, bien)
+	TArray<FSimSickWait>         SickWaits;         // phase 10D : une maladie qui attend un voyageur
+	FJourneyStats                JourneyStats;      // jamais sauvegarde
+	TArray<FSimAdventurer>       Adventurers;       // phase 10D : tries par PNJ
+	TArray<FSimContract>         Contracts;         // phase 10D : par ordre d'arrivee
+	FSimGuild                    Guild;             // phase 10D : sa caisse compte dans TotalMoney
+	FAdventureStats              AdventureStats;    // jamais sauvegarde
 	int32                        MarketLevel = 1000;// l'argent du village par bouche, pour mille du depart
 	TMap<uint32, int32>          HerdWinterKg;      // DERIVE : ration d'un mois d'hiver, par maison. Recherche seulement
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-towns=N`, `-notown`, `-nojourney`, `-noadventure` et leurs bilans.

```diff
--- avant
+++ apres
@@ -181,4 +181,10 @@
 	FSimWorld World;
 	const double CreateStart = FPlatformTime::Seconds();
+	Config.OtherTowns.bEnabled = !FParse::Param(*Params, TEXT("notown"));          // -notown : la phase 10D coupee (doit refaire la 10C)
+	Config.Adventure.bEnabled = !FParse::Param(*Params, TEXT("noadventure"));
+	Config.Journey.bEnabled = !FParse::Param(*Params, TEXT("nojourney"));          // -nojourney : des villes, mais personne ne voyage
+	int32 NumTowns = 8;
+	FParse::Value(*Params, TEXT("towns="), NumTowns);
+	Config.TownSeeds = MakeTestTowns(P.WorldSeed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), NumTowns);
 	CreateSimWorld(World, P, FSimRules(), (uint32)FMath::Max(1, Households), Config);
 	EnableDailyLife(World);
@@ -298,4 +304,7 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeMint(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeSchool(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeTowns(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeJourneys(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeAdventure(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeHires(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFraud(World));
```
