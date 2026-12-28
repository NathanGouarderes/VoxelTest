# Cours — phase 8B : maladies, soins, enfants, héritages

## 1. Le modèle mental, avec un exemple suivi

Un voyageur apporte la grippe chez Colin.

1. **Contagion.** `CatchDisease` lui donne une ligne `FSimIllness` (16 octets) et programme `IllnessEnd`. Seuls les malades ont
   une ligne : un village sain ne coûte rien.
2. **Incubation, deux jours.** Colin est déjà contagieux et **personne ne peut le savoir**. Aucune décision ne lit cet état :
   elles passent toutes par `FindVisibleIllness`.
3. **Il tombe malade.** Son rendement baisse (700, 300 ou 0 ‰). Un malade grave ne peut plus que manger et dormir.
4. **Quelqu'un vient.** Chaque habitant qui décide lit au plus 12 malades. L'envie de veiller vient de l'opinion et de la
   distance, de la famille et de la foi, moins la peur. **Aucune ligne ne dit « la famille d'abord »** : une mère vaut +40
   d'opinion, elle passe donc devant toute seule.
5. **La fin.** `IllnessEnd` tire la mort ou la guérison. Les soins font passer la létalité de 1000 à 600 ‰ de sa valeur.
6. **S'il meurt**, `FamilyOnDeath` partage son argent, son grain et sa terre selon la coutume de la région. Un héritier déçu
   peut contester, et la rancune commence.

## 2. Une maladie est une ligne de données

```cpp
//  nom          incub. durée maison rencontre enfant adulte immunité arrivée      saison
Add(TEXT("variole"), 12, 18, 120, 80, 100, 300, -1, 10 * Year, 0, Year - 1);
```

Aucun code ne connaît le mot « variole ». L'exercice 4 ajoute une cinquième maladie ainsi.

**Ordre figé** : la sauvegarde garde la *position* de la maladie. On ajoute à la fin, jamais au milieu.

Ce que disent les sources, ouvertes pour ce cours :
- Accouchement : le groupe de Cambridge donne en moyenne 120 morts pour 10 000 naissances sur la période préindustrielle.
  D'où `MotherDeathPerMille = 12`.
- Variole : la liste de Wikipédia donne 30 % de létalité toutes formes confondues, d'où 300 ‰ chez l'adulte.
- Peste bubonique non soignée : la même liste donne 5 à 60 %. Le jeu prend 600 ‰, **le haut** de cette fourchette.
- Grippe et dysenterie : **aucune source**, valeurs choisies. À documenter en phase 15.

## 3. Ne pas tuer deux fois

La phase 2 avait déjà une mortalité naturelle, qui comprend *implicitement* les maladies. Ajouter les maladies par-dessus
aurait compté ces morts deux fois. `FamilySpare` annule donc une part des morts naturelles, par décennie d'âge :
`SparedPerMille = {680, 900, 900, 900, 900, 370, 340, 130, 65, 40, 0}`.

Ce tableau n'est pas inventé : il est **mesuré** sur neuf villages de vingt ans, en comparant les morts naturelles et les
morts nouvelles de chaque décennie. Une mort annulée est reprogrammée, elle n'est pas effacée.

## 4. L'enfance

- **0 à 6 ans** : quelqu'un garde. Un ancien, un aîné de 10 ans, un ami voisin, sinon un parent à 70 % de rendement.
- **7 à 11 ans** : quatre heures de petites tâches, le matin.
- **3 à 14 ans** : on joue l'après-midi, donc on se fait des amis (le temps partagé de la 8A).
- **14 ans** : on choisit son métier selon ses goûts et son caractère. Environ un sur quatre quitte celui de ses parents.
- `ChildWorkPerMille` est une fonction pure : 0 avant 7 ans, 1000 à 16 ans.

## 5. L'héritage : partager sans perdre un denier

`ShareOut(Pool, Weights, Advances, Out)` garantit que la somme des parts vaut **exactement** `Pool` :

1. la dot déjà reçue rejoint le tas (*rapport*), puis se retire de la part de celui qui l'a eue ;
2. une part ne descend jamais sous zéro : une dot trop grande n'est pas reprise ;
3. les divisions entières laissent quelques deniers : ils vont au premier héritier.

Trois coutumes : parts égales, aîné d'abord, cadet d'abord. Simplification assumée : une parcelle ne se coupe pas en deux.

## 6. Ce qui a été écarté

| Idée | Pourquoi non |
|---|---|
| Plafonner les morts d'une épidémie | un plafond caché : la peste serait un décor |
| Écrire « famille, puis amis, puis voisins » | c'est à démontrer, pas à écrire : le test `CareOrderEmerges` le mesure |
| Un état « sain » par habitant | 700 lignes inutiles, lues à chaque décision |

## 7. Ce qui a échoué, et la correction

**La peste tuait un quart du village** (médiane 24,7 %, pour une limite de 15 %). Première idée : baisser la contagion par
rencontre, de 21 à 6 ‰. Ça ne suffisait pas : médiane 11,5 %, mais un cas sur dix dépassait 31 %. Le réglage n'était donc pas
la cause. La vraie : un parent venu veiller deux heures était exposé au taux « même maison » (60 ‰), prévu pour vingt-quatre
heures sous le même toit. Les soignants portaient la peste de maison en maison. Avec le taux d'une rencontre, et sans toucher
à la létalité : médiane 7,5 %, neuf cas sur dix sous 19,3 %.

**La leçon : quand un réglage doit devenir absurde pour que le résultat soit bon, c'est qu'un mécanisme est faux.**

| Autre problème | Cause | Correction |
|---|---|---|
| Un village s'effondrait (banc r12) | la dysenterie se transmettait toute l'année, et vingt soignants venaient pour un malade | saison aussi pour la contagion ; une veille est *promise* au départ |
| Le champ affiché avançait trop vite | la vue du champ ignorait le rendement réduit d'un enfant ou d'un malade | `FarmWorkRatePerMinute` lit le même `FamilyWorkPerMille` |
| Tous les héritages étaient contestés | `ContestScore` à 700 | 1000, après mesure : 0 à 6 par village en 20 ans |

## 8. Vérifier soi-même

- `VoxelAI.Infect <id> <maladie>` (0 grippe, 1 dysenterie, 2 variole, 3 peste), puis `VoxelAI.NpcSheet <id>`.
- `VoxelAI.Family <id>` : l'arbre sur trois générations.
- Banc : `-nohealth -noplague -nofamily -nocare -noinherit`, `custom=0|1|2`, `plaguemeet=N`.
- Tests : `VoxelSim.Health`, `VoxelSim.Family`. `Health.Epidemic` simule 100 pestes et prend plusieurs minutes.

## 9. Pour creuser

- Mortalité en couches : https://www.campop.geog.cam.ac.uk/blog/2024/09/19/childbirth-in-the-past/
- Létalités : https://en.wikipedia.org/wiki/List_of_human_disease_case_fatality_rates
- Létalité de la variole, étude de la LSE (citée par le document, **non ouverte** pour ce cours) : https://www.lse.ac.uk/asset-library/information/wp-377.pdf
- Modèle SIR, la théorie derrière une épidémie : https://en.wikipedia.org/wiki/Compartmental_models_(epidemiology)

## 10. Les fichiers, avec leur diff

Diff entre le commit de la 8A et celui de la 8B.

### `Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp` (modifié)

Une rencontre peut contaminer, et l'on évite celui que l'on **voit** malade.

```diff
--- avant
+++ apres
@@ -702,5 +702,7 @@
 		const FIntPoint D = NpcPositionMeters(World, *A, World.Now) - NpcPositionMeters(World, *B, World.Now);
 		if (FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y)) > 2 * World.Bond.TripCellMeters) { return; }
+		if (HealthAvoids(World, Event.Primary, Event.Secondary)) { return; }
 		BondMeet(World, Event.Primary, Event.Secondary, World.Bond.GainCrossing);
+		HealthOnEncounter(World, Event.Primary, Event.Secondary);
 		++World.EncountersMet;
 		++World.CrossingsMet;
@@ -711,5 +713,7 @@
 	if (A->State.Activity.Arrive > World.Now || B->State.Activity.Arrive > World.Now) { return; }
 	const int32 Gain = BondGain(World, A->State.Activity.Type, B->State.Activity.Type, Where);
+	if (HealthAvoids(World, Event.Primary, Event.Secondary)) { return; }   // phase 8 : on evite celui que l'on voit malade
 	BondMeet(World, Event.Primary, Event.Secondary, Gain);
+	HealthOnEncounter(World, Event.Primary, Event.Secondary);
 	++World.EncountersMet;
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

Deux activités, jouer et veiller. La durée utile du travail dépend de l'âge, de la garde et de la maladie.

```diff
--- avant
+++ apres
@@ -37,4 +37,6 @@
 		case ENpcActivity::Flee:  return Rules.RatesWork;      // courir se mettre a l'abri
 		case ENpcActivity::Mourn: return Rules.RatesRelax;     // phase 7 : un moment au cimetiere
+		case ENpcActivity::Play:  return Rules.RatesRelax;     // phase 8
+		case ENpcActivity::Care:  return Rules.RatesWork;      // veiller fatigue
 		case ENpcActivity::Binge: return Rules.RatesRelax;     // boire jusqu'a ne plus savoir
 		case ENpcActivity::Quarrel: return Rules.RatesWork;    // une heure de cris use comme un travail
@@ -130,4 +132,5 @@
 		A.EndEventSeq = ScheduleEvent(W, A.End, ESimEventType::ActivityEnd, R.Identity.Id);
 		BondOnActivityStart(W, R);                             // phase 8 : qui est deja la (rencontres)
+		if (A.Type == ENpcActivity::Care) { HealthCareStart(W, R.Identity.Id, A.Location); }
 		++W.DailyActions[(int32)A.Type];
 		DLLog(W, ESimLogKind::Start, R, 0);
@@ -389,5 +392,6 @@
 				// La terre : le resultat depend de la sole, des outils et de la date (SimFarm.h), pas du catalogue.
 				// Le lendemain d'une beuverie, les minutes comptent moitie (phase 7).
-				const int32 Minutes = EmotionWorkMinutes(World, *R, A.Start, (int32)((A.End - A.Arrive) / DLMinute));
+				int32 Minutes = EmotionWorkMinutes(World, *R, A.Start, (int32)((A.End - A.Arrive) / DLMinute));
+				Minutes = (int32)((int64)Minutes * FamilyWorkPerMille(World, *R) / 1000);   // phase 8 : age, garde des petits, maladie
 				const FSimParcel* Field = FindParcel(World, A.Location);
 				const FLocationId FieldHome = Field ? Field->Home : FLocationId();
@@ -457,4 +461,14 @@
 		break;
 
+	case ENpcActivity::Care:
+		Detail = HealthCareEnd(World, Event.Primary, FinishedAt) ? 1 : 0;
+		R = World.FindNpc(Event.Primary);
+		break;
+
+	case ENpcActivity::Play:
+		FamilyPlayEnd(World, Event.Primary, FinishedAt);
+		R = World.FindNpc(Event.Primary);
+		break;
+
 	case ENpcActivity::Visit:
 	{
@@ -547,5 +561,5 @@
 			// Le champ : la part deja faite est comptee, comme une seance plus courte.
 			const int32 Done = bArrived ? (int32)((World.Now - A.Arrive) / DLMinute) : 0;
-			if (Done > 0) { ApplyFarmWork(World, *R, A.RecipeIndex, Done); }
+			if (Done > 0) { ApplyFarmWork(World, *R, A.RecipeIndex, (int32)((int64)Done * FamilyWorkPerMille(World, *R) / 1000)); }   // le meme rendement qu'une seance finie
 		}
 		else
@@ -620,4 +634,5 @@
 	BondOnDailyLifeEnabled(World);                             // phase 8 : liens de depart, AVANT les premieres activites
 	CoupleOnDailyLifeEnabled(World);                           // phase 8 : les recherches de conjoint avancent
+	HealthOnDailyLifeEnabled(World);                           // phase 8 : la variole a deja circule
 	// Ordre du TABLEAU ; un flux par PNJ, derive de son Id : ajouter un PNJ ne change pas les autres.
 	for (int32 i = 0; i < World.Population.Num(); ++i)
@@ -860,4 +875,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
+	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError)) { return false; }
 
 	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
@@ -1029,4 +1045,6 @@
 	case ENpcActivity::RunAway:  return TEXT("Fuguer");
 	case ENpcActivity::Collapse: return TEXT("Effondre");
+	case ENpcActivity::Play:     return TEXT("Jouer");
+	case ENpcActivity::Care:     return TEXT("Soigner");
 	default:                  return TEXT("?");
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp` (modifié)

Les noms et durées de deux causes : le jeu, un rêve de métier refusé.

```diff
--- avant
+++ apres
@@ -255,4 +255,6 @@
 		case EFeelingCause::LoveLost:         return World.Couple.LoveLostDays;
 		case EFeelingCause::Separated:        return World.Couple.SeparationGriefDays;
+		case EFeelingCause::Play:             return 1;
+		case EFeelingCause::DreamRefused:     return World.Family.PassionGriefDays;
 		case EFeelingCause::Contagion:
 			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
@@ -1834,5 +1836,5 @@
 		TEXT("bonne recolte"), TEXT("mauvaise recolte"), TEXT("terre obtenue"), TEXT("terre refusee"), TEXT("defrichement fini"), TEXT("reveil le ventre vide"),
 		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
