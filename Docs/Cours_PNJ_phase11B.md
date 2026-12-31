# Cours — phase 11B : le pays

## 1. Le modèle mental, avec un exemple suivi

Le souverain de Hautelande trouve son coffre vide. Il décide que l'impôt passe de 45 à 50. Que se passe-t-il dans ton village ?

1. **Jour 0, à la capitale.** La loi est décidée. Elle garde sa raison : « un coffre vide ».
2. **Jour 0, au village.** Rien. Personne ne le sait encore. On paie 45.
3. **Un messager marche**, 50 km par jour.
4. **À son arrivée, 9 h.** L'événement `LawArrives` se déclenche. Le seigneur du lieu lit la lettre. Il peut l'annoncer, la garder pour lui, ou refuser.
5. **S'il l'annonce**, le village paie 50.

L'idée à garder : **il y a deux vérités, celle de la capitale et celle du village.** Le code a donc deux données : `Realm.States[c]` (ce qui est décidé) et `Realm.Here` (ce qui est suivi ici).

## 2. Un tableau au lieu de vingt `if`

Quatre régimes, cinq questions : qui règne, qui lève l'impôt, qui juge, qui est maire, qui fait la loi du village. On pourrait écrire `if (Regime == Clans)` partout. Un jour, on ajouterait un régime et on oublierait un endroit.

```cpp
ERole WhoDecides(ERegime Regime, EMatter Matter);
```

C'est un tableau de 4 lignes et 5 colonnes. Ajouter un régime, c'est ajouter une ligne. Le compilateur signale une case oubliée.

## 3. Un monde dans le monde

Une cour, c'est 30 à 60 personnes avec une vie complète : elles mangent, se marient, se jalousent, héritent. Tout cela existe déjà : c'est `FSimWorld`. Une cour **est** donc un `FSimWorld` de plus, plus petit, avec moins de règles allumées.

Aucun système d'intrigue n'a été écrit. Un défi pour le trône naît des griefs et de l'ambition des phases 8 et 9.

**Le piège :** un monde contient des mondes. La sauvegarde du village contient les sauvegardes des cours. Au chargement, il faut aussi rendre à chaque cour ce qui ne se sauve pas : ses règles, ses métiers, **sa position**. Je l'avais oubliée. Le monde relu était identique à l'octet près, puis il divergeait en quelques semaines. Une seule fonction, `CourtRules`, sert maintenant à la création et au chargement.

## 4. Plusieurs fils, un seul résultat

Les cours sont calculées sur d'autres fils d'exécution, pendant que le village vit sa journée. D'habitude, cela rend un programme imprévisible : tout dépend de qui finit le premier.

Ici, non. Une cour ne lit rien du village et n'y écrit rien. Les échanges se font une fois par jour, à 3 h, dans un ordre fixe, quand **tous** les fils ont fini :

```
attendre les cours → lire les lettres → échanger l'argent → relancer les cours
```

**Règle générale :** on ne rend pas un calcul parallèle prévisible avec des verrous. On le rend prévisible en ne partageant rien.

Le test compare 0, 1, 2 et 8 fils : la sauvegarde est la même, au même octet.

**Un test vert peut mentir, encore.** Sa première version passait alors que le monde d'essai n'avait aucune cour : il comparait du vide avec du vide. Il vérifie maintenant d'abord que les cours existent.

## 5. L'argent change de monde

Quand une cour naît, ses habitants ont déjà une bourse. D'où vient-elle ? Dans ma première version, de nulle part : 2 544 000 deniers apparaissaient. La ville paie maintenant cette somme.

Le test `NothingLost` ne regarde pas un monde, mais la **somme** : le village, les autres villes, les cours, et l'argent des lettres encore sur la route. Vingt mesures en deux ans : pas un denier d'écart.

## 6. Pourquoi une loi est lente

- Une loi par an au plus, et cinq points au plus.
- Chaque pays a une coutume. S'en éloigner coûte de plus en plus cher.
- Défaire une loi récente coûte aussi.

Le dernier point vient d'une mesure. Un pays passait son école de 50 à 55, puis 50, puis 55, au gré d'un conseiller. Quand deux forces proches s'opposent, il faut une **hystérésis** : changer d'avis doit coûter plus que rester.

## 7. La persécution

Une loi peut viser une religion, seulement là où la tolérance est sous 35, et jamais dans un pays gouverné par le ki. La règle du ki n'est pas réécrite : c'est la même fonction qu'en 11A, `MayStartReligiousHostility`.

Le code ne juge pas, il montre les conséquences :
- des métiers perdus, un impôt de plus, des familles qui partent ;
- des gens qui cachent leur foi, d'autres qui la tiennent plus fort ;
- des voisins qui dénoncent, qui aident à fuir, ou qui vendent leur silence.

Un procès d'hérésie est une affaire **ordinaire** de la phase 9 : un plaignant, des témoins, un juge, des erreurs. Il n'est jamais classé « grave », donc jamais de torture. Personne de moins de 16 ans n'est visé, ni ne dénonce.

## 8. Ce qui a été vérifié

| Question | Réponse |
|---|---|
| Sans les pays, rien ne change ? | neuf villages de vingt ans identiques à la 11A, 71 colonnes sur 71 |
| Avec les pays, le village tient-il ? | neuf villages sur neuf vont au bout, aucun mort de faim, ni au village ni dans les cours |
| Combien de lois ? | 41 à 43 en vingt ans pour quatre pays, dont 7 à 11 suivies dans le village |
| Un règne ? | à Clairmont, 26 ans et 8 lois ; le clergé désigne la suite. À Valbrune, 20 ans et 11 lois ; l'héritier prend la suite. À Hautelande, 6 ans et 2 lois, puis un vote. À Rochenoire, 3 ans, aucune loi, puis un défi perdu |
| Que fait une loi à un village ? | à Rochenoire, une loi vise une religion : 6 354 424 deniers d'impôt pris aux familles visées en vingt ans, 447 fois quelqu'un se met à cacher sa foi, 32 dénonciations, aucune conversion. 807 fois, la foi en sort plus forte. La loi a ensuite été retirée |
| Le ki persécute-t-il ? | jamais : la règle est vérifiée dans le code et par un essai |
| Un moins de 16 ans ? | jamais visé, jamais dénonciateur, jamais jugé, jamais torturé |
| Le calcul dépend-il du nombre de fils ? | non : même résultat avec 0 et 4 fils |
| Suite complète | 222 essais. 218 réussis au premier passage, 4 échecs, corrigés puis relancés seuls : ils passent |
| Coût | pas encore mesuré : il faut une machine au repos |

**Deux défauts trouvés en relisant**
- Un enfant pouvait dénoncer quelqu'un. C'est maintenant refusé avant 16 ans.
- La commande `VoxelAI.Law` existait déjà en phase 9. La nouvelle s'appelle `VoxelAI.Decree`.

L'essai de sauvegarde coupe aussi en plein procès d'hérésie, et la suite est identique.

**Un défaut non expliqué.** Lors d'une série, 18 bancs ont planté à la fermeture du programme, après avoir écrit tous leurs résultats. Je n'ai pas réussi à le reproduire depuis, et je n'en connais pas la cause.

**Les quatre échecs de la suite complète**

- Trois essais de voyage (`MerchantsTrade`, `Adventurers`, `CampOnTheRoad`) comptaient l'argent du village et des villes. Depuis la 11B, une part de l'impôt est à la cour, ou en route dans la sacoche d'un messager. Ces essais comptent maintenant tous les mondes : le total est constant au denier près.
- `PlayerWorksAndLends` a trouvé un vrai défaut de la phase 10E. Un habitant demandait à un joueur de lui porter 40 kg de foin, puis refusait le prix du vendeur : le joueur portait pour rien. Désormais, il ne fait porter que ce qu'il accepterait d'acheter au premier prix demandé.

## 9. Le code, fichier par fichier

Chaque fichier modifié, avec sa raison et sa différence complète.

### `Source/VoxelAIModule/Private/NpcTradeCommands.cpp` (modifié)

`VoxelAI.Country`, `VoxelAI.Court` et `VoxelAI.Decree`.

```diff
--- avant
+++ apres
@@ -63,4 +63,32 @@
 	}
 
+	void NpcTradeCountry(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcTradeRun(World, [Args](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), Args.Num() > 0 ? *DescribeCountry(*V, FName(*Args[0])) : *DescribeRealm(*V)); });
+	}
+
+	void NpcTradeCourt(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcTradeRun(World, [Args](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeCourt(*V, Args.Num() > 0 ? FName(*Args[0]) : V->Country)); });
+	}
+
+	void NpcTradeLaw(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcTradeRun(World, [Args](FSimWorld* V)
+		{
+			const int32 c = Args.Num() >= 3 ? FindCountryState(*V, FName(*Args[0])) : INDEX_NONE;
+			const int32 Subject = Args.Num() >= 3 ? FCString::Atoi(*Args[1]) : -1;
+			if (c == INDEX_NONE || Subject < 0 || Subject >= (int32)ELaw::Count)
+			{
+				UE_LOG(LogNpcTradeCommand, Display, TEXT("Usage : VoxelAI.Decree <pays> <sujet 0 a %d> <valeur> [religion visee]"), (int32)ELaw::Count - 1);
+				for (int32 k = 0; k < (int32)ELaw::Count; ++k) { UE_LOG(LogNpcTradeCommand, Display, TEXT("  %d : %s"), k, LawName((ELaw)k)); }
+				return;
+			}
+			const uint32 Id = DecideLaw(*V, c, (ELaw)Subject, FCString::Atoi(*Args[2]), ELawReason::Command, 0, Args.Num() > 3 ? (uint8)FMath::Clamp(FCString::Atoi(*Args[3]), 0, 3) : 0);
+			const FSimLaw* L = V->Realm.Laws.FindByPredicate([Id](const FSimLaw& O) { return O.Id == Id; });
+			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), L ? *LawText(*V, *L) : TEXT("Refusee : elle ne changerait rien, ou la regle l'interdit"));
+		});
+	}
+
 	void NpcTradeTrips(const TArray<FString>&, UWorld* World)
 	{
@@ -96,4 +124,10 @@
 	FAutoConsoleCommandWithWorldAndArgs GNpcFaithCommand(TEXT("VoxelAI.Faith"), TEXT("Phase 11A : les ecoles, la foi, le clerge, le lieu sacre."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeFaith));
+	FAutoConsoleCommandWithWorldAndArgs GNpcCountryCommand(TEXT("VoxelAI.Country"), TEXT("Phase 11B : les pays, leurs lois, leurs voisins (serveur). Usage : VoxelAI.Country [nom]."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeCountry));
+	FAutoConsoleCommandWithWorldAndArgs GNpcCourtCommand(TEXT("VoxelAI.Court"), TEXT("Phase 11B : une cour et son souverain (serveur). Usage : VoxelAI.Court [pays]."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeCourt));
+	FAutoConsoleCommandWithWorldAndArgs GNpcDecreeCommand(TEXT("VoxelAI.Decree"), TEXT("Phase 11B : decider une loi (serveur). Usage : VoxelAI.Decree <pays> <sujet> <valeur> [religion visee]."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeLaw));
 	FAutoConsoleCommandWithWorldAndArgs GNpcTripsCommand(TEXT("VoxelAI.Trips"), TEXT("Phase 10D : les voyages, les aventuriers, et ou chacun se trouve (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeTrips));
```

### `Source/VoxelAIModule/Private/Talk/TalkText.cpp` (modifié)

Ce fait raconté, en français et en anglais. L'accusé demande où est le mal.

```diff
--- avant
+++ apres
@@ -295,4 +295,10 @@
 				{ TEXT("J'ai changé de foi. J'ai mes raisons."), TEXT("I changed faith. I have my reasons.") },
 				{ TEXT("On raconte que tu as changé de foi."), TEXT("They say you changed faith.") } });
+			Add(EFactType::Heresy, {
+				{ TEXT("{S} prie comme la loi le défend, je l'ai vu de mes yeux."), TEXT("{S} prays in a way the law forbids, I saw it myself.") },
+				{ TEXT("{S} prie comme la loi le défend, on me l'a dit."), TEXT("{S} prays in a way the law forbids, or so I was told.") },
+				{ TEXT("{S} prierait comme la loi le défend, à ce qu'il paraît."), TEXT("They say {S} prays in a way the law forbids.") },
+				{ TEXT("Je prie comme priait ma mère. Où est le mal ?"), TEXT("I pray the way my mother prayed. Where is the harm?") },
+				{ TEXT("On raconte que tu pries comme la loi le défend."), TEXT("They say you pray in a way the law forbids.") } });
 			Add(EFactType::SeeksWork, {
 				{ TEXT("{S} cherche du travail, je l'ai vu de mes yeux."), TEXT("{S} is looking for work, I saw it myself.") },
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCountry.cpp` (modifié)

Ce tableau ; et `CountryOf` rend maintenant la loi suivie ici.

```diff
--- avant
+++ apres
@@ -83,4 +83,12 @@
 		}
 		(*Obj)->TryGetBoolField(TEXT("bAdventurerGuild"), C.bAdventurerGuild);
+		FString Regime;
+		if ((*Obj)->TryGetStringField(TEXT("Regime"), Regime))
+		{
+			static const TCHAR* Keys[(int32)ERegime::Count] = { TEXT("Kingdom"), TEXT("Council"), TEXT("Theocracy"), TEXT("Clans") };
+			int32 k = 0;
+			while (k < (int32)ERegime::Count && Regime != Keys[k]) { ++k; }
+			if (k == (int32)ERegime::Count) { OutErrors.Add(FString::Printf(TEXT("Pays '%s' : Regime vaut Kingdom, Council, Theocracy ou Clans"), *Id)); } else { C.Regime = (ERegime)k; }
+		}
 		auto Read = [&](const TCHAR* Field, int32& Value, int32 Min, int32 Max)
 		{
@@ -130,7 +138,32 @@
 }
 
-int32 CountryOfTown(const FCountryBook& Book, uint64 WorldSeed, FIntPoint Town)
-{
-	if (Book.List.Num() <= 1) { return 0; }
+ERole WhoDecides(ERegime Regime, EMatter Matter)
+{
+	//                                          souverain         terre et taxes      justice grave   maire            loi du village
+	static const ERole Table[(int32)ERegime::Count][(int32)EMatter::Count] = {
+		/* royaume           */ { ERole::Heir,     ERole::Lord,        ERole::Lord,    ERole::Lord,     ERole::Lord },
+		/* cite, conseil     */ { ERole::Notables, ERole::Council,     ERole::Judges,  ERole::Assembly, ERole::Assembly },
+		/* pouvoir religieux */ { ERole::Clergy,   ERole::Clergy,      ERole::Clergy,  ERole::Clergy,   ERole::Clergy },
+		/* clans             */ { ERole::Elders,   ERole::FamilyHeads, ERole::Elders,  ERole::Elders,   ERole::Assembly },
+	};
+	return Table[FMath::Clamp((int32)Regime, 0, (int32)ERegime::Count - 1)][FMath::Clamp((int32)Matter, 0, (int32)EMatter::Count - 1)];
+}
+
+const TCHAR* RegimeName(ERegime Regime)
+{
+	static const TCHAR* Names[(int32)ERegime::Count] = { TEXT("royaume"), TEXT("cite"), TEXT("pouvoir religieux"), TEXT("clans") };
+	return Names[(int32)Regime < (int32)ERegime::Count ? (int32)Regime : 0];
+}
+
+const TCHAR* RoleName(ERole Role)
+{
+	static const TCHAR* Names[(int32)ERole::Count] = { TEXT("l'heritier"), TEXT("les notables"), TEXT("le clerge"), TEXT("les anciens"), TEXT("le seigneur"), TEXT("le conseil"), TEXT("les chefs de famille"), TEXT("les juges"), TEXT("l'assemblee") };
+	return Names[(int32)Role < (int32)ERole::Count ? (int32)Role : 0];
+}
+
+int32 CountryOfTown(const FCountryBook& Book, uint64 WorldSeed, FIntPoint Town, bool bRealm)
+{
+	const int32 Num = bRealm ? Book.List.Num() : FMath::Min(2, Book.List.Num());   // les deux premieres fiches sont celles de la phase 10
+	if (Num <= 1) { return 0; }
 	// Une frontiere droite tous les BandMeters, dans une direction tiree de la graine : chaque pays est d'un seul tenant pour N bandes.
 	constexpr int64 BandMeters = 12000;
@@ -139,7 +172,9 @@
 	const FIntPoint W = Ways[Rng.RangeInt(0, 7)];
 	const int64 Shift = Rng.RangeInt(0, (int32)BandMeters - 1);
-	const int64 Along = ((int64)Town.X * W.X + (int64)Town.Y * W.Y) / 1000 + Shift + BandMeters * (Book.List.Num() / 2);
+	const int64 Along = ((int64)Town.X * W.X + (int64)Town.Y * W.Y) / 1000 + Shift + BandMeters * (Num / 2);
 	// Au-dela de la derniere bande, c'est encore le dernier pays : pas de second morceau.
-	return (int32)FMath::Clamp<int64>(FMath::FloorToInt64((double)Along / (double)BandMeters), 0, Book.List.Num() - 1);
+	const int32 Band = (int32)FMath::Clamp<int64>(FMath::FloorToInt64((double)Along / (double)BandMeters), 0, Num - 1);
+	// Sans ce decalage, un village a l'origine tomberait dans le meme pays pour toutes les graines.
+	return bRealm ? (Band + Rng.RangeInt(0, Num - 1)) % Num : Band;
 }
 
@@ -147,4 +182,5 @@
 {
 	static const FCountryDef None;
+	if (World.Realm.bSeeded) { return World.Realm.Here.Def; }       // phase 11B : la loi SUIVIE ici, pas celle de la capitale
 	if (!World.Countries.IsValid()) { return None; }
 	const FCountryDef* C = World.Countries->List.FindByPredicate([&World](const FCountryDef& X) { return X.Id == World.Country; });
@@ -156,5 +192,5 @@
 	if (!World.Domain.Barn.IsValid()) { return; }                  // 10C coupee : les regles d'avant
 	if (!World.Countries.IsValid()) { World.Countries = LoadDefaultCountries(); }
-	if (World.Country.IsNone()) { World.Country = World.Countries->List[CountryOfTown(*World.Countries, World.WorldSeed, FIntPoint(World.Town.OriginMeters.X, World.Town.OriginMeters.Y))].Id; }
+	if (World.Country.IsNone()) { World.Country = World.Countries->List[CountryOfTown(*World.Countries, World.WorldSeed, FIntPoint(World.Town.OriginMeters.X, World.Town.OriginMeters.Y), RealmRuled(World))].Id; }
 	const FCountryDef& C = CountryOf(World);
 	World.Tenure.RentPerMille = C.Rent;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCourt.cpp` (nouveau fichier)

Une cour est un petit monde : sa naissance, son souverain, son argent, ses fils d'exécution.

