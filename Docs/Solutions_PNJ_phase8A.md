# Solutions — phase 8A

Toutes ces solutions ont été compilées et testées, puis retirées du code.

## 1. 280, donc oui

- Enjeu : 500 x 1000 / 1000 = 500. Écart : (1000 - 400) x 1000 / 1000 = 600.
- 200 + 5 x 40 + 3 x 20 = 460. Puis 600 x 500 x 600 / 1 000 000 = 180. **460 - 180 = 280**, positif : accepté.

Avec un prétendant sans aucune fortune, l'écart passe à 1000 et l'accord à 160 : toujours oui, grâce aux deux bonnes opinions.

## 2. Sans l'arrondi, rien ne monte jamais

Une valeur de 1 sur 730 jours vaut, le lendemain, 1 x 729 / 730 = 0,99. La division entière **tronque** : 0. On ajoute 1 : on
revient à 1. Les trois premiers jours donnent 1, 1, 1, et ainsi pour toujours. Avec l'arrondi : 1, 2, 3.
Le test est `VoxelSim.Bond.MergeRounding`.

## 3. Il manque la comparaison du genre

La vraie ligne contient `S.Kind == (uint8)Kind`. Sans elle, une moisson et une veille de malade rendues le même mois
fusionnent sous le **premier** genre. La fiche dirait « a rentré mon blé, poids 60 », alors qu'il a surtout veillé un enfant malade.

## 4. Le numéro est dans les sauvegardes

```cpp
	Teaching = 8,        // Public/Sim/SimCouple.h, juste avant Count
```
```cpp
		TEXT("garde d'enfant"), TEXT("defense"), TEXT("recherche"), TEXT("apprentissage") };   // SimService.cpp
```

Décaler les numéros transformerait les services des parties existantes : un hébergement deviendrait un apprentissage.
Sans le nom, `static_assert(..., "un nom par service")` arrête la **compilation**. C'est mieux qu'un « ? » découvert en jeu.

## 5. Le dernier service

```cpp
int32 DaysSinceService(const FSimWorld& World, FNpcId Owner, FNpcId Helper)
{
	const TArray<int32>* Mine = World.ServicesByOwner.Find(Owner.Value);
	if (!Mine) { return -1; }
	int32 Last = -1;
	for (const int32 P : *Mine)
	{
		const FSimService& S = World.Services[P];
		if (S.Weight > 0 && S.Helper == Helper) { Last = FMath::Max(Last, S.Day); }
	}
	return Last < 0 ? -1 : ServToday(World) - Last;
}
```

`Weight > 0` : un service oublié garde sa ligne jusqu'au ménage annuel. On prend le maximum, car deux genres de services peuvent
coexister, et une fusion remet la date à jour sans changer la place dans la liste.

## 6. Le même métier

```cpp
	SameTrade     = 18,  // SimSocial.h, avant Count
```
```cpp
	return Reason <= EOpinionReason::Compatibility || Reason == EOpinionReason::Helped || Reason == EOpinionReason::Reputation || Reason == EOpinionReason::SameTrade;
```
```cpp
	int32 SameTradeValue    = 5;                                        // les reglages, SimSocial.h
```
```cpp
		case EOpinionReason::SameTrade:     return TEXT("SameTrade");   // SimSocial.cpp
```
```cpp
		// dans ComputeOpinionLines, apres le conjoint
		if (StateA.Job.IsValid() && StateA.Job == StateB.Job && bAreBothAlive) { AddComputedLine(Out, EOpinionReason::SameTrade, World.Social.SameTradeValue); }
```

`ComputeOpinionLines` sert à la fois à la fiche et à la somme : l'écrire là suffit pour les deux. Oublier `IsComputedReason`
laisserait quelqu'un stocker cette raison, et elle compterait deux fois.

## Le test complet

Les outils communs :

```cpp
namespace
{
	void SolMakeWorld(FSimWorld& World)
	{
		FPopulationGenParams P;
		P.WorldSeed = 5;
		P.TownId = 12;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 40 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Health.bPlagueArrives = false;
		CreateSimWorld(World, P, FSimRules(), 30, Config);
		EnableDailyLife(World);
	}

	// Des adultes de maisons differentes, sans parente.
	TArray<FNpcId> SolStrangers(const FSimWorld& World, int32 N)
	{
		TArray<FNpcId> Out;
		TArray<uint32> Homes;
		for (const FNpcRecord& R : World.Population)
		{
			if (Out.Num() >= N || !IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 18 || Homes.Contains(R.State.Home.Value)) { continue; }
			bool bFar = true;
			for (const FNpcId& O : Out) { bFar &= !AreNearKin(World, R, *World.FindNpc(O)); }
			if (bFar) { Homes.Add(R.State.Home.Value); Out.Add(R.Identity.Id); }
		}
		return Out;
	}

	void SolLike(FSimWorld& World, FNpcId A, FNpcId B, int32 Value)
	{
		const int32 Delta = Value - GetOpinion(World, A, B, World.Now);
		MergeOpinion(World, A, B, EOpinionReason::FamilyAlliance, Delta, Delta, 200 * SimTime::Year);
	}
}
```

```cpp
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSolATest, "VoxelSim.Solutions.A", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSolATest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("A1"), FamilyAccord(40, 20, 1000, 400, 1000), 280);
	TestEqual(TEXT("A4"), FString(ServiceKindName(EServiceKind::Teaching)), FString(TEXT("apprentissage")));

	FSimWorld World;
	SolMakeWorld(World);
	const TArray<FNpcId> S = SolStrangers(World, 2);
	if (!TestEqual(TEXT("deux inconnus"), S.Num(), 2)) { return false; }
	TestEqual(TEXT("A5 : aucun service"), DaysSinceService(World, S[0], S[1]), -1);
	AddService(World, S[0], S[1], EServiceKind::Teaching, 50);
	TestEqual(TEXT("A5 : aujourd'hui"), DaysSinceService(World, S[0], S[1]), 0);
	World.Now += 12 * SimTime::Day;
	TestEqual(TEXT("A5 : douze jours"), DaysSinceService(World, S[0], S[1]), 12);
	TestEqual(TEXT("A5 : pas dans l'autre sens"), DaysSinceService(World, S[1], S[0]), -1);
	World.Now -= 12 * SimTime::Day;

	FNpcRecord& A = *World.FindNpc(S[0]);
	FNpcRecord& B = *World.FindNpc(S[1]);
	A.State.Job.Value = 1;
	B.State.Job.Value = 2;
	const int32 Other = GetOpinion(World, S[0], S[1], World.Now);
	B.State.Job.Value = 1;
	TestEqual(TEXT("A6 : le meme metier"), GetOpinion(World, S[0], S[1], World.Now), Other + World.Social.SameTradeValue);
	TestTrue(TEXT("A6 : jamais stockee"), IsComputedReason(EOpinionReason::SameTrade));
	return true;
}
```
