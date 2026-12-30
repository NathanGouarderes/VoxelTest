# Cours — phase 10C : le seigneur, l'impôt, la disette, la monnaie, l'école

## 1. Le modèle mental, avec un exemple suivi

Une mauvaise année au village, vue par les nombres.

1. **La moisson est maigre.** Le champart du seigneur, 70 ‰ en Hautelande, attend au bord des champs dans sa charrette. Il pleut : une part se mouille.
2. **Le prix du blé monte.** Chaque foyer regarde son coffre, le prix, et les champs de trois voisins. Il en sort un nombre de 0 à 1000 : son **inquiétude**.
3. **À 300**, il achète d'avance et vend moins. **À 500**, il ne fait qu'un repas. **À 700**, il est en colère. **À 850**, il songe à partir.
4. **Une fois par semaine, le seigneur décide.** Son prévôt lui rapporte combien de foyers sont dans le besoin. Le rapport est faux d'une part tirée au sort, et un prévôt peu honnête l'arrondit vers le bas.
5. **Il donne, vend moins cher, prête ou refuse.** Le village le raconte.
6. **S'il refuse**, et si assez de gens sont en colère, ils vont prendre le grain chez celui qui en cache.

Ce n'est écrit nulle part comme une histoire. Voici celle qu'a donnée un essai :

> Jour 365415 : 64 personnes de 21 foyers, menées par 262626, prennent 953 kg à la maison 89, qui gardait son grain. Cause : blé à 1418 pour mille au-dessus du prix ordinaire, et le seigneur : il refuse.

## 2. Un seigneur est une décision, pas une règle

Avant, une règle nourrissait les pauvres toute seule. C'était juste, et personne n'y pouvait rien : ni mérite, ni faute.

`ChooseAlms(Règles, Vue, Donner, Garder)` compare deux sommes.

- **Donner** : le peu d'attachement à l'argent, la loyauté, la foi, la peur de l'émeute, ce que l'on pense de lui.
- **Garder** : l'avarice, ce qui manque à sa réserve, et ce que le grain vaudra plus tard.

Trois hommes devant **la même** famine :

| Seigneur | Donner | Garder | Il… |
|---|---|---|---|
| généreux | 660 | 214 | donne |
| ordinaire | 400 | 310 | vend moins cher |
| dur | 70 | 724 | refuse |

**Le point important est l'entrée, pas la formule.** `FAlmsView` contient ce qu'on lui a **dit** (`Reported`), pas la vérité (`Needy`). La vérité est rangée à côté, pour les essais. Un bon seigneur mal informé laisse
des gens dans le besoin, et c'est voulu.

La fonction est pure : elle ne connaît pas le village. On peut donc comparer trois caractères en trois lignes d'essai.

## 3. La rumeur a un plafond

Si chacun s'inquiète parce que les autres s'inquiètent, un village bien nourri peut paniquer tout seul. C'est une **boucle de rétroaction**.

Deux freins dans `WorryFrom` :

- ce que l'on entend compte pour 6 dixièmes seulement, donc une rumeur perd de sa force à chaque oreille ;
- sans rien voir soi-même, on ne dépasse pas 500.

Le premier frein suffit pour que la rumeur s'éteigne. Le second empêche qu'on saute des repas pour un bruit.

## 4. L'émeute : le même village, une personne de moins

Chacun a un seuil : « je me lève si j'en vois déjà tant debout ». C'est le modèle de Granovetter (1978).

```cpp
Thresholds.Sort();
int32 Up = 0;
while (Up < Thresholds.Num() && Thresholds[Up] <= Up) { ++Up; }
return Up;
```

Avec les seuils 0, 1, 2, 3, tout le monde se lève. Remplace le 0 par un 1 : **personne**. Les deux villages ont presque la même colère. Il ne manquait que quelqu'un pour commencer.

La leçon sert ailleurs : la moyenne d'un groupe ne dit pas ce que fera le groupe.

## 5. L'argent qui naît et qui meurt

Jusqu'ici, l'argent du village était constant, et un essai le vérifiait. En 10C, on en frappe avec l'argent des mines, et on en perd : bijoux fondus, crues.

Un invariant qui n'est plus vrai, on peut le supprimer, ou le **réécrire**. On compte à part chaque denier frappé et chaque denier perdu :

`MoneyWithoutMint = Argent total − Frappé − Donjons + Perdu`

Ce nombre-là ne bouge jamais. L'essai est resté aussi sévère qu'avant : une erreur d'un denier se voit.

Un trésor enterré n'est pas perdu. Il est à un vrai endroit. Si son propriétaire meurt sans l'avoir dit, il y reste, et un joueur qui creuse là le trouve.

## 6. L'école : savoir lire, et croire son maître

De décembre à février, trois heures par jour, de 7 à 12 ans. Au bout de quatre hivers complets, on lit. Le maître transmet aussi ce qu'il croit : deux croyances par hiver au plus, avec la certitude de ce qui vient d'un maître.

> 262280, le maître, dit à sa classe que 262944 a frappé ; l'enfant 262185 le croit.

Personne n'a menti. Si le maître se trompe, trente enfants se trompent, et ils le répéteront adultes.

## 7. Les erreurs que j'ai faites

- **Le monde relu n'était pas le monde sauvegardé.** Au bout de 175 jours, un voleur choisissait la maison 31 au lieu de la 33. La liste « qui est ici » se remplissait d'une façon pendant le jeu, et d'une autre au chargement :
  la seconde ajoutait ceux qui travaillent chez eux. Une donnée **dérivée** doit avoir **une seule** règle, appelée aux deux endroits. Le défaut datait de la phase 8. Il a fallu un réglage de monnaie pour qu'il se voie.
- **Des maisons vides en pleine nuit.** En cherchant cela, j'ai vu que les dormeurs n'étaient dans aucune liste. Sur 392 vols, 2 surpris : ce chiffre était affiché depuis la phase 9, et je ne l'avais pas trouvé étrange.
- **La correction naïve était pire.** Avec des dormeurs visibles, 98 vols sur 100 échouaient, et le voleur recommençait le lendemain : 4 605 essais en vingt ans. Il fallait aussi lui apprendre à être prudent.
- **Un essai trop indulgent.** Une portée de vue de 0 laisse voir celui qui est au mètre exact. L'essai « personne n'a rien vu » avait donc parfois un témoin.
- **Un seigneur généreux pour rien.** Il décidait de donner pendant des centaines de semaines, et l'aumône restait à 0 kg : on exigeait d'abord que le pauvre soit au bout de son crédit. Encore une règle juste qui ne servait jamais.
- **Partir malade.** Un banni quittait le village et restait dans le registre des malades. Partir est une petite mort : il faut faire le tour des registres.

La première est la plus utile. Quand une valeur est calculée à deux endroits, elle est fausse à l'un des deux. Ce n'est qu'une question de temps.

## 8. Vérifications

| Question | Réponse |
|---|---|
| Rien ne se perd ? | L'argent moins la frappe plus la perte est constant, chaque nuit |
| Soixante ans, vingt villages | population 1,30 à 1,71 fois le départ, prix −13 à +12 % |
| Émeutes | 1,5 par siècle et par village ; deux villages en ont davantage, après une suite de gelées |
| Trois seigneurs, même famine | envie de donner contre envie de garder : 660 contre 214, 400 contre 310, 70 contre 724 ; le premier donne, le deuxième vend moins cher, le troisième refuse |
| Coût des parties A à C | +9,3 % par rapport à la phase 9 (30,10 s contre 27,54 s pour 2000 jours, médianes de six paires alternées ; limite pour A à D : +15 %) |

Ce qui ne va pas encore : le blé vaut 0,40 à 0,83 fois son prix normal, et un village est resté 20 mois sans forgeron ou sans meunier.

## 9. Choix écartés

- **Une guerre, une levée d'hommes** : hors du sujet, le document l'interdit ici.
- **Prendre l'impôt de force.** Celui qui ne peut pas payer doit. Aucune bourse ne passe sous zéro.
- **Un seigneur qui connaît la vérité.** Plus simple à écrire, et il n'aurait plus jamais tort.

## 10. Pour aller plus loin

- `Docs/PNJ_phase10_journal.md` : les mesures et ce qui manque.
- Mark Granovetter, « Threshold Models of Collective Behavior », 1978 : l'article derrière `RiotSize`.
- À chercher : « positive feedback loop », « derived state ».

## 11. Chaque fichier

`Content/SimCatalog/Countries.json` est nouveau : deux pays, leurs taxes, leur école. On le change sans compiler.

### `Source/VoxelAIModule/Private/NpcLandSubsystem.cpp` (modifié)

Un trou creusé par un joueur peut ouvrir un trésor. Le serveur seul sait où il est ; il ne donne l'argent qu'au joueur le plus proche du trou.

```diff
--- avant
+++ apres
@@ -489,4 +489,11 @@
 		const FNpcId Id = NpcOfPlayer(*PC);
 		if (Id.IsValid()) { Players.Add({ Id, Meters }); }
+	}
+	// Phase 10C : un tresor oublie est a celui qui creuse. Le serveur seul sait ou il est.
+	const FSimSeenPlayer* Digger = nullptr;
+	for (const FSimSeenPlayer& P : Players) { if (!Digger || (P.Meters - HoleMeters).SizeSquared() < (Digger->Meters - HoleMeters).SizeSquared()) { Digger = &P; } }
+	if (const int64 Found = Digger ? DigUpHoards(*Village, Digger->Npc, HoleMeters, 2) : 0; Found > 0)
+	{
+		UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | tresor deterre par %u : %lld deniers"), Digger->Npc.Value, (long long)Found);
 	}
 	const int32 Accusers = Players.Num() > 0 ? TalkOnHole(*Village, HoleMeters, Players) : 0;
```

### `Source/VoxelAIModule/Private/NpcTradeCommands.cpp` (modifié)

`VoxelAI.Shortage` : le seigneur, les taxes, la peur de manquer. `VoxelAI.Money` montre aussi la monnaie frappée, perdue et enterrée. Elles lisent et ne changent rien.

```diff
--- avant
+++ apres
@@ -48,4 +48,9 @@
 	}
 
+	void NpcTradeShortage(const TArray<FString>&, UWorld* World)
+	{
+		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTrade, Display, TEXT("%s\n%s\n%s\n%s"), *DescribeLord(*V), *DescribeCrisis(*V), *DescribeMint(*V), *DescribeSchool(*V)); });
+	}
+
 	void NpcTradeJobs(const TArray<FString>&, UWorld* World)
 	{
@@ -61,4 +66,6 @@
 	FAutoConsoleCommandWithWorldAndArgs GNpcMoneyCommand(TEXT("VoxelAI.Money"), TEXT("Phase 10B : ou est l'argent du village (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeMoney));
+	FAutoConsoleCommandWithWorldAndArgs GNpcShortageCommand(TEXT("VoxelAI.Shortage"), TEXT("Phase 10C : le seigneur, les taxes, la peur de manquer, le pays, l'ecole (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeShortage));
 	FAutoConsoleCommandWithWorldAndArgs GNpcJobsCommand(TEXT("VoxelAI.Jobs"), TEXT("Phase 10 : les metiers, les places, l'embauche et les salaires par mois (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeJobs));
```

### `Source/VoxelAIModule/Private/Talk/TalkText.cpp` (modifié)

Les phrases toutes faites des nouveaux faits, en français et en anglais.

```diff
--- avant
+++ apres
@@ -241,4 +241,28 @@
 				{ TEXT("J'ai vendu cher à {O}, c'est vrai."), TEXT("I sold dear to {O}, it is true.") },
 				{ TEXT("On raconte que tu as vendu bien trop cher à {O}."), TEXT("They say you sold far too dear to {O}.") } });
+			Add(EFactType::LordGave, {
+				{ TEXT("{S} a nourri les pauvres, je l'ai vu de mes yeux."), TEXT("{S} fed the poor, I saw it myself.") },
+				{ TEXT("{S} a nourri les pauvres, on me l'a dit."), TEXT("{S} fed the poor, or so I was told.") },
+				{ TEXT("{S} aurait nourri les pauvres, à ce qu'il paraît."), TEXT("They say {S} fed the poor.") },
+				{ TEXT("J'ai ouvert ma grange aux pauvres."), TEXT("I opened my barn to the poor.") },
+				{ TEXT("On raconte que tu as nourri les pauvres."), TEXT("They say you fed the poor.") } });
+			Add(EFactType::LordRefused, {
+				{ TEXT("{S} a refusé du pain aux pauvres, je l'ai vu de mes yeux."), TEXT("{S} refused bread to the poor, I saw it myself.") },
+				{ TEXT("{S} a refusé du pain aux pauvres, on me l'a dit."), TEXT("{S} refused bread to the poor, or so I was told.") },
+				{ TEXT("{S} aurait refusé du pain aux pauvres, à ce qu'il paraît."), TEXT("They say {S} refused bread to the poor.") },
+				{ TEXT("Ma grange n'est pas sans fond. J'ai dû refuser."), TEXT("My barn is not bottomless. I had to refuse.") },
+				{ TEXT("On raconte que tu as refusé du pain aux pauvres."), TEXT("They say you refused bread to the poor.") } });
+			Add(EFactType::TaxCheat, {
+				{ TEXT("{S} a triché sur l'impôt, je l'ai vu de mes yeux."), TEXT("{S} cheated on the tax, I saw it myself.") },
+				{ TEXT("{S} a triché sur l'impôt, on me l'a dit."), TEXT("{S} cheated on the tax, or so I was told.") },
+				{ TEXT("{S} aurait triché sur l'impôt, à ce qu'il paraît."), TEXT("They say {S} cheated on the tax.") },
+				{ TEXT("L'impôt est trop lourd. J'ai caché une vache."), TEXT("The tax is too heavy. I hid a cow.") },
+				{ TEXT("On raconte que tu as triché sur l'impôt."), TEXT("They say you cheated on the tax.") } });
+			Add(EFactType::Rioted, {
+				{ TEXT("{S} a mené l'émeute du grain, je l'ai vu de mes yeux."), TEXT("{S} led the grain riot, I saw it myself.") },
+				{ TEXT("{S} a mené l'émeute du grain, on me l'a dit."), TEXT("{S} led the grain riot, or so I was told.") },
+				{ TEXT("{S} aurait mené l'émeute du grain, à ce qu'il paraît."), TEXT("They say {S} led the grain riot.") },
+				{ TEXT("Nous avions faim. Je suis passé devant."), TEXT("We were hungry. I went first.") },
+				{ TEXT("On raconte que tu as mené l'émeute du grain."), TEXT("They say you led the grain riot.") } });
 			Add(EFactType::SeeksWork, {
 				{ TEXT("{S} cherche du travail, je l'ai vu de mes yeux."), TEXT("{S} is looking for work, I saw it myself.") },
```

### `Source/VoxelAISimulationModule/Private/Sim/SimBond.cpp` (modifié)

**Défaut corrigé.** « Inscrit dans un lieu » suit maintenant une seule règle, à l'inscription, au nettoyage et au chargement. Avant, le chargement ajoutait ceux qui travaillent chez eux, et le monde relu divergeait.

```diff
--- avant
+++ apres
@@ -123,4 +123,11 @@
 	}
 
+	// Inscrit dans la liste d'un lieu ? LA MEME regle a l'inscription, au nettoyage et au chargement : la liste ne depend
+	// que de l'instant present. (Phase 10C : le chargement ajoutait ceux qui travaillent chez eux, et le monde relu divergeait.)
+	bool BondIsListed(const FNpcRecord& R, FLocationId Location, FSimTime Now)
+	{
+		return BondIsThere(R, Location, Now) && BondShareable(R.State.Activity.Type) && !(R.State.Activity.Type == ENpcActivity::Work && Location == R.State.Home);
+	}
+
 	void BondPrune(FSimWorld& World, TArray<FSimOccupant>& List, FLocationId Location)
 	{
@@ -128,5 +135,5 @@
 		List.RemoveAll([&World, Location, Now](const FSimOccupant& O)
 			{
-				return !World.Population.IsValidIndex(O.Index) || !BondIsThere(World.Population[O.Index], Location, Now);
+				return !World.Population.IsValidIndex(O.Index) || !BondIsListed(World.Population[O.Index], Location, Now);
 			});
 	}
@@ -513,5 +520,10 @@
 //  Branchements
 // =====================================================================
-bool IsSharingPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now) { return BondIsThere(R, Location, Now); }
+bool IsSharingPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now) { return BondIsListed(R, Location, Now); }
+bool IsInPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now)
+{
+	const FNpcActivity& A = R.State.Activity;
+	return IsSimulatedNpc(R) && A.Type != ENpcActivity::None && A.Location == Location && A.Arrive <= Now;
+}
 
 void RebuildBondLinks(FSimWorld& World)
@@ -544,5 +556,5 @@
 		const FNpcActivity& A = R.State.Activity;
 		const int32 L = (int32)A.Location.Value - 1;
-		if (World.OccupantsOfLocation.IsValidIndex(L) && BondIsThere(R, A.Location, World.Now)) { World.OccupantsOfLocation[L].Add({ R.Identity.Id, i }); }
+		if (World.OccupantsOfLocation.IsValidIndex(L) && World.Bond.MaxScan > 0 && BondOn(World) && BondIsListed(R, A.Location, World.Now)) { World.OccupantsOfLocation[L].Add({ R.Identity.Id, i }); }
 		if (A.Type == ENpcActivity::Relax && A.Location == World.RelaxLocation) { World.RelaxUntil[i] = A.End; World.RelaxMaxEnd = FMath::Max(World.RelaxMaxEnd, A.End); }
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCountry.cpp` (nouveau fichier)

Lire `Countries.json` et refuser tout le fichier au premier champ faux. Frapper, perdre, enterrer, apprendre à lire.

