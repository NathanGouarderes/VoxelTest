# Cours — phase 9B : voir, enquêter, prouver, juger

## 1. Le modèle mental, avec un exemple suivi

Un homme frappe Colin près du four, à 19 h.

1. **Voir.** `SightAct` est appelé par l'acte lui-même, une seule fois. Il cherche qui est assez près, à cette lumière.
2. **Reconnaître.** `RecognisePerMille` mélange la distance, la lumière et l'habitude de ce visage. Au-dessus de 600 : sûr. Entre 200 et 600 : il croit, et
   peut se tromper de voisin. **Celui qui se trompe est aussi sûr de lui.** En dessous : une silhouette, sans nom.
3. **Oublier la vérité.** Après `SightAct`, plus rien ne connaît l'auteur, sauf le livre fermé.
4. **Plainte.** Colin va voir le prévôt, ou pas (`Complain`).
5. **Enquête.** Trois personnes par jour. Chacune parle ou se tait selon son honneur, sa peur, et son lien avec l'accusé.
6. **Preuve.** Deux témoins directs, ou un aveu répété le lendemain. Rien d'autre.
7. **Peine**, et ceux qui l'apprennent en ont peur : `BelievedPunishment` change pour **eux**, pas pour tout le village.

## 2. La phrase la plus importante du code

```cpp
bool IsProven(int32 Direct, bool bConfessedTwice) { return Direct >= 2 || bConfessedTwice; }
```

Le juge ne sait pas qui est coupable, et **la fonction non plus** : elle ne reçoit pas la réponse. L'essai `NobodyKnowsWhy` le prouve autrement : il échange
le vrai coupable dans le livre fermé de 117 crimes. Aucune affaire ne change.

## 3. Un indice n'a jamais de nom

`FSimClue` porte une classe de taille, une couleur ou une sorte d'arme. Le prévôt compare cela à ce qu'il **voit** d'un suspect. Deux indices ne condamnent
pas : ils permettent d'interroger ou de demander un duel. Une plaie seule n'accuse personne, car tout le monde a un couteau.

## 4. Interroger durement

`ResistanceOf(courage, discipline, peur, culpabilité, pression, jours de cachot, …)`. **La formule ne reçoit pas « est-il coupable ? ».** Un innocent peureux avoue donc plus
vite qu'un coupable courageux. C'est ce que la règle de l'aveu répété corrige, à moitié. Aucun moins de 16 ans, aucun joueur, aucun texte détaillé.

## 5. Prévôt, sergents, juge : des fonctions, pas des métiers

`World.Offices` est une petite liste à part. En faire des métiers aurait changé le tirage des métiers, donc toute la population. L'essai `AppointKeepsPopulation` compare
trois empreintes connues.

## 6. Ce que la mesure dit

- Un seul témoin : 0 condamné sur 6. Deux : 6 sur 6. Un oui-dire : 0 sur 6.
- **Innocents parmi les condamnés : 0,1 %**, alors que le cahier espérait 5 à 20 %. La règle des deux témoins protège trop bien. Je n'ai rien forcé :
  affaiblir la preuve pour atteindre un chiffre aurait été un compteur déguisé. `InnocentCanFall` montre que l'erreur reste possible.
- La torture et le duel servent très peu : il y a peu d'affaires graves.

## 7. Choix écartés

- **Un événement par étape d'enquête.** Une étape par jour, avec le reste de la nuit du village, donne le même résultat et coûte moins.
- **Une caisse du seigneur séparée.** La halle paie déjà les gardes : elle reçoit les amendes.
- **Une chance d'erreur tirée au sort.** L'erreur doit venir d'un témoin qui s'est trompé, sinon on ne peut pas l'expliquer.

## 8. Chaque fichier, sa raison, son diff

### `Source/VoxelAIModule/Private/NpcCrimeCommands.cpp` (modifié)

`VoxelAI.Case` : qui a dit quoi, et pourquoi le juge a tranché.

```diff
--- avant
+++ apres
@@ -66,4 +66,16 @@
 	}
 
+	void NpcCrimeCase(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcCrimeRun(World, [Args](UNpcLandSubsystem*, FSimWorld* V)
+		{
+		if (Args.Num() > 0) { UE_LOG(LogNpcCrime, Display, TEXT("%s"), *FormatCase(*V, (uint32)FCString::Strtoui64(*Args[0], nullptr, 10))); return; }
+		UE_LOG(LogNpcCrime, Display, TEXT("%s"), *DescribeJustice(*V));
+		for (int32 k = FMath::Max(0, V->Cases.Num() - 5); k < V->Cases.Num(); ++k) { UE_LOG(LogNpcCrime, Display, TEXT("%s"), *FormatCase(*V, V->Cases[k].Id)); }
+		});
+	}
+
+	FAutoConsoleCommandWithWorldAndArgs GNpcCaseCommand(TEXT("VoxelAI.Case"), TEXT("Phase 9B : une affaire du prevot, qui a dit quoi, et pourquoi c'est prouve ou non (serveur). Usage : VoxelAI.Case [numero]."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeCase));
 	FAutoConsoleCommandWithWorldAndArgs GNpcGrudgeCommand(TEXT("VoxelAI.Grudge"), TEXT("Phase 9 : griefs d'un habitant (serveur). Usage : VoxelAI.Grudge [id] ou VoxelAI.Grudge <id> <cible> <force 1..1000>."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeGrudge));
```

### `Source/VoxelAISimulationModule/Private/Sim/SimConflict.cpp` (modifié)

La peur vient des peines que l'on a vues. Au cachot, on n'agit pas.

```diff
--- avant
+++ apres
@@ -284,4 +284,5 @@
 		const FNpcRecord* T = World.FindNpc(G.Target);
 		if (!H || !T) { return; }
+		if (World.Sentences.Num() > 0 && FindHeld(World, G.Holder)) { return; }   // phase 9B : au cachot
 		const bool bMissed = G.Has(GrievanceBit::Pending);
 		if (bMissed) { ++World.ConflictStats.Lost; }   // l'occasion n'est pas venue : il y repense a neuf
@@ -448,5 +449,5 @@
 		Out.Morale = C.StageGravity[S] * Virtue / 200;
 		// Medire n'est puni par personne : ni peur, ni souci des siens.
-		Out.Fear = S >= 2 ? C.FearOfPunishment * C.StageRisk[S] / CflOne : 0;
+		Out.Fear = S >= 2 ? BelievedPunishment(World, *H, C.FearOfPunishment) * C.StageRisk[S] / CflOne : 0;
 		Out.Dependants = S >= 2 ? Children : 0;
 		Out.Calm = FriendCalm * S / 5;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

Un prisonnier ne choisit plus son activité.

```diff
--- avant
+++ apres
@@ -350,5 +350,6 @@
 	// Etape 3 de l'ordre du tick : choisir. Ne lit que l'etat ecrit par les etapes precedentes.
 	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_ChooseActivity);
-	const FSimActivityChoice Choice = World.DailyLife.bUseUtility
+	const FSimActivityChoice Choice = World.Sentences.Num() > 0 && FindHeld(World, Id) ? HeldActivity(World, *R)   // phase 9B : il ne choisit plus
+		: World.DailyLife.bUseUtility
 		? ChooseActivityByUtility(World, *R, Rng)
 		: ChooseActivityDumb(World, *R);
@@ -469,4 +470,9 @@
 		break;
 
+	case ENpcActivity::Held:
+		HeldActivityEnd(World, Event.Primary);
+		R = World.FindNpc(Event.Primary);
+		break;
+
 	case ENpcActivity::Play:
 		FamilyPlayEnd(World, Event.Primary, FinishedAt);
@@ -878,5 +884,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError)) { return false; }
+	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError)) { return false; }
 
 	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
@@ -1051,4 +1057,5 @@
 	case ENpcActivity::Care:     return TEXT("Soigner");
 	case ENpcActivity::Steal:    return TEXT("Voler");
+	case ENpcActivity::Held:     return TEXT("Prisonnier");
 	default:                  return TEXT("?");
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

Une étape d'enquête par nuit.

```diff
--- avant
+++ apres
@@ -721,4 +721,5 @@
 	TheftVillageDay(World);                                    // phase 9 : les foyers constatent ce qui manque
 	PlotVillageDay(World);                                     // phase 9 : recherches, aveux
+	JusticeVillageDay(World);                                  // phase 9B : plaintes, enquetes, peines
 	ConflictVillageDay(World);                                 // phase 9 : le premier du mois, envies et griefs
 	EmptyDeadHomes(World);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimJustice.cpp` (nouveau fichier)

Toute la justice : fonctions, plaintes, questions, indices, pression, duel, peines.