-		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation") };
+		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande"), TEXT("un amour fini"), TEXT("separation"), TEXT("le jeu"), TEXT("un metier refuse") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
 	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFamily.cpp` (nouveau fichier)

Naissances, garde, jeu, apprentissage, orphelins, héritage et disputes.

```diff
--- avant
+++ apres
@@ -0,0 +1,935 @@
+#include "Sim/SimFamily.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimUtility.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimCouple.h"
+#include "Sim/SimHealth.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimTenure.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimCalendar.h"
+#include "Npc/PopulationGenerator.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 8B : la famille. Noms prefixes "Fam" : uniques dans le build unity.
+namespace
+{
+	int32 FamToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 FamDecade(int32 Age) { return FMath::Clamp(Age / 10, 0, 10); }
+
+	int32 FamDraw(uint64 Seed, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(Seed, (uint64)ESeedDomain::Family), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	bool FamAlive(const FSimWorld& World, FNpcId Id)
+	{
+		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
+		return R && IsSimulatedNpc(*R);
+	}
+
+	bool FamHungry(const FNpcRecord& R) { return R.State.HungryDays > 0; }
+
+	int32 FamDelayIndex(const FSimWorld& World, FNpcId Mother)
+	{
+		return World.BirthDelays.IndexOfByPredicate([Mother](const FSimBirthDelay& D) { return D.Mother == Mother; });
+	}
+
+	const FSimFiliation* FamFiliation(const FSimWorld& World, FNpcId Child)
+	{
+		return World.Filiations.FindByPredicate([Child](const FSimFiliation& F) { return F.Child == Child; });
+	}
+
+	int32 FamApprenticeAt(const FSimWorld& World, FNpcId Id)
+	{
+		return Algo::LowerBoundBy(World.Apprentices, Id.Value, [](const FSimApprentice& A) { return A.Npc.Value; });
+	}
+
+	const FSimCarer* FamCarer(const FSimWorld& World, FNpcId Id)
+	{
+		const int32 At = Algo::LowerBoundBy(World.Carers, Id.Value, [](const FSimCarer& C) { return C.Npc.Value; });
+		return World.Carers.IsValidIndex(At) && World.Carers[At].Npc == Id ? &World.Carers[At] : nullptr;
+	}
+
+	// Une femme d'experience pres d'elle : une parente de la maison, sa mere, une amie, qui a deja eu un enfant.
+	bool FamMidwife(const FSimWorld& World, const FNpcRecord& Mother)
+	{
+		auto Knows = [&World](const FNpcRecord* R)
+		{
+			return R && IsSimulatedNpc(*R) && R->Identity.Sex == ENpcSex::Female && World.ChildrenByParent.Contains(R->Identity.Id.Value);
+		};
+		if (Knows(World.FindNpc(Mother.Identity.Mother))) { return true; }
+		if (const TArray<uint32>* Sisters = World.ChildrenByParent.Find(Mother.Identity.Mother.Value))
+		{
+			for (const uint32 S : *Sisters) { if (S != Mother.Identity.Id.Value && Knows(World.FindNpc(FNpcId(S)))) { return true; } }
+		}
+		TArray<FNpcId> Friends;
+		FriendsOf(World, Mother.Identity.Id, Friends);
+		for (const FNpcId& F : Friends) { if (Knows(World.FindNpc(F))) { return true; } }
+		return false;
+	}
+
+	// ---------- Garde ----------
+	void FamChooseCarers(FSimWorld& World, const TArray<TArray<int32>>& Living)
+	{
+		World.Carers.Reset();
+		if (!World.Family.bCare) { return; }
+		const FFamilyRules& F = World.Family;
+		for (int32 h = 0; h < World.Locations.Num(); ++h)
+		{
+			FNpcId Child;
+			for (const int32 P : Living[h])
+			{
+				const FNpcRecord& R = World.Population[P];
+				if (R.GetAgeYears(World.Now) < F.CareBelowAge) { Child = R.Identity.Id; break; }
+			}
+			if (!Child.IsValid()) { continue; }
+			// Le score : qui perd le moins a rester. A egalite, l'ordre de Population.
+			int32 Best = INDEX_NONE, BestScore = 0;
+			auto Consider = [&](int32 P, int32 Score) { if (Score > BestScore) { Best = P; BestScore = Score; } };
+			const FNpcRecord& C = *World.FindNpc(Child);
+			for (const int32 P : Living[h])
+			{
+				const FNpcRecord& R = World.Population[P];
+				const int32 Age = R.GetAgeYears(World.Now);
+				if (HealthWorkPerMille(World, R.Identity.Id) == 0) { continue; }
+				if (Age > 60) { Consider(P, 900 - FMath::Max(0, Age - 75) * 40); }
+				else if (R.Identity.Id == C.Identity.Mother || R.Identity.Id == C.Identity.Father) { Consider(P, R.State.Job.IsValid() ? 300 : 400); }
+				else if (Age >= 16) { Consider(P, R.State.Job.IsValid() ? 250 : 700); }
+				else if (Age >= F.CareSiblingAge) { Consider(P, 600 - (Age - F.CareSiblingAge) * 40); }
+			}
+			// Un voisin ami, trop vieux pour travailler, si personne de la maison n'est libre.
+			if (BestScore < 500 && World.NeighboursOfLocation.IsValidIndex(h))
+			{
+				const FNpcId Head = HouseholdHead(World, World.Locations[h].Id);
+				for (const int32 N : World.NeighboursOfLocation[h])
+				{
+					if (!Living.IsValidIndex(N)) { continue; }
+					for (const int32 P : Living[N])
+					{
+						const FNpcRecord& R = World.Population[P];
+						if (Head.IsValid() && R.GetAgeYears(World.Now) > 60 && R.GetAgeYears(World.Now) < 75 && AreFriends(World, Head, R.Identity.Id)) { Consider(P, 500); }
+					}
+				}
+			}
+			if (Best == INDEX_NONE) { continue; }
+			const FNpcRecord& R = World.Population[Best];
+			const bool bGuest = R.State.Home != World.Locations[h].Id;
+			const int32 At = Algo::LowerBoundBy(World.Carers, R.Identity.Id.Value, [](const FSimCarer& X) { return X.Npc.Value; });
+			if (World.Carers.IsValidIndex(At) && World.Carers[At].Npc == R.Identity.Id) { continue; }   // un voisin ne garde qu'une maison
+			FSimCarer New;
+			New.Npc = R.Identity.Id;
+			New.Home = World.Locations[h].Id;
+			World.Carers.Insert(New, At);
+			FFamilyStats& S = World.FamilyStats;
+			++(bGuest ? S.CareByFriend : R.GetAgeYears(World.Now) > 60 ? S.CareByElder : R.GetAgeYears(World.Now) < 16 ? S.CareBySibling : S.CareByParent);
+			if (bGuest) { AddService(World, HouseholdHead(World, New.Home), R.Identity.Id, EServiceKind::ChildCare, 4); }
+		}
+	}
+
+	// ---------- Orphelins ----------
+	void FamAdopt(FSimWorld& World, FNpcId Id, bool bFirst)
+	{
+		const FFamilyRules& F = World.Family;
+		const FNpcRecord& Child = *World.FindNpc(Id);
+		const FLocationId Old = Child.State.Home;
+		TArray<FLocationId> Homes;
+		TArray<uint8> Kin;
+		auto Add = [&](FNpcId Who, uint8 bKin)
+		{
+			const FNpcRecord* R = Homes.Num() < F.OrphanMaxHomes && Who.IsValid() ? World.FindNpc(Who) : nullptr;
+			if (!R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) < 16 || R->State.Home == Old || Homes.Contains(R->State.Home)) { return; }
+			Homes.Add(R->State.Home);
+			Kin.Add(bKin);
+		};
+		const FNpcId Parents[2] = { Child.Identity.Mother, Child.Identity.Father };
+		for (const FNpcId& P : Parents) { if (const TArray<uint32>* S = World.ChildrenByParent.Find(P.Value)) { for (const uint32 V : *S) { Add(FNpcId(V), 1); } } }
+		for (const FNpcId& P : Parents)
+		{
+			const FNpcRecord* PR = P.IsValid() ? World.FindNpc(P) : nullptr;
+			if (!PR) { continue; }
+			const FNpcId Grand[2] = { PR->Identity.Mother, PR->Identity.Father };
+			for (const FNpcId& G : Grand)
+			{
+				Add(G, 1);
+				if (const TArray<uint32>* S = G.IsValid() ? World.ChildrenByParent.Find(G.Value) : nullptr) { for (const uint32 V : *S) { Add(FNpcId(V), 1); } }
+			}
+		}
+		for (const FNpcId& P : Parents)
+		{
+			TArray<FNpcId> Friends;
+			if (P.IsValid()) { FriendsOf(World, P, Friends); }
+			for (const FNpcId& X : Friends) { Add(X, 0); }
+		}
+		const int32 h = (int32)Old.Value - 1;
+		if (World.NeighboursOfLocation.IsValidIndex(h))
+		{
+			for (const int32 N : World.NeighboursOfLocation[h]) { if (World.Locations.IsValidIndex(N)) { Add(HouseholdHead(World, World.Locations[N].Id), 0); } }
+		}
+		FLocationId Best;
+		int32 BestScore = F.OrphanAccept - 1;
+		for (int32 k = 0; k < Homes.Num(); ++k)
+		{
+			const FNpcId Head = HouseholdHead(World, Homes[k]);
+			const FNpcRecord* H = World.FindNpc(Head);
+			const FSimLocation* L = FindLocation(World, Homes[k]);
+			if (!H || !L) { continue; }
+			int32 Parent = 0;
+			for (const FNpcId& P : Parents) { if (P.IsValid()) { Parent = FMath::Max(Parent, GetOpinion(World, Head, P, World.Now)); } }
+			int32 Score = 450 + 4 * GetOpinion(World, Head, Id, World.Now) + 3 * Parent + 4 * (ValueAt(World, *H, ESimValue::Family) - 50) + (Kin[k] ? 150 : 0);
+			Score -= 30 * FMath::Max(0, (int32)L->Mouths - 3);
+			if (World.Eco.IsReady())
+			{
+				const int32 Days = CountHomeFood(World, *L).DaysLeft;
+				Score -= Days < 10 ? 500 : Days < 30 ? 200 : 0;
+			}
+			if (Score > BestScore) { BestScore = Score; Best = Homes[k]; }
+		}
+		World.FamilyStats.Orphans += bFirst ? 1 : 0;
+		if (!Best.IsValid()) { return; }                          // personne n'accepte : il reste seul, et sa demande de nourriture se voit
+		// Le dernier emporte ce qui se mange. La bourse le suit, sur lui : elle est a lui.
+		FSimLocation* From = SimStock::Find(World, Old);
+		FSimLocation* To = SimStock::Find(World, Best);
+		if (From && To && From->Mouths <= 1 && World.Eco.IsReady())
+		{
+			const FHomeFood Food = CountHomeFood(World, *From);
+			for (int32 c = 1; c < (int32)ECrop::Count; ++c) { SimStock::Move(World, *From, *To, World.Eco.Crop[c], Food.FreeKg[c]); }
+			const int64 Purse = FMath::Max<int64>(0, From->Money);
+			From->Money -= Purse;
+			World.FindNpc(Id)->State.Money += Purse;
+		}
+		SetHome(World, *World.FindNpc(Id), Best);
+		++World.FamilyStats.Adopted;
+	}
+
+	// ---------- Metier ----------
+	EInterest FamInterestOf(const FSimJobDef& Job)
+	{
+		if (Job.bWorksLand || Job.Name == TEXT("Woodcutter")) { return EInterest::Nature; }
+		if (Job.Name == TEXT("Merchant")) { return EInterest::Trade; }
+		if (Job.Name == TEXT("Guard")) { return EInterest::Combat; }
+		if (Job.Name == TEXT("Innkeeper")) { return EInterest::Festivity; }
+		return EInterest::Craft;
+	}
+
+	FNpcId FamFindMaster(const FSimWorld& World, const FNpcRecord& R, int32 JobIndex, int32 MaxMeters)
+	{
+		const FSimLocation* Home = FindLocation(World, R.State.Home);
+		FNpcId Best;
+		int32 BestScore = MIN_int32;
+		for (const FNpcRecord& M : World.Population)             // une fois dans la vie, au Nouvel An
+		{
+			if (!IsSimulatedNpc(M) || M.State.Job != World.Jobs[JobIndex].Id || M.GetAgeYears(World.Now) < 20) { continue; }
+			const FSimLocation* L = FindLocation(World, M.State.Home);
+			if (!Home || !L) { continue; }
+			const FIntVector D = L->PositionMeters - Home->PositionMeters;
+			const int32 Meters = FMath::Abs(D.X) + FMath::Abs(D.Y);
+			const int32 Opinion = GetOpinion(World, M.Identity.Id, R.Identity.Id, World.Now);
+			if (Meters > MaxMeters || Opinion < 0) { continue; }
+			int32 Taken = 0;
+			for (const FSimApprentice& A : World.Apprentices) { Taken += A.Master == M.Identity.Id && A.Npc != R.Identity.Id ? 1 : 0; }
+			if (Taken >= World.Family.MaxApprentices) { continue; }
+			const int32 Score = Opinion * 20 - Meters / 10;
+			if (Score > BestScore) { BestScore = Score; Best = M.Identity.Id; }
+		}
+		return Best;
+	}
+
+	void FamTrade(FSimWorld& World, FNpcId Id)
+	{
+		const FFamilyRules& F = World.Family;
+		const FNpcRecord& R = *World.FindNpc(Id);
+		const int32 Age = R.GetAgeYears(World.Now);
+		int32 At = FamApprenticeAt(World, Id);
+		if (!(World.Apprentices.IsValidIndex(At) && World.Apprentices[At].Npc == Id))
+		{
+			// A 12 ans : le metier d'un de ses parents, celui qui lui plait le plus. A defaut, la terre de la maison.
+			int32 Job = INDEX_NONE;
+			FNpcId Master;
+			const FNpcId Parents[2] = { R.Identity.Father, R.Identity.Mother };
+			for (const FNpcId& P : Parents)
+			{
+				const FNpcRecord* PR = P.IsValid() ? World.FindNpc(P) : nullptr;
+				const int32 J = PR && IsSimulatedNpc(*PR) && PR->State.Job.IsValid() ? (int32)PR->State.Job.Value - 1 : INDEX_NONE;
+				if (World.Jobs.IsValidIndex(J) && (Job == INDEX_NONE || TradeTaste(World, R, J) > TradeTaste(World, R, Job))) { Job = J; Master = P; }
+			}
+			if (Job == INDEX_NONE && FindParcel(World, R.State.Home))
+			{
+				Job = World.Jobs.IndexOfByPredicate([](const FSimJobDef& J) { return J.bWorksLand; });
+				Master = HouseholdHead(World, R.State.Home);
+			}
+			if (Job == INDEX_NONE) { return; }
+			FSimApprentice A;
+			A.Npc = Id;
+			A.Master = Master;
+			A.SinceDay = FamToday(World);
+			A.Job = (uint8)(Job + 1);
+			World.Apprentices.Insert(A, At);
+		}
+		const int32 Passion = PassionJob(World, R);
+		FSimApprentice A = World.Apprentices[At];
+		if (Age < 14 || ((A.Flags & ApprenticeFlag::Decided) && (Passion == INDEX_NONE || Passion == A.Job - 1))) { return; }
+		if (!(A.Flags & ApprenticeFlag::Decided))
+		{
+			++World.FamilyStats.Decided;
+			World.FamilyStats.Passionate += Passion != INDEX_NONE ? 1 : 0;
+		}
+		A.Flags |= ApprenticeFlag::Decided | (Passion != INDEX_NONE ? ApprenticeFlag::Passion : 0);
+		const int32 Now = TradeTaste(World, R, A.Job - 1);
+		// Sa passion est celle de ses parents, ou son metier lui plait assez : il y reste.
+		if (Passion != A.Job - 1 && (Passion != INDEX_NONE || Now < F.TasteThreshold))
+		{
+			int32 Job = INDEX_NONE, BestTaste = Now;
+			FNpcId Master;
+			for (int32 J = 0; J < World.Jobs.Num(); ++J)
+			{
+				const int32 Taste = TradeTaste(World, R, J) * (J == Passion ? 3 : 1);
+				if (J == A.Job - 1 || Taste <= BestTaste || (Passion != INDEX_NONE && J != Passion)) { continue; }
+				const FNpcId M = FamFindMaster(World, R, J, J == Passion ? F.PassionMasterMeters : F.MasterMeters);
+				if (M.IsValid()) { Job = J; Master = M; BestTaste = Taste; }
+			}
+			if (Job != INDEX_NONE)
+			{
+				World.FamilyStats.Changed += (A.Flags & ApprenticeFlag::Changed) ? 0 : 1;
+				A.Job = (uint8)(Job + 1);
+				A.Master = Master;
+				A.SinceDay = FamToday(World);
+				A.Flags |= ApprenticeFlag::Changed;
+			}
+			else if (Passion != INDEX_NONE)
+			{
+				++World.FamilyStats.Refused;                       // il reessaiera l'an prochain
+				World.Apprentices[At] = A;
+				AddFeeling(World, Id, EEmotion::Grief, F.PassionGrief, EFeelingCause::DreamRefused, 0);
+				return;
+			}
+		}
+		World.Apprentices[At] = A;
+	}
+
+	// ---------- Heritage ----------
+	void FamPay(FSimWorld& World, FSimLocation& From, FNpcId Heir, int64 Money)
+	{
+		FNpcRecord& H = *World.FindNpc(Heir);
+		if (Money <= 0) { return; }
+		if (H.GetAgeYears(World.Now) < 18) { From.Money -= Money; H.State.Money += Money; return; }   // un mineur garde son argent sur lui
+		if (FSimLocation* To = SimStock::Find(World, H.State.Home)) { if (To != &From) { PayMoney(From, *To, Money); } }
+	}
+
+	bool FamDefied(const FSimWorld& World, FNpcId Parent, FNpcId Child)
+	{
+		for (const FOpinionLine& L : ExplainOpinion(World, Parent, Child, World.Now)) { if (L.Reason == EOpinionReason::Defiance && L.Value < 0) { return true; } }
+		return false;
+	}
+}
+
+bool FamilyOn(const FSimWorld& World) { return World.Family.bEnabled && World.bDailyLifeEnabled; }
+
+// =====================================================================
+//  Naissances
+// =====================================================================
+bool FamilyBirthNow(FSimWorld& World, FNpcId IdM, FNpcId IdF)
+{
+	if (!FamilyOn(World)) { return true; }
+	const FNpcRecord& M = *World.FindNpc(IdM);
+	const FNpcRecord& F = *World.FindNpc(IdF);
+	const FSimIllness* IM = FindVisibleIllness(World, IdM);
+	const FSimIllness* IF = FindVisibleIllness(World, IdF);
+	const bool bWait = GetOpinion(World, IdM, IdF, World.Now) < 0 || GetOpinion(World, IdF, IdM, World.Now) < 0 || FamHungry(M) || FamHungry(F)
+		|| (IM && IM->Severity == (uint8)EIllnessSeverity::Grave) || (IF && IF->Severity == (uint8)EIllnessSeverity::Grave);
+	int32 At = FamDelayIndex(World, IdM);
+	if (!bWait)
+	{
+		if (At != INDEX_NONE) { World.BirthDelays.RemoveAt(At); }
+		return true;
+	}
+	if (At == INDEX_NONE)
+	{
+		FSimBirthDelay D;
+		D.Mother = IdM;
+		At = World.BirthDelays.Add(D);
+	}
+	if (++World.BirthDelays[At].Count >= World.Family.MaxDelays)
+	{
+		World.BirthDelays.RemoveAt(At);                          // la suivante est deja dans la file
+		++World.FamilyStats.Cancelled;
+		return false;
+	}
+	++World.FamilyStats.Delayed;
+	const int32 Span = World.Family.DelayMaxDays - World.Family.DelayMinDays;
+	const int32 Days = World.Family.DelayMinDays + FamDraw(World.WorldSeed, 1, IdM.Value, (uint64)World.Now, FMath::Max(0, Span));
+	ScheduleEvent(World, World.Now + (FSimTime)Days * SimTime::Day, ESimEventType::Birth, IdM, IdF);
+	return false;
+}
+
+bool FamilyIsRecognised(const FSimWorld& World, FNpcId Child, FNpcId Father)
+{
+	const FSimFiliation* F = World.Filiations.Num() > 0 ? FamFiliation(World, Child) : nullptr;
+	return !F || F->LegalFather == Father;
+}
+
+void FamilyRecognise(FSimWorld& World, FNpcId Child, FNpcId Father, bool bAccept)
+{
+	FSimFiliation* F = World.Filiations.FindByPredicate([Child](const FSimFiliation& X) { return X.Child == Child; });
+	if (!F) { F = &World.Filiations.AddDefaulted_GetRef(); F->Child = Child; }
+	F->LegalFather = bAccept ? Father : FNpcId();              // une reconnaissance tardive reste possible
+	F->Flags = bAccept ? 0 : 1;
+}
+
+void FamilyAfterBirth(FSimWorld& World, FNpcId IdChild)
+{
+	if (!FamilyOn(World)) { return; }
+	const FNpcRecord& C = *World.FindNpc(IdChild);
+	const FNpcId IdM = C.Identity.Mother, IdF = C.Identity.Father;
+	const FNpcRecord* M = World.FindNpc(IdM);
+	const FNpcRecord* F = World.FindNpc(IdF);
+	if (M && F && M->State.Spouse != IdF)
+	{
+		// Hors mariage. Il compare : son honneur, sa famille, son affection pour elle, et ce qu'il risque chez lui.
+		const FNpcRecord* Wife = F->State.Spouse.IsValid() ? World.FindNpc(F->State.Spouse) : nullptr;
+		const int32 Yes = 400 + 4 * (ValueAt(World, *F, ESimValue::Honour) - 50) + 5 * (ValueAt(World, *F, ESimValue::Family) - 50) + 4 * GetOpinion(World, IdF, IdM, World.Now);
+		const int32 No = 300 + (Wife && Wife->State.bAlive ? 300 + 2 * GetOpinion(World, IdF, F->State.Spouse, World.Now) : 0);
+		FamilyRecognise(World, IdChild, IdF, Yes >= No);
+	}
+	if (!M || !IsSimulatedNpc(*M)) { return; }
+	int32 Risk = World.Family.MotherDeathPerMille * 1000;       // en millioniemes
+	if (FamHungry(*M)) { Risk = Risk / 1000 * World.Family.MotherHungryPerMille; }
+	if (FamMidwife(World, *M)) { Risk = Risk / 1000 * World.Family.MidwifePerMille; }
+	if (FamDraw(World.WorldSeed, 2, IdM.Value, IdChild.Value, 999999) < Risk)
+	{
+		++World.FamilyStats.MothersDead;
+		KillNpc(World, IdM, EChronicleType::Childbirth);
+	}
+}
+
+bool FamilySpare(FSimWorld& World, FNpcId Id, uint8& OutCause)
+{
+	OutCause = (uint8)EChronicleType::Death;
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!FamilyOn(World) || !R || !IsSimulatedNpc(*R)) { return false; }
+	if (World.Now - R->Identity.BirthTime < (FSimTime)World.Family.NewbornDays * SimTime::Day)
+	{
+		OutCause = (uint8)EChronicleType::Childbirth;
+		++World.FamilyStats.NewbornDead;
+	}
+	const int32 Decade = FamDecade(R->GetAgeYears(World.Now));
+	if (FamDraw(World.WorldSeed, 3, Id.Value, (uint64)World.Now) >= World.Family.SparedPerMille[Decade]) { return false; }
+	// Une autre date, tiree avec la meme table depuis aujourd'hui. Graine neuve : l'ancien flux redonnerait la meme mort.
+	const FSimTime When = DrawFutureDeath(World.Params, SimSeed::Combine(R->Identity.Seed, (uint64)World.Now), R->Identity.BirthTime, World.Now + 1);
+	ScheduleEvent(World, When, ESimEventType::Death, Id);
+	++World.FamilyStats.Spared;
+	return true;
+}
+
+// =====================================================================
+//  Chaque jour, chaque annee
+// =====================================================================
+void FamilyVillageDay(FSimWorld& World)
+{
+	if (!FamilyOn(World)) { World.Carers.Reset(); return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Family);
+	TArray<TArray<int32>> Living;
+	Living.SetNum(World.Locations.Num());
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		const int32 h = (int32)R.State.Home.Value - 1;
+		if (IsSimulatedNpc(R) && Living.IsValidIndex(h)) { Living[h].Add(i); }
+	}
+	// Les orphelins : aucun grand dans la maison. Tout de suite la premiere nuit, puis tous les trente jours.
+	const int32 Today = FamToday(World);
+	TArray<FNpcId> Alone;
+	for (const TArray<int32>& House : Living)
+	{
+		bool bAdult = House.Num() == 0;
+		for (const int32 P : House) { bAdult |= World.Population[P].GetAgeYears(World.Now) >= World.Family.OrphanAge; }
+		if (!bAdult) { for (const int32 P : House) { Alone.Add(World.Population[P].Identity.Id); } }
+	}
+	TArray<FNpcId> Still;
+	for (const FNpcId& Id : Alone)
+	{
+		const bool bFirst = !World.OrphansAlone.Contains(Id);
+		if (bFirst || (Today + (int32)(Id.Value % 97)) % World.Family.OrphanRetryDays == 0) { FamAdopt(World, Id, bFirst); }
+		Still.Add(Id);
+	}
+	World.OrphansAlone = Still;
+	FamChooseCarers(World, Living);
+}
+
+void FamilyNewYear(FSimWorld& World)
+{
+	if (!FamilyOn(World)) { return; }
+	const FFamilyRules& F = World.Family;
+	TArray<FNpcId> Young;
+	TMap<uint32, TArray<int32>> Adults;                          // maison -> positions ; lu par cle
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		FNpcRecord& R = World.Population[i];
+		if (!IsSimulatedNpc(R)) { continue; }
+		const int32 Age = R.GetAgeYears(World.Now);
+		if (Age < 18) { Young.Add(R.Identity.Id); }
+		else
+		{
+			Adults.FindOrAdd(R.State.Home.Value).Add(i);
+			// Majeur : l'heritage qu'il portait sur lui rejoint la bourse de sa maison.
+			if (FSimLocation* Home = R.State.Money > 0 ? SimStock::Find(World, R.State.Home) : nullptr) { Home->Money += R.State.Money; R.State.Money = 0; }
+		}
+	}
+	for (const FNpcId& Id : Young)
+	{
+		const FNpcRecord& R = *World.FindNpc(Id);
+		if (R.GetAgeYears(World.Now) >= 12 && !R.State.Job.IsValid()) { FamTrade(World, Id); }
+		// Les valeurs de la maison ou il grandit : un point par an, si l'ecart se voit.
+		const TArray<int32>* House = Adults.Find(World.FindNpc(Id)->State.Home.Value);
+		for (int32 v = 0; House && v < (int32)ESimValue::Count; ++v)
+		{
+			int32 Sum = 0;
+			for (const int32 P : *House) { Sum += ValueAt(World, World.Population[P], (ESimValue)v); }
+			const int32 Gap = Sum / House->Num() - ValueAt(World, *World.FindNpc(Id), (ESimValue)v);
+			if (FMath::Abs(Gap) > F.ValueGap) { DriftValue(World, Id, (ESimValue)v, Gap > 0 ? F.ValueStep : -F.ValueStep); }
+		}
+	}
+	// Forme, ou mort : la ligne d'apprenti ne sert plus.
+	World.Apprentices.RemoveAll([&World](const FSimApprentice& A)
+	{
+		const FNpcRecord* R = World.FindNpc(A.Npc);
+		return !R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) >= 24;
+	});
+	const int32 Oldest = FamToday(World) - F.LogYears * SimCalendar::DaysPerYear;
+	World.Inheritances.RemoveAll([Oldest](const FSimInheritance& I) { return I.Day < Oldest; });
+}
+
+int32 ChildWorkPerMille(int32 Age)
+{
+	if (Age < 7) { return 0; }
+	if (Age < 12) { return 200 + (Age - 7) * 60; }
+	return FMath::Min(1000, 500 + (Age - 12) * 125);
+}
+
+int32 FamilyWorkPerMille(const FSimWorld& World, const FNpcRecord& R)
+{
+	int32 Work = HealthOn(World) ? HealthWorkPerMille(World, R.Identity.Id) : 1000;
+	if (!FamilyOn(World)) { return Work; }
+	const int32 Age = R.GetAgeYears(World.Now);
+	Work = Work * ChildWorkPerMille(Age) / 1000;
+	if (Age >= 16 && Age <= 60 && FamCarer(World, R.Identity.Id)) { Work = Work * World.Family.CarerWorkPerMille / 1000; }
+	if (Age >= 16 && Age < 24)
+	{
+		const FSimApprentice* A = FindApprentice(World, R.Identity.Id);
+		if (A && R.State.Job.Value == A->Job)
+		{
+			// 800 + 50 par annee de formation jusqu'a 16 ans, puis 100 par an.
+			const int32 Years = (FamToday(World) - A->SinceDay) / SimCalendar::DaysPerYear;
+			const int32 Since16 = FMath::Min(Years, Age - 16);
+			Work = Work * FMath::Min(1000, 800 + 50 * (Years - Since16) + 100 * Since16) / 1000;
+		}
+	}
+	return Work;
+}
+
+bool IsLightWorker(const FSimWorld& World, const FNpcRecord& R)
+{
+	if (!FamilyOn(World)) { return false; }
+	const int32 Age = R.GetAgeYears(World.Now), Hour = (int32)(TimeOfDay(World.Now) / SimTime::Hour);
+	return Age >= 7 && Age < 12 && Hour >= World.Family.ChildWorkFromHour && Hour < World.Family.ChildWorkFromHour + World.Family.ChildWorkHours;
+}
+
+void AddFamilyOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
+{
+	using namespace SimUtility;
+	if (!FamilyOn(World)) { return; }
+	const FFamilyRules& F = World.Family;
+	const int32 Age = R.GetAgeYears(World.Now);
+	// Le gardien reste a la maison. Un adulte en age de travailler garde en travaillant moins bien (FamilyWorkPerMille).
+	if ((Age < 16 || Age > 60) && FamCarer(World, R.Identity.Id))
+	{
+		Options.RemoveAll([](const FActivityOption& O)
+		{
+			return O.Option == EActivityOption::Field || O.Option == EActivityOption::Help || O.Option == EActivityOption::Craft || O.Option == EActivityOption::Relax;
+		});
+		return;
+	}
+	const int32 Hour = (int32)(TimeOfDay(World.Now) / SimTime::Hour);   // l'apres-midi, une fois les petites taches finies
+	if (Age < F.PlayMinAge || Age > F.PlayMaxAge || Hour < F.PlayFromHour || Hour >= F.PlayFromHour + F.PlayHours) { return; }
+	const FSimLocation* Home = FindLocation(World, R.State.Home);
+	if (!Home) { return; }
+	// Un camarade de son age : douze lectures dans l'index des naissances. Le plus aime, le plus proche, puis l'ordre de Population.
+	const int32 Band = (int32)(R.Identity.BirthTime / (5 * SimTime::Year));
+	const uint64 Turn = SimSeed::Combine(R.Identity.Id.Value, (uint64)FamToday(World));
+	int32 BestScore = MIN_int32;
+	FLocationId Where;
+	for (int32 k = 0; k < 6; ++k)
+	{
+		const TArray<int32>* List = World.PeopleByBirth.Find((Band + k / 2 - 1) * 2 + k % 2);
+		if (!List || List->Num() == 0) { continue; }
+		for (int32 n = 0; n < FMath::Min(2, List->Num()); ++n)
+		{
+			const FNpcRecord& O = World.Population[(*List)[(int32)((Turn + (uint64)n) % (uint64)List->Num())]];
+			const FSimLocation* L = IsSimulatedNpc(O) && O.State.Home != R.State.Home ? FindLocation(World, O.State.Home) : nullptr;
+			const int32 Other = O.GetAgeYears(World.Now);
+			if (!L || Other < F.PlayMinAge || Other > F.PlayMaxAge || FMath::Abs(Other - Age) > F.PlayAgeGap || FindVisibleIllness(World, O.Identity.Id)) { continue; }
+			const FIntVector D = L->PositionMeters - Home->PositionMeters;
+			const int32 Meters = FMath::Abs(D.X) + FMath::Abs(D.Y);
+			const int32 Score = 10 * GetOpinion(World, R.Identity.Id, O.Identity.Id, World.Now) - Meters / 2;
+			if (Meters <= 600 && Score > BestScore) { BestScore = Score; Where = O.State.Home; }
+		}
+	}
+	if (!Where.IsValid()) { return; }
+	const int32 C[] = { F.PlayScore, InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)), Daylight(World.Now) };
+	FActivityOption& O = Options.AddDefaulted_GetRef();
+	O.Option = EActivityOption::Play;
+	O.Choice.Type = ENpcActivity::Play;
+	O.Choice.Location = Where;
+	O.Choice.DurationMinutes = F.PlayMinutes;
+	O.Score = Combine(C, UE_ARRAY_COUNT(C));
+	O.AddTerm(EScoreTerm::Sociability, C[0]);
+	O.AddTerm(EScoreTerm::Fatigue, C[1]);
+}
+
+void FamilyPlayEnd(FSimWorld& World, FNpcId Child, FLocationId Where)
+{
+	const FNpcRecord* R = World.FindNpc(Child);
+	if (!R || !FamilyOn(World)) { return; }
+	const int32 Age = R->GetAgeYears(World.Now);
+	const int32 Band = (int32)(R->Identity.BirthTime / (5 * SimTime::Year));
+	FNpcId Friend;
+	int32 Best = MIN_int32;
+	for (int32 k = 0; k < 6; ++k)
+	{
+		const TArray<int32>* List = World.PeopleByBirth.Find((Band + k / 2 - 1) * 2 + k % 2);
+		for (int32 n = 0; List && n < List->Num(); ++n)
+		{
+			const FNpcRecord& O = World.Population[(*List)[n]];
+			if (!IsSimulatedNpc(O) || O.State.Home != Where || O.Identity.Id == Child || FMath::Abs(O.GetAgeYears(World.Now) - Age) > World.Family.PlayAgeGap) { continue; }
+			const int32 Opinion = GetOpinion(World, Child, O.Identity.Id, World.Now);
+			if (Opinion > Best) { Best = Opinion; Friend = O.Identity.Id; }
+		}
+	}
+	if (!Friend.IsValid()) { return; }
+	++World.FamilyStats.Played;
+	// On joue a ce qu'on aime : un peu plus de gout pour son interet le plus fort.
+	FNpcRecord& Me = *World.FindNpc(Child);
+	int32 Top = 0;
+	for (int32 i = 1; i < (int32)EInterest::Count; ++i) { if (Me.State.Interests[i] > Me.State.Interests[Top]) { Top = i; } }
+	if ((FamToday(World) + (int32)(Child.Value % 7)) % 30 == 0) { Me.State.Interests[Top] = (uint8)FMath::Min(255, Me.State.Interests[Top] + 1); }
+	BondShareTime(World, Child, Friend, World.Family.PlayGain);
+	AddFeeling(World, Child, EEmotion::Joy, World.Family.PlayJoy, EFeelingCause::Play, Friend.Value);
+}
+
+// =====================================================================
+//  Metier
+// =====================================================================
+int32 TradeTaste(const FSimWorld& World, const FNpcRecord& R, int32 J)
+{
+	if (!World.Jobs.IsValidIndex(J)) { return 0; }
+	const int32 Interest = (int32)R.State.Interests[(int32)FamInterestOf(World.Jobs[J])] * 600 / 255;
+	const int32 Zeal = World.Jobs[J].Name == TEXT("Guard") ? PersonalityAt(World, R, EPersonalityAxis::Courage)
+		: World.Jobs[J].Name == TEXT("Merchant") || World.Jobs[J].Name == TEXT("Innkeeper") ? PersonalityAt(World, R, EPersonalityAxis::Sociability)
+		: PersonalityAt(World, R, EPersonalityAxis::Discipline);
+	return FMath::Clamp(Interest + Zeal + FamDraw(R.Identity.Seed, 4, (uint64)J, 0, 400), 0, 1000);
+}
+
+int32 PassionJob(const FSimWorld& World, const FNpcRecord& R)
+{
+	if (World.Jobs.Num() == 0 || FamDraw(R.Identity.Seed, 5, 0, 0) >= World.Family.PassionPerMille) { return INDEX_NONE; }
+	return FamDraw(R.Identity.Seed, 6, 0, 0, World.Jobs.Num() - 1);
+}
+
+const FSimApprentice* FindApprentice(const FSimWorld& World, FNpcId Id)
+{
+	const int32 At = FamApprenticeAt(World, Id);
+	return World.Apprentices.IsValidIndex(At) && World.Apprentices[At].Npc == Id ? &World.Apprentices[At] : nullptr;
+}
+
+// =====================================================================
+//  Heritage
+// =====================================================================
+EInheritanceCustom RegionCustom(const FSimWorld& World)
+{
+	const int32 C = World.Family.Custom >= 0 ? World.Family.Custom : FamDraw(World.WorldSeed, 7, 0, 0, (int32)EInheritanceCustom::Count - 1);
+	return (EInheritanceCustom)FMath::Clamp(C, 0, (int32)EInheritanceCustom::Count - 1);
+}
+
+void HeirsOf(const FSimWorld& World, FNpcId Dead, TArray<FNpcId>& Heirs, TArray<int32>& Weights)
+{
+	Heirs.Reset();
+	Weights.Reset();
+	const FNpcRecord* D = World.FindNpc(Dead);
+	if (!D) { return; }
+	const bool bYoungest = RegionCustom(World) == EInheritanceCustom::YoungestFirst;
+	// Filles et garcons a egalite, par age.
+	auto ByAge = [&World, bYoungest](TArray<FNpcId>& List)
+	{
+		List.StableSort([&World, bYoungest](const FNpcId& A, const FNpcId& B)
+		{
+			const FSimTime TA = World.FindNpc(A)->Identity.BirthTime, TB = World.FindNpc(B)->Identity.BirthTime;
+			return TA != TB ? (bYoungest ? TA > TB : TA < TB) : A.Value < B.Value;
+		});
+	};
+	auto ChildrenOf = [&World, &ByAge](FNpcId Parent, FNpcId Except)
+	{
+		TArray<FNpcId> Out;
+		if (const TArray<uint32>* List = Parent.IsValid() ? World.ChildrenByParent.Find(Parent.Value) : nullptr)
+		{
+			for (const uint32 V : *List)
+			{
+				const FNpcRecord* C = World.FindNpc(FNpcId(V));
+				if (C && FNpcId(V) != Except && (C->Identity.Father != Parent || FamilyIsRecognised(World, FNpcId(V), Parent))) { Out.AddUnique(FNpcId(V)); }
+			}
+		}
+		ByAge(Out);
+		return Out;
+	};
+	// Une branche : la personne, ou ses enfants a sa place si elle est morte.
+	auto AddBranch = [&](FNpcId Id)
+	{
+		if (FamAlive(World, Id)) { if (!Heirs.Contains(Id)) { Heirs.Add(Id); Weights.Add(1200); } return; }
+		TArray<FNpcId> Alive;
+		for (const FNpcId& G : ChildrenOf(Id, FNpcId())) { if (FamAlive(World, G) && !Heirs.Contains(G)) { Alive.Add(G); } }
+		for (const FNpcId& G : Alive) { Heirs.Add(G); Weights.Add(FMath::Max(1, 1200 / Alive.Num())); }
+	};
+	for (const FNpcId& C : ChildrenOf(Dead, FNpcId())) { AddBranch(C); }
+	if (Heirs.Num() > 0) { return; }
+	const FNpcId Parents[2] = { D->Identity.Father, D->Identity.Mother };
+	for (const FNpcId& P : Parents) { if (FamAlive(World, P)) { Heirs.Add(P); Weights.Add(1200); } }
+	if (Heirs.Num() > 0) { return; }
+	for (const FNpcId& P : Parents) { for (const FNpcId& S : ChildrenOf(P, Dead)) { AddBranch(S); } }
+}
+
+void ShareOut(int64 Pool, const TArray<int32>& Weights, const TArray<int64>& Advances, TArray<int64>& Out)
+{
+	const int32 N = Weights.Num();
+	Out.Init(0, N);
+	if (N == 0 || Pool <= 0) { return; }
+	int64 Sum = 0, All = Pool;
+	for (int32 i = 0; i < N; ++i) { Sum += FMath::Max(0, Weights[i]); All += Advances.IsValidIndex(i) ? FMath::Max<int64>(0, Advances[i]) : 0; }
+	if (Sum <= 0) { Out[0] = Pool; return; }
+	// Rapport : la dot deja recue rejoint le tas, puis se retire de la part de celui qui l'a eue. Jamais sous zero.
+	int64 Wanted = 0;
+	for (int32 i = 0; i < N; ++i)
+	{
+		const int64 Full = All / Sum * Weights[i] + All % Sum * Weights[i] / Sum;
+		Out[i] = FMath::Max<int64>(0, Full - (Advances.IsValidIndex(i) ? Advances[i] : 0));
+		Wanted += Out[i];
+	}
+	int64 Given = 0;
+	for (int64& V : Out) { V = Wanted > 0 ? (Wanted <= Pool ? V : V * Pool / Wanted) : 0; Given += V; }
+	Out[0] += Pool - Given;                                      // l'arrondi va au premier heritier de la coutume
+}
+
+void FamilyOnDeath(FSimWorld& World, FNpcId Dead, uint8 Cause)
+{
+	if (!FamilyOn(World)) { return; }
+	FNpcRecord& D = *World.FindNpc(Dead);
+	const int32 Decade = FamDecade(D.GetAgeYears(World.Now));
+	const bool bAdded = Cause == (uint8)EChronicleType::Illness || (Cause == (uint8)EChronicleType::Childbirth && Decade > 0);
+	if (Cause != (uint8)EChronicleType::Famine) { ++(bAdded ? World.FamilyStats.AddedByDecade : World.FamilyStats.NaturalByDecade)[Decade]; }
+	World.BirthDelays.RemoveAll([Dead](const FSimBirthDelay& X) { return X.Mother == Dead; });
+	const int32 Trade = FamApprenticeAt(World, Dead);
+	if (World.Apprentices.IsValidIndex(Trade) && World.Apprentices[Trade].Npc == Dead) { World.Apprentices.RemoveAt(Trade); }
+	const int32 Care = Algo::LowerBoundBy(World.Carers, Dead.Value, [](const FSimCarer& C) { return C.Npc.Value; });
+	if (World.Carers.IsValidIndex(Care) && World.Carers[Care].Npc == Dead) { World.Carers.RemoveAt(Care); }
+	if (!World.Family.bInheritance) { return; }
+
+	FSimLocation* House = SimStock::Find(World, D.State.Home);
+	if (!House) { return; }
+	const FLocationId HouseId = House->Id;
+	TArray<FNpcId> Heirs;
+	TArray<int32> Weights;
+	HeirsOf(World, Dead, Heirs, Weights);
+
+	// 1) Son argent a lui : partage tout de suite. Il passe par la bourse de la maison, donc rien ne se perd.
+	const int64 Own = FMath::Max<int64>(0, D.State.Money);
+	if (Own > 0)
+	{
+		D.State.Money = 0;
+		House->Money += Own;
+		TArray<int64> Parts;
+		ShareOut(Own, Weights, {}, Parts);
+		for (int32 i = 0; i < Heirs.Num(); ++i) { FamPay(World, *House, Heirs[i], Parts[i]); }
+	}
+
+	// 2) La maison : seulement a la mort de celui qui la menait, et si son conjoint n'y vit plus. La bourse et le grain nourrissent ceux qui restent.
+	const FNpcRecord* Spouse = D.State.Spouse.IsValid() ? World.FindNpc(D.State.Spouse) : nullptr;
+	if (Spouse && IsSimulatedNpc(*Spouse) && Spouse->State.Home == HouseId) { return; }
+	int32 Left = 0;
+	bool bElder = false;
+	TArray<FNpcId> HeirsHere;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.State.Home != HouseId) { continue; }
+		++Left;
+		bElder |= R.Identity.BirthTime < D.Identity.BirthTime;
+	}
+	if (bElder || D.GetAgeYears(World.Now) < 18) { return; }
+	++World.FamilyStats.Inheritances;
+	if (Heirs.Num() == 0) { World.FamilyStats.ToLord += Left == 0 ? 1 : 0; return; }   // maison vide : la halle du seigneur (EmptyDeadHomes)
+
+	// 3) La terre et la maison : un seul. Ceux qui y vivent d'abord ; sinon le premier de la coutume qui n'a pas deja un champ.
+	const EInheritanceCustom Custom = RegionCustom(World);
+	const FSimParcel* Land = FindParcel(World, HouseId);
+	int32 LandHeir = INDEX_NONE;
+	for (int32 i = 0; i < Heirs.Num() && LandHeir == INDEX_NONE; ++i)
+	{
+		const FNpcRecord& H = *World.FindNpc(Heirs[i]);
+		if (H.State.Home == HouseId && H.GetAgeYears(World.Now) >= 14) { LandHeir = i; }
+	}
+	const bool bStays = LandHeir != INDEX_NONE || Left > 0;      // quelqu'un vit encore la : la terre nourrit la maison
+	auto CanTake = [&World](FNpcId Id)
+	{
+		const FNpcRecord& H = *World.FindNpc(Id);
+		return H.GetAgeYears(World.Now) >= 16 && !FindParcel(World, H.State.Home);
+	};
+	if (!bStays && Land) { for (int32 i = 0; i < Heirs.Num() && LandHeir == INDEX_NONE; ++i) { if (CanTake(Heirs[i])) { LandHeir = i; } } }
+
+	// 4) L'argent et le grain en trop. Jamais les semences, ni de quoi manger jusqu'a la moisson pour ceux qui restent.
+	const FHomeFood Food = World.Eco.IsReady() ? CountHomeFood(World, *House) : FHomeFood();
+	const int64 Need = Left > 0 ? (int64)Left * World.Economy.FoodGramsPerDay * DaysToNewGrain(World.Farm, World.Now) / 1000 : 0;
+	const int64 Grain = FMath::Max<int64>(0, Food.TotalFreeKg - Need);
+	const int64 Purse = FMath::Max<int64>(0, House->Money - (int64)Left * World.Economy.StartPursePerMouth);
+	TArray<int32> W = Weights;
+	TArray<int64> AdvMoney, AdvGrain;
+	for (int32 i = 0; i < Heirs.Num(); ++i)
+	{
+		// Phase 10 : c'est ici que les heritiers attaches a l'honneur choisiront de rembourser les dettes d'honneur du mort.
+		if (FamDefied(World, Dead, Heirs[i])) { W[i] /= 2; }
+		if (i == LandHeir && Heirs.Num() > 1) { W[i] = Custom == EInheritanceCustom::EqualShares ? W[i] / 2 : 0; }   // il a la terre : les autres ont plus d'argent
+		const FSimAdvance* A = World.Advances.FindByPredicate([&](const FSimAdvance& X) { return X.Npc == Heirs[i]; });
+		AdvMoney.Add(A ? A->Money : 0);
+		AdvGrain.Add(A ? A->GrainKg : 0);
+	}
+	TArray<int64> Money, Kg;
+	ShareOut(Purse, W, AdvMoney, Money);
+	ShareOut(Grain, W, AdvGrain, Kg);
+	for (int32 i = 0; i < Heirs.Num(); ++i)
+	{
+		const FLocationId To = World.FindNpc(Heirs[i])->State.Home;
+		if (To == HouseId) { continue; }                          // sa part reste dans la maison ou il vit
+		FamPay(World, *SimStock::Find(World, HouseId), Heirs[i], Money[i]);
+		World.FamilyStats.MoneyShared += Money[i];
+		FSimLocation* Dest = SimStock::Find(World, To);
+		for (int32 c = 1; c < (int32)ECrop::Count && Dest && Food.TotalFreeKg > 0; ++c)
+		{
+			World.FamilyStats.GrainShared += SimStock::Move(World, *SimStock::Find(World, HouseId), *Dest, World.Eco.Crop[c], (int32)(Kg[i] * Food.FreeKg[c] / Food.TotalFreeKg));
+		}
+	}
+
+	// 5) Qui se sent lese ? Il compare a une part egale : argent, ambition, moins l'affection et la famille.
+	FNpcId Contester;
+	const int32 First = LandHeir != INDEX_NONE ? LandHeir : 0;
+	for (int32 i = 0; i < Heirs.Num() && Land && Heirs.Num() > 1; ++i)
+	{
+		const FNpcRecord& H = *World.FindNpc(Heirs[i]);
+		const FNpcId Rival = Heirs[First];
+		if (i == First || H.GetAgeYears(World.Now) < 16) { continue; }
+		const int64 LandWorth = (int64)Land->LastHarvest * 2, Mine = Purse > 0 ? Money[i] : 0;
+		const int64 Fair = (Purse + LandWorth) / Heirs.Num();
+		const int32 Wronged = (int32)FMath::Clamp<int64>((Fair - Mine) * 1000 / FMath::Max<int64>(1, Fair), 0, 1000);
+		const int32 Score = Wronged + 4 * (ValueAt(World, H, ESimValue::Money) - 50) + 2 * PersonalityAt(World, H, EPersonalityAxis::Ambition)
+			- 4 * GetOpinion(World, Heirs[i], Rival, World.Now) - 4 * (ValueAt(World, H, ESimValue::Family) - 50);
+		if (Score < World.Family.ContestScore) { continue; }
+		Contester = Heirs[i];
+		++World.FamilyStats.Contested;
+		const FSimTime Long = (FSimTime)World.Family.HeirGrudgeYears * SimTime::Year;
+		bool bWins = false;
+		// La terre part de toute facon : la negociation et l'arbitrage de la phase 3 disent a qui. Si la maison est habitee, elle y reste.
+		if (!bStays && LandHeir != INDEX_NONE && CanTake(Heirs[i]))
+		{
+			bWins = ArbitrateHeirs(World, (int32)(Land - World.Parcels.GetData()), World.FindNpc(Heirs[LandHeir])->State.Home, Heirs[LandHeir], H.State.Home, Heirs[i]);
+		}
+		if (bWins) { MergeOpinion(World, Rival, Heirs[i], EOpinionReason::Inheritance, World.Family.HeirGrudge, FMath::Abs(World.Family.HeirGrudge), Long); LandHeir = i; break; }
+		MergeOpinion(World, Heirs[i], Rival, EOpinionReason::Inheritance, World.Family.HeirGrudge, FMath::Abs(World.Family.HeirGrudge), Long);
+	}
+
+	// 6) Le champ change de maison, avec ses outils, son grain et ses cultures.
+	if (!bStays && LandHeir != INDEX_NONE && Land)
+	{
+		TransferParcel(World, (int32)(Land - World.Parcels.GetData()), World.FindNpc(Heirs[LandHeir])->State.Home, Heirs[LandHeir]);
+		++World.FamilyStats.LandMoved;
+	}
+	FSimInheritance I;
+	I.Dead = Dead;
+	I.LandHeir = LandHeir != INDEX_NONE ? Heirs[LandHeir] : FNpcId();
+	I.Contester = Contester;
+	I.Day = FamToday(World);
+	I.Money = (int32)FMath::Min<int64>(MAX_int32, Purse);
+	I.GrainKg = (int32)Grain;
+	I.Heirs = (uint8)FMath::Min(255, Heirs.Num());
+	I.Custom = (uint8)Custom;
+	World.Inheritances.Add(I);
+	World.Advances.RemoveAll([&World](const FSimAdvance& A) { const FNpcRecord* R = World.FindNpc(A.Npc); return !R || !R->State.bAlive; });
+}
+
+// =====================================================================
+//  Verification, debug, sauvegarde
+// =====================================================================
+bool ValidateFamily(const FSimWorld& World, FString& OutError)
+{
+	for (int32 i = 1; i < World.Apprentices.Num(); ++i)
+	{
+		if (World.Apprentices[i - 1].Npc.Value >= World.Apprentices[i].Npc.Value) { OutError = TEXT("Apprentis mal tries"); return false; }
+	}
+	for (int32 i = 1; i < World.Carers.Num(); ++i)
+	{
+		if (World.Carers[i - 1].Npc.Value >= World.Carers[i].Npc.Value) { OutError = TEXT("Gardiens mal tries"); return false; }
+	}
+	for (const FSimApprentice& A : World.Apprentices)
+	{
+		if (!World.FindNpc(A.Npc) || !World.Jobs.IsValidIndex((int32)A.Job - 1)) { OutError = FString::Printf(TEXT("Apprenti %u : inconnu ou sans metier"), A.Npc.Value); return false; }
+	}
+	return true;
+}
+
+FString DescribeFamily(const FSimWorld& World)
+{
+	static const TCHAR* const Customs[] = { TEXT("parts egales"), TEXT("aine d'abord"), TEXT("dernier-ne d'abord") };
+	const FFamilyStats& S = World.FamilyStats;
+	FString Text = FString::Printf(TEXT("Famille : naissances repoussees %d, annulees %d ; meres mortes en couches %d, nouveau-nes %d ; morts naturelles evitees %d\n"),
+		S.Delayed, S.Cancelled, S.MothersDead, S.NewbornDead, S.Spared);
+	Text += TEXT("  Morts naturelles / nouvelles par decennie d'age :");
+	for (int32 d = 0; d < 11; ++d) { Text += FString::Printf(TEXT(" %d/%d"), S.NaturalByDecade[d], S.AddedByDecade[d]); }
+	Text += FString::Printf(TEXT("\n  Garde (jours) : vieux %lld, aines %lld, voisins amis %lld, parents %lld ; parties de jeu %d\n"),
+		(long long)S.CareByElder, (long long)S.CareBySibling, (long long)S.CareByFriend, (long long)S.CareByParent, S.Played);
+	Text += FString::Printf(TEXT("  Metier a 14 ans : %d choix, %d changements (%d pour cent), %d passionnes, %d refus de maitre\n"),
+		S.Decided, S.Changed, S.Decided > 0 ? S.Changed * 100 / S.Decided : 0, S.Passionate, S.Refused);
+	Text += FString::Printf(TEXT("  Orphelins %d, accueillis %d ; heritages %d (%s), dont %d au seigneur, %d contestes, %d champs transmis ; %lld deniers et %lld kg partages"),
+		S.Orphans, S.Adopted, S.Inheritances, Customs[(int32)RegionCustom(World)], S.ToLord, S.Contested, S.LandMoved, (long long)S.MoneyShared, (long long)S.GrainShared);
+	return Text;
+}
+
+FString FormatFamilySheet(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R) { return FString(); }
+	FString Text = TEXT("  Famille :");
+	if (const FSimCarer* C = FamCarer(World, Id)) { Text += FString::Printf(TEXT(" garde les petits de la maison %u ;"), C->Home.Value); }
+	if (const FSimApprentice* A = FindApprentice(World, Id))
+	{
+		const FSimJobDef* Job = World.Jobs.IsValidIndex((int32)A->Job - 1) ? &World.Jobs[(int32)A->Job - 1] : nullptr;
+		Text += FString::Printf(TEXT(" apprend %s aupres de %u depuis le jour %d%s%s ;"), Job ? *Job->Name : TEXT("?"), A->Master.Value, A->SinceDay,
+			(A->Flags & ApprenticeFlag::Changed) ? TEXT(", il a change de voie") : TEXT(""), (A->Flags & ApprenticeFlag::Passion) ? TEXT(", c'est un passionne") : TEXT(""));
+	}
+	if (const FSimFiliation* F = FamFiliation(World, Id)) { Text += F->LegalFather.IsValid() ? TEXT(" ne hors mariage, reconnu ;") : TEXT(" non reconnu par son pere ;"); }
+	Text += FString::Printf(TEXT(" rendement %d pour mille"), FamilyWorkPerMille(World, *R));
+	for (const FSimInheritance& I : World.Inheritances)
+	{
+		if (I.LandHeir != Id && I.Dead != Id && I.Contester != Id) { continue; }
+		Text += FString::Printf(TEXT("\n    Heritage de %u, jour %d : %d heritiers, %d deniers, %d kg%s%s"), I.Dead.Value, I.Day, (int32)I.Heirs, I.Money, I.GrainKg,
+			I.LandHeir.IsValid() ? *FString::Printf(TEXT(", la terre a %u"), I.LandHeir.Value) : TEXT(""), I.Contester.IsValid() ? *FString::Printf(TEXT(", conteste par %u"), I.Contester.Value) : TEXT(""));
+	}
+	return Text;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimBirthDelay& D) { Ar << D.Mother; Ar << D.Count; return Ar; }
+FArchive& operator<<(FArchive& Ar, FSimFiliation& F) { Ar << F.Child; Ar << F.LegalFather; Ar << F.Flags; return Ar; }
+FArchive& operator<<(FArchive& Ar, FSimCarer& C) { Ar << C.Npc; Ar << C.Home; return Ar; }
+FArchive& operator<<(FArchive& Ar, FSimApprentice& A) { Ar << A.Npc; Ar << A.Master; Ar << A.SinceDay; Ar << A.Job; Ar << A.Flags; return Ar; }
+FArchive& operator<<(FArchive& Ar, FSimInheritance& I)
+{
+	Ar << I.Dead; Ar << I.LandHeir; Ar << I.Contester; Ar << I.Day; Ar << I.Money; Ar << I.GrainKg; Ar << I.Heirs; Ar << I.Custom;
+	return Ar;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

De 7 à 11 ans, on ne peut que glaner. La vue du champ lit le même rendement que la simulation, sinon l'affichage avance trop vite.

```diff
--- avant
+++ apres
@@ -220,9 +220,10 @@
 		const int32 Day = FarmDayOfYear(World.Now);
 		const FSimLocation* const Where[3] = { Place, Owner, bOwner ? nullptr : Mine };
+		const bool bLight = R.GetAgeYears(World.Now) < Rules.MinWorkAge;   // phase 8 : de 7 a 11 ans, glaner seulement
 
 		auto Consider = [&](int32 Sole, EFarmStep Step, int32 DaysLeft, int32 Fixed)
 		{
 			const FRecipeIndex Recipe = World.Eco.FarmRecipe[(int32)Step];
-			if (!Recipe.IsValid()) { return; }
+			if (!Recipe.IsValid() || (bLight && Step != EFarmStep::Glean)) { return; }
 			const int32 Left = FarmMinutesLeft(Rules, P, Sole, Step, FarmSpeed(World, Recipe, Where));
 			const int32 Session = World.Catalog->Recipe(Recipe).DurationMinutes;
@@ -421,5 +422,5 @@
 	const int64 Full = FMath::Max<int64>(1, (int64)SoleAreaM2(Parcel, Sole) * World.Farm.Steps[(int32)Step].MinutesPerHectare / 10000);
 	// ApplyFarmWork : Part (pour mille) = Minutes x Vitesse / Full. Ici en millioniemes : mille fois plus fin.
-	return (int32)FMath::Min<int64>((int64)FarmSpeed(World, Recipe, Look) * 1000 / Full, MAX_int32);
+	return (int32)FMath::Min<int64>((int64)FarmSpeed(World, Recipe, Look) * FamilyWorkPerMille(World, Record) / Full, MAX_int32);   // phase 8 : age, garde, maladie
 }
 
@@ -449,5 +450,6 @@
 	FFarmPick Best;
 	const FSimLocation* Home = FindLocation(World, Record.State.Home);
-	if (!World.Eco.IsReady() || !Home || World.Parcels.Num() == 0 || !FarmCanWork(World, Record, World.Farm.MinWorkAge)) { return Best; }
+	if (!World.Eco.IsReady() || !Home || World.Parcels.Num() == 0
+		|| (!FarmCanWork(World, Record, World.Farm.MinWorkAge) && !IsLightWorker(World, Record))) { return Best; }
 
 	// Chez soi : tout le foyer, quel que soit son metier.
@@ -712,4 +714,6 @@
 	ServicesVillageDay(World);                                 // phase 8 : demandes d'aide, dons de nourriture
 	CoupleVillageDay(World);                                   // phase 8 : disputes ; le premier du mois, demandes et noces
+	FamilyVillageDay(World);                                   // phase 8 : orphelins, gardiens du jour
+	HealthVillageDay(World);                                   // phase 8 : contagion a la maison, voyageurs malades
 	EmptyDeadHomes(World);
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHealth.cpp` (nouveau fichier)

Les maladies, la contagion, les soins, la mort ou la guérison.

```diff
--- avant
+++ apres
@@ -0,0 +1,486 @@
+#include "Sim/SimHealth.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimUtility.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimCouple.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimCalendar.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+
+// Phase 8B : maladies et soins. Noms prefixes "Hea" : uniques dans le build unity.
+namespace
+{
+	int32 HeaToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 HeaMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }
+
+	// Un tirage a cle : la meme question le meme jour donne toujours la meme reponse.
+	int32 HeaDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Health), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	int32 HeaLowerBound(const FSimWorld& World, FNpcId Id)
+	{
+		return Algo::LowerBoundBy(World.Illnesses, Id.Value, [](const FSimIllness& I) { return I.Npc.Value; });
+	}
+
+	int32 HeaIndex(const FSimWorld& World, FNpcId Id)
+	{
+		const int32 At = HeaLowerBound(World, Id);
+		return World.Illnesses.IsValidIndex(At) && World.Illnesses[At].Npc == Id ? At : INDEX_NONE;
+	}
+
+	uint64 HeaImmuneKey(const FSimImmunity& I) { return ((uint64)I.Npc.Value << 8) | I.Disease; }
+
+	void HeaImmunise(FSimWorld& World, FNpcId Id, int32 Disease, int32 Days)
+	{
+		if (Days == 0) { return; }
+		FSimImmunity New;
+		New.Npc = Id;
+		New.Disease = (uint8)Disease;
+		New.UntilDay = Days < 0 ? MAX_int32 : HeaToday(World) + Days;
+		const int32 At = Algo::LowerBoundBy(World.Immunities, HeaImmuneKey(New), HeaImmuneKey);
+		if (World.Immunities.IsValidIndex(At) && HeaImmuneKey(World.Immunities[At]) == HeaImmuneKey(New)) { World.Immunities[At].UntilDay = New.UntilDay; }
+		else { World.Immunities.Insert(New, At); }
+	}
+
+	bool HeaVisible(const FSimWorld& World, const FSimIllness& I)
+	{
+		return HeaMinute(World) >= I.StartMinute + World.Health.Diseases[I.Disease].IncubationDays * 24 * 60;
+	}
+
+	bool HeaInSeason(const FDiseaseDef& D, int32 Day)
+	{
+		return D.SeasonFirstDay <= D.SeasonLastDay ? Day >= D.SeasonFirstDay && Day <= D.SeasonLastDay : Day >= D.SeasonFirstDay || Day <= D.SeasonLastDay;
+	}
+
+	int32 HeaSeasonDays(const FDiseaseDef& D)
+	{
+		const int32 N = D.SeasonLastDay - D.SeasonFirstDay + 1;
+		return FMath::Max(1, N > 0 ? N : N + SimCalendar::DaysPerYear);
+	}
+
+	bool HeaIsKin(const FNpcRecord& A, const FNpcRecord& B)
+	{
+		const FNpcId IA = A.Identity.Id, IB = B.Identity.Id;
+		return A.Identity.Father == IB || A.Identity.Mother == IB || B.Identity.Father == IA || B.Identity.Mother == IA || A.State.Spouse == IB
+			|| (A.Identity.Mother.IsValid() && A.Identity.Mother == B.Identity.Mother) || (A.Identity.Father.IsValid() && A.Identity.Father == B.Identity.Father);
+	}
+
+	void HeaExpose(FSimWorld& World, FNpcId Healthy, FNpcId Sick, uint64 Use, bool bHome, int32 Scale)
+	{
+		const FSimIllness* I = FindIllness(World, Sick);
+		if (!I || FindIllness(World, Healthy) || !HeaVisible(World, *I)) { return; }   // [P] contagieux quand la maladie se voit
+		const int32 Disease = I->Disease;
+		const FDiseaseDef& D = World.Health.Diseases[Disease];
+		if (!HeaInSeason(D, SimCalendar::ToDate(World.Now).DayOfYear)) { return; }   // la dysenterie s'arrete avec l'ete, la grippe avec l'hiver
+		const int32 Chance = (bHome ? D.HomePerMille : D.MeetPerMille) * Scale / 1000;
+		if (HeaDraw(World, Use, SimSeed::Combine(Healthy.Value, Sick.Value), (uint64)HeaToday(World)) < Chance) { CatchDisease(World, Healthy, Disease, Sick); }
+	}
+}
+
+FHealthRules::FHealthRules()
+{
+	auto Add = [this](const TCHAR* Name, int32 Incubation, int32 Duration, int32 Home, int32 Meet, int32 Child, int32 Adult, int32 Immunity, int32 Arrival, int32 First, int32 Last)
+	{
+		FDiseaseDef D;
+		D.Name = Name;
+		D.IncubationDays = Incubation;
+		D.DurationDays = Duration;
+		D.HomePerMille = Home;
+		D.MeetPerMille = Meet;
+		D.LethalChildPerMille = Child;
+		D.LethalAdultPerMille = Adult;
+		D.bLethalityByAge = Child != Adult;
+		D.ImmunityDays = Immunity;
+		D.ArrivalEveryDays = Arrival;
+		D.SeasonFirstDay = First;
+		D.SeasonLastDay = Last;
+		Diseases.Add(D);
+	};
+	const int32 Year = SimCalendar::DaysPerYear;
+	Add(TEXT("grippe"),     2,  6,  80, 40,  10,  10, Year, Year,      335, 59);
+	Add(TEXT("dysenterie"), 2, 10,  40, 20,  80,  80, 0,    2 * Year,  213, 273);
+	Add(TEXT("variole"),   12, 18, 120, 80, 100, 300, -1,   10 * Year, 0,   Year - 1);
+	Add(TEXT("peste"),      4,  8,  60, 25, 600, 600, -1,   43 * Year, 152, 334);
+	Diseases.Last().bPlague = true;
+}
+
+bool HealthOn(const FSimWorld& World) { return World.Health.bEnabled && World.bDailyLifeEnabled; }
+
+const FSimIllness* FindIllness(const FSimWorld& World, FNpcId Id)
+{
+	const int32 At = World.Illnesses.Num() > 0 ? HeaIndex(World, Id) : INDEX_NONE;
+	return At != INDEX_NONE ? &World.Illnesses[At] : nullptr;
+}
+
+const FSimIllness* FindVisibleIllness(const FSimWorld& World, FNpcId Id)
+{
+	const FSimIllness* I = FindIllness(World, Id);
+	return I && HeaVisible(World, *I) ? I : nullptr;
+}
+
+bool IsImmune(const FSimWorld& World, FNpcId Id, int32 Disease)
+{
+	const uint64 Key = ((uint64)Id.Value << 8) | (uint64)Disease;
+	const int32 At = Algo::LowerBoundBy(World.Immunities, Key, HeaImmuneKey);
+	return World.Immunities.IsValidIndex(At) && HeaImmuneKey(World.Immunities[At]) == Key && World.Immunities[At].UntilDay > HeaToday(World);
+}
+
+bool CatchDisease(FSimWorld& World, FNpcId Id, int32 Disease, FNpcId From)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!HealthOn(World) || !World.Health.Diseases.IsValidIndex(Disease) || !R || !IsSimulatedNpc(*R) || IsImmune(World, Id, Disease)) { return false; }
+	const FDiseaseDef& D = World.Health.Diseases[Disease];
+	const int32 Old = HeaIndex(World, Id);
+	if (Old != INDEX_NONE)
+	{
+		// Une seule a la fois : la plus meurtriere gagne. L'ancien IllnessEnd ne reconnaitra plus sa date.
+		if (World.Health.Diseases[World.Illnesses[Old].Disease].LethalAdultPerMille >= D.LethalAdultPerMille) { return false; }
+		World.Illnesses.RemoveAt(Old);
+	}
+	const int32 Draw = HeaDraw(World, 1, Id.Value, (uint64)HeaMinute(World));
+	FSimIllness I;
+	I.Npc = Id;
+	I.Disease = (uint8)Disease;
+	// Plus une maladie tue, plus elle couche de monde.
+	const int32 Grave = 100 + D.LethalAdultPerMille / 2;
+	I.Severity = (uint8)(Draw < Grave ? EIllnessSeverity::Grave : Draw < Grave + 350 ? EIllnessSeverity::Strong : EIllnessSeverity::Light);
+	I.StartMinute = HeaMinute(World);
+	I.EndMinute = I.StartMinute + (D.IncubationDays + D.DurationDays) * 24 * 60;
+	World.Illnesses.Insert(I, HeaLowerBound(World, Id));
+	ScheduleEvent(World, (FSimTime)I.EndMinute * 60, ESimEventType::IllnessEnd, Id);
+	World.HealthStats.Infections.Add({ Id, From, HeaMinute(World), Disease });
+	for (int32 k = World.HealthStats.Outbreaks.Num() - 1; k >= 0; --k)
+	{
+		if (World.HealthStats.Outbreaks[k].Disease == Disease) { ++World.HealthStats.Outbreaks[k].Cases; break; }
+	}
+	return true;
+}
+
+int32 IllnessLethality(const FHealthRules& Rules, const FDiseaseDef& Def, int32 AgeYears, bool bHungry, int32 CareHours, int32 NeedHours)
+{
+	int64 L = AgeYears < 15 ? Def.LethalChildPerMille : Def.LethalAdultPerMille;
+	if (!Def.bLethalityByAge && (AgeYears < 5 || AgeYears > 60)) { L = L * Rules.FrailPerMille / 1000; }
+	if (bHungry) { L = L * Rules.HungryPerMille / 1000; }
+	const int64 Need = FMath::Max(1, NeedHours);
+	const int64 Got = FMath::Clamp<int64>(CareHours, 0, Need);
+	L = L * (1000 - (1000 - Rules.CaredPerMille) * Got / Need) / 1000;   // un soin partiel compte en ligne droite
+	return (int32)FMath::Clamp<int64>(L, 0, Rules.LethalMaxPerMille);
+}
+
+int32 HealthWorkPerMille(const FSimWorld& World, FNpcId Id)
+{
+	const FSimIllness* I = FindVisibleIllness(World, Id);
+	return I ? World.Health.WorkPerMille[FMath::Min<int32>(I->Severity, 2)] : 1000;
+}
+
+bool HealthAvoids(FSimWorld& World, FNpcId A, FNpcId B)
+{
+	if (World.Illnesses.Num() == 0 || (!FindVisibleIllness(World, A) && !FindVisibleIllness(World, B))) { return false; }
+	const FNpcRecord* RA = World.FindNpc(A);
+	const FNpcRecord* RB = World.FindNpc(B);
+	if (!RA || !RB || HeaIsKin(*RA, *RB)) { return false; }      // on n'evite pas les siens
+	if (HeaDraw(World, 2, SimSeed::Combine(A.Value, B.Value), (uint64)HeaToday(World)) >= World.Health.AvoidPerMille) { return false; }
+	++World.HealthStats.Avoided;
+	return true;
+}
+
+void HealthOnEncounter(FSimWorld& World, FNpcId A, FNpcId B)
+{
+	if (World.Illnesses.Num() == 0) { return; }
+	HeaExpose(World, A, B, 3, false, 1000);
+	HeaExpose(World, B, A, 3, false, 1000);
+}
+
+bool IsSickHome(const FSimWorld& World, FLocationId Home)
+{
+	for (const FSimIllness& I : World.Illnesses)                 // la liste des malades : vide presque toujours
+	{
+		const FNpcRecord* R = World.FindNpc(I.Npc);
+		if (R && R->State.Home == Home && HeaVisible(World, I)) { return true; }
+	}
+	return false;
+}
+
+void HealthVillageDay(FSimWorld& World)
+{
+	if (!HealthOn(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Health);
+	const int32 Today = HeaToday(World);
+	const int32 DayOfYear = SimCalendar::ToDate(World.Now).DayOfYear;
+
+	// 1) A la maison. Les malades d'hier soir seulement : une chaine ne traverse pas la maison en une nuit.
+	if (World.Illnesses.Num() > 0)
+	{
+		const TArray<FSimIllness> Sick = World.Illnesses;
+		TMap<uint32, TArray<FNpcId>> Homes;                       // rempli dans l'ordre de Population, lu par cle
+		for (const FSimIllness& I : Sick) { if (const FNpcRecord* R = World.FindNpc(I.Npc)) { Homes.FindOrAdd(R->State.Home.Value); } }
+		for (const FNpcRecord& R : World.Population)
+		{
+			TArray<FNpcId>* List = IsSimulatedNpc(R) ? Homes.Find(R.State.Home.Value) : nullptr;
+			if (List) { List->Add(R.Identity.Id); }
+		}
+		for (const FSimIllness& I : Sick)
+		{
+			const FNpcRecord* R = World.FindNpc(I.Npc);
+			const TArray<FNpcId>* List = R ? Homes.Find(R->State.Home.Value) : nullptr;
+			if (!List) { continue; }
+			for (const FNpcId& Other : *List) { if (Other != I.Npc) { HeaExpose(World, Other, I.Npc, 4, true, 1000); } }
+		}
+		for (FSimIllness& I : World.Illnesses) { I.CareToday = 0; }
+	}
+
+	// 2) Un voyageur l'apporte : la meme chance chaque jour de sa saison.
+	for (int32 d = 0; d < World.Health.Diseases.Num() && World.Population.Num() > 0; ++d)
+	{
+		const FDiseaseDef& D = World.Health.Diseases[d];
+		if (D.ArrivalEveryDays <= 0 || (D.bPlague && !World.Health.bPlagueArrives) || !HeaInSeason(D, DayOfYear)) { continue; }
+		const int32 Days = (int32)((int64)D.ArrivalEveryDays * HeaSeasonDays(D) / SimCalendar::DaysPerYear);
+		if (HeaDraw(World, 5, (uint64)d, (uint64)Today, FMath::Max(1, Days) - 1) != 0) { continue; }
+		// Le premier malade : un adulte au hasard, vingt essais au plus.
+		for (int32 Try = 0; Try < 20; ++Try)
+		{
+			const FNpcRecord& R = World.Population[HeaDraw(World, 6 + Try, (uint64)d, (uint64)Today, World.Population.Num() - 1)];
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 14 || IsImmune(World, R.Identity.Id, d) || FindIllness(World, R.Identity.Id)) { continue; }
+			FSimOutbreak O;
+			O.Disease = d;
+			O.Day = Today;
+			World.HealthStats.Outbreaks.Add(O);
+			CatchDisease(World, R.Identity.Id, d);
+			break;
+		}
+	}
+	if (DayOfYear == 0) { World.Immunities.RemoveAll([Today](const FSimImmunity& I) { return I.UntilDay <= Today; }); }
+}
+
+void HealthOnDailyLifeEnabled(FSimWorld& World)
+{
+	if (!HealthOn(World)) { return; }
+	// Une maladie qui immunise a vie a deja circule parmi les plus de 15 ans, sauf la peste.
+	for (int32 d = 0; d < World.Health.Diseases.Num(); ++d)
+	{
+		const FDiseaseDef& D = World.Health.Diseases[d];
+		if (D.ImmunityDays >= 0 || D.bPlague) { continue; }
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 15 && HeaDraw(World, 30, R.Identity.Id.Value, (uint64)d) < World.Health.StartImmunePerMille)
+			{
+				HeaImmunise(World, R.Identity.Id, d, -1);
+			}
+		}
+	}
+}
+
+void ExecuteIllnessEnd(FSimWorld& World, FNpcId Id)
+{
+	const int32 At = HeaIndex(World, Id);
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (At == INDEX_NONE || !R || !IsSimulatedNpc(*R) || World.Illnesses[At].EndMinute != HeaMinute(World)) { return; }   // elle a change : ce n'est plus la bonne fin
+	const FSimIllness I = World.Illnesses[At];
+	const FDiseaseDef& D = World.Health.Diseases[I.Disease];
+	const int32 L = IllnessLethality(World.Health, D, R->GetAgeYears(World.Now), R->State.HungryDays > 0, I.CareHours, D.DurationDays * World.Health.CareHoursPerDay);
+	if (HeaDraw(World, 31, Id.Value, (uint64)I.StartMinute) < L)
+	{
+		for (int32 k = World.HealthStats.Outbreaks.Num() - 1; k >= 0; --k)
+		{
+			if (World.HealthStats.Outbreaks[k].Disease == I.Disease) { ++World.HealthStats.Outbreaks[k].Deaths; break; }
+		}
+		KillNpc(World, Id, EChronicleType::Illness);              // retire la ligne (HealthOnDeath)
+		return;
+	}
+	World.Illnesses.RemoveAt(At);
+	HeaImmunise(World, Id, I.Disease, D.ImmunityDays);
+}
+
+void HealthOnDeath(FSimWorld& World, FNpcId Id)
+{
+	const int32 At = HeaIndex(World, Id);
+	if (At != INDEX_NONE) { World.Illnesses.RemoveAt(At); }
+	World.Immunities.RemoveAll([Id](const FSimImmunity& I) { return I.Npc == Id; });
+}
+
+void AddHealthOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
+{
+	using namespace SimUtility;
+	if (World.Illnesses.Num() == 0 || !HealthOn(World)) { return; }
+	const FHealthRules& H = World.Health;
+	// Grave : au lit. Manger et dormir restent possibles.
+	if (const FSimIllness* Mine = FindVisibleIllness(World, R.Identity.Id); Mine && Mine->Severity == (uint8)EIllnessSeverity::Grave)
+	{
+		Options.RemoveAll([](const FActivityOption& O)
+		{
+			return O.Option != EActivityOption::Eat && O.Option != EActivityOption::Sleep && O.Option != EActivityOption::Idle && O.Option != EActivityOption::Collapse;
+		});
+		return;
+	}
+	if (R.GetAgeYears(World.Now) < 12) { return; }
+	const FSimLocation* Home = FindLocation(World, R.State.Home);
+	if (!Home) { return; }
+	const int32 N = World.Illnesses.Num();
+	const int32 Start = (int32)(SimSeed::Combine(R.Identity.Id.Value, (uint64)HeaToday(World)) % (uint64)N);
+	int32 BestPull = 0;
+	FLocationId Where;
+	for (int32 k = 0; k < FMath::Min(N, H.CareMaxReads); ++k)
+	{
+		const FSimIllness& I = World.Illnesses[(Start + k) % N];
+		const FNpcRecord* S = World.FindNpc(I.Npc);
+		if (!S || I.Npc == R.Identity.Id || I.CareToday >= H.CareHoursPerDay || !HeaVisible(World, I) || I.Severity == (uint8)EIllnessSeverity::Light) { continue; }
+		const FSimLocation* At = FindLocation(World, S->State.Home);
+		const int32 Opinion = GetOpinion(World, R.Identity.Id, I.Npc, World.Now);
+		if (!At || Opinion <= 0) { continue; }
+		// Aucun ordre « famille, puis voisins » : l'opinion et la distance suffisent.
+		const FIntVector D = At->PositionMeters - Home->PositionMeters;
+		const int32 Meters = FMath::Abs(D.X) + FMath::Abs(D.Y);
+		int64 Pull = FMath::Min(One, Opinion * H.CarePerOpinion);
+		if (I.Severity == (uint8)EIllnessSeverity::Strong) { Pull = Pull * 700 / 1000; }
+		Pull = Pull * H.CareDistanceMeters / (H.CareDistanceMeters + Meters);
+		if (Pull > BestPull) { BestPull = (int32)Pull; Where = S->State.Home; }
+	}
+	if (!Where.IsValid()) { return; }
+	const int32 Values = ValueAt(World, R, ESimValue::Family) + ValueAt(World, R, ESimValue::Faith) - 100;   // -100..100
+	const int32 Fear = EmotionLevel(World, R, EEmotion::Fear);
+	const int32 C[] = { BestPull, InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)), FMath::Max(300, Daylight(World.Now)) };
+	FActivityOption& O = Options.AddDefaulted_GetRef();
+	O.Option = EActivityOption::Care;
+	O.Choice.Type = ENpcActivity::Care;
+	O.Choice.Location = Where;
+	O.Choice.DurationMinutes = H.CareMinutes;
+	O.Score = (int32)((int64)Combine(C, UE_ARRAY_COUNT(C)) * (One + 3 * Values) / One * (One - FMath::Clamp(Fear, 0, One) / 2) / One);
+	O.AddTerm(EScoreTerm::Bond, C[0]);
+	O.AddTerm(EScoreTerm::Fatigue, C[1]);
+	O.AddTerm(EScoreTerm::Emotion, One - FMath::Clamp(Fear, 0, One) / 2);
+}
+
+// Le malade de cette maison qu'il vient veiller. bFree : seulement ceux a qui personne n'a promis sa veille aujourd'hui.
+static int32 HeaPatientAt(const FSimWorld& World, FNpcId Carer, FLocationId Where, bool bFree)
+{
+	int32 Best = INDEX_NONE;
+	for (int32 k = 0; k < World.Illnesses.Num(); ++k)
+	{
+		const FSimIllness& I = World.Illnesses[k];
+		const FNpcRecord* S = World.FindNpc(I.Npc);
+		if (!S || S->State.Home != Where || I.Npc == Carer || !HeaVisible(World, I) || (bFree && I.CareToday >= World.Health.CareHoursPerDay)) { continue; }
+		if (Best == INDEX_NONE || I.Severity > World.Illnesses[Best].Severity) { Best = k; }
+	}
+	return Best;
+}
+
+void HealthCareStart(FSimWorld& World, FNpcId Carer, FLocationId Where)
+{
+	const int32 At = HeaPatientAt(World, Carer, Where, true);
+	if (At != INDEX_NONE) { World.Illnesses[At].CareToday = (uint8)FMath::Min(24, World.Illnesses[At].CareToday + FMath::Max(1, World.Health.CareMinutes / 60)); }
+}
+
+bool HealthCareEnd(FSimWorld& World, FNpcId Carer, FLocationId Where)
+{
+	const FNpcRecord* C = World.FindNpc(Carer);
+	if (!C || !HealthOn(World)) { return false; }
+	// Le plus mal en point de la maison ; a egalite, le plus petit Id (ordre de la liste).
+	const int32 Best = HeaPatientAt(World, Carer, Where, false);
+	if (Best == INDEX_NONE) { return false; }                    // gueri ou mort entre-temps
+	const int32 Hours = FMath::Max(1, World.Health.CareMinutes / 60);
+	FSimIllness& I = World.Illnesses[Best];
+	const FNpcId Patient = I.Npc;
+
+	// Un repas porte au malade : chez lui, sinon apporte de chez le soignant. Sans repas, la veille compte moitie.
+	FNpcRecord* S = World.FindNpc(Patient);
+	FNpcNeed& Hunger = S->Needs[(int32)ENeed::Hunger];
+	bool bFed = Hunger.ValueAt(World.Now) < World.DailyLife.HungerPerPortion;
+	const FLocationId Larders[2] = { Where, C->State.Home };
+	for (const FLocationId& L : Larders)
+	{
+		FSimLocation* Larder = bFed ? nullptr : SimStock::Find(World, L);
+		for (const FGoodIndex Food : World.Eco.Foods)
+		{
+			if (bFed || !Larder || SimStock::Consume(World, *Larder, Food, 1) == 0) { continue; }
+			Hunger.SetValue(Hunger.ValueAt(World.Now) - World.DailyLife.HungerPerPortion, World.Now);
+			S->State.HungryDays = S->State.HungryDays > 0 ? S->State.HungryDays - 1 : 0;
+			bFed = true;
+		}
+	}
+	{ World.Illnesses[Best].CareHours = (uint8)FMath::Min(255, World.Illnesses[Best].CareHours + (bFed ? Hours : Hours / 2)); }
+
+	++World.HealthStats.CareGiven;
+	World.HealthStats.CareByKin += HeaIsKin(*C, *S) ? 1 : 0;
+	World.HealthStats.CareByFriend += !HeaIsKin(*C, *S) && AreFriends(World, Carer, Patient) ? 1 : 0;
+	World.HealthStats.CareByHousemate += C->State.Home == S->State.Home ? 1 : 0;
+	const bool bGuest = C->State.Home != S->State.Home;
+	AddService(World, Patient, Carer, EServiceKind::Care, 10);
+	// Une visite de deux heures est une rencontre. Au taux « meme maison », les parents qui soignent portaient la peste de maison
+	// en maison : 32 % de morts dans un cas sur dix, meme avec 6 pour mille par rencontre. Ceux de la maison sont deja exposes la nuit.
+	if (bGuest) { HeaExpose(World, Carer, Patient, 32, false, 1000); }
+	return true;
+}
+
+bool ValidateHealth(const FSimWorld& World, FString& OutError)
+{
+	for (int32 k = 0; k < World.Illnesses.Num(); ++k)
+	{
+		const FSimIllness& I = World.Illnesses[k];
+		const FNpcRecord* R = World.FindNpc(I.Npc);
+		if (!R || !IsSimulatedNpc(*R) || !World.Health.Diseases.IsValidIndex(I.Disease) || I.Severity > 2 || I.EndMinute < HeaMinute(World)
+			|| (k > 0 && World.Illnesses[k - 1].Npc.Value >= I.Npc.Value))
+		{
+			OutError = FString::Printf(TEXT("Malade %u : mort, inconnu, en retard ou mal trie"), I.Npc.Value);
+			return false;
+		}
+	}
+	for (int32 k = 1; k < World.Immunities.Num(); ++k)
+	{
+		if (HeaImmuneKey(World.Immunities[k - 1]) >= HeaImmuneKey(World.Immunities[k])) { OutError = TEXT("Immunites mal triees"); return false; }
+	}
+	return true;
+}
+
+FString DescribeHealth(const FSimWorld& World)
+{
+	const FHealthStats& S = World.HealthStats;
+	FString Text = FString::Printf(TEXT("Sante : %d malades, %d immunites en memoire ; soins %lld, dont %lld par la famille, %lld par des amis et %lld sous le meme toit ; %lld rencontres evitees"),
+		World.Illnesses.Num(), World.Immunities.Num(), (long long)S.CareGiven, (long long)S.CareByKin, (long long)S.CareByFriend, (long long)S.CareByHousemate, (long long)S.Avoided);
+	for (int32 d = 0; d < World.Health.Diseases.Num(); ++d)
+	{
+		int32 Arrivals = 0, Cases = 0, Deaths = 0, Worst = 0;
+		for (const FSimOutbreak& O : S.Outbreaks)
+		{
+			if (O.Disease != d) { continue; }
+			++Arrivals;
+			Cases += O.Cases;
+			Deaths += O.Deaths;
+			Worst = FMath::Max(Worst, O.Deaths);
+		}
+		Text += FString::Printf(TEXT("\n  %s : %d arrivees, %d malades, %d morts (pire arrivee : %d)"), World.Health.Diseases[d].Name, Arrivals, Cases, Deaths, Worst);
+	}
+	return Text;
+}
+
+FString FormatHealthSheet(const FSimWorld& World, FNpcId Id)
+{
+	static const TCHAR* const Severity[] = { TEXT("legere"), TEXT("forte"), TEXT("grave") };
+	FString Text = TEXT("  Sante : ");
+	if (const FSimIllness* I = FindIllness(World, Id))
+	{
+		Text += FString::Printf(TEXT("%s, %s%s, encore %d jours, %d heures de soins"), World.Health.Diseases[I->Disease].Name, Severity[FMath::Min<int32>(I->Severity, 2)],
+			HeaVisible(World, *I) ? TEXT("") : TEXT(" (en incubation, personne ne le sait)"), (I->EndMinute - HeaMinute(World)) / (24 * 60), (int32)I->CareHours);
+	}
+	else { Text += TEXT("bonne"); }
+	for (int32 d = 0; d < World.Health.Diseases.Num(); ++d) { if (IsImmune(World, Id, d)) { Text += FString::Printf(TEXT(" ; immunise : %s"), World.Health.Diseases[d].Name); } }
+	return Text;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimIllness& I)
+{
+	Ar << I.Npc; Ar << I.Disease; Ar << I.Severity; Ar << I.CareHours; Ar << I.CareToday; Ar << I.StartMinute; Ar << I.EndMinute;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimImmunity& I)
+{
+	Ar << I.Npc; Ar << I.Disease; Ar << I.UntilDay;
+	return Ar;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp` (modifié)

Les noms des deux options.

```diff
--- avant
+++ apres
@@ -380,5 +380,5 @@
 	static const TCHAR* Names[] = { TEXT("Atelier"), TEXT("Champ"), TEXT("Aider"), TEXT("Cuisiner"), TEXT("Porter"), TEXT("Dormir"),
 		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir"), TEXT("Cimetiere"), TEXT("Boire"), TEXT("Dispute"),
-		TEXT("Fuguer"), TEXT("Effondre") };
+		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EActivityOption::Count, "un nom par option");
 	return (int32)Option < (int32)EActivityOption::Count ? Names[(int32)Option] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp` (modifié)

La fiche montre la famille et la santé.

```diff
--- avant
+++ apres
@@ -164,4 +164,6 @@
 	Text += FormatEmotionSheet(World, Id);                     // phase 7 : emotions, valeurs, ecarts de caractere, phobies, ruptures
 	if (World.Bond.bEnabled) { Text += FormatBondSheet(World, Id) + TEXT("\n") + FormatCoupleSheet(World, Id) + TEXT("\n"); }   // phase 8
+	if (FamilyOn(World)) { Text += FormatFamilySheet(World, Id) + TEXT("\n"); }
+	if (HealthOn(World)) { Text += FormatHealthSheet(World, Id) + TEXT("\n"); }
 	SheetAppendHousehold(World, *R, Text);
 	SheetAppendLand(World, *R, Text);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlaces.cpp` (modifié)

À l'embauche, celui qui a appris le métier passe d'abord.

```diff
--- avant
+++ apres
@@ -401,4 +401,14 @@
 	//    un habitant de plus ne change pas les tirages des autres.
 	const uint64 HiringSeed = Rng.Next64();
+	// Phase 8 : celui qui a appris ce metier passe avant les autres. Personne n'est en apprentissage si la phase est coupee.
+	for (const FSimApprentice& A : World.Apprentices)
+	{
+		FNpcRecord* R = World.FindNpc(A.Npc);
+		const int32 JobIndex = (int32)A.Job - 1;
+		if (!R || !R->State.bAlive || R->State.Job.IsValid() || !Workers.IsValidIndex(JobIndex)) { continue; }
+		if (Workers[JobIndex] >= Capacity[JobIndex] || !PlacesIsEligible(World.Jobs[JobIndex], R->GetAgeYears(Now))) { continue; }
+		R->State.Job = World.Jobs[JobIndex].Id;
+		++Workers[JobIndex];
+	}
 	TArray<int32> Open;
 	Open.Reserve(NumJobs);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp` (modifié)

Le nom de la raison « héritage ».

```diff
--- avant
+++ apres
@@ -76,4 +76,5 @@
 		case EOpinionReason::RefusedHelp:   return TEXT("RefusedHelp");
 		case EOpinionReason::Defiance:      return TEXT("Defiance");
+		case EOpinionReason::Inheritance:   return TEXT("Inheritance");
 		case EOpinionReason::Separation:    return TEXT("Separation");
 		case EOpinionReason::FamilyAlliance: return TEXT("FamilyAlliance");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTenure.cpp` (modifié)

Transférer une parcelle avec ses outils et ses cultures, et arbitrer deux héritiers avec la négociation de la phase 5, sans en écrire une autre.

```diff
--- avant
+++ apres
@@ -1229,2 +1229,41 @@
 	SimArchive::SerializeEnum(Ar, C.OwnTerm);
 }
+
+// =====================================================================
+//  Phase 8 : heriter d'un champ
+// =====================================================================
+void TransferParcel(FSimWorld& World, int32 ParcelIndex, FLocationId NewHome, FNpcId Head)
+{
+	if (!World.Parcels.IsValidIndex(ParcelIndex) || !FindLocation(World, NewHome) || FindParcel(World, NewHome)) { return; }
+	FSimParcel& P = World.Parcels[ParcelIndex];
+	World.ParcelByLocation[(int32)P.Home.Value - 1] = INDEX_NONE;
+	P.Home = NewHome;
+	P.HeldSinceDay = TenureToday(World);
+	LinkParcel(World, ParcelIndex);
+	TenureChronicle(World, EChronicleType::LandTaken, Head);
+}
+
+bool ArbitrateHeirs(FSimWorld& World, int32 ParcelIndex, FLocationId HomeA, FNpcId A, FLocationId HomeB, FNpcId B)
+{
+	if (!World.Parcels.IsValidIndex(ParcelIndex)) { return false; }
+	const int64 Harvest = (int64)World.Parcels[ParcelIndex].LastHarvest * FMath::Max(1, World.Economy.PortionsPerKg);
+	TArray<FTenureHome> Homes;
+	TArray<FTenureDecider> Deciders;
+	const FLocationId Where[2] = { HomeA, HomeB };
+	const FNpcId Heads[2] = { A, B };
+	for (int32 k = 0; k < 2; ++k)
+	{
+		const FSimLocation* L = FindLocation(World, Where[k]);
+		FTenureHome& H = Homes.AddDefaulted_GetRef();
+		H.Home = Where[k];
+		H.Head = Heads[k];
+		FTenureDecider& D = Deciders.AddDefaulted_GetRef();
+		D.Slot = k;
+		// L'enjeu : ce que sa maison mangerait vraiment de cette recolte, deux repas par bouche et par jour.
+		FLandOption& O = D.Options.AddDefaulted_GetRef();
+		O.ParcelIndex = ParcelIndex;
+		O.Value = (int32)FMath::Min<int64>(Harvest, (int64)(L ? L->Mouths : 1) * 2 * SimCalendar::DaysPerYear);
+		D.Claims.Add(0);
+	}
+	return TenureDuel(World, Homes, Deciders, 0, 1) == 1;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

Un malade met plus longtemps à produire la même chose. On n'entre pas chez un malade. Les options de la partie sont proposées.

```diff
--- avant
+++ apres
@@ -127,5 +127,6 @@
 				O.Choice.Location = Workplace;
 				O.Choice.Recipe = Recipe;
-				O.Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes;
+				// Phase 8 : malade, apprenti ou de garde, il met plus longtemps a faire la meme chose.
+				O.Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes * One / FMath::Max(200, FamilyWorkPerMille(World, R));
 			}
 		}