```diff
--- avant
+++ apres
@@ -0,0 +1,521 @@
+#include "Sim/SimCountry.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimUtility.h"
+#include "Catalog/SimCatalog.h"
+#include "Random/SimSeed.h"
+#include "Algo/BinarySearch.h"
+#include "Dom/JsonObject.h"
+#include "Misc/FileHelper.h"
+#include "Misc/Paths.h"
+#include "Serialization/JsonReader.h"
+#include "Serialization/JsonSerializer.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogSimCountry, Log, All);
+
+// Phase 10C : le pays, la monnaie, l'ecole. Noms prefixes "Cty".
+namespace
+{
+	constexpr int32 CtyOne = 1000;
+	int32 CtyToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 CtyDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Lord), 100 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	int32 CtyPupilAt(const FSimWorld& World, FNpcId Npc) { return Algo::LowerBoundBy(World.Pupils, Npc.Value, [](const FSimPupil& P) { return P.Npc.Value; }); }
+	FSimPupil* CtyPupil(FSimWorld& World, FNpcId Npc)
+	{
+		const int32 At = CtyPupilAt(World, Npc);
+		return World.Pupils.IsValidIndex(At) && World.Pupils[At].Npc == Npc ? &World.Pupils[At] : nullptr;
+	}
+	FSimPupil& CtyMakePupil(FSimWorld& World, FNpcId Npc)
+	{
+		if (FSimPupil* P = CtyPupil(World, Npc)) { return *P; }
+		FSimPupil New;
+		New.Npc = Npc;
+		const int32 At = CtyPupilAt(World, Npc);
+		World.Pupils.Insert(New, At);
+		return World.Pupils[At];
+	}
+
+	bool CtyIsTeacher(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
+		return Job && Job->PlaceType == FName(TEXT("School"));
+	}
+	FLocationId CtySchool(const FSimWorld& World)
+	{
+		for (const FSimLocation& L : World.Locations) { if (L.PlaceType == FName(TEXT("School"))) { return L.Id; } }
+		return FLocationId();
+	}
+}
+
+// =====================================================================
+//  Le pays
+// =====================================================================
+bool ParseCountries(const FString& Json, FCountryBook& Out, TArray<FString>& OutErrors)
+{
+	const int32 Before = OutErrors.Num();
+	TArray<TSharedPtr<FJsonValue>> Rows;
+	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
+	if (!FJsonSerializer::Deserialize(Reader, Rows)) { OutErrors.Add(TEXT("Countries.json : JSON illisible")); return false; }
+	for (int32 i = 0; i < Rows.Num(); ++i)
+	{
+		const TSharedPtr<FJsonObject>* Obj = nullptr;
+		if (!Rows[i].IsValid() || !Rows[i]->TryGetObject(Obj)) { OutErrors.Add(FString::Printf(TEXT("Pays %d : une fiche est attendue"), i)); continue; }
+		FCountryDef C;
+		FString Id, School;
+		(*Obj)->TryGetStringField(TEXT("Id"), Id);
+		C.Id = FName(*Id);
+		if (Id.IsEmpty() || Out.List.ContainsByPredicate([&](const FCountryDef& X) { return X.Id == C.Id; })) { OutErrors.Add(FString::Printf(TEXT("Pays %d : Id vide ou en double"), i)); }
+		(*Obj)->TryGetStringField(TEXT("Name"), C.Name);
+		(*Obj)->TryGetStringField(TEXT("Money"), C.Money);
+		if ((*Obj)->TryGetStringField(TEXT("School"), School))
+		{
+			C.bSchoolForAll = School == TEXT("WinterForAll");
+			if (!C.bSchoolForAll && School != TEXT("FamilyChoice")) { OutErrors.Add(FString::Printf(TEXT("Pays '%s' : School vaut WinterForAll ou FamilyChoice"), *Id)); }
+		}
+		(*Obj)->TryGetBoolField(TEXT("bAdventurerGuild"), C.bAdventurerGuild);
+		auto Read = [&](const TCHAR* Field, int32& Value, int32 Min, int32 Max)
+		{
+			if (!(*Obj)->HasField(Field)) { return; }
+			double V = 0;
+			if (!(*Obj)->TryGetNumberField(Field, V) || V != FMath::FloorToDouble(V) || V < Min || V > Max) { OutErrors.Add(FString::Printf(TEXT("Pays '%s' : %s doit etre un entier de %d a %d"), *Id, Field, Min, Max)); return; }
+			Value = (int32)V;
+		};
+		Read(TEXT("Rent"), C.Rent, 0, 300);
+		Read(TEXT("MarketTax"), C.MarketTax, 0, 200);
+		Read(TEXT("Mill"), C.Mill, 0, 200);
+		Read(TEXT("Oven"), C.Oven, 0, 200);
+		Read(TEXT("HomeTax"), C.HomeTax, 0, 200);
+		Read(TEXT("Tithe"), C.Tithe, 0, 100);
+		Read(TEXT("UsuryTolerance"), C.UsuryTolerance, 0, 100);
+		Read(TEXT("Toll"), C.Toll, 0, 200);
+		Read(TEXT("Measure"), C.Measure, 500, 2000);
+		Read(TEXT("MarketDay"), C.MarketDay, 0, 6);
+		Read(TEXT("RestDay"), C.RestDay, 0, 6);
+		if (C.MarketDay == C.RestDay) { OutErrors.Add(FString::Printf(TEXT("Pays '%s' : le marche tombe le jour de repos"), *Id)); }
+		Out.List.Add(C);
+	}
+	if (Out.List.Num() == 0) { OutErrors.Add(TEXT("Countries.json : aucun pays")); }
+	return OutErrors.Num() == Before;
+}
+
+TSharedPtr<const FCountryBook> LoadDefaultCountries()
+{
+	static TSharedPtr<const FCountryBook> Cached;
+	if (Cached.IsValid()) { return Cached; }
+	TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
+	FString Text;
+	TArray<FString> Errors;
+	const FString Path = FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Countries.json"));
+	if (!FFileHelper::LoadFileToString(Text, *Path) || !ParseCountries(Text, *Book, Errors))
+	{
+		for (const FString& E : Errors) { UE_LOG(LogSimCountry, Error, TEXT("%s"), *E); }
+		UE_LOG(LogSimCountry, Warning, TEXT("%s absent ou refuse : un seul pays, les regles d'avant"), *Path);
+		Book->List.Reset();
+		Book->List.AddDefaulted_GetRef().Id = TEXT("Default");
+	}
+	Cached = Book;
+	return Cached;
+}
+
+int32 CountryOfTown(const FCountryBook& Book, uint64 WorldSeed, FIntPoint Town)
+{
+	if (Book.List.Num() <= 1) { return 0; }
+	// Une frontiere droite tous les BandMeters, dans une direction tiree de la graine : chaque pays est d'un seul tenant pour N bandes.
+	constexpr int64 BandMeters = 12000;
+	FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(WorldSeed, (uint64)ESeedDomain::Lord), 99));
+	static const FIntPoint Ways[8] = { {1000, 0}, {924, 383}, {707, 707}, {383, 924}, {0, 1000}, {-383, 924}, {-707, 707}, {-924, 383} };
+	const FIntPoint W = Ways[Rng.RangeInt(0, 7)];
+	const int64 Shift = Rng.RangeInt(0, (int32)BandMeters - 1);
+	const int64 Along = ((int64)Town.X * W.X + (int64)Town.Y * W.Y) / 1000 + Shift + BandMeters * (Book.List.Num() / 2);
+	// Au-dela de la derniere bande, c'est encore le dernier pays : pas de second morceau.
+	return (int32)FMath::Clamp<int64>(FMath::FloorToInt64((double)Along / (double)BandMeters), 0, Book.List.Num() - 1);
+}
+
+const FCountryDef& CountryOf(const FSimWorld& World)
+{
+	static const FCountryDef None;
+	if (!World.Countries.IsValid()) { return None; }
+	const FCountryDef* C = World.Countries->List.FindByPredicate([&World](const FCountryDef& X) { return X.Id == World.Country; });
+	return C ? *C : World.Countries->List.Num() > 0 ? World.Countries->List[0] : None;
+}
+
+void ApplyCountry(FSimWorld& World)
+{
+	if (!World.Domain.Barn.IsValid()) { return; }                  // 10C coupee : les regles d'avant
+	if (!World.Countries.IsValid()) { World.Countries = LoadDefaultCountries(); }
+	if (World.Country.IsNone()) { World.Country = World.Countries->List[CountryOfTown(*World.Countries, World.WorldSeed, FIntPoint(World.Town.OriginMeters.X, World.Town.OriginMeters.Y))].Id; }
+	const FCountryDef& C = CountryOf(World);
+	World.Tenure.RentPerMille = C.Rent;
+	World.Market.MarketDay = C.MarketDay;
+	World.Market.RestDay = C.RestDay;
+	for (FSimJobDef& J : World.Jobs) { if (J.PlaceType == FName(TEXT("School"))) { J.bEssential = C.bSchoolForAll; } }   // obligatoire : le pays envoie un maitre
+	World.Market.Debt.PiousFrom = FDebtRules().PiousFrom + C.UsuryTolerance / 4;
+}
+
+// =====================================================================
+//  La monnaie
+// =====================================================================
+void MintAdd(FSimWorld& World, FSimLocation& To, int64 Deniers)
+{
+	if (Deniers <= 0) { return; }
+	To.Money += Deniers;
+	World.Mint.Minted += Deniers;
+	World.InitialMoneyTotal += Deniers;
+}
+
+void MintLose(FSimWorld& World, FSimLocation& From, int64 Deniers)
+{
+	Deniers = FMath::Clamp<int64>(Deniers, 0, FMath::Max<int64>(0, From.Money));
+	From.Money -= Deniers;
+	World.Mint.Lost += Deniers;
+	World.InitialMoneyTotal -= Deniers;
+}
+
+int64 HoardedMoney(const FSimWorld& World)
+{
+	int64 Sum = 0;
+	for (const FSimHoard& H : World.Hoards) { Sum += H.Money; }
+	return Sum;
+}
+
+void MintOreFound(FSimWorld& World, FNpcId Miner, FLocationId Mine)
+{
+	if (!LordOn(World) || !World.MintRules.bEnabled) { return; }
+	if (CtyDraw(World, 1, Miner.Value, (uint64)(World.Now / SimTime::Hour)) >= World.MintRules.OrePerThousand) { return; }
+	const FGoodIndex Ore = World.Catalog->FindGood(TEXT("MineraiArgent"));
+	FSimLocation* Barn = SimStock::Find(World, World.Domain.Barn);
+	if (Ore.IsValid() && Barn) { SimStock::Produce(World, *Barn, Ore, 1); }   // l'argent du sol est au seigneur
+}
+
+int64 MoneyWithoutMint(const FSimWorld& World) { return TotalMoney(World) - World.Mint.Minted - World.Mint.FromDungeons + World.Mint.Lost; }
+
+void MintVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!LordOn(World) || !World.MintRules.bEnabled || Date.DayOfMonth != 1) { return; }
+	const FMintRules& M = World.MintRules;
+	const int32 Today = CtyToday(World);
+	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+	FSimLocation* Barn = SimStock::Find(World, World.Domain.Barn);
+	// 1) Le minerai part a l'atelier du pays, et revient en pieces.
+	if (Hall && Barn)
+	{
+		const int32 Ore = SimStock::Consume(World, *Barn, World.Catalog->FindGood(TEXT("MineraiArgent")), MAX_int32);
+		if (Ore > 0) { MintAdd(World, *Hall, (int64)Ore * M.DeniersPerOre); }
+	}
+	// Le porte-parole de chaque maison, en un seul parcours.
+	TArray<int32> Eldest;
+	Eldest.Init(INDEX_NONE, World.Locations.Num());
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		const int32 At = (int32)R.State.Home.Value - 1;
+		if (!IsSimulatedNpc(R) || !Eldest.IsValidIndex(At) || R.GetAgeYears(World.Now) < 16) { continue; }
+		if (Eldest[At] == INDEX_NONE || R.Identity.BirthTime < World.Population[Eldest[At]].Identity.BirthTime) { Eldest[At] = i; }
+	}
+	const int64 Batch = (int64)World.Economy.CookBatchKg * GoingPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]);
+	for (int32 k = 0; k < World.Locations.Num(); ++k)
+	{
+		FSimLocation& L = World.Locations[k];
+		if (L.Kind != ELocationKind::House || L.Mouths == 0 || Eldest[k] == INDEX_NONE) { continue; }
+		const FNpcRecord& R = World.Population[Eldest[k]];
+		const FNpcId Id = R.Identity.Id;
+		const int64 Usual = (int64)World.Economy.StartPursePerMouth * L.Mouths * World.MarketLevel / CtyOne;
+		// 2) Il reprend son tresor quand il en a besoin.
+		const int32 Mine = World.Hoards.IndexOfByPredicate([Id](const FSimHoard& H) { return H.Owner == Id && !H.bLost; });
+		if (Mine != INDEX_NONE)
+		{
+			if (L.Money < Batch) { L.Money += World.Hoards[Mine].Money; World.Hoards.RemoveAt(Mine); ++World.MintStats.DugUp; }
+			continue;
+		}
+		// 3) Enterrer : l'inquiet et l'avare, quand la bourse est pleine.
+		const int32 Money = ValueAt(World, R, ESimValue::Money), Fear = -PersonalityAt(World, R, EPersonalityAxis::Courage);
+		const int32 Chance = M.HoardChance * (FMath::Max(0, Money - 50) + FMath::Max(0, Fear) / 2) / 50;
+		if (L.Money > 2 * Usual && CtyDraw(World, 2, Id.Value, (uint64)Today) < Chance)
+		{
+			FSimHoard H;
+			H.Owner = Id;
+			H.Money = (int32)FMath::Min<int64>(L.Money * M.HoardPerMille / CtyOne, M.HoardMax);
+			H.Day = Today;
+			const int32 Away = 15 + CtyDraw(World, 3, Id.Value, (uint64)Today, 45);
+			static const FIntPoint Ways[8] = { {10, 0}, {7, 7}, {0, 10}, {-7, 7}, {-10, 0}, {-7, -7}, {0, -10}, {7, -7} };
+			const FIntPoint W = Ways[CtyDraw(World, 4, Id.Value, (uint64)Today, 7)];
+			H.MeterX = L.PositionMeters.X + W.X * Away / 10;
+			H.MeterY = L.PositionMeters.Y + W.Y * Away / 10;
+			// Le dit-il ? A son conjoint, s'il lui fait confiance.
+			const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
+			if (S && IsSimulatedNpc(*S) && GetOpinion(World, Id, S->Identity.Id, World.Now) >= 40 && Money < 80) { H.Told = S->Identity.Id; }
+			if (H.Money > 0) { L.Money -= H.Money; World.Hoards.Add(H); ++World.MintStats.Buried; }
+			continue;
+		}
+		// 4) Des bijoux, une fois l'an, chez les tres riches.
+		if (Date.Month == 11 && L.Money > (int64)M.JewelFromMouths * Usual) { MintLose(World, L, L.Money * M.JewelPerMilleYear / CtyOne); }
+	}
+	// Le domaine aussi : la vaisselle, les bagues, les dots.
+	if (Date.Month == 11 && Hall) { MintLose(World, *Hall, Hall->Money * M.JewelPerMilleYear / CtyOne); }
+}
+
+void HoardOnDeath(FSimWorld& World, FNpcId Dead)
+{
+	for (int32 i = World.Hoards.Num() - 1; i >= 0; --i)
+	{
+		FSimHoard& H = World.Hoards[i];
+		if (H.Owner != Dead || H.bLost) { continue; }
+		const FNpcRecord* T = H.Told.IsValid() ? World.FindNpc(H.Told) : nullptr;
+		FSimLocation* Home = T && IsSimulatedNpc(*T) ? SimStock::Find(World, T->State.Home) : nullptr;
+		if (Home) { Home->Money += H.Money; World.Hoards.RemoveAt(i); ++World.MintStats.DugUp; continue; }
+		H.bLost = 1;                                                // il reste dans le sol, a sa place
+		++World.MintStats.LostHoards;
+		World.MintStats.Story = FString::Printf(TEXT("%u est mort sans dire ou il avait enterre %d deniers, en (%d, %d)."), Dead.Value, H.Money, H.MeterX, H.MeterY);
+	}
+}
+
+int64 DigUpHoards(FSimWorld& World, FNpcId Player, FIntPoint Center, int32 Radius)
+{
+	FNpcRecord* P = World.FindNpc(Player);
+	if (!P || P->Identity.Kind != ENpcKind::PlayerCharacter || Radius <= 0) { return 0; }
+	Radius = FMath::Min(Radius, 10);
+	int64 Found = 0;
+	for (int32 i = World.Hoards.Num() - 1; i >= 0; --i)
+	{
+		const FSimHoard& H = World.Hoards[i];
+		const int64 DX = H.MeterX - Center.X, DY = H.MeterY - Center.Y;
+		if (DX * DX + DY * DY > (int64)Radius * Radius) { continue; }
+		Found += H.Money;
+		World.Hoards.RemoveAt(i);
+		++World.MintStats.FoundByPlayers;
+	}
+	P->State.Money += Found;
+	return Found;
+}
+
+FString DescribeMint(const FSimWorld& World)
+{
+	const FCountryDef& C = CountryOf(World);
+	int32 Lost = 0;
+	int64 InSoil = 0;
+	for (const FSimHoard& H : World.Hoards) { Lost += H.bLost; InSoil += H.bLost ? H.Money : 0; }
+	return FString::Printf(TEXT("Pays %s (%s) : champart %d, marche %d, moulin %d, four %d, impot %d. Monnaie : frappe %lld, donjons %lld, perdu %lld. Tresors : %d enterres en tout, %d repris, %d oublies dans le sol (%lld deniers), %d trouves par des joueurs. %s"),
+		*C.Name, C.bSchoolForAll ? TEXT("ecole pour tous") : TEXT("ecole au choix"), C.Rent, C.MarketTax, C.Mill, C.Oven, C.HomeTax,
+		World.Mint.Minted, World.Mint.FromDungeons, World.Mint.Lost, World.MintStats.Buried, World.MintStats.DugUp, Lost, InSoil, World.MintStats.FoundByPlayers, *World.MintStats.Story);
+}
+
+// =====================================================================
+//  L'ecole
+// =====================================================================
+int32 LettersOf(const FSimWorld& World, FNpcId Npc)
+{
+	const int32 At = CtyPupilAt(World, Npc);
+	return World.Pupils.IsValidIndex(At) && World.Pupils[At].Npc == Npc ? World.Pupils[At].Tenths / 10 : 0;
+}
+
+bool IsSchoolDay(const FSimWorld& World, int64 Day)
+{
+	const int32 Month = SimCalendar::ToDate(Day * SimTime::Day).Month;
+	return (Month == 11 || Month <= 1) && !IsRestDay(World, Day) && !IsMarketDay(World, Day);   // cinq jours sur sept
+}
+
+bool GoesToSchool(const FSimWorld& World, FNpcId Npc)
+{
+	const int32 At = CtyPupilAt(World, Npc);
+	return World.Pupils.IsValidIndex(At) && World.Pupils[At].Npc == Npc && World.Pupils[At].bGoes;
+}
+
+void AddSchoolOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
+{
+	if (!LordOn(World) || !World.School.bEnabled || World.Pupils.Num() == 0) { return; }
+	const int32 Minute = (int32)((World.Now % SimTime::Day) * 1440 / SimTime::Day);
+	if (Minute < World.School.FromMinute || Minute > World.School.ToMinute || !IsSchoolDay(World, World.Now / SimTime::Day)) { return; }
+	const int32 At = CtyPupilAt(World, R.Identity.Id);
+	if (!World.Pupils.IsValidIndex(At) || World.Pupils[At].Npc != R.Identity.Id || !World.Pupils[At].bGoes || World.Pupils[At].LastDay == (uint8)CtyToday(World)) { return; }
+	const FLocationId School = CtySchool(World);
+	if (!School.IsValid()) { return; }
+	const int32 Fatigue = R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now);
+	const int32 C[] = { 850, SimUtility::InvQuadratic(Fatigue) };
+	FActivityOption& O = Options.AddDefaulted_GetRef();
+	O.Option = EActivityOption::School;
+	O.Choice.Type = ENpcActivity::School;
+	O.Choice.Location = School;
+	O.Choice.DurationMinutes = World.School.Minutes;
+	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
+	O.AddTerm(EScoreTerm::Urgency, C[0]);
+	O.AddTerm(EScoreTerm::Fatigue, C[1]);
+}
+
+void SchoolLessonEnd(FSimWorld& World, FNpcId Npc, int32 Minutes)
+{
+	FSimPupil* P = CtyPupil(World, Npc);
+	const FNpcRecord* R = World.FindNpc(Npc);
+	if (!P || !R || P->LastDay == (uint8)CtyToday(World)) { return; }
+	const FSchoolRules& S = World.School;
+	P->LastDay = (uint8)CtyToday(World);
+	P->WinterDays = (uint8)FMath::Min(255, P->WinterDays + 1);
+	// Un hiver complet vaut 12 points, selon sa curiosite et sa discipline. La somme des jours ne perd rien a l'arrondi.
+	const int32 Gift = CtyOne + 2 * PersonalityAt(World, *R, EPersonalityAxis::Curiosity) + 2 * PersonalityAt(World, *R, EPersonalityAxis::Discipline);
+	const int32 Total = S.GainPerWinter * 10 * FMath::Clamp(Gift, 500, 1500) / CtyOne * FMath::Clamp(Minutes, 0, S.Minutes) / FMath::Max(1, S.Minutes);
+	const int32 D = FMath::Min<int32>(P->WinterDays, S.WinterDays);
+	const int32 Gain = P->WinterDays <= S.WinterDays ? Total * D / S.WinterDays - Total * (D - 1) / S.WinterDays : 0;
+	P->Tenths = (uint16)FMath::Min(1000, P->Tenths + Gain);
+	++World.SchoolStats.Days;
+	if (!CountryOf(World).bSchoolForAll)
+	{
+		FSimLocation* Home = SimStock::Find(World, R->State.Home);
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		const int64 Fee = Home && Hall ? FMath::Clamp<int64>((int64)S.FeePerDay * World.MarketLevel / CtyOne, 0, FMath::Max<int64>(0, Home->Money)) : 0;
+		if (Fee > 0) { PayMoney(*Home, *Hall, Fee); World.SchoolStats.Fees += Fee; }
+	}
+}
+
+namespace
+{
+	// Les familles comparent. Filles et garcons a egalite : le sexe n'est lu nulle part ici.
+	bool CtyFamilySends(const FSimWorld& World, const FNpcRecord& Child, const FNpcRecord* Head)
+	{
+		const FSimLocation* Home = FindLocation(World, Child.State.Home);
+		if (!Home || !Head) { return false; }
+		const int64 Price = FMath::Max<int64>(1, (int64)World.School.FeePerDay * World.School.WinterDays * World.MarketLevel / CtyOne);
+		const int32 Ease = (int32)FMath::Clamp<int64>(Home->Money * 100 / Price - 150, -300, 300);
+		const int32 Hands = FindParcel(World, Home->Id) ? 60 * FMath::Max(0, Child.GetAgeYears(World.Now) - 9) : 0;   // l'hiver, un petit ne manque pas
+		const int32 Hope = 2 * PersonalityAt(World, *Head, EPersonalityAxis::Ambition) + 3 * (ValueAt(World, *Head, ESimValue::Family) - 50) + LettersOf(World, Head->Identity.Id);
+		const int32 Taste = PersonalityAt(World, Child, EPersonalityAxis::Curiosity) + PersonalityAt(World, Child, EPersonalityAxis::Discipline) / 2;
+		return Ease + Hope + Taste - Hands > 0;
+	}
+}
+
+void SchoolVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!LordOn(World) || !World.School.bEnabled) { return; }
+	const FSchoolRules& S = World.School;
+	// Au premier jour, ceux dont le metier demande de lire savent lire. Les autres, un peu, parfois.
+	if (!World.bSchoolSeeded)
+	{
+		World.bSchoolSeeded = true;
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
+			const FSimJobDef* Job = FindJob(World, R.State.Job);
+			const bool bLearned = (Job && (Job->PlaceType == FName(TEXT("School")) || Job->PlaceType == FName(TEXT("Market")))) || IsNoble(World, R);
+			const int32 Know = bLearned ? 700 + CtyDraw(World, 10, R.Identity.Id.Value, 0, 250) : CtyDraw(World, 11, R.Identity.Id.Value, 0, 999) < 150 ? 200 + CtyDraw(World, 12, R.Identity.Id.Value, 0, 350) : 0;
+			if (Know > 0) { CtyMakePupil(World, R.Identity.Id).Tenths = (uint16)Know; }
+		}
+	}
+	if (Date.DayOfMonth != 1) { return; }
+	const FNpcRecord* Teacher = nullptr;
+	int32 Teachers = 0;
+	for (const FNpcRecord& R : World.Population) { if (CtyIsTeacher(World, R)) { ++Teachers; if (!Teacher) { Teacher = &R; } } }
+
+	if (Date.Month == 11)                                          // la rentree
+	{
+		for (FSimPupil& P : World.Pupils) { P.bGoes = 0; P.WinterDays = 0; P.Told = 0; }
+		if (Teachers == 0 || !CtySchool(World).IsValid()) { return; }   // ni maitre ni salle : pas d'ecole, meme obligatoire
+		const bool bAll = CountryOf(World).bSchoolForAll;
+		TArray<const FNpcRecord*> Eldest;
+		if (!bAll)
+		{
+			Eldest.Init(nullptr, World.Locations.Num());
+			for (const FNpcRecord& R : World.Population)
+			{
+				const int32 At = (int32)R.State.Home.Value - 1;
+				if (IsSimulatedNpc(R) && Eldest.IsValidIndex(At) && (!Eldest[At] || R.Identity.BirthTime < Eldest[At]->Identity.BirthTime)) { Eldest[At] = &R; }
+			}
+		}
+		int32 Room = Teachers * S.PupilsPerTeacher;
+		TArray<FNpcId> Go;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
+			if (Age < S.MinAge || Age > S.MaxAge || Room <= 0) { continue; }
+			const int32 At = (int32)R.State.Home.Value - 1;
+			if (!bAll && !CtyFamilySends(World, R, Eldest.IsValidIndex(At) ? Eldest[At] : nullptr)) { ++World.SchoolStats.Refused; continue; }
+			Go.Add(R.Identity.Id);
+			--Room;
+		}
+		for (const FNpcId Id : Go) { CtyMakePupil(World, Id).bGoes = 1; }
+		World.SchoolStats.Enrolled += Go.Num();
+		return;
+	}
+	if (!Teacher || (Date.Month > 2)) { return; }
+	const FNpcId TeacherId = Teacher->Identity.Id;
+	TArray<FNpcId> Class;
+	for (const FSimPupil& P : World.Pupils) { if (P.bGoes && P.WinterDays >= 5) { Class.Add(P.Npc); } }
+
+	// Janvier et fevrier : le maitre raconte ce qu'il croit. Vrai ou faux, l'enfant le croit fort.
+	if (Date.Month <= 1)
+	{
+		const TArray<FSimFact> Knows(FactsOf(World, TeacherId));
+		if (Knows.Num() == 0) { return; }
+		const FSimFact F = Knows[CtyDraw(World, 13, TeacherId.Value, (uint64)CtyToday(World), Knows.Num() - 1)];
+		for (const FNpcId Id : Class)
+		{
+			FSimPupil* P = CtyPupil(World, Id);
+			if (!P || P->Told >= S.BeliefsPerWinter || F.Subject == Id) { continue; }
+			++P->Told;
+			WitnessFact(World, Id, F.Type, F.Subject, F.Object, FMath::Max(700, F.Certainty()));   // « le maitre l'a dit »
+			++World.SchoolStats.Beliefs;
+			if (World.SchoolStats.Story.IsEmpty()) { World.SchoolStats.Story = FString::Printf(TEXT("%u, le maitre, dit a sa classe que %u %s ; l'enfant %u le croit."), TeacherId.Value, F.Subject.Value, FactDef(F.Type).Name, Id.Value); }
+		}
+		return;
+	}
+	// Mars : l'ecole ferme. Un point de caractere, vers celui du maitre.
+	const FNpcRecord* T = World.FindNpc(TeacherId);
+	const int32 Want[2] = { PersonalityAt(World, *T, EPersonalityAxis::Curiosity), PersonalityAt(World, *T, EPersonalityAxis::Discipline) };
+	for (const FNpcId Id : Class)
+	{
+		const EPersonalityAxis Axes[2] = { EPersonalityAxis::Curiosity, EPersonalityAxis::Discipline };
+		for (int32 k = 0; k < 2; ++k)
+		{
+			const FNpcRecord* R = World.FindNpc(Id);
+			const int32 Gap = R && IsSimulatedNpc(*R) ? Want[k] - PersonalityAt(World, *R, Axes[k]) : 0;
+			if (FMath::Abs(Gap) > S.TraitGap) { DriftPersonality(World, Id, Axes[k], Gap > 0 ? 1 : -1); }
+		}
+	}
+	for (FSimPupil& P : World.Pupils) { P.bGoes = 0; }
+}
+
+FString DescribeSchool(const FSimWorld& World)
+{
+	int32 Read = 0, Count = 0, Adults = 0;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
+		++Adults;
+		const int32 L = LettersOf(World, R.Identity.Id);
+		Read += L >= World.School.ReadFrom ? 1 : 0;
+		Count += L >= World.School.CountFrom ? 1 : 0;
+	}
+	const FSchoolStats& S = World.SchoolStats;
+	return FString::Printf(TEXT("Ecole : %d inscriptions, %d refus des familles, %lld jours de classe, %lld deniers. Sur %d adultes, %d savent lire et %d tiennent des comptes. %d croyances du maitre. %s"),
+		S.Enrolled, S.Refused, S.Days, S.Fees, Adults, Read, Count, S.Beliefs, *S.Story);
+}
+
+// =====================================================================
+//  Sauvegarde
+// =====================================================================
+static FArchive& operator<<(FArchive& Ar, FSimHoard& H) { return Ar << H.Owner << H.Money << H.MeterX << H.MeterY << H.Day << H.Told << H.bLost; }
+static FArchive& operator<<(FArchive& Ar, FSimPupil& P) { return Ar << P.Npc << P.Tenths << P.WinterDays << P.bGoes << P.Told << P.LastDay; }
+
+void SerializeCountryBlock(FArchive& Ar, FSimWorld& World)
+{
+	SimArchive::SerializeName(Ar, World.Country);                  // le NOM, jamais le rang
+	Ar << World.Mint.Minted << World.Mint.FromDungeons << World.Mint.Lost;
+	Ar << World.Hoards << World.Pupils << World.bSchoolSeeded;
+}
+
+bool ValidateCountry(const FSimWorld& World, FString& OutError)
+{
+	for (const FSimHoard& H : World.Hoards) { if (H.Money <= 0) { OutError = TEXT("Tresor vide"); return false; } }
+	for (int32 i = 0; i < World.Pupils.Num(); ++i)
+	{
+		if (World.Pupils[i].Tenths > 1000 || (i > 0 && World.Pupils[i - 1].Npc.Value >= World.Pupils[i].Npc.Value)) { OutError = TEXT("Eleves : ordre, doublon ou savoir impossible"); return false; }
+	}
+	return World.Mint.Lost >= 0 && World.Mint.Minted >= 0;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCrimeTruth.cpp` (modifié)

`ThiefScared` : jusqu'à quand il se tient tranquille, sans compter cela comme un vol.

```diff
--- avant
+++ apres
@@ -27,4 +27,12 @@
 	const int32 At = Algo::LowerBoundBy(H, Npc.Value, [](const FSimThiefHabit& X) { return X.Npc.Value; });
 	return H.IsValidIndex(At) && H[At].Npc == Npc ? H[At].LastDay : MIN_int32 / 2;
+}
+
+void FCrimeTruth::ThiefScared(FSimWorld& World, FNpcId Npc, int32 UntilDay)
+{
+	TArray<FSimThiefHabit>& H = World.Crimes.Habits;
+	const int32 At = Algo::LowerBoundBy(H, Npc.Value, [](const FSimThiefHabit& X) { return X.Npc.Value; });
+	if (!H.IsValidIndex(At) || H[At].Npc != Npc) { FSimThiefHabit New; New.Npc = Npc; H.Insert(New, At); }
+	H[At].LastDay = FMath::Max(H[At].LastDay, UntilDay);          // Count ne bouge pas : une main vide n'use pas le frein moral
 }
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCrisis.cpp` (nouveau fichier)

Une taxe est un transfert, jamais une création. L'inquiétude naît de ce que l'on voit, puis change ce que l'on achète, garde et mange.