```diff
--- avant
+++ apres
@@ -0,0 +1,888 @@
+#include "Sim/SimJustice.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimBond.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimEconomy.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimPlaces.h"
+#include "Sim/SimPlot.h"
+#include "Sim/SimSocial.h"
+#include "Sim/SimTalk.h"
+#include "Random/SimSeed.h"
+
+// Phase 9B : la justice. Noms prefixes "Jst". Ce fichier n'inclut PAS la verite des crimes.
+namespace
+{
+	constexpr int32 JstAdult = 16;
+
+	int32 JstToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 JstDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Justice), 500 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Key, A), B), (uint64)JstToday(World)));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	const FNpcRecord* JstLive(const FSimWorld& World, FNpcId Id)
+	{
+		const FNpcRecord* R = World.FindNpc(Id);
+		return R && IsSimulatedNpc(*R) ? R : nullptr;
+	}
+
+	bool JstAdultLive(const FSimWorld& World, FNpcId Id)
+	{
+		const FNpcRecord* R = JstLive(World, Id);
+		return R && R->GetAgeYears(World.Now) >= JstAdult;
+	}
+
+	FSimCase* JstCase(FSimWorld& World, uint32 Id) { return World.Cases.FindByPredicate([Id](const FSimCase& C) { return C.Id == Id; }); }
+
+	int32 JstNoteOf(const FSimWorld& World, const FNpcRecord& R)
+	{
+		return 2 * PersonalityAt(World, R, EPersonalityAxis::Discipline) + PersonalityAt(World, R, EPersonalityAxis::Courage) + 2 * ValueAt(World, R, ESimValue::Honour);
+	}
+
+	bool JstKin(const FNpcRecord& A, const FNpcRecord& B)
+	{
+		return A.State.Home == B.State.Home || A.State.Spouse == B.Identity.Id || A.Identity.Mother == B.Identity.Id || A.Identity.Father == B.Identity.Id
+			|| B.Identity.Mother == A.Identity.Id || B.Identity.Father == A.Identity.Id || (A.Identity.Mother.IsValid() && A.Identity.Mother == B.Identity.Mother);
+	}
+
+	void JstDeposit(FSimWorld& World, FSimCase& C, FNpcId By, FNpcId Against, EDepositionKind Kind, int32 Weight)
+	{
+		FSimDeposition D;
+		D.By = By;
+		D.Against = Against;
+		D.Day = JstToday(World);
+		D.Kind = (uint8)Kind;
+		D.Weight = (int16)FMath::Clamp(Weight, -30000, 30000);
+		C.Deposits.Add(D);
+	}
+
+	// Ajoute du poids a un suspect. Un septieme remplace le plus faible. Un moins de 16 ans n'est jamais accuse.
+	FSimSuspect* JstSuspect(FSimWorld& World, FSimCase& C, FNpcId Npc, int32 Weight)
+	{
+		if (!JstAdultLive(World, Npc) || Npc == C.Victim) { return nullptr; }
+		int32 At = C.Suspects.IndexOfByPredicate([Npc](const FSimSuspect& S) { return S.Npc == Npc; });
+		if (At == INDEX_NONE)
+		{
+			if (C.Suspects.Num() >= World.Justice.MaxSuspects)
+			{
+				int32 Weakest = 0;
+				for (int32 k = 1; k < C.Suspects.Num(); ++k) { if (C.Suspects[k].Weight < C.Suspects[Weakest].Weight) { Weakest = k; } }
+				if (C.Suspects[Weakest].Weight >= Weight) { return nullptr; }
+				C.Suspects.RemoveAt(Weakest);
+			}
+			FSimSuspect S;
+			S.Npc = Npc;
+			At = C.Suspects.Add(S);
+		}
+		C.Suspects[At].Weight += Weight;
+		return &C.Suspects[At];
+	}
+
+	void JstDirect(FSimWorld& World, FSimCase& C, FNpcId By, FNpcId Against, int32 Trust)
+	{
+		const int32 Weight = World.Justice.WeightDirect * Trust / 1000;
+		JstDeposit(World, C, By, Against, EDepositionKind::Direct, Weight);
+		if (FSimSuspect* X = JstSuspect(World, C, Against, Weight)) { X->Direct = (uint8)FMath::Min(250, X->Direct + 1); }
+	}
+
+	void JstAskLater(FSimCase& C, FNpcId Who)
+	{
+		if (Who.IsValid() && !C.Asked.Contains(Who) && !C.ToAsk.Contains(Who) && C.ToAsk.Num() < 60) { C.ToAsk.Add(Who); }
+	}
+
+	// Un habitant devant le prevot. Il ne donne que ce qui est dans SON carnet ; ou il se tait ; ou il ment.
+	void JstAsk(FSimWorld& World, FSimCase& C, FNpcId Who, FNpcId Provost)
+	{
+		const FJusticeRules& J = World.Justice;
+		FJusticeStats& S = World.JusticeStats;
+		C.Asked.Add(Who);
+		const FNpcRecord* R = JstLive(World, Who);
+		const FNpcRecord* Victim = World.FindNpc(C.Victim);
+		if (!R || !Victim || R->GetAgeYears(World.Now) < JstAdult) { return; }
+		++S.Asked;
+		const int32 Trust = FMath::Clamp(TrustPerMille(World, Provost, Who) + (GetOpinion(World, Provost, Who, World.Now) > 40 ? 100 : 0), 200, 1000);
+		const int32 Honour = ValueAt(World, *R, ESimValue::Honour), Faith = ValueAt(World, *R, ESimValue::Faith);
+
+		// Accuser a tort, expres : rare, et contre quelqu'un qu'il hait. Le prevot croit entendre un temoin.
+		if (Honour <= J.LieHonour)
+		{
+			for (const FSimGrievance& G : World.Grievances)
+			{
+				if (G.Holder != Who || G.Force < J.LieForce || !JstAdultLive(World, G.Target) || G.Target == C.Victim || JstDraw(World, 1, Who.Value, C.Id) >= J.LiePerMille) { continue; }
+				++S.Lies;
+				JstDirect(World, C, Who, G.Target, Trust);
+				return;
+			}
+		}
+
+		const int32 At = (int32)(R - World.Population.GetData());
+		if (!World.Facts.IsValidIndex(At)) { return; }
+		for (const FSimFact& F : World.Facts[At])
+		{
+			if (F.Object != C.Victim.Value || F.Subject == Who) { continue; }
+			const bool bAct = (F.Type == C.Fact || (C.Fact == EFactType::Killed && F.Type == EFactType::Struck)) && FMath::Abs(FactDay(*R, F) - C.EventDay) <= 2;
+			const bool bOld = !bAct && (F.Type == EFactType::Threatened || F.Type == EFactType::Struck || F.Type == EFactType::Stole);
+			const bool bDirect = bAct && F.Source == Who && F.Relays() == 0;
+			const FNpcRecord* Named = JstLive(World, F.Subject);
+			if ((!bAct && !bOld) || !Named || (!bDirect && F.Certainty() < J.HearsayFrom)) { continue; }
+
+			// Parler ou se taire : honneur, foi, confiance dans le prevot ; contre le lien avec le coupable, et la peur de lui.
+			const bool bNamedKin = JstKin(*R, *Named);
+			const int32 Speak = 500 + 3 * Honour + 2 * Faith + 2 * GetOpinion(World, Who, Provost, World.Now) + (JstKin(*R, *Victim) ? 400 : 0);
+			const int32 Silence = 300 + 4 * FMath::Max(0, GetOpinion(World, Who, F.Subject, World.Now)) + (bNamedKin ? 600 : 0)
+				+ 2 * FMath::Max(0, PersonalityAt(World, *Named, EPersonalityAxis::Aggressiveness)) - 2 * PersonalityAt(World, *R, EPersonalityAxis::Courage);
+			if (Silence > Speak)
+			{
+				++S.Silent;
+				// Se taire peut rapporter.
+				if (bDirect && Honour <= 20 && !bNamedKin && ValueAt(World, *R, ESimValue::Money) >= 60 && JstDraw(World, 2, Who.Value, F.Subject.Value) < J.BlackmailPerMille
+					&& !World.Blackmails.ContainsByPredicate([&](const FSimBlackmail& B) { return B.By == Who && B.Payer == F.Subject; }))
+				{
+					World.Blackmails.Add({ Who, F.Subject, JstToday(World) + 1, JstToday(World) + 1 + 30 * J.BlackmailMonths });
+					++S.Blackmails;
+				}
+				continue;
+			}
+			if (bDirect) { JstDirect(World, C, Who, F.Subject, Trust); }
+			else if (bAct)
+			{
+				JstDeposit(World, C, Who, F.Subject, EDepositionKind::Hearsay, J.WeightHearsay * Trust / 1000);
+				JstSuspect(World, C, F.Subject, J.WeightHearsay * Trust / 1000);
+				JstAskLater(C, F.Source);                         // « qui te l'a dit ? » : on remonte la rumeur
+			}
+			else if (!C.Deposits.ContainsByPredicate([&F](const FSimDeposition& D) { return D.Kind == (uint8)EDepositionKind::KnownConflict && D.Against == F.Subject; }))
+			{
+				JstDeposit(World, C, Who, F.Subject, EDepositionKind::KnownConflict, J.WeightConflict);
+				JstSuspect(World, C, F.Subject, J.WeightConflict);
+			}
+		}
+	}
+
+	// Les indices contre ce que le prevot VOIT d'un suspect.
+	void JstCompareClues(FSimWorld& World, FSimCase& C, FNpcId Provost)
+	{
+		for (FSimSuspect& X : C.Suspects)
+		{
+			const FNpcRecord* R = JstLive(World, X.Npc);
+			if (!R) { continue; }
+			X.Clues = 0;
+			for (const FSimClue& K : C.Clues)
+			{
+				int32 W = 0;                                      // une plaie seule n'accuse personne : tout le monde a un couteau
+				if (K.Kind == (uint8)EClueKind::Footprint) { W = FootprintClass(World, *R) == K.Value ? (K.Value >= 16 ? 150 : 50) : -50; }
+				else if (K.Kind == (uint8)EClueKind::Cloth) { W = ClothColour(World, X.Npc) == K.Value ? 100 : -50; }
+				if (W == 0) { continue; }
+				X.Weight += W;
+				X.Clues += W >= 100 ? 1 : 0;
+				JstDeposit(World, C, Provost, X.Npc, EDepositionKind::Clue, W);
+			}
+			// Une plaie fraiche, sans explication.
+			if (C.Fact == EFactType::Killed || C.Fact == EFactType::Struck)
+			{
+				for (const FSimInjury& I : World.Injuries)
+				{
+					if (I.Npc != X.Npc || FMath::Abs(I.StartMinute / (24 * 60) - C.EventDay) > 1) { continue; }
+					X.Weight += 150;
+					++X.Clues;
+					JstDeposit(World, C, Provost, X.Npc, EDepositionKind::Clue, 150);
+					break;
+				}
+			}
+			// « Il etait a la maison. » Un proche le dit s'il l'aime, meme si c'est faux. Le prevot le croit a moitie.
+			for (const FNpcRecord& O : World.Population)
+			{
+				if (O.State.Home != R->State.Home || O.Identity.Id == X.Npc || !IsSimulatedNpc(O) || O.GetAgeYears(World.Now) < JstAdult) { continue; }
+				const bool bKnows = FindFact(World, O.Identity.Id, C.Fact, X.Npc, C.Victim.Value) != nullptr;
+				if ((bKnows && ValueAt(World, O, ESimValue::Honour) > 50) || GetOpinion(World, O.Identity.Id, X.Npc, World.Now) < 0) { continue; }
+				const int32 W = World.Justice.WeightAlibi * TrustPerMille(World, Provost, O.Identity.Id) / 2000;
+				X.Weight += W;
+				JstDeposit(World, C, O.Identity.Id, X.Npc, EDepositionKind::Alibi, W);
+				break;
+			}
+		}
+	}
+
+	void JstHold(FSimWorld& World, FNpcId Npc, ESentence Kind, int32 Days, uint32 Case)
+	{
+		World.Sentences.RemoveAll([Npc](const FSimSentence& S) { return S.Npc == Npc; });
+		FSimSentence S;
+		S.Npc = Npc;
+		S.Case = Case;
+		S.SinceDay = JstToday(World);
+		S.UntilDay = S.SinceDay + FMath::Clamp(Days, 1, 90);
+		S.Kind = (uint8)Kind;
+		World.Sentences.Add(S);
+		const FNpcRecord* R = JstLive(World, Npc);
+		if (!R || R->State.Activity.Type == ENpcActivity::None) { return; }
+		InterruptActivity(World, Npc);
+		R = World.FindNpc(Npc);
+		if (R && R->State.Activity.Type == ENpcActivity::None) { BeginChosenActivity(World, Npc, HeldActivity(World, *R)); }
+	}
+
+	void JstRelease(FSimWorld& World, FNpcId Npc)
+	{
+		if (World.Sentences.RemoveAll([Npc](const FSimSentence& S) { return S.Npc == Npc; }) == 0) { return; }
+		const FNpcRecord* R = JstLive(World, Npc);
+		if (!R || R->State.Activity.Type != ENpcActivity::Held) { return; }   // il dort : il choisira au reveil
+		InterruptActivity(World, Npc);
+		R = World.FindNpc(Npc);
+		if (!R || R->State.Activity.Type != ENpcActivity::None) { return; }
+		FSimActivityChoice Home;
+		Home.Location = R->State.Home;
+		Home.DurationMinutes = 30;
+		BeginChosenActivity(World, Npc, Home);
+	}
+
+	// Ceux qui l'apprennent tout de suite : la maison, les voisins, le plaignant, et la foule. Les autres par la rumeur.
+	void JstProclaim(FSimWorld& World, const FSimCase& C, bool bCrowd)
+	{
+		const FNpcRecord* A = World.FindNpc(C.Accused);
+		if (!A) { return; }
+		TArray<FNpcId> Crowd;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (Crowd.Num() >= World.Justice.CrowdMax) { break; }
+			const FNpcId Id = R.Identity.Id;
+			if (!IsSimulatedNpc(R) || Id == C.Accused || R.GetAgeYears(World.Now) < JstAdult) { continue; }   // aucun enfant n'est amene
+			if (Id == C.Plaintiff || FamiliarityPerMille(World, Id, C.Accused) >= 1000 || (bCrowd && JstDraw(World, 3, Id.Value, C.Id) < 150)) { Crowd.Add(Id); }
+		}
+		for (const FNpcId Id : Crowd)
+		{
+			WitnessFact(World, Id, EFactType::JudgedGuilty, C.Accused, 0, 900);
+			if (!bCrowd) { continue; }
+			AddFeeling(World, Id, EEmotion::Fear, 150, EFeelingCause::Danger, 0);
+			if (GetOpinion(World, Id, C.Accused, World.Now) > 20) { AddFeeling(World, Id, EEmotion::Grief, 200, EFeelingCause::Danger, 0); }
+		}
+	}
+
+	void JstClose(FSimWorld& World, FSimCase& C, EVerdict Verdict)
+	{
+		C.Stage = (uint8)ECaseStage::Closed;
+		C.Verdict = (uint8)Verdict;
+		C.CloseDay = JstToday(World);
+		if (Verdict == EVerdict::Guilty) { return; }
+		(Verdict == EVerdict::Freed ? World.JusticeStats.Freed : World.JusticeStats.Unsolved) += 1;
+		if (C.Accused.IsValid()) { JstRelease(World, C.Accused); }
+		// La justice a echoue : la famille n'oublie pas celui qu'ELLE croit coupable.
+		if (!C.Grave) { return; }
+		const FNpcRecord* V = World.FindNpc(C.Victim);
+		for (FSimGrievance& G : World.Grievances)
+		{
+			const FNpcRecord* H = JstLive(World, G.Holder);
+			if (V && H && C.Suspects.ContainsByPredicate([&G](const FSimSuspect& X) { return X.Npc == G.Target; }) && (G.Holder == C.Victim || JstKin(*H, *V))) { G.Force = (int16)FMath::Min(1000, G.Force + 200); }
+		}
+	}
+
+	int64 JstPriceDays(const FSimWorld& World, int32 Days) { return (int64)Days * World.Economy.TownWagePerDay * PriceLevel(World) / 1000; }
+
+	// Section 13 : 0 a 1000.
+	int32 JstSeverity(const FSimWorld& World, const FSimCase& C, const FNpcRecord& Judge, const FNpcRecord& A)
+	{
+		int32 Mercy = A.State.HungryDays > 0 ? 300 : 0;
+		for (const FNpcRecord& R : World.Population) { if (R.State.Home == A.State.Home && IsSimulatedNpc(R) && R.GetAgeYears(World.Now) < 14) { Mercy += 200; break; } }
+		int32 Again = 0;
+		for (const FSimCase& X : World.Cases) { Again += X.Id != C.Id && X.Accused == C.Accused && X.Verdict == (uint8)EVerdict::Guilty && !X.bOverturned ? 1 : 0; }
+		int32 Severity = 500 + 2 * PersonalityAt(World, Judge, EPersonalityAxis::Discipline) - Mercy + 150 * Again
+			- 2 * GetOpinion(World, Judge.Identity.Id, C.Accused, World.Now) + (GetOpinion(World, Judge.Identity.Id, C.Victim, World.Now) >= 40 ? 200 : 0);
+		if (C.Grave)                                             // le seigneur ecoute quelques habitants
+		{
+			int32 Sum = 0, Heard = 0;
+			for (const FSimOffice& O : World.Offices) { if (O.Npc != Judge.Identity.Id && O.Npc != C.Accused) { Sum -= GetOpinion(World, O.Npc, C.Accused, World.Now); ++Heard; } }
+			Severity += Heard > 0 ? Sum / Heard : 0;
+		}
+		return FMath::Clamp(Severity, 0, 1000);
+	}
+
+	// La victime d'abord, la halle ensuite. Renvoie false s'il n'a rien : il ira au pilori.
+	bool JstFine(FSimWorld& World, const FSimCase& C, int64 Amount)
+	{
+		const FNpcRecord* A = World.FindNpc(C.Accused);
+		const FNpcRecord* V = World.FindNpc(C.Victim);
+		FSimLocation* From = A ? SimStock::Find(World, A->State.Home) : nullptr;
+		FSimLocation* To = V ? SimStock::Find(World, V->State.Home) : nullptr;
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		if (!From || From->Money <= 0) { return false; }
+		Amount = FMath::Min(Amount, From->Money);
+		World.JusticeStats.FinesPaid += Amount;
+		const int64 Back = To && To != From ? FMath::Min<int64>(Amount, C.Value) : 0;
+		if (Back > 0) { PayMoney(*From, *To, Back); }
+		if (Hall && Hall != From && Amount > Back) { PayMoney(*From, *Hall, Amount - Back); }
+		return true;
+	}
+
+	void JstSentence(FSimWorld& World, uint32 CaseId)
+	{
+		FSimCase* C = JstCase(World, CaseId);
+		const FNpcRecord* A = C ? JstLive(World, C->Accused) : nullptr;
+		if (!C) { return; }
+		if (!A) { JstClose(World, *C, EVerdict::Unsolved); return; }
+		FJusticeStats& S = World.JusticeStats;
+		const FNpcRecord* Judge = JstLive(World, FindOffice(World, EOffice::Judge));
+		const int32 Severity = Judge ? JstSeverity(World, *C, *Judge, *A) : 500;
+		const bool bHungry = A->State.HungryDays > 0;
+		ESentence Kind = ESentence::Fine;
+		int32 Days = 0;
+		switch (C->Fact)
+		{
+		case EFactType::Stole:
+			Kind = bHungry && Severity < 500 ? ESentence::Restore : Severity < 600 ? ESentence::Fine : ESentence::Pillory;
+			Days = 1 + Severity / 400;
+			break;
+		case EFactType::Killed:
+			Kind = Severity < 500 ? ESentence::Banish : ESentence::Death;
+			break;
+		case EFactType::SetFire:
+			Kind = Severity < 500 ? ESentence::Jail : Severity < 850 ? ESentence::Banish : ESentence::Death;
+			Days = 90;
+			break;
+		default:
+			Kind = C->Grave || Severity >= 600 ? ESentence::Jail : ESentence::Fine;
+			Days = C->Grave ? 90 : 30;
+			break;
+		}
+		const FNpcId Accused = C->Accused;
+		++S.Guilty;
+		JstClose(World, *C, EVerdict::Guilty);
+		if (Kind == ESentence::Restore || Kind == ESentence::Fine)
+		{
+			if (!JstFine(World, *C, Kind == ESentence::Restore ? C->Value : C->Value + JstPriceDays(World, 10 + Severity / 50))) { Kind = ESentence::Pillory; Days = 1; }
+			else { JstRelease(World, Accused); }
+		}
+		C->Sentence = (uint8)Kind;
+		++S.Sentences[C->Sentence];
+		AddFeeling(World, Accused, EEmotion::Shame, Kind == ESentence::Pillory ? 700 : 350, EFeelingCause::Danger, 0);
+		for (FSimGrievance& G : World.Grievances) { if ((G.Holder == C->Victim || G.Holder == C->Plaintiff) && G.Target == Accused) { G.Force = (int16)(G.Force * 6 / 10); } }   // il a obtenu quelque chose
+		JstProclaim(World, *C, Kind == ESentence::Pillory || Kind == ESentence::Death);
+		if (Kind == ESentence::Death && IsAllowedTarget(World, FindOffice(World, EOffice::Provost), Accused, EViolenceKind::Execute))
+		{
+			World.Sentences.RemoveAll([Accused](const FSimSentence& X) { return X.Npc == Accused; });
+			KillNpc(World, Accused, EChronicleType::Execution);
+			return;
+		}
+		if (Kind == ESentence::Death || Kind == ESentence::Banish) { Days = 90; Kind = ESentence::Jail; }   // 9C : il partira ; en attendant, le cachot
+		if (Kind == ESentence::Pillory || Kind == ESentence::Jail) { JstHold(World, Accused, Kind, Days, CaseId); }
+	}
+
+	// Il a cede : il dit oui, et parfois il donne un nom, au hasard de ses haines.
+	void JstYield(FSimWorld& World, FSimCase& C)
+	{
+		C.Confessed = 1;
+		JstDeposit(World, C, C.Accused, C.Accused, EDepositionKind::Confession, 0);
+		if (!C.Grave || C.Means < 1 || JstDraw(World, 5, C.Id, C.Sessions) >= 300) { return; }
+		const FSimGrievance* Worst = nullptr;
+		for (const FSimGrievance& G : World.Grievances) { if (G.Holder == C.Accused && G.Target != C.Victim && JstAdultLive(World, G.Target) && (!Worst || G.Force > Worst->Force)) { Worst = &G; } }
+		if (!Worst) { return; }
+		JstDeposit(World, C, C.Accused, Worst->Target, EDepositionKind::NamedByAccused, World.Justice.WeightHearsay);
+		JstSuspect(World, C, Worst->Target, World.Justice.WeightHearsay);
+	}
+
+	void JstPressure(FSimWorld& World, uint32 CaseId)
+	{
+		FSimCase* C = JstCase(World, CaseId);
+		const FJusticeRules& J = World.Justice;
+		FJusticeStats& S = World.JusticeStats;
+		const int32 Today = JstToday(World);
+		const FNpcRecord* A = JstLive(World, C->Accused);
+		const FNpcRecord* Judge = JstLive(World, FindOffice(World, EOffice::Judge));
+		if (!A || !Judge) { JstClose(World, *C, EVerdict::Unsolved); return; }
+
+		if (C->Confessed == 1)                                   // le lendemain, hors de la salle : le repete-t-il ?
+		{
+			const int32 Recant = 350 + 3 * PersonalityAt(World, *A, EPersonalityAxis::Courage) - EmotionLevel(World, *A, EEmotion::Guilt) / 2;
+			if (JstDraw(World, 6, C->Accused.Value, C->Id) >= Recant)
+			{
+				C->Confessed = 2;
+				++S.ByConfession;
+				JstSentence(World, CaseId);
+				return;
+			}
+			++S.Recanted;
+			C->Confessed = 0;
+			JstDeposit(World, *C, C->Accused, C->Accused, EDepositionKind::Denial, 0);
+			if (PersonalityAt(World, *Judge, EPersonalityAxis::Aggressiveness) < 0) { JstClose(World, *C, EVerdict::Freed); return; }
+		}
+		if (C->Sessions >= J.MaxSessions) { JstClose(World, *C, EVerdict::Freed); return; }
+
+		// Le moyen : le juge choisit. Son honneur ou sa foi peut refuser la torture.
+		int32 Means = FMath::Min<int32>(C->Sessions, 1);
+		if (C->Sessions == 2 && C->Grave)
+		{
+			const int32 Hard = 200 + 2 * PersonalityAt(World, *Judge, EPersonalityAxis::Aggressiveness) + PersonalityAt(World, *Judge, EPersonalityAxis::Discipline);
+			const int32 Soft = 2 * ValueAt(World, *Judge, ESimValue::Honour) + ValueAt(World, *Judge, ESimValue::Faith);
+			if (Hard > Soft && IsAllowedTarget(World, Judge->Identity.Id, C->Accused, EViolenceKind::Torture)) { Means = 2; }
+			else { ++S.TortureRefused; }
+		}
+		C->Means = (uint8)Means;
+		++C->Sessions;
+		++S.Sessions;
+		AddFeeling(World, C->Accused, EEmotion::Fear, 150 + 150 * Means, EFeelingCause::Danger, 0);
+		if (Means == 2)
+		{
+			++S.Tortures;
+			AddInjury(World, C->Accused, JstDraw(World, 7, C->Id, 1, 1) ? EFightPart::Arm : EFightPart::Leg, JstDraw(World, 7, C->Id, 2) < 300 ? EWoundSeverity::Strong : EWoundSeverity::Light, EFightWeapon::Stick);
+			if (JstDraw(World, 7, C->Id, 3) < J.TortureDeath)
+			{
+				++S.DiedInRoom;
+				const FNpcId Dead = C->Accused;
+				JstClose(World, *C, EVerdict::Unsolved);
+				KillNpc(World, Dead, EChronicleType::Wounds);
+				return;
+			}
+		}
+		A = World.FindNpc(C->Accused);
+		const FSimSentence* Held = FindHeld(World, C->Accused);
+		const int32 Res = ResistanceOf(PersonalityAt(World, *A, EPersonalityAxis::Courage), PersonalityAt(World, *A, EPersonalityAxis::Discipline),
+			EmotionLevel(World, *A, EEmotion::Fear), EmotionLevel(World, *A, EEmotion::Guilt), J.Pressure[Means], Held ? Today - Held->SinceDay : 0, J.JailDaySoftens);
+		C->NextDay = Today + (Res < 0 ? 1 : 2);                  // un jour de repos entre deux seances
+		if (Res < 0) { JstYield(World, *C); }
+	}
+
+	// Vieux, malade ou blesse : le proche le plus attache se bat pour lui.
+	FNpcId JstChampion(const FSimWorld& World, FNpcId Id)
+	{
+		const FNpcRecord* R = JstLive(World, Id);
+		if (!R) { return FNpcId(); }
+		const int32 Age = R->GetAgeYears(World.Now);
+		if (Age >= 18 && Age < 60 && !IsBedridden(World, Id)) { return Id; }
+		FNpcId Best;
+		int32 Most = 49;
+		for (const FNpcRecord& O : World.Population)
+		{
+			const int32 Years = IsSimulatedNpc(O) ? O.GetAgeYears(World.Now) : 0;
+			if (Years < 18 || Years > 50 || O.Identity.Id == Id || IsBedridden(World, O.Identity.Id) || FindHeld(World, O.Identity.Id)) { continue; }
+			const int32 Likes = GetOpinion(World, O.Identity.Id, Id, World.Now);
+			if (Likes > Most) { Most = Likes; Best = O.Identity.Id; }
+		}
+		return Best;
+	}
+
+	void JstDuel(FSimWorld& World, uint32 CaseId)
+	{
+		FSimCase* C = JstCase(World, CaseId);
+		FJusticeStats& S = World.JusticeStats;
+		const FNpcRecord* Accused = JstLive(World, C->Accused);
+		const FNpcId A = JstChampion(World, C->Plaintiff), B = JstChampion(World, C->Accused);
+		if (!Accused || !A.IsValid() || !B.IsValid() || A == B || !IsAllowedTarget(World, A, B, EViolenceKind::Assault)) { JstClose(World, *C, EVerdict::Freed); return; }
+		// Section 12.4 : saboter l'arme de l'autre. L'inspection le voit une fois sur deux, et c'est perdu d'avance.
+		const bool bCheat = ValueAt(World, *Accused, ESimValue::Honour) <= 20 && JstDraw(World, 8, CaseId, 0) < 200;
+		const bool bCaught = bCheat && JstDraw(World, 8, CaseId, 1) < 500;
+		S.Cheats += bCheat ? 1 : 0;
+		bool bLost = true;
+		if (!bCaught)
+		{
+			++S.Duels;
+			const EFightEnd End = FightNow(World, A, B, C->Where, EFightIntent::Duel, bCheat ? EFightWeapon::Stick : EFightWeapon::Blade, EFightWeapon::Blade, false);
+			bLost = End == EFightEnd::BFled || End == EFightEnd::BYielded || End == EFightEnd::BDown || End == EFightEnd::BDead;
+		}
+		C = JstCase(World, CaseId);
+		if (bLost) { ++S.ByDuel; JstSentence(World, CaseId); return; }
+		const FNpcId Winner = C->Accused, Loser = C->Plaintiff;
+		JstClose(World, *C, EVerdict::Freed);                    // aux yeux de tous, il a dit vrai, et l'autre a menti
+		if (!JstLive(World, Winner) || !JstLive(World, Loser)) { return; }
+		WitnessFact(World, Winner, EFactType::FalseWitness, Loser, Winner.Value, 900);
+		AddGrievance(World, Winner, Loser, EGrievanceCause::Threat, 400);
+	}
+
+	void JstDecide(FSimWorld& World, uint32 CaseId, FNpcId Provost)
+	{
+		FSimCase* C = JstCase(World, CaseId);
+		const FJusticeRules& J = World.Justice;
+		FJusticeStats& S = World.JusticeStats;
+		JstCompareClues(World, *C, Provost);
+		FSimSuspect* Best = nullptr;
+		for (FSimSuspect& X : C->Suspects)
+		{
+			if (JstAdultLive(World, X.Npc) && (!Best || X.Weight > Best->Weight || (X.Weight == Best->Weight && X.Npc.Value < Best->Npc.Value))) { Best = &X; }
+		}
+		if (!Best || Best->Weight <= 0) { JstClose(World, *C, EVerdict::Unsolved); return; }
+		C->Accused = Best->Npc;
+
+		// Un pot-de-vin : il en a les moyens, et le prevot est de ceux qui prennent. Un temoin est « oublie ».
+		const FNpcRecord* A = World.FindNpc(C->Accused);
+		const FNpcRecord* P = JstLive(World, Provost);
+		FSimLocation* From = SimStock::Find(World, A->State.Home);
+		FSimLocation* To = P ? SimStock::Find(World, P->State.Home) : nullptr;
+		const int64 Price = JstPriceDays(World, C->Grave ? 60 : 15);
+		if (From && To && From != To && From->Money > 2 * Price && ValueAt(World, *A, ESimValue::Honour) <= 50 && ValueAt(World, *P, ESimValue::Honour) <= J.BribeHonour
+			&& ValueAt(World, *P, ESimValue::Money) >= J.BribeMoney && JstDraw(World, 9, CaseId, C->Accused.Value) < J.BribePerMille)
+		{
+			PayMoney(*From, *To, Price);
+			++S.Bribes;
+			S.BribeMoney += Price;
+			JstDeposit(World, *C, C->Accused, Provost, EDepositionKind::Bribe, 0);
+			Best->Direct = Best->Direct > 0 ? Best->Direct - 1 : 0;
+			Best->Clues = 0;
+		}
+
+		if (IsProven(Best->Direct, false)) { ++S.ByWitness; JstSentence(World, CaseId); return; }
+		if (!IsHalfProof(Best->Direct, Best->Clues)) { JstClose(World, *C, EVerdict::Unsolved); return; }
+
+		// Demi-preuve : le duel si l'affaire est grave et que les parties le veulent ; sinon, la salle.
+		const bool bPair = JstAdultLive(World, C->Plaintiff) && C->Plaintiff != C->Accused && IsAllowedTarget(World, C->Plaintiff, C->Accused, EViolenceKind::Assault);
+		const bool bDuel = C->Grave && bPair && JstDraw(World, 10, CaseId, C->Plaintiff.Value) < J.DuelPerMille;
+		C->Stage = (uint8)(bDuel ? ECaseStage::Duel : ECaseStage::Pressure);
+		C->NextDay = JstToday(World) + (bDuel ? 7 + JstDraw(World, 11, CaseId, 0, 7) : 1);
+		if (C->Grave) { JstHold(World, C->Accused, ESentence::Custody, 20, CaseId); }
+	}
+
+	void JstInquiry(FSimWorld& World, uint32 CaseId, FNpcId Provost)
+	{
+		FSimCase* C = JstCase(World, CaseId);
+		const FJusticeRules& J = World.Justice;
+		if (!C->bSearched)
+		{
+			C->bSearched = 1;
+			for (int32 k = 0; k < World.Clues.Num() && C->Clues.Num() < 4; ++k)
+			{
+				const FSimClue& K = World.Clues[k];
+				if (FMath::Abs(K.Day - C->EventDay) > 1 || FMath::Max(FMath::Abs(K.Meters.X - C->Meters.X), FMath::Abs(K.Meters.Y - C->Meters.Y)) > 40) { continue; }
+				if (JstDraw(World, 12, CaseId, (uint64)k, 99) < K.Strength) { C->Clues.Add(K); }
+			}
+		}
+		for (int32 k = 0; k < J.AskPerDay && C->ToAsk.Num() > 0; ++k)
+		{
+			const FNpcId Who = C->ToAsk[0];
+			C->ToAsk.RemoveAt(0);
+			JstAsk(World, *C, Who, Provost);                      // le prevot compris : il peut avoir vu lui-meme
+		}
+		const bool bProof = C->Suspects.ContainsByPredicate([](const FSimSuspect& X) { return IsProven(X.Direct, false); });
+		if (bProof || C->ToAsk.Num() == 0 || JstToday(World) - C->OpenDay >= J.InquiryDays) { JstDecide(World, CaseId, Provost); }
+	}
+
+	// Un aveu libre (phase 9A). Si un autre avait ete condamne, l'erreur est connue de tous.
+	void JstHearConfessions(FSimWorld& World)
+	{
+		const TArray<FSimConfession> Said = World.Confessions;    // copie : une peine peut tuer
+		for (const FSimConfession& X : Said)
+		{
+			FSimCase* C = World.Cases.FindByPredicate([&X](const FSimCase& K) { return K.Victim == X.Victim && K.Fact == EFactType::Killed; });
+			if (!C || !JstAdultLive(World, X.Npc) || C->Confessed == 2) { continue; }
+			if (C->Verdict == (uint8)EVerdict::Guilty && C->Accused != X.Npc)
+			{
+				C->bOverturned = 1;
+				++World.JusticeStats.Overturned;
+				const FNpcId Wrong = C->Accused, Judge = FindOffice(World, EOffice::Judge);
+				JstRelease(World, Wrong);
+				const FNpcRecord* W = World.FindNpc(Wrong);
+				TArray<FNpcId> Kin;
+				for (const FNpcRecord& R : World.Population) { if (W && Judge.IsValid() && IsSimulatedNpc(R) && R.Identity.Id != Wrong && R.Identity.Id != Judge && R.GetAgeYears(World.Now) >= JstAdult && JstKin(R, *W)) { Kin.Add(R.Identity.Id); } }
+				for (const FNpcId K : Kin) { AddGrievance(World, K, Judge, W->State.bAlive ? EGrievanceCause::Threat : EGrievanceCause::KinKilled, W->State.bAlive ? 400 : 800); }
+			}
+			else if (C->Verdict == (uint8)EVerdict::Guilty) { continue; }
+			C->Accused = X.Npc;
+			C->Confessed = 2;
+			JstDeposit(World, *C, X.Npc, X.Npc, EDepositionKind::Confession, 0);
+			++World.JusticeStats.ByConfession;
+			JstSentence(World, C->Id);
+		}
+	}
+
+	void JstBlackmailDay(FSimWorld& World)
+	{
+		const int32 Today = JstToday(World);
+		for (int32 k = World.Blackmails.Num() - 1; k >= 0; --k)
+		{
+			FSimBlackmail& B = World.Blackmails[k];
+			const FNpcRecord* By = JstLive(World, B.By);
+			const FNpcRecord* Payer = JstLive(World, B.Payer);
+			if (!By || !Payer || Today >= B.UntilDay || By->State.Home == Payer->State.Home) { World.Blackmails.RemoveAt(k); continue; }
+			if (Today < B.NextDay) { continue; }
+			B.NextDay = Today + 30;
+			FSimLocation* From = SimStock::Find(World, Payer->State.Home);
+			FSimLocation* To = SimStock::Find(World, By->State.Home);
+			const int64 Coins = From && To ? FMath::Min<int64>(JstPriceDays(World, 5), From->Money) : 0;
+			if (Coins <= 0) { World.Blackmails.RemoveAt(k); continue; }
+			PayMoney(*From, *To, Coins);
+			World.JusticeStats.BlackmailMoney += Coins;
+			AddGrievance(World, B.Payer, B.By, EGrievanceCause::Threat, 120);   // chaque mois un peu plus
+		}
+	}
+}
+
+bool JusticeOn(const FSimWorld& World) { return World.Justice.bEnabled && ConflictOn(World); }
+bool IsProven(int32 Direct, bool bConfessedTwice) { return Direct >= 2 || bConfessedTwice; }
+bool IsHalfProof(int32 Direct, int32 SeriousClues) { return Direct == 1 || SeriousClues >= 2; }
+
+int32 ResistanceOf(int32 Courage, int32 Discipline, int32 Fear, int32 Guilt, int32 Pressure, int32 JailDays, int32 SoftensPerDay)
+{
+	return 600 + 3 * Courage + 2 * Discipline - Fear / 4 - Guilt / 4 - Pressure - SoftensPerDay * JailDays;
+}
+
+FNpcId FindOffice(const FSimWorld& World, EOffice Office)
+{
+	for (const FSimOffice& O : World.Offices) { if (O.Office == (uint8)Office) { return O.Npc; } }
+	return FNpcId();
+}
+
+FNpcId NightWatch(const FSimWorld& World, int32 Which)
+{
+	const int32 Num = World.Locations.Num();
+	if (Num == 0) { return FNpcId(); }
+	const int64 Night = (World.Now - 6 * 3600) / SimTime::Day;   // de 21 h a 3 h, c'est la meme nuit
+	for (int32 k = 0; k < Num; ++k)
+	{
+		const FSimLocation& L = World.Locations[(int32)((Night * 2 + Which + k) % Num)];
+		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (R.State.Home != L.Id || !IsSimulatedNpc(R)) { continue; }
+			const int32 Age = R.GetAgeYears(World.Now);
+			if (Age >= 18 && Age <= 60 && !IsBedridden(World, R.Identity.Id) && !FindHeld(World, R.Identity.Id)) { return R.Identity.Id; }
+		}
+	}
+	return FNpcId();
+}
+
+void AppointWatch(FSimWorld& World)
+{
+	if (!JusticeOn(World)) { return; }
+	World.Offices.RemoveAll([&World](const FSimOffice& O) { const FNpcRecord* R = JstLive(World, O.Npc); return !R || R->GetAgeYears(World.Now) > 70 || FindHeld(World, O.Npc) != nullptr; });
+	auto Fill = [&World](EOffice Office, bool bGuards)
+	{
+		const FNpcRecord* Best = nullptr;
+		int32 Note = MIN_int32;
+		for (int32 Pass = bGuards ? 0 : 1; Pass < 2 && !Best; ++Pass)   // d'abord les gardes ; s'il n'y en a pas, un adulte
+		{
+			for (const FNpcRecord& R : World.Population)
+			{
+				const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
+				const FNpcId Id = R.Identity.Id;
+				if (Age < 20 || Age > 65 || FindHeld(World, Id) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
+				const FSimJobDef* Job = FindJob(World, R.State.Job);
+				const bool bGuard = Job && Job->PlaceType == FName(TEXT("Barracks"));
+				if (Pass == 0 ? !bGuard : bGuard) { continue; }
+				const int32 N = JstNoteOf(World, R) + (Office == EOffice::Judge ? 4 * Age : 0);
+				if (N > Note) { Note = N; Best = &R; }           // a egalite, le plus petit Id : l'ordre du tableau
+			}
+		}
+		if (!Best) { return; }
+		FSimOffice O;
+		O.Npc = Best->Identity.Id;
+		O.Office = (uint8)Office;
+		O.SinceDay = JstToday(World);
+		World.Offices.Add(O);
+	};
+	if (!FindOffice(World, EOffice::Provost).IsValid()) { Fill(EOffice::Provost, true); }
+	if (!FindOffice(World, EOffice::Judge).IsValid()) { Fill(EOffice::Judge, false); }
+	int32 Have = 0;
+	for (const FSimOffice& O : World.Offices) { Have += O.Office == (uint8)EOffice::Sergeant ? 1 : 0; }
+	const int32 Need = FMath::Clamp(World.MouthsTotal / FMath::Max(1, World.Justice.PerSergeant), 1, World.Justice.MaxSergeants);
+	for (; Have < Need; ++Have) { Fill(EOffice::Sergeant, true); }
+}
+
+const FSimCase* FindCase(const FSimWorld& World, uint32 Id) { return World.Cases.FindByPredicate([Id](const FSimCase& C) { return C.Id == Id; }); }
+
+uint32 OpenCase(FSimWorld& World, EFactType Fact, FNpcId Victim, FNpcId Plaintiff, FLocationId Where, FIntPoint Meters, int32 EventDay, int32 Value, bool bGrave)
+{
+	const FNpcRecord* V = World.FindNpc(Victim);
+	if (!JusticeOn(World) || !V || !FindOffice(World, EOffice::Provost).IsValid()) { return 0; }
+	int32 Open = 0;
+	for (const FSimCase& C : World.Cases)
+	{
+		if (C.Victim == Victim && C.Fact == Fact && (Fact == EFactType::Killed || FMath::Abs(C.EventDay - EventDay) <= 1)) { return 0; }
+		Open += C.Stage != (uint8)ECaseStage::Closed ? 1 : 0;
+	}
+	if (Open >= World.Justice.MaxOpen && !bGrave) { return 0; }
+	FSimCase C;
+	C.Id = ++World.LastCaseId;
+	C.Fact = Fact;
+	C.Victim = Victim;
+	C.Plaintiff = Plaintiff;
+	C.Where = Where;
+	C.Meters = Meters;
+	C.EventDay = EventDay;
+	C.OpenDay = JstToday(World);
+	C.NextDay = C.OpenDay + 1;
+	C.Value = FMath::Max(0, Value);
+	C.Grave = bGrave ? 1 : 0;
+
+	// Qui interroger : la victime, le plaignant, leurs maisons, les voisins, ceux du lieu, les amis, le guet.
+	JstAskLater(C, Victim);
+	JstAskLater(C, Plaintiff);
+	TArray<FLocationId, TInlineAllocator<16>> Homes;
+	auto Around = [&World, &Homes](FLocationId L)
+	{
+		Homes.AddUnique(L);
+		const int32 i = (int32)L.Value - 1;
+		if (!World.NeighboursOfLocation.IsValidIndex(i)) { return; }
+		for (const int32 N : World.NeighboursOfLocation[i]) { Homes.AddUnique(World.Locations[N].Id); }
+	};
+	Around(V->State.Home);
+	int64 Near = MAX_int64;
+	FLocationId Closest;
+	for (const FSimLocation& L : World.Locations)
+	{
+		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
+		const int64 X = L.PositionMeters.X - Meters.X, Y = L.PositionMeters.Y - Meters.Y;
+		if (X * X + Y * Y < Near) { Near = X * X + Y * Y; Closest = L.Id; }
+	}
+	if (Closest.IsValid()) { Around(Closest); }
+	for (const FLocationId H : Homes) { for (const FNpcRecord& R : World.Population) { if (R.State.Home == H && IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= JstAdult) { JstAskLater(C, R.Identity.Id); } } }
+	const int32 At = (int32)(V - World.Population.GetData());
+	if (World.CloseOfIndex.IsValidIndex(At)) { for (const FSimLinkRef& L : World.CloseOfIndex[At].Link) { if (World.Population.IsValidIndex(L.Target)) { JstAskLater(C, World.Population[L.Target].Identity.Id); } } }
+	for (const FSimOffice& O : World.Offices) { JstAskLater(C, O.Npc); }
+	World.Cases.Add(MoveTemp(C));
+	++World.JusticeStats.Opened;
+	++World.JusticeStats.ByKind[Fact == EFactType::Killed ? 0 : Fact == EFactType::SetFire ? 1 : Fact == EFactType::Struck ? 2 : Fact == EFactType::Sabotaged ? 3 : 4];
+	return World.LastCaseId;
+}
+
+uint32 Complain(FSimWorld& World, EFactType Fact, FNpcId Victim, FNpcId Plaintiff, FLocationId Where, FIntPoint Meters, int32 EventDay, int32 Value, bool bGrave, int32 PerMille)
+{
+	const FNpcRecord* P = JusticeOn(World) ? JstLive(World, Plaintiff) : nullptr;
+	const FNpcId Provost = P ? FindOffice(World, EOffice::Provost) : FNpcId();
+	if (!Provost.IsValid()) { return 0; }
+	const int32 Chance = PerMille + 2 * GetOpinion(World, Plaintiff, Provost, World.Now) + PersonalityAt(World, *P, EPersonalityAxis::Discipline);
+	return JstDraw(World, 13, Plaintiff.Value, (uint64)Fact) < Chance ? OpenCase(World, Fact, Victim, Plaintiff, Where, Meters, EventDay, Value, bGrave) : 0;
+}
+
+void JusticeVillageDay(FSimWorld& World)
+{
+	if (!JusticeOn(World)) { return; }
+	const int32 Today = JstToday(World);
+	AppointWatch(World);
+	SightVillageDay(World);
+	TArray<FNpcId> Out;
+	for (const FSimSentence& S : World.Sentences) { if (Today >= S.UntilDay || !JstLive(World, S.Npc)) { Out.Add(S.Npc); } }
+	for (const FNpcId Npc : Out) { JstRelease(World, Npc); }
+	JstBlackmailDay(World);
+	JstHearConfessions(World);
+	const FNpcId Provost = FindOffice(World, EOffice::Provost);
+	TArray<uint32> Open;
+	for (const FSimCase& C : World.Cases) { if (C.Stage != (uint8)ECaseStage::Closed && Today >= C.NextDay) { Open.Add(C.Id); } }
+	for (const uint32 Id : Open)
+	{
+		const FSimCase* C = FindCase(World, Id);
+		if (!C || C->Stage == (uint8)ECaseStage::Closed) { continue; }
+		if (C->Stage == (uint8)ECaseStage::Inquiry) { if (JstLive(World, Provost)) { JstInquiry(World, Id, Provost); } }
+		else if (C->Stage == (uint8)ECaseStage::Pressure) { JstPressure(World, Id); }
+		else { JstDuel(World, Id); }
+	}
+	World.Cases.RemoveAll([&](const FSimCase& C) { return C.Stage == (uint8)ECaseStage::Closed && C.Fact != EFactType::Killed && Today - C.CloseDay > World.Justice.KeepDays; });
+}
+
+const FSimSentence* FindHeld(const FSimWorld& World, FNpcId Npc)
+{
+	for (const FSimSentence& S : World.Sentences) { if (S.Npc == Npc) { return &S; } }   // vide presque toujours
+	return nullptr;
+}
+
+FSimActivityChoice HeldActivity(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimSentence* S = FindHeld(World, R.Identity.Id);
+	const int32 Hour = (int32)((World.Now % SimTime::Day) / 3600);
+	const bool bDay = Hour >= 6 && Hour < 21;
+	FLocationId Cell = World.Eco.Hall.IsValid() ? World.Eco.Hall : R.State.Home;
+	for (const FSimLocation& L : World.Locations) { if (L.PlaceType == FName(TEXT("Barracks"))) { Cell = L.Id; break; } }
+	FSimActivityChoice C;
+	C.Type = bDay ? ENpcActivity::Held : ENpcActivity::Sleep;
+	C.Location = bDay && S && S->Kind == (uint8)ESentence::Pillory && World.Eco.Hall.IsValid() ? World.Eco.Hall : Cell;
+	C.DurationMinutes = bDay ? 300 : (Hour >= 21 ? 30 - Hour : 6 - Hour) * 60;
+	return C;
+}
+
+void HeldActivityEnd(FSimWorld& World, FNpcId Npc)
+{
+	FNpcRecord* R = World.FindNpc(Npc);
+	if (!R) { return; }
+	for (const FLocationId Where : { R->State.Home, World.Eco.Hall })   // les siens lui portent son repas ; sinon la ration du seigneur
+	{
+		FSimLocation* L = SimStock::Find(World, Where);
+		if (!L) { continue; }
+		for (const FGoodIndex Food : World.Eco.Foods)
+		{
+			if (SimStock::Consume(World, *L, Food, 2) <= 0) { continue; }
+			R->Needs[(int32)ENeed::Hunger].ValueAtStamp = 0;
+			R->Needs[(int32)ENeed::Hunger].Stamp = World.Now;
+			R->State.HungryDays = 0;
+			return;
+		}
+	}
+}
+
+int32 BelievedPunishment(const FSimWorld& World, const FNpcRecord& R, int32 Base)
+{
+	if (!JusticeOn(World)) { return Base; }
+	const int32 At = (int32)(&R - World.Population.GetData());
+	int32 Fear = Base;
+	if (World.Facts.IsValidIndex(At)) { for (const FSimFact& F : World.Facts[At]) { Fear += F.Type == EFactType::JudgedGuilty ? World.Justice.FearPerSentence * F.Certainty() / 1000 : 0; } }
+	return FMath::Min(Fear, World.Justice.FearMax);
+}
+
+bool ValidateJustice(const FSimWorld& World, FString& OutError)
+{
+	for (const FSimCase& C : World.Cases)
+	{
+		if (!World.FindNpc(C.Victim) || C.Suspects.Num() > World.Justice.MaxSuspects || C.Stage >= (uint8)ECaseStage::Count) { OutError = TEXT("affaire incoherente"); return false; }
+		if (C.Verdict == (uint8)EVerdict::Guilty && !World.FindNpc(C.Accused)) { OutError = TEXT("coupable inconnu"); return false; }
+	}
+	for (int32 k = 0; k < World.Sentences.Num(); ++k)
+	{
+		const FNpcRecord* R = World.FindNpc(World.Sentences[k].Npc);
+		if (!R || (R->State.bAlive && R->GetAgeYears(World.Now) < JstAdult)) { OutError = TEXT("enferme : inconnu ou trop jeune"); return false; }
+		for (int32 j = 0; j < k; ++j) { if (World.Sentences[j].Npc == World.Sentences[k].Npc) { OutError = TEXT("deux peines a la fois"); return false; } }
+	}
+	return true;
+}
+
+FString DescribeJustice(const FSimWorld& World)
+{
+	const FJusticeStats& S = World.JusticeStats;
+	const FSightStats& E = World.SightStats;
+	FString Text = FString::Printf(TEXT("Justice : %lld affaires (meurtre %lld, feu %lld, coups %lld, saccage %lld, vol %lld) ; coupables %lld (temoins %lld, aveux %lld, duels %lld), relaches %lld, sans preuve %lld, erreurs reconnues %lld\n"),
+		(long long)S.Opened, (long long)S.ByKind[0], (long long)S.ByKind[1], (long long)S.ByKind[2], (long long)S.ByKind[3], (long long)S.ByKind[4],
+		(long long)S.Guilty, (long long)S.ByWitness, (long long)S.ByConfession, (long long)S.ByDuel, (long long)S.Freed, (long long)S.Unsolved, (long long)S.Overturned);
+	Text += FString::Printf(TEXT("Justice, vus : %lld actes, %lld regards, %lld reconnus, %lld croient, %lld se trompent, %lld silhouettes, %lld indices ; interroges %lld, silences %lld, mensonges %lld, pots-de-vin %lld, chantages %lld\n"),
+		(long long)E.Acts, (long long)E.Watchers, (long long)E.Recognised, (long long)E.Believed, (long long)E.Mistaken, (long long)E.Shapes, (long long)E.Clues,
+		(long long)S.Asked, (long long)S.Silent, (long long)S.Lies, (long long)S.Bribes, (long long)S.Blackmails);
+	Text += FString::Printf(TEXT("Justice, salle : %lld seances, %lld tortures (%lld refusees), %lld morts, %lld retractations ; duels %lld, triches %lld ; peines : rendre %lld, amende %lld, pilori %lld, cachot %lld, bannis %lld, mort %lld ; amendes %lld deniers ; enfermes %d"),
+		(long long)S.Sessions, (long long)S.Tortures, (long long)S.TortureRefused, (long long)S.DiedInRoom, (long long)S.Recanted, (long long)S.Duels, (long long)S.Cheats,
+		(long long)S.Sentences[1], (long long)S.Sentences[2], (long long)S.Sentences[3], (long long)S.Sentences[4], (long long)S.Sentences[5], (long long)S.Sentences[6], (long long)S.FinesPaid, World.Sentences.Num());
+	return Text;
+}
+
+FString FormatCase(const FSimWorld& World, uint32 Id)
+{
+	static const TCHAR* Kinds[] = { TEXT("temoin direct"), TEXT("oui-dire"), TEXT("indice"), TEXT("conflit connu"), TEXT("alibi"), TEXT("nomme par l'accuse"), TEXT("aveu"), TEXT("se retracte"), TEXT("pot-de-vin") };
+	static const TCHAR* Verdicts[] = { TEXT("en cours"), TEXT("coupable"), TEXT("relache"), TEXT("sans preuve") };
+	static const TCHAR* Penalties[] = { TEXT("aucune"), TEXT("rendre"), TEXT("amende"), TEXT("pilori"), TEXT("cachot"), TEXT("bannissement"), TEXT("mort"), TEXT("garde") };
+	static_assert(UE_ARRAY_COUNT(Kinds) == (int32)EDepositionKind::Count && UE_ARRAY_COUNT(Verdicts) == (int32)EVerdict::Count && UE_ARRAY_COUNT(Penalties) == (int32)ESentence::Count, "un nom par valeur");
+	const FSimCase* C = FindCase(World, Id);
+	if (!C) { return FString::Printf(TEXT("Affaire %u : inconnue"), Id); }
+	FString Text = FString::Printf(TEXT("Affaire %u : fait %d, victime %u, plaignant %u, jour %d ; %s%s, accuse %u, peine : %s\n"), Id, (int32)C->Fact, C->Victim.Value, C->Plaintiff.Value, C->EventDay,
+		Verdicts[C->Verdict], C->bOverturned ? TEXT(" (un autre avait ete condamne a tort)") : TEXT(""), C->Accused.Value, Penalties[C->Sentence]);
+	int32 Direct = 0, Clues = 0;
+	for (const FSimSuspect& S : C->Suspects)
+	{
+		Text += FString::Printf(TEXT("  Suspect %u : poids %d, %d temoins directs, %d indices serieux\n"), S.Npc.Value, S.Weight, (int32)S.Direct, (int32)S.Clues);
+		if (S.Npc == C->Accused) { Direct = S.Direct; Clues = S.Clues; }
+	}
+	for (const FSimDeposition& D : C->Deposits) { Text += FString::Printf(TEXT("  Jour %d : %u, %s, contre %u (%+d)\n"), D.Day, D.By.Value, Kinds[D.Kind], D.Against.Value, (int32)D.Weight); }
+	Text += IsProven(Direct, C->Confessed == 2) ? TEXT("  Preuve complete.") : IsHalfProof(Direct, Clues) ? TEXT("  Demi-preuve : il manque un temoin direct, ou un aveu repete.") : TEXT("  Aucune preuve : il faut deux temoins directs, ou un aveu repete.");
+	return Text;
+}
+
+static FArchive& operator<<(FArchive& Ar, FSimOffice& O) { Ar << O.Npc; Ar << O.Office; Ar << O.SinceDay; return Ar; }
+static FArchive& operator<<(FArchive& Ar, FSimSuspect& S) { Ar << S.Npc; Ar << S.Weight; Ar << S.Direct; Ar << S.Clues; return Ar; }
+static FArchive& operator<<(FArchive& Ar, FSimDeposition& D) { Ar << D.By; Ar << D.Against; Ar << D.Day; Ar << D.Weight; Ar << D.Kind; return Ar; }
+static FArchive& operator<<(FArchive& Ar, FSimSentence& S) { Ar << S.Npc; Ar << S.Case; Ar << S.SinceDay; Ar << S.UntilDay; Ar << S.Kind; return Ar; }
+static FArchive& operator<<(FArchive& Ar, FSimBlackmail& B) { Ar << B.By; Ar << B.Payer; Ar << B.NextDay; Ar << B.UntilDay; return Ar; }
+static FArchive& operator<<(FArchive& Ar, FSimCase& C)
+{
+	Ar << C.Id; Ar << C.Victim; Ar << C.Plaintiff; Ar << C.Accused; Ar << C.Where; Ar << C.Meters.X; Ar << C.Meters.Y;
+	Ar << C.EventDay; Ar << C.OpenDay; Ar << C.NextDay; Ar << C.CloseDay; Ar << C.Value;
+	Ar << C.Fact; Ar << C.Stage; Ar << C.Verdict; Ar << C.Sentence; Ar << C.Grave; Ar << C.Sessions; Ar << C.Means; Ar << C.Confessed; Ar << C.bSearched; Ar << C.bOverturned;
+	Ar << C.Suspects; Ar << C.ToAsk; Ar << C.Asked; Ar << C.Clues; Ar << C.Deposits;
+	return Ar;
+}
+
+void SerializeJustice(FArchive& Ar, FSimWorld& World)
+{
+	Ar << World.Clues; Ar << World.Offices; Ar << World.Cases; Ar << World.LastCaseId; Ar << World.Sentences; Ar << World.Blackmails;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlot.cpp` (modifié)