```diff
--- avant
+++ apres
@@ -0,0 +1,403 @@
+#include "Sim/SimRealm.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Catalog/SimCatalog.h"
+#include "Random/SimSeed.h"
+
+// Phase 11B : la cour, un petit monde a part. Aucun mecanisme nouveau : ses intrigues sont celles du village
+// (griefs, projets, heritages, affaires). Noms prefixes "Crt".
+namespace
+{
+	constexpr int32 CrtOne = 1000;
+	int32 CrtToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 CrtDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Realm), 100 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	const FNpcRecord* CrtLive(const FSimWorld& World, FNpcId Id)
+	{
+		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
+		return R && IsSimulatedNpc(*R) ? R : nullptr;
+	}
+
+	int32 CrtPeople(const FSimWorld& World)
+	{
+		int32 N = 0;
+		for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; }
+		return N;
+	}
+
+	/** Le tresor ordinaire. Le prix de la cour en depend (PriceLevel) : un tresor qui gonfle ferait monter son propre pain. */
+	int64 CrtNormal(const FSimWorld& Court) { return FMath::Max<int64>(1, (int64)CrtPeople(Court) * Court.Economy.StartHallPerMouth); }
+
+	/** L'argent change de monde : les deux totaux de reference bougent ensemble, donc rien ne nait. */
+	void CrtMove(FSimWorld& From, int64& FromBox, FSimWorld& To, int64& ToBox, int64 Deniers)
+	{
+		if (Deniers <= 0) { return; }
+		FromBox -= Deniers; From.InitialMoneyTotal -= Deniers;
+		ToBox += Deniers;   To.InitialMoneyTotal += Deniers;
+	}
+
+	// La cour mange le grain de la ville. ITownMarket fait le prix ; la marchandise, elle aussi, change de monde.
+	void CrtBuy(FSimWorld& World, FSimWorld& Court, FSimLocation& Hall, int32 Town, FGoodIndex Good, int32 Want)
+	{
+		if (Want <= 0 || !Good.IsValid()) { return; }
+		FSummaryTownMarket Summary(World, Town);
+		ITownMarket& Market = Summary;
+		FSimLocation Cart;
+		CrtMove(Court, Hall.Money, World, Cart.Money, FMath::Clamp<int64>(Market.AskOf(Good) * Want, 0, FMath::Max<int64>(0, Hall.Money)));
+		const int64 Purse = Cart.Money;
+		const int32 Got = Market.BuyFrom(Cart, Good, Want);
+		World.RealmStats.Spent += Purse - Cart.Money;
+		CrtMove(World, Cart.Money, Court, Hall.Money, Cart.Money);
+		if (Got <= 0) { return; }
+		if (FSimGoodLedger* L = SimStock::Ledger(World, Good)) { L->Initial -= Got; }
+		if (FSimGoodLedger* L = SimStock::Ledger(Court, Good)) { L->Initial += Got; }
+		SimStock::Add(Court, Hall, Good, Got);
+	}
+
+	void CrtCrown(FSimWorld& World, int32 Country, FNpcId Who, const TCHAR* How)
+	{
+		FSimCountryState& S = World.Realm.States[Country];
+		const int32 Today = CrtToday(World);
+		if (S.Ruler.IsValid())
+		{
+			int32 Laws = 0;
+			for (const FSimLaw& L : World.Realm.Laws) { Laws += L.Country == Country && L.Day >= S.RulerSince ? 1 : 0; }
+			World.RealmStats.Reign = FString::Printf(TEXT("Un regne : %u, %s, du jour %d au jour %d (%d ans), %d lois. Lui succede %u (%s)."), S.Ruler.Value, *S.Def.Name, S.RulerSince, Today, (Today - S.RulerSince) / 365, Laws, Who.Value, How);
+		}
+		S.Ruler = Who;
+		S.RulerSince = Today;
+		S.NextVote = Today + World.RealmRules.VoteDays;
+		++S.Reigns;
+		++World.RealmStats.Reigns;
+	}
+
+	// Une maison se vide, une autre se remplit : des serviteurs viennent, une famille retourne en ville.
+	void CrtPeopleMove(FSimWorld& World, int32 Country)
+	{
+		FSimWorld& Court = *World.Realm.Courts[Country]->World;
+		const FSimCountryState& S = World.Realm.States[Country];
+		const int32 N = CrtPeople(Court);
+		const FNpcRecord* Ruler = CrtLive(Court, S.Ruler);
+		if (N < World.RealmRules.CourtMin)
+		{
+			for (const FSimLocation& L : Court.Locations)
+			{
+				if (L.Kind != ELocationKind::House || L.Mouths > 0) { continue; }
+				int32 People = 0;
+				const FLocationId Home = L.Id;
+				FamilyArrives(Court, Home, People);
+				break;
+			}
+		}
+		else if (N > World.RealmRules.CourtMax)
+		{
+			FLocationId Out;
+			int32 Most = 0;
+			for (const FSimLocation& L : Court.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > Most && (!Ruler || L.Id != Ruler->State.Home)) { Most = L.Mouths; Out = L.Id; } }
+			if (Out.IsValid()) { FamilyLeaves(Court, Out); }
+		}
+	}
+}
+
+FSimCourt::FSimCourt() = default;
+FSimCourt::~FSimCourt() { Wait(); }                                // jamais detruire un monde qu'un autre fil calcule
+void FSimCourt::Wait() { if (Task.IsValid()) { Task.Wait(); Task = UE::Tasks::FTask(); } }
+
+void WaitCourts(const FSimWorld& World) { for (const TSharedPtr<FSimCourt>& C : World.Realm.Courts) { if (C.IsValid()) { C->Wait(); } } }
+
+const FSimWorld* CourtOf(const FSimWorld& World, int32 Country)
+{
+	if (!World.Realm.Courts.IsValidIndex(Country) || !World.Realm.Courts[Country].IsValid()) { return nullptr; }
+	World.Realm.Courts[Country]->Wait();
+	return World.Realm.Courts[Country]->World.Get();
+}
+
+TArray<FSimJobDef> MakeCourtJobs()
+{
+	TArray<FSimJobDef> Jobs;
+	auto Add = [&Jobs](const TCHAR* Name, int32 PerHundred, const TCHAR* Place, int32 MinAge, int32 MaxAge)
+	{
+		FSimJobDef& J = Jobs.AddDefaulted_GetRef();
+		J.Id.Value = Jobs.Num();
+		J.Name = Name;
+		J.WorkersPerHundred = PerHundred;
+		J.PlaceType = Place;
+		J.MinAgeYears = MinAge;
+		J.MaxAgeYears = MaxAge;
+		J.bTownPaid = true;                                        // tous vivent du tresor
+	};
+	// ORDRE FIGE : les Id sont dans la sauvegarde.
+	Add(TEXT("Councillor"), 12, TEXT("Market"), 25, 75);           // la salle du conseil : le grenier et le coffre y sont
+	Add(TEXT("Guard"), 18, TEXT("Barracks"), 18, 55);
+	Add(TEXT("Servant"), 24, TEXT("Stable"), 16, 65);
+	Add(TEXT("Chaplain"), 3, TEXT("Church"), 25, 75);
+	Add(TEXT("Healer"), 3, TEXT("Infirmary"), 20, 70);
+	return Jobs;
+}
+
+void CourtRules(const FSimWorld& V, int32 Country, FSimWorld& C)
+{
+	const int32 Capital = V.Realm.States[Country].Capital;
+	const FSimTown* Town = V.Towns.FindByPredicate([Capital](const FSimTown& T) { return T.Id == Capital; });
+	C.Town = V.Town;
+	if (Town) { C.Town.OriginMeters = FIntVector(Town->Meters.X, Town->Meters.Y, 0); }
+	C.WorldSeed = V.WorldSeed;
+	C.Params = V.Params;
+	C.Params.WorldSeed = V.WorldSeed;
+	// Les numeros de ville d'une cour partent du haut : ceux des villages partent du bas, ils ne se croisent jamais.
+	C.Params.TownId = NpcIdLayout::MaxTowns - 1 - (uint32)Country;
+	C.Rules = V.Rules; C.Social = V.Social; C.DailyLife = V.DailyLife; C.Catalog = V.Catalog;
+	C.Farm = V.Farm; C.Economy = V.Economy; C.Tenure = V.Tenure; C.Belief = V.Belief; C.Mind = V.Mind; C.Emotion = V.Emotion;
+	C.Bond = V.Bond; C.Service = V.Service; C.Couple = V.Couple; C.Health = V.Health; C.Family = V.Family; C.Talk = V.Talk;
+	C.Conflict = V.Conflict; C.Justice = V.Justice; C.Outlaw = V.Outlaw;
+	C.Countries = V.Countries; C.Schools = V.Schools; C.Weather = V.Weather;
+	C.Jobs = MakeCourtJobs();
+	C.Talk.bRecordTalks = false;
+	// Ni marche, ni atelier, ni seigneur, ni culte, ni pays dans le pays : un monde de la phase 9.
+	C.Craft.bEnabled = C.Market.bEnabled = C.Lord.bEnabled = C.TownRules.bEnabled = C.JourneyRules.bEnabled = C.Adventure.bEnabled = false;
+	C.CrisisRules.bEnabled = C.MintRules.bEnabled = C.School.bEnabled = C.FaithRules.bEnabled = C.RealmRules.bEnabled = false;
+}
+
+void CreateCourt(FSimWorld& World, int32 Country)
+{
+	FSimTown* Town = World.Towns.FindByPredicate([&](const FSimTown& T) { return T.Id == World.Realm.States[Country].Capital; });
+	if (!Town) { return; }
+	TSharedPtr<FSimCourt> Court = MakeShared<FSimCourt>();
+	Court->World = MakeUnique<FSimWorld>();
+	FSimWorld Rules;
+	CourtRules(World, Country, Rules);
+	FSimWorldConfig Config;
+	Config.Social = Rules.Social; Config.DailyLife = Rules.DailyLife; Config.Catalog = Rules.Catalog; Config.Jobs = Rules.Jobs;
+	Config.Farm = Rules.Farm; Config.Economy = Rules.Economy; Config.Tenure = Rules.Tenure; Config.Belief = Rules.Belief; Config.Mind = Rules.Mind; Config.Emotion = Rules.Emotion;
+	Config.Bond = Rules.Bond; Config.Service = Rules.Service; Config.Couple = Rules.Couple; Config.Health = Rules.Health; Config.Family = Rules.Family; Config.Talk = Rules.Talk;
+	Config.Conflict = Rules.Conflict; Config.Justice = Rules.Justice; Config.Outlaw = Rules.Outlaw;
+	Config.Craft = Rules.Craft; Config.Market = Rules.Market; Config.Lord = Rules.Lord; Config.OtherTowns = Rules.TownRules; Config.Journey = Rules.JourneyRules; Config.Adventure = Rules.Adventure;
+	Config.Crisis = Rules.CrisisRules; Config.Mint = Rules.MintRules; Config.School = Rules.School; Config.Faith = Rules.FaithRules; Config.Realm = Rules.RealmRules;
+	Config.Countries = Rules.Countries; Config.Schools = Rules.Schools; Config.Weather = Rules.Weather;
+	Config.Town = Rules.Town;
+	FPopulationGenParams P = Rules.Params;
+	P.Now = World.Now;
+	CreateSimWorld(*Court->World, P, World.Rules, (uint32)FMath::Max(3, World.RealmRules.CourtHomes), Config);
+	EnableDailyLife(*Court->World);
+	World.Realm.Courts[Country] = Court;
+	const int64 Purse = MoneyWithoutMint(*Court->World);           // la cour vivait deja de sa ville : rien ne nait ici
+	Town->Money -= Purse;
+	World.InitialMoneyTotal -= Purse;
+	FSimCountryState& S = World.Realm.States[Country];
+	S.Ruler = ChooseRuler(*Court->World, WhoDecides(S.Def.Regime, EMatter::Sovereign), FNpcId());
+	S.RulerSince = CrtToday(World) - CrtDraw(World, 1, (uint64)Country, 0, 10 * 365);   // il regnait deja
+	S.NextVote = S.RulerSince + World.RealmRules.VoteDays;
+	while (S.NextVote <= CrtToday(World)) { S.NextVote += World.RealmRules.VoteDays; }
+}
+
+void LaunchCourts(FSimWorld& World)
+{
+	const int32 Threads = World.RealmRules.Threads;
+	const FSimTime Target = World.Now;
+	TArray<TArray<FSimWorld*>> Groups;
+	Groups.SetNum(FMath::Max(1, Threads));
+	TArray<int32> GroupOf;
+	GroupOf.Init(INDEX_NONE, World.Realm.Courts.Num());
+	int32 Next = 0;
+	for (int32 c = 0; c < World.Realm.Courts.Num(); ++c)
+	{
+		if (!World.Realm.Courts[c].IsValid()) { continue; }
+		GroupOf[c] = Next++ % Groups.Num();
+		Groups[GroupOf[c]].Add(World.Realm.Courts[c]->World.Get());
+	}
+	for (int32 g = 0; g < Groups.Num(); ++g)
+	{
+		if (Groups[g].Num() == 0) { continue; }
+		if (Threads <= 0) { for (FSimWorld* W : Groups[g]) { AdvanceSimTo(*W, FMath::Max(W->Now, Target)); } continue; }
+		// Le fil ne touche que ces mondes-la : rien du village ne lui est donne, donc rien ne peut dependre de l'ordre des fils.
+		UE::Tasks::FTask Task = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Mine = Groups[g], Target]()
+		{
+			TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Court);
+			for (FSimWorld* W : Mine) { AdvanceSimTo(*W, FMath::Max(W->Now, Target)); }
+		}, UE::Tasks::ETaskPriority::BackgroundNormal);
+		for (int32 c = 0; c < World.Realm.Courts.Num(); ++c) { if (GroupOf[c] == g) { World.Realm.Courts[c]->Task = Task; } }
+	}
+}
+
+FNpcId ChooseRuler(const FSimWorld& Court, ERole By, FNpcId Previous)
+{
+	const FSimTime Now = Court.Now;
+	auto Able = [&](const FNpcRecord& R, int32 MinAge, int32 MaxAge) { const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(Now) : 0; return Age >= MinAge && Age <= MaxAge && R.Identity.Id != Previous && !FindHeld(Court, R.Identity.Id); };
+	auto Highest = [&](int32 MinAge, int32 MaxAge, TFunctionRef<int32(const FNpcRecord&)> Note)
+	{
+		FNpcId Best;
+		int32 Most = MIN_int32;
+		for (const FNpcRecord& R : Court.Population)
+		{
+			if (!Able(R, MinAge, MaxAge)) { continue; }
+			const int32 N = Note(R);
+			if (N > Most) { Most = N; Best = R.Identity.Id; }      // a egalite, l'ordre du tableau
+		}
+		return Best;
+	};
+	auto Talent = [&](const FNpcRecord& R) { return (PersonalityAt(Court, R, EPersonalityAxis::Honesty) + PersonalityAt(Court, R, EPersonalityAxis::Ambition) + PersonalityAt(Court, R, EPersonalityAxis::Sociability)) / 6; };
+
+	FNpcId Out;
+	if (By == ERole::Heir)
+	{
+		if (Previous.IsValid())
+		{
+			const FNpcRecord* Eldest = nullptr;                    // l'ainee ou l'aine des enfants, puis la loi des maisons
+			for (const FNpcRecord& R : Court.Population) { if ((R.Identity.Father == Previous || R.Identity.Mother == Previous) && CrtLive(Court, R.Identity.Id) && Able(R, 16, 70) && (!Eldest || R.Identity.BirthTime < Eldest->Identity.BirthTime)) { Eldest = &R; } }
+			if (Eldest) { return Eldest->Identity.Id; }
+			TArray<FNpcId> Heirs;
+			TArray<int32> Weights;
+			HeirsOf(Court, Previous, Heirs, Weights);
+			for (const FNpcId H : Heirs) { const FNpcRecord* R = CrtLive(Court, H); if (R && Able(*R, 16, 70)) { return H; } }
+		}
+		else { Out = Highest(25, 60, [&](const FNpcRecord& R) { return -(int32)FMath::Min<uint32>(R.State.Home.Value, 100000); }); }   // au depart : la premiere maison
+	}
+	else if (By == ERole::Clergy) { Out = Highest(30, 80, [&](const FNpcRecord& R) { return 2 * ValueAt(Court, R, ESimValue::Faith) + PersonalityAt(Court, R, EPersonalityAxis::Discipline) + PersonalityAt(Court, R, EPersonalityAxis::Honesty) / 2; }); }
+	else if (By == ERole::Elders) { Out = Highest(25, 60, [&](const FNpcRecord& R) { return 2 * PersonalityAt(Court, R, EPersonalityAxis::Courage) + PersonalityAt(Court, R, EPersonalityAxis::Discipline) + PersonalityAt(Court, R, EPersonalityAxis::Aggressiveness); }); }
+	if (Out.IsValid()) { return Out; }
+
+	// Les notables votent, chacun une voix. C'est aussi le recours quand une lignee s'eteint.
+	TArray<int32> Votes;
+	Votes.SetNumZeroed(Court.Population.Num());
+	for (const FNpcRecord& V : Court.Population)
+	{
+		if (!IsSimulatedNpc(V) || V.GetAgeYears(Now) < 25) { continue; }
+		int32 Best = INDEX_NONE, Most = MIN_int32;
+		for (int32 i = 0; i < Court.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = Court.Population[i];
+			if (!Able(R, 25, 70)) { continue; }
+			const int32 N = (R.Identity.Id == V.Identity.Id ? 20 + PersonalityAt(Court, V, EPersonalityAxis::Ambition) / 2 : GetOpinion(Court, V.Identity.Id, R.Identity.Id, Now)) + Talent(R);
+			if (N > Most) { Most = N; Best = i; }
+		}
+		if (Best != INDEX_NONE) { ++Votes[Best]; }
+	}
+	int32 Win = INDEX_NONE;
+	for (int32 i = 0; i < Votes.Num(); ++i) { if (Votes[i] > 0 && (Win == INDEX_NONE || Votes[i] > Votes[Win])) { Win = i; } }
+	if (Win != INDEX_NONE) { return Court.Population[Win].Identity.Id; }
+	return Highest(16, 90, [&](const FNpcRecord& R) { return R.GetAgeYears(Now); });
+}
+
+int32 TreasuryPerMille(const FSimWorld& Court)
+{
+	const FSimLocation* Hall = FindLocation(Court, Court.Eco.Hall);
+	return Hall ? (int32)FMath::Clamp<int64>(Hall->Money * CrtOne / CrtNormal(Court), -100000, 100000) : 0;
+}
+
+void CourtDay(FSimWorld& World, int32 Country, const FSimDate& Date)
+{
+	if (!World.Realm.Courts.IsValidIndex(Country) || !World.Realm.Courts[Country].IsValid()) { return; }
+	FSimWorld& Court = *World.Realm.Courts[Country]->World;
+	FSimCountryState& S = World.Realm.States[Country];
+	const FRealmRules& X = World.RealmRules;
+	const int32 Today = CrtToday(World);
+	const ERole By = WhoDecides(S.Def.Regime, EMatter::Sovereign);
+
+	// 1) Qui regne ?
+	if (!CrtLive(Court, S.Ruler) || FindHeld(Court, S.Ruler))
+	{
+		const FNpcId Next = ChooseRuler(Court, By, S.Ruler);
+		if (Next.IsValid()) { CrtCrown(World, Country, Next, RoleName(By)); }
+	}
+	else if (By == ERole::Notables && Today >= S.NextVote)
+	{
+		++World.RealmStats.Votes;
+		const FNpcId Next = ChooseRuler(Court, By, FNpcId());      // il peut se succeder a lui-meme
+		if (Next.IsValid() && Next != S.Ruler) { CrtCrown(World, Country, Next, TEXT("un vote")); }
+		else { S.NextVote = Today + X.VoteDays; }
+	}
+	else if (By == ERole::Elders && Date.DayOfYear == 60 && CrtDraw(World, 2, (uint64)Country, (uint64)Today) < 400)
+	{
+		const FNpcRecord* Rival = nullptr;
+		int32 Most = X.DuelAmbition;
+		for (const FNpcRecord& R : Court.Population)
+		{
+			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(Court.Now) : 0;
+			if (Age < 20 || Age > 50 || R.Identity.Id == S.Ruler || IsBedridden(Court, R.Identity.Id) || FindHeld(Court, R.Identity.Id)) { continue; }
+			const int32 N = PersonalityAt(Court, R, EPersonalityAxis::Ambition) - GetOpinion(Court, R.Identity.Id, S.Ruler, Court.Now) / 2;
+			if (N > Most) { Most = N; Rival = &R; }
+		}
+		const FNpcId Who = Rival ? Rival->Identity.Id : FNpcId();
+		if (Who.IsValid() && IsAllowedTarget(Court, Who, S.Ruler, EViolenceKind::Assault) && !IsBedridden(Court, S.Ruler))
+		{
+			++World.RealmStats.Duels;
+			// Des batons, devant les anciens : on cherche un chef, pas un mort.
+			const EFightEnd End = FightNow(Court, Who, S.Ruler, CrtLive(Court, S.Ruler)->State.Home, EFightIntent::Duel, EFightWeapon::Stick, EFightWeapon::Stick, false);
+			if ((End == EFightEnd::BFled || End == EFightEnd::BYielded || End == EFightEnd::BDown || End == EFightEnd::BDead) && CrtLive(Court, Who)) { CrtCrown(World, Country, Who, TEXT("un defi gagne")); }
+		}
+	}
+	FSimLocation* Hall = SimStock::Find(Court, Court.Eco.Hall);
+	if (Hall && Today % 7 == 0)                                    // la table du palais : qui y vit y mange
+	{
+		for (FSimLocation& L : Court.Locations)
+		{
+			if (L.Kind != ELocationKind::House || L.Mouths == 0 || CountHomeFood(Court, L).DaysLeft >= 10) { continue; }
+			SimStock::Move(Court, *Hall, L, Court.Eco.Crop[(int32)ECrop::Wheat], FMath::Max(1, L.Mouths * Court.Economy.FoodGramsPerDay * 14 / 1000));
+		}
+	}
+	if (Date.DayOfMonth != 1) { return; }
+
+	// 2) Une fois par mois : le tresor, le grain, les gens.
+	const int32 Town = World.Towns.IndexOfByPredicate([&S](const FSimTown& T) { return T.Id == S.Capital; });
+	if (!Hall || Town == INDEX_NONE) { return; }
+	const int64 Normal = CrtNormal(Court);
+	if (Court.MoneyAway > 0) { CrtMove(Court, Court.MoneyAway, World, World.Towns[Town].Money, Court.MoneyAway); }   // ceux qui sont partis vivent en ville
+	int64 Payers = 0;
+	for (int32 t = 0; t < World.Towns.Num(); ++t) { Payers += World.Towns[t].Country == S.Def.Id || t == Town ? FMath::Max(1, World.Towns[t].People) : 0; }
+	for (int32 t = 0; t < World.Towns.Num(); ++t)                  // l'impot du pays : c'est lui que la loi change
+	{
+		if (World.Towns[t].Country != S.Def.Id && t != Town) { continue; }
+		int64 Part = Normal * S.Def.HomeTax * X.LevyPerPoint / CrtOne * FMath::Max(1, World.Towns[t].People) / FMath::Max<int64>(1, Payers);
+		if (t == Town) { Part = FMath::Max<int64>(Part, Normal * X.FloorPerMille / CrtOne - Hall->Money); }
+		Part = FMath::Clamp<int64>(Part, 0, FMath::Max<int64>(0, World.Towns[t].Money / 50));
+		World.RealmStats.Levy += Part;
+		CrtMove(World, World.Towns[t].Money, Court, Hall->Money, Part);
+	}
+	if (Hall->Money > Normal * X.RichPerMille / CrtOne)
+	{
+		const int64 Extra = (Hall->Money - Normal * X.RichPerMille / CrtOne) / 3;   // un mur, une fete : l'argent retourne en ville
+		World.RealmStats.Spent += Extra;
+		CrtMove(Court, Hall->Money, World, World.Towns[Town].Money, Extra);
+	}
+	for (FSimLocation& L : Court.Locations)                        // les gens de la cour aussi depensent leurs gages
+	{
+		const int64 Keep = (int64)(L.Kind == ELocationKind::House ? Court.Economy.StartPursePerMouth * L.Mouths : Court.Economy.StartShopBox) * X.HomeRich;
+		if (L.Id == Hall->Id || L.Money <= Keep) { continue; }
+		const int64 Extra = (L.Money - Keep) / 3;
+		World.RealmStats.Spent += Extra;
+		CrtMove(Court, L.Money, World, World.Towns[Town].Money, Extra);
+	}
+	const int32 People = CrtPeople(Court);
+	const FGoodIndex Wheat = Court.Eco.Crop[(int32)ECrop::Wheat];
+	CrtBuy(World, Court, *Hall, Town, Wheat, (int32)((int64)People * Court.Economy.FoodGramsPerDay * X.GrainDays / 1000) - SimStock::Count(*Hall, Wheat));
+	CrtBuy(World, Court, *Hall, Town, Court.Eco.Wood, People * Court.Economy.WoodPer100MouthsDay * X.GrainDays / 100 - SimStock::Count(*Hall, Court.Eco.Wood));
+	CrtPeopleMove(World, Country);
+}
+
+FString DescribeCourt(const FSimWorld& World, FName Id)
+{
+	const int32 c = FindCountryState(World, Id);
+	const FSimWorld* Court = CourtOf(World, c);
+	if (!Court) { return TEXT("Cour : trop loin, elle n'est pas simulee"); }
+	const FSimCountryState& S = World.Realm.States[c];
+	const FNpcRecord* R = CrtLive(*Court, S.Ruler);
+	int32 Starved = 0;
+	for (const FChronicleEntry& E : Court->Chronicle) { Starved += E.Type == EChronicleType::Famine ? 1 : 0; }
+	const FSimLocation* Hall = FindLocation(*Court, Court->Eco.Hall);
+	FString Text = FString::Printf(TEXT("Cour : %d personnes, tresor %lld deniers (%d pour mille de l'ordinaire), grain %d kg, %d griefs, %d projets, %lld affaires, %d morts de faim"),
+		CrtPeople(*Court), Hall ? (long long)Hall->Money : 0ll, Hall ? TreasuryPerMille(*Court) : 0, Hall ? SimStock::Count(*Hall, Court->Eco.Crop[(int32)ECrop::Wheat]) : 0,
+		Court->Grievances.Num(), Court->Plots.Num(), (long long)Court->JusticeStats.Opened, Starved);
+	if (R)
+	{
+		Text += FString::Printf(TEXT(" ; regne %u, %d ans, depuis %d ans (foi %d, honneur %d, argent %d, durete %+d), choisi par %s"), S.Ruler.Value, R->GetAgeYears(Court->Now), (CrtToday(World) - S.RulerSince) / 365,
+			ValueAt(*Court, *R, ESimValue::Faith), ValueAt(*Court, *R, ESimValue::Honour), ValueAt(*Court, *R, ESimValue::Money), PersonalityAt(*Court, *R, EPersonalityAxis::Aggressiveness),
+			RoleName(WhoDecides(S.Def.Regime, EMatter::Sovereign)));
+	}
+	return Text;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCrisis.cpp` (modifié)

