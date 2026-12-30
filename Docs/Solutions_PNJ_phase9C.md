# Solutions — phase 9C

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) légère. b) forte : la limite est comprise. c) aucune.

## 2. Expliquer

Deux témoins directs condamnent. Sans cette condition, deux joueurs d'accord feraient condamner n'importe quel habitant, ou un autre joueur.

## 3. Le bug

Il manque `World.MoneyAway += Share;`. L'argent quitterait la maison sans arriver nulle part. `TotalMoney` baisserait : `StayOrLeave` et `NothingLost` échouent.

## 4. La bande

`World.Outlaw.BandMax = 3;` dans le test, ou la valeur de départ dans `FOutlawRules`.

## 5. La parole

La vérification est sur le serveur, dans la simulation, et non dans l'écran du joueur : un client triché pourrait envoyer la demande sans passer par l'écran.

Dans `Private/Sim/SimPlayerCrime.cpp` :

```diff
-	bool bOther = false;                                             // un autre joueur
+	const FSimPlayerLaw* Mine = FindPlayerLaw(World, Player);
+	if (Mine && Mine->State == (uint8)EPlayerLaw::Outlaw) { return false; }   // un hors-la-loi n'a pas de parole
+	bool bOther = false;                                             // un autre joueur
```

## 6. Le chef

On ne sauvegarde pas le chef : il se recalcule. Une donnée qui se déduit des autres ne peut pas être fausse. L'égalité est tranchée par le numéro, sinon deux machines pourraient choisir deux chefs.

Dans `Public/Sim/SimOutlaw.h` :

```diff
-VOXELAISIMULATIONMODULE_API FSimActivityChoice OutlawActivity(
+/** Le plus ancien du camp ; a egalite, le plus petit numero. Invalide : camp vide. */
+VOXELAISIMULATIONMODULE_API FNpcId BandLeader(const FSimWorld& World, FLocationId Camp);
+VOXELAISIMULATIONMODULE_API FSimActivityChoice OutlawActivity(
```

Dans `Private/Sim/SimOutlaw.cpp` :

```diff
-			for (const FSimOutlaw& O : World.Outlaws) { if (O.Camp == L.Id) { bWelcome &= GetOpinion(World, O.Npc, R.Identity.Id, World.Now) > -30 && GetOpinion(World, R.Identity.Id, O.Npc, World.Now) > -30; } }
+			const FNpcId Leader = BandLeader(World, L.Id);            // le chef decide seul
+			bWelcome &= GetOpinion(World, Leader, R.Identity.Id, World.Now) > -30 && GetOpinion(World, R.Identity.Id, Leader, World.Now) > -30;
```

```diff
-bool BanishNpc(FSimWorld& World, FNpcId Npc, bool bKilled)
+FNpcId BandLeader(const FSimWorld& World, FLocationId Camp)
+{
+	const FSimOutlaw* Best = nullptr;
+	for (const FSimOutlaw& O : World.Outlaws)
+	{
+		if (!Camp.IsValid() || O.Camp != Camp) { continue; }
+		if (!Best || O.SinceDay < Best->SinceDay || (O.SinceDay == Best->SinceDay && O.Npc.Value < Best->Npc.Value)) { Best = &O; }
+	}
+	return Best ? Best->Npc : FNpcId();
+}
+
+bool BanishNpc(FSimWorld& World, FNpcId Npc, bool bKilled)
```

## Le test complet

```cpp
namespace
{
	void ExoWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 9; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 60, Config);
		EnableDailyLife(World);
	}
	TArray<FNpcId> ExoAdults(const FSimWorld& World, int32 Count)
	{
		TArray<FNpcId> Out;
		TSet<uint32> Homes;
		for (const FNpcRecord& R : World.Population)
		{
			const FNpcId Id = R.Identity.Id;
			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
			if (Age < 20 || Age > 45 || Homes.Contains(R.State.Home.Value) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
			Homes.Add(R.State.Home.Value);
			Out.Add(Id);
			if (Out.Num() == Count) { break; }
		}
		return Out;
	}
	const EAutomationTestFlags ExoFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo9CTest, "VoxelSim.Exo.9C", ExoFlags)
bool FExo9CTest::RunTest(const FString&)
{
	// 1
	const FPlayerRules PR;
	TestTrue(TEXT("1a"), StrikeSeverity(PR, 59999) == EWoundSeverity::Light);
	TestTrue(TEXT("1b"), StrikeSeverity(PR, 60000) == EWoundSeverity::Strong);
	TestTrue(TEXT("1c"), StrikeSeverity(PR, 0) == EWoundSeverity::None);
	// 4
	FSimWorld World;
	ExoWorld(World, 2102);
	World.Outlaw.BandMax = 3;
	World.Outlaw.StayBase = 5000;
	const TArray<FNpcId> P = ExoAdults(World, 12);
	for (int32 k = 0; k < 10; ++k) { BanishNpc(World, P[k], false); }
	for (const FSimOutlaw& O : World.Outlaws)
	{
		int32 Band = 0;
		for (const FSimOutlaw& X : World.Outlaws) { Band += X.Camp == O.Camp ? 1 : 0; }
		TestTrue(TEXT("4 : trois au plus"), O.Camp.IsValid() && Band <= 3);
	}
	// 5
	const FNpcId Player = RegisterPlayerCharacter(World, FGuid(1, 2, 3, 4), ENpcSex::Male);
	SetPlayerPresence(World, Player, true, FIntVector::ZeroValue);
	AppointWatch(World);                                             // le prevot est peut-etre parmi les bannis
	const uint32 Case = OpenCase(World, EFactType::Struck, P[10], P[10], FLocationId(), FIntPoint(100000, 100000), (int32)(World.Now / SimTime::Day), 0, false);
	SummonPlayer(World, Player, *FindCase(World, Case));
	PlayerAnswers(World, Player, EPlayerAnswer::Refuse);
	TestFalse(TEXT("5 : hors-la-loi, pas de parole"), PlayerTestifies(World, Player, Case, P[11]));
	// 6
	const FLocationId Camp = World.Outlaws[0].Camp;
	TestTrue(TEXT("6 : meme jour, le plus petit numero"), BandLeader(World, Camp).IsValid());
	for (FSimOutlaw& O : World.Outlaws) { if (O.Camp == Camp) { TestTrue(TEXT("6 : aucun plus petit"), BandLeader(World, Camp).Value <= O.Npc.Value); } }
	FSimOutlaw* Last = World.Outlaws.FindByPredicate([&](const FSimOutlaw& O) { return O.Camp == Camp && O.Npc != BandLeader(World, Camp); });
	if (TestTrue(TEXT("6 : ils sont plusieurs"), Last != nullptr)) { Last->SinceDay -= 10; TestTrue(TEXT("6 : le plus ancien mene"), BandLeader(World, Camp) == Last->Npc); }
	TestFalse(TEXT("6 : camp vide"), BandLeader(World, FLocationId()).IsValid());
	return true;
}
```