Un meurtre et une bagarre appellent la vue, puis une affaire s'ouvre quand le corps est trouvé.

```diff
--- avant
+++ apres
@@ -143,4 +143,11 @@
 			B.Hidden = PltDraw(World, 2, P.Author.Value, (uint64)B.Day) < Rules.HidePerMille ? 1 : 0;
 			World.Corpses.Add(B);
+			FSimAct Act;                                          // qui a vu, et ce qui reste : ensuite, personne ne sait plus rien
+			Act.Fact = EFactType::Killed;
+			Act.Author = P.Author;
+			Act.Victim = P.Target;
+			Act.Meters = Meters;
+			Act.Weapon = (uint8)Weapon;
+			SightAct(World, Act);
 			if (const FNpcRecord* A = World.FindNpc(P.Author); A && A->State.bAlive)
 			{
@@ -157,4 +164,5 @@
 			AddGrievance(World, P.Target, P.Author, EGrievanceCause::Blows, 2 * World.Conflict.BlowsForce);
 			AddFeeling(World, P.Target, EEmotion::Fear, 800, EFeelingCause::Threatened, P.Author.Value);
+			Complain(World, EFactType::Struck, P.Target, P.Target, FLocationId(), Meters, PltToday(World), 0, true, World.Justice.ComplainGrave);
 		}
 		if (const FNpcRecord* A = World.FindNpc(P.Author); A && IsSimulatedNpc(*A) && A->State.Activity.Type == ENpcActivity::None)
@@ -225,5 +233,5 @@
 	const FNpcRecord* A = World.FindNpc(Author);
 	const FNpcRecord* T = World.FindNpc(P.Target);
-	if (!ConflictOn(World) || !A || !IsSimulatedNpc(*A) || !T || !T->State.bAlive || !IsAllowedTarget(World, Author, P.Target, EViolenceKind::Kill)) { PltRemove(World, Author); ++S.Abandoned; return; }
+	if (!ConflictOn(World) || !A || !IsSimulatedNpc(*A) || FindHeld(World, Author) || !T || !T->State.bAlive || !IsAllowedTarget(World, Author, P.Target, EViolenceKind::Kill)) { PltRemove(World, Author); ++S.Abandoned; return; }
 	const int32 Today = PltToday(World);
 
@@ -354,4 +362,6 @@
 	for (const FNpcId X : Seen) { WitnessFact(World, X, EFactType::Struck, A, B.Value); }
 	AddGrievance(World, B, A, EGrievanceCause::Blows, World.Conflict.BlowsForce);
+	const bool bHurt = World.Injuries.ContainsByPredicate([&](const FSimInjury& I) { return I.Npc == B && I.StartMinute == PltMinute(World) && I.Severity >= (uint8)EWoundSeverity::Strong; });
+	Complain(World, EFactType::Struck, B, B, Where, NpcPositionMeters(World, *World.FindNpc(B), World.Now), PltToday(World), 0, false, bHurt ? World.Justice.ComplainStrong : World.Justice.ComplainBlows);
 	return End;
 }
@@ -400,4 +410,6 @@
 	const FNpcRecord* S = World.FindNpc(Striker);
 	if (S && IsSimulatedNpc(*S)) { AddFeeling(World, Striker, EEmotion::Guilt, FMath::Clamp(200 + 4 * (ValueAt(World, *S, ESimValue::Honour) + ValueAt(World, *S, ESimValue::Faith)), 0, 1000), EFeelingCause::TookLife, Npc.Value); }
+	if (!Plaintiff.IsValid()) { Plaintiff = FindOffice(World, EOffice::Provost); }
+	OpenCase(World, EFactType::Killed, Npc, Plaintiff, FLocationId(), NpcPositionMeters(World, *World.FindNpc(Npc), World.Now), WoundDay, 0, true);
 }
 
@@ -449,4 +461,17 @@
 		if (Presumed.IsValid()) { AddGrievance(World, K, Presumed, EGrievanceCause::KinKilled, World.Conflict.KinForce); }
 	}
+	OpenCase(World, EFactType::Killed, Dead, Kin.Num() > 0 ? Kin[0] : Finder, FLocationId(), Body.CellMeters, Body.Day, 0, true);
+}
+
+// Pour le banc : les jugements d'hier etaient-ils justes ? Personne dans le village ne lit cette reponse.
+static void PltCheckVerdicts(FSimWorld& World, int32 Today)
+{
+	for (const FSimCase& C : World.Cases)
+	{
+		if (C.Verdict != (uint8)EVerdict::Guilty || C.CloseDay != Today - 1) { continue; }
+		bool bRight = C.Fact == EFactType::Stole && C.Value == 0 && C.Deposits.ContainsByPredicate([&C](const FSimDeposition& D) { return D.By == C.Victim && D.Against == C.Accused && D.Kind == (uint8)EDepositionKind::Direct; });   // surpris les mains vides : aucun vol au registre
+		for (const FSimCrime& X : FCrimeTruth::MutableRows(World)) { bRight |= X.Victim == C.Victim && FMath::Abs(X.Minute / (24 * 60) - C.EventDay) <= 2 && (X.Author == C.Accused || X.Helper == C.Accused); }
+		++(bRight ? World.PlotStats.RightVerdicts : World.PlotStats.WrongVerdicts);
+	}
 }
 
@@ -456,4 +481,5 @@
 	const FPlotRules& Rules = World.Conflict.Plot;
 	const int32 Today = PltToday(World);
+	PltCheckVerdicts(World, Today);
 	World.PlotStats.FoundLate += World.Corpses.RemoveAll([&World](const FSimCorpse& C) { return !IsDeathHidden(World, C.Npc); });   // cru mort apres une longue absence
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSight.cpp` (nouveau fichier)