La couronne prend sa part de l'impôt ; une émeute envoie un messager.

```diff
--- avant
+++ apres
@@ -199,4 +199,5 @@
 		const FNpcId Leader = Who[Order[0]];
 		World.Crisis.LastRiotDay = Today;
+		RealmReport(World, EMail::Riot, 1);                        // un messager part
 		++World.Crisis.Riots;
 		World.Crisis.LastSize = Size;
@@ -351,4 +352,5 @@
 	PayMoney(From, *Hall, Pay);
 	World.CrisisStats.Taxes[(int32)Kind] += Pay;
+	RealmTaxed(World, Pay);                                        // phase 11B : la couronne en prendra sa part en janvier
 	return Pay;
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCult.cpp` (modifié)

La durée de l'asile vient de la loi.

```diff
--- avant
+++ apres
@@ -426,5 +426,5 @@
 	if (CltDraw(World, 3, Accused.Value, Case) >= Run || CltDraw(World, 4, Accused.Value, Case) >= Open) { return false; }
 	++World.FaithStats.Asylum;
-	HoldNpc(World, Accused, ESentence::Asylum, World.FaithRules.AsylumDays, Case);
+	HoldNpc(World, Accused, ESentence::Asylum, AsylumDays(World), Case);
 	return true;
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

Une mort de faim envoie un messager ; le contrôle du monde visite aussi les cours.

```diff
--- avant
+++ apres
@@ -594,4 +594,5 @@
 				World.EmotionHoldNpc = PrevHold;
 				KillNpc(World, Event.Primary, EChronicleType::Famine);
+				RealmReport(World, EMail::Hunger, 1);
 				return;                                        // plus rien a choisir
 			}
@@ -978,5 +979,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateFaith(World, OutError)) { return false; }
+	if (!ValidateFaith(World, OutError) || !ValidateRealm(World, OutError)) { return false; }
 	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidateTowns(World, OutError) || !ValidateJourneys(World, OutError) || !ValidateAdventure(World, OutError) || !ValidatePlayers(World, OutError) || !ValidatePlayerTrade(World, OutError)) { return false; }
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

L'appel de chaque nuit.

```diff
--- avant
+++ apres
@@ -829,4 +829,5 @@
 	PlayerTradeDay(World);                                     // phase 10E : prets, taches et ateliers des joueurs
 	SchoolVillageDay(World, Date);                             // phase 10C : l'ecole
+	RealmVillageDay(World, Date);                              // phase 11B : les cours, les lois, les voisins
 	FaithVillageDay(World, Date);                              // phase 11A : la foi, le clerge, la ceremonie du jour de repos
 	OutlawVillageDay(World);                                   // phase 9C : haro, camps
```

### `Source/VoxelAISimulationModule/Private/Sim/SimJourney.cpp` (modifié)

Un péage plus cher chez un voisin fâché.

```diff
--- avant
+++ apres
@@ -213,5 +213,5 @@
 		{
 			const FSimTown& T = World.Towns[Bests[k].Town];
-			const int64 Toll = Stake * (T.Country != World.Country ? CountryOf(World).Toll : 0) / JnyOne;
+			const int64 Toll = Stake * (T.Country != World.Country ? RealmOn(World) ? TollInto(World, T.Country) : CountryOf(World).Toll : 0) / JnyOne;
 			const int64 Gain = Bests[k].Out + Bests[k].Back - DayCost * 2 * JnyDays(World, T.RoadM) - Toll - Stake * Risk / JnyOne;
 			if (Gain > Plan.Gain) { Plan.Gain = Gain; Plan.Town = Bests[k].Town; Plan.Out = Bests[k].OutGood; Plan.Back = Bests[k].BackGood; }
@@ -391,5 +391,5 @@
 			const TSharedPtr<const FCountryBook> Book = World.Countries.IsValid() ? World.Countries : LoadDefaultCountries();
 			const FCountryDef* Def = Book.IsValid() ? Book->List.FindByPredicate([&T](const FCountryDef& C) { return C.Id == T.Country; }) : nullptr;
-			const int64 Toll = FMath::Clamp<int64>(Worth * (Def ? Def->Toll : 0) / JnyOne, 0, FMath::Max<int64>(0, Cart->Money));
+			const int64 Toll = FMath::Clamp<int64>(Worth * (RealmOn(World) ? TollInto(World, T.Country) : Def ? Def->Toll : 0) / JnyOne, 0, FMath::Max<int64>(0, Cart->Money));
 			Cart->Money -= Toll;
 			T.Money += Toll;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimJustice.cpp` (modifié)

Le régime désigne le juge ; les peines d'un procès d'hérésie.

```diff
--- avant
+++ apres
@@ -370,4 +370,12 @@
 			Days = 90;
 			break;
+		case EFactType::Heresy:                                 // phase 11B : la mort seulement pour qui a deja ete condamne deux fois
+		{
+			int32 Before = 0;
+			for (const FSimCase& O : World.Cases) { Before += O.Fact == EFactType::Heresy && O.Accused == C->Accused && O.Verdict == (uint8)EVerdict::Guilty ? 1 : 0; }
+			Kind = Before >= 2 && Severity >= 900 ? ESentence::Death : Severity < 350 ? ESentence::Warning : Severity < 600 ? ESentence::Penance : Severity < 850 ? ESentence::Fine : ESentence::Banish;
+			World.RealmStats.HeresyWrong += IsHunted(World, *A) ? 0 : 1;
+			break;
+		}
 		default:
 			Kind = C->Grave || Severity >= 600 ? ESentence::Jail : ESentence::Fine;
@@ -390,4 +398,5 @@
 		for (FSimGrievance& G : World.Grievances) { if ((G.Holder == C->Victim || G.Holder == C->Plaintiff) && G.Target == Accused) { G.Force = (int16)(G.Force * 6 / 10); } }   // il a obtenu quelque chose
 		JstProclaim(World, *C, Kind == ESentence::Pillory || Kind == ESentence::Death);
+		if (Kind == ESentence::Warning || Kind == ESentence::Penance) { JstRelease(World, Accused); return; }
 		if (Kind != ESentence::Restore && Kind != ESentence::Fine && SeekAsylum(World, Accused, CaseId)) { return; }   // phase 11A
 		JstExecute(World, CaseId, Days);
@@ -734,4 +743,17 @@
 	};
 	if (!FindOffice(World, EOffice::Provost).IsValid()) { Fill(EOffice::Provost, true); }
+	if (RealmOn(World) && !FindOffice(World, EOffice::Judge).IsValid())   // phase 11B : le regime designe le juge
+	{
+		const FNpcId Named = RoleHolder(World, WhoDecides(CountryOf(World).Regime, EMatter::HighJustice));
+		const FNpcRecord* N = JstLive(World, Named);
+		if (N && N->GetAgeYears(World.Now) >= 20 && N->GetAgeYears(World.Now) <= 70 && !FindHeld(World, Named) && !World.Offices.ContainsByPredicate([Named](const FSimOffice& O) { return O.Npc == Named; }))
+		{
+			FSimOffice O;
+			O.Npc = Named;
+			O.Office = (uint8)EOffice::Judge;
+			O.SinceDay = JstToday(World);
+			World.Offices.Add(O);
+		}
+	}
 	if (!FindOffice(World, EOffice::Judge).IsValid()) { Fill(EOffice::Judge, false); }
 	int32 Have = 0;
@@ -794,5 +816,5 @@
 	World.Cases.Add(MoveTemp(C));
 	++World.JusticeStats.Opened;
-	++World.JusticeStats.ByKind[Fact == EFactType::Killed ? 0 : Fact == EFactType::SetFire ? 1 : Fact == EFactType::Struck ? 2 : Fact == EFactType::Sabotaged ? 3 : 4];
+	if (Fact != EFactType::Heresy) { ++World.JusticeStats.ByKind[Fact == EFactType::Killed ? 0 : Fact == EFactType::SetFire ? 1 : Fact == EFactType::Struck ? 2 : Fact == EFactType::Sabotaged ? 3 : 4]; }
 	return World.LastCaseId;
 }
@@ -923,5 +945,5 @@
 	static const TCHAR* Kinds[] = { TEXT("temoin direct"), TEXT("oui-dire"), TEXT("indice"), TEXT("conflit connu"), TEXT("alibi"), TEXT("nomme par l'accuse"), TEXT("aveu"), TEXT("se retracte"), TEXT("pot-de-vin") };
 	static const TCHAR* Verdicts[] = { TEXT("en cours"), TEXT("coupable"), TEXT("relache"), TEXT("sans preuve") };
-	static const TCHAR* Penalties[] = { TEXT("aucune"), TEXT("rendre"), TEXT("amende"), TEXT("pilori"), TEXT("cachot"), TEXT("bannissement"), TEXT("mort"), TEXT("garde"), TEXT("asile") };
+	static const TCHAR* Penalties[] = { TEXT("aucune"), TEXT("rendre"), TEXT("amende"), TEXT("pilori"), TEXT("cachot"), TEXT("bannissement"), TEXT("mort"), TEXT("garde"), TEXT("asile"), TEXT("avertissement"), TEXT("penitence") };
 	static_assert(UE_ARRAY_COUNT(Kinds) == (int32)EDepositionKind::Count && UE_ARRAY_COUNT(Verdicts) == (int32)EVerdict::Count && UE_ARRAY_COUNT(Penalties) == (int32)ESentence::Count, "un nom par valeur");
 	const FSimCase* C = FindCase(World, Id);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPersecution.cpp` (nouveau fichier)

Ce qu'une loi contre une religion fait aux gens.

```diff
--- avant
+++ apres
@@ -0,0 +1,215 @@
+#include "Sim/SimRealm.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Random/SimSeed.h"
+
+// Phase 11B : une loi vise une religion. Ce fichier calcule ce qu'elle fait aux gens, et rien d'autre : ce qu'on en voit,
+// ce sont des metiers perdus, des voisins qui parlent, des familles qui partent. Aucun texte ne lui donne raison.
+// Bornes : jamais un moins de 16 ans, jamais une torture de plus que la phase 9, jamais a l'initiative du ki. Noms prefixes "Hun".
+namespace
+{
+	constexpr int32 HunOne = 1000;
+	int32 HunToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 HunDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Realm), 200 + Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	FSimFaith* HunFaith(FSimWorld& World, const FNpcRecord& R)
+	{
+		const int32 At = (int32)(&R - World.Population.GetData());
+		return World.Faiths.IsValidIndex(At) ? &World.Faiths[At] : nullptr;
+	}
+
+	bool HunHides(const FSimWorld& World, const FNpcRecord& R) { const FSimFaith* F = FaithOf(World, R); return F && F->Has(FaithFlag::Hides); }
+
+	/** Un adulte de chaque maison voisine : le plus vieux. */
+	void HunNeighbours(const FSimWorld& World, FLocationId Home, TArray<FNpcId>& Out)
+	{
+		const int32 At = (int32)Home.Value - 1;
+		if (!World.NeighboursOfLocation.IsValidIndex(At)) { return; }
+		for (const int32 N : World.NeighboursOfLocation[At])
+		{
+			const FNpcRecord* Best = nullptr;
+			for (const FNpcRecord& R : World.Population)
+			{
+				if (!IsSimulatedNpc(R) || R.State.Home != World.Locations[N].Id || R.GetAgeYears(World.Now) < 18) { continue; }
+				if (!Best || R.Identity.BirthTime < Best->Identity.BirthTime) { Best = &R; }
+			}
+			if (Best) { Out.Add(Best->Identity.Id); }
+		}
+	}
+
+	bool HunLeave(FSimWorld& World, FNpcId Who, const TCHAR* How)
+	{
+		const FNpcRecord* R = World.FindNpc(Who);
+		if (!R || IsNoble(World, *R)) { return false; }
+		const FLocationId Home = R->State.Home;
+		const int32 Age = R->GetAgeYears(World.Now);
+		if (!FamilyLeaves(World, Home)) { return false; }          // toute la maison ensemble : aucun enfant n'est separe des siens
+		World.RealmStats.Hunt = FString::Printf(TEXT("jour %d : la famille de %u (%d ans) quitte le village a cause de sa foi, %s."), HunToday(World), Who.Value, Age, How);
+		return true;
+	}
+}
+
+bool IsHunted(const FSimWorld& World, const FNpcRecord& R)
+{
+	if (!RealmOn(World) || World.Realm.Here.Hunted <= 0 || !IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { return false; }
+	const FSimFaith* F = FaithOf(World, R);
+	return F && SchoolDef(World, F->School) && (uint8)PowerOfSchool(World, F->School) == World.Realm.Here.Target;
+}
+
+bool IsTradeClosedTo(const FSimWorld& World, const FNpcRecord& R, const FSimJobDef& Job)
+{
+	// Les metiers payes par la halle. Pas ceux dont le village ne peut pas se passer.
+	return RealmOn(World) && World.Realm.Here.Hunted >= Persecute::ClosedTrades && Job.bTownPaid && !Job.bEssential && IsHunted(World, R) && !HunHides(World, R);
+}
+
+void PersecutionLaw(FSimWorld& World, int32 From, int32 To)
+{
+	const FSimRealm& M = World.Realm;
+	if (To > From && !MayStartReligiousHostility(World, SchoolByName(World, M.States[M.Mine].School))) { ++World.RealmStats.KiHunts; }
+	if (To <= 0)
+	{
+		for (FSimFaith& F : World.Faiths) { F.Flags = (uint8)(F.Flags & ~(FaithFlag::Hides | FaithFlag::Stood)); }   // on n'a plus a se cacher
+		return;
+	}
+	if (To <= From) { return; }
+	TArray<FNpcId> Fired;
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		FSimFaith* F = IsHunted(World, R) ? HunFaith(World, R) : nullptr;
+		if (!F) { continue; }
+		const FNpcId Id = R.Identity.Id;
+		AddFeeling(World, Id, EEmotion::Fear, 120 + 60 * To, EFeelingCause::Danger, 0);
+		// Certains en sortent plus croyants : +5 a +15, selon le courage. Une fois par persecution.
+		const int32 Courage = PersonalityAt(World, R, EPersonalityAxis::Courage);
+		if (!F->Has(FaithFlag::Stood) && HunDraw(World, 1, Id.Value, (uint64)HunToday(World), 199) < 100 + Courage)
+		{
+			F->Flags |= FaithFlag::Stood;
+			DriftFaith(World, Id, 5 + (Courage + 100) / 20);
+		}
+		const FSimJobDef* Job = FindJob(World, R.State.Job);
+		if (Job && IsTradeClosedTo(World, R, *Job)) { Fired.Add(Id); }
+	}
+	for (const FNpcId Id : Fired)
+	{
+		FNpcRecord* R = World.FindNpc(Id);                         // il finit sa journee ; demain, on ne veut plus de lui
+		R->State.Job = FJobId();
+		World.Offices.RemoveAll([Id](const FSimOffice& O) { return O.Npc == Id; });
+		AddFeeling(World, Id, EEmotion::Anger, 400, EFeelingCause::Wronged, 0);
+		++World.RealmStats.LostJobs;
+	}
+}
+
+bool Denounce(FSimWorld& World, FNpcId By, FNpcId Whom)
+{
+	const FNpcRecord* B = World.FindNpc(By);
+	const FNpcRecord* W = World.FindNpc(Whom);
+	if (!RealmOn(World) || World.Realm.Here.Hunted <= 0 || !B || !W || By == Whom || !IsSimulatedNpc(*B) || !IsSimulatedNpc(*W) || W->GetAgeYears(World.Now) < 16 || B->GetAgeYears(World.Now) < 16) { return false; }
+	const FSimFaith* F = FaithOf(World, *B);
+	if (!F || !MayStartReligiousHostility(World, F->School)) { return false; }   // la meme regle, au meme endroit
+	++World.RealmStats.Denounced;
+	AddGrievance(World, Whom, By, EGrievanceCause::Threat, 350);
+	const int32 Level = World.Realm.Here.Hunted;
+	if (Level == Persecute::Exile && IsHunted(World, *W))
+	{
+		if (HunLeave(World, Whom, TEXT("chassee apres une denonciation"))) { ++World.RealmStats.Exiled; return true; }
+	}
+	if (Level < Persecute::Heresy) { return true; }
+	// Une affaire comme une autre : un plaignant, des temoins qui ont vu ou non, un juge. Jamais « grave » : pas de torture.
+	const FNpcId Priest = FindClergy(World);
+	const FNpcId Offended = Priest.IsValid() && Priest != Whom ? Priest : By;
+	const FLocationId Home = W->State.Home;
+	const int32 Today = HunToday(World);
+	WitnessFact(World, By, EFactType::Heresy, Whom, Offended.Value);
+	TArray<FNpcId> Around;
+	HunNeighbours(World, Home, Around);
+	if (IsHunted(World, *W)) { for (const FNpcId N : Around) { if (N != By && HunDraw(World, 2, N.Value, Whom.Value) < World.RealmRules.SeenPerMille) { WitnessFact(World, N, EFactType::Heresy, Whom, Offended.Value); } } }
+	const FSimLocation* L = FindLocation(World, Home);
+	if (OpenCase(World, EFactType::Heresy, Offended, By, Home, L ? FIntPoint(L->PositionMeters.X, L->PositionMeters.Y) : FIntPoint::ZeroValue, Today, 0, false) != 0) { ++World.RealmStats.Heresy; }
+	return true;
+}
+
+void PersecutionMonth(FSimWorld& World)
+{
+	if (!RealmOn(World) || World.Realm.Here.Hunted <= 0) { return; }
+	const FRealmRules& X = World.RealmRules;
+	const int32 Level = World.Realm.Here.Hunted, Today = HunToday(World), Month = SimCalendar::ToDate(World.Now).Month;
+	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+	const uint8 Official = SchoolByName(World, World.Realm.States[World.Realm.Mine].School);
+	TArray<bool> Taxed;
+	Taxed.SetNumZeroed(World.Locations.Num());
+	for (int32 i = 0; i < World.Population.Num(); ++i)             // personne n'est ajoute dans cette boucle
+	{
+		if (!IsHunted(World, World.Population[i])) { continue; }
+		const FNpcId Id = World.Population[i].Identity.Id;
+		const FLocationId Home = World.Population[i].State.Home;
+		const int32 At = (int32)Home.Value - 1;
+		const bool bHides = HunHides(World, World.Population[i]);
+		if (!bHides && Taxed.IsValidIndex(At) && !Taxed[At] && Hall)
+		{
+			Taxed[At] = true;
+			FSimLocation& L = World.Locations[At];
+			const int64 Part = FMath::Max<int64>(0, L.Money - (int64)World.Economy.StartPursePerMouth * L.Mouths / 4) * X.HuntTax / HunOne;   // jamais ce qui sert a manger
+			PayMoney(L, *Hall, Part);
+			World.RealmStats.HuntTax += Part;
+		}
+		if ((int32)(Id.Value % 12) != Month) { continue; }           // une fois par an, chacun y repense
+
+		const FNpcRecord& R = World.Population[i];
+		const FSimFaith* F = FaithOf(World, R);
+		const int32 Courage = PersonalityAt(World, R, EPersonalityAxis::Courage), Fear = EmotionLevel(World, R, EEmotion::Fear);
+		TArray<FNpcId> Around;
+		HunNeighbours(World, Home, Around);
+		int32 Score[4];                                             // tenir, se cacher, se convertir, fuir
+		Score[0] = 3 * F->Faith + 2 * Courage + ValueAt(World, R, ESimValue::Honour) + (bHides ? -100 : 0);
+		Score[1] = 260 - 2 * Courage + Fear / 4 + 40 * Level;
+		Score[2] = Level >= Persecute::Convert ? 260 - 3 * F->Faith + 40 * Level - Courage : MIN_int32 / 2;
+		Score[3] = Level >= Persecute::Convert ? 60 * Level + Fear / 4 + (FindParcel(World, Home) ? -250 : 60) : MIN_int32 / 2;
+		int32 Best = 0;
+		for (int32 k = 0; k < 4; ++k) { Score[k] += HunDraw(World, 10 + (uint64)k, Id.Value, (uint64)Today, 200); if (Score[k] > Score[Best]) { Best = k; } }
+		if (Best == 3)
+		{
+			FNpcId Friend;                                          // quelqu'un prete une charrette, et se tait
+			for (const FNpcId N : Around) { const FNpcRecord* O = World.FindNpc(N); if (GetOpinion(World, N, Id, World.Now) >= 35 && ValueAt(World, *O, ESimValue::Honour) >= 45) { Friend = N; break; } }
+			if ((Friend.IsValid() || HunDraw(World, 3, Id.Value, (uint64)Today) < 300) && HunLeave(World, Id, Friend.IsValid() ? TEXT("de nuit, avec l'aide d'un voisin") : TEXT("seule")))
+			{
+				World.RealmStats.HelpedFlee += Friend.IsValid() ? 1 : 0;
+				continue;
+			}
+			Best = 1;
+		}
+		FSimFaith* Mine = HunFaith(World, R);
+		if (Best == 2)
+		{
+			if (ConsiderSchool(World, Id, Official, 100000)) { ++World.RealmStats.Converted; continue; }
+			Best = 1;                                               // le pretre ne se convertit pas
+		}
+		if (Best == 1 && !bHides) { Mine->Flags |= FaithFlag::Hides; ++World.RealmStats.Hid; }
+		if (Best == 0) { Mine->Flags = (uint8)(Mine->Flags & ~FaithFlag::Hides); ++World.RealmStats.Stood; }
+
+		// Les voisins. Celui qui se cache n'est vu que parfois.
+		for (const FNpcId N : Around)
+		{
+			const FNpcRecord* O = World.FindNpc(N);
+			const FSimFaith* OF = FaithOf(World, *O);
+			if (!OF || (uint8)PowerOfSchool(World, OF->School) == World.Realm.Here.Target) { continue; }
+			if (Mine->Has(FaithFlag::Hides) && HunDraw(World, 4, N.Value, Id.Value * 400ull + (uint64)(Today / 365)) >= X.SeenPerMille) { continue; }
+			const int32 Likes = GetOpinion(World, N, Id, World.Now), Honour = ValueAt(World, *O, ESimValue::Honour);
+			if (Mine->Has(FaithFlag::Hides) && ValueAt(World, *O, ESimValue::Money) >= 65 && Honour <= 40 && Likes < 30
+				&& !World.Blackmails.ContainsByPredicate([&](const FSimBlackmail& B) { return B.By == N && B.Payer == Id; }))
+			{
+				World.Blackmails.Add({ N, Id, Today + 1, Today + 1 + 365 });   // il vend son silence
+				++World.RealmStats.Profited;
+				break;
+			}
+			const int32 Zeal = -3 * Likes + 3 * (OF->Faith - 50) + 2 * (50 - Honour) + PersonalityAt(World, *O, EPersonalityAxis::Aggressiveness) + HunDraw(World, 5, N.Value, (uint64)Today, 150);
+			if (Zeal > World.RealmRules.DenounceFrom && Denounce(World, N, Id)) { break; }
+		}
+	}
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlaces.cpp` (modifié)

