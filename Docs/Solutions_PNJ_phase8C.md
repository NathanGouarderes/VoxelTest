# Solutions — phase 8C

Toutes ces solutions ont été compilées et testées, puis retirées du code.

## 1. 704, puis 480

- Confiance : 500 + 240 = 740.
- Premier ami : 1000 x 740 / 1000 = 740, puis x 950 / 1000 = 703. Rangé : **704** (22 x 32).
- Second : 704 x 740 / 1000 = 520, puis x 950 / 1000 = 494. Rangé : **480** (15 x 32).

Au-delà de quatre ou cinq bouches, il ne reste presque rien : une rumeur s'éteint d'elle-même.

## 2. La même bouche n'est pas une deuxième source

Le premier soir, Gilles apprend la nouvelle de Hugues : 704. Le lendemain, Hugues la répète. Sans cette condition, le code y
verrait une confirmation indépendante : 704 devient 896, puis 900 le surlendemain. Deux voisins isolés fabriqueraient une quasi-certitude
à partir d'une seule phrase. Le test est `VoxelSim.Talk.NoEcho`.

## 3. Le lieu, sans le type d'activité

La liste n'est nettoyée que par certaines lectures. Prends quelqu'un qui a bu à la taverne, puis y reste à attendre : il est encore dans
la liste, le lieu est le bon, l'heure aussi. Il devient témoin. Au chargement, la liste est **refaite** à partir des activités où l'on se
rencontre : attendre n'en est pas une, il n'y est plus. Les deux parties divergent dès la première rencontre des amants.

La correction utilise la même règle des deux côtés :

```cpp
if (IsSharingPlace(X, Where, World.Now) && X.State.Activity.Arrive <= World.Now) { Around.Add(O.Id); }
```

## 4. « A soigné »

```cpp
	CaredSick = 20,           // SimTalk.h, avant Count. Object : le malade
```
```cpp
		{ TEXT("a soigne"),                 15,    0,  500,  1825, ESimValue::Count,  false, false, false },
```

Le code qui s'en sert existait déjà : `ReputationValue` additionne **toutes** les lignes du carnet, et `TlkGather` compare **toutes** les
importances. C'est l'intérêt d'une table.

## 5. Ceux qui savent

```cpp
int32 CountKnowers(const FSimWorld& World, EFactType Type, FNpcId Subject, uint32 Object)
{
	int32 N = 0;
	for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) && FindFact(World, R.Identity.Id, Type, Subject, Object) ? 1 : 0; }
	return N;
}
```

À n'utiliser que dans un test ou une fiche. Une décision qui la lirait donnerait à un habitant une connaissance qu'il n'a pas.

## 6. La nouvelle naît d'un soin

```cpp
	if (bGuest) { WitnessHome(World, Where, EFactType::CaredSick, Carer, Patient.Value); }   // HealthCareEnd, apres AddService
```

Une seule ligne : voir, retenir, raconter, déformer, juger, tout le reste suit. Le malade, lui, ne compte pas ce fait dans sa
réputation du soignant : il a déjà la raison `Helped`. `ReputationValue` ignore ce qui **m'**est arrivé, pour ne pas le compter deux fois.

## Le test complet

Les outils (`SolMakeWorld`, `SolStrangers`, `SolLike`) sont dans les solutions de la 8A.

```cpp
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSolCTest, "VoxelSim.Solutions.C", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSolCTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	SolMakeWorld(World);
	World.Talk.DistortPerMille = 0;
	const TArray<FNpcId> S = SolStrangers(World, 4);
	if (!TestEqual(TEXT("quatre inconnus"), S.Num(), 4)) { return false; }
	const FNpcId Carer = S[0], Patient = S[1];
	SolLike(World, S[2], S[1], 60);
	SolLike(World, S[3], S[2], 60);

	TestTrue(TEXT("malade"), CatchDisease(World, Patient, 0));
	World.Now += 3 * SimTime::Day;
	TestEqual(TEXT("C5 : personne"), CountKnowers(World, EFactType::CaredSick, Carer, Patient.Value), 0);
	TestTrue(TEXT("C6 : il le veille"), HealthCareEnd(World, Carer, World.FindNpc(Patient)->State.Home));
	const FSimFact* Seen = FindFact(World, Patient, EFactType::CaredSick, Carer, Patient.Value);
	if (!TestNotNull(TEXT("C6 : le malade s'en souvient"), Seen)) { return false; }
	const int32 Home = CountKnowers(World, EFactType::CaredSick, Carer, Patient.Value);
	const int32 Before = GetOpinion(World, S[2], Carer, World.Now);
	const FSimFact First = *Seen;
	TestTrue(TEXT("dit a un ami"), TellFact(World, S[1], S[2], First));
	const FSimFact* Second = FindFact(World, S[2], EFactType::CaredSick, Carer, Patient.Value);
	if (!TestNotNull(TEXT("il le sait"), Second)) { return false; }
	const int32 C2 = Second->Certainty();
	const FSimFact Copy = *Second;
	TestTrue(TEXT("puis a l'ami de l'ami"), TellFact(World, S[2], S[3], Copy));
	const FSimFact* Third = FindFact(World, S[3], EFactType::CaredSick, Carer, Patient.Value);
	if (!TestNotNull(TEXT("il le sait aussi"), Third)) { return false; }
	AddInfo(FString::Printf(TEXT("C1 : 1000, %d, %d ; C5 : %d a la maison puis %d"), C2, Third->Certainty(), Home, CountKnowers(World, EFactType::CaredSick, Carer, Patient.Value)));
	TestTrue(TEXT("C1 : 704 puis 480"), C2 == 704 && Third->Certainty() == 480);
	TestEqual(TEXT("C5 : deux de plus"), CountKnowers(World, EFactType::CaredSick, Carer, Patient.Value), Home + 2);
	TestTrue(TEXT("C4 : on estime davantage celui qui soigne"), GetOpinion(World, S[2], Carer, World.Now) > Before);
	return true;
}
```
