# Solutions — phase 11C

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) 20 × 5 + 10 − 120 × (100 + 100) / 200 = 110 − 120 = **−10** : il ne lève pas la main. Il est pour, mais il a peur. b) L'orateur ajoute 50 × 60 / 100 = 30 : **20**, il lève la main. Quelqu'un d'estimé lui a donné du courage. c) **Commun**. Il faut les trois : du temps, une place, un accord. d) Seul : 250 + 80 + 100 + 60 − 80 + 24 = **434**, sous 560 : il reste. Avec de l'aide, 200 de plus : **634**, il part.

## 2. Expliquer

La caisse va au dernier parti : `GrpClose` la lui donne avant d'effacer le groupe. Si l'on effaçait simplement le groupe, l'argent disparaîtrait du monde. `CheckSimInvariants` compare chaque fois l'argent total à celui attendu : il échouerait.

## 3. Le bug

Il reste dans le **7**. `MembershipsOf` rend une vue : une fenêtre sur le vrai tableau, pas une copie. Quitter le groupe 4 retire sa ligne, et les suivantes avancent d'une case. La boucle passe à la deuxième case : c'est maintenant le 9, le 7 a été sauté. À la troisième case, il y a déjà la ligne de quelqu'un d'autre. On ne modifie jamais un tableau que l'on est en train de parcourir. Ici, on recommence simplement tant qu'il reste une ligne.

Dans `Public/Sim/SimGroup.h` :

```diff
-VOXELAISIMULATIONMODULE_API int64 GroupMoney(
+VOXELAISIMULATIONMODULE_API void LeaveAllGroups(FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API int64 GroupMoney(
```

Dans `Private/Sim/SimGroup.cpp` :

```diff
-bool ValidateGroups(const FSimWorld& World, FString& OutError)
+void LeaveAllGroups(FSimWorld& World, FNpcId Npc)
+{
+	while (MembershipsOf(World, Npc).Num() > 0) { LeaveGroup(World, Npc, MembershipsOf(World, Npc)[0].Group); }
+}
+
+bool ValidateGroups(const FSimWorld& World, FString& OutError)
```

## 4. Le bulletin secret

Deux lignes : le réglage, et la condition de la peur. Si peu, parce que l'avis d'un foyer se calcule à **un seul endroit**, dans une fonction qui ne connaît que des nombres.

Dans `Public/Sim/SimAssembly.h` :

```diff
-	int32 FearOfLord = 120;
+	bool  bSecretBallot = false;
+	int32 FearOfLord = 120;
```

Dans `Private/Sim/SimAssembly.cpp` :

```diff
-const int32 Fear = V.bAgainstLord ?
+const int32 Fear = V.bAgainstLord && !Rules.bSecretBallot ?
```

## 5. Se tenir soi-même

Une ligne. `MayBind` garde la porte d'entrée, mais un lien change aussi de main à la mort de celui qui le tient. Un contrôle sur l'état du monde attrape une erreur, **quel que soit le chemin** qui y a mené.

Dans `Private/Sim/SimBondage.cpp` :

```diff
-		if (!R || R->GetAgeYears(World.Now) < 16) { OutError
+		if (B.Person == B.Holder) { OutError = FString::Printf(TEXT("Servitude : %u se tient lui-meme"), B.Person.Value); return false; }
+		if (!R || R->GetAgeYears(World.Now) < 16) { OutError
```

## 6. Le cœur d'un groupe

La fonction pure trie une copie. Avec une moyenne, un seul fidèle à 100 cacherait trois membres prêts à partir. La médiane dit ce que pense le membre du milieu.

Dans `Public/Sim/SimGroup.h` :

```diff
-VOXELAISIMULATIONMODULE_API uint32 NewGroupId(
+VOXELAISIMULATIONMODULE_API int32 MedianLoyalty(TArrayView<const uint8> Loyalties);
+VOXELAISIMULATIONMODULE_API int32 GroupHeart(const FSimWorld& World, uint32 Group);
+VOXELAISIMULATIONMODULE_API uint32 NewGroupId(
```

Dans `Private/Sim/SimGroup.cpp` :

```diff
-uint32 NewGroupId(FSimWorld& World)
+int32 MedianLoyalty(TArrayView<const uint8> Loyalties)
+{
+	TArray<uint8> Sorted(Loyalties.GetData(), Loyalties.Num());
+	Sorted.Sort();
+	return Sorted.Num() > 0 ? Sorted[(Sorted.Num() - 1) / 2] : 0;
+}
+
+int32 GroupHeart(const FSimWorld& World, uint32 Group)
+{
+	TArray<uint8> All;
+	for (const FSimMember& M : World.Members) { if (M.Group == Group) { All.Add(M.Loyalty); } }
+	return MedianLoyalty(All);
+}
+
+uint32 NewGroupId(FSimWorld& World)
```

## Le test complet