Un métier fermé à une religion n'est plus proposé.

```diff
--- avant
+++ apres
@@ -496,5 +496,5 @@
 		for (int32 JobIndex = 0; JobIndex < NumJobs; ++JobIndex)
 		{
-			if (Workers[JobIndex] < Capacity[JobIndex] && PlacesIsEligible(World.Jobs[JobIndex], Age))
+			if (Workers[JobIndex] < Capacity[JobIndex] && PlacesIsEligible(World.Jobs[JobIndex], Age) && !IsTradeClosedTo(World, Record, World.Jobs[JobIndex]))
 			{
 				Open.Add(JobIndex);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlayerTrade.cpp` (modifié)

Un habitant ne fait plus porter au joueur ce qu'il refuserait d'acheter.

```diff
--- avant
+++ apres
@@ -413,5 +413,13 @@
 		if (!W.Good.IsValid() || World.Catalog->Good(W.Good).WeightG <= 0 || (Best && W.Urgency <= Best->Urgency)) { continue; }
 		const FMarketFind F = MarketFind(World, Employer, W.Good, false);
-		if (F.Offer > 0 && F.Place != Employer && L->Money >= F.Ask) { Best = &W; From = F.Place; }
+		if (F.Offer <= 0 || F.Place == Employer) { continue; }
+		// Il ne fait pas porter ce qu'il refuserait d'acheter : le premier prix demande, il le paierait ; et l'autre veut bien lui vendre.
+		const int64 First = FMath::DivideAndRoundUp<int64>((int64)F.Ask * World.Market.AskPerMille, PtrOne);
+		if (BuyerLimit(World, W.Good, W.Urgency) < First || L->Money < 2 * First) { continue; }
+		const FSimLocation* Shop = FindLocation(World, F.Place);
+		const FNpcRecord* Seller = Shop ? PtrKeeper(World, *Shop) : nullptr;
+		if (Seller && GetOpinion(World, Seller->Identity.Id, Keeper->Identity.Id, World.Now) <= World.Market.RefuseOpinion) { continue; }
+		Best = &W;
+		From = F.Place;
 	}
 	if (!Best) { return false; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlot.cpp` (modifié)

Un pays qui surveille les armes a moins de couteaux dehors.

```diff
--- avant
+++ apres
@@ -84,5 +84,5 @@
 		}
 		if (bKill) { return bBlade ? EFightWeapon::Blade : bTool && Draw < 400 ? EFightWeapon::Tool : EFightWeapon::Knife; }   // un couteau, chaque maison en a un
-		if (Draw >= 1000 - World.Conflict.Plot.KnifePerMille * FMath::Max(0, 100 + PersonalityAt(World, R, EPersonalityAxis::Aggressiveness)) / 100) { return EFightWeapon::Knife; }   // chacun en a un ; le violent le sort plus vite
+		if (Draw >= 1000 - World.Conflict.Plot.KnifePerMille * (RealmOn(World) ? World.Realm.Here.Weapons : 50) / 50 * FMath::Max(0, 100 + PersonalityAt(World, R, EPersonalityAxis::Aggressiveness)) / 100) { return EFightWeapon::Knife; }   // chacun en a un ; le violent le sort plus vite
 		return Draw < 700 ? EFightWeapon::Fists : Draw < 950 || !bTool ? EFightWeapon::Stick : EFightWeapon::Tool;
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimRealm.cpp` (nouveau fichier)

Le cœur : décider, faire voyager, suivre ou cacher une loi, les voisins, la sauvegarde.