```diff
--- avant
+++ apres
@@ -0,0 +1,431 @@
+#include "Sim/SimCrisis.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimHealth.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimJustice.h"
+#include "Random/SimSeed.h"
+
+// Phase 10C : taxes, peur de manquer, emeute, departs. Noms prefixes "Cri".
+namespace
+{
+	constexpr int32 CriOne = 1000;
+	int32 CriToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 CriDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Lord), 200 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	// L'aine de chaque maison, en un seul parcours : position dans Population, ou INDEX_NONE.
+	void CriEldest(const FSimWorld& World, TArray<int32>& Out)
+	{
+		Out.Init(INDEX_NONE, World.Locations.Num());
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			const int32 At = (int32)R.State.Home.Value - 1;
+			if (!IsSimulatedNpc(R) || !Out.IsValidIndex(At) || R.GetAgeYears(World.Now) < 16) { continue; }
+			if (Out[At] == INDEX_NONE || R.Identity.BirthTime < World.Population[Out[At]].Identity.BirthTime) { Out[At] = i; }
+		}
+	}
+
+	int32 CriPriceOver(const FSimWorld& World)
+	{
+		const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
+		return (int32)FMath::Clamp<int64>((int64)GoingPrice(World, Wheat) * 1000000 / FMath::Max<int64>(1, World.Eco.BasePrice[Wheat.Value] * World.MarketLevel) - CriOne, 0, 3000);
+	}
+
+	void CriMarkHoarder(FSimWorld& World, int32 At, FNpcId Head, const TArray<int32>& Eldest)
+	{
+		World.Withhold[At] = 1;
+		++World.CrisisStats.Hoarders;
+		// Les voisins voient le grenier plein et la porte fermee.
+		if (!World.NeighboursOfLocation.IsValidIndex(At)) { return; }
+		int32 Told = 0;
+		for (const int32 N : World.NeighboursOfLocation[At])
+		{
+			if (Told >= 3 || !Eldest.IsValidIndex(N) || Eldest[N] == INDEX_NONE) { continue; }
+			WitnessFact(World, World.Population[Eldest[N]].Identity.Id, EFactType::HoardsGrain, Head, 0);
+			++Told;
+		}
+	}
+
+	// ---------------- Chaque semaine : ce que chacun craint ----------------
+	void CriWorry(FSimWorld& World, const TArray<int32>& Eldest)
+	{
+		const FCrisisRules& Rules = World.CrisisRules;
+		const int32 Num = World.Locations.Num(), Over = CriPriceOver(World), ToHarvest = DaysToNewGrain(World.Farm, World.Now);
+		World.Worry.SetNumZeroed(Num);
+		World.Withhold.SetNumZeroed(Num);
+		const TArray<uint16> Before = World.Worry;                    // tous comparent les craintes d'hier : l'ordre des maisons ne change rien
+		for (int32 k = 0; k < Num; ++k)
+		{
+			const FSimLocation& L = World.Locations[k];
+			if (L.Kind != ELocationKind::House || L.Mouths == 0 || Eldest[k] == INDEX_NONE) { World.Worry[k] = 0; World.Withhold[k] = 0; continue; }
+			const FNpcRecord& Head = World.Population[Eldest[k]];
+			const FNpcId HeadId = Head.Identity.Id;
+			const FHomeFood Food = CountHomeFood(World, L);
+			const FSimParcel* Mine = FindParcel(World, L.Id);
+			FWorryView V;
+			V.StockDays = Food.DaysLeft + (Mine ? (int32)((int64)FieldGrainKg(World, *Mine) * 1000 / FMath::Max(1, Food.Mouths * World.Economy.FoodGramsPerDay)) : 0);
+			V.DaysToHarvest = ToHarvest;
+			V.PriceOverPerMille = Over;
+			V.Courage = PersonalityAt(World, Head, EPersonalityAxis::Courage);
+			int64 Sum = 0, Usual = 0;
+			int32 Heard = 0, Near = 0;
+			if (World.NeighboursOfLocation.IsValidIndex(k))
+			{
+				for (const int32 N : World.NeighboursOfLocation[k])
+				{
+					if (!World.Locations.IsValidIndex(N) || World.Locations[N].Mouths == 0) { continue; }
+					if (Before.IsValidIndex(N)) { Heard += Before[N]; ++Near; }
+					const FSimParcel* P = FindParcel(World, World.Locations[N].Id);
+					if (P && P->LastHarvest > 0 && Usual < 3)
+					{
+						// Ce que donne une terre ordinaire de cette taille : on juge le champ du voisin a l'oeil.
+						const int64 Normal = FMath::Max<int64>(1, (int64)World.Locations[N].Mouths * World.Economy.FoodGramsPerDay * SimCalendar::DaysPerYear / 1000);
+						Sum += FMath::Min<int64>(CriOne, (int64)P->LastHarvest * CriOne / Normal);
+						++Usual;
+					}
+				}
+			}
+			V.FieldsPerMille = Usual > 0 ? (int32)(Sum / Usual) : CriOne;
+			V.Rumour = Near > 0 ? Heard / Near : 0;
+			const int32 Want = WorryFrom(Rules, V);
+			World.Worry[k] = (uint16)FMath::Clamp((Before[k] + Want + 1) / 2, 0, CriOne);   // la peur monte et descend par moities
+			World.CrisisStats.WorstWorry = FMath::Max<int32>(World.CrisisStats.WorstWorry, World.Worry[k]);
+
+			// Garder pour vendre plus cher : il faut du grain en trop, aimer l'argent, et voir le prix monter.
+			const bool bHoard = Mine && Over >= Rules.HoardPriceOver && ValueAt(World, Head, ESimValue::Money) >= Rules.HoardMoney && V.StockDays > ToHarvest + World.Economy.HomeSafetyDays;
+			if (bHoard && !World.Withhold[k]) { CriMarkHoarder(World, k, HeadId, Eldest); }
+			else if (!bHoard) { World.Withhold[k] = 0; }
+		}
+	}
+
+	// ---------------- Le seigneur ordonne de vendre. Il paie. ----------------
+	void CriForceSale(FSimWorld& World)
+	{
+		const FCrisisRules& Rules = World.CrisisRules;
+		const EAlmsChoice Choice = (EAlmsChoice)World.Domain.Choice;
+		if (CriPriceOver(World) < Rules.ForceSaleOver || (Choice != EAlmsChoice::Give && Choice != EAlmsChoice::Cheap)) { return; }
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		if (!Hall) { return; }
+		for (int32 k = 0; k < World.Withhold.Num(); ++k)
+		{
+			if (!World.Withhold[k]) { continue; }
+			World.Withhold[k] = 0;
+			FSimLocation& L = World.Locations[k];
+			const int32 Surplus = HomeGrainSurplus(World, L, CountHomeFood(World, L));
+			if (Surplus <= 0) { continue; }
+			++World.CrisisStats.Forced;
+			int32 Left = Surplus;
+			for (int32 c = 1; c < (int32)ECrop::Count && Left > 0; ++c)
+			{
+				const FGoodIndex Good = World.Eco.Crop[c];
+				const int64 Unit = FMath::Max<int64>(1, World.Eco.BasePrice[Good.Value] * World.MarketLevel / CriOne * Rules.ForcePricePerMille / CriOne);
+				const int32 Can = (int32)FMath::Min<int64>(FMath::Min(Left, CountHomeFood(World, L).FreeKg[c]), FMath::Max<int64>(0, Hall->Money) / Unit);
+				const int32 Moved = Can > 0 ? SimStock::Move(World, L, *Hall, Good, Can) : 0;
+				PayMoney(*Hall, L, Moved * Unit);
+				Left -= Moved;
+				World.CrisisStats.ForcedKg += Moved;
+			}
+		}
+	}
+
+	// ---------------- L'emeute ----------------
+	void CriRiot(FSimWorld& World)
+	{
+		const FCrisisRules& Rules = World.CrisisRules;
+		const int32 Today = CriToday(World);
+		if (Today - World.Crisis.LastRiotDay < Rules.RiotRestDays) { return; }
+		TArray<FNpcId> Who;
+		TArray<int32> Thresholds;
+		const bool bRefused = World.Domain.Choice == (uint8)EAlmsChoice::Refuse;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 W = IsSimulatedNpc(R) ? WorryOf(World, R.State.Home) : 0;
+			if (W < Rules.AngerFrom || IsNoble(World, R) || IsBedridden(World, R.Identity.Id)) { continue; }
+			const int32 Age = R.GetAgeYears(World.Now);
+			if (Age < 16 || Age > 65) { continue; }
+			// Seuil = Peur + Prudence + Dependants - Faim - Grief : combien doit-il en voir debout avant de se lever ?
+			const FSimLocation* Roof = FindLocation(World, R.State.Home);
+			const int32 Fear = 12 - PersonalityAt(World, R, EPersonalityAxis::Courage) / 10;
+			const int32 Prudence = 6 + (PersonalityAt(World, R, EPersonalityAxis::Loyalty) + PersonalityAt(World, R, EPersonalityAxis::Discipline) - PersonalityAt(World, R, EPersonalityAxis::Aggressiveness)) / 15;
+			const int32 Hunger = (W - Rules.AngerFrom) / 15;
+			const int32 Grief = -GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now) / 10 + (bRefused ? 6 : 0);
+			Who.Add(R.Identity.Id);
+			Thresholds.Add(FMath::Max(0, Fear + Prudence + FMath::Min(6, Roof ? (int32)Roof->Mouths - 1 : 0) - Hunger - Grief));
+		}
+		const int32 Size = RiotSize(Thresholds);
+		if (Size < Rules.RiotLeast) { return; }
+		TArray<int32> Order;
+		for (int32 i = 0; i < Who.Num(); ++i) { Order.Add(i); }
+		Order.Sort([&](int32 A, int32 B) { return Thresholds[A] != Thresholds[B] ? Thresholds[A] < Thresholds[B] : Who[A].Value < Who[B].Value; });
+		Order.SetNum(Size);
+
+		// Ou vont-ils ? Chez celui qui garde son grain s'il y en a un, sinon a la grange du seigneur.
+		FLocationId Target = World.Domain.Barn;
+		int32 Most = 0;
+		for (int32 k = 0; k < World.Withhold.Num(); ++k)
+		{
+			if (!World.Withhold[k]) { continue; }
+			const int32 Kg = HomeGrainSurplus(World, World.Locations[k], CountHomeFood(World, World.Locations[k]), true);
+			if (Kg > Most) { Most = Kg; Target = World.Locations[k].Id; }
+		}
+		FSimLocation* From = SimStock::Find(World, Target);
+		if (!From) { return; }
+		TArray<FLocationId> Homes;
+		for (const int32 i : Order) { Homes.AddUnique(World.FindNpc(Who[i])->State.Home); }
+		Homes.Sort([](FLocationId A, FLocationId B) { return A.Value < B.Value; });
+		Homes.Remove(Target);
+		// Chez quelqu'un, ils laissent de quoi vivre a la maison. A la grange, ils prennent ce qu'il y a.
+		int32 Left = Target == World.Domain.Barn ? MAX_int32 : Most;
+		int64 Took = 0;
+		for (const FLocationId Id : Homes)
+		{
+			FSimLocation* To = SimStock::Find(World, Id);
+			int32 Need = To ? (int32)((int64)To->Mouths * World.Economy.FoodGramsPerDay * Rules.RiotFoodDays / 1000) : 0;
+			for (int32 c = 1; To && c < (int32)ECrop::Count && Need > 0 && Left > 0; ++c)
+			{
+				const int32 Moved = SimStock::Move(World, *From, *To, World.Eco.Crop[c], FMath::Min(Need, Left));
+				Need -= Moved; Left -= Moved; Took += Moved;
+			}
+		}
+		const FNpcId Leader = Who[Order[0]];
+		World.Crisis.LastRiotDay = Today;
+		++World.Crisis.Riots;
+		World.Crisis.LastSize = Size;
+		World.Crisis.LastLeader = Leader;
+		World.Crisis.LastTarget = Target;
+		World.CrisisStats.RiotKg += Took;
+		World.CrisisStats.Riot = FString::Printf(TEXT("Jour %d : %d personnes de %d foyers, menees par %u, prennent %lld kg %s. Cause : ble a %d pour mille au-dessus du prix ordinaire, et le seigneur : %s."),
+			Today, Size, Homes.Num(), Leader.Value, (long long)Took, Target == World.Domain.Barn ? TEXT("a la grange du seigneur") : *FString::Printf(TEXT("a la maison %u, qui gardait son grain"), Target.Value),
+			CriPriceOver(World), AlmsChoiceName((EAlmsChoice)World.Domain.Choice));
+
+		// Tout le village le sait. Le seigneur juge le meneur : une amende, qu'il devra s'il ne peut la payer.
+		const FNpcRecord* Lord = World.FindNpc(World.Domain.Head);
+		for (int32 i = 1; i < Order.Num() && i <= 20; ++i) { WitnessFact(World, Who[Order[i]], EFactType::Rioted, Leader, 0); }
+		if (Lord)
+		{
+			const FNpcId LordId = Lord->Identity.Id;
+			const bool bAfraid = PersonalityAt(World, *Lord, EPersonalityAxis::Courage) < 0;
+			WitnessFact(World, LordId, EFactType::Rioted, Leader, 0);
+			if (bAfraid) { World.Domain.Choice = (uint8)EAlmsChoice::Give; }   // il a eu peur : il ouvre sa grange
+			else { DebtFromFine(World, Leader, FNpcId(), (int64)Rules.RiotFineDays * World.Economy.TownWagePerDay * World.MarketLevel / CriOne); }
+		}
+		for (uint16& W : World.Worry) { W = (uint16)(W * 6 / 10); }    // la colere est passee, pas la faim
+	}
+
+	// ---------------- L'impot de la Toussaint ----------------
+	void CriHomeTax(FSimWorld& World, const TArray<int32>& Eldest)
+	{
+		const FCrisisRules& Rules = World.CrisisRules;
+		const int32 Rate = CountryOf(World).HomeTax, Today = CriToday(World);
+		if (Rate <= 0) { return; }
+		const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
+		for (int32 k = 0; k < World.Locations.Num(); ++k)
+		{
+			FSimLocation& L = World.Locations[k];
+			if (L.Kind != ELocationKind::House || L.Mouths == 0 || Eldest[k] == INDEX_NONE || L.Id == World.Domain.Home) { continue; }
+			const FNpcRecord& Head = World.Population[Eldest[k]];
+			const FNpcId HeadId = Head.Identity.Id;
+			auto Worth = [&World](FGoodIndex Good) { return Good.IsValid() ? World.Eco.BasePrice[Good.Value] * World.MarketLevel / CriOne : 0; };
+			const FSimParcel* P = FindParcel(World, L.Id);
+			int64 Value = P ? (int64)P->LastHarvest * 2 * Worth(Wheat) : 0;
+			for (const FGoodIndex Beast : World.Eco.BeastGood) { if (Beast.IsValid()) { Value += SimStock::Count(L, Beast) * Worth(Beast); } }
+			// Cacher une vache chez un cousin le jour ou l'on compte.
+			const FGoodIndex Cow = World.Eco.BeastGood.IsValidIndex(EBeast::Cow) ? World.Eco.BeastGood[EBeast::Cow] : FGoodIndex();
+			int64 Fine = 0;
+			if (Cow.IsValid() && SimStock::Count(L, Cow) > 0 && PersonalityAt(World, Head, EPersonalityAxis::Honesty) < Rules.CheatHonesty)
+			{
+				++World.CrisisStats.Hid;
+				int32 Chance = Rules.CaughtPerMille;
+				FNpcId Teller;
+				if (World.NeighboursOfLocation.IsValidIndex(k))
+				{
+					for (const int32 N : World.NeighboursOfLocation[k])
+					{
+						if (!Eldest.IsValidIndex(N) || Eldest[N] == INDEX_NONE) { continue; }
+						const FNpcId Other = World.Population[Eldest[N]].Identity.Id;
+						if (GetOpinion(World, Other, HeadId, World.Now) <= -20) { Chance += Rules.CaughtPerMille; if (!Teller.IsValid()) { Teller = Other; } }
+					}
+				}
+				if (CriDraw(World, 1, HeadId.Value, (uint64)Today) < Chance)
+				{
+					++World.CrisisStats.HidCaught;
+					Fine = Worth(Cow) * Rate / CriOne * Rules.FineTimes;
+					for (const FNpcId Id : { FindOffice(World, EOffice::Provost), World.Domain.Head, Teller }) { if (Id.IsValid() && Id != HeadId) { WitnessFact(World, Id, EFactType::TaxCheat, HeadId, 0); } }
+					if (World.CrisisStats.Tax.IsEmpty()) { World.CrisisStats.Tax = FString::Printf(TEXT("%u cachait une vache a l'impot : %lld deniers d'amende%s."), HeadId.Value, (long long)Fine, Teller.IsValid() ? TEXT(", un voisin l'a dit") : TEXT("")); }
+				}
+				else { Value -= Worth(Cow); }
+			}
+			for (const bool bFine : { false, true })
+			{
+				const int64 Due = bFine ? Fine : Value * Rate / CriOne;
+				if (Due <= 0) { continue; }
+				const int64 Paid = LordTax(World, L, bFine ? ETaxKind::Fine : ETaxKind::Home, Due);
+				if (Paid < Due && DebtFromFine(World, HeadId, FNpcId(), Due - Paid)) { World.CrisisStats.TaxOwed += Due - Paid; }   // il le devra a la moisson
+			}
+		}
+	}
+
+	void CriMoves(FSimWorld& World, const TArray<int32>& Eldest)
+	{
+		const FCrisisRules& Rules = World.CrisisRules;
+		const int32 Today = CriToday(World);
+		int64 Sum = 0;
+		int32 Homes = 0;
+		FLocationId Empty;
+		TArray<FLocationId> Leaving;
+		for (int32 k = 0; k < World.Locations.Num(); ++k)
+		{
+			const FSimLocation& L = World.Locations[k];
+			if (L.Kind != ELocationKind::House) { continue; }
+			if (L.Mouths == 0) { if (!Empty.IsValid()) { Empty = L.Id; } continue; }
+			const int32 W = WorryOf(World, L.Id);
+			Sum += W; ++Homes;
+			// Qui a une terre reste : elle ne s'emporte pas.
+			if (W >= Rules.DespairFrom && L.Id != World.Domain.Home && !FindParcel(World, L.Id) && CriDraw(World, 2, L.Id.Value, (uint64)Today) < Rules.LeavePerMille) { Leaving.Add(L.Id); }
+		}
+		for (const FLocationId Id : Leaving) { FamilyLeaves(World, Id); }
+		if (Leaving.Num() > 0 || !Empty.IsValid() || Homes == 0 || Sum / Homes > Rules.ComeWorryMax || CriDraw(World, 3, 0, (uint64)Today) >= Rules.ComePerMille) { return; }
+		int32 People = 0;
+		if (FamilyArrives(World, Empty, People)) { ++World.CrisisStats.FamiliesCame; World.CrisisStats.PeopleCame += People; }
+	}
+}
+
+// =====================================================================
+//  API
+// =====================================================================
+int32 WorryFrom(const FCrisisRules& Rules, const FWorryView& V)
+{
+	// Ce qu'il voit : son coffre, le prix, les champs d'a cote.
+	const int32 Short = FMath::Clamp((V.DaysToHarvest - V.StockDays) * CriOne / FMath::Max(30, V.DaysToHarvest), 0, CriOne);
+	const int32 Bare = V.StockDays < 20 ? (20 - V.StockDays) * 10 : 0;
+	const int32 Price = FMath::Min(350, V.PriceOverPerMille * 350 / 1500);
+	const int32 Fields = FMath::Clamp((CriOne - V.FieldsPerMille) / 4, 0, 200);
+	// Un coffre vide n'effraie que si le pain est cher : le village entier achete son pain chaque semaine sans y penser.
+	int32 Seen = (Short * 450 / CriOne + Bare) * FMath::Min(CriOne, 100 + V.PriceOverPerMille) / CriOne + Price + Fields;
+	// Moins de cinq jours devant soi : personne ne vit ainsi, meme sans terre. La, le prix n'y change plus rien.
+	Seen += V.StockDays < 5 ? (5 - FMath::Max(0, V.StockDays)) * 170 : 0;
+	Seen = Seen * (CriOne - 2 * FMath::Clamp(V.Courage, -100, 100)) / CriOne;
+	const int32 Heard = FMath::Clamp(V.Rumour, 0, CriOne) * 6 / 10;
+	const int32 Total = FMath::Max(Seen, Heard) + FMath::Min(Seen, Heard) / 4;
+	return FMath::Clamp(Total, 0, Seen < 100 ? Rules.RumourCap : CriOne);
+}
+
+int32 RiotSize(TArray<int32> Thresholds)
+{
+	Thresholds.Sort();
+	int32 Up = 0;
+	while (Up < Thresholds.Num() && Thresholds[Up] <= Up) { ++Up; }   // chacun attend d'en voir assez
+	return Up;
+}
+
+bool CrisisOn(const FSimWorld& World) { return World.CrisisRules.bEnabled && LordOn(World); }
+
+int32 WorryOf(const FSimWorld& World, FLocationId Home)
+{
+	const int32 At = (int32)Home.Value - 1;
+	return World.Worry.IsValidIndex(At) ? World.Worry[At] : 0;
+}
+
+bool WithholdsGrain(const FSimWorld& World, FLocationId Home)
+{
+	const int32 At = (int32)Home.Value - 1;
+	return World.Withhold.IsValidIndex(At) && World.Withhold[At] != 0;
+}
+
+int64 LordTax(FSimWorld& World, FSimLocation& From, ETaxKind Kind, int64 Value)
+{
+	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+	if (!CrisisOn(World) || !Hall || &From == Hall || Value <= 0) { return 0; }
+	const FCountryDef& C = CountryOf(World);
+	const int32 Rate = Kind == ETaxKind::Market ? C.MarketTax : Kind == ETaxKind::Mill ? C.Mill : Kind == ETaxKind::Oven ? C.Oven : CriOne;   // l'impot et l'amende arrivent deja calcules
+	const int64 Pay = FMath::Clamp<int64>(Value * Rate / CriOne, 0, FMath::Max<int64>(0, From.Money));
+	PayMoney(From, *Hall, Pay);
+	World.CrisisStats.Taxes[(int32)Kind] += Pay;
+	return Pay;
+}
+
+bool FamilyLeaves(FSimWorld& World, FLocationId HomeId)
+{
+	TArray<FNpcId> Who;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.State.Home != HomeId) { continue; }
+		for (const FSimOffice& O : World.Offices) { if (O.Npc == R.Identity.Id) { return false; } }   // le prevot ne deserte pas
+		for (const FSimSentence& S : World.Sentences) { if (S.Npc == R.Identity.Id) { return false; } }
+		if (FindOutlaw(World, R.Identity.Id)) { return false; }
+		Who.Add(R.Identity.Id);
+	}
+	FSimLocation* Home = SimStock::Find(World, HomeId);
+	if (!Home || Who.Num() == 0) { return false; }
+	World.MoneyAway += Home->Money;                                 // leur bourse part avec eux ; le reste de la maison attend un heritier, ou la halle
+	Home->Money = 0;
+	for (const FNpcId Id : Who)
+	{
+		InterruptActivity(World, Id);
+		FNpcRecord* R = World.FindNpc(Id);
+		if (!R || !IsSimulatedNpc(*R)) { continue; }
+		HealthOnLeave(World, R->Identity.Id);
+		R->State.bPresent = false;
+		R->State.Job = FJobId();
+	}
+	SimStock::Find(World, HomeId)->Mouths = 0;
+	SumMouths(World);
+	++World.CrisisStats.FamiliesLeft;
+	World.CrisisStats.PeopleLeft += Who.Num();
+	return true;
+}
+
+void CrisisVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!CrisisOn(World)) { return; }
+	const bool bWeek = CriToday(World) % 7 == 1, bMonth = Date.DayOfMonth == 1;
+	if (!bWeek && !bMonth) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Crisis);
+	TArray<int32> Eldest;
+	CriEldest(World, Eldest);
+	if (bWeek)
+	{
+		CriWorry(World, Eldest);
+		CriForceSale(World);
+		CriRiot(World);
+	}
+	if (bMonth && Date.Month == 10) { CriHomeTax(World, Eldest); }
+	if (bMonth) { CriMoves(World, Eldest); }
+}
+
+FString DescribeCrisis(const FSimWorld& World)
+{
+	const FCrisisStats& S = World.CrisisStats;
+	int32 Levels[5] = {};
+	const FCrisisRules& Rules = World.CrisisRules;
+	for (int32 k = 0; k < World.Worry.Num(); ++k)
+	{
+		if (World.Locations[k].Kind != ELocationKind::House || World.Locations[k].Mouths == 0) { continue; }
+		const int32 W = World.Worry[k];
+		++Levels[W >= Rules.DespairFrom ? 4 : W >= Rules.AngerFrom ? 3 : W > Rules.FastFrom ? 2 : W >= Rules.BuyFrom ? 1 : 0];
+	}
+	return FString::Printf(TEXT("Taxes : marche %lld, moulin %lld, four %lld, impot %lld (dont %lld restes dus), amendes %lld ; %d vaches cachees, %d trouvees. Disette : %d foyers calmes, %d achetent d'avance, %d ne font qu'un repas, %d en colere, %d desesperent ; pire crainte %d ; %d greniers fermes, %d ventes ordonnees (%lld kg) ; %d emeutes (%lld kg pris) ; %d familles parties (%d personnes), %d venues (%d). %s %s"),
+		(long long)S.Taxes[0], (long long)S.Taxes[1], (long long)S.Taxes[2], (long long)S.Taxes[3], (long long)S.TaxOwed, (long long)S.Taxes[4], S.Hid, S.HidCaught,
+		Levels[0], Levels[1], Levels[2], Levels[3], Levels[4], S.WorstWorry, S.Hoarders, S.Forced, (long long)S.ForcedKg, World.Crisis.Riots, (long long)S.RiotKg, S.FamiliesLeft, S.PeopleLeft, S.FamiliesCame, S.PeopleCame, *S.Riot, *S.Tax);
+}
+
+bool ValidateCrisis(const FSimWorld& World, FString& OutError)
+{
+	if (World.Worry.Num() > World.Locations.Num() || World.Withhold.Num() > World.Locations.Num()) { OutError = TEXT("Disette : plus de craintes que de lieux"); return false; }
+	for (const uint16 W : World.Worry) { if (W > CriOne) { OutError = TEXT("Disette : crainte hors de 0 a 1000"); return false; } }
+	return true;
+}
+
+void SerializeCrisisBlock(FArchive& Ar, FSimWorld& World)
+{
+	Ar << World.Worry << World.Withhold;
+	Ar << World.Crisis.LastRiotDay << World.Crisis.Riots << World.Crisis.LastSize << World.Crisis.LastLeader << World.Crisis.LastTarget;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

La journée d'école, la taxe du moulin et du four à la fin du travail, et la pierre d'argent trouvée à la mine.

```diff
--- avant
+++ apres
@@ -35,4 +35,5 @@
 		case ENpcActivity::Relax: return Rules.RatesRelax;
 		case ENpcActivity::Serve: return Rules.RatesWork;
+		case ENpcActivity::School: return Rules.RatesRelax;    // phase 10C : assis, au chaud
 		case ENpcActivity::Trade: return Rules.RatesRelax;     // phase 10B : debout, mais l'on parle
 		case ENpcActivity::Carry: return Rules.RatesWork;      // porter quarante kilos est un travail
@@ -425,4 +426,12 @@
 			}
 			if (bShop) { TradePractice(World, *R, Recipe.DurationMinutes); TradeShopGain(World, Loc->Id); RestDaySeen(World, Event.Primary, A.RecipeIndex, Loc->Id); }