Qui a vu, qui se trompe, ce qui reste par terre.

```diff
--- avant
+++ apres
@@ -0,0 +1,194 @@
+#include "Sim/SimSight.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimSocial.h"
+#include "Random/SimSeed.h"
+
+// Phase 9B : temoins et indices. Noms prefixes "Sgt".
+namespace
+{
+	int32 SgtDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Justice), 100 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Key, A), B), (uint64)World.Now));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	int32 SgtDistance(FIntPoint A, FIntPoint B)
+	{
+		const int32 X = FMath::Abs(A.X - B.X), Y = FMath::Abs(A.Y - B.Y);
+		return FMath::Max(X, Y) + FMath::Min(X, Y) * 2 / 5;      // sans racine : 4 % d'erreur au plus
+	}
+
+	// Quelqu'un qu'il connait, de meme sexe et de taille proche ; plutot quelqu'un dont il se mefie.
+	FNpcId SgtMistake(const FSimWorld& World, FNpcId Watcher, const FNpcRecord& Real, FNpcId Victim)
+	{
+		FNpcId Best;
+		int32 BestScore = MIN_int32;
+		const int32 Height = Real.GetHeightCm(World.Now);
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FNpcId Id = R.Identity.Id;
+			if (!IsSimulatedNpc(R) || Id == Watcher || Id == Real.Identity.Id || Id == Victim || R.Identity.Sex != Real.Identity.Sex || R.GetAgeYears(World.Now) < 16) { continue; }
+			if (FMath::Abs(R.GetHeightCm(World.Now) - Height) > World.Justice.Sight.HeightCm || FamiliarityPerMille(World, Watcher, Id) < 800) { continue; }
+			const int32 Score = SgtDraw(World, 1, SimSeed::Combine(Watcher.Value, Id.Value), 0, 100) - 2 * GetOpinion(World, Watcher, Id, World.Now);
+			if (Score > BestScore) { BestScore = Score; Best = Id; }
+		}
+		return Best;
+	}
+
+	void SgtClue(FSimWorld& World, EClueKind Kind, int32 Value, int32 Strength, FIntPoint Meters)
+	{
+		FSimClue C;
+		C.Day = (int32)(World.Now / SimTime::Day);
+		C.Meters = Meters;
+		C.Value = (uint16)Value;
+		C.Kind = (uint8)Kind;
+		C.Strength = (uint8)Strength;
+		World.Clues.Add(C);
+		++World.SightStats.Clues;
+	}
+}
+
+int32 RecognisePerMille(const FSightRules& Rules, int32 Distance, int32 Light, int32 Familiarity, bool bHidden, bool bKnownScar)
+{
+	const int32 Range = Rules.RangeDark + Rules.RangeDay * Light / 1000;
+	const int64 Near = FMath::Max(0, 1000 - Distance * 1000 / FMath::Max(1, Range));
+	const int64 Value = Near * Familiarity / 1000 * (bHidden ? Rules.FaceHidden : 1000) / 1000;
+	return (int32)FMath::Clamp<int64>(Value + (bKnownScar && Near > 0 ? Rules.ScarBonus : 0), 0, 1000);
+}
+
+int32 LightAt(const FSimWorld& World, FSimTime Time)
+{
+	const FSightRules& R = World.Justice.Sight;
+	const int32 Hour = (int32)((Time % SimTime::Day) / 3600);
+	if (Hour >= 7 && Hour < 19) { return R.LightDay; }
+	if (Hour == 6 || Hour == 19) { return R.LightDusk; }
+	const int32 Moon = (int32)((Time / SimTime::Day) % 29);     // pleine lune au milieu du cycle
+	return Moon >= 9 && Moon <= 20 ? R.LightMoon : R.LightNight;
+}
+
+int32 FamiliarityPerMille(const FSimWorld& World, FNpcId Holder, FNpcId Other)
+{
+	const FNpcRecord* H = World.FindNpc(Holder);
+	const FNpcRecord* O = World.FindNpc(Other);
+	if (!H || !O) { return 100; }
+	if (H->State.Home == O->State.Home) { return 1000; }
+	const int32 HomeAt = (int32)H->State.Home.Value - 1, OtherAt = (int32)O->State.Home.Value - 1;
+	if (World.NeighboursOfLocation.IsValidIndex(HomeAt) && World.NeighboursOfLocation[HomeAt].Contains(OtherAt)) { return 1000; }
+	if (World.OpinionsByPair.Contains(MakeOpinionPairKey(Holder, Other))) { return 800; }
+	return 400;                                                  // un village de sept cents ames : deja vu
+}
+
+int32 FootprintClass(const FSimWorld& World, const FNpcRecord& R)
+{
+	const int32 Size = FMath::Clamp((R.GetHeightCm(World.Now) - 140) / 8, 0, 7);
+	return Size + ((GetVisibleMarks(World, R.Identity.Id) & BodyMark::Limp) ? 16 : 0);
+}
+
+int32 ClothColour(const FSimWorld& World, FNpcId Npc)
+{
+	const FNpcRecord* R = World.FindNpc(Npc);
+	return R ? (int32)(R->Identity.AppearanceSeed % 8) : 0;      // huit teintures : un homme sur huit porte la meme
+}
+
+int32 SightAct(FSimWorld& World, const FSimAct& Act)
+{
+	const FNpcRecord* A = World.FindNpc(Act.Author);
+	if (!JusticeOn(World) || !A) { return 0; }
+	const FSightRules& Rules = World.Justice.Sight;
+	FSightStats& S = World.SightStats;
+	++S.Acts;
+	const int32 Light = LightAt(World, World.Now), Range = Rules.RangeDark + Rules.RangeDay * Light / 1000;
+	const uint32 Marks = GetVisibleMarks(World, Act.Author);
+
+	struct FSgtWatcher { FNpcId Id; int32 Distance; };
+	TArray<FSgtWatcher, TInlineAllocator<32>> Seen;
+	for (const FNpcRecord& R : World.Population)
+	{
+		const FNpcId Id = R.Identity.Id;
+		if (!IsSimulatedNpc(R) || Id == Act.Author || Id == Act.Victim || R.GetAgeYears(World.Now) < 7 || R.State.Activity.Type == ENpcActivity::Sleep || R.State.Activity.Type == ENpcActivity::None) { continue; }
+		const bool bArrived = R.State.Activity.Arrive <= World.Now;
+		if (bArrived && Act.Where.IsValid() && R.State.Activity.Location == Act.Where) { Seen.Add({ Id, 4 }); continue; }
+		if (Act.bInsideOnly) { continue; }
+		const int32 D = SgtDistance(NpcPositionMeters(World, R, World.Now), Act.Meters);
+		if (D > Range) { continue; }
+		const FSimLocation* L = bArrived ? FindLocation(World, R.State.Activity.Location) : nullptr;
+		if (L && L->Kind == ELocationKind::House && SgtDraw(World, 2, Id.Value, Act.Author.Value) >= Rules.IndoorsSeesOut) { continue; }
+		if (D > 20 && SgtDraw(World, 3, Id.Value, Act.Author.Value) >= Rules.ClearView) { continue; }
+		Seen.Add({ Id, D });
+	}
+	// Le guet : deux adultes, une maison chacun son tour, de 21 h a 3 h.
+	const int32 Hour = (int32)((World.Now % SimTime::Day) / 3600);
+	if (!Act.bInsideOnly && (Hour >= 21 || Hour < 3))
+	{
+		for (int32 k = 0; k < 2; ++k)
+		{
+			const FNpcId W = NightWatch(World, k);
+			const int32 D = SgtDraw(World, 4, W.Value, (uint64)k, World.Justice.WatchRoundMeters);
+			if (W.IsValid() && W != Act.Author && W != Act.Victim && D <= Range && !Seen.ContainsByPredicate([W](const FSgtWatcher& X) { return X.Id == W; })) { Seen.Add({ W, D }); }
+		}
+	}
+	Seen.StableSort([](const FSgtWatcher& X, const FSgtWatcher& Y) { return X.Distance < Y.Distance; });
+	if (Seen.Num() > Rules.MaxWatchers) { Seen.SetNum(Rules.MaxWatchers); }
+
+	int32 Known = 0;
+	for (const FSgtWatcher& W : Seen)
+	{
+		++S.Watchers;
+		const int32 Rec = RecognisePerMille(Rules, W.Distance, Light, FamiliarityPerMille(World, W.Id, Act.Author), Act.bHidden, (Marks & (BodyMark::ScarFace | BodyMark::LostEye | BodyMark::Limp)) != 0);
+		if (Rec < Rules.Believes) { ++S.Shapes; continue; }       // une silhouette : un acte, pas un visage
+		FNpcId Named = Act.Author;
+		if (Rec >= Rules.Sure) { ++S.Recognised; }
+		else
+		{
+			++S.Believed;
+			if (SgtDraw(World, 5, W.Id.Value, Act.Author.Value) < (Rules.Sure - Rec) * 1000 / 800)
+			{
+				Named = SgtMistake(World, W.Id, *A, Act.Victim);
+				if (!Named.IsValid()) { continue; }
+				++S.Mistaken;
+			}
+		}
+		// Il est aussi sur de lui quand il se trompe : c'est tout le probleme.
+		WitnessFact(World, W.Id, Act.Fact, Named, Act.Victim.Value, FMath::Max(Rec, 400));
+		++Known;
+	}
+
+	// Ce qui reste sur place.
+	const bool bRain = World.Weather.IsValid() && World.Weather->DayAt(World.Now / SimTime::Day).RainMm > 0;
+	if (Act.Weapon > 0) { SgtClue(World, EClueKind::Wound, Act.Weapon, 95, Act.Meters); }
+	if (SgtDraw(World, 6, Act.Author.Value, 0) < (bRain ? Rules.FootprintPerMille * 3 / 2 : Rules.FootprintPerMille)) { SgtClue(World, EClueKind::Footprint, FootprintClass(World, *A), 60, Act.Meters); }
+	if (SgtDraw(World, 7, Act.Author.Value, 0) < Rules.ClothPerMille) { SgtClue(World, EClueKind::Cloth, ClothColour(World, Act.Author), 50, Act.Meters); }
+	return Known;
+}
+
+int32 SightAt(FSimWorld& World, EFactType Fact, FNpcId Author, FNpcId Victim, FLocationId Where)
+{
+	const FSimLocation* L = JusticeOn(World) ? FindLocation(World, Where) : nullptr;
+	if (!L || !Victim.IsValid()) { return 0; }
+	FSimAct Act;
+	Act.Fact = Fact;
+	Act.Author = Author;
+	Act.Victim = Victim;
+	Act.Where = Where;
+	Act.Meters = FIntPoint(L->PositionMeters.X, L->PositionMeters.Y);
+	return SightAct(World, Act);
+}
+
+void SightVillageDay(FSimWorld& World)
+{
+	const FSightRules& R = World.Justice.Sight;
+	const int32 Today = (int32)(World.Now / SimTime::Day);
+	const bool bRain = World.Clues.Num() > 0 && World.Weather.IsValid() && World.Weather->DayAt(Today).RainMm > 0;
+	World.Clues.RemoveAll([&](const FSimClue& C)
+	{
+		const int32 Age = Today - C.Day;
+		return C.Kind == (uint8)EClueKind::Footprint ? Age > R.FootprintDays || (bRain && Age >= 1) : Age > (C.Kind == (uint8)EClueKind::Cloth ? R.ClothDays : R.OtherDays);
+	});
+}
+
+FArchive& operator<<(FArchive& Ar, FSimClue& C) { Ar << C.Day; Ar << C.Meters.X; Ar << C.Meters.Y; Ar << C.Value; Ar << C.Kind; Ar << C.Strength; return Ar; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTheft.cpp` (modifié)