```diff
--- avant
+++ apres
@@ -0,0 +1,679 @@
+#include "Sim/SimRealm.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimCalendar.h"
+#include "Catalog/SimCatalog.h"
+#include "Random/SimSeed.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogSimRealm, Log, All);
+
+// Phase 11B : les pays, leurs lois, leurs voisins. Noms prefixes "Rlm".
+namespace
+{
+	constexpr int32 RlmOne = 1000;
+	int32 RlmToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 RlmDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Realm), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	const FNpcRecord* RlmLive(const FSimWorld& World, FNpcId Id)
+	{
+		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
+		return R && IsSimulatedNpc(*R) ? R : nullptr;
+	}
+
+	// LE curseur d'un sujet. Le meme code sert a la loi decidee (FSimCountryState) et a la loi suivie (FSimHere).
+	template <typename T>
+	int32& RlmSlider(T& S, ELaw Law)
+	{
+		switch (Law)
+		{
+		case ELaw::Tax:         return S.Def.HomeTax;
+		case ELaw::School:      return S.Def.Learning;
+		case ELaw::Tolerance:   return S.Def.Tolerance;
+		case ELaw::Guilds:      return S.Guilds;
+		case ELaw::Bondage:     return S.Bond;
+		case ELaw::Asylum:      return S.Asylum;
+		case ELaw::Tolls:       return S.Def.Toll;
+		case ELaw::Weapons:     return S.Weapons;
+		default:                return S.Hunted;
+		}
+	}
+
+	struct FRlmBounds { int32 Min, Max; bool bActive; };
+	FRlmBounds RlmBounds(ELaw Law)
+	{
+		switch (Law)
+		{
+		case ELaw::Tax:         return { 0, 120, true };
+		case ELaw::Asylum:      return { 0, 40, true };
+		case ELaw::Tolls:       return { 0, 100, true };
+		case ELaw::Persecution: return { Persecute::None, Persecute::Heresy, true };
+		case ELaw::Guilds:      return { 0, 100, false };      // sans effet avant la 11C : jamais propose
+		case ELaw::Bondage:     return { 0, 100, false };
+		default:                return { 0, 100, true };
+		}
+	}
+
+	template <typename T>
+	void RlmSetSlider(const FRealmRules& Rules, T& S, ELaw Law, int32 To, uint8 Target)
+	{
+		RlmSlider(S, Law) = To;
+		if (Law == ELaw::School) { S.Def.bSchoolForAll = To >= Rules.SchoolForAllFrom; }
+		if (Law == ELaw::Persecution) { S.Target = To > 0 ? Target : 0; }
+	}
+
+	// La coutume du pays : sa fiche. S'en eloigner coute.
+	int32 RlmCustom(const FSimWorld& World, const FSimCountryState& S, ELaw Law)
+	{
+		FSimCountryState Base;
+		const FCountryDef* Def = World.Countries.IsValid() ? World.Countries->List.FindByPredicate([&S](const FCountryDef& X) { return X.Id == S.Def.Id; }) : nullptr;
+		if (Def) { Base.Def = *Def; }
+		return RlmSlider(Base, Law);
+	}
+
+	bool RlmMayHunt(const FSimWorld& World, const FSimCountryState& S)
+	{
+		const uint8 School = SchoolByName(World, S.School);
+		return School != FaithSchool::None && MayStartReligiousHostility(World, School);   // le ki ne commence jamais
+	}
+
+	void RlmApplyHere(FSimWorld& World, FSimLaw& L)
+	{
+		// Une loi cachee, retrouvee apres une plus recente du meme sujet, ne vaut plus rien.
+		L.KnownDay = RlmToday(World);
+		L.Hidden = 0;
+		for (const FSimLaw& O : World.Realm.Laws) { if (O.Country == L.Country && O.Subject == L.Subject && O.Id > L.Id && O.KnownDay >= 0) { return; } }
+		const ELaw Law = (ELaw)L.Subject;
+		const int32 Was = RlmSlider(World.Realm.Here, Law);
+		RlmSetSlider(World.RealmRules, World.Realm.Here, Law, L.To, L.Target);
+		ApplyCountry(World);
+		ApplyFaithRules(World);
+		++World.RealmStats.LawsHere;
+		World.RealmStats.Law = LawText(World, L);
+		if (Law == ELaw::Persecution) { PersecutionLaw(World, Was, L.To); }
+	}
+
+	// Le seigneur lit la lettre avant le crieur. Il peut la garder, ou refuser.
+	void RlmLordReads(FSimWorld& World, FSimLaw& L)
+	{
+		const FSimRealm& M = World.Realm;
+		const FNpcRecord* Lord = RlmLive(World, RoleHolder(World, WhoDecides(M.Here.Def.Regime, EMatter::LandAndTax)));
+		const FRealmRules& X = World.RealmRules;
+		if (Lord && L.Reason != (uint8)ELawReason::Command)
+		{
+			const int32 Honour = ValueAt(World, *Lord, ESimValue::Honour), Money = ValueAt(World, *Lord, ESimValue::Money);
+			if (L.Subject == (uint8)ELaw::Tax && L.To < L.From && Money >= 60 && Honour <= 50 && RlmDraw(World, 10, L.Id, 0) < X.HidePerMille)
+			{
+				L.Hidden = 1;
+				++World.RealmStats.Hidden;
+				return;
+			}
+			const FSimFaith* F = FaithOf(World, *Lord);
+			const bool bHis = F && (uint8)PowerOfSchool(World, F->School) == L.Target;
+			if (L.Subject == (uint8)ELaw::Persecution && L.To > L.From && (bHis || Honour >= 60) && RlmDraw(World, 10, L.Id, 1) < X.IgnorePerMille)
+			{
+				L.Hidden = 2;
+				++World.RealmStats.Ignored;
+				return;
+			}
+		}
+		RlmApplyHere(World, L);
+	}
+
+	// Un colporteur, un soldat, un cousin : un jour, on apprend que la loi existait.
+	void RlmFoundOut(FSimWorld& World)
+	{
+		for (int32 k = 0; k < World.Realm.Laws.Num(); ++k)
+		{
+			if (World.Realm.Laws[k].Hidden == 0 || RlmDraw(World, 11, World.Realm.Laws[k].Id, (uint64)RlmToday(World)) >= World.RealmRules.FoundOutPerMille) { continue; }
+			const uint8 Was = World.Realm.Laws[k].Hidden;
+			++World.RealmStats.FoundOut;
+			const FNpcId Lord = RoleHolder(World, WhoDecides(World.Realm.Here.Def.Regime, EMatter::LandAndTax));
+			if (Was == 1 && Lord.IsValid())                        // il a leve un impot qui n'existait plus
+			{
+				TArray<FNpcId> Heads;
+				TSet<uint32> Seen;                                 // recherche seulement
+				for (const FNpcRecord& R : World.Population)
+				{
+					if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 18 || R.Identity.Id == Lord || Seen.Contains(R.State.Home.Value)) { continue; }
+					Seen.Add(R.State.Home.Value);
+					Heads.Add(R.Identity.Id);
+				}
+				for (const FNpcId H : Heads) { AddOpinion(World, H, Lord, EOpinionReason::CheatedMe, -15, 3 * SimTime::Year); }
+			}
+			FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+			const int64 Fine = Hall ? FMath::Clamp<int64>((int64)World.RealmRules.FineDays * World.Economy.TownWagePerDay * PriceLevel(World) / RlmOne, 0, FMath::Max<int64>(0, Hall->Money / 4)) : 0;
+			if (Fine > 0) { Hall->Money -= Fine; World.InitialMoneyTotal -= Fine; }
+			RealmReport(World, EMail::Disobeyed, Was, Fine);
+			RlmApplyHere(World, World.Realm.Laws[k]);
+		}
+	}
+
+	struct FRlmIdea { ELaw Law = ELaw::Count; int32 To = 0; ELawReason Why = ELawReason::Command; int32 Score = 0; uint8 Target = 0; };
+
+	// Le souverain y pense une fois par mois. Il ne sait que ce qu'on lui a dit, et il le sait en retard.
+	void RlmGovern(FSimWorld& World, int32 c)
+	{
+		FSimCountryState& S = World.Realm.States[c];
+		const FRealmRules& X = World.RealmRules;
+		const int32 Today = RlmToday(World);
+		const FSimWorld* Court = CourtOf(World, c);
+		const FNpcRecord* R = Court ? RlmLive(*Court, S.Ruler) : nullptr;
+		if (!R || Today - S.LastLawDay < X.LawEveryDays) { return; }
+		const int32 Faith = ValueAt(*Court, *R, ESimValue::Faith), Honour = ValueAt(*Court, *R, ESimValue::Honour);
+		const int32 Money = ValueAt(*Court, *R, ESimValue::Money), Family = ValueAt(*Court, *R, ESimValue::Family);
+		const int32 Hard = PersonalityAt(*Court, *R, EPersonalityAxis::Aggressiveness), Honest = PersonalityAt(*Court, *R, EPersonalityAxis::Honesty);
+		const int32 Curious = PersonalityAt(*Court, *R, EPersonalityAxis::Curiosity);
+
+		FRlmIdea Best;
+		auto Think = [&](ELaw Law, int32 Move, ELawReason Why, int32 Score, uint8 Target = 0)
+		{
+			const FRlmBounds B = RlmBounds(Law);
+			if (!B.bActive) { return; }
+			const int32 Now = RlmSlider(S, Law), To = FMath::Clamp(Now + Move, B.Min, B.Max);
+			if (To == Now) { return; }
+			const int32 Custom = RlmCustom(World, S, Law);
+			const int32 Away = FMath::Abs(To - Custom), Was = FMath::Abs(Now - Custom);
+			const int32 PerPoint = Law == ELaw::Persecution ? 20 : X.HabitPerPoint;
+			Score += Away > Was ? -PerPoint * Away : PerPoint * Was / 3;
+			for (int32 k = World.Realm.Laws.Num() - 1; k >= 0; --k)   // la derniere loi du pays sur ce sujet
+			{
+				const FSimLaw& Last = World.Realm.Laws[k];
+				if (Last.Country != c || Last.Subject != (uint8)Law) { continue; }
+				if (Today - Last.Day < X.BackDays && (Last.To > Last.From) != (To > Now) && Why != ELawReason::Revolt) { Score -= X.BackCost; }
+				break;
+			}
+			Score += RlmDraw(World, 20 + (uint64)Law, (uint64)c * 100 + (uint64)Why, (uint64)Today, X.LawDraw);
+			if (Score > Best.Score) { Best.Law = Law; Best.To = To; Best.Why = Why; Best.Score = Score; Best.Target = Target; }
+		};
+
+		const int32 Coffer = TreasuryPerMille(*Court);
+		if (Coffer < X.PoorPerMille) { Think(ELaw::Tax, X.Step, ELawReason::Debt, 440 + (X.PoorPerMille - Coffer) / 3 + Money); }
+		if (Today - S.HeardRiot < 365)
+		{
+			Think(ELaw::Tax, -X.Step, ELawReason::Revolt, 560 - 2 * Hard + Honour);
+			Think(ELaw::Weapons, -X.Step, ELawReason::Revolt, 560 + 3 * Hard);
+		}
+		if (Today - S.HeardHunger < 365) { Think(ELaw::Tax, -X.Step, ELawReason::Promise, 480 + 2 * Family - Money); }
+		const int32 Zeal = 6 * (Faith - 50) + 3 * Hard + 4 * (50 - S.Def.Tolerance);
+		if (RlmMayHunt(World, S) && Zeal > 0)
+		{
+			if (S.Def.Tolerance >= X.HuntBelow) { Think(ELaw::Tolerance, -X.Step, ELawReason::Faith, 300 + Zeal); }
+			else if (X.bPersecution)
+			{
+				// La religion visee : une autre que la sienne, toujours la meme sous un regne.
+				const uint8 Mine = (uint8)PowerOfSchool(World, SchoolByName(World, S.School));
+				uint8 Target = S.Target;
+				if (Target == 0) { Target = (uint8)(1 + (Mine + RlmDraw(World, 2, (uint64)c, (uint64)S.Reigns, 1)) % 3); }
+				Think(ELaw::Persecution, 1, ELawReason::Faith, 200 + Zeal, Target);
+			}
+		}
+		if (S.Hunted > 0) { Think(ELaw::Persecution, -1, ELawReason::Promise, 420 + 3 * (55 - Faith) + 2 * Honour - 2 * Hard, S.Target); }
+		else { Think(ELaw::Tolerance, X.Step, ELawReason::Faith, 260 + 4 * (50 - Faith) + 2 * Curious); }
+		if (Today - S.RulerSince < 400) { Think(ELaw::Tax, -X.Step, ELawReason::Promise, 470 + 2 * Honest - Money / 2); }
+
+		// Son conseiller : celui qu'il aime le plus. Il pousse son propre gout.
+		const FNpcRecord* Friend = nullptr;
+		int32 Likes = 39;
+		for (const FNpcRecord& O : Court->Population)
+		{
+			if (!IsSimulatedNpc(O) || O.Identity.Id == S.Ruler || O.GetAgeYears(Court->Now) < 20) { continue; }
+			const int32 L = GetOpinion(*Court, S.Ruler, O.Identity.Id, Court->Now);
+			if (L > Likes) { Likes = L; Friend = &O; }
+		}
+		if (Friend)
+		{
+			Think(ELaw::School, X.Step, ELawReason::Advisor, 340 + 3 * PersonalityAt(*Court, *Friend, EPersonalityAxis::Curiosity) + Likes);
+			Think(ELaw::School, -X.Step, ELawReason::Advisor, 280 - 3 * PersonalityAt(*Court, *Friend, EPersonalityAxis::Curiosity) + Likes);
+			Think(ELaw::Asylum, X.Step, ELawReason::Advisor, 260 + 3 * ValueAt(*Court, *Friend, ESimValue::Honour) + Likes / 2);
+			Think(ELaw::Tolls, X.Step, ELawReason::Advisor, 220 + 4 * ValueAt(*Court, *Friend, ESimValue::Money) + Likes / 2);
+		}
+		int32 Low = 0, High = 0;
+		for (int32 k = 0; k < S.Relation.Num(); ++k) { if (k != c) { Low = FMath::Min<int32>(Low, S.Relation[k]); High = FMath::Max<int32>(High, S.Relation[k]); } }
+		if (Low <= -30) { Think(ELaw::Tolls, X.Step, ELawReason::Neighbour, 340 - 4 * Low + Hard); }
+		if (High >= 40) { Think(ELaw::Tolls, -X.Step, ELawReason::Neighbour, 380 + 2 * High - Hard); }
+
+		if (Best.Law != ELaw::Count && Best.Score >= X.LawFrom) { DecideLaw(World, c, Best.Law, Best.To, Best.Why, Best.Score, Best.Target); }
+	}
+
+	// Une fois par an : religion, voisinage, peages, incidents. La note n'avance que d'un quart du chemin.
+	void RlmRelations(FSimWorld& World)
+	{
+		TArray<FSimCountryState>& All = World.Realm.States;
+		const int32 N = All.Num();
+		for (int32 a = 0; a < N; ++a)
+		{
+			for (int32 b = a + 1; b < N; ++b)
+			{
+				FSimCountryState& A = All[a];
+				FSimCountryState& B = All[b];
+				const uint8 Pa = (uint8)PowerOfSchool(World, SchoolByName(World, A.School)), Pb = (uint8)PowerOfSchool(World, SchoolByName(World, B.School));
+				const int32 Narrow = 100 - (A.Def.Tolerance + B.Def.Tolerance) / 2;
+				int32 Want = 10 + (Pa == Pb ? 40 : 40 - 70 * Narrow / 100);   // 10 : on se vend du sel et des outils
+				Want -= (A.Def.Toll + B.Def.Toll) / 4;             // un peage cher se remarque
+				if (A.Hunted > 0 && A.Target == Pb) { Want -= 12 * A.Hunted; }
+				if (B.Hunted > 0 && B.Target == Pa) { Want -= 12 * B.Hunted; }
+				Want -= A.Incident + B.Incident;
+				Want += RlmDraw(World, 3, (uint64)(a * 16 + b), (uint64)RlmToday(World), 30) - 15;
+				const int32 Now = A.Relation[b];
+				const int32 Step = (FMath::Clamp(Want, -100, 100) - Now) / 4;
+				A.Relation[b] = B.Relation[a] = (int16)FMath::Clamp(Now + Step, -100, 100);
+			}
+		}
+		for (FSimCountryState& S : All) { S.Incident = 0; }
+	}
+
+	// La justice grave revient a celui que le regime designe. Un tableau, pas un regime.
+	void RlmJudge(FSimWorld& World)
+	{
+		if (!JusticeOn(World)) { return; }
+		const FNpcId Now = FindOffice(World, EOffice::Judge);
+		const FNpcId Want = RoleHolder(World, WhoDecides(World.Realm.Here.Def.Regime, EMatter::HighJustice));
+		if (Want.IsValid() && Want != Now)
+		{
+			World.Offices.RemoveAll([](const FSimOffice& O) { return O.Office == (uint8)EOffice::Judge; });
+			AppointWatch(World);
+		}
+	}
+
+	void RlmReadMail(FSimWorld& World)
+	{
+		const int32 Today = RlmToday(World), Mine = World.Realm.Mine;
+		while (World.Realm.Mail.Num() > 0 && World.Realm.Mail[0].ArriveDay <= Today)
+		{
+			const FSimMail L = World.Realm.Mail[0];
+			World.Realm.Mail.RemoveAt(0);
+			if (!World.Realm.States.IsValidIndex(Mine)) { continue; }
+			FSimCountryState& S = World.Realm.States[Mine];
+			if (L.Kind == (uint8)EMail::Riot) { S.HeardRiot = Today; }
+			if (L.Kind == (uint8)EMail::Hunger) { S.HeardHunger = Today; }
+			if (L.Money <= 0) { continue; }
+			FSimWorld* Court = World.Realm.Courts.IsValidIndex(Mine) && World.Realm.Courts[Mine].IsValid() ? World.Realm.Courts[Mine]->World.Get() : nullptr;
+			FSimLocation* Hall = Court ? SimStock::Find(*Court, Court->Eco.Hall) : nullptr;
+			if (Hall) { Hall->Money += L.Money; Court->InitialMoneyTotal += L.Money; World.RealmStats.Crown += L.Money; continue; }
+			// Pas de cour simulee : l'argent reste dans la ville du souverain.
+			FSimTown* T = World.Towns.FindByPredicate([&S](const FSimTown& O) { return O.Id == S.Capital; });
+			(T ? T->Money : World.MoneyAway) += L.Money;
+			World.InitialMoneyTotal += L.Money;
+		}
+	}
+}
+
+// =====================================================================
+//  Lire
+// =====================================================================
+bool RealmRuled(const FSimWorld& World) { return World.RealmRules.bEnabled && FaithRuled(World); }
+bool RealmOn(const FSimWorld& World) { return World.Realm.bSeeded && RealmRuled(World) && World.Realm.States.IsValidIndex(World.Realm.Mine); }
+
+int32 FindCountryState(const FSimWorld& World, FName Id) { return World.Realm.States.IndexOfByPredicate([Id](const FSimCountryState& S) { return S.Def.Id == Id; }); }
+
+int32 TollInto(const FSimWorld& World, FName Country)
+{
+	const int32 At = RealmOn(World) ? FindCountryState(World, Country) : INDEX_NONE;
+	if (At == INDEX_NONE)
+	{
+		const TSharedPtr<const FCountryBook> Book = World.Countries.IsValid() ? World.Countries : LoadDefaultCountries();
+		const FCountryDef* Def = Book.IsValid() ? Book->List.FindByPredicate([Country](const FCountryDef& C) { return C.Id == Country; }) : nullptr;
+		return Def ? Def->Toll : 0;
+	}
+	// A +100, on paie la moitie ; a -100, une fois et demie.
+	return World.Realm.States[At].Def.Toll * (RlmOne - 5 * World.Realm.States[World.Realm.Mine].Relation[At]) / RlmOne;
+}
+
+int32 WelcomePerMille(const FSimWorld& World, FName Country)
+{
+	const int32 At = RealmOn(World) && Country != World.Country ? FindCountryState(World, Country) : INDEX_NONE;
+	return At == INDEX_NONE ? RlmOne : FMath::Clamp(RlmOne + 2 * World.Realm.States[World.Realm.Mine].Relation[At], 800, RlmOne);
+}
+
+int32 AsylumDays(const FSimWorld& World) { return RealmOn(World) ? World.Realm.Here.Asylum : World.FaithRules.AsylumDays; }
+
+int32 MessengerDays(const FSimWorld& World, int32 TownId)
+{
+	const FSimTown* T = World.Towns.FindByPredicate([TownId](const FSimTown& O) { return O.Id == TownId; });
+	const int32 PerDay = FMath::Max(1, World.RealmRules.KmPerDay * 1000);
+	return FMath::Max(1, ((T ? T->RoadM : PerDay) + PerDay - 1) / PerDay);
+}
+
+FNpcId RoleHolder(const FSimWorld& World, ERole Role)
+{
+	switch (Role)
+	{
+	case ERole::Lord:   return World.Domain.Head;
+	case ERole::Clergy: return FindClergy(World);
+	case ERole::Elders:
+	case ERole::FamilyHeads:
+	{
+		const FNpcRecord* Best = nullptr;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
+			if (Age < 40 || Age > 70 || IsBedridden(World, R.Identity.Id) || FindHeld(World, R.Identity.Id)) { continue; }
+			if (!Best || R.Identity.BirthTime < Best->Identity.BirthTime) { Best = &R; }   // le plus vieux encore debout
+		}
+		return Best ? Best->Identity.Id : FNpcId();
+	}
+	default: return FNpcId();                                      // un groupe : personne en particulier
+	}
+}
+
+int64 RealmMoney(const FSimWorld& World)
+{
+	int64 Sum = 0;
+	for (const FSimMail& L : World.Realm.Mail) { Sum += L.Money; }
+	return Sum;
+}
+
+int64 MoneyOfAllWorlds(const FSimWorld& World)
+{
+	WaitCourts(World);
+	int64 Sum = MoneyWithoutMint(World) + RealmMoney(World);
+	for (const TSharedPtr<FSimCourt>& C : World.Realm.Courts) { if (C.IsValid() && C->World.IsValid()) { Sum += MoneyWithoutMint(*C->World); } }
+	return Sum;
+}
+
+const TCHAR* LawName(ELaw Law)
+{
+	static const TCHAR* Names[] = { TEXT("l'impot"), TEXT("l'ecole"), TEXT("la tolerance"), TEXT("les guildes"), TEXT("la servitude"), TEXT("l'asile"), TEXT("les peages"), TEXT("les armes"), TEXT("la persecution") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)ELaw::Count, "un nom par sujet");
+	return Names[(int32)Law < (int32)ELaw::Count ? (int32)Law : 0];
+}
+
+const TCHAR* LawReasonName(ELawReason Reason)
+{
+	static const TCHAR* Names[] = { TEXT("un coffre vide"), TEXT("une revolte"), TEXT("sa foi"), TEXT("un conseiller"), TEXT("une promesse"), TEXT("un voisin"), TEXT("une commande") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)ELawReason::Count, "un nom par raison");
+	return Names[(int32)Reason < (int32)ELawReason::Count ? (int32)Reason : 0];
+}
+
+FString LawText(const FSimWorld& World, const FSimLaw& L)
+{
+	const FString Country = World.Realm.States.IsValidIndex(L.Country) ? World.Realm.States[L.Country].Def.Name : TEXT("?");
+	FString Text = FString::Printf(TEXT("loi %u, %s : %s, de %d a %d (raison : %s) ; decidee le jour %d"), L.Id, *Country, LawName((ELaw)L.Subject), L.From, L.To, LawReasonName((ELawReason)L.Reason), L.Day);
+	if (L.ArrivesDay > 0) { Text += FString::Printf(TEXT(", arrivee le jour %d"), L.ArrivesDay); }
+	if (L.KnownDay > L.ArrivesDay) { Text += FString::Printf(TEXT(", suivie seulement le jour %d"), L.KnownDay); }
+	if (L.Hidden) { Text += L.Hidden == 1 ? TEXT(" ; le seigneur la cache") : TEXT(" ; le seigneur refuse de l'appliquer"); }
+	return Text;
+}
+
+// =====================================================================
+//  Vivre
+// =====================================================================
+void SeedRealm(FSimWorld& World)
+{
+	if (!RealmRuled(World) || World.Realm.bSeeded || !TownsOn(World) || !World.Countries.IsValid() || !World.Schools.IsValid() || World.Schools->List.Num() == 0) { return; }
+	FSimRealm& M = World.Realm;
+	const int32 Today = RlmToday(World), N = World.Countries->List.Num();
+	M.States.SetNum(N);
+	M.Courts.SetNum(N);
+	for (int32 c = 0; c < N; ++c)
+	{
+		FSimCountryState& S = M.States[c];
+		S.Def = World.Countries->List[c];
+		S.Relation.SetNumZeroed(N);
+		S.Asylum = World.FaithRules.AsylumDays;
+		S.School = World.Schools->List[RlmDraw(World, 1, (uint64)c, 0, World.Schools->List.Num() - 1)].Id;
+		S.LastLawDay = Today - RlmDraw(World, 4, (uint64)c, 0, World.RealmRules.LawEveryDays - 1);   // sinon, quatre lois le meme mois
+		int32 People = 0;                                          // la capitale : la plus peuplee des villes connues du pays
+		for (const FSimTown& T : World.Towns) { if (T.Country == S.Def.Id && T.People > People) { People = T.People; S.Capital = T.Id; } }
+	}
+	M.Mine = FindCountryState(World, World.Country);
+	if (M.Mine == INDEX_NONE) { M.States.Reset(); M.Courts.Reset(); return; }
+	FSimCountryState& Mine = M.States[M.Mine];
+	if (Mine.Capital == 0) { Mine.Capital = World.Towns[TownNearest(World)].Id; }   // aucune ville du pays sur la carte : la plus proche sert de relais
+	M.Here.Def = Mine.Def;
+	M.Here.Asylum = Mine.Asylum;
+	M.bSeeded = true;
+	RlmRelations(World);
+	for (int32 k = 0; k < 6; ++k) { RlmRelations(World); }          // ils se connaissent depuis longtemps
+	if (World.RealmRules.bCourts) { for (int32 c = 0; c < N; ++c) { if (M.States[c].Capital != 0) { CreateCourt(World, c); } } }
+	RlmJudge(World);
+}
+
+uint32 DecideLaw(FSimWorld& World, int32 Country, ELaw Subject, int32 To, ELawReason Reason, int32 Score, uint8 Target)
+{
+	if (!RealmOn(World) || !World.Realm.States.IsValidIndex(Country) || (int32)Subject >= (int32)ELaw::Count) { return 0; }
+	FSimCountryState& S = World.Realm.States[Country];
+	const FRealmRules& X = World.RealmRules;
+	const int32 Today = RlmToday(World), From = RlmSlider(S, Subject);
+	if (Reason != ELawReason::Command && Today - S.LastLawDay < X.LawEveryDays) { return 0; }   // une par an
+	const FRlmBounds B = RlmBounds(Subject);
+	const int32 Step = Subject == ELaw::Persecution ? 1 : X.Step;
+	To = FMath::Clamp(FMath::Clamp(To, From - Step, From + Step), B.Min, B.Max);                // cinq points au plus, meme sur commande
+	if (To == From) { return 0; }
+	if (Subject == ELaw::Persecution && To > From)
+	{
+		const uint8 His = (uint8)PowerOfSchool(World, SchoolByName(World, S.School));
+		if (S.Hunted > 0) { Target = S.Target; }
+		// La regle du ki, ecrite une seule fois, garde aussi les lois.
+		if (!X.bPersecution || !RlmMayHunt(World, S) || S.Def.Tolerance >= X.HuntBelow || Target == 0 || Target == His || Target >= (uint8)EPowerSource::Count) { return 0; }
+	}
+	FSimLaw L;
+	L.Id = ++World.Realm.LastLaw;
+	L.Country = (uint8)Country;
+	L.Subject = (uint8)Subject;
+	L.Reason = (uint8)Reason;
+	L.Target = Subject == ELaw::Persecution ? (Target ? Target : S.Target) : 0;
+	L.From = From; L.To = To;
+	L.Day = Today;
+	L.Score = Score;
+	RlmSetSlider(X, S, Subject, To, L.Target);
+	S.LastLawDay = Today;
+	if (Subject == ELaw::Tolls && To > From) { S.Incident += 4; }
+	if (Country == World.Realm.Mine)
+	{
+		L.ArrivesDay = Today + MessengerDays(World, S.Capital);
+		ScheduleEvent(World, (FSimTime)L.ArrivesDay * SimTime::Day + 9 * SimTime::Hour, ESimEventType::LawArrives, FNpcId());
+	}
+	++World.RealmStats.Laws[(int32)Subject];
+	World.Realm.Laws.Add(L);
+	while (World.Realm.Laws.Num() > X.KeepLaws)
+	{
+		const int32 Old = World.Realm.Laws.IndexOfByPredicate([&World](const FSimLaw& O) { return O.Country != World.Realm.Mine || (O.KnownDay >= 0 && O.Hidden == 0); });
+		if (Old == INDEX_NONE) { break; }
+		World.Realm.Laws.RemoveAt(Old);
+	}
+	return L.Id;
+}
+
+void ExecuteLawArrives(FSimWorld& World)
+{
+	if (!RealmOn(World)) { return; }
+	const int32 Today = RlmToday(World);
+	for (int32 k = 0; k < World.Realm.Laws.Num(); ++k)
+	{
+		FSimLaw& L = World.Realm.Laws[k];
+		if (L.Country == World.Realm.Mine && L.KnownDay < 0 && L.Hidden == 0 && L.ArrivesDay <= Today) { RlmLordReads(World, L); }
+	}
+}
+
+void RealmTaxed(FSimWorld& World, int64 Paid) { if (RealmOn(World)) { World.Realm.TaxYear += FMath::Max<int64>(0, Paid); } }
+
+void RealmReport(FSimWorld& World, EMail Kind, int32 Value, int64 Money)
+{
+	if (!RealmOn(World)) { return; }
+	FSimMail L;
+	L.Seq = ++World.Realm.LastMail;
+	L.Kind = (uint8)Kind;
+	L.Value = Value;
+	L.Money = Money;
+	L.SentDay = RlmToday(World);
+	L.ArriveDay = L.SentDay + MessengerDays(World, World.Realm.States[World.Realm.Mine].Capital);
+	int32 At = World.Realm.Mail.Num();
+	while (At > 0 && World.Realm.Mail[At - 1].ArriveDay > L.ArriveDay) { --At; }   // a jour egal, l'ordre d'envoi
+	World.Realm.Mail.Insert(L, At);
+}
+
+void RealmVillageDay(FSimWorld& World, const FSimDate& Date)
+{
+	if (!RealmRuled(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Realm);
+	if (!World.Realm.bSeeded) { SeedRealm(World); }
+	if (!RealmOn(World)) { return; }
+	// 1) Les cours ont fini la journee d'hier. A partir d'ici, ce fil est seul a les lire.
+	WaitCourts(World);
+	RlmReadMail(World);
+	const int32 N = World.Realm.States.Num();
+	for (int32 c = 0; c < N; ++c) { CourtDay(World, c, Date); }
+	// 2) Une fois par an : les voisins, la part de la couronne, le juge.
+	if (Date.DayOfYear == 0)
+	{
+		RlmRelations(World);
+		RlmJudge(World);
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		const int64 Part = Hall ? FMath::Clamp<int64>(World.Realm.TaxYear * World.RealmRules.CrownPerMille / RlmOne, 0, FMath::Max<int64>(0, Hall->Money / 2)) : 0;
+		World.Realm.TaxYear = 0;
+		if (Part > 0)
+		{
+			Hall->Money -= Part;
+			World.InitialMoneyTotal -= Part;                       // il part ; il est compte dans RealmMoney tant qu'il est sur la route
+			RealmReport(World, EMail::Tax, 0, Part);
+		}
+	}
+	// 3) Une fois par mois : chaque souverain y pense, chacun a son jour.
+	if (Date.DayOfMonth <= N) { RlmGovern(World, Date.DayOfMonth - 1); }
+	if (Date.DayOfMonth == 1) { RlmFoundOut(World); PersecutionMonth(World); }
+	// 4) Elles repartent pour un jour, pendant que le village vit le sien.
+	LaunchCourts(World);
+}
+
+// =====================================================================
+//  Sauver, verifier, montrer
+// =====================================================================
+namespace
+{
+	// Seulement ce qu'une loi peut changer : le reste de la fiche vient du fichier, et il peut avoir ete corrige.
+	template <typename T>
+	void RlmSerializeSliders(FArchive& Ar, T& S)
+	{
+		Ar << S.Def.HomeTax; Ar << S.Def.Learning; Ar << S.Def.bSchoolForAll; Ar << S.Def.Tolerance; Ar << S.Def.Toll;
+		Ar << S.Bond; Ar << S.Guilds; Ar << S.Weapons; Ar << S.Asylum; Ar << S.Hunted; Ar << S.Target;
+	}
+}
+
+void SerializeRealmBlock(FArchive& Ar, FSimWorld& World)
+{
+	WaitCourts(World);
+	FSimRealm& M = World.Realm;
+	if (Ar.IsLoading()) { M = FSimRealm(); }
+	Ar << M.bSeeded;
+	if (!M.bSeeded) { return; }
+	Ar << M.LastLaw; Ar << M.LastMail; Ar << M.TaxYear;
+	if (Ar.IsLoading() && !World.Countries.IsValid()) { World.Countries = LoadDefaultCountries(); }
+	int32 Num = M.States.Num();
+	Ar << Num;
+	if (Num <= 0 || Num > 64) { Ar.SetError(); return; }
+	TArray<FSimCountryState> Read;
+	TArray<TSharedPtr<FSimCourt>> Courts;
+	if (Ar.IsLoading()) { Read.SetNum(Num); Courts.SetNum(Num); }
+	TArray<FSimCountryState>& States = Ar.IsLoading() ? Read : M.States;
+	for (int32 c = 0; c < Num; ++c)
+	{
+		FSimCountryState& S = States[c];
+		FName Id = S.Def.Id;
+		SimArchive::SerializeName(Ar, Id);
+		if (Ar.IsLoading())
+		{
+			const FCountryDef* Def = World.Countries->List.FindByPredicate([Id](const FCountryDef& X) { return X.Id == Id; });
+			if (Def) { S.Def = *Def; }
+			S.Def.Id = Id;                                         // une fiche retiree du fichier : le pays garde son nom et des regles moyennes
+		}
+		RlmSerializeSliders(Ar, S);
+		SimArchive::SerializeName(Ar, S.School);
+		Ar << S.Capital; Ar << S.Ruler; Ar << S.RulerSince; Ar << S.NextVote; Ar << S.Reigns; Ar << S.LastLawDay; Ar << S.HeardRiot; Ar << S.HeardHunger; Ar << S.Incident;
+		Ar << S.Relation;
+		if (S.Relation.Num() != Num) { Ar.SetError(); return; }
+	}
+	if (Ar.IsLoading()) { M.States = MoveTemp(Read); }
+	int32 NumLaws = M.Laws.Num();
+	Ar << NumLaws;
+	if (NumLaws < 0 || NumLaws > 100000) { Ar.SetError(); return; }
+	if (Ar.IsLoading()) { M.Laws.SetNum(NumLaws); }
+	for (FSimLaw& L : M.Laws)
+	{
+		Ar << L.Id; Ar << L.Country; Ar << L.Subject; Ar << L.Reason; Ar << L.Target; Ar << L.From; Ar << L.To; Ar << L.Day; Ar << L.ArrivesDay; Ar << L.KnownDay; Ar << L.Hidden; Ar << L.Score;
+		if (L.Country >= Num || L.Subject >= (uint8)ELaw::Count) { Ar.SetError(); return; }
+	}
+	int32 NumMail = M.Mail.Num();
+	Ar << NumMail;
+	if (NumMail < 0 || NumMail > 100000) { Ar.SetError(); return; }
+	if (Ar.IsLoading()) { M.Mail.SetNum(NumMail); }
+	for (FSimMail& L : M.Mail) { Ar << L.ArriveDay; Ar << L.Seq; Ar << L.Money; Ar << L.Value; Ar << L.SentDay; Ar << L.Kind; }
+	if (Ar.IsLoading())
+	{
+		M.Mine = FindCountryState(World, World.Country);
+		if (M.Mine == INDEX_NONE) { Ar.SetError(); return; }
+		M.Here.Def = M.States[M.Mine].Def;
+	}
+	RlmSerializeSliders(Ar, M.Here);
+	for (int32 c = 0; c < Num; ++c)                                // les cours en dernier : chacune est une sauvegarde complete
+	{
+		bool bHas = Ar.IsSaving() && M.Courts.IsValidIndex(c) && M.Courts[c].IsValid();
+		Ar << bHas;
+		if (!bHas) { continue; }
+		if (Ar.IsLoading())
+		{
+			Courts[c] = MakeShared<FSimCourt>();
+			Courts[c]->World = MakeUnique<FSimWorld>();
+			CourtRules(World, c, *Courts[c]->World);
+		}
+		FSimCourt& Court = Ar.IsLoading() ? *Courts[c] : *M.Courts[c];
+		if (!SerializeSimWorld(Ar, *Court.World)) { Ar.SetError(); return; }
+	}
+	if (Ar.IsLoading()) { M.Courts = MoveTemp(Courts); }
+}
+
+bool ValidateRealm(const FSimWorld& World, FString& OutError)
+{
+	const FSimRealm& M = World.Realm;
+	if (!M.bSeeded) { return true; }
+	WaitCourts(World);
+	if (World.RealmStats.KiHunts > 0) { OutError = TEXT("Une ecole du ki a persecute quelqu'un"); return false; }
+	for (int32 c = 0; c < M.States.Num(); ++c)
+	{
+		const FSimCountryState& S = M.States[c];
+		if (S.Hunted < 0 || S.Hunted > Persecute::Heresy || (S.Hunted > 0 && (S.Target == 0 || !RlmMayHunt(World, S)))) { OutError = FString::Printf(TEXT("%s : persecution %d interdite"), *S.Def.Name, S.Hunted); return false; }
+		for (const int16 R : S.Relation) { if (R < -100 || R > 100) { OutError = TEXT("Relation hors bornes"); return false; } }
+		if (!M.Courts.IsValidIndex(c) || !M.Courts[c].IsValid()) { continue; }
+		FString Inner;
+		if (!CheckSimInvariants(*M.Courts[c]->World, Inner)) { OutError = FString::Printf(TEXT("Cour de %s : %s"), *S.Def.Name, *Inner); return false; }
+	}
+	for (int32 k = 1; k < M.Mail.Num(); ++k) { if (M.Mail[k].ArriveDay < M.Mail[k - 1].ArriveDay) { OutError = TEXT("Lettres en desordre"); return false; } }
+	return true;
+}
+
+FString DescribeCountry(const FSimWorld& World, FName Id)
+{
+	const int32 c = FindCountryState(World, Id);
+	if (c == INDEX_NONE) { return FString::Printf(TEXT("Pays inconnu : %s"), *Id.ToString()); }
+	const FSimCountryState& S = World.Realm.States[c];
+	FString Text = FString::Printf(TEXT("%s (%s) : ecole officielle %s, impot %d, savoir %d%s, tolerance %d, peage %d, armes %d, asile %d jours, persecution %d%s ; %d regnes, capitale %d"),
+		*S.Def.Name, RegimeName(S.Def.Regime), *S.School.ToString(), S.Def.HomeTax, S.Def.Learning, S.Def.bSchoolForAll ? TEXT(" (ecole obligatoire)") : TEXT(""), S.Def.Tolerance, S.Def.Toll, S.Weapons, S.Asylum, S.Hunted,
+		S.Hunted > 0 ? *FString::Printf(TEXT(" contre la religion %d"), S.Target) : TEXT(""), S.Reigns, S.Capital);
+	Text += TEXT(" ; voisins :");
+	for (int32 k = 0; k < S.Relation.Num(); ++k) { if (k != c) { Text += FString::Printf(TEXT(" %s %+d"), *World.Realm.States[k].Def.Name, S.Relation[k]); } }
+	return Text;
+}
+
+FString DescribeRealm(const FSimWorld& World)
+{
+	if (!World.Realm.bSeeded) { return TEXT("Pays : pas de souverain dans ce monde"); }
+	const FRealmStats& S = World.RealmStats;
+	int32 Laws = 0;
+	for (const int32 L : S.Laws) { Laws += L; }
+	FString Text = FString::Printf(TEXT("Royaumes : %d lois (impot %d, ecole %d, tolerance %d, asile %d, peages %d, armes %d, persecution %d), %d suivies ici, %d cachees, %d refusees, %d decouvertes ; %d regnes, %d votes, %d defis"),
+		Laws, S.Laws[0], S.Laws[1], S.Laws[2], S.Laws[5], S.Laws[6], S.Laws[7], S.Laws[8], S.LawsHere, S.Hidden, S.Ignored, S.FoundOut, S.Reigns, S.Votes, S.Duels);
+	Text += FString::Printf(TEXT("\n  Argent : couronne %lld, leve en ville %lld, depense en ville %lld, sur la route %lld"), (long long)S.Crown, (long long)S.Levy, (long long)S.Spent, (long long)RealmMoney(World));
+	Text += FString::Printf(TEXT("\n  Persecution ici : degre %d ; impot %lld, metiers perdus %d, se cachent %d, denoncent %d, aident a fuir %d, en profitent %d ; convertis %d, tiennent bon %d, exiles %d, proces %d dont %d contre un innocent"),
+		World.Realm.Here.Hunted, (long long)S.HuntTax, S.LostJobs, S.Hid, S.Denounced, S.HelpedFlee, S.Profited, S.Converted, S.Stood, S.Exiled, S.Heresy, S.HeresyWrong);
+	for (const FSimCountryState& C : World.Realm.States) { Text += TEXT("\n  ") + DescribeCountry(World, C.Def.Id); Text += TEXT("\n    ") + DescribeCourt(World, C.Def.Id); }
+	for (const FString* Life : { &S.Reign, &S.Law, &S.Hunt }) { if (!Life->IsEmpty()) { Text += TEXT("\n  ") + *Life; } }
+	int32 Shown = 0;
+	for (int32 k = World.Realm.Laws.Num() - 1; k >= 0 && Shown < 12; --k, ++Shown) { Text += TEXT("\n  ") + LawText(World, World.Realm.Laws[k]); }
+	return Text;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTalk.cpp` (modifié)