+			if (bShop && CrisisOn(World))                          // phase 10C : le moulin et le four sont au seigneur
+			{
+				const ETaxKind Tax = Loc->PlaceType == FName(TEXT("Mill")) ? ETaxKind::Mill : Loc->PlaceType == FName(TEXT("Bakery")) ? ETaxKind::Oven : ETaxKind::Count;
+				int64 Made = 0;
+				for (const FSimQuantity& Out : Recipe.Outputs) { Made += Tax != ETaxKind::Count ? (int64)Out.Quantity * GoingPrice(World, Out.Good) : 0; }
+				if (Made > 0) { LordTax(World, *Loc, Tax, Made); }
+				if (Loc->PlaceType == FName(TEXT("Mine"))) { MintOreFound(World, Event.Primary, Loc->Id); }
+			}
 			for (const FSimToolNeed& Tool : Recipe.Tools)      // outils uses, PAS consommes. L'outil a pu casser entre-temps : rien a user.
 			{
@@ -492,4 +501,10 @@
 	case ENpcActivity::HireWait:
 		Detail = HireAtDawn(World, Event.Primary) ? 1 : 0;
+		R = World.FindNpc(Event.Primary);
+		break;
+
+	case ENpcActivity::School:
+		SchoolLessonEnd(World, Event.Primary, (int32)((A.End - A.Arrive) / DLMinute));
+		Detail = 1;
 		R = World.FindNpc(Event.Primary);
 		break;
@@ -950,5 +965,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidatePlayers(World, OutError)) { return false; }
+	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidatePlayers(World, OutError)) { return false; }
 
 	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDebt.cpp` (modifié)

Un seigneur qui a refusé l'aumône ne prête pas non plus.

```diff
--- avant
+++ apres
@@ -415,4 +415,5 @@
 	const int64 Full = bHouse ? HomeCredit(World, Mouths) : World.Economy.ShopCredit;
 	if (!DebtsOn(World)) { return Full; }
