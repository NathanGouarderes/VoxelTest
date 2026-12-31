# Solutions — phase 11E

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) Le tour mesure 2 × 3,1416 × 400 = 2 513 cm. Divisé par 90 : **27**, arrondi vers le bas. b) 27 places sur le premier cercle, numéros 0 à 26. La place 30 est la quatrième du second : **5 m**. c) Les **mains ouvertes**, comme tout le monde : `F->Has(FaithFlag::Pretends) ? World.Cult.Dominant : F->School`, dans `ShownPower`. d) **400** personnes, et les **84** mains : celles-ci entrent toujours dans la liste, et la coupe vient après le tri.

## 2. Expliquer

Sur une machine très lente, le temps serait déjà dépassé avant le premier personnage. Aucun ne sortirait, et cela à chaque image : la foule resterait en silhouettes pour toujours. Avec `Fresh > 0`, il en sort au moins un par image. Celui qui attend n'est pas dans `Kept`, et tous ceux qui n'y sont pas sont dessinés en silhouette. Personne ne manque : il change seulement d'apparence.

## 3. Le bug

Elle écrivait **26/2/1000** et **5/0/1000**. Le calendrier compte les mois de 0 à 11, comme les cases d'un tableau : c'est pratique pour lire une table de douze valeurs, et faux pour un lecteur. Il faut `D.Month + 1`, ou `SimCalendar::MonthName(D.Month)`. Sans lancer le jeu : lire le commentaire de `FSimDate`, qui le dit, ou essayer le mois de janvier. Un zéro saute aux yeux, alors qu'un 2 au lieu d'un 3 passe inaperçu.

## 4. Le nouveau geste

Une ligne. Les mesures sont celles d'une personne de 180 cm ; l'échelle du personnage fait le reste. Un enfant fait donc le même geste, en plus petit.

Dans `Source/VoxelTownLifeModule/Private/TownLife/TownGesture.cpp` :

```diff
-		SetHand(P, 0, FVector(17.f, -5.f, 131.f), 0.3f);
-		P.HeadPitch = 7.f;
+		SetHand(P, 0, FVector(19.f, 8.f, 168.f), 0.3f);                    // une visiere, contre le soleil
+		P.HeadPitch = 7.f;
```

## 5. Entendu demain

Une condition de plus. `L.Day` est un numéro de jour, comme `World.Now / SimTime::Day`.

Dans `Private/Sim/SimHeard.cpp` :

```diff
-!L.Player.IsValid()) { OutError
+!L.Player.IsValid() || L.Day > (int32)(World.Now / SimTime::Day)) { OutError
```

## 6. Combien de voix

Un ensemble (`TSet`) garde chaque numéro une seule fois. On ne parcourt pas l'ensemble, on compte seulement ses éléments : son ordre interne n'a donc aucun effet. Si une règle de la simulation lisait ce nombre, le village se comporterait autrement selon ce qu'un joueur a écouté.

Dans `Public/Sim/SimHeard.h` :

```diff
-	/** La cle du texte, dans
+	/** Combien de personnes differentes ce joueur a entendues. */
+	VOXELAISIMULATIONMODULE_API int32 CountSpeakers(TArrayView<const FSimHeard> Lines, FNpcId Player);
+	VOXELAISIMULATIONMODULE_API int32 SpeakersOf(const FSimWorld& World, FNpcId Player);
+	/** La cle du texte, dans
```

Dans `Private/Sim/SimHeard.cpp` :

```diff
-bool ValidateHeard(const FSimWorld& World, FString& OutError)
+int32 Heard::CountSpeakers(TArrayView<const FSimHeard> Lines, FNpcId Player)
+{
+	TSet<uint32> Voices;                                           // on compte, on ne parcourt pas
+	for (const FSimHeard& L : Lines) { if (L.Player == Player) { Voices.Add(L.Who.Value); } }
+	return Voices.Num();
+}
+
+int32 Heard::SpeakersOf(const FSimWorld& World, FNpcId Player) { return CountSpeakers(World.Heard, Player); }
+
+bool ValidateHeard(const FSimWorld& World, FString& OutError)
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


#include "Sim/SimHeard.h"
#include "TownLife/TownGather.h"
#include "TownLife/TownGesture.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo11ETest, "VoxelSim.Exo.Phase11E", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo11ETest::RunTest(const FString&)
{
	// 1. Predire
	double R = 0.0, A = 0.0;
	auto Ring = [&R, &A](int32 Slot) { TownGather::RingSlot(Slot, TownGather::FirstRingCm, 100.0, TownGather::SpacingCm, UE_DOUBLE_TWO_PI, R, A); return FMath::RoundToInt32(R); };
	TestEqual(TEXT("1a : la derniere du premier cercle"), Ring(26), 400);
	TestEqual(TEXT("1a : la premiere du second"), Ring(27), 500);
	TestEqual(TEXT("1b"), Ring(30), 500);

	// 4. Le nouveau geste, et l'ancien qui ne bouge pas
	const FTownGesturePose Sea = TownGesture::Sample(ETownGesture::PrayFruit, 12.0, 7u, false), Book = TownGesture::Sample(ETownGesture::PrayMana, 12.0, 7u, false);
	TestTrue(TEXT("4 : la main au-dessus des yeux"), Sea.Hand[0].Z > 160.0 && Sea.HandAlpha[0] > 0.f);
	TestTrue(TEXT("4 : le mana n'a pas change"), Book.Hand[0].Z > 118.0 && Book.Hand[0].Z < 126.0);

	// 5. Personne n'entend demain
	FSimWorld World;
	ExoWorld(World, 5501);
	FString Error;
	FSimHeard Line;
	Line.Player = FNpcId(5); Line.Who = FNpcId(7); Line.Kind = (uint8)EHeard::Prayer; Line.Day = (int32)(World.Now / SimTime::Day);
	World.Heard.Add(Line);
	TestTrue(TEXT("5 : aujourd'hui"), ValidateHeard(World, Error));
	World.Heard[0].Day += 1;
	TestFalse(TEXT("5 : demain"), ValidateHeard(World, Error));

	// 6. Combien de voix
	World.Heard[0].Day -= 1;
	Line.Subject = 1; World.Heard.Add(Line);
	Line.Who = FNpcId(9); World.Heard.Add(Line);
	Line.Player = FNpcId(6); Line.Who = FNpcId(11); World.Heard.Add(Line);
	TestEqual(TEXT("6 : la fonction pure"), Heard::CountSpeakers(World.Heard, FNpcId(5)), 2);
	TestEqual(TEXT("6 : dans le monde"), Heard::SpeakersOf(World, FNpcId(6)), 1);
	TestEqual(TEXT("6 : personne"), Heard::CountSpeakers(TArrayView<const FSimHeard>(), FNpcId(5)), 0);
	return true;
}
```