Un vol peut être vu ; un vol remarqué peut devenir une plainte.

```diff
--- avant
+++ apres
@@ -120,4 +120,10 @@
 		return FName();
 	}
+}
+
+static void ThfComplain(FSimWorld& World, EFactType Fact, FNpcId Victim, FLocationId Where, int32 Day, int32 Value, bool bGrave, int32 PerMille)
+{
+	const FSimLocation* L = FindLocation(World, Where);
+	if (L) { Complain(World, Fact, Victim, Victim, Where, FIntPoint(L->PositionMeters.X, L->PositionMeters.Y), Day, Value, bGrave, PerMille); }
 }
 
@@ -247,4 +253,5 @@
 		FCrimeTruth::ThiefSucceeded(World, Thief);
 		++S.Done; ++S.ByHunger; S.GrainKg += Kg;
+		SightAt(World, EFactType::Stole, Thief, Head, Where);
 		return Kg;
 	}
@@ -266,4 +273,5 @@
 				AddGrievance(World, Seen, Thief, EGrievanceCause::Blows, World.Conflict.BlowsForce);
 			}
+			ThfComplain(World, EFactType::Stole, Seen, Where, ThfToday(World), 0, false, World.Justice.ComplainTheft);
 		}
 		return 0;                                                // il s'enfuit
@@ -311,4 +319,5 @@
 	++S.Done;
 	FCrimeTruth::ThiefSucceeded(World, Thief);
+	SightAt(World, EFactType::Stole, Thief, Head, Where);
 	return Taken;
 }
@@ -333,4 +342,5 @@
 		ThfRecord(World, ECrimeKind::Arson, Cause, Author, Head, Home, FName(), 1);
 		ThfMissing(World, Home, Head, FName(), 1, 1, true);
+		SightAt(World, EFactType::SetFire, Author, Head, Home);
 		return true;
 	}
@@ -350,4 +360,5 @@
 				ThfRecord(World, ECrimeKind::Sabotage, Cause, Author, Head, Home, Name, Kg);
 				ThfMissing(World, Home, Head, Name, Yield, Yield, true);   // un champ pietine se voit toujours
+				SightAt(World, EFactType::Sabotaged, Author, Head, P->Place.IsValid() ? P->Place : Home);
 				return true;
 			}
@@ -366,4 +377,5 @@
 			ThfRecord(World, ECrimeKind::Sabotage, Cause, Author, Head, Home, Name, 1);
 			ThfMissing(World, Home, Head, Name, 1, 1, true);
+			SightAt(World, EFactType::Sabotaged, Author, Head, Home);
 			return true;
 		}
@@ -379,4 +391,5 @@
 	if (ThfDraw(World, 8, Key, Day) < 400) { ThfMissing(World, Home, Head, Name, Kg, MostKg, true); }   // souvent pris pour l'humidite
 	else { ++World.TheftStats.Unnoticed; }
+	SightAt(World, EFactType::Sabotaged, Author, Head, Home);
 	return Kg > 0;
 }
@@ -396,4 +409,9 @@
 		if (!H || !IsSimulatedNpc(*H)) { continue; }
 		AddFeeling(World, Head, EEmotion::Anger, M.bBroken ? 400 : 250, EFeelingCause::Wronged, 0);
+		// Il va voir le prevot, ou non. Il ne dit que ce qui manque : personne n'est nomme.
+		{
+			const bool bFire = M.bBroken && M.Good.IsNone();
+			ThfComplain(World, bFire ? EFactType::SetFire : M.bBroken ? EFactType::Sabotaged : EFactType::Stole, Head, M.Home, M.Day, M.Good.IsNone() && !bFire ? M.Quantity : 1, bFire, bFire ? World.Justice.ComplainGrave : World.Justice.ComplainTheft);
+		}
 		// A qui en veut-il ? A quelqu'un qu'il connait et n'aime pas. Il peut se tromper : il n'a rien vu.
 		FNpcId Suspect;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

Version 15.

```diff
--- avant
+++ apres
@@ -39,4 +39,5 @@
 		SimWorldTalk = 13,                                    // + carnets de faits, pardons, ce qui a ete dit
 		SimWorldCrime = 14,                                   // + morts pas encore decouvertes, griefs