+	if (bHouse && LordOn(World) && World.Domain.Choice == (uint8)EAlmsChoice::Refuse) { return 0; }   // phase 10C : il a ferme sa porte
 	const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
 	if (!Hall || Hall->Money <= 0) { return 0; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp` (modifié)

La halle est la bourse du seigneur. L'aumône automatique disparaît quand il décide lui-même.

```diff
--- avant
+++ apres
@@ -186,5 +186,5 @@
 int64 TotalMoney(const FSimWorld& World)
 {
-	int64 Total = World.MoneyAway;                             // phase 9C : ceux qui sont partis ont emporte leur part
+	int64 Total = World.MoneyAway + HoardedMoney(World);       // phase 9C : ceux qui sont partis ont emporte leur part ; 10C : l'argent enterre
 	for (const FNpcRecord& R : World.Population) { Total += R.State.Money; }
 	for (const FSimLocation& L : World.Locations) { Total += L.Money; }
@@ -212,4 +212,5 @@
 	int64 EcoHallEdibleKg(const FSimWorld& World)
 	{
+		if (LordOn(World)) { return DomainGrainKg(World); }         // phase 10C : l'intendant compte aussi sa grange
 		const FSimLocation* Hall = EcoHall(World);
 		int64 Kg = 0;
@@ -255,10 +256,12 @@
 		const int32 FieldKg = Parcel ? FieldGrainKg(World, *Parcel) : 0;
 		const int32 Days = Food.DaysLeft + (int32)((int64)FieldKg * 1000 / EcoDailyGrams(World, Food.Mouths));
-		if (Days < E.FoodLowDays && EcoFoundGrain(World, Home))
+		// Phase 10C : l'inquiet achete d'avance, avec son argent a lui.
+		const int32 Early = Food.Worry >= World.CrisisRules.BuyFrom ? 30 * (Food.Worry - World.CrisisRules.BuyFrom) / 700 : 0;
+		if (Days < E.FoodLowDays + Early && EcoFoundGrain(World, Home))
 		{
 			FEcoWant& W = Out.AddDefaulted_GetRef();
-			W.Quantity = (int32)((int64)EcoDailyGrams(World, Food.Mouths) * (E.FoodHighDays - Days) / 1000) + 1;
-			W.Urgency = 300 + 700 * (E.FoodLowDays - Days) / FMath::Max(1, E.FoodLowDays);
-			W.bCredit = true;
+			W.Quantity = (int32)((int64)EcoDailyGrams(World, Food.Mouths) * (E.FoodHighDays + Early - Days) / 1000) + 1;
+			W.Urgency = 300 + 700 * FMath::Max(0, E.FoodLowDays - Days) / FMath::Max(1, E.FoodLowDays);
+			W.bCredit = Days < E.FoodLowDays;
 			W.Why = TEXT("acheter du grain");
 		}
@@ -352,6 +355,7 @@
 
 	// Ce qu'un foyer peut vendre sans se mettre en danger : ce qui depasse la prochaine moisson, semences comprises.
-	int32 EcoHomeGrainSurplus(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food)
-	{
+	int32 EcoHomeGrainSurplus(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, bool bEvenWithheld = false)
+	{
+		if (!bEvenWithheld && WithholdsGrain(World, Home.Id)) { return 0; }   // phase 10C : il attend que le prix monte
 		const FSimParcel* Parcel = FindParcel(World, Home.Id);
 		if (!Parcel) { return 0; }                             // qui ne recolte pas ne revend pas son pain
@@ -360,4 +364,5 @@
 		int32 Days = DaysToNewGrain(World.Farm, World.Now);
 		if (Days < World.Farm.FirstGrainDay - World.Farm.FirstHarvestDay()) { Days += SimCalendar::DaysPerYear; }
+		if (Food.Worry >= World.CrisisRules.KeepFrom) { Days += World.CrisisRules.KeepDays * (Food.Worry - World.CrisisRules.KeepFrom) / 500; }   // phase 10C
 		const int64 Need = (int64)EcoDailyGrams(World, Food.Mouths) * (Days + World.Economy.HomeSafetyDays) / 1000;
 		const int64 Have = (int64)Food.TotalFreeKg + FieldGrainKg(World, *Parcel);
@@ -654,4 +659,5 @@
 
 void HomeWants(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, FSimWants& Out) { EcoHomeWants(World, Home, Food, Out); }
+int32 HomeGrainSurplus(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, bool bEvenWithheld) { return EcoHomeGrainSurplus(World, Home, Food, bEvenWithheld); }
 void ShopWants(const FSimWorld& World, const FSimLocation& Shop, FSimWants& Out) { if (const FSimJobCatalogDef* Job = EcoShopJob(World, Shop)) { EcoShopWants(World, Shop, *Job, Out); } }
 bool HomeHasCart(const FSimWorld& World, const FSimLocation& Home) { return EcoHasCart(World, Home); }
@@ -742,7 +748,10 @@
 {
 	const FEconomyRules& E = World.Economy;
-	if (Food.Mouths == 0 || Food.DaysLeft >= E.FoodLowDays || GrainPlenty(World) < E.AlmsFromPerMille) { return 0; }
+	if (Food.Mouths == 0 || Food.DaysLeft >= E.FoodLowDays || E.AlmsFromPerMille == MAX_int32) { return 0; }
+	// Phase 10C : le seigneur decide. Avant, la halle donnait toute seule des qu'elle avait de quoi.
+	if (LordOn(World) ? World.Domain.Choice != (uint8)EAlmsChoice::Give : GrainPlenty(World) < E.AlmsFromPerMille) { return 0; }
 	const int64 Price = EcoSellPrice(World, HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]));
-	if (Home.Money >= E.CookBatchKg * Price || Home.Money + CreditLeft(World, Home, Food.Mouths) >= E.CookBatchKg * Price) { return 0; }   // il peut encore payer, ou s'endetter
+	if (Home.Money >= E.CookBatchKg * Price) { return 0; }                    // il peut encore payer
+	if (!LordOn(World) && Home.Money + CreditLeft(World, Home, Food.Mouths) >= E.CookBatchKg * Price) { return 0; }   // ou s'endetter. Un seigneur qui donne n'exige pas d'abord qu'on se ruine
 	return FMath::Max<int32>(E.CookBatchKg, (int32)((int64)EcoDailyGrams(World, Food.Mouths) * E.FoodLowDays / 1000));
 }
@@ -754,5 +763,5 @@
 	{
 		const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
-		return Food.DaysLeft < DaysToNewGrain(World.Farm, World.Now) && GoingPrice(World, Wheat) * EcoOne > World.Eco.BasePrice[Wheat.Value] * World.MarketLevel * 17 / 10;
+		return Food.DaysLeft < DaysToNewGrain(World.Farm, World.Now) && Food.Worry > World.CrisisRules.FastFrom ? true : Food.DaysLeft < DaysToNewGrain(World.Farm, World.Now) && GoingPrice(World, Wheat) * EcoOne > World.Eco.BasePrice[Wheat.Value] * World.MarketLevel * 17 / 10;
 	}
 	return GrainPlenty(World) < EcoOne && Food.DaysLeft < DaysToNewGrain(World.Farm, World.Now);
@@ -877,4 +886,5 @@
 	FHomeFood F;
 	F.Mouths = FMath::Max<int32>(1, Home.Mouths);
+	F.Worry = WorryOf(World, Home.Id);
 	int32 Grain[(int32)ECrop::Count] = {};
 	const TArray<int8>& Role = World.Eco.FoodRole;
@@ -1068,4 +1078,5 @@
 				Room -= Given * 1000;
 				World.LastErrandAlmsKg += Given;
+				World.LordStats.AlmsKg += Given;
 			}
 			Grams = LoadG - Room;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

Le champart attend au bord du champ au lieu d'arriver tout seul. L'ordre de la nuit change.

```diff
--- avant
+++ apres
@@ -637,5 +637,5 @@
 			// La gerbe du seigneur : le champart part a sa grange (la halle) le jour meme. Ses gens viennent la prendre au champ.
 			const int32 Rent = (Cut - Wage) * World.Tenure.RentPerMille / FarmOne;
-			if (FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall)) { SimStock::Produce(World, *Hall, World.Eco.Crop[(int32)S.Crop], Rent); }
+			LordRent(World, World.Eco.Crop[(int32)S.Crop], Rent);     // phase 10C : elle attend au champ qu'on la porte
 			Stats.RentKg += Rent;
 			if (S.SheafKg > 0 && S.SheafCrop != S.Crop) { S.SheafKg = 0; }          // de vieilles gerbes d'un autre grain : les souris les ont eues
@@ -792,5 +792,5 @@
 			{
 				for (int32 c = 1; c < (int32)ECrop::Count; ++c) { All += SimStock::Count(L, World.Eco.Crop[c]); }
-				const bool bHall = L.Id == World.Eco.Hall;
+				const bool bHall = IsDomainPlace(World, L.Id);
 				Old = FMath::Max<int64>(0, All - (int64)(bHall ? World.MouthsTotal : L.Mouths) * World.Economy.FoodGramsPerDay * (bHall ? World.Market.OldGrainHallDays : DaysToNewGrain(World.Farm, World.Now) + World.Market.OldGrainDays) / 1000);
 			}
@@ -803,4 +803,5 @@
 		}
 	}
+	LordVillageDay(World);                                     // phase 10C : le champart rentre, il vend, il decide
 	ExecuteTownDues(World);
 	if (Date.DayOfMonth == 1) { JoinKin(World); }
@@ -819,4 +820,7 @@
 	MarketVillageDay(World);                                   // phase 10B : ce que chacun a a vendre, et a quel prix
 	DebtVillageDay(World, Date);                               // phase 10B : rendre, demander, juger
+	CrisisVillageDay(World, Date);                             // phase 10C : la peur, l'impot, l'emeute, les departs
+	MintVillageDay(World, Date);                               // phase 10C : la monnaie, les tresors
+	SchoolVillageDay(World, Date);                             // phase 10C : l'ecole
 	OutlawVillageDay(World);                                   // phase 9C : haro, camps
 	ConflictVillageDay(World);                                 // phase 9 : le premier du mois, envies et griefs
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFire.cpp` (modifié)

Même défaut, même correction : ceux qui dorment dans une maison en feu sont vraiment dedans.

```diff
--- avant
+++ apres
@@ -86,5 +86,5 @@
 			for (const FNpcRecord& R : World.Population)
 			{
-				if (IsSimulatedNpc(R) && IsSharingPlace(R, Home, World.Now) && R.State.Activity.Arrive <= World.Now) { Inside.Add(R.Identity.Id); }
+				if (IsInPlace(R, Home, World.Now)) { Inside.Add(R.Identity.Id); }
 			}
 			for (const FNpcId Id : Inside)
@@ -144,5 +144,5 @@
 bool IsHouseEmpty(const FSimWorld& World, FLocationId Home)
 {
-	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && IsSharingPlace(R, Home, World.Now) && R.State.Activity.Arrive <= World.Now) { return false; } }
+	for (const FNpcRecord& R : World.Population) { if (IsInPlace(R, Home, World.Now)) { return false; } }
 	return true;
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHealth.cpp` (modifié)

**Défaut corrigé.** Celui qui quitte le village emporte sa maladie. Il restait dans le registre des malades.

```diff
--- avant
+++ apres
@@ -301,8 +301,13 @@
 }
 
-void HealthOnDeath(FSimWorld& World, FNpcId Id)
+void HealthOnLeave(FSimWorld& World, FNpcId Id)
 {
 	const int32 At = HeaIndex(World, Id);
 	if (At != INDEX_NONE) { World.Illnesses.RemoveAt(At); }
+}
+
+void HealthOnDeath(FSimWorld& World, FNpcId Id)
+{
+	HealthOnLeave(World, Id);
 	World.Immunities.RemoveAll([Id](const FSimImmunity& I) { return I.Npc == Id; });
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHire.cpp` (modifié)

La famille du seigneur ne se loue pas à la journée.

```diff
--- avant
+++ apres
@@ -319,5 +319,5 @@
 		if (!Home || Home->Money > Wage * Rules.SeekBelowDays) { continue; }
 		const FSimJobDef* Job = FindJob(World, R.State.Job);
-		if ((Job && Job->bTownPaid) || FindHire(World, R.Identity.Id) || FindHeld(World, R.Identity.Id) || FindOutlaw(World, R.Identity.Id) || IsBedridden(World, R.Identity.Id)) { continue; }
+		if ((Job && Job->bTownPaid) || IsNoble(World, R) || FindHire(World, R.Identity.Id) || FindHeld(World, R.Identity.Id) || FindOutlaw(World, R.Identity.Id) || IsBedridden(World, R.Identity.Id)) { continue; }
 		int64 Otherwise = Wage * Rules.IdlePerMille / HirOne;
 		const bool bCraft = Job && !Job->bWorksLand && !Job->bLabourer;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimLord.cpp` (nouveau fichier)

Porter le champart, vendre ce qui dépasse la réserve, tenir maison, faire des chantiers, et décider chaque semaine d'après ce que le prévôt rapporte.

```diff
--- avant
+++ apres
@@ -0,0 +1,353 @@
+#include "Sim/SimLord.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimCraft.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimWeather.h"
+#include "Random/SimSeed.h"
+
+// Phase 10C : le seigneur. Noms prefixes "Lrd".
+namespace
+{
+	constexpr int32 LrdOne = 1000;
+	int32 LrdToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 LrdDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Lord), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, Max);
+	}
+
+	FLocationId LrdAddPlace(FSimWorld& World, const TCHAR* Type, FIntVector Position)
+	{
+		FSimLocation& L = World.Locations.AddDefaulted_GetRef();       // A LA FIN : l'Id d'un lieu est sa position
+		L.Id.Value = (uint32)World.Locations.Num();
+		L.Kind = ELocationKind::Workplace;
+		L.PositionMeters = Position;
+		L.PlaceType = FName(Type);
+		L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(L.PlaceType) : FPlaceTypeIndex();
+		return L.Id;
+	}
+
+	// L'aine des adultes de la maison ; a defaut l'aine tout court.
+	FNpcId LrdHeadOf(const FSimWorld& World, FLocationId Home)
+	{
+		const FNpcRecord* Best = nullptr;
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (IsSimulatedNpc(R) && R.State.Home == Home && R.GetAgeYears(World.Now) >= 16 && (!Best || R.Identity.BirthTime < Best->Identity.BirthTime)) { Best = &R; }
+		}
+		return Best ? Best->Identity.Id : FNpcId();
+	}
+
+	// Plus personne au donjon : un heritier du dernier seigneur, sinon le prevot, sinon l'aine du village.
+	void LrdSucceed(FSimWorld& World)
+	{
+		FSimLord& D = World.Domain;
+		TArray<FNpcId> Heirs;
+		TArray<int32> Weights;
+		HeirsOf(World, D.Head, Heirs, Weights);
+		const FNpcRecord* Next = nullptr;
+		for (const FNpcId Id : Heirs)
+		{
+			const FNpcRecord* R = World.FindNpc(Id);
+			if (R && IsSimulatedNpc(*R) && R->GetAgeYears(World.Now) >= 16 && R->State.Home.IsValid()) { Next = R; break; }
+		}
+		if (!Next)
+		{
+			const FNpcRecord* P = World.FindNpc(FindOffice(World, EOffice::Provost));
+			if (P && IsSimulatedNpc(*P)) { Next = P; }
+		}
+		if (!Next)
+		{
+			for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home.IsValid() && R.GetAgeYears(World.Now) >= 20 && (!Next || R.Identity.BirthTime < Next->Identity.BirthTime)) { Next = &R; } }
+		}
+		if (!Next) { return; }
+		D.Home = Next->State.Home;
+		D.Head = Next->Identity.Id;
+		D.SinceDay = LrdToday(World);
+		++World.LordStats.Successions;
+	}
+
+	// Ses gens rentrent les gerbes. Ce qui attend encore prend la pluie.
+	void LrdCarry(FSimWorld& World)
+	{
+		FSimLocation* Cart = SimStock::Find(World, World.Domain.Cart);
+		FSimLocation* Barn = SimStock::Find(World, World.Domain.Barn);
+		if (!Cart || !Barn || Cart->Stock.Num() == 0) { return; }
+		const FLordRules& Rules = World.Lord;
+		int32 Carters = Rules.ServantCarts;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
+			Carters += Job && Job->PlaceType == FName(TEXT("Stable")) ? 1 : 0;
+		}
+		int32 Room = Carters * Rules.CartTrips * Rules.CartKg;
+		const int32 Rain = World.Weather.IsValid() ? World.Weather->DayAt(World.Now / SimTime::Day).RainMm : 0;
+		for (int32 c = 1; c < (int32)ECrop::Count; ++c)
+		{
+			const FGoodIndex Good = World.Eco.Crop[c];
+			if (Rain >= Rules.WetFromMm)
+			{
+				const int32 Wet = (int32)((int64)SimStock::Count(*Cart, Good) * FMath::Min(LrdOne, Rain * Rules.WetLossPerMm) / LrdOne);
+				if (Wet > 0) { World.LordStats.WetKg += SimStock::Destroy(World, *Cart, Good, Wet); }
+			}
+			const int32 Moved = SimStock::Move(World, *Cart, *Barn, Good, Room);
+			Room -= Moved;
+			World.LordStats.CarriedKg += Moved;
+		}
+	}
+
+	int64 LrdLandlessKg(const FSimWorld& World, int32 Days) { return (int64)World.MouthsWithoutLand * World.Economy.FoodGramsPerDay * Days / 1000; }
+
+	int32 LrdReserveDays(const FSimWorld& World)
+	{
+		const FNpcRecord* H = World.FindNpc(World.Domain.Head);
+		if (!H) { return World.Lord.ReserveDays; }
+		// Le prudent garde, l'ambitieux vend.
+		const int32 Trait = PersonalityAt(World, *H, EPersonalityAxis::Discipline) - PersonalityAt(World, *H, EPersonalityAxis::Ambition);
+		return FMath::Max(World.Lord.OnSaleDays, World.Lord.ReserveDays + FMath::Clamp(Trait * World.Lord.ReserveSpread / 100, -World.Lord.ReserveSpread, World.Lord.ReserveSpread));
+	}
+
+	// La halle est l'etal du seigneur : trois semaines pour ceux qui n'ont pas de terre, et tout ce qui depasse sa reserve.
+	void LrdSell(FSimWorld& World)
+	{
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		FSimLocation* Barn = SimStock::Find(World, World.Domain.Barn);
+		if (!Hall || !Barn) { return; }
+		int64 InHall = 0, InBarn = 0;
+		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { InHall += SimStock::Count(*Hall, World.Eco.Crop[c]); InBarn += SimStock::Count(*Barn, World.Eco.Crop[c]); }
+		const int64 Want = FMath::Max(LrdLandlessKg(World, World.Lord.OnSaleDays), InHall + InBarn - LrdLandlessKg(World, LrdReserveDays(World)));
+		// Une petite marge : on ne deplace pas trois sacs chaque nuit.
+		const int64 Gap = Want - InHall;
+		if (FMath::Abs(Gap) < 100) { return; }
+		FSimLocation& From = Gap > 0 ? *Barn : *Hall;
+		FSimLocation& To = Gap > 0 ? *Hall : *Barn;
+		const int64 Total = FMath::Max<int64>(1, Gap > 0 ? InBarn : InHall);
+		const int64 Kg = FMath::Min<int64>(FMath::Abs(Gap), Total);
+		for (int32 c = 1; c < (int32)ECrop::Count; ++c)
+		{
+			const FGoodIndex Good = World.Eco.Crop[c];
+			SimStock::Move(World, From, To, Good, (int32)(SimStock::Count(From, Good) * Kg / Total));
+		}
+	}
+
+	void LrdTable(FSimWorld& World)
+	{
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		FSimLocation* Home = SimStock::Find(World, World.Domain.Home);
+		const FNpcRecord* H = World.FindNpc(World.Domain.Head);
+		if (!Hall || !Home || !H || Home->Mouths == 0) { return; }
+		// Le depensier vit mieux que l'avare.
+		const int32 Style = LrdOne + 5 * (50 - ValueAt(World, *H, ESimValue::Money));
+		const int64 Want = (int64)Home->Mouths * World.Lord.TableDays * World.Economy.TownWagePerDay * World.MarketLevel / LrdOne * World.Lord.TablePerMille / LrdOne * Style / LrdOne;
+		const int64 Paid = FMath::Clamp<int64>(Want - Home->Money, 0, FMath::Max<int64>(0, Hall->Money) * World.Lord.TableMaxPerMille / LrdOne);
+		if (Paid > 0) { PayMoney(*Hall, *Home, Paid); World.LordStats.TableMoney += Paid; }
+	}
+
+	// Une tour a refaire, un pont, une grange : des journees payees au salaire ordinaire, d'abord a ceux qui n'ont pas de terre.
+	void LrdWorks(FSimWorld& World)
+	{
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		const FNpcRecord* H = World.FindNpc(World.Domain.Head);
+		if (!Hall || !H) { return; }
+		const FLordRules& Rules = World.Lord;
+		const int32 Money = FMath::Clamp(ValueAt(World, *H, ESimValue::Money), 0, 100);
+		const int64 Day = FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * World.MarketLevel / LrdOne);
+		int32 Paid = 0;
+		TArray<int32> Hands[2];
+		Hands[0].SetNumZeroed(World.Locations.Num());
+		Hands[1].SetNumZeroed(World.Locations.Num());
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 At = (int32)R.State.Home.Value - 1;
+			if (!IsSimulatedNpc(R) || !World.Locations.IsValidIndex(At) || IsNoble(World, R)) { continue; }
+			const FSimJobDef* Job = FindJob(World, R.State.Job);
+			Paid += Job && Job->bTownPaid ? 1 : 0;
+			const int32 Age = R.GetAgeYears(World.Now);
+			if (Age < 16 || Age > 60 || (Job && Job->bTownPaid) || IsBedridden(World, R.Identity.Id)) { continue; }
+			++Hands[FindParcel(World, R.State.Home) ? 1 : 0][At];
+		}
+		const int64 Keep = (int64)FMath::Max(4, Paid) * 30 * Day * Rules.KeepMonths * (Money < 50 ? 333 + 667 * Money / 50 : 1000 + 2000 * (Money - 50) / 50) / LrdOne;
+		int64 Budget = FMath::Max<int64>(0, Hall->Money - Keep) * Rules.WorksPerMille / LrdOne;
+		for (const TArray<int32>& Who : Hands)
+		{
+			int64 Total = 0;
+			for (const int32 N : Who) { Total += N; }
+			if (Total == 0 || Budget < Total) { continue; }
+			const int64 Each = FMath::Min<int64>(Budget / Total, Day * Rules.WorksDays);
+			for (int32 k = 0; k < Who.Num(); ++k)
+			{
+				if (Who[k] > 0) { PayMoney(*Hall, World.Locations[k], Each * Who[k]); Budget -= Each * Who[k]; World.LordStats.WorksMoney += Each * Who[k]; }
+			}
+		}
+	}
+
+	void LrdDecide(FSimWorld& World)
+	{
+		FSimLord& D = World.Domain;
+		const FNpcRecord* H = World.FindNpc(D.Head);
+		if (!H) { D.Choice = (uint8)EAlmsChoice::Give; return; }        // personne : l'intendant fait comme avant
+		const int32 Today = LrdToday(World);
+
+		// Un porte-parole par maison, en un seul parcours : l'aine.
+		TArray<int32> Eldest;
+		Eldest.Init(INDEX_NONE, World.Locations.Num());
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			const int32 At = (int32)R.State.Home.Value - 1;
+			if (!IsSimulatedNpc(R) || !Eldest.IsValidIndex(At)) { continue; }
+			if (Eldest[At] == INDEX_NONE || R.Identity.BirthTime < World.Population[Eldest[At]].Identity.BirthTime) { Eldest[At] = i; }
+		}
+		TArray<FNpcId> Poor;
+		int32 Homes = 0, Asked = 0;
+		int64 Opinion = 0;
+		const int64 Batch = (int64)World.Economy.CookBatchKg * GoingPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]);
+		for (const FSimLocation& L : World.Locations)
+		{
+			if (L.Kind != ELocationKind::House || L.Mouths == 0 || L.Id == D.Home) { continue; }
+			++Homes;
+			const int32 E = Eldest[(int32)L.Id.Value - 1];
+			if (E != INDEX_NONE && (L.Id.Value + (uint32)Today / 7) % 8 == 0) { Opinion += GetOpinion(World, World.Population[E].Identity.Id, D.Head, World.Now); ++Asked; }
+			if (L.Money >= Batch || CountHomeFood(World, L).DaysLeft >= World.Economy.FoodLowDays) { continue; }
+			if (E != INDEX_NONE) { Poor.Add(World.Population[E].Identity.Id); }
+		}
+		D.Needy = Poor.Num();
+		// Il ne compte pas lui-meme : son prevot lui rapporte, et un prevot peu honnete flatte.
+		int32 Bias = 0;
+		if (const FNpcRecord* P = World.FindNpc(FindOffice(World, EOffice::Provost)))
+		{
+			Bias = LrdDraw(World, 1, P->Identity.Id.Value, (uint64)Today, World.Lord.ReportBias) - World.Lord.ReportBias / 2 + FMath::Min(0, PersonalityAt(World, *P, EPersonalityAxis::Honesty)) * World.Lord.ReportBias / 200;
+		}
+		D.Reported = FMath::Max(0, D.Needy * (LrdOne + Bias) / LrdOne);
+		if (D.Reported == 0) { D.Choice = (uint8)EAlmsChoice::None; D.Give = D.Keep = 0; ++World.LordStats.Weeks[0]; return; }
+
+		FAlmsView V;
+		V.Money = ValueAt(World, *H, ESimValue::Money);
+		V.Faith = ValueAt(World, *H, ESimValue::Faith);
+		V.Loyalty = PersonalityAt(World, *H, EPersonalityAxis::Loyalty);
+		V.Courage = PersonalityAt(World, *H, EPersonalityAxis::Courage);
+		V.NeedyPerMille = D.Reported * LrdOne / FMath::Max(1, Homes);
+		V.PeopleOpinion = Asked > 0 ? (int32)(Opinion / Asked) : 0;
+		V.MissingPerMille = (int32)FMath::Clamp<int64>(LrdOne - DomainGrainKg(World) * LrdOne / FMath::Max<int64>(1, LrdLandlessKg(World, LrdReserveDays(World))), 0, LrdOne);
+		const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
+		V.PriceOverPerMille = (int32)FMath::Clamp<int64>((int64)GoingPrice(World, Wheat) * 1000000 / FMath::Max<int64>(1, World.Eco.BasePrice[Wheat.Value] * World.MarketLevel) - LrdOne, 0, 2000);
+		const EAlmsChoice Choice = ChooseAlms(World.Lord, V, D.Give, D.Keep);
+		D.Choice = (uint8)Choice;
+		++World.LordStats.Weeks[(int32)Choice];
+
+		// Le village en parle : ceux qui attendaient l'ont vu.
+		const bool bNews = Choice != (EAlmsChoice)D.ToldChoice || Today - D.ToldDay >= World.Lord.TellDays;
+		if (!bNews || (Choice != EAlmsChoice::Give && Choice != EAlmsChoice::Refuse)) { return; }
+		D.ToldChoice = D.Choice;
+		D.ToldDay = Today;
+		for (const FNpcId Id : Poor) { WitnessFact(World, Id, Choice == EAlmsChoice::Give ? EFactType::LordGave : EFactType::LordRefused, D.Head, 0); }
+		if (Choice == EAlmsChoice::Refuse || World.LordStats.Story.IsEmpty())
+		{
+			World.LordStats.Story = FString::Printf(TEXT("%u, jour %d : son prevot lui rapporte %d foyers dans le besoin (il y en a %d sur %d). Donner %d, garder %d : %s."),
+				D.Head.Value, Today, D.Reported, D.Needy, Homes, D.Give, D.Keep, AlmsChoiceName(Choice));
+		}
+	}
+}
+
+const TCHAR* AlmsChoiceName(EAlmsChoice Choice)
+{
+	static const TCHAR* Names[(int32)EAlmsChoice::Count] = { TEXT("rien a decider"), TEXT("il donne"), TEXT("il vend moins cher"), TEXT("il prete"), TEXT("il refuse") };
+	return Names[(int32)Choice < (int32)EAlmsChoice::Count ? (int32)Choice : 0];
+}
+
+EAlmsChoice ChooseAlms(const FLordRules& Rules, const FAlmsView& V, int32& OutGive, int32& OutKeep)
+{
+	// Donner = Generosite + Foi + PeurEmeute + OpinionDuPeuple
+	const int32 Fear = FMath::Min(400, V.NeedyPerMille) * (100 - V.Courage) / 100;
+	OutGive = FMath::Max(0, 50 - V.Money) * 4 + V.Loyalty + FMath::Max(0, V.Faith) * 3 + Fear + V.PeopleOpinion;
+	// Garder = Avarice + ReserveManquante + GainAttendu
+	OutKeep = FMath::Max(0, V.Money - 50) * 6 + V.MissingPerMille * 3 / 10 + FMath::Min(1000, V.PriceOverPerMille) * V.Money / 250;
+	const int32 Lean = OutGive - OutKeep;
+	return Lean >= Rules.GiveFrom ? EAlmsChoice::Give : Lean >= Rules.CheapFrom ? EAlmsChoice::Cheap : Lean >= Rules.LendFrom ? EAlmsChoice::Lend : EAlmsChoice::Refuse;
+}
+
+bool LordOn(const FSimWorld& World) { return World.Lord.bEnabled && World.Domain.Barn.IsValid() && MarketOn(World); }
+bool IsNoble(const FSimWorld& World, const FNpcRecord& Record) { return World.Domain.Home.IsValid() && Record.State.Home == World.Domain.Home; }
+bool IsDomainPlace(const FSimWorld& World, FLocationId Place) { return Place.IsValid() && (Place == World.Eco.Hall || Place == World.Domain.Barn || Place == World.Domain.Cart); }
+
+void EnsureLord(FSimWorld& World, FLocationId NobleHome)
+{
+	const bool bWanted = World.Lord.bEnabled && World.Market.bEnabled && World.Market.bStalls && CraftOn(World) && World.Catalog.IsValid();
+	if (!bWanted || World.Domain.Barn.IsValid()) { return; }
+	const FSimLocation* Hall = World.Locations.FindByPredicate([](const FSimLocation& L) { return L.PlaceType == FName(TEXT("Market")); });
+	if (!Hall) { return; }
+	const FIntVector At = Hall->PositionMeters;
+	World.Domain.Barn = LrdAddPlace(World, TEXT("LordBarn"), At + FIntVector(0, -40, 0));
+	World.Domain.Cart = LrdAddPlace(World, TEXT("LordCart"), At + FIntVector(20, -40, 0));
+	World.Domain.SinceDay = LrdToday(World);
+	World.Domain.Home = NobleHome;
+	World.Domain.Head = LrdHeadOf(World, NobleHome);
+	if (!World.Domain.Head.IsValid()) { LrdSucceed(World); World.LordStats.Successions = 0; }   // ancienne sauvegarde : le village se choisit un seigneur
+}
+
+void LordRent(FSimWorld& World, FGoodIndex Crop, int32 Kg)
+{
+	FSimLocation* To = SimStock::Find(World, LordOn(World) ? World.Domain.Cart : World.Eco.Hall);
+	if (To) { SimStock::Produce(World, *To, Crop, Kg); }
+}
+
+int64 DomainGrainKg(const FSimWorld& World)
+{
+	int64 Kg = 0;
+	for (const FLocationId Id : { World.Eco.Hall, World.Domain.Barn, World.Domain.Cart })
+	{
+		const FSimLocation* L = FindLocation(World, Id);
+		for (int32 c = 1; L && c < (int32)ECrop::Count; ++c) { Kg += SimStock::Count(*L, World.Eco.Crop[c]); }
+	}
+	return Kg;
+}
+
+void LordVillageDay(FSimWorld& World)
+{
+	if (!LordOn(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Lord);
+	FSimLord& D = World.Domain;
+	const FNpcRecord* H = World.FindNpc(D.Head);
+	if (!H || !IsSimulatedNpc(*H) || H->State.Home != D.Home)
+	{
+		const FNpcId Next = LrdHeadOf(World, D.Home);
+		if (Next.IsValid()) { D.Head = Next; D.SinceDay = LrdToday(World); }
+		else { LrdSucceed(World); }
+	}
+	LrdCarry(World);
+	LrdSell(World);
+	if (SimCalendar::ToDate(World.Now).DayOfMonth == 2) { LrdWorks(World); }
+	if (LrdToday(World) % 7 != 0) { return; }
+	LrdTable(World);
+	LrdDecide(World);
+}
+
+FArchive& operator<<(FArchive& Ar, FSimLord& L)
+{
+	return Ar << L.Home << L.Barn << L.Cart << L.Head << L.SinceDay << L.ToldDay << L.Give << L.Keep << L.Reported << L.Needy << L.Choice << L.ToldChoice;
+}
+
+bool ValidateLord(const FSimWorld& World, FString& OutError)
+{
+	const FSimLord& D = World.Domain;
+	if (!D.Barn.IsValid()) { return true; }
+	if (!FindLocation(World, D.Barn) || !FindLocation(World, D.Cart) || !FindLocation(World, D.Home)) { OutError = TEXT("Domaine : lieu inconnu"); return false; }
+	if (D.Choice >= (uint8)EAlmsChoice::Count) { OutError = TEXT("Domaine : choix inconnu"); return false; }
+	return true;
+}
+
+FString DescribeLord(const FSimWorld& World)
+{
+	const FSimLord& D = World.Domain;
+	if (!D.Barn.IsValid()) { return TEXT("Seigneur : aucun"); }
+	const FLordStats& S = World.LordStats;
+	const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
+	const FSimLocation* Home = FindLocation(World, D.Home);
+	return FString::Printf(TEXT("Seigneur %u, maison %u (%d personnes, bourse %lld) ; domaine %lld deniers, %lld kg de grain. Semaines : rien %lld, donne %lld, vend moins cher %lld, prete %lld, refuse %lld ; aumone %lld kg ; champart porte %lld kg, mouille %lld kg ; train de vie %lld, chantiers %lld ; successions %d. %s"),
+		D.Head.Value, D.Home.Value, Home ? Home->Mouths : 0, Home ? Home->Money : 0, Hall ? Hall->Money : 0, DomainGrainKg(World),
+		S.Weeks[0], S.Weeks[1], S.Weeks[2], S.Weeks[3], S.Weeks[4], S.AlmsKg, S.CarriedKg, S.WetKg, S.TableMoney, S.WorksMoney, S.Successions, *S.Story);
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMarket.cpp` (modifié)

La taxe du marché, le grain retenu, et le niveau des prix qui suit la monnaie.

```diff
--- avant
+++ apres
@@ -54,9 +54,12 @@
 			Abundance = (int64)Stock * MktOne / MktHorizon(World, P);
 			// L'inquiet voit la penurie, l'optimiste non.
-			const int32 Bias = FMath::Clamp(MktTrait(World, MktHead(World, P.Place), EPersonalityAxis::Courage) * Rules.CharacterBias / 100, -Rules.CharacterBias, Rules.CharacterBias);
+			const FNpcRecord* Head = MktHead(World, P.Place);
+			int32 Bias = FMath::Clamp(MktTrait(World, Head, EPersonalityAxis::Courage) * Rules.CharacterBias / 100, -Rules.CharacterBias, Rules.CharacterBias);
+			if (Head && LordOn(World)) { Bias = Bias * (1000 - 6 * LettersOf(World, Head->Identity.Id)) / 1000; }   // phase 10C : qui sait compter se trompe moins
 			Abundance = Abundance * (MktOne + Bias) / MktOne;
 		}
 		Abundance = FMath::Clamp<int64>(Abundance, Rules.AbundanceMin, Rules.AbundanceMax);
 		P.Price = (int32)FMath::Max<int64>(1, MktBase(World, P.Good) * (1000000 / Abundance) / MktOne * P.Adjust / MktOne);
+		if (World.Domain.Choice == (uint8)EAlmsChoice::Cheap && P.Place == World.Eco.Hall && World.Eco.CropOf(P.Good) != ECrop::None) { P.Price = FMath::Max(1, P.Price * World.Lord.CheapPerMille / MktOne); }   // phase 10C
 	}
 
@@ -72,5 +75,6 @@
 	{
 		// Le patient et le colerique cedent peu, le presse beaucoup.
-		return FMath::Clamp(330 + Need * 3 / 10 - MktTrait(World, R, EPersonalityAxis::Discipline) - FMath::Max(0, MktTrait(World, R, EPersonalityAxis::Aggressiveness)) / 2, 250, 600);
+		const int32 Letters = R && LordOn(World) ? LettersOf(World, R->Identity.Id) / 2 : 0;   // phase 10C : il marchande mieux
+		return FMath::Clamp(330 - Letters + Need * 3 / 10 - MktTrait(World, R, EPersonalityAxis::Discipline) - FMath::Max(0, MktTrait(World, R, EPersonalityAxis::Aggressiveness)) / 2, 250, 600);
 	}
 
@@ -323,4 +327,5 @@
 		Q += Q > 0 ? Short : 0;
 		PayMoney(To, *From, Q * Unit);
+		if (Spot.Stall != INDEX_NONE) { LordTax(World, *From, ETaxKind::Market, Q * Unit); }   // phase 10C : la place est au seigneur
 		P.Sold = (uint16)FMath::Min<int32>(MAX_uint16, P.Sold + Q);
 		if (Spot.Stall == INDEX_NONE) { P.Offer = FMath::Max(0, P.Offer - Q); ++Stats.AtDoor; } else { ++Stats.AtMarket; }
@@ -757,5 +762,12 @@
 		const FEconomyRules& E = World.Economy;
 		const int64 Normal = FMath::Max<int64>(1, (int64)(E.StartPursePerMouth + E.StartHallPerMouth) * World.MouthsTotal);
-		World.MarketLevel = (int32)FMath::Clamp<int64>((TotalMoney(World) - World.MoneyAway) * MktOne / Normal, Rules.LevelMin, Rules.LevelMax);
+		const int32 Level = (int32)FMath::Clamp<int64>((TotalMoney(World) - World.MoneyAway - HoardedMoney(World)) * MktOne / Normal, Rules.LevelMin, Rules.LevelMax);
+		// Phase 10C : les gens mettent du temps a s'y faire. Une fois l'an, et de peu.
+		if (!LordOn(World) || bFirst) { World.MarketLevel = Level; }
+		else if (Today % SimCalendar::DaysPerYear < 7)
+		{
+			const int32 Step = FMath::Max(1, World.MarketLevel * World.MintRules.LevelStepYear / MktOne);
+			World.MarketLevel = FMath::Clamp(Level, World.MarketLevel - Step, World.MarketLevel + Step);
+		}
 	}
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp` (modifié)

Les noms des nouvelles activités.

```diff
--- avant
+++ apres
@@ -380,5 +380,5 @@
 	static const TCHAR* Names[] = { TEXT("Atelier"), TEXT("Champ"), TEXT("Aider"), TEXT("Cuisiner"), TEXT("Porter"), TEXT("Dormir"),
 		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir"), TEXT("Cimetiere"), TEXT("Boire"), TEXT("Dispute"),
-		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir") };
+		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EActivityOption::Count, "un nom par option");
 	return (int32)Option < (int32)EActivityOption::Count ? Names[(int32)Option] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimOutlaw.cpp` (modifié)

Le banni qui part appelle `HealthOnLeave`.

```diff
--- avant
+++ apres
@@ -1,4 +1,5 @@
 #include "Sim/SimOutlaw.h"
 #include "Sim/SimWorld.h"
+#include "Sim/SimHealth.h"
 #include "Sim/SimCalendar.h"
 #include "Sim/SimConflict.h"
@@ -104,4 +105,5 @@
 		R = World.FindNpc(Npc);
 		if (FSimLocation* Home = SimStock::Find(World, R->State.Home)) { Home->Mouths = Home->Mouths > 0 ? Home->Mouths - 1 : 0; }
+		HealthOnLeave(World, R->Identity.Id);
 		R->State.bPresent = false;
 		R->State.Job = FJobId();
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlaces.cpp` (modifié)

La famille du seigneur ne reçoit pas de place dans un atelier.

```diff
--- avant
+++ apres
@@ -482,5 +482,5 @@
 	{
 		// Phase 9C : on n'embauche ni un banni, ni un absent.
-		if (!Record.State.bAlive || !Record.State.bPresent || Record.State.Job.IsValid() || Record.Identity.Kind != ENpcKind::Npc || FindOutlaw(World, Record.Identity.Id))
+		if (!Record.State.bAlive || !Record.State.bPresent || Record.State.Job.IsValid() || Record.Identity.Kind != ENpcKind::Npc || FindOutlaw(World, Record.Identity.Id) || IsNoble(World, Record))
 		{
 			continue;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTalk.cpp` (modifié)

Ce que pèsent les nouveaux faits, et ce que le maître transmet.

```diff
--- avant
+++ apres
@@ -60,4 +60,8 @@
 		{ TEXT("cherche du travail"),         0,    0,  300,    60, ESimValue::Count,  false, false, false },
 		{ TEXT("cherche des bras"),           0,    0,  300,    60, ESimValue::Count,  false, false, false },
+		{ TEXT("a nourri les pauvres"),      15,    0,  700,  1095, ESimValue::Count,  false, false, false },
+		{ TEXT("a refuse du pain aux pauvres"), -25, 100, 900, 1825, ESimValue::Count, false, false, false },
+		{ TEXT("a triche sur l'impot"),      -5,  500,  400,   365, ESimValue::Count,  false, false, false },
+		{ TEXT("a mene l'emeute"),            5,  400,  900,  1825, ESimValue::Count,  false, false, false },
 	};
 	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTheft.cpp` (modifié)

**Défaut corrigé.** Le voleur ne voyait pas les dormeurs, donc presque aucun n'était surpris. Il évite maintenant une maison où l'on veille, et un échec le refroidit.

```diff
--- avant
+++ apres
@@ -62,12 +62,9 @@
 	{
 		OutSleepers = 0;
-		const int32 L = (int32)Where.Value - 1;
 		FNpcId Awake;
-		if (!World.OccupantsOfLocation.IsValidIndex(L)) { return Awake; }
-		for (const FSimOccupant& O : World.OccupantsOfLocation[L])
-		{
-			if (O.Id == Thief || !World.Population.IsValidIndex(O.Index)) { continue; }
-			const FNpcRecord& X = World.Population[O.Index];
-			if (!IsSimulatedNpc(X) || !IsSharingPlace(X, Where, World.Now) || X.State.Activity.Arrive > World.Now || X.GetAgeYears(World.Now) < 7) { continue; }
+		// Tout le monde, dormeurs compris. La liste des rencontres ne les contient pas : avant la phase 10C, toute maison endormie paraissait vide.
+		for (const FNpcRecord& X : World.Population)
+		{
+			if (X.Identity.Id == Thief || !IsInPlace(X, Where, World.Now) || X.GetAgeYears(World.Now) < 7) { continue; }
 			if (X.State.Activity.Type == ENpcActivity::Sleep) { ++OutSleepers; continue; }
 			if (!Awake.IsValid() || X.Identity.Id.Value < Awake.Value) { Awake = X.Identity.Id; }
@@ -183,7 +180,8 @@
 		else { Worth = Ramp((int32)FMath::Clamp<int64>(Home.Money, 0, 100000), 0, 400); }
 		int32 Sleepers = 0;
-		const bool bSomeone = ThfSomeoneHome(World, Home.Id, R.Identity.Id, Sleepers).IsValid() || Sleepers > 0;
-		const bool bWrong = ThfDraw(World, 2, SimSeed::Combine(R.Identity.Id.Value, Home.Id.Value), (uint64)ThfToday(World)) < 200;
-		if (bSomeone != bWrong) { Worth = Worth * 150 / ThfOne; }
+		const bool bAwake = ThfSomeoneHome(World, Home.Id, R.Identity.Id, Sleepers).IsValid();
+		const bool bWrong = ThfDraw(World, 2, SimSeed::Combine(R.Identity.Id.Value, Home.Id.Value), (uint64)ThfToday(World)) < T.WrongPerMille;
+		if (bAwake != bWrong) { return; }                        // on y veille, croit-il : pas celle-la
+		if (!bAwake) { Worth = Worth * FMath::Max(100, ThfOne - T.WakePerMille * Sleepers) / ThfOne; }   // des dormeurs : a pas de loup
 		if (Worth > BestPull) { BestPull = Worth; Where = Home.Id; }
 	};
@@ -263,4 +261,5 @@
 	{
 		++S.Surprised;
+		FCrimeTruth::ThiefScared(World, Thief, ThfToday(World) + (bHungry ? T.ScaredHungryDays : T.ScaredDays) - T.WaitDays);
 		if (Seen.IsValid())
 		{
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp` (modifié)

L'école entre dans le choix.

```diff
--- avant
+++ apres
@@ -306,4 +306,5 @@
 	if (MarketOn(World) && !IsBedridden(World, R.Identity.Id)) { AddMarketOptions(World, R, Food, Options); }
 	if (HiresOn(World) && !IsBedridden(World, R.Identity.Id)) { AddHireOptions(World, R, Options); }
+	if (LordOn(World) && !IsBedridden(World, R.Identity.Id)) { AddSchoolOptions(World, R, Options); }
 
 	// --- Ne rien faire : le plancher ---
@@ -325,5 +326,5 @@
 			return O.Option == EActivityOption::Craft || O.Option == EActivityOption::Field || O.Option == EActivityOption::Help
 				|| O.Option == EActivityOption::Cook || O.Option == EActivityOption::Carry || O.Option == EActivityOption::Trade
-				|| O.Option == EActivityOption::HireWait || O.Option == EActivityOption::Serve;
+				|| O.Option == EActivityOption::HireWait || O.Option == EActivityOption::Serve || O.Option == EActivityOption::School;
 		});
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

Version 19, dans sa propre fonction. Une famille qui s'installe reçoit des numéros neufs.

```diff
--- avant
+++ apres
@@ -43,4 +43,5 @@
 		SimWorldCraft = 17,                                   // + ce qui s'use dans les maisons
 		SimWorldMarket = 18,                                  // + dettes
+		SimWorldLord = 19,                                    // + le seigneur, la crise, le pays
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -162,4 +163,5 @@
 		R = nullptr;
 		LeaveDailyLife(W, DeadId);                                // libere sa place a la forge, efface son activite
+		HoardOnDeath(W, DeadId);                                  // phase 10C : l'argent qu'il avait enterre
 	}
 
@@ -399,4 +401,9 @@
 	World.Market = Config.Market;
 	World.Hire = Config.Hire;
+	World.Lord = Config.Lord;
+	World.CrisisRules = Config.Crisis;
+	World.MintRules = Config.Mint;
+	World.School = Config.School;
+	World.Countries = Config.Countries;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
@@ -405,5 +412,9 @@
 
 	GenerateTown(Params, NumHouseholds, World.Population);
-	World.NextBirthHousehold = NumHouseholds;                      // les naissances commencent apres les foyers generes
+	// Phase 10C : un foyer de plus, tire comme les autres. Il est le DERNIER : aucun Id existant ne bouge.
+	const int32 FirstNoble = World.Population.Num();
+	const bool bNoble = World.Lord.bEnabled && World.Market.bEnabled && World.Market.bStalls && World.Craft.bEnabled && World.Catalog.IsValid() && NumHouseholds > 0 && NumHouseholds < NpcIdLayout::MaxHouseholds;
+	if (bNoble) { GenerateHousehold(Params, NumHouseholds, World.Population); }
+	World.NextBirthHousehold = NumHouseholds + (bNoble ? 1 : 0);   // les naissances commencent apres les foyers generes
 	World.NextBirthMember = 0;
 	RebuildIndex(World);
@@ -411,4 +422,5 @@
 	// Lieux, liens derives, metiers : avant la programmation (qui n'en depend pas, mais l'ordre reste lisible).
 	BuildPlaces(World);
+	for (int32 i = FirstNoble; i < World.Population.Num() && !World.Domain.Home.IsValid(); ++i) { World.Domain.Home = World.Population[i].State.Home; }   // avant les metiers : un noble n'en prend pas
 	RebuildSocialIndex(World);
 	{
@@ -419,4 +431,6 @@
 	AssignParcels(World);                                          // apres les metiers : seuls les foyers de paysans ont un champ
 	EnsureCemetery(World);                                         // phase 7 : APRES les champs, sur une cellule libre ; les parcelles ne changent pas
+	EnsureLord(World, World.Domain.Home);
+	ApplyCountry(World);
 
 	// Economie (si un catalogue est fourni) : indices resolus, puis stocks de depart et compteurs.
@@ -467,4 +481,59 @@
 	// initiaux ne changent pas.
 	ScheduleEvent(World, SimNextNewYear(World.Now), ESimEventType::Housekeeping, FNpcId());
+}
+
+bool FamilyArrives(FSimWorld& W, FLocationId HomeId, int32& OutPeople)
+{
+	OutPeople = 0;
+	// Deux numeros de foyer : le leur, et un neuf pour les prochaines naissances. Les joueurs descendent par le haut : ne jamais les croiser.
+	if (W.NextBirthHousehold + 3 >= W.NextPlayerHousehold || !FindLocation(W, HomeId))
+	{
+		UE_LOG(LogSimWorld, Warning, TEXT("Ville %u : plus de numeros, personne ne s'installe"), W.Params.TownId);
+		return false;
+	}
+	const uint32 Household = W.NextBirthHousehold + 1;
+	W.NextBirthHousehold = Household + 1;
+	W.NextBirthMember = 0;
+	FPopulationGenParams P = W.Params;
+	P.Now = W.Now;                                                 // une famille d'aujourd'hui, pas de l'an un
+	const int32 First = W.Population.Num();
+	GenerateHousehold(P, Household, W.Population);
+	const int32 End = W.Population.Num();
+	for (int32 i = First; i < End; ++i)
+	{
+		FNpcRecord& R = W.Population[i];
+		W.IndexById.Add(R.Identity.Id.Value, i);
+		if (R.State.bAlive) { R.State.Home = HomeId; R.State.CurrentLocation = HomeId; ++OutPeople; }
+	}
+	RebuildSocialIndex(W);
+	RebuildEmotionDerived(W);
+	TMap<uint32, int32> Born;                                      // recherche seulement
+	for (int32 i = First; i < End; ++i) { if (W.Population[i].Identity.Mother.IsValid()) { ++Born.FindOrAdd(W.Population[i].Identity.Mother.Value); } }
+	for (int32 i = First; i < End; ++i)
+	{
+		CoupleNoteBorn(W, i);
+		const FNpcRecord& R = W.Population[i];                     // aucun Add dans cette boucle
+		if (!R.State.bAlive) { continue; }
+		FSimRandom Rng = InitStream(W, R.Identity.Id);
+		ScheduleDeath(W, R);
+		if (!HasLivingSpouse(W, R)) { ScheduleFirstMarriageAttempt(W, R, Rng); }
+		else if (R.Identity.Sex == ENpcSex::Female) { ScheduleCoupleBirths(W, *W.FindNpc(R.State.Spouse), R, W.Now, Born.FindRef(R.Identity.Id.Value), Rng); }
+	}
+	CountMouths(W);
+	// Leur bourse vient de l'argent parti avec d'autres : rien n'est cree.
+	if (FSimLocation* Home = SimStock::Find(W, HomeId))
+	{
+		const int64 Purse = FMath::Clamp<int64>((int64)W.Economy.StartPursePerMouth * OutPeople * W.MarketLevel / 1000, 0, FMath::Max<int64>(0, W.MoneyAway));
+		W.MoneyAway -= Purse;
+		Home->Money += Purse;
+	}
+	for (int32 i = First; W.bDailyLifeEnabled && i < End; ++i)
+	{
+		const FNpcId Id = W.Population[i].Identity.Id;
+		if (!IsSimulatedNpc(W.Population[i])) { continue; }
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::DailyLifeStart), Id.Value));
+		StartNextActivity(W, Id, Rng);
+	}
+	return OutPeople > 0;
 }
 