@@ -270,5 +271,6 @@
 	// --- Rendre visite a la famille : le temps libre d'un sociable. Seulement si le projet est actif ---
 	const FSimProject* Court = Mind ? FindProject(*Mind, EProjectType::Courtship) : nullptr;   // phase 8 : la personne qu'il frequente passe d'abord
-	if (const FSimProject* Visit = Court ? Court : Mind ? FindProject(*Mind, EProjectType::VisitFamily) : nullptr)
+	if (const FSimProject* Visit = Court ? Court : Mind ? FindProject(*Mind, EProjectType::VisitFamily) : nullptr;
+		Visit && !IsSickHome(World, Visit->Target))       // phase 8 : on evite la maison d'un malade
 	{
 		const int32 C[] = {
@@ -294,4 +296,8 @@
 	AddEmotionOptions(World, R, EmoView, Mind, Options);
 
+	// --- Phase 8 : garder les petits, jouer, veiller un malade (ou rester au lit) ---
+	AddFamilyOptions(World, R, Options);
+	AddHealthOptions(World, R, Options);
+
 	// --- Ne rien faire : le plancher ---
 	{
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

Version 12. L'héritage passe **avant** que la maison vide aille à la halle ; les apprentis **avant** les embauches.

```diff
--- avant
+++ apres
@@ -36,4 +36,5 @@
 		SimWorldBond = 10,                                    // + rencontres du jour (plafond par personne, paires deja vues)
 		SimWorldCouple = 11,                                  // + services, frequentations, dots, couples en difficulte, choix
+		SimWorldFamily = 12,                                  // + maladies, immunites, naissances repoussees, filiations, gardiens, apprentis, heritages
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -202,4 +203,6 @@
 		}
 		CoupleOnDeath(W, DeadId, SpouseId);                       // phase 8 : fin d'une frequentation, veuvage
+		HealthOnDeath(W, DeadId);
+		FamilyOnDeath(W, DeadId, (uint8)Cause);                   // phase 8 : l'heritage, avant que la maison vide aille a la halle
 	}
 
@@ -253,4 +256,5 @@
 		}
 		if (!CoupleMayHaveChild(W, *Mother, *Father)) { return; }  // phase 8 : ils vivent separes, ou leur mariage est annule
+		if (!FamilyBirthNow(W, E.Primary, E.Secondary)) { return; }   // phase 8 : repoussee (dispute, faim, maladie)
 
 		// Allocation de l'Id : foyers "virtuels" au-dela des foyers generes, 32 membres chacun.
@@ -304,4 +308,5 @@
 		}
 		EmotionOnBirth(W, Id);                                     // apres tout le reste : une rupture d'un parent ne touche plus Population
+		FamilyAfterBirth(W, Id);                                   // phase 8 : filiation, risque de la mere
 	}
 
@@ -310,4 +315,5 @@
 	{
 		CompactSocial(W);
+		FamilyNewYear(W);                                          // phase 8 : apprentis et valeurs, AVANT les embauches
 		AssignJobs(W, Rng);
 		// Un nouveau paysan a besoin d'une terre. En vie quotidienne, il la cherche a son jour de la saison (ReconsiderLand) :
@@ -379,4 +385,6 @@
 	World.Service = Config.Service;
 	World.Couple = Config.Couple;
+	World.Health = Config.Health;
+	World.Family = Config.Family;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
@@ -498,5 +506,10 @@
 		switch (Event.Type)
 		{
-		case ESimEventType::Death:           KillNpc(World, Event.Primary);             break;   // deja mort : sans effet
+		case ESimEventType::Death:                                                                // deja mort : sans effet
+		{
+			uint8 Cause = 0;                                   // phase 8 : certaines morts naturelles sont repoussees, pour ne pas compter les morts deux fois
+			if (!FamilySpare(World, Event.Primary, Cause)) { KillNpc(World, Event.Primary, (EChronicleType)Cause); }
+			break;
+		}
 		case ESimEventType::MarriageAttempt: ExecuteMarriageAttempt(World, Event, Rng); break;
 		case ESimEventType::Birth:           ExecuteBirth(World, Event, Rng);           break;
@@ -506,4 +519,5 @@
 		case ESimEventType::Shock:           ExecuteShock(World);                       break;
 		case ESimEventType::Encounter:       ExecuteEncounter(World, Event);            break;
+		case ESimEventType::IllnessEnd:      ExecuteIllnessEnd(World, Event.Primary);   break;
 		default:                             checkNoEntry();                            break;
 		}
@@ -731,4 +745,28 @@
 		World.Strains.Empty();
 		World.CoupleChoices.Empty();
+	}
+
+	// --- Version 12 : famille et maladies. Plus ancien : tout le monde est en bonne sante, personne n'apprend encore de metier. ---
+	if (Version >= SimWorldFamily)
+	{
+		Ar << World.Illnesses;
+		Ar << World.Immunities;
+		Ar << World.BirthDelays;
+		Ar << World.Filiations;
+		Ar << World.Carers;
+		Ar << World.Apprentices;
+		Ar << World.OrphansAlone;
+		Ar << World.Inheritances;
+	}
+	else if (Ar.IsLoading())
+	{
+		World.Illnesses.Empty();
+		World.Immunities.Empty();
+		World.BirthDelays.Empty();
+		World.Filiations.Empty();
+		World.Carers.Empty();
+		World.Apprentices.Empty();
+		World.OrphansAlone.Empty();
+		World.Inheritances.Empty();
 	}
 
@@ -818,4 +856,10 @@
 			break;
 		}
+		case EChronicleType::Illness:
+			Text += FString::Printf(TEXT("An %lld, jour %lld : mort de maladie de %u\n"), Year, Day, E.A.Value);
+			break;
+		case EChronicleType::Childbirth:
+			Text += FString::Printf(TEXT("An %lld, jour %lld : mort en couches ou a la naissance de %u\n"), Year, Day, E.A.Value);
+			break;
 		case EChronicleType::Famine:
 			Text += FString::Printf(TEXT("An %lld, jour %lld : mort de faim de %u\n"), Year, Day, E.A.Value);
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

**Test existant modifié.** Santé et famille coupées dans ce monde, qui mesure la phase 7 ; octets vides en plus.

```diff
--- avant
+++ apres
@@ -34,4 +34,5 @@
 		Config.Emotion.bEnabled = bEmotion;
 		Config.Bond.bEnabled = false;                                  // la phase 7 seule : les rencontres de la phase 8 changeraient les choix mesures ici
+		Config.Health.bEnabled = Config.Family.bEnabled = false;       // ni maladies, ni famille
 		if (Tune) { Tune(Config.Emotion); }
 		CreateSimWorld(World, P, FSimRules(), Households, Config);
@@ -134,5 +135,5 @@
 		Loaded.Emotion = World.Emotion;
 		Loaded.Mind = World.Mind;
-		Loaded.Bond = World.Bond;
+		Loaded.Bond = World.Bond; Loaded.Health.bEnabled = Loaded.Family.bEnabled = false;
 		FMemoryReader Reader(Bytes, true);
 		const bool bOk = SerializeSimWorld(Reader, Loaded);
@@ -684,5 +685,5 @@
 	// Une sauvegarde de version 8 (phase 6). L'archive impose la derniere version a l'ecriture : on la fabrique a la main.
 	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls), puis les
-	// sept tableaux vides de la phase 8 (28 octets) : on retire les 60 et on ecrit 8 a la place du numero de version (apres le nombre magique).
+	// quinze tableaux vides de la phase 8 (60 octets) : on retire les 92 et on ecrit 8 a la place du numero de version (apres le nombre magique).
 	FSimWorld P6;
 	EmoTestMakeWorld(P6, 82, 20, false);
@@ -693,8 +694,8 @@
 		TestTrue(TEXT("sauvegarde phase 6"), SerializeSimWorld(Writer, P6));
 	}
-	bool bZeros = Bytes.Num() > 60;
-	for (int32 i = Bytes.Num() - 60; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
+	bool bZeros = Bytes.Num() > 92;
+	for (int32 i = Bytes.Num() - 92; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
 	if (!TestTrue(TEXT("les blocs des phases 7 et 8 sont vides et a la fin"), bZeros)) { return false; }
-	Bytes.SetNum(Bytes.Num() - 60);
+	Bytes.SetNum(Bytes.Num() - 92);
 	const int32 V8 = 8;
 	FMemory::Memcpy(Bytes.GetData() + 4, &V8, sizeof(int32));
```

### `Source/VoxelAISimulationModule/Private/Test/SimFamilyTest.cpp` (nouveau fichier)

Les tests de la partie.

```diff
--- avant
+++ apres
@@ -0,0 +1,417 @@
+#include "Misc/AutomationTest.h"
+#include "Misc/CommandLine.h"
+#include "Misc/Parse.h"
+#include "Serialization/MemoryWriter.h"
+#include "Serialization/MemoryReader.h"
+#include "Catalog/SimCatalog.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimFamily.h"
+#include "Sim/SimHealth.h"
+#include "Sim/SimBond.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// =====================================================================
+//  Tests de la phase 8B : famille, maladies, heritage.
+// =====================================================================
+namespace
+{
+	// Noms prefixes "FamTest" : uniques dans le build unity.
+	void FamTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, TFunctionRef<void(FSimWorldConfig&)> Tune)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 11;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 40 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Health.bPlagueArrives = false;
+		Tune(Config);
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	int32 FamTestLiving(const FSimWorld& World)
+	{
+		int32 N = 0;
+		for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; }
+		return N;
+	}
+
+	bool FamTestSound(FAutomationTestBase& Test, const FSimWorld& World, const TCHAR* When)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		if (!bOk) { Test.AddError(FString::Printf(TEXT("%s : %s"), When, *Error)); }
+		return bOk;
+	}
+}
+
+// ---------------- Les tables : rendement des enfants, partage exact ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyTablesTest, "VoxelSim.Family.Tables",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFamilyTablesTest::RunTest(const FString& Parameters)
+{
+	const int32 Ages[] = { 6, 7, 9, 12, 14, 16, 40 };
+	const int32 Want[] = { 0, 200, 320, 500, 750, 1000, 1000 };
+	for (int32 i = 0; i < UE_ARRAY_COUNT(Ages); ++i) { TestEqual(*FString::Printf(TEXT("rendement a %d ans"), Ages[i]), ChildWorkPerMille(Ages[i]), Want[i]); }
+
+	TArray<int64> Out;
+	ShareOut(100, { 1200, 1200, 1200 }, {}, Out);
+	TestTrue(TEXT("100 en trois : 34, 33, 33, l'arrondi au premier"), Out[0] == 34 && Out[1] == 33 && Out[2] == 33);
+	ShareOut(100, { 1200, 1200 }, { 40, 0 }, Out);
+	TestTrue(TEXT("une dot de 40 : 30 et 70"), Out[0] == 30 && Out[1] == 70);
+	ShareOut(100, { 1200, 1200 }, { 500, 0 }, Out);
+	TestTrue(TEXT("une dot plus grande que sa part : rien, jamais moins"), Out[0] == 0 && Out[1] == 100);
+	// Mille partages au hasard : la somme est toujours exacte, aucune part negative.
+	FSimRandom Rng(8);
+	for (int32 k = 0; k < 1000; ++k)
+	{
+		TArray<int32> W;
+		TArray<int64> A;
+		const int32 N = (int32)Rng.RangeInt(1, 9);
+		for (int32 i = 0; i < N; ++i) { W.Add((int32)Rng.RangeInt(0, 1200)); A.Add(Rng.RangeInt(0, 3000)); }
+		const int64 Pool = Rng.RangeInt(0, 100000);
+		ShareOut(Pool, W, A, Out);
+		int64 Sum = 0, Low = 0;
+		for (const int64 V : Out) { Sum += V; Low = FMath::Min(Low, V); }
+		if (Sum != Pool || Low < 0) { AddError(FString::Printf(TEXT("partage %d : somme %lld pour %lld, minimum %lld"), k, Sum, Pool, Low)); return false; }
+	}
+	return true;
+}
+
+// ---------------- Une naissance repoussee deux fois, annulee a la troisieme ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyBirthTest, "VoxelSim.Family.Births",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFamilyBirthTest::RunTest(const FString& Parameters)
+{
+	FSimWorld World;
+	FamTestMakeWorld(World, 4, 30, [](FSimWorldConfig&) {});
+	FNpcId Mother, Father, Other;
+	for (const FNpcRecord& R : World.Population)
+	{
+		const FNpcRecord* S = IsSimulatedNpc(R) && R.Identity.Sex == ENpcSex::Female && R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
+		if (S && IsSimulatedNpc(*S) && !Mother.IsValid()) { Mother = R.Identity.Id; Father = S->Identity.Id; }
+		else if (S && IsSimulatedNpc(*S) && !Other.IsValid()) { Other = S->Identity.Id; }
+	}
+	if (!TestTrue(TEXT("deux couples"), Mother.IsValid() && Other.IsValid())) { return false; }
+	TestTrue(TEXT("tout va bien : la naissance a lieu"), FamilyBirthNow(World, Mother, Father));
+	World.FindNpc(Mother)->State.HungryDays = 10;
+	const int32 Events = World.EventHeap.Num();
+	TestFalse(TEXT("elle a faim : repoussee"), FamilyBirthNow(World, Mother, Father));
+	TestEqual(TEXT("reprogrammee"), World.EventHeap.Num(), Events + 1);
+	TestFalse(TEXT("deuxieme report"), FamilyBirthNow(World, Mother, Father));
+	TestFalse(TEXT("troisieme : annulee"), FamilyBirthNow(World, Mother, Father));
+	TestEqual(TEXT("une annulation ne reprogramme rien"), World.EventHeap.Num(), Events + 2);
+	TestEqual(TEXT("le compteur est rendu"), World.BirthDelays.Num(), 0);
+
+	// Filiation : l'identite ne change jamais.
+	FNpcId Child;
+	for (const FNpcRecord& R : World.Population) { if (R.Identity.Father == Father && IsSimulatedNpc(R)) { Child = R.Identity.Id; } }
+	if (Child.IsValid())
+	{
+		TArray<FNpcId> Heirs;
+		TArray<int32> W;
+		FamilyRecognise(World, Child, Father, false);
+		HeirsOf(World, Father, Heirs, W);
+		TestFalse(TEXT("non reconnu : aucune part"), Heirs.Contains(Child));
+		TestTrue(TEXT("le pere biologique reste ecrit"), World.FindNpc(Child)->Identity.Father == Father);
+		FamilyRecognise(World, Child, Father, true);
+		HeirsOf(World, Father, Heirs, W);
+		TestTrue(TEXT("reconnu plus tard : il herite"), Heirs.Contains(Child));
+	}
+	return true;
+}
+
+// ---------------- Le metier : 20 a 30 % de changements, 2 % de passions ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyTradeTest, "VoxelSim.Family.TradeChange",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFamilyTradeTest::RunTest(const FString& Parameters)
+{
+	int32 Decided = 0, Changed = 0;
+	for (uint64 Seed = 1; Seed <= 4; ++Seed)
+	{
+		FSimWorld World;
+		FamTestMakeWorld(World, Seed, 60, [](FSimWorldConfig&) {});
+		if (Seed == 1)
+		{
+			FNpcRecord R = World.Population[0];
+			int32 Passions = 0;
+			for (uint64 k = 0; k < 100000; ++k) { R.Identity.Seed = SimSeed::Combine(777, k); Passions += PassionJob(World, R) != INDEX_NONE ? 1 : 0; }
+			AddInfo(FString::Printf(TEXT("Passions : %d sur 100 000"), Passions));
+			TestTrue(TEXT("2 pour cent de passionnes"), Passions > 1800 && Passions < 2200);
+		}
+		AdvanceSimTo(World, World.Now + 6 * SimTime::Year);
+		if (!FamTestSound(*this, World, TEXT("apres 6 ans"))) { return false; }
+		Decided += World.FamilyStats.Decided;
+		Changed += World.FamilyStats.Changed;
+	}
+	AddInfo(FString::Printf(TEXT("Metier : %d choix, %d changements (%d pour cent)"), Decided, Changed, Decided > 0 ? Changed * 100 / Decided : 0));
+	TestTrue(TEXT("assez de choix pour compter"), Decided >= 60);
+	TestTrue(TEXT("20 a 30 pour cent changent de voie"), Changed * 100 >= Decided * 20 && Changed * 100 <= Decided * 30);
+	return true;
+}
+
+// ---------------- L'heritage : les trois coutumes, les memes morts ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyInheritTest, "VoxelSim.Family.Inheritance",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFamilyInheritTest::RunTest(const FString& Parameters)
+{
+	int32 Contested = 0;
+	for (int32 Custom = 0; Custom < 3; ++Custom)
+	{
+		FSimWorld World;
+		FamTestMakeWorld(World, 21, 80, [Custom](FSimWorldConfig& C) { C.Family.Custom = Custom; });
+		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+		// Les memes morts dans les trois villages : tous les plus de 50 ans, dans l'ordre du tableau.
+		TArray<FNpcId> Old;
+		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 50) { Old.Add(R.Identity.Id); } }
+		const int64 Money = TotalMoney(World);
+		for (const FNpcId& Id : Old)
+		{
+			KillNpc(World, Id);
+			if (!FamTestSound(*this, World, TEXT("apres une mort"))) { return false; }
+		}
+		TestEqual(TEXT("l'argent total n'a pas bouge"), TotalMoney(World), Money);
+		TestTrue(TEXT("des heritages ont eu lieu"), World.FamilyStats.Inheritances > 5);
+		AddInfo(FString::Printf(TEXT("Coutume %d, %d morts :\n%s"), Custom, Old.Num(), *DescribeFamily(World)));
+		Contested += World.FamilyStats.Contested;
+		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+		if (!FamTestSound(*this, World, TEXT("deux mois plus tard"))) { return false; }
+	}
+	AddInfo(FString::Printf(TEXT("%d heritages contestes en tout"), Contested));
+	return true;
+}
+
+// ---------------- Soixante ans, trois coutumes ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyGenerationsTest, "VoxelSim.Family.ThreeGenerations",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFamilyGenerationsTest::RunTest(const FString& Parameters)
+{
+	for (int32 Custom = 0; Custom < 3; ++Custom)
+	{
+		FSimWorld World;
+		FamTestMakeWorld(World, 60, 25, [Custom](FSimWorldConfig& C) { C.Family.Custom = Custom; });
+		const FSimTime Start = World.Now;
+		for (int32 Year = 0; Year < 60; ++Year)
+		{
+			AdvanceSimTo(World, World.Now + SimTime::Year);
+			if (!FamTestSound(*this, World, *FString::Printf(TEXT("coutume %d, an %d"), Custom, Year + 1))) { return false; }
+		}
+		int32 Weddings = 0;
+		for (const FChronicleEntry& E : World.Chronicle)
+		{
+			if (E.Type != EChronicleType::Marriage || E.Time <= Start) { continue; }
+			++Weddings;
+			const FNpcRecord& A = *World.FindNpc(E.A);
+			const FNpcRecord& B = *World.FindNpc(E.B);
+			if (A.GetAgeYears(E.Time) < 18 || B.GetAgeYears(E.Time) < 18) { AddError(TEXT("mariage avant 18 ans")); return false; }
+			const bool bKin = A.Identity.Father == E.B || A.Identity.Mother == E.B || B.Identity.Father == E.A || B.Identity.Mother == E.A
+				|| (A.Identity.Mother.IsValid() && A.Identity.Mother == B.Identity.Mother) || (A.Identity.Father.IsValid() && A.Identity.Father == B.Identity.Father);
+			if (bKin) { AddError(TEXT("mariage entre proches")); return false; }
+		}
+		AddInfo(FString::Printf(TEXT("Coutume %d : %d vivants apres 60 ans, %d noces\n%s\n%s"), Custom, FamTestLiving(World), Weddings, *DescribeFamily(World), *DescribeHealth(World)));
+		TestTrue(TEXT("le village vit encore"), FamTestLiving(World) > 40);
+		TestTrue(TEXT("des noces, des heritages"), Weddings > 10 && World.FamilyStats.Inheritances > 5);
+	}
+	return true;
+}
+
+// ---------------- Maladies : la table, une cinquieme ligne sans code, une fin perimee ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHealthTableTest, "VoxelSim.Health.Table",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimHealthTableTest::RunTest(const FString& Parameters)
+{
+	const FHealthRules H;
+	const FDiseaseDef& Flux = H.Diseases[1];
+	TestEqual(TEXT("dysenterie, adulte, sans soin"), IllnessLethality(H, Flux, 30, false, 0, 20), 80);
+	TestEqual(TEXT("a faim : x 1,5"), IllnessLethality(H, Flux, 30, true, 0, 20), 120);
+	TestEqual(TEXT("tout petit : x 1,5"), IllnessLethality(H, Flux, 3, false, 0, 20), 120);
+	TestEqual(TEXT("bien soigne : x 0,6"), IllnessLethality(H, Flux, 30, false, 20, 20), 48);
+	TestEqual(TEXT("a moitie soigne : x 0,8"), IllnessLethality(H, Flux, 30, false, 10, 20), 64);
+	TestEqual(TEXT("variole : la table distingue deja les ages"), IllnessLethality(H, H.Diseases[2], 3, false, 0, 36), 100);
+	TestEqual(TEXT("borne a 900"), IllnessLethality(H, H.Diseases[3], 3, true, 0, 16), 900);
+
+	FSimWorld World;
+	FamTestMakeWorld(World, 5, 30, [](FSimWorldConfig& C)
+	{
+		for (FDiseaseDef& D : C.Health.Diseases) { D.ArrivalEveryDays = 0; }   // rien n'arrive tout seul
+		FDiseaseDef Fifth;                                            // une ligne de donnees, aucun code
+		Fifth.Name = TEXT("suette");
+		Fifth.DurationDays = 3;
+		Fifth.HomePerMille = 1000;
+		Fifth.ImmunityDays = -1;
+		C.Health.Diseases.Add(Fifth);
+	});
+	FNpcId First;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 20 && !First.IsValid()) { First = R.Identity.Id; } }
+	TestTrue(TEXT("il attrape la grippe"), CatchDisease(World, First, 0));
+	TestNull(TEXT("l'incubation ne se voit pas"), FindVisibleIllness(World, First));
+	const int32 FluEnd = FindIllness(World, First)->EndMinute;
+	TestTrue(TEXT("la peste, plus grave, prend sa place"), CatchDisease(World, First, 3));
+	TestFalse(TEXT("la grippe ne la remplace pas"), CatchDisease(World, First, 0));
+	World.FindNpc(First);
+	const FSimTime Keep = World.Now;
+	World.Now = (FSimTime)FluEnd * 60;
+	ExecuteIllnessEnd(World, First);
+	World.Now = Keep;
+	TestTrue(TEXT("la fin de la grippe est perimee : il a toujours la peste"), FindIllness(World, First) && FindIllness(World, First)->Disease == 3);
+	HealthOnDeath(World, First);
+	TestTrue(TEXT("la cinquieme maladie marche sans une ligne de code"), CatchDisease(World, First, 4));
+	AdvanceSimTo(World, World.Now + 12 * SimTime::Day);
+	TestTrue(TEXT("elle s'est transmise a la maison et immunise"), World.HealthStats.Infections.Num() > 3 && IsImmune(World, First, 4));
+	return FamTestSound(*this, World, TEXT("apres la suette"));
+}
+
+// ---------------- Qui soigne ? Aucun ordre n'est ecrit nulle part ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHealthCareTest, "VoxelSim.Health.CareOrderEmerges",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimHealthCareTest::RunTest(const FString& Parameters)
+{
+	int64 Kin = 0, Friend = 0, All = 0;
+	int64 KinPairs = 0, FriendPairs = 0, OtherPairs = 0;
+	for (uint64 Seed = 1; Seed <= 3; ++Seed)
+	{
+		FSimWorld World;
+		FamTestMakeWorld(World, Seed, 40, [](FSimWorldConfig& C) { for (FDiseaseDef& D : C.Health.Diseases) { D.ArrivalEveryDays = 0; D.MeetPerMille = 0; D.HomePerMille = 0; } });
+		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);        // le temps de se connaitre
+		int32 K = 0;
+		for (int32 i = 0; i < World.Population.Num() && K < 12; i += 5)
+		{
+			if (IsSimulatedNpc(World.Population[i]) && CatchDisease(World, World.Population[i].Identity.Id, 1)) { ++K; }
+		}
+		AdvanceSimTo(World, World.Now + 14 * SimTime::Day);
+		Kin += World.HealthStats.CareByKin;
+		All += World.HealthStats.CareGiven;
+		Friend += World.HealthStats.CareByFriend;
+		// Combien de parents, d'amis et d'autres habitants chaque malade avait-il ? On compare des soins PAR PERSONNE.
+		for (const FSimInfection& I : World.HealthStats.Infections)
+		{
+			const FNpcRecord& S = *World.FindNpc(I.Npc);
+			for (const FNpcRecord& R : World.Population)
+			{
+				if (!IsSimulatedNpc(R) || R.Identity.Id == I.Npc) { continue; }
+				const bool bKin = R.Identity.Father == I.Npc || R.Identity.Mother == I.Npc || S.Identity.Father == R.Identity.Id || S.Identity.Mother == R.Identity.Id || R.State.Spouse == I.Npc
+					|| (R.Identity.Mother.IsValid() && R.Identity.Mother == S.Identity.Mother) || (R.Identity.Father.IsValid() && R.Identity.Father == S.Identity.Father);
+				++(bKin ? KinPairs : AreFriends(World, R.Identity.Id, I.Npc) ? FriendPairs : OtherPairs);
+			}
+		}
+		if (!FamTestSound(*this, World, TEXT("apres les soins"))) { return false; }
+	}
+	const int64 PerKin = Kin * 10000 / FMath::Max<int64>(1, KinPairs);
+	const int64 PerFriend = Friend * 10000 / FMath::Max<int64>(1, FriendPairs);
+	const int64 PerOther = (All - Kin - Friend) * 10000 / FMath::Max<int64>(1, OtherPairs);
+	AddInfo(FString::Printf(TEXT("%lld soins : %lld par la famille, %lld par des amis ; pour 10 000 personnes de chaque sorte : famille %lld, amis %lld, autres %lld"), All, Kin, Friend, PerKin, PerFriend, PerOther));
+	TestTrue(TEXT("on soigne"), All > 20);
+	TestTrue(TEXT("la famille, puis les amis, puis les autres : aucune regle ne l'ecrit"), PerKin > PerFriend && PerFriend > PerOther);
+	return true;
+}
+
+// ---------------- Cent arrivees de peste ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHealthEpidemicTest, "VoxelSim.Health.Epidemic",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimHealthEpidemicTest::RunTest(const FString& Parameters)
+{
+	struct FCase { uint64 Seed; int32 Cases; int32 DeathsPerMille; };
+	TArray<FCase> All;
+	double MetPerDay = 0.0;                                        // rencontres par personne et par jour, avant la peste
+	auto Run = [this, &MetPerDay](uint64 Seed, FCase& Out, int32 ExtraYears) -> int32
+	{
+		FSimWorld World;
+		FamTestMakeWorld(World, Seed, 100, [](FSimWorldConfig& C)
+		{
+			for (FDiseaseDef& D : C.Health.Diseases) { D.ArrivalEveryDays = 0; }
+			FParse::Value(FCommandLine::Get(), TEXT("plaguemeet="), C.Health.Diseases[3].MeetPerMille);   // pour regler : -plaguemeet=20
+		});
+		AdvanceSimTo(World, World.Now + 100 * SimTime::Day);
+		const int64 Met = World.EncountersMet;
+		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);        // en ete, avec des liens deja faits
+		const int32 Before = FamTestLiving(World);
+		MetPerDay += 2.0 * (double)(World.EncountersMet - Met) / 30.0 / FMath::Max(1, Before);
+		for (int32 k = 0; k < World.Population.Num(); ++k)
+		{
+			const FNpcRecord& R = World.Population[(int32)((Seed * 37 + (uint64)k) % (uint64)World.Population.Num())];
+			if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 14 && CatchDisease(World, R.Identity.Id, 3)) { break; }
+		}
+		int32 Days = 0;
+		while (World.Illnesses.Num() > 0 && Days < 1000) { AdvanceSimTo(World, World.Now + 5 * SimTime::Day); Days += 5; }
+		if (World.Illnesses.Num() > 0) { AddError(FString::Printf(TEXT("graine %llu : la peste ne s'eteint pas"), Seed)); return -1; }
+		// Chacun la tient de quelqu'un qui l'avait, et qui l'a eue avant lui.
+		TMap<uint32, int32> Since;
+		for (int32 k = 0; k < World.HealthStats.Infections.Num(); ++k)
+		{
+			const FSimInfection& I = World.HealthStats.Infections[k];
+			const int32* From = I.From.IsValid() ? Since.Find(I.From.Value) : nullptr;
+			if (k > 0 && (!From || *From + 4 * 24 * 60 > I.Minute)) { AddError(FString::Printf(TEXT("graine %llu : %u malade sans contact"), Seed, I.Npc.Value)); return -1; }
+			Since.Add(I.Npc.Value, I.Minute);
+		}
+		int32 Dead = 0;
+		for (const FChronicleEntry& E : World.Chronicle) { Dead += E.Type == EChronicleType::Illness ? 1 : 0; }
+		Out = { Seed, World.HealthStats.Infections.Num(), Dead * 1000 / FMath::Max(1, Before) };
+		if (ExtraYears > 0) { AdvanceSimTo(World, World.Now + ExtraYears * SimTime::Year); }
+		return FamTestSound(*this, World, TEXT("apres la peste")) ? FamTestLiving(World) : -1;
+	};
+	for (uint64 Seed = 1; Seed <= 100; ++Seed)
+	{
+		FCase C;
+		if (Run(Seed, C, 0) < 0) { return false; }
+		All.Add(C);
+	}
+	AddInfo(FString::Printf(TEXT("%.2f rencontres par personne et par jour"), MetPerDay / All.Num()));
+	TArray<int32> Serious;
+	for (const FCase& C : All) { if (C.Cases > 20) { Serious.Add(C.DeathsPerMille); } }
+	Serious.Sort();
+	const int32 N = Serious.Num();
+	AddInfo(FString::Printf(TEXT("Peste : %d arrivees graves sur 100 ; morts mediane %d, neuf sur dix sous %d, pire %d pour mille"),
+		N, N ? Serious[N / 2] : 0, N ? Serious[FMath::Min(N - 1, N * 9 / 10)] : 0, N ? Serious.Last() : 0));
+	TestTrue(TEXT("certaines arrivees sont graves"), N >= 10);
+	if (N > 0)
+	{
+		TestTrue(TEXT("mediane sous 15 pour cent"), Serious[N / 2] < 150);
+		TestTrue(TEXT("neuf sur dix sous 25 pour cent"), Serious[FMath::Min(N - 1, N * 9 / 10)] < 250);
+	}
+	// Dix ans plus tard : les SIX villages les plus touches. S'ils vivent, au moins 95 des 100 vivent.
+	All.StableSort([](const FCase& A, const FCase& B) { return A.DeathsPerMille > B.DeathsPerMille; });
+	int32 Lost = 0;
+	for (int32 k = 0; k < 6; ++k)
+	{
+		FCase C;
+		const int32 Left = Run(All[k].Seed, C, 10);
+		if (Left < 0) { return false; }
+		AddInfo(FString::Printf(TEXT("Graine %llu : %d pour mille de morts, %d vivants dix ans plus tard"), C.Seed, C.DeathsPerMille, Left));
+		Lost += Left < 50 ? 1 : 0;
+	}
+	TestTrue(TEXT("au plus cinq villages perdus"), Lost <= 5);
+	return true;
+}
+
+// ---------------- Sauvegarder au milieu d'une epidemie et d'un heritage ----------------
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilySaveTest, "VoxelSim.Family.SaveLoad",
+	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFamilySaveTest::RunTest(const FString& Parameters)
+{
+	FSimWorld A;
+	FamTestMakeWorld(A, 33, 40, [](FSimWorldConfig&) {});
+	AdvanceSimTo(A, A.Now + 400 * SimTime::Day);
+	int32 K = 0;
+	for (int32 i = 0; i < A.Population.Num() && K < 6; i += 9) { if (IsSimulatedNpc(A.Population[i]) && CatchDisease(A, A.Population[i].Identity.Id, 1 + K % 3)) { ++K; } }
+	int32 Killed = 0;
+	for (int32 i = 0; i < A.Population.Num() && Killed < 4; ++i) { if (IsSimulatedNpc(A.Population[i]) && A.Population[i].GetAgeYears(A.Now) > 45) { KillNpc(A, A.Population[i].Identity.Id); ++Killed; } }
+	AdvanceSimTo(A, A.Now + 5 * SimTime::Day);
+	TestTrue(TEXT("des malades, des apprentis, des gardiens"), A.Illnesses.Num() > 0 && A.Apprentices.Num() > 0 && A.Carers.Num() > 0);
+
+	TArray<uint8> Bytes;
+	{ FMemoryWriter Writer(Bytes, true); if (!TestTrue(TEXT("sauvegarde"), SerializeSimWorld(Writer, A))) { return false; } }
+	FSimWorld B;
+	B.Params = A.Params; B.Rules = A.Rules; B.Catalog = A.Catalog; B.DailyLife = A.DailyLife; B.Health = A.Health; B.Family = A.Family;
+	{ FMemoryReader Reader(Bytes, true); if (!TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, B))) { return false; } }
+	TestTrue(TEXT("meme empreinte au chargement"), ComputeSimWorldFingerprint(A) == ComputeSimWorldFingerprint(B));
+	AdvanceSimTo(A, A.Now + 60 * SimTime::Day);
+	AdvanceSimTo(B, B.Now + 60 * SimTime::Day);
+	TestTrue(TEXT("meme empreinte soixante jours plus tard"), ComputeSimWorldFingerprint(A) == ComputeSimWorldFingerprint(B));
+	return FamTestSound(*this, B, TEXT("apres chargement"));
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h` (modifié)

Les deux activités, à la fin de l'enum.

```diff
--- avant
+++ apres
@@ -110,4 +110,6 @@
 	RunAway = 12,            // rupture : partir quelques jours chez un parent, ou s'isoler au bord du village (phase 7)
 	Collapse = 13,           // rupture : effondre a la maison, il ne travaille plus (phase 7)