L'importance et le secret de ce fait.

```diff
--- avant
+++ apres
@@ -69,4 +69,5 @@
 		{ TEXT("a brise l'asile"),          -30,  100,  950,  7300, ESimValue::Faith,  false, false, false },
 		{ TEXT("a change de foi"),            0,  200,  600,  1095, ESimValue::Count,  false, false, false },
+		{ TEXT("prie comme la loi le defend"), 0, 700,  500,   730, ESimValue::Count,  false, false, false },
 	};
 	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTown.cpp` (modifié)

Les villes se partagent entre quatre pays ; l'accueil d'un marchand dépend des relations.

```diff
--- avant
+++ apres
@@ -120,5 +120,5 @@
 		if (T.Road.Num() < 2) { T.Road = { World.VillageCenterMeters, S.Meters }; }
 		T.RoadM = FMath::Max(1, TwnLengthM(T.Road));
-		const int32 At = Book.IsValid() && Book->List.Num() > 0 ? CountryOfTown(*Book, World.WorldSeed, S.Meters) : INDEX_NONE;
+		const int32 At = Book.IsValid() && Book->List.Num() > 0 ? CountryOfTown(*Book, World.WorldSeed, S.Meters, RealmRuled(World)) : INDEX_NONE;
 		T.Country = Book.IsValid() && Book->List.IsValidIndex(At) ? Book->List[At].Id : World.Country;
 		T.Money = (int64)S.People * World.TownRules.MoneyPerHead;
@@ -263,5 +263,5 @@
 int64 FSummaryTownMarket::BidOf(FGoodIndex Good) const
 {
-	return TownNeedPerThousand(World.Catalog->Goods[Good.Value].Id) > 0 ? TwnPrice(World, World.Towns[Town], Good.Value) * (TwnOne - World.Economy.HallMarginPerMille) / TwnOne : 0;
+	return TownNeedPerThousand(World.Catalog->Goods[Good.Value].Id) > 0 ? TwnPrice(World, World.Towns[Town], Good.Value) * (TwnOne - World.Economy.HallMarginPerMille) / TwnOne * WelcomePerMille(World, World.Towns[Town].Country) / TwnOne : 0;
 }
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

La sauvegarde version 23 et l'arrivée des lois.

```diff
--- avant
+++ apres
@@ -47,4 +47,5 @@
 		SimWorldPlayerTrade = 21,                             // + marchandages, taches, prets et ateliers des joueurs
 		SimWorldFaith = 22,                                   // + la foi de chacun, le lieu sacre
+		SimWorldRealm = 23,                                   // + les pays, les lois, les cours
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -412,4 +413,5 @@
 	World.Adventure = Config.Adventure;
 	World.FaithRules = Config.Faith;
+	World.RealmRules = Config.Realm;
 	if (!Config.Country.IsNone()) { World.Country = Config.Country; }
 	World.Schools = Config.Schools;
@@ -655,4 +657,5 @@
 		case ESimEventType::TripStep:        ExecuteJourneyStep(World, Event.Primary, Event.Seq); break;
 		case ESimEventType::Ceremony:        ExecuteCeremony(World);                    break;
+		case ESimEventType::LawArrives:      ExecuteLawArrives(World);                  break;
 		case ESimEventType::Brawl:           ExecuteBrawl(World, Event.Primary, Event.Secondary, FLocationId()); break;
 		default:                             checkNoEntry();                            break;
@@ -1053,4 +1056,8 @@
 	if (Version >= SimWorldFaith) { SerializeFaithBlock(Ar, World); }
 	else if (Ar.IsLoading()) { World.Faiths.Empty(); World.Cult = FSimCult(); World.Explanations.Empty(); }
+
+	// --- Version 23 : la phase 11B. Plus ancien : les pays naissent la nuit prochaine, avec leur fiche. ---
+	if (Version >= SimWorldRealm) { SerializeRealmBlock(Ar, World); }
+	else if (Ar.IsLoading()) { World.Realm = FSimRealm(); }
 
 	if (Ar.IsLoading() && !Ar.IsError())
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

La vieille sauvegarde fabriquée à la main reçoit le nouveau bloc.

```diff
--- avant
+++ apres
@@ -711,4 +711,5 @@
 		SerializePlayerTradeBlock(Writer, P6);                    // la 10E
 		SerializeFaithBlock(Writer, P6);                          // la 11A
+		SerializeRealmBlock(Writer, P6);                          // la 11B
 		Bytes.SetNum(Bytes.Num() - Tail.Num());
 	}
```

### `Source/VoxelAISimulationModule/Private/Test/SimJourneyTest.cpp` (modifié)

L'argent est compté dans tous les mondes : village, villes, cours et courriers.

```diff
--- avant
+++ apres
@@ -11,4 +11,5 @@
 #include "Sim/SimInjury.h"
 #include "Sim/SimOutlaw.h"
+#include "Sim/SimRealm.h"
 
 #if WITH_DEV_AUTOMATION_TESTS
@@ -93,10 +94,10 @@
 	FSimWorld World;
 	JnTWorld(World, 2402, 100);
-	const int64 Money = MoneyWithoutMint(World);
+	const int64 Money = MoneyOfAllWorlds(World);
 	for (int32 m = 0; m < 24; ++m)
 	{
 		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
 		if (!JnTOk(*this, World)) { return false; }
-		TestEqual(FString::Printf(TEXT("mois %d : l'argent, villes comprises"), m), MoneyWithoutMint(World), Money);
+		TestEqual(FString::Printf(TEXT("mois %d : l'argent, villes comprises"), m), MoneyOfAllWorlds(World), Money);
 	}
 	AddInfo(DescribeTowns(World));
@@ -182,5 +183,5 @@
 	FSimWorld World;
 	JnTWorld(World, 2406, 100, 6, [](FSimWorldConfig& C) { C.Adventure.JoinPerMille = 0; });   // personne ne s'engage de lui-meme : l'essai choisit
-	const int64 Money = MoneyWithoutMint(World);
+	const int64 Money = MoneyOfAllWorlds(World);
 	const FJobId Labourer = World.Jobs[LabourerJob(World)].Id;
 	int32 Children = 0, Joined = 0;
@@ -208,5 +209,5 @@
 	TestTrue(TEXT("et portees"), World.AdventureStats.Kept[(int32)EContract::Letter] > 0);
 	TestTrue(TEXT("contre de l'argent"), World.AdventureStats.Paid > 0);
-	TestEqual(TEXT("aucun denier cree, caisse de la guilde comprise"), MoneyWithoutMint(World), Money);
+	TestEqual(TEXT("aucun denier cree, caisse de la guilde comprise"), MoneyOfAllWorlds(World), Money);
 
 	const FJnTSite Site;
@@ -252,5 +253,5 @@
 		for (int32 k = 0; k < 3; ++k) { JnTJob(World, TEXT("Merchant")); }
 		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
-		const int64 Money = MoneyWithoutMint(World);
+		const int64 Money = MoneyOfAllWorlds(World);
 		TArray<FNpcId> Men;
 		for (const FNpcRecord& R : World.Population)
@@ -266,5 +267,5 @@
 		AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
 		if (!JnTOk(*this, World)) { return false; }
-		TestEqual(TEXT("le butin change de mains, il ne disparait pas"), MoneyWithoutMint(World), Money);
+		TestEqual(TEXT("le butin change de mains, il ne disparait pas"), MoneyOfAllWorlds(World), Money);
 		const FJourneyStats& S = World.JourneyStats;
 		All.Ambushes += S.Ambushes; All.LetPass += S.LetPass; All.Paid += S.Paid; All.Fought += S.Fought; All.Escaped += S.Escaped; All.Robbed += S.Robbed;
```

### `Source/VoxelAISimulationModule/Private/Test/SimRealmTest.cpp` (nouveau fichier)

Les essais de la 11B.