@@ -953,4 +1022,8 @@
 	else if (Ar.IsLoading()) { World.Debts.Empty(); World.Pledges.Empty(); World.Sellers.Empty(); World.Stalls.Empty(); World.Hires.Empty(); World.Orders.Empty(); World.Faults.Empty(); World.Bought.Empty(); World.Seekers.Empty(); World.Wanted.Empty(); World.Going.Empty(); World.MarketLevel = 1000; }
 
+	// --- Version 19 : la phase 10C. ---
+	if (Version >= SimWorldLord) { Ar << World.Domain; SerializeCrisisBlock(Ar, World); SerializeCountryBlock(Ar, World); }
+	else if (Ar.IsLoading()) { World.Domain = FSimLord(); World.Worry.Empty(); World.Withhold.Empty(); World.Crisis = FSimCrisis(); World.Country = FName(); World.Mint = FSimMint(); World.Hoards.Empty(); World.Pupils.Empty(); World.bSchoolSeeded = false; }
+
 	if (Ar.IsLoading() && !Ar.IsError())
 	{
@@ -983,4 +1056,6 @@
 		}
 		if (Version < SimWorldMarket && World.bStocksSeeded) { AdoptNegativePurses(World); }   // une bourse negative devient un contrat
+		if (Version < SimWorldLord) { EnsureLord(World, FLocationId()); }   // personne au donjon : le village se choisit un seigneur
+		ApplyCountry(World);                                       // les regles du pays ne sont pas sauvees : son nom, si
 		if (World.Emotion.bEnabled && !World.Cemetery.IsValid()) { EnsureCemetery(World); }   // ancienne sauvegarde : le village se donne un cimetiere
 		if (Version < SimWorldFarm)
```

### `Source/VoxelAISimulationModule/Private/Test/SimCraftTest.cpp` (modifié)

**Test existant modifié.** L'argent n'est plus constant : on en frappe et on en perd. L'essai compare maintenant `MoneyWithoutMint`, qui ne bouge jamais.

```diff
--- avant
+++ apres
@@ -120,5 +120,5 @@
 	FSimWorld World;
 	CrfTestWorld(World, 1003, 60);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	FString Error;
 	for (int32 m = 0; m < 14; ++m)
@@ -127,5 +127,5 @@
 		if (!CheckSimInvariants(World, Error)) { AddError(FString::Printf(TEXT("mois %d : %s"), m, *Error)); return false; }
 	}
-	TestEqual(TEXT("l'argent ne bouge pas"), TotalMoney(World), Money);
+	TestEqual(TEXT("l'argent ne bouge pas"), MoneyWithoutMint(World), Money);
 	TestTrue(TEXT("les maisons usent des choses"), World.HomeNeeds.Num() > 0);
 	TestTrue(TEXT("il y a des betes"), CrfTestBeasts(World) > 0 && World.Animals.Num() > 0);
@@ -156,5 +156,5 @@
 	CrfTestWorld(Before, 1004, 60, false);
 	AdvanceSimTo(Before, Before.Now + 40 * SimTime::Day);
-	const int64 Money = TotalMoney(Before);
+	const int64 Money = MoneyWithoutMint(Before);
 	TArray<uint8> Bytes, Tail;
 	CrfTestSave(Before, Bytes);
@@ -167,9 +167,9 @@
 	CrfTestWorld(World, 1004, 60);
 	{ FMemoryReader Ar(Bytes, true); if (!TestTrue(TEXT("version 16 relue"), SerializeSimWorld(Ar, World))) { return false; } }
-	TestEqual(TEXT("le meme argent"), TotalMoney(World), Money);
+	TestEqual(TEXT("le meme argent"), MoneyWithoutMint(World), Money);
 	FString Error;
 	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
 	if (!CheckSimInvariants(World, Error)) { AddError(Error); }
-	TestEqual(TEXT("les ateliers neufs ne creent pas d'argent"), TotalMoney(World), Money);
+	TestEqual(TEXT("les ateliers neufs ne creent pas d'argent"), MoneyWithoutMint(World), Money);
 	int32 Missing = 0;
 	for (int32 J = 0; J < World.Jobs.Num(); ++J)
@@ -181,5 +181,5 @@
 	TestTrue(TEXT("les savoir-faire viennent de l'age"), World.bTradesSeeded);
 	AdvanceSimTo(World, World.Now + 380 * SimTime::Day);
-	TestEqual(TEXT("un an apres : le meme argent"), TotalMoney(World), Money);
+	TestEqual(TEXT("un an apres : le meme argent"), MoneyWithoutMint(World), Money);
 	int32 Fresh = 0;
 	for (const FNpcRecord& R : World.Population) { Fresh += IsSimulatedNpc(R) && (int32)R.State.Job.Value > CraftOldJobs ? 1 : 0; }
@@ -205,8 +205,8 @@
 			for (FSimJobDef& J : World.Jobs) { if (J.Name == TEXT("Weaver") || J.Name == TEXT("Miller")) { J.WorkersPerThousand = 200; } }   // des places libres
 		}
-		const int64 Money = TotalMoney(World);
+		const int64 Money = MoneyWithoutMint(World);
 		AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
 		Changes[k] = World.TradeStats.Changes;
-		TestEqual(TEXT("l'argent ne bouge pas"), TotalMoney(World), Money);
+		TestEqual(TEXT("l'argent ne bouge pas"), MoneyWithoutMint(World), Money);
 		if (k == 0) { continue; }
 		int32 Kept = 0, Late = 0;
@@ -241,5 +241,5 @@
 	const FNpcRecord* Patient = nullptr;
 	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home != Healer->State.Home) { Patient = &R; break; } }
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	for (int32 k = 0; k < World.Trade.HealerVisits; ++k)
 	{
@@ -248,5 +248,5 @@
 	}
 	TestFalse(TEXT("six, pas sept"), HealerCanVisit(World, *Healer));
-	TestEqual(TEXT("payee ou nourrie, sans creer d'argent"), TotalMoney(World), Money);
+	TestEqual(TEXT("payee ou nourrie, sans creer d'argent"), MoneyWithoutMint(World), Money);
 	World.Now += SimTime::Day;
 	TestTrue(TEXT("demain, il recommence"), HealerCanVisit(World, *Healer));
```

### `Source/VoxelAISimulationModule/Private/Test/SimCrimeLongTest.cpp` (modifié)

**Test existant modifié.** L'argent n'est plus constant : on en frappe et on en perd. L'essai compare maintenant `MoneyWithoutMint`, qui ne bouge jamais.

```diff
--- avant
+++ apres
@@ -27,5 +27,5 @@
 	World.Conflict.Plot.TavernBlowsPerMillion = 10000;
 	AdvanceSimTo(World, World.Now + SimTime::Day);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	int32 Alive = 0;
 	for (int32 y = 0; y < 20; ++y)
@@ -39,5 +39,5 @@
 		const bool bOk = CheckSimInvariants(World, Error);
 		TestTrue(FString::Printf(TEXT("annee %d : registre exact %s"), y, *Error), bOk);
-		TestEqual(FString::Printf(TEXT("annee %d : argent constant"), y), TotalMoney(World), Money);
+		TestEqual(FString::Printf(TEXT("annee %d : argent constant"), y), MoneyWithoutMint(World), Money);
 	}
 	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
```

### `Source/VoxelAISimulationModule/Private/Test/SimDealTest.cpp` (modifié)

**Test existant modifié.** L'argent n'est plus constant : on en frappe et on en perd. L'essai compare maintenant `MoneyWithoutMint`, qui ne bouge jamais.

```diff
--- avant
+++ apres
@@ -78,10 +78,10 @@
 	FSimWorld World;
 	DeaWorld(World, 6101, 100, [](FSimWorldConfig& C) { C.Hire.MinAge = 5; });
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	FString Error;
 	for (int32 Week = 0; Week < 104; ++Week)
 	{
 		AdvanceSimTo(World, World.Now + 7 * SimTime::Day);
-		if (!CheckSimInvariants(World, Error) || TotalMoney(World) != Money) { AddError(FString::Printf(TEXT("Semaine %d : %s"), Week, *Error)); return false; }
+		if (!CheckSimInvariants(World, Error) || MoneyWithoutMint(World) != Money) { AddError(FString::Printf(TEXT("Semaine %d : %s"), Week, *Error)); return false; }
 	}
 	AddInfo(DescribeHires(World));
@@ -113,5 +113,5 @@
 {
 	FSimWorld World;
-	DeaWorld(World, 6201, 60, [](FSimWorldConfig& C) { C.Market.Fraud.Honest = -100000; C.Market.Fraud.SeePerMille = -100000; C.Market.Fraud.SeeUser = 0; C.Market.Fraud.LaterPerMille = 1000; });
+	DeaWorld(World, 6201, 60, [](FSimWorldConfig& C) { C.Market.Fraud.Honest = -100000; C.Market.Fraud.GainMax = 1000000; C.Market.Fraud.GainWeight = 1000000; C.Market.Fraud.SeePerMille = -100000; C.Market.Fraud.SeeUser = 0; C.Market.Fraud.LaterPerMille = 1000; });   // tenter tout le monde : l'essai porte sur la suite
 	const FGoodIndex Wool = World.Eco.Wool, Scythe = World.Catalog->FindGood(TEXT("Faux"));
 	const TArray<FNpcId> P = DeaHeads(World, 40);
@@ -175,5 +175,5 @@
 	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
 	World.Orders.Reset();
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	// Un artisan qui fait des chaussures, et n'en a plus.
 	int32 Seller = INDEX_NONE;
@@ -228,5 +228,5 @@
 	OrderVillageDay(World);
 	TestEqual(TEXT("effacee avec lui"), World.Orders.Num(), 0);
-	TestEqual(TEXT("argent constant"), TotalMoney(World), Money);
+	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);
 	return true;
 }
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

**Test existant modifié.** Il fabrique une vieille sauvegarde : il retire aussi le bloc de la version 19.

```diff
--- avant
+++ apres
@@ -498,5 +498,5 @@
 	if (!TestTrue(TEXT("quelqu'un qui a de la famille ailleurs"), X.IsValid())) { return false; }
 	const FLocationId Home0 = World.FindNpc(X)->State.Home;
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	World.Emotion.bAllowPermanentLeave = true;
 	// Premiere fuite : courte. Seconde : il part pour de bon (s'il n'est pas le dernier adulte d'une maison avec enfants).
@@ -507,5 +507,5 @@
 	const FLocationId NewHome = World.FindNpc(X)->State.Home;
 	TestTrue(TEXT("il habite chez les siens"), NewHome != Home0 && FindLocation(World, NewHome) && FindLocation(World, NewHome)->Kind == ELocationKind::House);
-	TestEqual(TEXT("l'argent ne se perd pas"), TotalMoney(World), Money);
+	TestEqual(TEXT("l'argent ne se perd pas"), MoneyWithoutMint(World), Money);
 	FString Error;
 	TestTrue(*FString::Printf(TEXT("invariants %s"), *Error), CheckSimInvariants(World, Error));
@@ -699,4 +699,7 @@
 		SerializeCraftBlock(Writer, P6);
 		SerializeMarketBlock(Writer, P6);
+		Writer << P6.Domain;                                      // et la 10C
+		SerializeCrisisBlock(Writer, P6);
+		SerializeCountryBlock(Writer, P6);
 		Bytes.SetNum(Bytes.Num() - Tail.Num());
 	}
```

### `Source/VoxelAISimulationModule/Private/Test/SimFamilyTest.cpp` (modifié)

**Test existant modifié.** L'argent n'est plus constant : on en frappe et on en perd. L'essai compare maintenant `MoneyWithoutMint`, qui ne bouge jamais.

```diff
--- avant
+++ apres
@@ -170,5 +170,5 @@
 		TArray<FNpcId> Old;
 		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 50) { Old.Add(R.Identity.Id); } }
-		const int64 Money = TotalMoney(World);
+		const int64 Money = MoneyWithoutMint(World);
 		for (const FNpcId& Id : Old)
 		{
@@ -176,5 +176,5 @@
 			if (!FamTestSound(*this, World, TEXT("apres une mort"))) { return false; }
 		}
-		TestEqual(TEXT("l'argent total n'a pas bouge"), TotalMoney(World), Money);
+		TestEqual(TEXT("l'argent total n'a pas bouge"), MoneyWithoutMint(World), Money);
 		TestTrue(TEXT("des heritages ont eu lieu"), World.FamilyStats.Inheritances > 5);
 		AddInfo(FString::Printf(TEXT("Coutume %d, %d morts :\n%s"), Custom, Old.Num(), *DescribeFamily(World)));
```

### `Source/VoxelAISimulationModule/Private/Test/SimFarmTest.cpp` (modifié)

**Test existant modifié.** L'argent n'est plus constant : on en frappe et on en perd. L'essai compare maintenant `MoneyWithoutMint`, qui ne bouge jamais.

```diff
--- avant
+++ apres
@@ -92,5 +92,5 @@
 	FarmTestMakeWorld(World, 4, 40, /*bMild*/ false);             // la vraie meteo simulee, accidents compris
 	const int32 Start = FarmTestAlive(World);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	if (!FarmTestRun(*this, World, 20 * SimCalendar::DaysPerYear, 10)) { return false; }
 
@@ -109,5 +109,5 @@
 	TestTrue(TEXT("La faim reste l'exception : moins d'un habitant sur cinq en vingt ans"), HungerDeaths < Start / 5);
 	TestTrue(TEXT("Il y a eu de vrais accidents"), Accidents >= 5);
-	TestEqual(TEXT("Argent total inchange"), TotalMoney(World), Money);
+	TestEqual(TEXT("Argent total inchange"), MoneyWithoutMint(World), Money);
 
 	// La jachere et le fumier tiennent la terre : elle n'est ni morte ni neuve.
@@ -332,5 +332,5 @@
 	FSimWorld World;
 	FarmTestMakeWorld(World, 7, 60, true);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 
 	// Tout un village sans maison vide : on vide la derniere en envoyant ses habitants chez un voisin.
@@ -359,5 +359,5 @@
 	TestTrue(TEXT("Le couple a pris une ferme vide"), Man->State.Home != Host && Man->State.Home == Woman->State.Home);
 	TestTrue(TEXT("Avec sa part du grenier"), CountHomeFood(World, *FindLocation(World, Man->State.Home)).TotalFreeKg > 0);
-	TestEqual(TEXT("Argent inchange"), TotalMoney(World), Money);
+	TestEqual(TEXT("Argent inchange"), MoneyWithoutMint(World), Money);
 
 	// Plus personne ne vit dans une maison sans terre ni metier s'il a un proche qui a de quoi.
```

### `Source/VoxelAISimulationModule/Private/Test/SimFightTest.cpp` (modifié)

**Test existant modifié.** Pas de seigneur dans l'essai du voleur affamé : son aumône le nourrissait avant qu'il ait à voler.

```diff
--- avant
+++ apres
@@ -227,5 +227,5 @@
 	FSimWorld World;
 	FgtTestWorld(World, 913);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	FString Error;
 	int32 Done = 0, Debts = 0;
@@ -248,5 +248,5 @@
 	}
 	TestTrue(TEXT("des vols"), World.TheftStats.Done > 0 && Debts > 0);
-	TestEqual(TEXT("pas un denier cree ni perdu"), TotalMoney(World), Money);
+	TestEqual(TEXT("pas un denier cree ni perdu"), MoneyWithoutMint(World), Money);
 	AddInfo(DescribeTheft(World));
 
@@ -260,5 +260,5 @@
 	TestFalse(TEXT("une maison brulee ne brule pas deux fois"), StartFire(World, House, true));
 	TestEqual(TEXT("l'argent survit"), SimStock::Find(World, House)->Money, Purse);
-	TestTrue(TEXT("les betes sont comptees"), TotalMoney(World) == Money);
+	TestTrue(TEXT("les betes sont comptees"), MoneyWithoutMint(World) == Money);
 	AddInfo(DescribeFires(World));
 	if (const FSimBurntHouse* H = FindBurntHouse(World, House); TestNotNull(TEXT("maison inutilisable"), H))
@@ -298,4 +298,5 @@
 	World.Economy.AlmsFromPerMille = MAX_int32;
 	World.Bond.bServices = false;
+	World.Lord.bEnabled = false;                                   // phase 10C : ni aumone du seigneur
 	const FLocationId HomeId = World.Parcels[0].Home;
 	FSimLocation& Home = *SimStock::Find(World, HomeId);
```

### `Source/VoxelAISimulationModule/Private/Test/SimJusticeTest.cpp` (modifié)

**Test existant modifié.** L'argent n'est plus constant : on en frappe et on en perd. L'essai compare maintenant `MoneyWithoutMint`, qui ne bouge jamais.

```diff
--- avant
+++ apres
@@ -239,5 +239,5 @@
 	const TArray<FNpcId> P = JstTestAdults(World, 1);
 	if (!TestTrue(TEXT("un adulte"), P.Num() == 1)) { return false; }
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	FSimSentence S;
 	S.Npc = P[0];
@@ -260,5 +260,5 @@
 	TestTrue(TEXT("il reste enferme"), Held > 300 && Outside == 0);
 	TestTrue(TEXT("on lui porte a manger"), Hungry <= 2);
-	TestEqual(TEXT("l'argent ne bouge pas"), TotalMoney(World), Money);
+	TestEqual(TEXT("l'argent ne bouge pas"), MoneyWithoutMint(World), Money);
 	AdvanceSimTo(World, World.Now + 6 * SimTime::Day);
 	TestTrue(TEXT("il sort"), FindHeld(World, P[0]) == nullptr && World.FindNpc(P[0])->State.Activity.Type != ENpcActivity::Held);
```

### `Source/VoxelAISimulationModule/Private/Test/SimLordTest.cpp` (nouveau fichier)

Sept essais : trois seigneurs devant la même famine, la rumeur seule, l'émeute, deux pays, un trésor, des familles qui partent et arrivent, une sauvegarde en pleine disette.

```diff
--- avant
+++ apres
@@ -0,0 +1,261 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimPlayers.h"
+#include "Sim/SimHealth.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 10C : le seigneur, les taxes, la disette, les pays, l'ecole, les tresors. Noms prefixes "LdT".
+namespace
+{
+	TSharedPtr<const FCountryBook> LdTBook(int32 Country)
+	{
+		// Deux pays ecrits ici : l'essai ne depend pas des nombres du fichier livre.
+		TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
+		FCountryDef A;
+		A.Id = TEXT("Un"); A.Name = TEXT("Un"); A.bSchoolForAll = true;
+		FCountryDef B;
+		B.Id = TEXT("Deux"); B.Name = TEXT("Deux"); B.bSchoolForAll = false; B.MarketTax = 60; B.Oven = 10; B.HomeTax = 60; B.Rent = 50; B.MarketDay = 4;
+		Book->List.Add(Country == 0 ? A : B);
+		return Book;
+	}
+	void LdTWorld(FSimWorld& World, uint64 Seed, int32 Households = 60, int32 Country = 0, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.Countries = LdTBook(Country);
+		if (Tune) { Tune(Config); }
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+	// Une catastrophe : tout le grain du village, sauf une semaine par foyer, disparait. Le registre le compte comme detruit.
+	void LdTBurnGrain(FSimWorld& World, bool bBarnToo)
+	{
+		for (FSimLocation& L : World.Locations)
+		{
+			const bool bDomain = IsDomainPlace(World, L.Id);
+			if (bDomain && !bBarnToo) { continue; }
+			for (int32 c = 1; c < (int32)ECrop::Count; ++c)
+			{
+				const int32 Keep = bDomain || c > 1 ? 0 : L.Mouths * 5;
+				SimStock::Destroy(World, L, World.Eco.Crop[c], FMath::Max(0, SimStock::Count(L, World.Eco.Crop[c]) - Keep));
+			}
+		}
+	}
+	bool LdTOk(FAutomationTestBase& T, const FSimWorld& World)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
+		return bOk;
+	}
+}
+
+// Trois seigneurs, la meme famine : seul leur caractere change la reponse.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTAlmsTest, "VoxelSim.Lord.LordAlmsByTemper", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FLdTAlmsTest::RunTest(const FString&)
+{
+	const FLordRules Rules;
+	FAlmsView V;
+	V.NeedyPerMille = 250; V.MissingPerMille = 500; V.PriceOverPerMille = 800;
+	int32 Give = 0, Keep = 0;
+	FAlmsView Good = V, Middle = V, Hard = V;
+	Good.Money = 20; Good.Faith = 80; Good.Loyalty = 50;
+	Middle.Money = 50; Middle.Faith = 50;
+	Hard.Money = 95; Hard.Faith = 10; Hard.Loyalty = -60; Hard.Courage = 60;
+	const EAlmsChoice A = ChooseAlms(Rules, Good, Give, Keep);
+	AddInfo(FString::Printf(TEXT("genereux : donner %d, garder %d : %s"), Give, Keep, AlmsChoiceName(A)));
+	const EAlmsChoice B = ChooseAlms(Rules, Middle, Give, Keep);
+	AddInfo(FString::Printf(TEXT("ordinaire : donner %d, garder %d : %s"), Give, Keep, AlmsChoiceName(B)));
+	const EAlmsChoice C = ChooseAlms(Rules, Hard, Give, Keep);
+	AddInfo(FString::Printf(TEXT("dur : donner %d, garder %d : %s"), Give, Keep, AlmsChoiceName(C)));
+	TestEqual(TEXT("le genereux donne"), (int32)A, (int32)EAlmsChoice::Give);
+	TestEqual(TEXT("le dur refuse"), (int32)C, (int32)EAlmsChoice::Refuse);
+	TestTrue(TEXT("l'ordinaire est entre les deux"), B != A && B != C);
+	// Et le dur peut avoir peur : assez d'affames, et pas de courage.
+	Hard.Courage = -100; Hard.NeedyPerMille = 700; Hard.Money = 70;
+	TestTrue(TEXT("la peur le fait plier"), ChooseAlms(Rules, Hard, Give, Keep) != EAlmsChoice::Refuse);
+	return true;
+}
+
+// Une rumeur ne suffit pas a affoler quelqu'un qui ne voit rien de mauvais.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTRumourTest, "VoxelSim.Lord.RumourAloneCapped", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FLdTRumourTest::RunTest(const FString&)
+{
+	const FCrisisRules Rules;
+	int32 Worst = 0;
+	for (int32 Rumour = 0; Rumour <= 1000; Rumour += 50)
+	{
+		for (int32 Courage = -100; Courage <= 100; Courage += 25)
+		{
+			FWorryView V;
+			V.StockDays = 400; V.Rumour = Rumour; V.Courage = Courage;
+			Worst = FMath::Max(Worst, WorryFrom(Rules, V));
+		}
+	}
+	TestTrue(TEXT("jamais plus de 500 sans rien voir"), Worst <= Rules.RumourCap);
+	FWorryView Bad;
+	Bad.StockDays = 5; Bad.DaysToHarvest = 150; Bad.PriceOverPerMille = 1500; Bad.FieldsPerMille = 300; Bad.Rumour = 700; Bad.Courage = -20;
+	TestTrue(TEXT("coffre vide, pain hors de prix, champs perdus : il jeune"), WorryFrom(Rules, Bad) >= Rules.FastFrom);
+	FWorryView Usual;
+	Usual.StockDays = 15; Usual.DaysToHarvest = 200;
+	TestTrue(TEXT("sans terre, une annee ordinaire : il achete son pain, sans peur"), WorryFrom(Rules, Usual) < Rules.BuyFrom);
+	AddInfo(FString::Printf(TEXT("rumeur seule : %d au plus ; famine : %d ; annee ordinaire sans terre : %d"), Worst, WorryFrom(Rules, Bad), WorryFrom(Rules, Usual)));
+	return true;
+}
+
+// Un homme seul ne fait pas une emeute.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTRiotTest, "VoxelSim.Lord.RiotNeedsPeople", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FLdTRiotTest::RunTest(const FString&)
+{
+	TestEqual(TEXT("un seul furieux"), RiotSize({ 0, 5, 5, 5, 9 }), 1);
+	TestEqual(TEXT("personne ne commence"), RiotSize({ 1, 1, 1, 1 }), 0);
+	TestEqual(TEXT("la boule de neige"), RiotSize({ 3, 0, 1, 2, 4, 20 }), 5);
+	// Dans un vrai village : sans faim, trois ans sans emeute.
+	FSimWorld World;
+	LdTWorld(World, 7101);
+	AdvanceSimTo(World, World.Now + 3 * SimTime::Year + 180 * SimTime::Day);   // la moisson vient de rentrer : la suivante est loin
+	TestEqual(TEXT("pas d'emeute sans disette"), World.Crisis.Riots, 0);
+	LdTOk(*this, World);
+	// Tout a brule sauf chez quelques-uns, et le seigneur refuse. (Une grange pleine continue de vendre : personne n'a faim, essaye.)
+	LdTBurnGrain(World, true);
+	World.Lord.GiveFrom = World.Lord.CheapFrom = World.Lord.LendFrom = 100000;
+	World.CrisisStats.Riot.Empty();
+	for (int32 Week = 0; Week < 40 && World.Crisis.Riots == 0; ++Week) { AdvanceSimTo(World, World.Now + 7 * SimTime::Day); }
+	AddInfo(DescribeCrisis(World));
+	AddInfo(DescribeLord(World));
+	TestTrue(TEXT("affames, et un seigneur qui refuse : l'emeute"), World.Crisis.Riots > 0);
+	TestTrue(TEXT("au moins huit personnes"), World.Crisis.Riots == 0 || World.Crisis.LastSize >= World.CrisisRules.RiotLeast);
+	LdTOk(*this, World);
+	return true;
+}
+
+// Deux pays, le meme village : ni les memes taxes, ni la meme ecole.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTCountryTest, "VoxelSim.Lord.CountriesDiffer", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FLdTCountryTest::RunTest(const FString&)
+{
+	const TSharedPtr<const FCountryBook> Real = LoadDefaultCountries();
+	TestTrue(TEXT("le fichier livre a au moins deux pays"), Real.IsValid() && Real->List.Num() >= 2);
+	FSimWorld W[2];
+	for (int32 k = 0; k < 2; ++k)
+	{
+		LdTWorld(W[k], 7201, 60, k, [](FSimWorldConfig& C) { for (FSimJobDef& J : C.Jobs) { if (J.PlaceType == FName(TEXT("School"))) { J.WorkersPerThousand = 8; } } });   // un maitre partout : on compare les pays, pas la taille du village
+		AdvanceSimTo(W[k], W[k].Now + 3 * SimTime::Year);
+		AddInfo(DescribeMint(W[k]));
+		AddInfo(DescribeSchool(W[k]));
+		AddInfo(DescribeCrisis(W[k]));
+		LdTOk(*this, W[k]);
+		TestTrue(TEXT("on paie au marche, au four et a la Toussaint"), W[k].CrisisStats.Taxes[0] > 0 && W[k].CrisisStats.Taxes[2] > 0 && W[k].CrisisStats.Taxes[3] > 0);
+		TestTrue(TEXT("il y a classe"), W[k].SchoolStats.Days > 0);
+	}
+	TestTrue(TEXT("l'ecole pour tous a plus d'eleves"), W[0].SchoolStats.Enrolled > W[1].SchoolStats.Enrolled);
+	TestTrue(TEXT("personne ne refuse l'ecole obligatoire"), W[0].SchoolStats.Refused == 0);
+	TestTrue(TEXT("elle est gratuite"), W[0].SchoolStats.Fees == 0);
+	TestTrue(TEXT("les jours de marche different"), W[0].Market.MarketDay != W[1].Market.MarketDay);
+
+	// Un fichier faux est refuse, avec un message.
+	FCountryBook Out;
+	TArray<FString> Errors;
+	TestFalse(TEXT("une taxe de 900 est refusee"), ParseCountries(TEXT("[{\"Id\":\"X\",\"Oven\":900}]"), Out, Errors));
+	TestTrue(TEXT("et le message le dit"), Errors.Num() == 1 && Errors[0].Contains(TEXT("Oven")));
+	return true;
+}
+
+// L'argent enterre reste dans le sol, a sa place, et un joueur qui creuse le trouve. Pas un denier ne se perd.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTHoardTest, "VoxelSim.Lord.HoardStaysInGround", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FLdTHoardTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	LdTWorld(World, 7301, 40);
+	FNpcId Owner;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && !IsNoble(World, R) && R.GetAgeYears(World.Now) >= 30) { Owner = R.Identity.Id; break; } }
+	FSimLocation* Home = SimStock::Find(World, World.FindNpc(Owner)->State.Home);
+	const int64 Before = TotalMoney(World);
+	FSimHoard H;
+	H.Owner = Owner; H.Money = (int32)FMath::Max<int64>(1, Home->Money / 2); H.MeterX = 512; H.MeterY = -333; H.Day = 1;
+	Home->Money -= H.Money;
+	World.Hoards.Add(H);
+	TestEqual(TEXT("enterrer ne cree ni ne perd rien"), TotalMoney(World), Before);
+	KillNpc(World, Owner, EChronicleType::Death, true);
+	TestTrue(TEXT("mort sans le dire : il y est encore"), World.Hoards.Num() == 1 && World.Hoards[0].bLost);
+	const FNpcId Player = RegisterPlayerCharacter(World, FGuid(1, 2, 3, 4), ENpcSex::Female);
+	TestEqual(TEXT("a cote, rien"), DigUpHoards(World, Player, FIntPoint(530, -333), 2), (int64)0);
+	TestEqual(TEXT("un habitant ne passe pas par cette porte"), DigUpHoards(World, Owner, FIntPoint(512, -333), 2), (int64)0);
+	TestEqual(TEXT("au bon endroit, tout"), DigUpHoards(World, Player, FIntPoint(513, -333), 2), (int64)H.Money);
+	TestEqual(TEXT("dans sa bourse"), World.FindNpc(Player)->State.Money, (int64)H.Money);
+	TestEqual(TEXT("une seule fois"), DigUpHoards(World, Player, FIntPoint(512, -333), 2), (int64)0);
+	TestEqual(TEXT("rien de cree"), TotalMoney(World), Before);
+	return true;
+}
+
+// Une famille part, une autre arrive : l'argent, les Id et les liens tiennent.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTMoveTest, "VoxelSim.Lord.FamiliesComeAndGo", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FLdTMoveTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	LdTWorld(World, 7401, 40);
+	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
+	FLocationId Home;
+	FNpcId Ill;
+	for (const FSimLocation& L : World.Locations)
+	{
+		if (L.Kind != ELocationKind::House || L.Mouths <= 2 || FindParcel(World, L.Id) || L.Id == World.Domain.Home) { continue; }
+		const FLocationId Id = L.Id;
+		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home == Id && CatchDisease(World, R.Identity.Id, 0)) { Ill = R.Identity.Id; break; } }
+		if (Ill.IsValid() && FamilyLeaves(World, Id)) { Home = Id; break; }
+	}
+	TestTrue(TEXT("il est parti avec sa maladie"), Ill.IsValid() && !World.Illnesses.ContainsByPredicate([Ill](const FSimIllness& I) { return I.Npc == Ill; }));
+	if (!TestTrue(TEXT("une famille est partie"), Home.IsValid())) { return false; }
+	TestEqual(TEXT("la maison est vide"), (int32)FindLocation(World, Home)->Mouths, 0);
+	LdTOk(*this, World);
+	const uint32 Next = World.NextBirthHousehold;
+	int32 People = 0;
+	TestTrue(TEXT("une autre arrive"), FamilyArrives(World, Home, People) && People > 0);
+	TestTrue(TEXT("avec des numeros neufs"), World.NextBirthHousehold == Next + 2);
+	TestEqual(TEXT("aucune erreur dans la population"), ValidatePopulation(World.Population, World.Now).Num(), 0);
+	LdTOk(*this, World);
+	AdvanceSimTo(World, World.Now + 400 * SimTime::Day);
+	LdTOk(*this, World);
+	AddInfo(FString::Printf(TEXT("%d personnes arrivees, il en reste %d dans cette maison apres 400 jours"), People, (int32)FindLocation(World, Home)->Mouths));
+	// Plus de numeros : personne n'arrive, et rien ne casse.
+	const uint32 Keep = World.NextBirthHousehold;
+	World.NextBirthHousehold = World.NextPlayerHousehold - 2;
+	AddExpectedError(TEXT("plus de numeros"), EAutomationExpectedErrorFlags::Contains, 0);
+	TestFalse(TEXT("plus de numeros : refuse"), FamilyArrives(World, Home, People));
+	World.NextBirthHousehold = Keep;
+	return true;
+}
+
+// Sauver en pleine disette, recharger, continuer : le meme monde.
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTSaveTest, "VoxelSim.Lord.SaveInFamine", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FLdTSaveTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	LdTWorld(World, 7501, 50, 1);
+	AdvanceSimTo(World, World.Now + 300 * SimTime::Day);
+	LdTBurnGrain(World, true);
+	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
+	TArray<uint8> Bytes;
+	{ FMemoryWriter Writer(Bytes, true); SerializeSimWorld(Writer, World); }
+	FSimWorld Loaded;
+	LdTWorld(Loaded, 7501, 50, 1);
+	{ FMemoryReader Reader(Bytes, true); TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, Loaded)); }
+	TestEqual(TEXT("le pays est sauve par son nom"), Loaded.Country, World.Country);
+	TestEqual(TEXT("ses regles sont remises"), Loaded.Market.MarketDay, World.Market.MarketDay);
+	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
+	AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
+	AdvanceSimTo(Loaded, World.Now);
+	TestEqual(TEXT("meme empreinte deux cents jours apres"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
+	AddInfo(DescribeCrisis(World));
+	LdTOk(*this, World);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimMarketTest.cpp` (modifié)