+	Play = 14,               // un enfant joue chez un camarade (phase 8)
+	Care = 15,               // au chevet d'un malade (phase 8)
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Deux domaines de hasard à part.

```diff
--- avant
+++ apres
@@ -59,4 +59,6 @@
 	Bond = 20,               // phase 8 : rencontres, voisins salues, liens de depart
 	Couple = 21,             // phase 8 : attirance, recherche, frequentation
+	Health = 22,             // phase 8 : maladies, contagion, soins
+	Family = 23,             // phase 8 : naissances, metiers, heritage
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h` (modifié)

Ces deux causes, ajoutées à la fin.

```diff
--- avant
+++ apres
@@ -60,4 +60,6 @@
 	LoveLost = 27,       // phase 8 : une frequentation finie
 	Separated = 28,      // phase 8 : son conjoint a quitte la maison
+	Play = 29,           // phase 8 : une heure de jeu
+	DreamRefused = 30,   // phase 8 : aucun maitre pour le metier de sa passion
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

La fin de maladie, et deux causes de mort dans la chronique.

```diff
--- avant
+++ apres
@@ -15,4 +15,5 @@
 	Shock       = 6,       // phase 7 : emotions d'un trou de joueur, distribuees par paquets (World.PendingShocks). Aucun personnage.
 	Encounter   = 7,       // phase 8 : Primary et Secondary se rencontrent pendant leur activite (SimBond.h)