```diff
--- avant
+++ apres
@@ -0,0 +1,379 @@
+#include "Misc/AutomationTest.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimRealm.h"
+#include "Sim/SimTown.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 11B : les pays, les lois, les cours, la persecution. Noms prefixes "RlmTest".
+namespace
+{
+	/** Un pays unique, choisi, et ses trois voisins ordinaires. */
+	TSharedPtr<const FCountryBook> RlmTestBook(ERegime Regime, int32 Learning, int32 Tolerance)
+	{
+		TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
+		for (int32 k = 0; k < 4; ++k)
+		{
+			FCountryDef A;
+			A.Id = *FString::Printf(TEXT("Pays%d"), k); A.Name = A.Id.ToString();
+			A.Learning = k == 0 ? Learning : 50; A.Tolerance = k == 0 ? Tolerance : 50;
+			A.Regime = k == 0 ? Regime : (ERegime)k;
+			Book->List.Add(A);
+		}
+		return Book;
+	}
+
+	void RlmTestWorld(FSimWorld& World, uint64 Seed, int32 Households = 50, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed; P.TownId = 11; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
+		if (Tune) { Tune(Config); }
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+
+	int32 RlmTestLiving(const FSimWorld& World)
+	{
+		int32 N = 0;
+		for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; }
+		return N;
+	}
+
+	int32 RlmTestCourts(const FSimWorld& World)
+	{
+		int32 N = 0;
+		for (int32 c = 0; c < World.Realm.States.Num(); ++c) { N += CourtOf(World, c) ? 1 : 0; }
+		return N;
+	}
+
+	void RlmTestDays(FSimWorld& World, int32 Days) { AdvanceSimTo(World, World.Now + (FSimTime)Days * SimTime::Day); }
+
+	bool RlmTestOk(FAutomationTestBase& T, const FSimWorld& World)
+	{
+		FString Error;
+		bool bOk = CheckSimInvariants(World, Error);
+		T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
+		for (int32 c = 0; c < World.Realm.States.Num(); ++c)
+		{
+			const FSimWorld* Court = CourtOf(World, c);
+			if (!Court) { continue; }
+			const bool bCourt = CheckSimInvariants(*Court, Error);
+			T.TestTrue(FString::Printf(TEXT("cour %d coherente %s"), c, *Error), bCourt);
+			bOk &= bCourt;
+		}
+		return bOk;
+	}
+
+	void RlmTestSave(const FSimWorld& World, TArray<uint8>& Out)
+	{
+		Out.Reset();
+		FMemoryWriter W(Out, true);
+		SerializeSimWorld(W, const_cast<FSimWorld&>(World));
+	}
+
+	/** Le pays du village persecute la religion la plus repandue qui n'est pas la sienne. Rend le nombre de personnes visees. */
+	int32 RlmTestHunt(FSimWorld& World, int32 Level)
+	{
+		int32 By[4] = {};
+		for (const FNpcRecord& R : World.Population)
+		{
+			const FSimFaith* F = FaithOf(World, R);
+			if (IsSimulatedNpc(R) && F && SchoolDef(World, F->School)) { ++By[FMath::Clamp((int32)PowerOfSchool(World, F->School), 0, 3)]; }
+		}
+		FSimCountryState& S = World.Realm.States[World.Realm.Mine];
+		// L'ecole officielle : la plus suivie parmi celles qui ont le droit de commencer.
+		int32 Best = -1, Most = -1;
+		TArray<int32> Count;
+		Count.SetNumZeroed(World.Schools->List.Num() + 1);
+		for (const FSimFaith& F : World.Faiths) { if (Count.IsValidIndex(F.School)) { ++Count[F.School]; } }
+		for (int32 s = 1; s < Count.Num(); ++s) { if (MayStartReligiousHostility(World, (uint8)s) && Count[s] > Most) { Best = s; Most = Count[s]; } }
+		if (Best < 0) { return 0; }
+		S.School = World.Schools->List[Best - 1].Id;
+		const int32 His = (int32)PowerOfSchool(World, (uint8)Best);
+		int32 Target = 0;
+		for (int32 p = 1; p < 4; ++p) { if (p != His && (Target == 0 || By[p] > By[Target])) { Target = p; } }
+		for (int32 k = 1; k <= Level; ++k) { DecideLaw(World, World.Realm.Mine, ELaw::Persecution, k, ELawReason::Command, 0, (uint8)Target); RlmTestDays(World, MessengerDays(World, S.Capital) + 2); }
+		int32 N = 0;
+		for (const FNpcRecord& R : World.Population) { N += IsHunted(World, R) ? 1 : 0; }
+		return N;
+	}
+}
+
+#define RLM_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Realm." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+
+// La table des regimes : une ligne par sujet, et quatre reponses differentes quelque part.
+RLM_TEST(FRlmTestTable, "WhoDecidesTable")
+bool FRlmTestTable::RunTest(const FString&)
+{
+	TestTrue(TEXT("royaume : l'heritier"), WhoDecides(ERegime::Kingdom, EMatter::Sovereign) == ERole::Heir);
+	TestTrue(TEXT("cite : les notables"), WhoDecides(ERegime::Council, EMatter::Sovereign) == ERole::Notables);
+	TestTrue(TEXT("pouvoir religieux : le clerge"), WhoDecides(ERegime::Theocracy, EMatter::Sovereign) == ERole::Clergy);
+	TestTrue(TEXT("clans : les anciens"), WhoDecides(ERegime::Clans, EMatter::Sovereign) == ERole::Elders);
+	TSharedPtr<const FCountryBook> Book = LoadDefaultCountries();
+	if (!TestTrue(TEXT("quatre pays"), Book.IsValid() && Book->List.Num() >= 4)) { return false; }
+	int32 Barbarous = 0;
+	uint32 Regimes = 0;
+	for (const FCountryDef& C : Book->List) { Barbarous += IsBarbarous(C) ? 1 : 0; Regimes |= 1u << (int32)C.Regime; }
+	TestTrue(TEXT("au moins un barbare"), Barbarous >= 1);
+	TestEqual(TEXT("un pays par regime"), (int32)Regimes, 15);
+	return true;
+}
+
+// Coupee, la phase n'existe pas : aucun pays, aucune cour, aucune loi.
+RLM_TEST(FRlmTestOff, "OffIsPhase11A")
+bool FRlmTestOff::RunTest(const FString&)
+{
+	FSimWorld World;
+	RlmTestWorld(World, 5101, 40, [](FSimWorldConfig& C) { C.Realm.bEnabled = false; });
+	RlmTestDays(World, 40);
+	TestTrue(TEXT("les villes, elles, sont la"), World.Towns.Num() > 0);
+	TestFalse(TEXT("pas de pays"), World.Realm.bSeeded);
+	TestEqual(TEXT("pas de cour"), World.Realm.Courts.Num(), 0);
+	TestEqual(TEXT("une loi est refusee"), (int32)DecideLaw(World, 0, ELaw::Tax, 60, ELawReason::Command), 0);
+	return RlmTestOk(*this, World);
+}
+
+// L'argent change de monde, il ne nait pas : la somme de tous les mondes ne bouge pas.
+RLM_TEST(FRlmTestMoney, "NothingLost")
+bool FRlmTestMoney::RunTest(const FString&)
+{
+	FSimWorld World;
+	RlmTestWorld(World, 5102, 60);
+	const int64 Birth = MoneyOfAllWorlds(World);
+	RlmTestDays(World, 2);
+	TestEqual(TEXT("les cours naissent avec l'argent des villes"), MoneyOfAllWorlds(World), Birth);
+	int64 Worst = 0;
+	for (int32 k = 0; k < 20; ++k) { RlmTestDays(World, 37); Worst = FMath::Max(Worst, FMath::Abs(MoneyOfAllWorlds(World) - Birth)); }
+	AddInfo(DescribeRealm(World));
+	TestEqual(TEXT("vingt mesures en deux ans"), Worst, (int64)0);
+	TestTrue(TEXT("de l'argent a circule"), World.RealmStats.Levy > 0 && World.RealmStats.Spent > 0);
+	int32 Courts = 0;
+	for (int32 c = 0; c < World.Realm.States.Num(); ++c)
+	{
+		const FSimWorld* Court = CourtOf(World, c);
+		if (!Court) { continue; }
+		++Courts;
+		int32 People = 0, Starved = 0;
+		for (const FNpcRecord& R : Court->Population) { People += IsSimulatedNpc(R) ? 1 : 0; }
+		for (const FChronicleEntry& E : Court->Chronicle) { Starved += E.Type == EChronicleType::Famine ? 1 : 0; }
+		TestTrue(FString::Printf(TEXT("cour %d : %d personnes"), c, People), People >= 20 && People <= 80);
+		TestEqual(TEXT("aucune faim a la cour"), Starved, 0);
+		TestTrue(TEXT("un souverain"), World.Realm.States[c].Ruler.IsValid());
+	}
+	int32 WithTown = 0;                                            // un pays sans ville proche n'a pas de cour
+	for (const FSimCountryState& C : World.Realm.States) { WithTown += C.Capital != 0 ? 1 : 0; }
+	TestEqual(TEXT("une cour par pays qui a une capitale"), Courts, WithTown);
+	TestTrue(TEXT("au moins deux cours"), Courts >= 2);
+	return RlmTestOk(*this, World);
+}
+
+// Le nombre de fils ne change pas un octet.
+RLM_TEST(FRlmTestThreads, "CourtThreadsSameResult")
+bool FRlmTestThreads::RunTest(const FString&)
+{
+	TArray<uint8> First, Next;
+	for (const int32 Threads : { 0, 1, 2, 8 })
+	{
+		FSimWorld World;
+		RlmTestWorld(World, 5103, 40, [Threads](FSimWorldConfig& C) { C.Realm.Threads = Threads; });
+		RlmTestDays(World, 200);
+		TestTrue(TEXT("il y a des cours a comparer"), RlmTestCourts(World) >= 2);
+		RlmTestSave(World, Next);
+		if (First.Num() == 0) { First = Next; TestTrue(TEXT("la sauvegarde contient les cours"), First.Num() > 1000); continue; }
+		TestTrue(FString::Printf(TEXT("%d fils : le meme monde, au meme octet"), Threads), First == Next);
+	}
+	return true;
+}
+
+// Sauver pendant qu'une loi est sur la route, recharger : la suite est la meme.
+RLM_TEST(FRlmTestSave, "SaveLoad")
+bool FRlmTestSave::RunTest(const FString&)
+{
+	FSimWorld A;
+	RlmTestWorld(A, 5104, 40);
+	RlmTestDays(A, 33);
+	if (!TestTrue(TEXT("les pays existent"), A.Realm.bSeeded)) { return false; }
+	const int32 Mine = A.Realm.Mine, Before = A.Realm.Here.Def.HomeTax;
+	const uint32 Law = DecideLaw(A, Mine, ELaw::Tax, A.Realm.States[Mine].Def.HomeTax + 5, ELawReason::Command);
+	TestTrue(TEXT("la loi est decidee"), Law != 0);
+	TestEqual(TEXT("le village suit encore l'ancienne"), A.Realm.Here.Def.HomeTax, Before);
+	RealmReport(A, EMail::Riot, 1);                                // et une lettre part dans l'autre sens
+	TArray<uint8> Bytes, Right;
+	RlmTestSave(A, Bytes);
+	FSimWorld B;
+	RlmTestWorld(B, 5104, 40);
+	FMemoryReader Reader(Bytes, true);
+	if (!TestTrue(TEXT("charger"), SerializeSimWorld(Reader, B))) { return false; }
+	RlmTestSave(B, Right);
+	TestTrue(TEXT("relue puis resauvee : les memes octets"), Bytes == Right);
+	RlmTestDays(A, 45);
+	RlmTestDays(B, 45);
+	RlmTestSave(A, Bytes);
+	RlmTestSave(B, Right);
+	TestTrue(TEXT("quarante-cinq jours plus tard, les deux mondes sont identiques"), Bytes == Right);
+	TestEqual(TEXT("la loi est arrivee, ou le seigneur l'a cachee"), B.Realm.Here.Def.HomeTax == Before + 5 || B.RealmStats.Hidden + B.RealmStats.Ignored + A.RealmStats.Hidden + A.RealmStats.Ignored > 0, true);
+	return RlmTestOk(*this, B);
+}
+
+// Une loi voyage, ne bouge que de cinq points, et une seule est decidee par an.
+RLM_TEST(FRlmTestTravel, "LawTravels")
+bool FRlmTestTravel::RunTest(const FString&)
+{
+	FSimWorld World;
+	RlmTestWorld(World, 5105, 40, [](FSimWorldConfig& C) { C.Realm.HidePerMille = 0; C.Realm.IgnorePerMille = 0; });
+	RlmTestDays(World, 3);
+	if (!TestTrue(TEXT("les pays existent"), World.Realm.bSeeded)) { return false; }
+	const int32 Mine = World.Realm.Mine;
+	FSimCountryState& S = World.Realm.States[Mine];
+	const int32 Old = S.Def.Learning;
+	const uint32 Id = DecideLaw(World, Mine, ELaw::School, Old + 40, ELawReason::Command);
+	TestEqual(TEXT("cinq points au plus"), World.Realm.States[Mine].Def.Learning, Old + 5);
+	const FSimLaw Law = *World.Realm.Laws.FindByPredicate([Id](const FSimLaw& L) { return L.Id == Id; });
+	const int32 Trip = Law.ArrivesDay - Law.Day;
+	AddInfo(FString::Printf(TEXT("%d jours de route"), Trip));
+	TestTrue(TEXT("un messager met au moins un jour"), Trip >= 1);
+	TestEqual(TEXT("le jour meme, rien n'a change au village"), CountryOf(World).Learning, Old);
+	AdvanceSimTo(World, (FSimTime)Law.ArrivesDay * SimTime::Day + 8 * SimTime::Hour);
+	TestEqual(TEXT("une heure avant lui, non plus"), CountryOf(World).Learning, Old);
+	AdvanceSimTo(World, World.Now + 2 * SimTime::Hour);
+	TestEqual(TEXT("il l'a criee"), CountryOf(World).Learning, Old + 5);
+	TestEqual(TEXT("un souverain n'en decide pas deux la meme annee"), (int32)DecideLaw(World, Mine, ELaw::Tax, 90, ELawReason::Debt), 0);
+
+	// Vingt ans de lois : jamais deux en un an, jamais plus de cinq points.
+	FSimWorld Long;
+	RlmTestWorld(Long, 5106, 30);
+	RlmTestDays(Long, 8 * 365);
+	TestTrue(TEXT("des lois sont passees"), Long.Realm.Laws.Num() >= 6);
+	for (int32 i = 0; i < Long.Realm.Laws.Num(); ++i)
+	{
+		const FSimLaw& L = Long.Realm.Laws[i];
+		TestTrue(TEXT("un petit pas"), L.To != L.From && FMath::Abs(L.To - L.From) <= (L.Subject == (uint8)ELaw::Persecution ? 1 : 5));
+		TestTrue(TEXT("une raison"), L.Reason < (uint8)ELawReason::Command);
+		for (int32 j = 0; j < i; ++j) { if (Long.Realm.Laws[j].Country == L.Country) { TestTrue(TEXT("un an entre deux lois"), L.Day - Long.Realm.Laws[j].Day >= 365); } }
+	}
+	return RlmTestOk(*this, Long);
+}
+
+// Un pays gouverne par le ki ne persecute personne, meme sur commande, et un pays tolerant non plus.
+RLM_TEST(FRlmTestKi, "KiNeverStarts")
+bool FRlmTestKi::RunTest(const FString&)
+{
+	for (int32 k = 0; k < 2; ++k)
+	{
+		FSimWorld World;
+		RlmTestWorld(World, 5107 + k, 40, [k](FSimWorldConfig& C) { C.Countries = RlmTestBook(ERegime::Theocracy, 45, k == 0 ? 10 : 60); });
+		RlmTestDays(World, 3);
+		if (!TestTrue(TEXT("les pays existent"), World.Realm.bSeeded)) { return false; }
+		FSimCountryState& S = World.Realm.States[World.Realm.Mine];
+		int32 Tried = 0;
+		for (int32 s = 0; s < World.Schools->List.Num(); ++s)
+		{
+			const bool bKi = PowerOfSchool(World, (uint8)(s + 1)) == EPowerSource::Ki;
+			if (k == 0 && !bKi) { continue; }
+			S.School = World.Schools->List[s].Id;
+			for (uint8 Target = 1; Target <= 3; ++Target) { ++Tried; TestEqual(TEXT("refusee"), (int32)DecideLaw(World, World.Realm.Mine, ELaw::Persecution, 1, ELawReason::Command, 0, Target), 0); }
+		}
+		TestTrue(TEXT("on a essaye"), Tried >= 3);
+		TestEqual(TEXT("personne n'est vise"), World.Realm.Here.Hunted, 0);
+		TestEqual(TEXT("aucune par le ki"), World.RealmStats.KiHunts, 0);
+	}
+	return true;
+}
+
+// La persecution : des vies changees, une affaire comme les autres, jamais de torture, jamais un enfant.
+RLM_TEST(FRlmTestHeresy, "HeresyIsAnOrdinaryCase")
+bool FRlmTestHeresy::RunTest(const FString&)
+{
+	FSimWorld World;
+	RlmTestWorld(World, 5110, 70, [](FSimWorldConfig& C) { C.Countries = RlmTestBook(ERegime::Theocracy, 50, 20); C.Realm.HidePerMille = 0; C.Realm.IgnorePerMille = 0; C.Realm.bCourts = false; });
+	RlmTestDays(World, 3);
+	if (!TestTrue(TEXT("les pays existent"), World.Realm.bSeeded)) { return false; }
+	const int32 Before = RlmTestLiving(World);
+	const int32 Aimed = RlmTestHunt(World, Persecute::Heresy);
+	AddInfo(FString::Printf(TEXT("%d vises sur %d ; degre %d"), Aimed, Before, World.Realm.Here.Hunted));
+	TestEqual(TEXT("la loi est la"), World.Realm.Here.Hunted, (int32)Persecute::Heresy);
+	if (!TestTrue(TEXT("des gens sont vises"), Aimed > 3)) { return false; }
+	for (const FNpcRecord& R : World.Population) { if (R.GetAgeYears(World.Now) < 16) { TestFalse(TEXT("jamais un moins de 16 ans"), IsHunted(World, R)); } }
+
+	// Un enfant ne peut etre denonce, ni par personne.
+	FNpcId Child, Adult, Zealot;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R)) { continue; }
+		const FSimFaith* F = FaithOf(World, R);
+		if (R.GetAgeYears(World.Now) < 14) { Child = R.Identity.Id; }
+		else if (IsHunted(World, R) && R.GetAgeYears(World.Now) >= 20) { Adult = R.Identity.Id; }
+		else if (F && R.GetAgeYears(World.Now) >= 20 && MayStartReligiousHostility(World, F->School)) { Zealot = R.Identity.Id; }
+	}
+	if (!TestTrue(TEXT("trois personnes"), Child.IsValid() && Adult.IsValid() && Zealot.IsValid())) { return false; }
+	TestFalse(TEXT("on ne denonce pas un enfant"), Denounce(World, Zealot, Child));
+	TestFalse(TEXT("un enfant ne denonce personne"), Denounce(World, Child, Adult));
+	TestTrue(TEXT("un adulte, si"), Denounce(World, Zealot, Adult));
+
+	// Sauver au milieu du proces : la suite est la meme.
+	TestTrue(TEXT("le proces est ouvert"), World.Cases.ContainsByPredicate([](const FSimCase& C) { return C.Fact == EFactType::Heresy && C.Verdict == 0; }));
+	TArray<uint8> Left, Right;
+	RlmTestSave(World, Left);
+	FSimWorld Copy;
+	RlmTestWorld(Copy, 5110, 70, [](FSimWorldConfig& C) { C.Countries = RlmTestBook(ERegime::Theocracy, 50, 20); C.Realm.HidePerMille = 0; C.Realm.IgnorePerMille = 0; C.Realm.bCourts = false; });
+	FMemoryReader Reader(Left, true);
+	if (!TestTrue(TEXT("charger"), SerializeSimWorld(Reader, Copy))) { return false; }
+	RlmTestDays(World, 60);
+	RlmTestDays(Copy, 60);
+	RlmTestSave(World, Left);
+	RlmTestSave(Copy, Right);
+	TestTrue(TEXT("soixante jours plus tard, le meme monde"), Left == Right);
+	RlmTestDays(World, 3 * 365);
+	AddInfo(DescribeRealm(World));
+	const FRealmStats& S = World.RealmStats;
+	int32 Cases = 0, Guilty = 0, Death = 0;
+	for (const FSimCase& C : World.Cases)
+	{
+		if (C.Fact != EFactType::Heresy) { continue; }
+		++Cases;
+		TestEqual(TEXT("jamais grave : jamais de torture"), (int32)C.Grave, 0);
+		TestTrue(TEXT("jamais de torture"), C.Means < 2);
+		Guilty += C.Verdict == (uint8)EVerdict::Guilty ? 1 : 0;
+		Death += C.Verdict == (uint8)EVerdict::Guilty && C.Sentence == (uint8)ESentence::Death ? 1 : 0;
+		if (const FNpcRecord* A = World.FindNpc(C.Accused)) { TestTrue(TEXT("jamais un moins de 16 ans"), A->GetAgeYears((FSimTime)C.OpenDay * SimTime::Day) >= 16); }
+	}
+	AddInfo(FString::Printf(TEXT("%d proces, %d coupables, %d morts"), Cases, Guilty, Death));
+	TestTrue(TEXT("au moins un proces"), S.Heresy >= 1);
+	TestTrue(TEXT("des gens se cachent"), S.Hid > 0);
+	TestTrue(TEXT("des gens tiennent bon"), S.Stood > 0);
+	TestTrue(TEXT("l'impot de plus est leve"), S.HuntTax > 0);
+	TestTrue(TEXT("le village n'est pas vide"), RlmTestLiving(World) > Before / 2);
+	return RlmTestOk(*this, World);
+}
+
+// La note entre pays bouge les peages et l'accueil.
+RLM_TEST(FRlmTestNeighbours, "RelationsMoveTrade")
+bool FRlmTestNeighbours::RunTest(const FString&)
+{
+	FSimWorld World;
+	RlmTestWorld(World, 5111, 30);
+	RlmTestDays(World, 3);
+	if (!TestTrue(TEXT("les pays existent"), World.Realm.bSeeded)) { return false; }
+	const FSimRealm& M = World.Realm;
+	const int32 Other = M.Mine == 0 ? 1 : 0;
+	const FName Name = M.States[Other].Def.Id;
+	auto Set = [&](int16 V) { World.Realm.States[M.Mine].Relation[Other] = V; World.Realm.States[Other].Relation[M.Mine] = V; };
+	Set(-80);
+	const int32 BadToll = TollInto(World, Name), BadWelcome = WelcomePerMille(World, Name);
+	Set(80);
+	const int32 GoodToll = TollInto(World, Name), GoodWelcome = WelcomePerMille(World, Name);
+	AddInfo(FString::Printf(TEXT("peage %d contre %d, accueil %d contre %d"), BadToll, GoodToll, BadWelcome, GoodWelcome));
+	TestTrue(TEXT("un ennemi paie plus"), BadToll > GoodToll);
+	TestTrue(TEXT("un ami achete mieux"), GoodWelcome > BadWelcome);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Des tirages à part pour les pays.

```diff
--- avant
+++ apres
@@ -74,4 +74,5 @@
 	Journey = 35,            // phase 10D : voyages
 	Faith = 36,              // phase 11A : les ecoles, la foi, le clerge
+	Realm = 37,              // phase 11B : les pays, les lois, les cours
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimCountry.h` (modifié)

Les quatre régimes et le tableau de qui décide.

```diff
--- avant
+++ apres
@@ -13,6 +13,28 @@
 //  Une ville sauvegarde le NOM de son pays, jamais son rang : on peut ajouter ou deplacer une fiche.
 // =====================================================================