**Test existant modifié.** L'argent n'est plus constant : on en frappe et on en perd. L'essai compare maintenant `MoneyWithoutMint`, qui ne bouge jamais.

```diff
--- avant
+++ apres
@@ -44,9 +44,9 @@
 	FSimWorld World;
 	MktTestWorld(World, 5101);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	for (int32 Day = 0; Day < 400; ++Day)
 	{
 		AdvanceSimTo(World, World.Now + SimTime::Day);
-		if (!ValidateDebts(World, Error) || TotalMoney(World) != Money) { AddError(FString::Printf(TEXT("Jour %d : %s, argent %lld pour %lld"), Day, *Error, TotalMoney(World), Money)); return false; }
+		if (!ValidateDebts(World, Error) || MoneyWithoutMint(World) != Money) { AddError(FString::Printf(TEXT("Jour %d : %s, argent %lld pour %lld"), Day, *Error, MoneyWithoutMint(World), Money)); return false; }
 	}
 	AddInfo(DescribeDebts(World));
@@ -61,5 +61,5 @@
 	FSimLocation& Rich = *SimStock::Find(Old, Old.FindNpc(MktTestHeads(Old, 1, true)[0])->State.Home);
 	PayMoney(Hall, Rich, FMath::Max<int64>(0, Hall.Money - 5000));   // la halle a deja depense cet argent
-	const int64 Before = TotalMoney(Old);
+	const int64 Before = MoneyWithoutMint(Old);
 	int64 Negative = 0;
 	for (const FSimLocation& L : Old.Locations) { Negative -= FMath::Min<int64>(0, L.Money); }
@@ -67,5 +67,5 @@
 	Old.Market.bEnabled = true;
 	AdoptNegativePurses(Old);
-	TestEqual(TEXT("pas un denier cree ni perdu"), TotalMoney(Old), Before);
+	TestEqual(TEXT("pas un denier cree ni perdu"), MoneyWithoutMint(Old), Before);
 	TestTrue(*FString::Printf(TEXT("tout est sain : %s"), *Error), ValidateDebts(Old, Error));
 	int64 Written = Old.DebtStats.Written;
@@ -102,5 +102,5 @@
 	int32 Tools = 0;
 	for (const FGoodIndex Tool : World.Eco.FarmTools) { Tools += SimStock::Count(Home, Tool) > 0 ? 1 : 0; }
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	const int64 Got = SeizeGoods(World, Home.Id, World.Eco.Hall, 100000000);
 	const FHomeFood After = CountHomeFood(World, Home);
@@ -111,5 +111,5 @@
 	for (const FGoodIndex Tool : World.Eco.FarmTools) { Left += SimStock::Count(Home, Tool) > 0 ? 1 : 0; }
 	TestEqual(TEXT("un outil de chaque reste"), Left, Tools);
-	TestEqual(TEXT("argent constant"), TotalMoney(World), Money);
+	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);
 
 	// ChildNeverOwes, et trois dettes au plus.
@@ -131,5 +131,5 @@
 	KillNpc(World, Heads[0], EChronicleType::Death);
 	for (const FSimDebt& D : World.Debts) { TestTrue(TEXT("plus rien a son nom"), D.Debtor != Heads[0] && D.Creditor != Heads[0]); }
-	TestEqual(TEXT("argent constant apres la mort"), TotalMoney(World), Money);
+	TestEqual(TEXT("argent constant apres la mort"), MoneyWithoutMint(World), Money);
 
 	// Le jour dit. Cinquante mondes : le meme debiteur, cinquante preteurs differents. Les quatre issues existent.
@@ -147,7 +147,7 @@
 			MergeOpinion(W, P[0], P[k], EOpinionReason::Quarrel, 30 * (k - 4), 90, SimTime::Year);
 		}
-		const int64 Total = TotalMoney(W);
+		const int64 Total = MoneyWithoutMint(W);
 		DebtVillageDay(W, SimCalendar::ToDate(W.Now));
-		TestEqual(TEXT("argent constant au jour dit"), TotalMoney(W), Total);
+		TestEqual(TEXT("argent constant au jour dit"), MoneyWithoutMint(W), Total);
 		for (int32 o = 0; o < (int32)EDebtOutcome::Count; ++o) { Outcomes[o] += W.DebtStats.Outcomes[o]; }
 	}
@@ -192,5 +192,5 @@
 	FSimWorld World;
 	MktTestWorld(World, 5401);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	FString Error;
 	int32 MarketDays = 0;
@@ -198,5 +198,5 @@
 	{
 		AdvanceSimTo(World, World.Now + SimTime::Day);
-		if (!CheckSimInvariants(World, Error) || TotalMoney(World) != Money) { AddError(FString::Printf(TEXT("Jour %d : %s"), Day, *Error)); return false; }
+		if (!CheckSimInvariants(World, Error) || MoneyWithoutMint(World) != Money) { AddError(FString::Printf(TEXT("Jour %d : %s"), Day, *Error)); return false; }
 	}
 	AddInfo(DescribeMarket(World));
```

### `Source/VoxelAISimulationModule/Private/Test/SimMindTest.cpp` (modifié)

**Test existant modifié, plus strict.** Il cherchait deux mots précis ; il vérifie maintenant que chaque terme pesé se lit sur la fiche.

```diff
--- avant
+++ apres
@@ -171,5 +171,4 @@
 	AddInfo(Sheet);
 	TestTrue(TEXT("les options"), Sheet.Contains(TEXT("Options (")));
-	TestTrue(TEXT("un terme de score"), Sheet.Contains(TEXT("elan")) || Sheet.Contains(TEXT("capable")));
 	TestTrue(TEXT("le meilleur est marque"), Sheet.Contains(TEXT("->")));
 	TestTrue(TEXT("les habitudes"), Sheet.Contains(TEXT("habitudes :")));
@@ -180,9 +179,17 @@
 	ScoreActivityOptions(World, *World.FindNpc(Id), Options);
 	TestTrue(TEXT("plusieurs options"), Options.Num() >= 3);
+	int32 Shown = 0;
 	for (const FActivityOption& O : Options)
 	{
+		// Quels termes : cela depend de ce qu'il fait a cette heure. Mais chacun de ceux qu'il pese doit se lire sur la fiche.
+		for (int32 t = 0; t < O.NumTerms; ++t)
+		{
+			++Shown;
+			TestTrue(TEXT("chaque terme est sur la fiche"), Sheet.Contains(FString::Printf(TEXT("%s %d"), ScoreTermName(O.Terms[t].Term), (int32)O.Terms[t].Value)));
+		}
 		TestTrue(TEXT("score borne"), O.Score >= 0 && O.Score <= 2000);
 		TestTrue(TEXT("aucun terme perdu"), O.NumTerms <= FActivityOption::MaxTerms);   // phase 9 : 5 datait d'avant les emotions
 	}
+	TestTrue(TEXT("des termes de score"), Shown > 0);
 	return true;
 }
```

### `Source/VoxelAISimulationModule/Private/Test/SimOutlawTest.cpp` (modifié)

**Test existant modifié.** L'argent n'est plus constant : on en frappe et on en perd. L'essai compare maintenant `MoneyWithoutMint`, qui ne bouge jamais.

```diff
--- avant
+++ apres
@@ -75,5 +75,5 @@
 		OutTestWorld(World, Seed);
 		AdvanceSimTo(World, World.Now + 3 * SimTime::Day);
-		const int64 Money = TotalMoney(World);
+		const int64 Money = MoneyWithoutMint(World);
 		const TArray<FNpcId> P = OutTestAdults(World, 10);
 		for (const FNpcId Id : P) { TestTrue(TEXT("banni"), BanishNpc(World, Id, false)); TestFalse(TEXT("une seule fois"), BanishNpc(World, Id, false)); }
@@ -89,5 +89,5 @@
 		}
 		for (int32 m = 0; m < 6; ++m) { AdvanceSimTo(World, World.Now + 30 * SimTime::Day); OutTestCoherent(*this, World, TEXT("chaque mois")); }
-		TestEqual(TEXT("l'argent, avec celui des absents, ne bouge pas"), TotalMoney(World), Money);
+		TestEqual(TEXT("l'argent, avec celui des absents, ne bouge pas"), MoneyWithoutMint(World), Money);
 		for (const FNpcId Id : P) { ++All; Alive += World.FindNpc(Id)->State.bAlive ? 1 : 0; }
 		Sum.Stayed += World.OutlawStats.Stayed;
@@ -177,5 +177,5 @@
 	AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
 	const int32 Today = (int32)(World.Now / SimTime::Day);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	const TArray<FNpcId> P = OutTestAdults(World, 12);
 	if (!TestTrue(TEXT("douze adultes"), P.Num() == 12)) { return false; }
@@ -209,5 +209,5 @@
 	World.FindNpc(A)->State.Money += Fine;
 	TestTrue(TEXT("il paie et rentre dans le droit"), PlayerAnswers(World, A, EPlayerAnswer::Pay) && FindPlayerLaw(World, A) == nullptr);
-	TestEqual(TEXT("argent constant"), TotalMoney(World), Money);
+	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);
 
 	// 2) Le cachot : servi, il est quitte ; quitte avant, hors-la-loi.
@@ -250,5 +250,5 @@
 	AdvanceSimTo(World, World.Now + 2 * SimTime::Day + 5 * 3600);
 	const FNpcId Player = OutTestPlayer(World, 1);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	int32 Taken = 0, Given = 0, Houses = 0;
 	TArray<FLocationId> Homes;
@@ -256,5 +256,5 @@
 	for (const FLocationId H : Homes) { const int32 Got = PlayerTakes(World, Player, H); Taken += Got; Houses += Got > 0 ? 1 : 0; }
 	OutTestCoherent(*this, World, TEXT("le sac plein"));
-	TestEqual(TEXT("argent constant"), TotalMoney(World), Money);
+	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);
 	TestTrue(TEXT("il a pris, et la verite le note"), Taken > 0 && FCrimeTruth::Rows(World).ContainsByPredicate([Player](const FSimCrime& C) { return C.Author == Player; }));
 	for (const FLocationId H : Homes) { Given += PlayerReturns(World, Player, H); }
```

### `Source/VoxelAISimulationModule/Private/Test/SimPlotTest.cpp` (modifié)

**Test existant modifié.** Une portée de vue de 0 laissait voir celui qui se trouvait au mètre exact du crime. L'essai met −1 : personne.

```diff
--- avant
+++ apres
@@ -80,8 +80,9 @@
 		FNpcId A, B;
 		if (!TestTrue(TEXT("deux adultes"), PltTestPair(World, A, B))) { return false; }
-		const int64 Money = TotalMoney(World);
+		const int64 Money = MoneyWithoutMint(World);
 		World.Conflict.Plot.ConfessPerMille = 0;                 // sans aveu, personne ne peut savoir
 		World.Conflict.Plot.AskFriendPerMille = 0;
-		World.Justice.Sight.RangeDark = World.Justice.Sight.RangeDay = 0;   // sans temoin : c'est le sujet de cet essai
+		World.Justice.Sight.RangeDark = -1;                      // sans temoin : c'est le sujet de cet essai. A 0, celui qui est au metre pres voit encore
+		World.Justice.Sight.RangeDay = 0;
 		if (!TestTrue(TEXT("le projet commence"), PltTestMurder(World, A, B))) { return false; }
 		Attempts += (int32)World.PlotStats.Attempts;
@@ -91,5 +92,5 @@
 			AddInfo(FString::Printf(TEXT("PLOT %llu : acte %d essaye %d attrait %d morale %d peur %d siens %d calme %d ; mediateur %d eviter %d rien %d ; %s"), (unsigned long long)Seed, (int32)W.Act, (int32)W.Tried, W.Attraction, W.Morale, W.Fear, W.Dependants, W.Calm, W.Mediate, W.Avoid, W.Nothing, *DescribePlots(World)));
 		}
-		TestEqual(TEXT("l'argent ne bouge pas"), TotalMoney(World), Money);
+		TestEqual(TEXT("l'argent ne bouge pas"), MoneyWithoutMint(World), Money);
 		FString Error;
 		if (!CheckSimInvariants(World, Error)) { AddError(Error); return false; }
```

### `Source/VoxelAISimulationModule/Private/Test/SimTalkTest.cpp` (modifié)

L'essai du secret vérifie maintenant de qui l'on parle : un ami qui se trompe de nom ne rend personne jaloux.

```diff
--- avant
+++ apres
@@ -259,5 +259,5 @@
 		const FSimTime Known = Teller.Now;
 		while (Teller.Now < Known + SimTime::Year && !FindFact(Teller, S3.Spouse, EFactType::Affair, S3.Cheater)) { AdvanceSimTo(Teller, Teller.Now + SimTime::Day); }
-		const FSimTalkRecord* Told = Teller.TalkLog.FindByPredicate([&S3](const FSimTalkRecord& L) { return L.To == S3.Spouse && L.Type == EFactType::Affair && L.Outcome == ETalkOutcome::Learned; });
+		const FSimTalkRecord* Told = Teller.TalkLog.FindByPredicate([&S3](const FSimTalkRecord& L) { return L.To == S3.Spouse && L.Type == EFactType::Affair && L.Outcome == ETalkOutcome::Learned && (L.HeardSubject == S3.Cheater || L.HeardObject == S3.Cheater.Value); });   // un nom deforme en route accuse un autre : il n'y a pas de quoi etre jaloux
 		if (Told)
 		{
```

### `Source/VoxelAISimulationModule/Private/Test/SimTenureTest.cpp` (modifié)

**Test existant modifié.** L'argent n'est plus constant : on en frappe et on en perd. L'essai compare maintenant `MoneyWithoutMint`, qui ne bouge jamais.

```diff
--- avant
+++ apres
@@ -155,7 +155,7 @@
 		for (int32 o = 0; o < Options.Num() && o < 4; ++o) { AddInfo(FString::Printf(TEXT("%s : %s"), k == 0 ? TEXT("hardi") : TEXT("prudent"), *FormatLandOption(Options[o]))); }
 
-		const int64 Money = TotalMoney(World);
+		const int64 Money = MoneyWithoutMint(World);
 		ReconsiderLand(World, ELandTrigger::Landless);
-		TestEqual(TEXT("L'argent ne se cree pas en partageant la terre"), TotalMoney(World), Money);
+		TestEqual(TEXT("L'argent ne se cree pas en partageant la terre"), MoneyWithoutMint(World), Money);
 		const FSimParcel* P = FindParcel(World, Home);
 		if (!TestNotNull(TEXT("Le foyer a une terre"), P)) { return false; }
@@ -200,5 +200,5 @@
 	FSimWorld World;
 	TenureTestMakeWorld(World, 77, 80, Map, FTenureRules(), true);
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	auto Check = [this, &World, &Pristine](const TCHAR* When)
 	{
@@ -238,5 +238,5 @@
 		Check(*SimCalendar::FormatDate(World.Now));
 	}
-	TestEqual(TEXT("Argent constant"), TotalMoney(World), Money);
+	TestEqual(TEXT("Argent constant"), MoneyWithoutMint(World), Money);
 	AddInfo(FString::Printf(TEXT("80 foyers : %d parcelles au depart, %d apres deux ans, %d friches"), AtStart, World.Parcels.Num(), World.WildPlots.Num()));
 	AddInfo(DescribeLandChoices(World));
@@ -273,9 +273,9 @@
 	for (const FIntPoint& O : Open) { MarkLandCells(World, O.X, O.Y, Block.X, Block.Y, ELandUse::Free); }
 
-	const int64 Money = TotalMoney(World);
+	const int64 Money = MoneyWithoutMint(World);
 	const int32 Opinions = World.Opinions.Num();
 	ReconsiderLand(World, ELandTrigger::Landless);
 	TestEqual(TEXT("Deux blocs, deux parcelles"), World.Parcels.Num(), 2);
-	TestEqual(TEXT("L'argent change de main sans se creer"), TotalMoney(World), Money);
+	TestEqual(TEXT("L'argent change de main sans se creer"), MoneyWithoutMint(World), Money);
 	const int32 Deals = TenureTestCount(World, EChronicleType::LandDeal);
 	const int32 Arbitrations = TenureTestCount(World, EChronicleType::LandArbitration);
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Un tirage à part pour la 10C : l'éteindre ne décale aucun autre hasard.

```diff
--- avant
+++ apres
@@ -71,4 +71,5 @@
 	Trade = 32,              // phase 10A : choix du metier
 	Debt = 33,               // phase 10B : dettes
+	Lord = 34,               // phase 10C : le seigneur, son prevot, les crises
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimBond.h` (modifié)

`IsInPlace` : physiquement là, même endormi. `IsSharingPlace` : là, et disponible pour une rencontre.

```diff
--- avant
+++ apres
@@ -141,4 +141,6 @@
 // --- Branchements dans la simulation ---
 /** Il fait a ce lieu une activite ou l'on se rencontre. OccupantsOfLocation peut contenir des gens partis : filtrer avec ceci, jamais a la main. */