+		SimWorldJustice = 15,                                 // + indices, prevot, affaires, peines
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -387,4 +388,5 @@
 	World.Talk = Config.Talk;
 	World.Conflict = Config.Conflict;
+	World.Justice = Config.Justice;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
@@ -856,4 +858,16 @@
 		World.Corpses.Empty();
 		World.Confessions.Empty();
+	}
+
+	// --- Version 15 : la justice. Plus ancien : aucun prevot, il sera nomme le lendemain. ---
+	if (Version >= SimWorldJustice) { SerializeJustice(Ar, World); }
+	else if (Ar.IsLoading())
+	{
+		World.Clues.Empty();
+		World.Offices.Empty();
+		World.Cases.Empty();
+		World.LastCaseId = 0;
+		World.Sentences.Empty();
+		World.Blackmails.Empty();
 	}
 
@@ -953,4 +967,7 @@
 			Text += FString::Printf(TEXT("An %lld, jour %lld : %u meurt de ses blessures\n"), Year, Day, E.A.Value);
 			break;
+		case EChronicleType::Execution:
+			Text += FString::Printf(TEXT("An %lld, jour %lld : %u est mis a mort par la justice\n"), Year, Day, E.A.Value);
+			break;
 		case EChronicleType::Killing:
 			Text += FString::Printf(TEXT("An %lld, jour %lld : %u est retrouve mort, tue\n"), Year, Day, E.A.Value);
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

**Test existant modifié.** Octets des tableaux vides.

```diff
--- avant
+++ apres
@@ -685,5 +685,5 @@
 	// Une sauvegarde de version 8 (phase 6). L'archive impose la derniere version a l'ecriture : on la fabrique a la main.
 	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls), puis les
-	// trente tableaux vides et deux compteurs des phases 8 et 9 (160 octets avec la phase 7) : on retire les 160 et on ecrit 8 a la place du numero de version (apres le nombre magique).
+	// trente tableaux vides et deux compteurs des phases 8 et 9 (184 octets avec la phase 7) : on retire les 184 et on ecrit 8 a la place du numero de version (apres le nombre magique).
 	FSimWorld P6;
 	EmoTestMakeWorld(P6, 82, 20, false);
@@ -694,8 +694,8 @@
 		TestTrue(TEXT("sauvegarde phase 6"), SerializeSimWorld(Writer, P6));
 	}
-	bool bZeros = Bytes.Num() > 160;
-	for (int32 i = Bytes.Num() - 160; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
+	bool bZeros = Bytes.Num() > 184;
+	for (int32 i = Bytes.Num() - 184; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
 	if (!TestTrue(TEXT("les blocs des phases 7 et 8 sont vides et a la fin"), bZeros)) { return false; }
-	Bytes.SetNum(Bytes.Num() - 160);
+	Bytes.SetNum(Bytes.Num() - 184);
 	const int32 V8 = 8;
 	FMemory::Memcpy(Bytes.GetData() + 4, &V8, sizeof(int32));
```

### `Source/VoxelAISimulationModule/Private/Test/SimJusticeTest.cpp` (nouveau fichier)

Preuve, erreur, ignorance du juge, vie au cachot.

