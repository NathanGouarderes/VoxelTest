# Solutions — phase 10C

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) **3** : les seuils 0, 1 et 2 se suivent, puis le quatrième veut en voir 5 et n'en voit que 3. b) **0** : personne n'accepte d'être le premier. c) **4** : l'ordre du tableau ne compte pas, la fonction trie. Entre b et c, les gens sont presque les mêmes. Il manque seulement quelqu'un pour commencer.

## 2. Expliquer

`Heard` vaut au plus 600. Sans plafond, un foyer au coffre plein monterait à 600 par la seule rumeur, au-dessus de `FastFrom` (500) : il sauterait des repas alors qu'il a du pain. Avec le plafond, il achète d'avance et vend moins, ce qui est déjà beaucoup. Au-delà, il faut **voir** quelque chose.

## 3. Le bug

C'est faux pour celui qui ne peut pas payer. Il doit 100 et n'a que 30 : il perd 30, la halle gagne 100. **70 deniers naissent de rien**, et plus le village est pauvre, plus le seigneur s'enrichit. `MoneyWithoutMint(World)` monte dès le premier impôt. On calcule une seule fois ce qui est payé, et ce même nombre sort d'un côté et entre de l'autre.

## 4. Portclair

Aucune ligne de C++. Avec `MarketDay` égal à `RestDay`, `ParseCountries` refuse **tout** le fichier et le dit : une taxe à moitié lue serait bien plus difficile à trouver qu'un refus. Attention : les pays découpent la carte en bandes, donc un pays de plus déplace les frontières d'une nouvelle partie. Une partie sauvegardée garde le nom du sien.

Dans `Content/SimCatalog/Countries.json` :

```diff
-"MarketDay": 3, "RestDay": 0 }
-]
+"MarketDay": 3, "RestDay": 0 },
+	{ "Id": "Portclair", "Name": "Portclair", "Money": "livres", "School": "FamilyChoice", "bAdventurerGuild": true,
+		"Rent": 60, "MarketTax": 60, "Mill": 40, "Oven": 40, "HomeTax": 0, "Tithe": 0, "UsuryTolerance": 80, "Toll": 5, "Measure": 950, "MarketDay": 5, "RestDay": 6 }
+]
```

## 5. Le confident

Une ligne, dans la boucle qui regarde déjà chaque trésor.

Dans `Private/Sim/SimCountry.cpp` :

```diff
-{ if (H.Money <= 0) { OutError = TEXT("Tresor vide"); return false; } }
+
+	{
+		if (H.Money <= 0) { OutError = TEXT("Tresor vide"); return false; }
+		if (H.Told.IsValid() && H.Told == H.Owner) { OutError = FString::Printf(TEXT("%u s'est confie a lui-meme"), H.Owner.Value); return false; }
+	}
```

## 6. L'oubli

`LastRiotDay` est déjà sauvegardé : la peur se **calcule** depuis cette date. Une valeur qu'on peut recalculer n'a pas à être rangée, et elle ne peut donc jamais être fausse après un chargement. Le jour de départ, −100000, donne tout seul zéro pour un village qui n'a jamais connu d'émeute.

Dans `Public/Sim/SimLord.h` :

```diff
-	int32 TellDays = 30;
+	int32 RiotGive = 200, RiotDays = 180;   // exercice 6 : une emeute l'effraie, puis il oublie
+	int32 TellDays = 30;
```

```diff
-	int32 PriceOverPerMille = 0;         // de combien le grain depasse son prix ordinaire
-};
+	int32 PriceOverPerMille = 0;         // de combien le grain depasse son prix ordinaire
+	int32 RiotFear = 0;                  // exercice 6
+};
+/** Exercice 6 : ce que l'emeute ajoute a « donner », tant de jours apres. Pure. */
+VOXELAISIMULATIONMODULE_API int32 RiotFear(const FLordRules& Rules, int32 DaysSince);
```

Dans `Private/Sim/SimLord.cpp` :

```diff
-		const EAlmsChoice Choice = ChooseAlms(World.Lord, V, D.Give, D.Keep);
+		V.RiotFear = RiotFear(World.Lord, Today - World.Crisis.LastRiotDay);
+		const EAlmsChoice Choice = ChooseAlms(World.Lord, V, D.Give, D.Keep);
```

```diff
-+ Fear + V.PeopleOpinion;
++ Fear + V.PeopleOpinion + V.RiotFear;
```

```diff
-EAlmsChoice ChooseAlms(const FLordRules& Rules, const FAlmsView& V,
+int32 RiotFear(const FLordRules& Rules, int32 DaysSince)
+{
+	return Rules.RiotGive * FMath::Clamp(Rules.RiotDays - DaysSince, 0, Rules.RiotDays) / FMath::Max(1, Rules.RiotDays);
+}
+
+EAlmsChoice ChooseAlms(const FLordRules& Rules, const FAlmsView& V,
```

## Le test complet

```cpp
namespace
{
	void ExoWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 60, Config);
		EnableDailyLife(World);
	}
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo10CTest, "VoxelSim.Exo.Phase10C", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo10CTest::RunTest(const FString&)
{
	// 1. Predire
	TestEqual(TEXT("1a"), RiotSize({ 0, 1, 2, 5, 5 }), 3);
	TestEqual(TEXT("1b"), RiotSize({ 1, 1, 2, 3 }), 0);
	TestEqual(TEXT("1c"), RiotSize({ 3, 0, 2, 0 }), 4);

	// 4. Un pays de marchands
	const TSharedPtr<const FCountryBook> Book = LoadDefaultCountries();
	const FCountryDef* Port = Book->List.FindByPredicate([](const FCountryDef& C) { return C.Id == TEXT("Portclair"); });
	if (!TestNotNull(TEXT("4 : le pays est lu"), Port)) { return false; }
	TestTrue(TEXT("4 : rien sur la terre, tout sur le marche"), Port->HomeTax == 0 && Port->MarketTax == 60);

	// 5. Un secret confie a soi-meme
	FSimWorld World;
	ExoWorld(World, 4003);
	FString Error;
	FSimHoard H;
	H.Owner = World.Population[0].Identity.Id;
	H.Told = World.Population[1].Identity.Id;
	H.Money = 100;
	World.Hoards.Add(H);
	TestTrue(TEXT("5 : un vrai confident"), ValidateCountry(World, Error));
	World.Hoards.Last().Told = H.Owner;
	TestFalse(TEXT("5 : lui-meme"), ValidateCountry(World, Error));

	// 6. L'emeute, puis l'oubli
	const FLordRules L;
	TestEqual(TEXT("6 : le jour meme"), RiotFear(L, 0), 200);
	TestEqual(TEXT("6 : 45 jours"), RiotFear(L, 45), 150);
	TestEqual(TEXT("6 : 180 jours"), RiotFear(L, 180), 0);
	TestEqual(TEXT("6 : jamais d'emeute"), RiotFear(L, 465000), 0);
	FAlmsView V;
	V.Money = 60;
	int32 Give = 0, Keep = 0;
	const EAlmsChoice Before = ChooseAlms(L, V, Give, Keep);
	V.RiotFear = RiotFear(L, 0);
	TestTrue(TEXT("6 : il devient plus genereux"), (int32)ChooseAlms(L, V, Give, Keep) < (int32)Before || Before == EAlmsChoice::Give);
	return true;
}
```