+/** Physiquement la, quoi qu'il y fasse : il dort, il cuisine, il est malade. IsSharingPlace : la, et disponible pour une rencontre. */
+VOXELAISIMULATIONMODULE_API bool IsInPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now);
 VOXELAISIMULATIONMODULE_API bool IsSharingPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now);
 VOXELAISIMULATIONMODULE_API void  RebuildBondDerived(FSimWorld& World);            // chargement, creation, apres le menage des opinions
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCountry.h` (nouveau fichier)

La fiche d'un pays, la monnaie, les trésors enterrés, l'école.

```diff
--- avant
+++ apres
@@ -0,0 +1,143 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimPlaces.h"
+#include "Sim/SimMind.h"
+
+struct FSimWorld;
+struct FSimDate;
+
+// =====================================================================
+//  Le pays (phase 10C) : une fiche de regles, lue dans Content/SimCatalog/Countries.json.
+//  Une ville sauvegarde le NOM de son pays, jamais son rang : on peut ajouter ou deplacer une fiche.
+// =====================================================================
+struct FCountryDef
+{
+	FName   Id;
+	FString Name = TEXT("Pays");
+	FString Money = TEXT("deniers");
+	bool    bSchoolForAll = false;       // WinterForAll, sinon FamilyChoice
+	bool    bAdventurerGuild = false;
+	int32   Rent = 83;                   // champart, pour mille de la moisson
+	int32   MarketTax = 20;              // de chaque vente sur la place
+	int32   Mill = 50;                   // du grain moulu
+	int32   Oven = 40;                   // du pain cuit
+	int32   HomeTax = 30;                // de la terre et des betes estimees, apres la moisson
+	int32   Tithe = 0;                   // 0 jusqu'a la phase 11 : personne pour la recevoir
+	int32   UsuryTolerance = 0;          // 0 : interdit fort ; 100 : personne ne s'en soucie
+	int32   Toll = 10;                   // peage, pour mille de la charge (10D)
+	int32   Measure = 1000;              // le boisseau du pays, pour mille du notre (10D)
+	int32   MarketDay = 2, RestDay = 6;  // jours de la semaine, 0 a 6
+};
+
+struct FCountryBook { TArray<FCountryDef> List; };
+
+/** Faux et des messages si le fichier est mauvais. Un seul mauvais champ refuse tout : une taxe fausse ne se verrait pas. */
+VOXELAISIMULATIONMODULE_API bool ParseCountries(const FString& Json, FCountryBook& Out, TArray<FString>& OutErrors);
+/** Le fichier livre. Lu une fois. S'il manque : une seule fiche, les regles d'avant. */
+VOXELAISIMULATIONMODULE_API TSharedPtr<const FCountryBook> LoadDefaultCountries();
+/** Des zones d'un seul tenant : des bandes, dont la graine choisit la direction. */
+VOXELAISIMULATIONMODULE_API int32 CountryOfTown(const FCountryBook& Book, uint64 WorldSeed, FIntPoint TownMeters);
+
+// =====================================================================
+//  La monnaie. Elle se cree (metal frappe) et se perd (bijoux, accidents). Le reste circule.
+//  InitialMoneyTotal suit : l'invariant « pas un denier cree ni perdu » reste vrai, et chaque exception est comptee ici.
+// =====================================================================
+struct FSimMint
+{
+	int64 Minted = 0;                    // frappe avec du metal extrait
+	int64 FromDungeons = 0;              // 0 tant qu'il n'y a pas de donjon (IMoneySource)
+	int64 Lost = 0;                      // fondu en bijoux, noye dans une crue
+};
+
+/** Une autre source d'argent, plus tard : les donjons. Aucune mise en oeuvre ici. */
+class IMoneySource
+{
+public:
+	virtual ~IMoneySource() = default;
+	virtual int64 TakeMoney(int64 Wanted) = 0;
+};
+
+struct FSimHoard                         // 28 octets : un tresor dans le sol, a un vrai endroit
+{
+	FNpcId Owner;
+	int32  Money = 0;
+	int32  MeterX = 0, MeterY = 0;
+	int32  Day = 0;
+	FNpcId Told;                         // a qui il l'a dit. Personne, le plus souvent
+	uint8  bLost = 0;                    // mort sans l'avoir dit : il reste la
+	uint8  Pad[3] = {};
+};
+
+struct FMintRules
+{
+	bool  bEnabled = true;
+	int32 OrePerThousand = 400;          // sur mille journees de mine, celles qui donnent une pierre d'argent
+	int32 DeniersPerOre = 5000;          // avec les bijoux ci-dessous : l'apport vaut une a deux fois la perte
+	int32 JewelPerMilleYear = 4;         // un tres riche fait fondre cette part de sa bourse, une fois l'an
+	int32 JewelFromMouths = 4;           // tres riche : tant de fois la bourse ordinaire par bouche
+	int32 HoardPerMille = 150;           // la part de sa bourse qu'il enterre
+	int32 HoardChance = 30;              // par mois, pour mille, avant son caractere
+	int32 HoardMax = 40000;
+	int32 LevelStepYear = 20;            // la valeur ordinaire ne bouge pas plus vite, pour mille et par an
+};
+
+struct FMintStats { int32 Buried = 0, DugUp = 0, LostHoards = 0, FoundByPlayers = 0; FString Story; };
+
+VOXELAISIMULATIONMODULE_API const FCountryDef& CountryOf(const FSimWorld& World);
+/** Pose les regles du pays sur celles du monde. A la creation, et apres un chargement. */
+VOXELAISIMULATIONMODULE_API void ApplyCountry(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void MintVillageDay(FSimWorld& World, const FSimDate& Date);
+/** Une journee de mine finie : parfois une pierre d'argent, qui va au seigneur. */
+VOXELAISIMULATIONMODULE_API void MintOreFound(FSimWorld& World, FNpcId Miner, FLocationId Mine);
+VOXELAISIMULATIONMODULE_API void MintAdd(FSimWorld& World, FSimLocation& To, int64 Deniers);
+VOXELAISIMULATIONMODULE_API void MintLose(FSimWorld& World, FSimLocation& From, int64 Deniers);
+VOXELAISIMULATIONMODULE_API void HoardOnDeath(FSimWorld& World, FNpcId Dead);
+/** Un trou creuse par un joueur : ce qu'il trouve entre dans SA bourse. Appele par le serveur. */
+VOXELAISIMULATIONMODULE_API int64 DigUpHoards(FSimWorld& World, FNpcId Player, FIntPoint CenterMeters, int32 RadiusMeters);
+VOXELAISIMULATIONMODULE_API int64 HoardedMoney(const FSimWorld& World);
+/** L'argent, sans ce qui a ete frappe ni ce qui a ete perdu : ce nombre-la ne bouge JAMAIS. */
+VOXELAISIMULATIONMODULE_API int64 MoneyWithoutMint(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString DescribeMint(const FSimWorld& World);
+
+// =====================================================================
+//  L'ecole : de decembre a fevrier, trois heures par jour, cinq jours par semaine, de 7 a 12 ans.
+// =====================================================================
+struct FSchoolRules
+{
+	bool  bEnabled = true;
+	int32 MinAge = 7, MaxAge = 12;
+	int32 PupilsPerTeacher = 30;
+	int32 FromMinute = 8 * 60, ToMinute = 10 * 60, Minutes = 180;
+	int32 WinterDays = 60;               // un hiver complet : de quoi gagner GainPerWinter
+	int32 GainPerWinter = 12;
+	int32 ReadFrom = 40, CountFrom = 70;
+	int32 FeePerDay = 30;                // au choix des familles, on paie
+	int32 TraitGap = 10;                 // le caractere du maitre ne deteint que si l'ecart depasse cela
+	int32 BeliefsPerWinter = 2;
+};
+
+struct FSimPupil                         // 12 octets, tries par PNJ. Garde toute la vie : il sait lire
+{
+	FNpcId Npc;
+	uint16 Tenths = 0;                   // savoir, en dixiemes : 0 a 1000
+	uint8  WinterDays = 0;               // jours de classe cet hiver
+	uint8  bGoes = 0;                    // inscrit cet hiver
+	uint8  Told = 0;                     // croyances recues du maitre cet hiver
+	uint8  LastDay = 0;                  // le dernier jour de classe, modulo 256
+	uint8  Pad[2] = {};
+};
+static_assert(sizeof(FSimPupil) == 12, "FSimPupil : 12 octets");
+
+struct FSchoolStats { int64 Days = 0, Fees = 0; int32 Enrolled = 0, Refused = 0, Beliefs = 0, FalseBeliefs = 0; FString Story; };
+
+VOXELAISIMULATIONMODULE_API int32 LettersOf(const FSimWorld& World, FNpcId Npc);   // 0 a 100
+VOXELAISIMULATIONMODULE_API bool  IsSchoolDay(const FSimWorld& World, int64 Day);
+VOXELAISIMULATIONMODULE_API bool  GoesToSchool(const FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API void  SchoolVillageDay(FSimWorld& World, const FSimDate& Date);
+VOXELAISIMULATIONMODULE_API void  AddSchoolOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
+VOXELAISIMULATIONMODULE_API void  SchoolLessonEnd(FSimWorld& World, FNpcId Pupil, int32 Minutes);
+VOXELAISIMULATIONMODULE_API FString DescribeSchool(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool  ValidateCountry(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API void  SerializeCountryBlock(FArchive& Ar, FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCrimeTruth.h` (modifié)

`ThiefScared`.

```diff
--- avant
+++ apres
@@ -17,4 +17,5 @@
 	static int32 ThiefCount(const FSimWorld& World, FNpcId Npc);
 	static int32 ThiefLastDay(const FSimWorld& World, FNpcId Npc);    // tres ancien s'il n'a jamais vole
+	static void  ThiefScared(FSimWorld& World, FNpcId Npc, int32 UntilDay);   // surpris : il se tient tranquille
 	static void  ThiefSucceeded(FSimWorld& World, FNpcId Npc);
 	static void  Serialize(FArchive& Ar, FSimCrimeBook& Book);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCrisis.h` (nouveau fichier)

Les taxes, l'inquiétude d'un foyer, l'émeute, partir et arriver. `WorryFrom` et `RiotSize` sont pures.

```diff
--- avant
+++ apres
@@ -0,0 +1,95 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimPlaces.h"
+
+struct FSimWorld;
+struct FSimDate;
+
+// =====================================================================
+//  Les taxes et la disette (phase 10C).
+//
+//  Une taxe est un transfert vers la halle : pas un denier cree ni perdu. Qui ne peut pas payer DOIT (SimDebt.h) : rien n'est pris de force.
+//  La peur de manquer est a chaque foyer. Elle nait de ce qu'il voit ; ce qu'il entend seulement ne depasse jamais RumourCap.
+// =====================================================================
+enum class ETaxKind : uint8 { Market, Mill, Oven, Home, Fine, Count };
+
+struct FCrisisRules
+{
+	bool  bEnabled = true;               // coupe : ni inquietude, ni taxes nouvelles
+
+	// ---------- L'inquietude, 0 a 1000, une fois par semaine ----------
+	int32 RumourCap = 500;               // sans rien voir soi-meme
+	int32 BuyFrom = 300;                 // il achete d'avance
+	int32 KeepFrom = 300;                // il vend moins
+	int32 FastFrom = 500;                // au-dela, un seul repas, le soir
+	int32 AngerFrom = 700;               // il emprunte, il cache, il peut se lever
+	int32 DespairFrom = 850;             // il songe a partir
+	int32 KeepDays = 90;                 // de reserve en plus, a 1000
+
+	// ---------- Garder son grain pour le vendre plus cher ----------
+	int32 HoardMoney = 65;               // la valeur Argent de celui qui y pense
+	int32 HoardPriceOver = 300;          // le prix a deja monte de tant, pour mille
+	int32 ForceSaleOver = 800;           // au-dela, le seigneur peut ordonner la vente, payee
+	int32 ForcePricePerMille = 1300;     // au prix ordinaire, plus cela
+
+	// ---------- L'emeute ----------
+	int32 RiotLeast = 8;                 // en dessous, ce n'est qu'une dispute devant la grange
+	int32 RiotRestDays = 180;
+	int32 RiotFoodDays = 14;             // ce que chaque foyer emporte au plus
+	int32 RiotFineDays = 20;             // l'amende du meneur, en journees
+
+	// ---------- Partir, arriver ----------
+	int32 LeavePerMille = 120;           // par mois, pour un foyer sans terre au desespoir
+	int32 ComePerMille = 80;             // par mois, s'il y a un toit vide et du pain
+	int32 ComeWorryMax = 250;
+
+	// ---------- Tricher sur l'impot ----------
+	int32 CheatHonesty = -20;            // en dessous, il cache une vache
+	int32 CaughtPerMille = 200;          // et par voisin qui ne l'aime pas, autant
+	int32 FineTimes = 3;
+};
+
+struct FSimCrisis
+{
+	int32 LastRiotDay = -100000;
+	int32 Riots = 0;
+	int32 LastSize = 0;
+	FNpcId LastLeader;
+	FLocationId LastTarget;
+};
+
+struct FCrisisStats                      // jamais sauvegarde
+{
+	int64 Taxes[(int32)ETaxKind::Count] = {};
+	int64 TaxOwed = 0, RiotKg = 0, ForcedKg = 0;
+	int32 Hid = 0, HidCaught = 0, Hoarders = 0, Forced = 0, FamiliesLeft = 0, PeopleLeft = 0, FamiliesCame = 0, PeopleCame = 0, WorstWorry = 0;
+	FString Riot, Tax;
+};
+
+/** Ce qu'un foyer sait, sans le monde autour. */
+struct FWorryView
+{
+	int32 StockDays = 365, DaysToHarvest = 180;
+	int32 PriceOverPerMille = 0;
+	int32 FieldsPerMille = 1000;         // les champs des trois voisins, pour mille d'une annee ordinaire
+	int32 Rumour = 0;                    // l'inquietude de ceux a qui il parle
+	int32 Courage = 0;
+};
+VOXELAISIMULATIONMODULE_API int32 WorryFrom(const FCrisisRules& Rules, const FWorryView& View);
+/** Combien se levent, si chacun attend d'en voir deja assez d'autres. Les seuils n'ont pas besoin d'etre tries. */
+VOXELAISIMULATIONMODULE_API int32 RiotSize(TArray<int32> Thresholds);
+
+VOXELAISIMULATIONMODULE_API bool  CrisisOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API int32 WorryOf(const FSimWorld& World, FLocationId Home);
+VOXELAISIMULATIONMODULE_API bool  WithholdsGrain(const FSimWorld& World, FLocationId Home);
+/** De From vers la halle, dans la limite de ce qu'il a. Rend ce qui est paye. */
+VOXELAISIMULATIONMODULE_API int64 LordTax(FSimWorld& World, FSimLocation& From, ETaxKind Kind, int64 Value);
+VOXELAISIMULATIONMODULE_API void  CrisisVillageDay(FSimWorld& World, const FSimDate& Date);
+VOXELAISIMULATIONMODULE_API bool  FamilyLeaves(FSimWorld& World, FLocationId Home);
+/** Une famille s'installe dans une maison vide (SimWorld.cpp). Faux si l'espace des identifiants est plein. */
+VOXELAISIMULATIONMODULE_API bool  FamilyArrives(FSimWorld& World, FLocationId Home, int32& OutPeople);
+VOXELAISIMULATIONMODULE_API FString DescribeCrisis(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool  ValidateCrisis(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API void  SerializeCrisisBlock(FArchive& Ar, FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEconomy.h` (modifié)

Ce que ces règles partagent.

```diff
--- avant
+++ apres
@@ -172,6 +172,9 @@
 	int32 ReservedKg = 0;                // semences et fourrage vraiment en stock
 	int32 DaysLeft = 0;                  // portions et grain libre, en jours
+	int32 Worry = 0;                     // phase 10C : la peur de manquer de ce foyer, 0 a 1000
 };
 VOXELAISIMULATIONMODULE_API FHomeFood CountHomeFood(const FSimWorld& World, const FSimLocation& Home);
+/** Ce que ce foyer peut vendre. bEvenWithheld : compte aussi ce qu'il garde pour le vendre plus cher. */
+VOXELAISIMULATIONMODULE_API int32 HomeGrainSurplus(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, bool bEvenWithheld = false);
 /** Grain que la halle donne a ce foyer s'il vient le demander : il n'a plus ni vivres, ni argent, ni credit. 0 sinon, et 0 en disette. */
 VOXELAISIMULATIONMODULE_API int32 AlmsKg(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimHealth.h` (modifié)

`HealthOnLeave`.

```diff
--- avant
+++ apres
@@ -123,4 +123,6 @@
 VOXELAISIMULATIONMODULE_API void  ExecuteIllnessEnd(FSimWorld& World, FNpcId Id);
 VOXELAISIMULATIONMODULE_API void  HealthOnDeath(FSimWorld& World, FNpcId Id);
+/** Il quitte le village : sa maladie part avec lui, il garde ses defenses s'il revient. */
+VOXELAISIMULATIONMODULE_API void  HealthOnLeave(FSimWorld& World, FNpcId Id);
 
 VOXELAISIMULATIONMODULE_API void  AddHealthOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimLord.h` (nouveau fichier)

Les réglages du seigneur, sa fiche sauvegardée, et `ChooseAlms`, une fonction pure : trois seigneurs se comparent sans fabriquer de village.

```diff
--- avant
+++ apres
@@ -0,0 +1,100 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimPlaces.h"
+
+struct FSimWorld;
+struct FSimDate;
+
+// =====================================================================
+//  Le seigneur (phase 10C) : une vraie personne, avec une famille et des heritiers.
+//
+//  La halle reste la place du marche et la BOURSE du domaine. Rien n'est cree : le champart, les droits et les amendes y entrent,
+//  la table de sa maison, les soldes et l'aumone en sortent.
+//  Avant, une regle nourrissait les pauvres toute seule. Maintenant il decide, une fois par semaine, sur ce qu'on lui RAPPORTE.
+// =====================================================================
+enum class EAlmsChoice : uint8 { None = 0, Give = 1, Cheap = 2, Lend = 3, Refuse = 4, Count };   // SAUVEGARDE
+
+struct FLordRules
+{
+	bool  bEnabled = true;               // coupe : exactement la phase 10B
+
+	// ---------- Porter le champart ----------
+	int32 CartKg = 300;
+	int32 CartTrips = 2;                 // par charretier et par jour
+	int32 ServantCarts = 2;              // ses gens a lui, toujours la
+	int32 WetFromMm = 5;                 // en dessous, la bache suffit
+	int32 WetLossPerMm = 3;              // pour mille de ce qui attend au champ
+
+	// ---------- Sa maison ----------
+	int32 TableDays = 28;                // il garde un mois de train de vie dans sa bourse
+	int32 TablePerMille = 1500;          // par bouche et par jour, pour mille d'une journee de garde
+	int32 TableMaxPerMille = 50;         // jamais plus de cette part de la bourse du domaine a la fois
+
+	// ---------- Ses chantiers : il depense, sinon tout l'argent du village finirait chez lui ----------
+	int32 KeepMonths = 4;                // de soldes d'avance. L'avare en garde le triple, le depensier le tiers
+	int32 WorksPerMille = 150;           // par mois, de ce qui depasse
+	int32 WorksDays = 20;                // journees au plus par adulte et par mois
+
+	// ---------- Vendre et garder ----------
+	int32 OnSaleDays = 21;               // toujours de quoi nourrir trois semaines ceux qui n'ont pas de terre
+	int32 ReserveDays = 120;             // au-dela, il vend. Son caractere le deplace de 60 jours au plus
+	int32 ReserveSpread = 60;
+
+	// ---------- L'aumone ----------
+	int32 GiveFrom = 150, CheapFrom = 0, LendFrom = -200;   // Donner moins Garder
+	int32 CheapPerMille = 700;
+	int32 ReportBias = 400;              // de combien son prevot peut se tromper, pour mille
+	int32 TellDays = 30;                 // le village reparle du meme choix apres ce temps
+};
+
+struct FSimLord
+{
+	FLocationId Home;                    // la maison noble
+	FLocationId Barn;                    // LordBarn : la reserve
+	FLocationId Cart;                    // LordCart : les gerbes du seigneur qui attendent au bord des champs
+	FNpcId      Head;
+	int32       SinceDay = 0;
+	int32       ToldDay = -100000;
+	int32       Give = 0, Keep = 0;      // les deux sommes de sa derniere decision, pour la raconter
+	int32       Reported = 0;            // foyers dans le besoin, d'apres son prevot
+	int32       Needy = 0;               // et en verite. Lu par les essais et les textes de mise au point, jamais par la decision
+	uint8       Choice = 0;              // EAlmsChoice
+	uint8       ToldChoice = 0;
+};
+
+struct FLordStats                        // jamais sauvegarde
+{
+	int64 Weeks[(int32)EAlmsChoice::Count] = {};
+	int64 AlmsKg = 0, CarriedKg = 0, WetKg = 0, TableMoney = 0, WorksMoney = 0;
+	int32 Successions = 0;
+	FString Story;
+};
+
+/** Sa decision, sans le monde autour : une fonction pure, donc trois seigneurs se comparent dans un essai. */
+struct FAlmsView
+{
+	int32 Money = 50, Faith = 50;        // ses valeurs, 0 a 100
+	int32 Loyalty = 0, Courage = 0;      // -100 a 100
+	int32 NeedyPerMille = 0;             // foyers dans le besoin, d'apres le rapport
+	int32 PeopleOpinion = 0;             // ce que l'on pense de lui, -100 a 100
+	int32 MissingPerMille = 0;           // ce qui manque a sa reserve
+	int32 PriceOverPerMille = 0;         // de combien le grain depasse son prix ordinaire
+};
+VOXELAISIMULATIONMODULE_API EAlmsChoice ChooseAlms(const FLordRules& Rules, const FAlmsView& View, int32& OutGive, int32& OutKeep);
+
+VOXELAISIMULATIONMODULE_API bool LordOn(const FSimWorld& World);
+/** Cree la maison noble (elle est deja dans la population), la grange et la charrette. Les nouveaux lieux vont A LA FIN. */
+VOXELAISIMULATIONMODULE_API void EnsureLord(FSimWorld& World, FLocationId NobleHome);
+VOXELAISIMULATIONMODULE_API bool IsNoble(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API void LordVillageDay(FSimWorld& World);
+/** La gerbe du seigneur : elle attend au champ, puis on la porte. */
+VOXELAISIMULATIONMODULE_API void LordRent(FSimWorld& World, FGoodIndex Crop, int32 Kg);
+/** Grain mangeable du domaine : la halle, la grange, et ce qui est en route. */
+VOXELAISIMULATIONMODULE_API int64 DomainGrainKg(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool IsDomainPlace(const FSimWorld& World, FLocationId Place);
+VOXELAISIMULATIONMODULE_API bool ValidateLord(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeLord(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const TCHAR* AlmsChoiceName(EAlmsChoice Choice);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLord& L);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h` (modifié)

L'option « école ».

```diff
--- avant
+++ apres
@@ -37,4 +37,5 @@
 	Trade,                                      // phase 10B : aller au marche
 	HireWait, Serve,                            // phase 10B : chercher une journee, servir
+	School,                                     // phase 10C
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTalk.h` (modifié)

Ces faits, à la fin de la liste sauvegardée.

```diff
--- avant
+++ apres
@@ -57,4 +57,9 @@
 	SeeksWork = 37,           // Object : 0
 	SeeksHands = 38,          // Object : 0
+	// Phase 10C.
+	LordGave = 39,            // Object : 0. Subject : le seigneur
+	LordRefused = 40,         // Object : 0
+	TaxCheat = 41,            // Object : 0
+	Rioted = 42,              // Object : 0. Subject : le meneur
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTheft.h` (modifié)

Les réglages de cette prudence.

```diff
--- avant
+++ apres
@@ -51,5 +51,7 @@
 	int32 WaitDays = 3;                // [P] il ne recommence pas le lendemain
 	int32 FieldMinKg = 20, FieldMaxKg = 60;
-	int32 WakePerMille = 150;          // [P] un dormeur se reveille
+	int32 WakePerMille = 80;           // [P] un dormeur se reveille. 150 avant la 10C, mais les dormeurs n'etaient alors jamais comptes
+	int32 WrongPerMille = 60;          // il se trompe sur qui veille dans la maison
+	int32 ScaredHungryDays = 12, ScaredDays = 90;   // surpris, il se tient tranquille
 	int32 CaughtFightPerMille = 200;   // [P] surpris, il se bat
 	int32 GreedMoneyPerMille = 100;    // [P] la part de la bourse qu'il ose prendre
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les tableaux sauvegardés.

```diff
--- avant
+++ apres
@@ -32,4 +32,7 @@
 #include "Sim/SimMarket.h"
 #include "Sim/SimHire.h"
+#include "Sim/SimLord.h"
+#include "Sim/SimCrisis.h"
+#include "Sim/SimCountry.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -83,4 +86,9 @@
 	FMarketRules       Market;
 	FHireRules         Hire;
+	FLordRules         Lord;
+	FCrisisRules       Crisis;
+	FMintRules         Mint;
+	FSchoolRules       School;
+	TSharedPtr<const FCountryBook> Countries;   // nul : le fichier livre
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
@@ -159,4 +167,9 @@
 	FMarketRules         Market;
 	FHireRules           Hire;
+	FLordRules           Lord;
+	FCrisisRules         CrisisRules;
+	FMintRules           MintRules;
+	FSchoolRules         School;
+	TSharedPtr<const FCountryBook> Countries;  // les fiches ; le monde sauve le NOM du sien
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
@@ -262,4 +275,17 @@
 	TArray<FSimStall>            Stalls;            // les biens en route vers le marche, ou sur la place
 	TArray<int32>                Going;             // le prix ordinaire de chaque bien, refait chaque semaine
+	FSimLord                     Domain;            // phase 10C : le seigneur, sa grange, sa derniere decision
+	FLordStats                   LordStats;         // jamais sauvegarde
+	TArray<uint16>               Worry;             // phase 10C : la peur de manquer, PARALLELE a Locations (peut etre plus court)
+	TArray<uint8>                Withhold;          // phase 10C : foyers qui gardent leur grain, idem
+	FSimCrisis                   Crisis;
+	FCrisisStats                 CrisisStats;       // jamais sauvegarde
+	FName                        Country;           // phase 10C : le nom du pays
+	FSimMint                     Mint;
+	FMintStats                   MintStats;         // jamais sauvegarde
+	TArray<FSimHoard>            Hoards;            // phase 10C : l'argent enterre. Compte dans TotalMoney
+	TArray<FSimPupil>            Pupils;            // phase 10C : ce que chacun sait lire, trie par PNJ
+	FSchoolStats                 SchoolStats;       // jamais sauvegarde
+	bool                         bSchoolSeeded = false;
 	int32                        MarketLevel = 1000;// l'argent du village par bouche, pour mille du depart
 	TMap<uint32, int32>          HerdWinterKg;      // DERIVE : ration d'un mois d'hiver, par maison. Recherche seulement
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-nolord`, et les bilans du seigneur, des taxes, de la monnaie et de l'école.

```diff
--- avant
+++ apres
@@ -149,4 +149,5 @@
 	Config.Craft.bEnabled = !FParse::Param(*Params, TEXT("nocraft"));              // -nocraft : la phase 10A coupee (doit refaire la 9)
 	Config.Market.bEnabled = !FParse::Param(*Params, TEXT("nomarket"));            // -nomarket : la phase 10B coupee (doit refaire la 10A)
+	Config.Lord.bEnabled = !FParse::Param(*Params, TEXT("nolord"));                // -nolord : la phase 10C coupee (doit refaire la 10B)
 	Config.Market.bStalls = !FParse::Param(*Params, TEXT("nostall"));
 	Config.Market.Fraud.bEnabled = !FParse::Param(*Params, TEXT("nofraud"));
@@ -293,4 +294,8 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeDebts(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeMarket(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeLord(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeCrisis(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeMint(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeSchool(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeHires(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFraud(World));
```