```diff
--- avant
+++ apres
@@ -0,0 +1,294 @@
+#include "Misc/AutomationTest.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimCrimeTruth.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimPlot.h"
+#include "Sim/SimSight.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 9B : voir, prouver, juger. Noms prefixes "JstTest".
+namespace
+{
+	void JstTestWorld(FSimWorld& World, uint64 Seed, bool bJustice = true, uint32 Homes = 60)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 9;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Justice.bEnabled = bJustice;
+		CreateSimWorld(World, P, FSimRules(), Homes, Config);
+		EnableDailyLife(World);
+	}
+
+	// Des adultes de foyers differents, sans fonction dans la justice.
+	TArray<FNpcId> JstTestAdults(const FSimWorld& World, int32 Count)
+	{
+		TArray<FNpcId> Out;
+		TSet<uint32> Homes;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
+			const FNpcId Id = R.Identity.Id;
+			if (Age < 20 || Age > 50 || Homes.Contains(R.State.Home.Value) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
+			Homes.Add(R.State.Home.Value);
+			Out.Add(Id);
+			if (Out.Num() == Count) { break; }
+		}
+		return Out;
+	}
+
+	// Un temoin honnete, sans lien avec personne.
+	void JstTestHonest(FSimWorld& World, FNpcId Id)
+	{
+		DriftValue(World, Id, ESimValue::Honour, 100);
+		DriftValue(World, Id, ESimValue::Faith, 100);
+		World.FindNpc(Id)->Identity.Personality[(int32)EPersonalityAxis::Courage] = 100;
+	}
+
+	// N temoins disent avoir vu Accused frapper Victim. Renvoie l'affaire.
+	uint32 JstTestCase(FSimWorld& World, FNpcId Victim, FNpcId Accused, const TArray<FNpcId>& Witnesses, bool bHearsay)
+	{
+		const int32 Today = (int32)(World.Now / SimTime::Day);
+		for (int32 k = 0; k < Witnesses.Num(); ++k)
+		{
+			JstTestHonest(World, Witnesses[k]);
+			WitnessFact(World, Witnesses[k], EFactType::Struck, Accused, Victim.Value, 1000);
+			if (!bHearsay) { continue; }
+			TArray<FSimFact>& Book = World.Facts[(int32)(World.FindNpc(Witnesses[k]) - World.Population.GetData())];
+			for (FSimFact& F : Book) { if (F.Type == EFactType::Struck && F.Object == Victim.Value) { F.Source = Accused; F.SetTrust(800, 1); } }   // on le lui a dit
+		}
+		const uint32 Id = OpenCase(World, EFactType::Struck, Victim, Victim, FLocationId(), FIntPoint(100000, 100000), Today, 0, false);
+		if (FSimCase* C = World.Cases.FindByPredicate([Id](const FSimCase& X) { return X.Id == Id; })) { C->ToAsk = Witnesses; }
+		return Id;
+	}
+
+	uint64 JstTestPrint(FSimWorld& World)
+	{
+		World.Crimes = FSimCrimeBook();                          // la verite mise a part
+		return ComputeSimWorldFingerprint(World);
+	}
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimRecogniseTest, "VoxelSim.Justice.WhoWasIt", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimRecogniseTest::RunTest(const FString&)
+{
+	const FSightRules R;
+	TestEqual(TEXT("voisin, plein jour, 40 m"), RecognisePerMille(R, 40, 1000, 1000, false, false), 734);
+	TestTrue(TEXT("connaissance, crepuscule, 15 m : 677, a un pres"), FMath::Abs(RecognisePerMille(R, 15, 600, 800, false, false) - 677) <= 1);
+	TestEqual(TEXT("voisin, lune, 10 m"), RecognisePerMille(R, 10, 300, 1000, false, false), 831);
+	TestEqual(TEXT("voisin, lune, 40 m"), RecognisePerMille(R, 40, 300, 1000, false, false), 323);
+	TestEqual(TEXT("voisin deguise, plein jour, 10 m"), RecognisePerMille(R, 10, 1000, 1000, true, false), 280);
+	TestEqual(TEXT("un indice : 16 octets"), (int32)sizeof(FSimClue), 16);
+
+	// Deux cents actes, de nuit sous la lune : on se trompe parfois, et l'erreur ressemble au vrai.
+	FSimWorld World;
+	JstTestWorld(World, 951);
+	const TArray<FNpcId> P = JstTestAdults(World, 12);
+	if (!TestTrue(TEXT("douze adultes"), P.Num() == 12)) { return false; }
+	AdvanceSimTo(World, World.Now + 5 * SimTime::Day);
+	int32 Wrong = 0;
+	for (int32 k = 0; k < 400; ++k)
+	{
+		AdvanceSimTo(World, World.Now + 37 * 60);
+		const FNpcId A = P[k % 12], V = P[(k / 12 + 1 + k) % 12];
+		if (A == V || !World.FindNpc(A)->State.bAlive || !World.FindNpc(V)->State.bAlive) { continue; }
+		FSimAct Act;
+		Act.Fact = EFactType::Struck;
+		Act.Author = A;
+		Act.Victim = V;
+		Act.Meters = NpcPositionMeters(World, *World.FindNpc(V), World.Now);
+		SightAct(World, Act);
+		for (const TArray<FSimFact>& Book : World.Facts) for (const FSimFact& F : Book)
+		{
+			if (F.Type != EFactType::Struck || F.Object != V.Value || F.Subject == A || P.Contains(F.Subject)) { continue; }
+			++Wrong;
+			TestTrue(TEXT("jamais un enfant pris pour un adulte"), World.FindNpc(F.Subject)->GetAgeYears(World.Now) >= 16);
+		}
+	}
+	AddInfo(DescribeJustice(World));
+	TestTrue(TEXT("on reconnait"), World.SightStats.Recognised > 0);
+	TestTrue(TEXT("on se trompe de bonne foi"), World.SightStats.Mistaken > 0 && Wrong > 0);
+	TestTrue(TEXT("la plupart des noms donnes sont justes"), 2 * World.SightStats.Mistaken < World.SightStats.Recognised + World.SightStats.Believed);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimProofRuleTest, "VoxelSim.Justice.ProofRule", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimProofRuleTest::RunTest(const FString&)
+{
+	TestFalse(TEXT("un temoin ne suffit pas"), IsProven(1, false));
+	TestTrue(TEXT("deux temoins"), IsProven(2, false));
+	TestTrue(TEXT("un aveu repete"), IsProven(0, true));
+	TestFalse(TEXT("un indice n'est pas une demi-preuve"), IsHalfProof(0, 1));
+	TestTrue(TEXT("deux indices serieux"), IsHalfProof(0, 2));
+	TestTrue(TEXT("la peur et la prison usent"), ResistanceOf(0, 0, 800, 800, 250, 5, 40) < ResistanceOf(0, 0, 0, 0, 250, 0, 40));
+
+	int32 Two = 0, Rumour = 0, One = 0;
+	for (uint64 Seed = 960; Seed < 966; ++Seed)
+	{
+		for (int32 Kind = 0; Kind < 3; ++Kind)                   // 0 : un temoin ; 1 : deux temoins ; 2 : deux oui-dire
+		{
+			FSimWorld World;
+			JstTestWorld(World, Seed);
+			World.Justice.LiePerMille = 0;
+			World.Justice.BribePerMille = 0;
+			AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
+			TestTrue(TEXT("un prevot et un juge"), FindOffice(World, EOffice::Provost).IsValid() && FindOffice(World, EOffice::Judge).IsValid());
+			const TArray<FNpcId> P = JstTestAdults(World, 4);
+			if (P.Num() < 4) { continue; }
+			TArray<FNpcId> W;
+			W.Add(P[2]);
+			if (Kind > 0) { W.Add(P[3]); }
+			const uint32 Id = JstTestCase(World, P[0], P[1], W, Kind == 2);
+			AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+			const FSimCase* C = FindCase(World, Id);
+			if (!TestTrue(TEXT("l'affaire existe"), C != nullptr)) { return false; }
+			const bool bGuilty = C->Verdict == (uint8)EVerdict::Guilty;
+			if (bGuilty && Kind != 1 && C->Confessed != 2) { AddError(FString::Printf(TEXT("condamne sans preuve :\n%s"), *FormatCase(World, Id))); }
+			One += Kind == 0 && bGuilty; Two += Kind == 1 && bGuilty; Rumour += Kind == 2 && bGuilty;
+			if (Seed == 960) { AddInfo(FormatCase(World, Id)); }
+		}
+	}
+	AddInfo(FString::Printf(TEXT("Condamnes sur 6 : un temoin %d (par aveu), deux temoins %d, deux oui-dire %d"), One, Two, Rumour));
+	TestTrue(TEXT("deux temoins condamnent"), Two >= 4);
+	TestEqual(TEXT("deux oui-dire, jamais"), Rumour, 0);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimInnocentTest, "VoxelSim.Justice.InnocentCanFall", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimInnocentTest::RunTest(const FString&)
+{
+	// Deux voisins de bonne foi ont cru reconnaitre le meme homme, la nuit. Il n'a rien fait, et personne ne le sait.
+	for (uint64 Seed = 970; Seed < 980; ++Seed)
+	{
+		FSimWorld World;
+		JstTestWorld(World, Seed);
+		World.Justice.LiePerMille = 0;
+		AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
+		const TArray<FNpcId> P = JstTestAdults(World, 4);
+		if (P.Num() < 4) { continue; }
+		const uint32 Id = JstTestCase(World, P[0], P[1], { P[2], P[3] }, false);
+		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
+		const FSimCase* C = FindCase(World, Id);
+		if (!C || C->Verdict != (uint8)EVerdict::Guilty || C->Accused != P[1]) { continue; }
+		const FString Text = FormatCase(World, Id);
+		AddInfo(Text);
+		TestTrue(TEXT("la chaine se lit"), Text.Contains(FString::Printf(TEXT("%u, temoin direct, contre %u"), P[2].Value, P[1].Value)) && Text.Contains(FString::Printf(TEXT("%u, temoin direct, contre %u"), P[3].Value, P[1].Value)));
+		TestFalse(TEXT("la verite ne le connait pas"), FCrimeTruth::Rows(World).ContainsByPredicate([&P](const FSimCrime& X) { return X.Author == P[1] && X.Victim == P[0]; }));
+		return true;
+	}
+	AddError(TEXT("aucun innocent condamne en dix villages"));
+	return false;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimNobodyKnowsTest, "VoxelSim.Justice.NobodyKnowsWhy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimNobodyKnowsTest::RunTest(const FString&)
+{
+	// Methode forte : on echange en secret les coupables du registre. Rien d'autre au monde ne doit changer.
+	int64 Opened = 0, Guilty = 0;
+	int32 Swapped = 0;
+	for (uint64 Seed = 981; Seed < 984; ++Seed)
+	{
+		FSimWorld World;
+		JstTestWorld(World, Seed);
+		World.Conflict.Plot.TavernBlowsPerMillion = 20000;        // beaucoup d'affaires en peu de temps
+		AdvanceSimTo(World, World.Now + 120 * SimTime::Day);
+		TArray<uint8> Bytes;
+		{ FMemoryWriter Ar(Bytes, true); SerializeSimWorld(Ar, World); }
+		FSimWorld Other;
+		JstTestWorld(Other, Seed);
+		Other.Conflict = World.Conflict;
+		{ FMemoryReader Ar(Bytes, true); TestTrue(TEXT("relu, une enquete en cours"), SerializeSimWorld(Ar, Other)); }
+		const TArray<FNpcId> P = JstTestAdults(Other, 8);
+		for (FSimCrime& X : FCrimeTruth::MutableRows(Other)) { const FNpcId New = P[(int32)(X.Id % P.Num())]; Swapped += New != X.Author; X.Author = New; }
+		AdvanceSimTo(World, World.Now + 120 * SimTime::Day);
+		AdvanceSimTo(Other, Other.Now + 120 * SimTime::Day);
+		Opened += World.JusticeStats.Opened;
+		Guilty += World.JusticeStats.Guilty;
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
+		for (const FSimCase& C : World.Cases)
+		{
+			for (const FSimSuspect& S : C.Suspects)
+			{
+				if (!C.Deposits.ContainsByPredicate([&S](const FSimDeposition& D) { return D.Against == S.Npc; })) { AddError(FString::Printf(TEXT("un suspect sans raison :\n%s"), *FormatCase(World, C.Id))); }
+			}
+		}
+		TestTrue(TEXT("tout le reste est identique"), JstTestPrint(World) == JstTestPrint(Other));
+	}
+	AddInfo(FString::Printf(TEXT("%lld affaires, %lld condamnes, %d coupables echanges en secret"), (long long)Opened, (long long)Guilty, Swapped));
+	TestTrue(TEXT("des affaires, des condamnes, des echanges"), Opened > 0 && Guilty > 0 && Swapped > 0);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHeldTest, "VoxelSim.Justice.HeldLivesAndLeaves", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimHeldTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	JstTestWorld(World, 990);
+	AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
+	const TArray<FNpcId> P = JstTestAdults(World, 1);
+	if (!TestTrue(TEXT("un adulte"), P.Num() == 1)) { return false; }
+	const int64 Money = TotalMoney(World);
+	FSimSentence S;
+	S.Npc = P[0];
+	S.SinceDay = (int32)(World.Now / SimTime::Day);
+	S.UntilDay = S.SinceDay + 30;
+	S.Kind = (uint8)ESentence::Jail;
+	World.Sentences.Add(S);
+	AdvanceSimTo(World, World.Now + SimTime::Day);
+	int32 Held = 0, Outside = 0, Hungry = 0;
+	for (int32 h = 0; h < 27 * 24 && World.FindNpc(P[0])->State.bAlive; ++h)
+	{
+		AdvanceSimTo(World, World.Now + 3600);
+		const FNpcRecord& R = *World.FindNpc(P[0]);
+		Held += R.State.Activity.Type == ENpcActivity::Held;
+		Outside += R.State.Activity.Type != ENpcActivity::Held && R.State.Activity.Type != ENpcActivity::Sleep;
+		Hungry = FMath::Max<int32>(Hungry, R.State.HungryDays);
+	}
+	AddInfo(FString::Printf(TEXT("Cachot : %d heures enferme, %d ailleurs, %d jours de faim au plus"), Held, Outside, Hungry));
+	TestTrue(TEXT("il vit"), World.FindNpc(P[0])->State.bAlive);
+	TestTrue(TEXT("il reste enferme"), Held > 300 && Outside == 0);
+	TestTrue(TEXT("on lui porte a manger"), Hungry <= 2);
+	TestEqual(TEXT("l'argent ne bouge pas"), TotalMoney(World), Money);
+	AdvanceSimTo(World, World.Now + 6 * SimTime::Day);
+	TestTrue(TEXT("il sort"), FindHeld(World, P[0]) == nullptr && World.FindNpc(P[0])->State.Activity.Type != ENpcActivity::Held);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimAppointTest, "VoxelSim.Justice.AppointKeepsPopulation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimAppointTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	JstTestWorld(World, 995);
+	TArray<uint16> Jobs;
+	for (const FNpcRecord& R : World.Population) { Jobs.Add((uint16)R.State.Job.Value); }
+	AppointWatch(World);
+	bool bSame = Jobs.Num() == World.Population.Num();
+	for (int32 k = 0; bSame && k < Jobs.Num(); ++k) { bSame = Jobs[k] == (uint16)World.Population[k].State.Job.Value; }
+	TestTrue(TEXT("aucun metier ne change"), bSame);
+	int32 Provosts = 0, Judges = 0, Sergeants = 0;
+	for (const FSimOffice& O : World.Offices)
+	{
+		Provosts += O.Office == (uint8)EOffice::Provost;
+		Judges += O.Office == (uint8)EOffice::Judge;
+		Sergeants += O.Office == (uint8)EOffice::Sergeant;
+		TestTrue(TEXT("un adulte"), World.FindNpc(O.Npc)->GetAgeYears(World.Now) >= 20);
+	}
+	TestTrue(TEXT("un prevot, un juge, des sergents"), Provosts == 1 && Judges == 1 && Sergeants >= 1 && Sergeants <= World.Justice.MaxSergeants);
+	const TArray<FSimOffice> Before = World.Offices;
+	AppointWatch(World);
+	TestEqual(TEXT("deux fois : rien de plus"), World.Offices.Num(), Before.Num());
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimPlotTest.cpp` (modifié)

Justice coupée là où l'essai mesure la 9A.

```diff
--- avant
+++ apres
@@ -80,4 +80,5 @@
 		World.Conflict.Plot.ConfessPerMille = 0;                 // sans aveu, personne ne peut savoir
 		World.Conflict.Plot.AskFriendPerMille = 0;
+		World.Justice.Sight.RangeDark = World.Justice.Sight.RangeDay = 0;   // sans temoin : c'est le sujet de cet essai
 		if (!TestTrue(TEXT("le projet commence"), PltTestMurder(World, A, B))) { return false; }
 		Attempts += (int32)World.PlotStats.Attempts;
```

### `Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h` (modifié)

L'activité « enfermé ».

```diff
--- avant
+++ apres
@@ -113,4 +113,5 @@
 	Care = 15,               // au chevet d'un malade (phase 8)
 	Steal = 16,              // chez un autre, ou dans son champ (phase 9). Ne jamais l'envoyer tel quel a un client
+	Held = 17,               // au cachot ou au pilori (phase 9B)
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Le domaine de hasard de la justice.

```diff
--- avant
+++ apres
@@ -64,4 +64,5 @@
 	Talk = 24,               // phase 8 : deformations, liaisons vues, coupables
 	Fight = 26,              // phase 9 : echanges d'un combat
+	Justice = 27,            // phase 9B : temoins, enquete, peines
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

L'exécution dans la chronique.

```diff
--- avant
+++ apres
@@ -60,4 +60,5 @@
 	Killing         = 12,  // phase 9 : A = trouve mort, tue. Par qui : la chronique ne le sait pas.
 	Fire            = 13,  // phase 9 : A = mort dans l'incendie de sa maison
+	Execution       = 14,  // phase 9B : A = mis a mort par la justice
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimJustice.h` (nouveau fichier)

Les données sauvegardées, les réglages, et les deux fonctions de preuve.