+/** Qui gouverne. Aucun autre fichier ne doit ecrire « si royaume » : on demande WhoDecides. */
+enum class ERegime : uint8 { Kingdom = 0, Council = 1, Theocracy = 2, Clans = 3, Count };
+enum class EMatter : uint8 { Sovereign = 0, LandAndTax = 1, HighJustice = 2, Mayor = 3, LocalLaw = 4, Count };
+enum class ERole : uint8
+{
+	Heir = 0,                            // l'heritier du precedent
+	Notables = 1,                        // leur vote, tous les six ans
+	Clergy = 2,
+	Elders = 3,                          // les anciens ; un defi est possible
+	Lord = 4,
+	Council = 5,
+	FamilyHeads = 6,
+	Judges = 7,                          // nommes par le conseil
+	Assembly = 8,                        // le village reuni
+	Count
+};
+/** Le tableau des quatre regimes (document, section 11.1). Des donnees, pas du code. */
+VOXELAISIMULATIONMODULE_API ERole WhoDecides(ERegime Regime, EMatter Matter);
+VOXELAISIMULATIONMODULE_API const TCHAR* RegimeName(ERegime Regime);
+VOXELAISIMULATIONMODULE_API const TCHAR* RoleName(ERole Role);
+
 struct FCountryDef
 {
+	ERegime Regime = ERegime::Kingdom;
 	FName   Id;
 	FString Name = TEXT("Pays");
@@ -42,6 +64,7 @@
 /** Le fichier livre. Lu une fois. S'il manque : une seule fiche, les regles d'avant. */
 VOXELAISIMULATIONMODULE_API TSharedPtr<const FCountryBook> LoadDefaultCountries();
-/** Des zones d'un seul tenant : des bandes, dont la graine choisit la direction. */
-VOXELAISIMULATIONMODULE_API int32 CountryOfTown(const FCountryBook& Book, uint64 WorldSeed, FIntPoint TownMeters);
+/** Des zones d'un seul tenant : des bandes, dont la graine choisit la direction et l'ordre.
+ *  bRealm faux : la carte d'avant la phase 11B, deux pays, et l'origine toujours dans le second. */
+VOXELAISIMULATIONMODULE_API int32 CountryOfTown(const FCountryBook& Book, uint64 WorldSeed, FIntPoint TownMeters, bool bRealm = true);
 
 // =====================================================================
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h` (modifié)

L'événement « une loi arrive ».

```diff
--- avant
+++ apres
@@ -24,4 +24,5 @@
 	TripStep    = 15,      // phase 10D : Primary passe un camp, ou arrive. Perime si World.Journeys attend un autre numero
 	Ceremony    = 16,      // phase 11A : la fin de la ceremonie, une fois par semaine. Aucun personnage.
+	LawArrives  = 17,      // phase 11B : un messager arrive de la capitale. Aucun personnage.
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFaith.h` (modifié)

Deux marques : « se cache à cause d'une loi » et « tient plus fort ».

```diff
--- avant
+++ apres
@@ -69,4 +69,6 @@
 	constexpr uint8 Pupil = 8;       // l'eleve du clerge
 	constexpr uint8 SawProof = 16;
+	constexpr uint8 Hides = 32;      // phase 11B : il croit, et le cache a cause d'une loi
+	constexpr uint8 Stood = 64;      // phase 11B : la persecution l'a rendu plus croyant, une fois
 }
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimJustice.h` (modifié)

Deux peines légères : avertissement et pénitence.

```diff
--- avant
+++ apres
@@ -25,5 +25,5 @@
 enum class ECaseStage : uint8 { Inquiry = 0, Pressure = 1, Duel = 2, Closed = 3, Count };
 enum class EVerdict : uint8 { Open = 0, Guilty = 1, Freed = 2, Unsolved = 3, Count };
-enum class ESentence : uint8 { None = 0, Restore = 1, Fine = 2, Pillory = 3, Jail = 4, Banish = 5, Death = 6, Custody = 7, Asylum = 8, Count };
+enum class ESentence : uint8 { None = 0, Restore = 1, Fine = 2, Pillory = 3, Jail = 4, Banish = 5, Death = 6, Custody = 7, Asylum = 8, Warning = 9, Penance = 10, Count };
 enum class EDepositionKind : uint8 { Direct = 0, Hearsay = 1, Clue = 2, KnownConflict = 3, Alibi = 4, NamedByAccused = 5, Confession = 6, Denial = 7, Bribe = 8, Count };
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimRealm.h` (nouveau fichier)

Les données du pays : une loi, une lettre, un état, une cour.

```diff
--- avant
+++ apres
@@ -0,0 +1,234 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Tasks/Task.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimCountry.h"
+#include "Sim/SimNames.h"
+
+struct FSimWorld;
+struct FSimDate;
+struct FSimJobDef;
+
+// =====================================================================
+//  Le pays (phase 11B) : un souverain, des lois qui voyagent, des voisins.
+//  Deux verites a la fois, et c'est voulu : States[i].Def est la loi DECIDEE a la capitale,
+//  Here est la loi SUIVIE au village. Entre les deux, un messager a cheval.
+// =====================================================================
+
+// Valeurs SAUVEGARDEES : on ajoute a la fin.
+enum class ELaw : uint8
+{
+	Tax = 0,             // l'impot sur la terre et les betes
+	School = 1,          // le savoir ; au-dela de SchoolForAllFrom, l'ecole est obligatoire
+	Tolerance = 2,
+	Guilds = 3,          // lu en 11C
+	Bondage = 4,         // lu en 11C
+	Asylum = 5,          // jours d'asile au lieu sacre
+	Tolls = 6,
+	Weapons = 7,         // 50 : comme avant ; plus bas, moins de couteaux sur soi
+	Persecution = 8,     // un degre de plus, ou de moins, contre une religion
+	Count
+};
+enum class ELawReason : uint8 { Debt = 0, Revolt = 1, Faith = 2, Advisor = 3, Promise = 4, Neighbour = 5, Command = 6, Count };
+
+// Les degres d'une persecution. Chacun contient les precedents. Une loi n'en ajoute qu'un.
+namespace Persecute
+{
+	constexpr int32 None = 0, ExtraTax = 1, ClosedTrades = 2, Convert = 3, Exile = 4, Heresy = 5;
+}
+
+struct FSimLaw                           // 36 octets
+{
+	uint32 Id = 0;
+	uint8  Country = 0;                  // rang dans FSimRealm::States ; sauve par nom
+	uint8  Subject = 0;                  // ELaw
+	uint8  Reason = 0;                   // ELawReason
+	uint8  Target = 0;                   // Persecution : la religion visee (EPowerSource)
+	int32  From = 0, To = 0;
+	int32  Day = 0;                      // decidee
+	int32  ArrivesDay = 0;               // au village. 0 : elle ne le concerne pas
+	int32  KnownDay = -1;                // suivie au village depuis ce jour
+	uint8  Hidden = 0;                   // 1 : le seigneur l'a gardee pour lui ; 2 : il refuse de l'appliquer
+	uint8  Pad[3] = {};
+	int32  Score = 0;                    // la note qui l'a fait choisir
+};
+
+// Ce qui part du village vers la capitale. Lu quand il arrive, jamais avant.
+enum class EMail : uint8 { Tax = 0, Riot = 1, Hunger = 2, Disobeyed = 3, Count };
+struct FSimMail
+{
+	int32  ArriveDay = 0;
+	uint32 Seq = 0;                      // departage deux lettres du meme jour
+	int64  Money = 0;                    // il est sur la route : compte dans RealmMoney
+	int32  Value = 0;
+	int32  SentDay = 0;
+	uint8  Kind = 0;
+	uint8  Pad[7] = {};
+};
+
+struct FSimCountryState
+{
+	FCountryDef Def;                     // les curseurs decides ; le reste vient du fichier
+	FName  School;                       // l'ecole officielle
+	int32  Capital = 0;                  // Id de la ville ; 0 : aucune connue
+	int32  Bond = 0, Guilds = 50, Weapons = 50, Asylum = 8;
+	int32  Hunted = 0;                   // degre de persecution
+	uint8  Target = 0;                   // religion visee
+	uint8  Pad[3] = {};
+	FNpcId Ruler;                        // dans le monde de la cour
+	int32  RulerSince = 0;
+	int32  NextVote = 0;
+	int32  Reigns = 0;
+	int32  LastLawDay = -100000;
+	int32  HeardRiot = -100000, HeardHunger = -100000;   // le jour ou la nouvelle est ARRIVEE
+	int32  Incident = 0;                 // persecutions et peages subis par les voisins, depuis un an
+	TArray<int16> Relation;              // vers chaque pays, -100 a 100. PARALLELE a States
+};
+
+/** Une cour : un petit monde complet, calcule sur un autre fil entre deux nuits. */
+struct FSimCourt
+{
+	TUniquePtr<FSimWorld> World;
+	UE::Tasks::FTask Task;               // tout le monde doit appeler Wait() avant de lire World
+	void Wait();
+	FSimCourt();
+	~FSimCourt();
+	FSimCourt(const FSimCourt&) = delete;
+	FSimCourt& operator=(const FSimCourt&) = delete;
+};
+
+/** Ce qui vaut au village aujourd'hui, en plus de sa fiche. */
+struct FSimHere
+{
+	FCountryDef Def;
+	int32 Bond = 0, Guilds = 50, Weapons = 50, Asylum = 8;
+	int32 Hunted = 0;
+	uint8 Target = 0;
+	uint8 Pad[3] = {};
+};
+
+struct FSimRealm
+{
+	bool   bSeeded = false;
+	uint32 LastLaw = 0, LastMail = 0;
+	int32  Mine = INDEX_NONE;            // le pays du village dans States. Derive
+	int64  TaxYear = 0;                  // leve par le seigneur depuis janvier : la couronne en prend sa part
+	TArray<FSimCountryState> States;     // dans l'ordre du fichier
+	TArray<FSimLaw>  Laws;               // les plus recentes a la fin ; borne
+	TArray<FSimMail> Mail;               // triees : jour, puis numero
+	FSimHere Here;
+	TArray<TSharedPtr<FSimCourt>> Courts;   // PARALLELE a States ; nul : pays trop loin pour etre simule
+};
+
+struct FRealmRules
+{
+	bool  bEnabled = true;               // coupe : exactement la phase 11A
+	bool  bCourts = true;                // coupe : des lois, mais des souverains sans cour (essais)
+	bool  bPersecution = true;
+	int32 Threads = 4;                   // les cours, reparties sur tant de fils. 0 : sur le fil du village
+	// ---------- Lois ----------
+	int32 KmPerDay = 50;
+	int32 Step = 5;                      // un curseur ne bouge pas plus par loi
+	int32 LawEveryDays = 365;
+	int32 LawFrom = 560;                 // la note qu'il faut
+	int32 LawDraw = 160;                 // le hasard, en plus
+	int32 BackDays = 10 * 365, BackCost = 220;   // defaire une loi recente coute : un pays ne change pas d'avis tous les ans
+	int32 HabitPerPoint = 9;             // s'eloigner de la coutume du pays coute, par point
+	int32 KeepLaws = 200;
+	int32 SchoolForAllFrom = 50;
+	// ---------- Seigneur qui desobeit ----------
+	int32 HidePerMille = 400, IgnorePerMille = 500;
+	int32 FoundOutPerMille = 60;         // par mois
+	int32 FineDays = 120;                // journees de travail
+	// ---------- Argent ----------
+	int32 CrownPerMille = 100;           // de ce que le seigneur a leve
+	int32 LevyPerPoint = 6;              // par mois et par point d'impot du pays : tant pour mille du tresor ordinaire, partage entre ses villes
+	int32 PoorPerMille = 600;            // du tresor ordinaire (StartHallPerMouth par personne) : en dessous, il faut de l'argent
+	int32 RichPerMille = 1500;           // au-dela, la cour depense en ville
+	int32 FloorPerMille = 200;           // la, les villes avancent ce qui manque : on ne laisse pas une cour mourir de faim
+	int32 HomeRich = 2;                  // une maison de la cour qui a tant de fois sa bourse ordinaire s'habille en ville
+	// ---------- Cour ----------
+	int32 CourtHomes = 9;
+	int32 CourtMin = 30, CourtMax = 60;
+	int32 GrainDays = 60;
+	int32 VoteDays = 6 * 365;
+	int32 DuelAmbition = 25;
+	// ---------- Persecution ----------
+	int32 HuntBelow = 35;                // de tolerance
+	int32 HuntTax = 20;                  // pour mille du superflu, chaque mois
+	int32 DenounceFrom = 120;            // il lui en veut, il croit fort, ou il a peu d'honneur
+	int32 SeenPerMille = 300;            // un voisin l'a vu prier
+};
+
+struct FRealmStats
+{
+	int32 Laws[(int32)ELaw::Count] = {}, LawsHere = 0, Hidden = 0, Ignored = 0, FoundOut = 0;
+	int32 Reigns = 0, Duels = 0, Votes = 0;
+	int64 Crown = 0, Levy = 0, Spent = 0;
+	int32 LostJobs = 0, Hid = 0, Denounced = 0, HelpedFlee = 0, Profited = 0;    // les quatre facons de se conduire
+	int32 Converted = 0, Stood = 0, Exiled = 0, Heresy = 0, HeresyWrong = 0;
+	int64 HuntTax = 0;
+	int32 KiHunts = 0;                   // doit rester a zero
+	FString Reign, Law, Hunt;            // des vies, pour le rapport
+};
+
+// ---------- Lire ----------
+VOXELAISIMULATIONMODULE_API bool RealmRuled(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool RealmOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API int32 FindCountryState(const FSimWorld& World, FName Id);
+/** Le peage que ce village paie en entrant dans ce pays, pour mille : la fiche, et ce que valent les relations. */
+VOXELAISIMULATIONMODULE_API int32 TollInto(const FSimWorld& World, FName Country);
+/** Ce qu'on donne d'une marchandise venue de chez nous, pour mille : jamais plus de 1000. */
+VOXELAISIMULATIONMODULE_API int32 WelcomePerMille(const FSimWorld& World, FName Country);
+VOXELAISIMULATIONMODULE_API int32 AsylumDays(const FSimWorld& World);
+/** Jours de cheval entre ce village et une ville. Au moins un. */
+VOXELAISIMULATIONMODULE_API int32 MessengerDays(const FSimWorld& World, int32 TownId);
+/** Celui qui tient un role ICI, au village : le seigneur, le pretre, le plus ancien... Invalide : personne. */
+VOXELAISIMULATIONMODULE_API FNpcId RoleHolder(const FSimWorld& World, ERole Role);
+VOXELAISIMULATIONMODULE_API int64 RealmMoney(const FSimWorld& World);       // l'argent des lettres
+/** L'argent de TOUS les mondes, sans ce qui a ete frappe ni perdu : ce nombre-la ne bouge jamais. */
+VOXELAISIMULATIONMODULE_API int64 MoneyOfAllWorlds(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const TCHAR* LawName(ELaw Law);
+VOXELAISIMULATIONMODULE_API const TCHAR* LawReasonName(ELawReason Reason);
+VOXELAISIMULATIONMODULE_API FString LawText(const FSimWorld& World, const FSimLaw& Law);
+
+// ---------- Vivre ----------
+VOXELAISIMULATIONMODULE_API void SeedRealm(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void RealmVillageDay(FSimWorld& World, const FSimDate& Date);
+/** Decide une loi, tout de suite. Rend son numero, 0 si elle ne changerait rien ou si elle est interdite. */
+VOXELAISIMULATIONMODULE_API uint32 DecideLaw(FSimWorld& World, int32 Country, ELaw Subject, int32 To, ELawReason Reason, int32 Score = 0, uint8 Target = 0);
+VOXELAISIMULATIONMODULE_API void ExecuteLawArrives(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void RealmTaxed(FSimWorld& World, int64 Paid);
+VOXELAISIMULATIONMODULE_API void RealmReport(FSimWorld& World, EMail Kind, int32 Value, int64 Money = 0);
+
+// ---------- La cour (SimCourt.cpp) ----------
+VOXELAISIMULATIONMODULE_API TArray<FSimJobDef> MakeCourtJobs();
+/** Les memes regles que le village, sans marche ni seigneur : une cour achete en ville. A poser AVANT de creer ou de charger. */
+/** Tout ce qu'une cour ne sauve pas : ses regles, ses metiers, sa place dans le monde. A la creation ET au chargement. */
+VOXELAISIMULATIONMODULE_API void CourtRules(const FSimWorld& Village, int32 Country, FSimWorld& Court);
+VOXELAISIMULATIONMODULE_API void CreateCourt(FSimWorld& World, int32 Country);
+VOXELAISIMULATIONMODULE_API void WaitCourts(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void LaunchCourts(FSimWorld& World);
+/** Le tresor de la cour, pour mille d'un tresor ordinaire. */
+VOXELAISIMULATIONMODULE_API int32 TreasuryPerMille(const FSimWorld& Court);
+VOXELAISIMULATIONMODULE_API void CourtDay(FSimWorld& World, int32 Country, const FSimDate& Date);
+VOXELAISIMULATIONMODULE_API const FSimWorld* CourtOf(const FSimWorld& World, int32 Country);   // attend son calcul
+/** Qui regne apres lui. Le role vient de WhoDecides : aucune comparaison de regime. */
+VOXELAISIMULATIONMODULE_API FNpcId ChooseRuler(const FSimWorld& Court, ERole By, FNpcId Previous);
+
+// ---------- Persecuter (SimPersecution.cpp) ----------
+/** Vrai s'il est de la religion visee, et que ce n'est pas un enfant. Qu'il le cache ou non. */
+VOXELAISIMULATIONMODULE_API bool IsHunted(const FSimWorld& World, const FNpcRecord& Record);
+/** Ce metier lui est ferme par la loi du jour. */
+VOXELAISIMULATIONMODULE_API bool IsTradeClosedTo(const FSimWorld& World, const FNpcRecord& Record, const FSimJobDef& Job);
+VOXELAISIMULATIONMODULE_API void PersecutionMonth(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API void PersecutionLaw(FSimWorld& World, int32 From, int32 To);
+VOXELAISIMULATIONMODULE_API bool Denounce(FSimWorld& World, FNpcId By, FNpcId Whom);
+
+// ---------- Sauver, verifier, montrer ----------
+VOXELAISIMULATIONMODULE_API void SerializeRealmBlock(FArchive& Ar, FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateRealm(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeRealm(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FString DescribeCountry(const FSimWorld& World, FName Id);
+VOXELAISIMULATIONMODULE_API FString DescribeCourt(const FSimWorld& World, FName Id);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTalk.h` (modifié)

Un fait de plus : l'hérésie.

```diff
--- avant
+++ apres
@@ -67,4 +67,5 @@
 	BrokeAsylum = 46,         // Object : celui que l'asile protegeait. Subject : le juge
 	ChangedFaith = 47,        // Object : 0
+	Heresy = 48,              // phase 11B. Object : celui qui s'en plaint
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Les données de la phase dans le monde.

```diff
--- avant
+++ apres
@@ -41,4 +41,5 @@
 #include "Sim/SimPlayerShop.h"
 #include "Sim/SimFaith.h"
+#include "Sim/SimRealm.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -100,4 +101,5 @@
 	FAdventureRules    Adventure;
 	FFaithRules        Faith;
+	FRealmRules        Realm;                   // phase 11B
 	FName              Country;                 // vide : celui de la carte. Les bancs et les essais en choisissent un
 	TSharedPtr<const FSchoolBook> Schools;      // phase 11A. Nul : le fichier livre
@@ -190,4 +192,5 @@
 	FAdventureRules      Adventure;
 	FFaithRules          FaithRules;
+	FRealmRules          RealmRules;
 	TSharedPtr<const FSchoolBook> Schools;    // phase 11A : les ecoles ; une sauvegarde les ecrit par leur nom
 	TArray<FTownSeed>    TownSeeds;                 // configuration, jamais sauvegarde : ne sert qu'une fois
@@ -368,4 +371,5 @@
 	FSimCult                     Cult;              // phase 11A : le lieu sacre, l'ecole du village. Sauvegarde
 	TArray<FSimExplanation>      Explanations;      // phase 11A : les derniers malheurs, expliques. Sauvegarde, borne
+	FSimRealm                    Realm;             // phase 11B : les pays, leurs lois, leurs cours. Sauvegarde
 
 	// ---------- Statistiques et journal : transitoires, ni sauvegardes ni dans l'empreinte ----------
@@ -404,4 +408,5 @@
 	FOrderStats                  OrderStats;
 	FFaithStats                  FaithStats;
+	FRealmStats                  RealmStats;
 	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
 	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-norealm` coupe la phase ; `-nocourt`, `-nohunt` et `-courtthreads=` en coupent une partie.

```diff
--- avant
+++ apres
@@ -154,4 +154,8 @@
 	if (FParse::Value(*Params, TEXT("school="), Wanted)) { Config.Faith.ForcedSchool = FName(*Wanted); }
 	Config.Faith.bProofs = !FParse::Param(*Params, TEXT("noproof"));
+	Config.Realm.bEnabled = !FParse::Param(*Params, TEXT("norealm"));              // -norealm : la phase 11B coupee (doit refaire la 11A)
+	Config.Realm.bCourts = !FParse::Param(*Params, TEXT("nocourt"));
+	Config.Realm.bPersecution = !FParse::Param(*Params, TEXT("nohunt"));
+	FParse::Value(*Params, TEXT("courtthreads="), Config.Realm.Threads);
 	Config.Lord.bEnabled = !FParse::Param(*Params, TEXT("nolord"));                // -nolord : la phase 10C coupee (doit refaire la 10B)
 	Config.Market.bStalls = !FParse::Param(*Params, TEXT("nostall"));
@@ -315,4 +319,5 @@
 		UE_LOG(LogSimBench, Display, TEXT("Pays : %s"), *World.Country.ToString());
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFaith(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeRealm(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeFraud(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeOrders(World));
```