+	IllnessEnd  = 8,       // phase 8 : la maladie de Primary finit (guerison ou mort). Relit l'etat : perime si elle a change.
 	Count
 };
@@ -48,4 +49,6 @@
 	LandCleared     = 7,   // A = chef du foyer qui a fini de defricher ou de batir ses terrasses
 	Annulment       = 8,   // phase 8 : A = celui qui etait parti, B = celui qui restait ; leur mariage n'existe plus
+	Illness         = 9,   // phase 8 : A = mort de maladie
+	Childbirth      = 10,  // phase 8 : A = morte en couches, ou nouveau-ne mort dans ses 28 premiers jours
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFamily.h` (nouveau fichier)

Les données et les réglages de la famille.

```diff
--- avant
+++ apres
@@ -0,0 +1,159 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimMind.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 8B : la famille.
+//  Naissances repoussees, accouchement, filiation, garde des petits, petites taches, jeu, apprentissage,
+//  transmission des valeurs, orphelins, heritage et ses disputes.
+//  Coupee (bEnabled = false) ou pendant l'histoire : rien ne change.
+// =====================================================================
+
+enum class EInheritanceCustom : uint8 { EqualShares = 0, EldestFirst = 1, YoungestFirst = 2, Count };
+
+struct FFamilyRules
+{
+	bool bEnabled = true;
+	bool bCare = true;                     // la garde des petits, coupee seule pour mesurer son effet
+	bool bInheritance = true;
+	int32 Custom = -1;                     // EInheritanceCustom, ou -1 : tiree de la graine de la region
+
+	// --- Naissances ---
+	int32 DelayMinDays = 30, DelayMaxDays = 120, MaxDelays = 3;
+	int32 MotherDeathPerMille = 12;        // Cambridge : 120 pour 10 000 naissances
+	int32 MotherHungryPerMille = 1500;
+	int32 MidwifePerMille = 700;           // une parente ou une amie qui a deja eu un enfant
+	int32 NewbornDays = 28;                // une mort naturelle avant : cause affichee, l'accouchement
+	// Part des morts naturelles annulees, par decennie d'age : elle compense les accouchements et les maladies (mesuree).
+	int32 SparedPerMille[11] = { 680, 900, 900, 900, 900, 370, 340, 130, 65, 40, 0 };   // mesure sur neuf bancs, sans variole ni peste
+
+	// --- Petits et grands ---
+	int32 CareBelowAge = 7, CareSiblingAge = 10;
+	int32 CarerWorkPerMille = 700;         // un parent qui garde
+	int32 ChildWorkFromHour = 8, ChildWorkHours = 4;   // de 7 a 11 ans : quatre heures, le matin
+	int32 PlayMinAge = 3, PlayMaxAge = 14, PlayAgeGap = 4, PlayFromHour = 15, PlayHours = 3, PlayMinutes = 60, PlayGain = 3, PlayJoy = 100, PlayScore = 500;
+
+	// --- Metier ---
+	int32 PassionPerMille = 20;
+	int32 TasteThreshold = 400;            // sous ce gout, il cherche mieux a 14 ans (regle pour 20 a 30 % de changements)
+	int32 MasterMeters = 3000, PassionMasterMeters = 10000, MaxApprentices = 2;
+	int32 PassionGrief = 300, PassionGriefDays = 60;
+
+	// --- Transmission ---
+	int32 ValueGap = 10, ValueStep = 1;
+
+	// --- Orphelins ---
+	int32 OrphanAge = 14, OrphanMaxHomes = 12, OrphanAccept = 500, OrphanRetryDays = 30;
+
+	// --- Heritage ---
+	int32 HeirGrudge = -40, HeirGrudgeYears = 15;
+	int32 ContestScore = 1000;             // [P] a 700, presque tous les heritages etaient contestes (28 a 59 par village)
+	int32 LogYears = 20;
+};
+
+// Naissance repoussee. 8 octets.
+struct FSimBirthDelay { FNpcId Mother; uint8 Count = 0; uint8 Pad[3] = {}; };
+
+// Seulement les cas particuliers : l'identite garde le pere BIOLOGIQUE, toujours.
+struct FSimFiliation
+{
+	FNpcId Child;
+	FNpcId LegalFather;                    // invalide : personne ne l'a reconnu
+	uint8  Flags = 0;                      // 1 : le pere biologique a refuse
+	uint8  Pad[3] = {};
+};
+static_assert(sizeof(FSimFiliation) == 12, "FSimFiliation : 12 octets");
+
+// Qui garde quelle maison aujourd'hui. Sauvegarde : choisi le matin, valable jusqu'au soir.
+struct FSimCarer { FNpcId Npc; FLocationId Home; };
+
+struct FSimApprentice
+{
+	FNpcId Npc;
+	FNpcId Master;
+	int32  SinceDay = 0;
+	uint8  Job = 0;                        // FJobId
+	uint8  Flags = 0;                      // ApprenticeFlag
+	uint8  Pad[2] = {};
+};
+static_assert(sizeof(FSimApprentice) == 16, "FSimApprentice : 16 octets");
+
+namespace ApprenticeFlag { constexpr uint8 Decided = 1, Changed = 2, Passion = 4; }
+
+// Un heritage et ses raisons, garde pour la fiche.
+struct FSimInheritance
+{
+	FNpcId Dead;
+	FNpcId LandHeir;                       // invalide : pas de terre, ou elle reste a la maison
+	FNpcId Contester;                      // le dernier qui a conteste
+	int32  Day = 0;
+	int32  Money = 0;
+	int32  GrainKg = 0;
+	uint8  Heirs = 0;
+	uint8  Custom = 0;
+	uint8  Pad[2] = {};
+};
+
+struct FFamilyStats
+{
+	int32 Delayed = 0, Cancelled = 0, MothersDead = 0, NewbornDead = 0;
+	int32 Spared = 0;
+	int32 NaturalByDecade[11] = {}, AddedByDecade[11] = {};   // morts naturelles, et morts nouvelles (accouchement, maladie)
+	int32 Decided = 0, Changed = 0, Passionate = 0, Refused = 0;
+	int32 Orphans = 0, Adopted = 0, Played = 0;
+	int32 Inheritances = 0, ToLord = 0, Contested = 0, LandMoved = 0;
+	int64 MoneyShared = 0, GrainShared = 0;
+	int64 CareByElder = 0, CareBySibling = 0, CareByFriend = 0, CareByParent = 0;
+};
+
+VOXELAISIMULATIONMODULE_API bool  FamilyOn(const FSimWorld& World);
+
+// --- Naissances ---
+/** Faux : la naissance est repoussee (et reprogrammee) ou annulee. */
+VOXELAISIMULATIONMODULE_API bool  FamilyBirthNow(FSimWorld& World, FNpcId Mother, FNpcId Father);
+/** Apres la naissance : filiation, puis le risque de la mere. */
+VOXELAISIMULATIONMODULE_API void  FamilyAfterBirth(FSimWorld& World, FNpcId Child);
+VOXELAISIMULATIONMODULE_API bool  FamilyIsRecognised(const FSimWorld& World, FNpcId Child, FNpcId Father);
+VOXELAISIMULATIONMODULE_API void  FamilyRecognise(FSimWorld& World, FNpcId Child, FNpcId Father, bool bAccept);
+/** Une mort naturelle arrive. Vrai : elle est annulee et reprogrammee. OutCause : la cause a afficher sinon. */
+VOXELAISIMULATIONMODULE_API bool  FamilySpare(FSimWorld& World, FNpcId Id, uint8& OutCause);
+
+// --- Chaque jour, chaque annee ---
+VOXELAISIMULATIONMODULE_API void  FamilyVillageDay(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  FamilyNewYear(FSimWorld& World);          // AVANT AssignJobs
+/** Fonction pure : le rendement selon l'age. 0 avant 7 ans, 1000 a 16. */
+VOXELAISIMULATIONMODULE_API int32 ChildWorkPerMille(int32 AgeYears);
+/** Rendement d'une personne : age, garde, formation, maladie. 1000 si la phase est coupee. */
+VOXELAISIMULATIONMODULE_API int32 FamilyWorkPerMille(const FSimWorld& World, const FNpcRecord& R);
+/** De 7 a 11 ans : glaner, le matin seulement. */
+VOXELAISIMULATIONMODULE_API bool  IsLightWorker(const FSimWorld& World, const FNpcRecord& R);
+VOXELAISIMULATIONMODULE_API void  AddFamilyOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options);
+VOXELAISIMULATIONMODULE_API void  FamilyPlayEnd(FSimWorld& World, FNpcId Child, FLocationId Where);
+
+// --- Metier ---
+VOXELAISIMULATIONMODULE_API int32 TradeTaste(const FSimWorld& World, const FNpcRecord& R, int32 JobIndex);
+/** Le metier de sa passion, ou INDEX_NONE (98 % des gens). */
+VOXELAISIMULATIONMODULE_API int32 PassionJob(const FSimWorld& World, const FNpcRecord& R);
+VOXELAISIMULATIONMODULE_API const FSimApprentice* FindApprentice(const FSimWorld& World, FNpcId Id);
+
+// --- Heritage ---
+VOXELAISIMULATIONMODULE_API EInheritanceCustom RegionCustom(const FSimWorld& World);
+/** Les heritiers, dans l'ordre de la coutume. Weights : le poids de chacun (un petit-enfant a une part de celle de son parent mort). */
+VOXELAISIMULATIONMODULE_API void  HeirsOf(const FSimWorld& World, FNpcId Dead, TArray<FNpcId>& Heirs, TArray<int32>& Weights);
+/** Fonction pure : partage Pool selon les poids, moins les avances. Le reste va au premier. La somme vaut Pool. */
+VOXELAISIMULATIONMODULE_API void  ShareOut(int64 Pool, const TArray<int32>& Weights, const TArray<int64>& Advances, TArray<int64>& Out);
+VOXELAISIMULATIONMODULE_API void  FamilyOnDeath(FSimWorld& World, FNpcId Dead, uint8 Cause);
+
+VOXELAISIMULATIONMODULE_API bool    ValidateFamily(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeFamily(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatFamilySheet(const FSimWorld& World, FNpcId Id);
+
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBirthDelay& D);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFiliation& F);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCarer& C);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimApprentice& A);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimInheritance& I);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimHealth.h` (nouveau fichier)

La table des maladies et ses réglages.

```diff
--- avant
+++ apres
@@ -0,0 +1,136 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimMind.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 8B : les maladies et les soins.
+//
+//  Une maladie est une LIGNE de donnees (FHealthRules::Diseases) : en ajouter une ne demande aucun code.
+//  Seuls les malades ont une ligne en memoire. Personne dans le jeu ne connait la contagion : l'incubation ne se voit pas,
+//  on evite ceux que l'on VOIT malades.
+// =====================================================================
+
+enum class EIllnessSeverity : uint8 { Light = 0, Strong = 1, Grave = 2 };
+
+struct FDiseaseDef
+{
+	const TCHAR* Name = TEXT("");
+	int32 IncubationDays = 2;
+	int32 DurationDays = 6;            // apres l'incubation
+	int32 HomePerMille = 0;            // contagion par jour, meme maison
+	int32 MeetPerMille = 0;            // contagion par rencontre
+	int32 LethalChildPerMille = 0;     // moins de 15 ans, sans soin
+	int32 LethalAdultPerMille = 0;
+	bool  bLethalityByAge = false;     // la table distingue deja les ages : pas de majoration en plus
+	int32 ImmunityDays = 0;            // 0 : aucune ; -1 : a vie
+	int32 ArrivalEveryDays = 0;        // un voyageur l'apporte, en moyenne tous les N jours
+	int32 SeasonFirstDay = 0;          // jours de l'annee ou elle arrive ET se transmet ; First > Last : a cheval sur le nouvel an
+	int32 SeasonLastDay = 364;
+	bool  bPlague = false;             // eteinte par bPlagueArrives = false (bancs de comparaison)
+};
+
+struct FHealthRules
+{
+	bool bEnabled = true;
+	bool bPlagueArrives = true;
+	// ORDRE FIGE : la position est sauvegardee. Ajouter a la fin. Grippe et dysenterie : aucune source, a documenter en phase 15.
+	TArray<FDiseaseDef> Diseases;
+
+	int32 StartImmunePerMille = 800;   // variole : part des plus de 15 ans deja immunises au debut
+	int32 HungryPerMille = 1500;       // letalite si le malade a faim
+	int32 FrailPerMille = 1500;        // moins de 5 ans, plus de 60
+	int32 CaredPerMille = 600;         // letalite d'un malade nourri et veille deux heures par jour
+	int32 LethalMaxPerMille = 900;
+	int32 AvoidPerMille = 300;         // [P] on evite un malade que l'on voit : la rencontre n'a pas lieu
+	int32 CareHoursPerDay = 2;
+	int32 CareMinutes = 120;
+	int32 CareMaxReads = 12;           // malades lus par decision
+	int32 CarePerOpinion = 12;         // [P] envie de veiller : 12 par point d'opinion. Un parent (40 et plus) passe devant, un inconnu ne vient pas
+	int32 CareDistanceMeters = 150;    // [P] a cette distance, l'envie d'y aller est divisee par deux
+	int32 WorkPerMille[3] = { 700, 300, 0 };   // rendement : leger, fort, grave
+
+	VOXELAISIMULATIONMODULE_API FHealthRules();
+};
+
+// Un malade. 16 octets.
+struct FSimIllness
+{
+	FNpcId Npc;
+	uint8  Disease = 0;                // position dans FHealthRules::Diseases
+	uint8  Severity = 0;               // EIllnessSeverity
+	uint8  CareHours = 0;              // heures de soin recues en tout
+	uint8  CareToday = 0;              // heures promises aujourd'hui (remis a zero chaque nuit)
+	int32  StartMinute = 0;            // la contagion ; la maladie se voit apres l'incubation
+	int32  EndMinute = 0;              // l'evenement IllnessEnd qui vaut encore
+};
+static_assert(sizeof(FSimIllness) == 16, "FSimIllness : 16 octets");
+
+struct FSimImmunity
+{
+	FNpcId Npc;
+	uint8  Disease = 0;
+	uint8  Pad[3] = {};
+	int32  UntilDay = 0;               // MAX_int32 : a vie
+};
+static_assert(sizeof(FSimImmunity) == 12, "FSimImmunity : 12 octets");
+
+// Une arrivee et ce qu'elle a fait : pour l'essai des epidemies et le rapport. Transitoire.
+struct FSimOutbreak
+{
+	int32 Disease = 0;
+	int32 Day = 0;
+	int32 Cases = 0;
+	int32 Deaths = 0;
+};
+
+// Qui a contamine qui. Transitoire : pour l'essai des epidemies.
+struct FSimInfection { FNpcId Npc; FNpcId From; int32 Minute = 0; int32 Disease = 0; };
+
+struct FHealthStats
+{
+	TArray<FSimInfection> Infections;  // From invalide : apportee par un voyageur
+	TArray<FSimOutbreak> Outbreaks;
+	int64 CareGiven = 0;
+	int64 CareByKin = 0;               // dont un parent, un enfant, un frere, une soeur ou le conjoint
+	int64 CareByHousemate = 0;
+	int64 CareByFriend = 0;            // ni parent, mais ami
+	int64 Avoided = 0;
+};
+
+VOXELAISIMULATIONMODULE_API bool  HealthOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const FSimIllness* FindIllness(const FSimWorld& World, FNpcId Id);
+/** Malade ET visible : l'incubation est passee. Nul sinon. */
+VOXELAISIMULATIONMODULE_API const FSimIllness* FindVisibleIllness(const FSimWorld& World, FNpcId Id);
+VOXELAISIMULATIONMODULE_API bool  IsImmune(const FSimWorld& World, FNpcId Id, int32 Disease);
+/** Faux si deja malade d'aussi grave, ou immunise. */
+VOXELAISIMULATIONMODULE_API bool  CatchDisease(FSimWorld& World, FNpcId Id, int32 Disease, FNpcId From = FNpcId());
+/** Fonction pure : la letalite, pour mille. CareHours / NeedHours : la part de soin recue. */
+VOXELAISIMULATIONMODULE_API int32 IllnessLethality(const FHealthRules& Rules, const FDiseaseDef& Def, int32 AgeYears, bool bHungry, int32 CareHours, int32 NeedHours);
+/** Rendement au travail : 1000 en bonne sante. */
+VOXELAISIMULATIONMODULE_API int32 HealthWorkPerMille(const FSimWorld& World, FNpcId Id);
+
+/** Vrai : la rencontre n'a pas lieu, l'un des deux evite l'autre. */
+VOXELAISIMULATIONMODULE_API bool  HealthAvoids(FSimWorld& World, FNpcId A, FNpcId B);
+VOXELAISIMULATIONMODULE_API void  HealthOnEncounter(FSimWorld& World, FNpcId A, FNpcId B);
+/** Vrai si quelqu'un de visiblement malade vit la : on n'y va pas en visite. */
+VOXELAISIMULATIONMODULE_API bool  IsSickHome(const FSimWorld& World, FLocationId Home);
+VOXELAISIMULATIONMODULE_API void  HealthVillageDay(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  HealthOnDailyLifeEnabled(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void  ExecuteIllnessEnd(FSimWorld& World, FNpcId Id);
+VOXELAISIMULATIONMODULE_API void  HealthOnDeath(FSimWorld& World, FNpcId Id);
+
+VOXELAISIMULATIONMODULE_API void  AddHealthOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options);
+/** Il part soigner : la veille du jour est prise, un autre n'ira pas pour rien. */
+VOXELAISIMULATIONMODULE_API void  HealthCareStart(FSimWorld& World, FNpcId Carer, FLocationId Where);
+VOXELAISIMULATIONMODULE_API bool  HealthCareEnd(FSimWorld& World, FNpcId Carer, FLocationId Where);
+
+VOXELAISIMULATIONMODULE_API bool    ValidateHealth(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeHealth(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatHealthSheet(const FSimWorld& World, FNpcId Id);
+
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimIllness& I);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimImmunity& I);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h` (modifié)

Les deux options, à la fin.

```diff
--- avant
+++ apres
@@ -33,4 +33,5 @@
 	Craft, Field, Help, Cook, Carry, Sleep, Eat, Relax, Idle, Visit, Flee,
 	Mourn, Binge, Quarrel, RunAway, Collapse,   // phase 7
+	Play, Care,                                 // phase 8
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSocial.h` (modifié)

La raison « il a eu ma part ».

```diff
--- avant
+++ apres
@@ -32,4 +32,5 @@
 	Separation    = 14,  // phase 8 : "il a quitte la maison"
 	FamilyAlliance = 15, // phase 8 : nos familles sont liees par un mariage
+	Inheritance   = 16,  // phase 8 : "il a eu ma part"
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTenure.h` (modifié)

Ces deux fonctions.

```diff
--- avant
+++ apres
@@ -189,4 +189,8 @@
 VOXELAISIMULATIONMODULE_API FNpcId HouseholdHead(const FSimWorld& World, FLocationId Home);
 VOXELAISIMULATIONMODULE_API const FSimLandChoice* FindLandChoice(const FSimWorld& World, FLocationId Home);
+/** Phase 8 : ce champ change de maison, avec ses outils, son grain et ses cultures (heritage). La nouvelle maison ne doit pas en avoir. */
+VOXELAISIMULATIONMODULE_API void TransferParcel(FSimWorld& World, int32 ParcelIndex, FLocationId NewHome, FNpcId Head);
+/** Phase 8 : deux heritiers veulent le meme champ. La negociation et l'arbitrage du village, sans rien de nouveau. Vrai : B l'emporte. */
+VOXELAISIMULATIONMODULE_API bool ArbitrateHeirs(FSimWorld& World, int32 ParcelIndex, FLocationId HomeA, FNpcId A, FLocationId HomeB, FNpcId B);
 
 // ---------- La terre qui change ----------
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les tableaux de la partie : seuls les malades et les cas particuliers ont une ligne.

```diff
--- avant
+++ apres
@@ -19,4 +19,6 @@
 #include "Sim/SimBond.h"
 #include "Sim/SimCouple.h"
+#include "Sim/SimHealth.h"
+#include "Sim/SimFamily.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -57,4 +59,6 @@
 	FServiceRules      Service;
 	FCoupleRules       Couple;
+	FHealthRules       Health;
+	FFamilyRules       Family;
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
@@ -82,4 +86,6 @@
 	FServiceRules        Service;
 	FCoupleRules         Couple;
+	FHealthRules         Health;
+	FFamilyRules         Family;
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
@@ -134,4 +140,12 @@
 	TArray<FSimCoupleStrain>     Strains;           // phase 8 : couples qui vont mal ou vivent separes, tries par PNJ
 	TArray<FSimCoupleChoice>     CoupleChoices;     // phase 8 : pourquoi, apres un refus des familles (dix ans)
+	TArray<FSimIllness>          Illnesses;         // phase 8B : les malades, tries par PNJ
+	TArray<FSimImmunity>         Immunities;        // phase 8B : triees par (PNJ, maladie)
+	TArray<FSimBirthDelay>       BirthDelays;       // phase 8B : naissances repoussees
+	TArray<FSimFiliation>        Filiations;        // phase 8B : enfants hors mariage
+	TArray<FSimCarer>            Carers;            // phase 8B : qui garde les petits aujourd'hui, tries par PNJ
+	TArray<FSimApprentice>       Apprentices;       // phase 8B : tries par PNJ
+	TArray<FNpcId>               OrphansAlone;      // phase 8B : enfants sans aucun grand chez eux
+	TArray<FSimInheritance>      Inheritances;      // phase 8B : les heritages et leurs raisons (vingt ans)
 
 	// ---------- Derive : jamais sauvegarde, reconstruit ----------
@@ -182,4 +196,6 @@
 	int32                        TripsLastNight = 0;        // trajets encore inscrits apres le nettoyage de la nuit
 	FCoupleStats                 CoupleStats;
+	FHealthStats                 HealthStats;
+	FFamilyStats                 FamilyStats;
 
 	VOXELAISIMULATIONMODULE_API FNpcRecord* FindNpc(FNpcId Id);
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

Les options pour couper ou isoler chaque morceau.

```diff
--- avant
+++ apres
@@ -105,4 +105,15 @@
 	Config.Bond.bServices = !FParse::Param(*Params, TEXT("noservice"));
 	Config.Couple.bEnabled = !FParse::Param(*Params, TEXT("nocouple"));
+	Config.Health.bEnabled = !FParse::Param(*Params, TEXT("nohealth"));
+	Config.Health.bPlagueArrives = !FParse::Param(*Params, TEXT("noplague"));       // -noplague : les bancs de comparaison
+	Config.Family.bEnabled = !FParse::Param(*Params, TEXT("nofamily"));
+	Config.Family.bCare = !FParse::Param(*Params, TEXT("nocare"));                  // la garde des petits, seule
+	Config.Family.bInheritance = !FParse::Param(*Params, TEXT("noinherit"));
+	if (!Config.Bond.bEnabled) { Config.Health.bEnabled = Config.Family.bEnabled = false; }   // -nobond : toute la phase 8 coupee
+	int32 Without = INDEX_NONE;                                                    // -without=2 : la variole n'arrive pas
+	if (FParse::Value(*Params, TEXT("without="), Without) && Config.Health.Diseases.IsValidIndex(Without)) { Config.Health.Diseases[Without].ArrivalEveryDays = 0; }
+	FParse::Value(*Params, TEXT("custom="), Config.Family.Custom);
+	FParse::Value(*Params, TEXT("taste="), Config.Family.TasteThreshold);
+	FParse::Value(*Params, TEXT("plaguemeet="), Config.Health.Diseases.Last().MeetPerMille);
 	if (LandKind != TEXT("none"))
 	{
@@ -214,7 +225,10 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeBonds(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeCouples(World));
-		int32 Counts[4] = {};                              // depuis le present : naissances, morts, mariages, morts de faim
-		for (const FChronicleEntry& E : World.Chronicle) { if (E.Time > PresentStart && (int32)E.Type < 4) { ++Counts[(int32)E.Type]; } }
-		UE_LOG(LogSimBench, Display, TEXT("Etat civil : %d naissances, %d morts, %d mariages, %d morts de faim"), Counts[0], Counts[1], Counts[2], Counts[3]);
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeHealth(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFamily(World));
+		int32 Counts[(int32)EChronicleType::Count] = {};                              // depuis le present : naissances, morts, mariages, morts de faim
+		for (const FChronicleEntry& E : World.Chronicle) { if (E.Time > PresentStart && (int32)E.Type < (int32)EChronicleType::Count) { ++Counts[(int32)E.Type]; } }
+		UE_LOG(LogSimBench, Display, TEXT("Etat civil : %d naissances, %d morts, %d mariages, %d morts de faim, %d de maladie, %d en couches"), Counts[0], Counts[1], Counts[2], Counts[3],
+			Counts[(int32)EChronicleType::Illness], Counts[(int32)EChronicleType::Childbirth]);
 		if (World.CoupleChoices.Num() > 0) { UE_LOG(LogSimBench, Display, TEXT("Un refus de famille (%u) :\n%s"), World.CoupleChoices.Last().Npc.Value, *FormatCoupleSheet(World, World.CoupleChoices.Last().Npc)); }
 		// Phase 8 : un adulte qui a des amis, et ses liens.
```