```diff
--- avant
+++ apres
@@ -0,0 +1,116 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimSight.h"
+
+struct FSimWorld;
+struct FSimActivityChoice;
+
+// =====================================================================
+//  Phase 9B, sections 11 a 14 : le prevot, l'enquete, la preuve, la peine.
+//
+//  REGLE : ce fichier ne lit JAMAIS la verite (SimCrimeTruth.h : l'essai TruthIsLocked). Un suspect a toujours une raison
+//  visible : un temoin, un oui-dire, un indice, un conflit connu. FSimDeposition garde qui a dit quoi, pour VoxelAI.Case.
+//
+//  Condamner demande DEUX TEMOINS DIRECTS ou UN AVEU repete. Une demi-preuve (un temoin, ou deux indices) permet seulement
+//  d'interroger durement ou de demander un duel.
+//
+//  Prevot, sergent et juge sont des FONCTIONS (World.Offices), pas des metiers : le tirage des metiers ne change pas.
+//  Les amendes vont a la victime, puis a la halle, qui est deja la bourse du seigneur et paie deja les gardes.
+// =====================================================================
+
+// Valeurs SAUVEGARDEES : ajouter avant Count.
+enum class EOffice : uint8 { None = 0, Provost = 1, Sergeant = 2, Judge = 3, Count };
+enum class ECaseStage : uint8 { Inquiry = 0, Pressure = 1, Duel = 2, Closed = 3, Count };
+enum class EVerdict : uint8 { Open = 0, Guilty = 1, Freed = 2, Unsolved = 3, Count };
+enum class ESentence : uint8 { None = 0, Restore = 1, Fine = 2, Pillory = 3, Jail = 4, Banish = 5, Death = 6, Custody = 7, Count };
+enum class EDepositionKind : uint8 { Direct = 0, Hearsay = 1, Clue = 2, KnownConflict = 3, Alibi = 4, NamedByAccused = 5, Confession = 6, Denial = 7, Bribe = 8, Count };
+
+struct FSimOffice { FNpcId Npc; uint8 Office = 0; int32 SinceDay = 0; };
+struct FSimSuspect { FNpcId Npc; int32 Weight = 0; uint8 Direct = 0; uint8 Clues = 0; };
+struct FSimDeposition { FNpcId By, Against; int32 Day = 0; int16 Weight = 0; uint8 Kind = 0; };
+
+struct FSimCase                        // World.Cases, par Id
+{
+	uint32      Id = 0;
+	FNpcId      Victim, Plaintiff, Accused;
+	FLocationId Where;
+	FIntPoint   Meters = FIntPoint::ZeroValue;
+	int32       EventDay = 0, OpenDay = 0, NextDay = 0, CloseDay = 0;
+	int32       Value = 0;             // deniers perdus, a peu pres
+	EFactType   Fact = EFactType::None;
+	uint8       Stage = 0, Verdict = 0, Sentence = 0;
+	uint8       Grave = 0;             // meurtre, incendie, agression au couteau
+	uint8       Sessions = 0, Means = 0;
+	uint8       Confessed = 0;         // 1 : hier, dans la salle ; 2 : repete
+	uint8       bSearched = 0;
+	uint8       bOverturned = 0;       // un autre a avoue : le premier condamne etait innocent
+	TArray<FSimSuspect>     Suspects;  // six au plus
+	TArray<FNpcId>          ToAsk, Asked;
+	TArray<FSimClue>        Clues;     // quatre au plus
+	TArray<FSimDeposition>  Deposits;
+};
+
+struct FSimSentence { FNpcId Npc; uint32 Case = 0; int32 SinceDay = 0, UntilDay = 0; uint8 Kind = 0; };   // enferme ou au pilori en ce moment
+struct FSimBlackmail { FNpcId By, Payer; int32 NextDay = 0, UntilDay = 0; };
+
+struct FJusticeRules
+{
+	bool bEnabled = true;              // faux : exactement la phase 9A
+	FSightRules Sight;
+	int32 WatchRoundMeters = 400;      // [P] le guet passe quelque part dans ce rayon
+	int32 PerSergeant = 300, MaxSergeants = 4;
+	int32 MaxOpen = 8, MaxSuspects = 6, AskPerDay = 3, InquiryDays = 20;
+	int32 KeepDays = 1095;             // les affaires fermees ; un meurtre reste
+	int32 WeightDirect = 400, WeightHearsay = 60, WeightConflict = 120, WeightAlibi = -300;
+	int32 ComplainTheft = 350, ComplainBlows = 300, ComplainStrong = 700, ComplainGrave = 900;   // [P]
+	int32 HearsayFrom = 300;
+	int32 Pressure[3] = { 100, 250, 500 };
+	int32 MaxSessions = 3, JailDaySoftens = 40, TortureDeath = 10;
+	int32 DuelPerMille = 400;          // [P] une partie le demande et le juge accepte
+	int32 LiePerMille = 120, LieForce = 500, LieHonour = 30;   // [P] accuser a tort, expres
+	int32 BribePerMille = 300, BribeMoney = 60, BribeHonour = 30;   // [P]
+	int32 BlackmailPerMille = 200, BlackmailMonths = 12;   // [P]
+	int32 FearPerSentence = 150, FearMax = 1500;
+	int32 CrowdMax = 60;
+};
+
+struct FJusticeStats
+{
+	int64 Opened = 0, ByKind[5] = {}, Guilty = 0, Freed = 0, Unsolved = 0, Overturned = 0;
+	int64 ByWitness = 0, ByConfession = 0, ByDuel = 0;
+	int64 Asked = 0, Silent = 0, Lies = 0, Bribes = 0, BribeMoney = 0, Blackmails = 0, BlackmailMoney = 0;
+	int64 Sessions = 0, Tortures = 0, TortureRefused = 0, DiedInRoom = 0, Recanted = 0, Duels = 0, Cheats = 0;
+	int64 Sentences[(int32)ESentence::Count] = {};
+	int64 FinesPaid = 0;
+};
+
+VOXELAISIMULATIONMODULE_API bool JusticeOn(const FSimWorld& World);
+/** Le prevot, les sergents et le juge ; remplace les morts. Ne touche a aucun metier. */
+VOXELAISIMULATIONMODULE_API void AppointWatch(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FNpcId FindOffice(const FSimWorld& World, EOffice Office);
+VOXELAISIMULATIONMODULE_API FNpcId NightWatch(const FSimWorld& World, int32 Which);   // 0 ou 1 : l'adulte de garde cette nuit
+/** Une plainte, un corps. 0 : pas de prevot, trop d'affaires, ou deja ouverte. */
+VOXELAISIMULATIONMODULE_API uint32 OpenCase(FSimWorld& World, EFactType Fact, FNpcId Victim, FNpcId Plaintiff, FLocationId Where, FIntPoint Meters, int32 EventDay, int32 Value, bool bGrave);
+/** La victime ira-t-elle voir le prevot ? Puis OpenCase. */
+VOXELAISIMULATIONMODULE_API uint32 Complain(FSimWorld& World, EFactType Fact, FNpcId Victim, FNpcId Plaintiff, FLocationId Where, FIntPoint Meters, int32 EventDay, int32 Value, bool bGrave, int32 PerMille);
+VOXELAISIMULATIONMODULE_API void JusticeVillageDay(FSimWorld& World);
+
+/** Section 12.2, pur. Sous 0, il cede. La formule ne sait pas s'il est coupable. */
+VOXELAISIMULATIONMODULE_API int32 ResistanceOf(int32 Courage, int32 Discipline, int32 Fear, int32 Guilt, int32 Pressure, int32 JailDays, int32 SoftensPerDay);
+/** Section 12.1, pur. */
+VOXELAISIMULATIONMODULE_API bool IsProven(int32 DirectWitnesses, bool bConfessedTwice);
+VOXELAISIMULATIONMODULE_API bool IsHalfProof(int32 DirectWitnesses, int32 SeriousClues);
+
+VOXELAISIMULATIONMODULE_API const FSimSentence* FindHeld(const FSimWorld& World, FNpcId Npc);   // enferme ou expose : il ne choisit plus
+VOXELAISIMULATIONMODULE_API FSimActivityChoice HeldActivity(const FSimWorld& World, const FNpcRecord& R);
+VOXELAISIMULATIONMODULE_API void HeldActivityEnd(FSimWorld& World, FNpcId Npc);                 // sa famille lui apporte a manger
+/** Ce qu'il craint : les peines qu'il a vues ou apprises. Base si la justice n'existe pas. */
+VOXELAISIMULATIONMODULE_API int32 BelievedPunishment(const FSimWorld& World, const FNpcRecord& R, int32 Base);
+
+VOXELAISIMULATIONMODULE_API const FSimCase* FindCase(const FSimWorld& World, uint32 Id);
+VOXELAISIMULATIONMODULE_API bool ValidateJustice(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeJustice(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString FormatCase(const FSimWorld& World, uint32 Id);
+VOXELAISIMULATIONMODULE_API void SerializeJustice(FArchive& Ar, FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlot.h` (modifié)

Une fonction devient publique.

```diff
--- avant
+++ apres
@@ -65,4 +65,5 @@
 	int64 Started = 0, Abandoned = 0, NoChance = 0, Attempts = 0, Murders = 0, Survived = 0;
 	int64 Helped = 0, Dissuaded = 0, Found = 0, FoundBySearch = 0, FoundLate = 0, Confessed = 0, Brawls = 0, Separated = 0, Tavern = 0, WoundDeaths = 0;
+	int64 RightVerdicts = 0, WrongVerdicts = 0;   // mesure seulement : la justice ne les lit jamais
 	int64 MurdersByMotive[16] = {};
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSight.h` (nouveau fichier)

Un indice de 20 octets, jamais un nom.

```diff
--- avant
+++ apres
@@ -0,0 +1,68 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimTalk.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  Phase 9B, section 10 : ce que l'on a vu, et ce qui reste sur place.
+//
+//  C'est l'ACTE qui appelle SightAct, au moment ou il a lieu, avec son vrai auteur. Ce fichier rend deux choses :
+//   - des faits dans les carnets de ceux qui ont vu, avec le nom qu'ILS croient avoir reconnu, parfois faux ;
+//   - des indices, qui ne contiennent JAMAIS de nom : une taille, une couleur, une sorte d'arme.
+//  Apres, le vrai auteur est oublie. L'enquete (SimJustice) ne lit que les carnets et les indices.
+// =====================================================================
+
+// Valeurs SAUVEGARDEES.
+enum class EClueKind : uint8 { None = 0, Wound = 1, Footprint = 2, Cloth = 3, Tool = 4, Count };
+
+struct FSimClue                        // World.Clues, par ordre d'arrivee : 20 octets, quelques dizaines de lignes
+{
+	int32     Day = 0;
+	FIntPoint Meters = FIntPoint::ZeroValue;
+	uint16    Value = 0;               // sorte d'arme ; classe de taille + 16 s'il boite ; couleur ; indice d'outil
+	uint8     Kind = 0;
+	uint8     Strength = 0;            // 0..100 : facilite a le trouver
+};
+
+struct FSimAct
+{
+	EFactType Fact = EFactType::None;
+	FNpcId    Author, Victim;
+	FLocationId Where;                 // invalide : dehors
+	FIntPoint Meters = FIntPoint::ZeroValue;
+	uint8     Weapon = 0;              // EFightWeapon ; 0 : pas de plaie
+	bool      bHidden = false;         // il s'est couvert le visage
+	bool      bInsideOnly = false;     // rien a voir de l'exterieur
+};
+
+struct FSightRules
+{
+	int32 RangeDark = 20, RangeDay = 130;
+	int32 LightDay = 1000, LightDusk = 600, LightMoon = 300, LightNight = 50;
+	int32 Sure = 600, Believes = 200;
+	int32 FaceHidden = 300, ScarBonus = 200;
+	int32 IndoorsSeesOut = 150;        // [P] par la porte ou la fenetre
+	int32 ClearView = 500;             // [P] plus de 20 m : rien ne cache la scene
+	int32 MaxWatchers = 8;
+	int32 HeightCm = 6;                // on confond des gens de taille proche
+	int32 FootprintDays = 5, ClothDays = 20, OtherDays = 60;
+	int32 FootprintPerMille = 500, ClothPerMille = 150;   // [P]
+};
+
+struct FSightStats { int64 Acts = 0, Watchers = 0, Recognised = 0, Believed = 0, Mistaken = 0, Shapes = 0, Clues = 0; };
+
+/** Section 10.1, pur : 0 a 1000. Les cinq lignes du tableau du cahier sont un essai. */
+VOXELAISIMULATIONMODULE_API int32 RecognisePerMille(const FSightRules& Rules, int32 DistanceMeters, int32 Light, int32 Familiarity, bool bHidden, bool bKnownScar);
+VOXELAISIMULATIONMODULE_API int32 LightAt(const FSimWorld& World, FSimTime Time);
+VOXELAISIMULATIONMODULE_API int32 FamiliarityPerMille(const FSimWorld& World, FNpcId Holder, FNpcId Other);
+VOXELAISIMULATIONMODULE_API int32 FootprintClass(const FSimWorld& World, const FNpcRecord& R);
+VOXELAISIMULATIONMODULE_API int32 ClothColour(const FSimWorld& World, FNpcId Npc);
+/** Renvoie le nombre de gens qui croient savoir qui c'est. */
+VOXELAISIMULATIONMODULE_API int32 SightAct(FSimWorld& World, const FSimAct& Act);
+/** Dans une maison ou un champ, puis SightAct. */
+VOXELAISIMULATIONMODULE_API int32 SightAt(FSimWorld& World, EFactType Fact, FNpcId Author, FNpcId Victim, FLocationId Where);
+VOXELAISIMULATIONMODULE_API void  SightVillageDay(FSimWorld& World);   // les indices s'effacent
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimClue& C);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les tableaux de la justice.

```diff
--- avant
+++ apres
@@ -23,4 +23,5 @@
 #include "Sim/SimTalk.h"
 #include "Sim/SimConflict.h"
+#include "Sim/SimJustice.h"
 #include "Sim/SimCrimeBook.h"
 
@@ -67,4 +68,5 @@
 	FTalkRules         Talk;
 	FConflictRules     Conflict;
+	FJusticeRules      Justice;
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
@@ -135,4 +137,5 @@
 	FTalkRules           Talk;
 	FConflictRules       Conflict;
+	FJusticeRules        Justice;
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
@@ -210,4 +213,10 @@
 	TArray<FSimCorpse>           Corpses;           // phase 9 : corps pas encore trouves
 	TArray<FSimConfession>       Confessions;       // phase 9 : aveux faits de soi-meme
+	TArray<FSimClue>             Clues;             // phase 9B : ce qui reste sur place. Jamais de nom
+	TArray<FSimOffice>           Offices;           // phase 9B : prevot, sergents, juge
+	TArray<FSimCase>             Cases;             // phase 9B : les affaires, par Id
+	uint32                       LastCaseId = 0;
+	TArray<FSimSentence>         Sentences;         // phase 9B : enfermes ou exposes en ce moment
+	TArray<FSimBlackmail>        Blackmails;        // phase 9B
 	FSimCrimeBook                Crimes;            // phase 9 : la verite, fermee (SimCrimeTruth.h)
 
@@ -270,4 +279,6 @@
 	FFireStats                   FireStats;
 	FPlotStats                   PlotStats;
+	FSightStats                  SightStats;
+	FJusticeStats                JusticeStats;
 	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
 	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-nojustice`, et la ligne « Verdicts ».

```diff
--- avant
+++ apres
@@ -113,4 +113,5 @@
 	Config.Talk.bEnabled = !FParse::Param(*Params, TEXT("notalk"));                // -notalk : la phase 8C coupee (doit refaire la 8B)
 	Config.Conflict.bEnabled = !FParse::Param(*Params, TEXT("noconflict"));        // -noconflict : la phase 9A coupee (doit refaire la 8D)
+	Config.Justice.bEnabled = !FParse::Param(*Params, TEXT("nojustice"));          // -nojustice : la phase 9B coupee (doit refaire la 9A)
 	Config.Talk.bAffairs = !FParse::Param(*Params, TEXT("noaffair"));
 	Config.Talk.bLies = !FParse::Param(*Params, TEXT("nolie"));
@@ -242,4 +243,6 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFires(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribePlots(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeJustice(World));
+		UE_LOG(LogSimBench, Display, TEXT("Verdicts : %lld justes, %lld innocents condamnes ; tavernes %lld, morts de plaies nommees %lld"), (long long)World.PlotStats.RightVerdicts, (long long)World.PlotStats.WrongVerdicts, (long long)World.PlotStats.Tavern, (long long)World.PlotStats.WoundDeaths);
 		if (Config.Talk.bRecordTalks) { UE_LOG(LogSimBench, Display, TEXT("%s"), *ListRumours(World, 30)); }
 		int32 Counts[(int32)EChronicleType::Count] = {};                              // depuis le present : naissances, morts, mariages, morts de faim
```