```cpp
namespace
{
	void ExoWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 11; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 60, Config);
		EnableDailyLife(World);
	}
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo11CTest, "VoxelSim.Exo.Phase11C", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo11CTest::RunTest(const FString&)
{
	// 1. Predire
	FAssemblyRules Rules;
	FVoterView Voter;
	Voter.Interest = 20; Voter.School = 10; Voter.Courage = -100; Voter.bAgainstLord = true;
	TestEqual(TEXT("1a"), VoterStance(Rules, Voter, {}), -10);
	Voter.SpeakerOpinion = { 50 };
	const FSpeakerView Speaker[] = { { 60, 1 } };
	TestEqual(TEXT("1b"), VoterStance(Rules, Voter, Speaker), 20);
	const FVoteResult Vote = HoldVote(Rules, MakeArrayView(&Voter, 1), Speaker);
	TestTrue(TEXT("1b : un oui, un avis change"), Vote.Yes == 1 && Vote.Changed == 1);
	FRankView Rank;
	Rank.Good = 3; Rank.bFreePlace = true;
	TestTrue(TEXT("1c"), NextRank(FRankRules(), Rank) == ERank::Common);
	FFleeView Flee;
	Flee.Courage = 40; Flee.Harshness = 50; Flee.Hope = 30; Flee.Family = 2; Flee.Years = 4;
	TestEqual(TEXT("1d : seul"), FleeNote(Flee), 434);
	Flee.bHelped = true;
	TestEqual(TEXT("1d : aide"), FleeNote(Flee), 634);

	// 4. Le bulletin secret
	Voter.SpeakerOpinion.Reset();
	TestFalse(TEXT("4 : a main levee, il a peur"), VoterStance(Rules, Voter, {}) > 0);
	Rules.bSecretBallot = true;
	TestTrue(TEXT("4 : en secret, il ose"), VoterStance(Rules, Voter, {}) > 0);

	// 3. Quitter tous ses groupes
	FPopulationGenParams P;
	P.WorldSeed = 5301; P.TownId = 11; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
	FSimWorldConfig Config;
	Config.Catalog = LoadDefaultSimCatalog();
	Config.DailyLife.bUseUtility = true;
	Config.TownSeeds = MakeTestTowns(5301, FIntPoint(0, 0), 8);
	const TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
	FCountryDef Dark;
	Dark.Id = TEXT("Essai"); Dark.Name = TEXT("Essai"); Dark.Learning = Dark.Tolerance = 20;
	Book->List.Add(Dark);
	Config.Countries = Book;
	FSimWorld World;
	CreateSimWorld(World, P, FSimRules(), 40, Config);
	EnableDailyLife(World);
	TArray<FNpcId> Adults;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20 && MembershipsOf(World, R.Identity.Id).Num() == 0) { Adults.Add(R.Identity.Id); } }
	if (!TestTrue(TEXT("des adultes"), Adults.Num() >= 4)) { return false; }
	uint32 Last = 0;
	for (int32 k = 0; k < 3; ++k)
	{
		Last = NewGroupId(World);
		AddGroup(World, Last, EGroupKind::School, Adults[1], FLocationId());
		for (int32 i = 0; i < 3; ++i) { JoinGroup(World, Adults[i], Last, EGroupRole::Member, 30 * (i + 1)); }
	}
	TestEqual(TEXT("3 : trois groupes"), MembershipsOf(World, Adults[0]).Num(), 3);
	LeaveAllGroups(World, Adults[0]);
	TestEqual(TEXT("3 : plus aucun"), MembershipsOf(World, Adults[0]).Num(), 0);
	TestEqual(TEXT("3 : les autres restent"), MembershipsOf(World, Adults[1]).Num(), 3);
	FString Error;
	TestTrue(TEXT("3 : les comptes sont justes"), ValidateGroups(World, Error));

	// 6. Le coeur d'un groupe
	const uint8 Three[] = { 90, 10, 40 }, Four[] = { 90, 30, 40, 10 };
	TestEqual(TEXT("6 : trois"), MedianLoyalty(Three), 40);
	TestEqual(TEXT("6 : quatre"), MedianLoyalty(Four), 30);
	TestEqual(TEXT("6 : personne"), GroupHeart(World, 4000000000u), 0);
	TestEqual(TEXT("6 : les deux qui restent"), GroupHeart(World, Last), 60);

	// 5. Personne ne se tient soi-meme
	TestTrue(TEXT("5 : un monde sain"), ValidateBonds(World, Error));
	World.Bonds.Reset();
	FSimBond Bond;
	Bond.Person = Adults[3]; Bond.Holder = Adults[2]; Bond.Kind = (uint8)EBondKind::Slave;
	World.Bonds.Add(Bond);
	TestTrue(TEXT("5 : tenu par un autre"), ValidateBonds(World, Error));
	World.Bonds[0].Holder = Adults[3];
	TestFalse(TEXT("5 : par soi-meme"), ValidateBonds(World, Error));
	return true;
}
```
