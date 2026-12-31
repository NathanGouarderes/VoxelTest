# Cours — phase 11E : voir

## 1. Le modèle mental, avec un exemple suivi

Le 15 mai, à seize heures cinquante, le village vote.

1. **La simulation décide.** Elle compte une voix par foyer : 65 pour, 86 contre. Elle retient qui a dit oui.
2. **Une photographie.** `GatherView::Collect` lit le monde et fabrique une petite liste : qui est là, dans quelle posture, avec quelle tenue. Elle ne change rien.
3. **Une place pour chacun.** Le serveur choisit un endroit libre et donne à chacun un numéro de place.
4. **L'envoi.** Seuls les joueurs proches reçoivent la liste.
5. **L'image.** Chaque machine calcule elle-même où se trouve la place numéro 57, et y pose un personnage.

L'idée à garder : **l'image ne décide de rien.** Si tu retires les étapes 2 à 5, le vote est le même. Un essai le vérifie : il photographie le monde des centaines de fois, et la sauvegarde ne change pas d'un octet.

## 2. Un numéro plutôt qu'une position

Une position tient sur au moins huit octets et change sans cesse pour un danseur. Un numéro de place tient sur deux octets et ne change jamais.

`RingSlot` transforme ce numéro en un point sur des cercles de plus en plus larges : le premier est à 4 m, une personne tous les 90 cm. La fonction est **pure** : mêmes nombres en entrée, même point en sortie, sur toutes les machines. Elle décale un cercle sur deux d'un quart de place, pour que l'on voie entre deux épaules.

`GiveSlots` garde la place de chacun tant qu'il fait la même chose. Sans cela, l'arrivée d'une seule personne décalerait toutes les autres d'un cran.

## 3. Quarante vrais personnages, trois cent soixante silhouettes

Un personnage animé coûte cher. Les 40 plus proches sont de vrais personnages ; les autres sont des formes simples, dessinées toutes ensemble. De loin, elles gardent la couleur de leur école.

**Le piège, trouvé en mesurant.** En moyenne, l'image coûtait 0,2 ms. Mais la toute première coûtait **12 ms** : les quarante personnages sortaient de la réserve en même temps. Une moyenne basse cachait un à-coup que l'on voit.

La correction tient en une condition : on sort des personnages tant qu'il reste du temps. Les autres attendent l'image suivante, en silhouette. La foule complète apparaît en moins d'une seconde.

**Règle générale :** pour un jeu, regarde la pire image, pas la moyenne.

## 4. Trier avant de couper

On n'envoie que 400 personnes. La première version coupait la liste, **puis** mettait devant ceux qui comptent. À l'assemblée de 521 personnes, 62 foyers votaient oui, et l'on ne voyait que 48 mains : les autres avaient déjà été coupées.

L'essai ne l'avait pas vu, car son village était trop petit pour atteindre 400. Il en compte maintenant 565, et vérifie que l'on voit autant de mains que de voix.

**Règle générale :** un essai doit dépasser les limites du code, sinon il ne les essaie pas.

## 5. Un geste par religion

| Religion | Le geste |
|---|---|
| Ki | bien campé, les mains devant le ventre, un souffle lent, tous ensemble |
| Mana | les mains ouvertes devant soi, comme un livre |
| Fruits | la main sur la poitrine, le regard au loin |

Un geste n'est pas une animation enregistrée. C'est une fonction du temps qui dit où vont les mains, de combien le dos se penche et où regarde la tête. Le reste du bras suit par calcul.

La vue montre la foi **affichée**. Quelqu'un qui fait semblant fait le geste de tout le monde : un joueur ne peut pas démasquer un incroyant en regardant la foule. Une société secrète ne se voit pas non plus.

## 6. Les discours

Le modèle de langage écrit le sermon, avec un secours : au moins trois textes par école et par sujet, en français et en anglais. Il reçoit l'école, le sujet, un fait réel et le caractère de celui qui parle. Il ne décide ni du vote ni d'une règle.

Deux refus de plus que dans les conversations :

- **une force chiffrée** : « sa force vaut 8 000 » ne passe jamais, même si le nombre est faux ;
- **un nom de légende** que la demande ne contenait pas.

## 7. La page « ce que j'ai entendu »

Touche `N`. Elle garde chaque phrase entendue sur une religion, avec qui l'a dite et quand. Elle ne dit pas si c'est vrai. Deux versions contraires restent côte à côte.

Ces lignes ne servent qu'au joueur. **Aucune règle ne les lit** : sinon, un village se comporterait autrement selon ce qu'un joueur a écouté.

## 8. Chercher une place sans ralentir le jeu

Trouver un endroit libre demande jusqu'à 16 ms dans un village serré. Ce travail se fait à côté, sur un autre fil. La scène attend sa réponse, qui arrive une ou deux images plus tard.

La place se choisit **une fois**, au début, quand presque personne n'est là. Il faut donc deviner combien viendront. La première version comptait un adulte par foyer ; toute la maison vient. Les derniers rangs se retrouvaient dans la rivière.

## 9. Ce que le joueur peut faire

Regarder, écouter, marcher au milieu. Rien d'autre. Au plus trois personnes remarquent un étranger au fond d'une cérémonie, et en parlent. Ce n'est qu'un fait : il ne le juge pas.

## 10. Ce qui a été vérifié

| Question | Réponse |
|---|---|
| Regarder change-t-il le monde ? | non : neuf villages de vingt ans donnent, jour par jour, les mêmes 73 colonnes que la 11D |
| Autant de mains que de voix ? | oui : 565 présents, 84 voix pour, 84 mains. Dans le jeu : 520 présents, 65 pour, 65 mains |
| Quelqu'un mène-t-il chaque cérémonie ? | 60 sur 60 à neuf heures quarante-cinq. À neuf heures et quart, 4 étaient encore en retard |
| Une foule de 300 personnes tient-elle ? | oui : jamais moins de 91 cm entre deux personnes |
| Combien de textes simples ? | 96 par langue |
| Une cérémonie de chaque religion, un vote, une fête, dans le vrai jeu ? | vues et photographiées |
| Temps d'affichage | 0,19 à 0,26 ms par image en moyenne, dans les cinq scènes, avec 40 personnages et 360 silhouettes. Au pire 1,8 ms, pour 2 permises |
| Travail du serveur | 1,2 ms au pire, pour toute la scène |
| Suite complète | 263 essais réussis sur 263. Une correction de la 11C (la servitude s'arrête à l'heure où la loi est lue) est arrivée ensuite : les essais de la société et des pays ont été rejoués, 23 sur 23 |

**Sept défauts que seul le vrai jeu montrait**

- **La première image d'une scène prenait 12 ms.** Les personnages sortent maintenant un par un.
- **Une image sur un vote prenait encore jusqu'à 3 ms.** J'ai d'abord accusé les changements d'habit : la mesure en a compté zéro. C'était la création d'un seul corps, qui prend parfois 2,2 ms et ne se coupe pas. Les corps de la première foule sont maintenant créés au chargement. Quatre votes de suite : 0,9 à 1,2 ms au pire.
- **Des mains levées manquaient** au-delà de 400 personnes.
- **La place de l'assemblée était trop petite** : les derniers rangs étaient dans l'eau.
- **La page écrivait « 26/2 » pour le 26 mars.** Le calendrier compte les mois à partir de zéro.
- **Un sermon disait « aujourd'hui »** d'une fête vieille de quatre jours. « Roland, qui est du clergé, a dit le 25 mars : "Ancel Lecomte a gagné le concours de la fête, je l'ai vu de mes yeux. C'était aujourd'hui." »
- **Quatre phrases citaient « Dieu »**, qui n'existe pas dans ce monde.

**Ce que l'on voit encore de faux**

- Les 40 vrais personnages portent tous le même habit : les tenues se voient sur les silhouettes et par l'emblème. `Outfits.json` attend tes modèles.
- Une forme brune pointue flotte en haut de l'image. Elle vient du modèle du joueur et existait déjà en phase 9.

## 11. Le code, fichier par fichier

Chaque fichier modifié, avec sa raison et sa différence complète.

### `Source/VoxelAIModule/Private/NpcGather.cpp` (nouveau fichier)

Côté serveur : choisir la place, donner les numéros, préparer et dire les discours.

```diff
--- avant
+++ apres
@@ -0,0 +1,501 @@
+#include "NpcGather.h"
+
+#include "ChunckManager.h"
+#include "NpcInside.h"
+#include "NpcLandSubsystem.h"
+#include "Clock/WorldClockSubsystem.h"
+#include "VoxelAIModule.h"
+#include "Engine/World.h"
+#include "GameFramework/Pawn.h"
+#include "GameFramework/PlayerController.h"
+#include "HAL/IConsoleManager.h"
+#include "HAL/PlatformTime.h"
+#include "Net/UnrealNetwork.h"
+#include "Settlement/FSettlementPlan.h"
+#include "Sim/SimAssembly.h"
+#include "Sim/SimFaith.h"
+#include "Sim/SimFeast.h"
+#include "Sim/SimGather.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimWorld.h"
+#include "Talk/NpcTalkSubsystem.h"
+#include "TownLife/TownCrowd.h"
+#include "TownLife/TownLifeSubsystem.h"
+
+namespace
+{
+	// Noms prefixes "NpcGat" : uniques dans le build unity.
+	constexpr double NpcGatPeriod = 0.5;
+	constexpr int64  NpcGatLate = 30 * 60;                     // secondes de jeu : au-dela, le village rattrape son retard
+	constexpr double NpcGatLineS = 10.0;         // une phrase toutes les dix secondes
+	constexpr double NpcGatReadS = 9.0;          // elle reste neuf secondes
+	constexpr double NpcGatLeadS = 3.0;          // le temps que le modele commence a ecrire
+	constexpr double NpcGatStayS = 10.0;         // reste dix secondes : on l'a remarque
+	constexpr int32  NpcGatRows = 40;
+
+	bool NpcGatMourn(const FSimGatherView& V) { return V.Kind == EGatherKind::Feast && V.Sub == (uint8)EFeast::Funeral; }
+
+	// Combien viendront : la place est choisie une fois, au debut, quand presque personne n'est la.
+	int32 NpcGatExpected(const FSimWorld& World, const FSimGatherView& V)
+	{
+		int32 Living = 0;
+		for (const FNpcRecord& R : World.Population) { Living += IsSimulatedNpc(R) ? 1 : 0; }
+		// Un vote par foyer, mais toute la maison vient : sept habitants sur dix etaient a l'assemblee de mai.
+		int32 Come = V.Kind == EGatherKind::Assembly ? Living * 7 / 10 : Living / 2;
+		if (World.Feasts.Tonight.Guests.Num() > 0 && V.Kind == EGatherKind::Feast) { Come = World.Feasts.Tonight.Guests.Num(); }
+		return FMath::Min(FMath::Max(V.Total, Come), GatherView::MaxPeople);      // on n'en place jamais davantage
+	}
+
+}
+
+// =====================================================================
+//  L'acteur d'un joueur
+// =====================================================================
+ANpcGatherActor::ANpcGatherActor()
+{
+	PrimaryActorTick.bCanEverTick = false;
+	bReplicates = true;
+	bOnlyRelevantToOwner = true;
+	SetNetUpdateFrequency(2.f);
+	SetCanBeDamaged(false);
+	SetActorEnableCollision(false);
+	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
+}
+
+bool ANpcGatherActor::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
+{
+	return RealViewer && RealViewer == GetOwner();
+}
+
+void ANpcGatherActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
+{
+	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
+	DOREPLIFETIME_CONDITION(ANpcGatherActor, Scenes, COND_OwnerOnly);
+}
+
+void ANpcGatherActor::SetScenes(const TArray<FTownGatherView>& In)
+{
+	Scenes.SetNum(In.Num());
+	for (int32 i = 0; i < In.Num(); ++i)
+	{
+		FNpcGatherScene& S = Scenes[i];
+		const FTownGatherView& V = In[i];
+		S.Kind = (uint8)V.Kind; S.Sub = V.Sub; S.Power = V.Power; S.Contest = V.Contest; S.bMourn = V.bMourn; S.bVoted = V.bVoted;
+		S.Yes = V.Yes; S.No = V.No; S.Total = V.Total; S.Center = V.CenterCm;
+		S.People.SetNum(V.People.Num());
+		for (int32 k = 0; k < V.People.Num(); ++k)
+		{
+			const FTownGatherPerson& P = V.People[k];
+			FNpcGatherRep& R = S.People[k];
+			R.Npc = P.Npc; R.Look = P.Look; R.HeightCm = P.HeightCm; R.Slot = P.Slot; R.Sex = P.Sex; R.Pose = P.Pose; R.Cloth = P.Cloth; R.Badge = P.Badge;
+		}
+	}
+	const APlayerController* PC = Cast<APlayerController>(GetOwner());
+	if (PC && PC->IsLocalController()) { Publish(); }
+}
+
+void ANpcGatherActor::OnRep_Scenes() { Publish(); }
+
+void ANpcGatherActor::Publish()
+{
+	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	if (!Town) { return; }
+	TArray<FTownGatherView> Out;
+	for (const FNpcGatherScene& S : Scenes)
+	{
+		FTownGatherView& V = Out.AddDefaulted_GetRef();
+		V.Kind = S.Kind < (uint8)EGatherKind::Count ? (EGatherKind)S.Kind : EGatherKind::None;
+		V.Sub = S.Sub; V.Power = S.Power; V.Contest = S.Contest; V.bMourn = S.bMourn; V.bVoted = S.bVoted; V.Yes = S.Yes; V.No = S.No; V.Total = S.Total; V.CenterCm = S.Center;
+		for (const FNpcGatherRep& R : S.People)
+		{
+			FTownGatherPerson& P = V.People.AddDefaulted_GetRef();
+			P.Npc = R.Npc; P.Look = R.Look; P.HeightCm = FMath::Clamp<uint16>(R.HeightCm, 50, 230); P.Sex = R.Sex;
+			P.Pose = R.Pose < (uint8)EGatherPose::Count ? R.Pose : 0; P.Cloth = R.Cloth; P.Badge = R.Badge; P.Slot = R.Slot;
+		}
+	}
+	Town->SetSimGathers(Out);
+}
+
+void ANpcGatherActor::ClientSpeech_Implementation(const FTalkScene& Speech, uint8 Line, uint32 Npc, const FString& Written, float Seconds)
+{
+	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
+	if (!Talk || !Speech.Lines.IsValidIndex(Line)) { return; }
+	const FString Text = Written.IsEmpty() ? TalkText::SimpleLine(Speech, Line, UNpcTalkSubsystem::LocalLanguage()) : Written;
+	Talk->Hear(Speech.Serial, Line, Npc, TalkText::FirstName(Speech.Who[0].Name), Text, FMath::Clamp(Seconds, 1.f, 30.f), false, true);
+}
+
+void ANpcGatherActor::ServerAskPage_Implementation()
+{
+	const double Now = FPlatformTime::Seconds();
+	if (Now < NextPage) { return; }
+	NextPage = Now + 1.0;
+	if (UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(GetWorld())) { Gather->SendPage(*this); }
+}
+
+void ANpcGatherActor::ClientPage_Implementation(bool bFirst, bool bLast, const TArray<FNpcHeardRow>& Rows)
+{
+	if (UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(GetWorld())) { Gather->TakePage(bFirst, bLast, Rows); }
+}
+
+// =====================================================================
+//  La page
+// =====================================================================
+FSimHeard FNpcHeardRow::Sim() const
+{
+	FSimHeard H;
+	H.Who = FNpcId(Who.Id); H.About = FNpcId(About.Id); H.Day = Day; H.School = FName(*School); H.Kind = Kind; H.Subject = Subject; H.Variant = Variant; H.Degree = Degree; H.Side = Side;
+	return H;
+}
+
+FString FNpcHeardRow::Text(ETalkLanguage Language) const
+{
+	FTalkScene S;
+	S.Who[0].Name = S.Who[1].Name = Who;
+	S.Lines.AddDefaulted();
+	if (Kind != (uint8)EHeard::Fact)
+	{
+		S.Speech.Add(Heard::SpeechKey(Sim()));
+		return TalkText::SimpleLine(S, 0, Language);
+	}
+	FTalkFact& F = S.Facts.AddDefaulted_GetRef();
+	F.DaysAgo = FTalkFact::NoDate;
+	F.Type = Subject; F.Degree = Degree; F.Subject = About;      // un dementi se dit ailleurs : la phrase « ce n'est pas vrai » seule ne dirait pas de quoi l'on parle
+	S.Lines[0].Topic = ETalkTopic::Fact;
+	S.Lines[0].Fact = 0;
+	FString T = TalkText::SimpleLine(S, 0, Language);
+	if (Side < 0) { T = (Language == ETalkLanguage::French ? TEXT("« Ce n'est pas vrai », à propos de : ") : TEXT("\"That is not true\", about: ")) + T; }
+	return T;
+}
+
+void UNpcGatherSubsystem::SendPage(ANpcGatherActor& Actor)
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
+	const APlayerController* PC = Cast<APlayerController>(Actor.GetOwner());
+	if (!Land || !Land->IsReady() || !Talk || !PC) { return; }
+	const FSimWorld& Village = *Land->GetVillage();
+	ETalkLanguage Language = ETalkLanguage::French;
+	FNpcId Me;
+	Talk->ListenerOf(*PC, Language, Me);
+	TArray<FSimHeard> Mine;
+	if (Me.IsValid()) { Heard::Of(Village, Me, Mine); }
+	auto Names = [Talk](uint32 Id) { return Talk->PlayerNameOf(Id); };
+	TArray<FNpcHeardRow> Rows;
+	bool bFirst = true;
+	for (int32 k = Mine.Num() - 1; k >= 0; --k)                  // la plus recente d'abord
+	{
+		FNpcHeardRow R;
+		if (!TalkScene::NameOf(Village, Mine[k].Who.Value, Names, R.Who)) { continue; }
+		if (Mine[k].About.IsValid()) { TalkScene::NameOf(Village, Mine[k].About.Value, Names, R.About); }
+		R.Day = Mine[k].Day; R.School = Mine[k].School.IsNone() ? FString() : Mine[k].School.ToString();
+		R.Kind = Mine[k].Kind; R.Subject = Mine[k].Subject; R.Variant = Mine[k].Variant; R.Degree = Mine[k].Degree; R.Side = Mine[k].Side;
+		Rows.Add(MoveTemp(R));
+		if (Rows.Num() == NpcGatRows) { Actor.ClientPage(bFirst, false, Rows); bFirst = false; Rows.Reset(); }
+	}
+	Actor.ClientPage(bFirst, true, Rows);
+}
+
+// =====================================================================
+//  Le sous-systeme
+// =====================================================================
+UNpcGatherSubsystem* UNpcGatherSubsystem::Get(const UWorld* World) { return World ? World->GetSubsystem<UNpcGatherSubsystem>() : nullptr; }
+bool UNpcGatherSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
+TStatId UNpcGatherSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcGatherSubsystem, STATGROUP_Tickables); }
+
+void UNpcGatherSubsystem::Tick(float DeltaTime)
+{
+	Super::Tick(DeltaTime);
+	UWorld* World = GetWorld();
+	if (!World) { return; }
+	if (World->GetNetMode() != NM_DedicatedServer) { TickScreen(); }
+	const double Now = FPlatformTime::Seconds();
+	if (Now < NextTick || World->GetNetMode() == NM_Client) { return; }
+	NextTick = Now + NpcGatPeriod;
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
+	if (Land && Land->IsReady())
+	{
+		TRACE_CPUPROFILER_EVENT_SCOPE(Npc_Gather);
+		TickServer(*Land);
+		WorstMs = FMath::Max(WorstMs, (FPlatformTime::Seconds() - Now) * 1000.0);
+	}
+}
+
+void UNpcGatherSubsystem::GiveSlots(TMap<uint32, uint32>& Slots, TArray<FTownGatherPerson>& People)
+{
+	TSet<uint32> Used;
+	TMap<uint32, uint32> Kept;
+	for (const FTownGatherPerson& P : People)
+	{
+		const uint32* S = Slots.Find(P.Npc);
+		if (S && (*S >> 16) == (uint32)TownGather::SeatOf((EGatherPose)P.Pose)) { Kept.Add(P.Npc, *S); Used.Add(*S); }
+	}
+	uint32 Next[(int32)EGatherSeat::Count] = {};
+	for (FTownGatherPerson& P : People)
+	{
+		const uint32 Seat = (uint32)TownGather::SeatOf((EGatherPose)P.Pose);
+		uint32* S = Kept.Find(P.Npc);
+		if (!S)
+		{
+			while (Used.Contains(Seat << 16 | Next[Seat])) { ++Next[Seat]; }
+			S = &Kept.Add(P.Npc, Seat << 16 | Next[Seat]);
+			Used.Add(*S);
+		}
+		P.Slot = (uint16)(*S & 0xffff);
+	}
+	Slots = MoveTemp(Kept);
+}
+
+void UNpcGatherSubsystem::PlanSpeech(UNpcLandSubsystem& Land, FStage& Stage, int32 Minute, double Now)
+{
+	const FSimWorld& Village = *Land.GetVillage();
+	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
+	const bool bAssembly = Stage.Kind == EGatherKind::Assembly;
+	// L'assemblee : le meme tour de dix minutes que la vue. La ceremonie : trois fois, au plus.
+	const int32 Turn = bAssembly ? Minute / 10 : (Minute - Village.FaithRules.CeremonyFrom) / 40;
+	const FTownGatherPerson* Lead = Stage.View.People.FindByPredicate([](const FTownGatherPerson& P) { return P.Pose == (uint8)EGatherPose::Lead; });
+	if (!Talk || !Lead || Stage.View.bVoted || Turn < 0 || (!bAssembly && Turn > 2)) { Stage.Speech = FTalkScene(); Stage.Lines.Reset(); Stage.Turn = INDEX_NONE; return; }
+	if (Turn == Stage.Turn && Lead->Npc == Stage.Speaker) { return; }
+	Stage.Turn = Turn;
+	Stage.TurnAt = Now + NpcGatLeadS;
+	Stage.Speaker = Lead->Npc;
+	Stage.Speech = FTalkScene();
+	Stage.Lines.Reset();
+	Stage.Written.Reset();
+	Stage.Asked.Reset();
+	Stage.Served.Reset();
+
+	const FNpcId Who(Lead->Npc);
+	const FNpcRecord* R = Village.FindNpc(Who);
+	if (!R) { return; }
+	const FSimFaith* F = FaithOf(Village, *R);
+	const FSchoolDef* School = F ? SchoolDef(Village, F->Has(FaithFlag::Pretends) ? Village.Cult.Dominant : F->School) : nullptr;   // celle qu'il MONTRE
+	const FSimFact* Said = nullptr;
+	auto Add = [&](EHeard Kind, uint8 Subject, int32 Variant, int32 Side = 0)
+	{
+		FSimHeard H;
+		H.Who = Who; H.Kind = (uint8)Kind; H.Subject = Subject; H.Variant = (uint8)(1 + (Variant % 3)); H.Side = (int8)Side;
+		H.School = School ? School->Id : NAME_None;
+		Stage.Lines.Add(H);
+	};
+	if (bAssembly)
+	{
+		TArray<FNpcId> Speakers;
+		TArray<int32> Sides;
+		AssemblySpeakers(Village, Speakers, &Sides);
+		const int32 At = Speakers.IndexOfByKey(Who);
+		if (At == INDEX_NONE || !Sides.IsValidIndex(At)) { return; }
+		// Trois textes par camp : deux orateurs du meme avis ne disent pas la meme chose l'un apres l'autre.
+		int32 Before = 0;
+		for (int32 k = 0; k < At; ++k) { Before += Sides[k] == Sides[At] ? 1 : 0; }
+		Add(EHeard::Assembly, Village.Assembly.Topic, Before + Turn / FMath::Max(1, Speakers.Num()), Sides[At]);
+	}
+	else if (School)
+	{
+		const FSermonPlan Sermon = PlanSermon(Village);
+		const int32 V = Stage.Day + Turn;
+		Add(EHeard::Opening, 0, V);
+		Add(EHeard::Sermon, (uint8)Sermon.Kind, V);
+		if (Turn == 0 && Sermon.Said) { Said = Sermon.Said; Add(EHeard::Fact, (uint8)Said->Type, 0, 1); Stage.Lines.Last().About = Said->Subject; Stage.Lines.Last().Degree = Said->Source == Who || Said->Subject == Who ? 0 : 1; }
+		Add(EHeard::Prayer, 0, V);
+	}
+	if (Stage.Lines.Num() == 0) { return; }
+	const uint32 Serial = HashCombineFast(HashCombineFast((uint32)Stage.Day, 0x11E0u + (uint32)Stage.Kind), HashCombineFast((uint32)Turn, Who.Value)) | 0x80000000u;
+	if (!TalkScene::BuildSpeech(Village, Who, Said, Stage.Lines, Stage.View.Total, [Talk](uint32 Id) { return Talk->PlayerNameOf(Id); }, Serial, Stage.Speech)) { Stage.Speech = FTalkScene(); Stage.Lines.Reset(); return; }
+	const AChunckManager* Manager = Land.GetManager();
+	const double Vox = Manager ? FMath::Max((double)Manager->VoxelSize, 1.0) : 1.0;
+	Stage.MouthZ = Manager ? Manager->TerrainGenerator.ComputeHeight((float)(Stage.Center.X / Vox), (float)(Stage.Center.Y / Vox)) * Vox + 155.0 : 0.0;
+}
+
+void UNpcGatherSubsystem::Speak(UNpcLandSubsystem& Land, FStage& Stage, double Now)
+{
+	if (Stage.Lines.Num() == 0) { return; }
+	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
+	FSimWorld& Village = *Land.GetVillage();
+	const FVector Mouth(Stage.Center, Stage.MouthZ);
+	const double Since = Now - Stage.TurnAt;
+	const int32 Line = Since < 0.0 ? INDEX_NONE : (int32)(Since / NpcGatLineS);
+	const double Left = NpcGatReadS - FMath::Fmod(FMath::Max(Since, 0.0), NpcGatLineS);
+	for (const FViewer& V : Viewers)
+	{
+		const APlayerController* PC = V.PC.Get();
+		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+		ANpcGatherActor* Actor = V.Actor.Get();
+		if (!Pawn || !Actor) { continue; }
+		const FVector Ear = Pawn->GetPawnViewLocation();
+		const double Dist = FVector::Dist(Ear, Mouth);
+		ETalkLanguage Language = ETalkLanguage::French;
+		FNpcId Me;
+		Talk->ListenerOf(*PC, Language, Me);
+		if (Dist < 2.0 * SpeechCm && !Stage.Asked.Contains(Language))
+		{
+			Stage.Asked.Add(Language);
+			const TWeakObjectPtr<UNpcGatherSubsystem> Weak(this);
+			const uint32 Serial = Stage.Speech.Serial;
+			Talk->WriteSpeech(Stage.Speech, Language, [Weak, Serial, Language](const TArray<FString>& Lines, const FString&)
+			{
+				UNpcGatherSubsystem* Self = Weak.Get();
+				FStage* Mine = Self && Lines.Num() > 0 ? Self->Stages.FindByPredicate([Serial](const FStage& X) { return X.Speech.Serial == Serial; }) : nullptr;
+				if (Mine) { Mine->Written.Add(Language, Lines); }        // ne change que les phrases pas encore dites
+			});
+		}
+		if (!Stage.Lines.IsValidIndex(Line) || Left < 4.0 || Dist > SpeechCm) { continue; }
+		const TPair<uint32, uint8> Key(Actor->GetUniqueID(), (uint8)Line);
+		if (Stage.Served.Contains(Key)) { continue; }
+		if (Dist > BehindWallCm && Talk->IsWallBetween(Mouth, Ear, PC)) { continue; }
+		Stage.Served.Add(Key);
+		const TArray<FString>* Written = Stage.Written.Find(Language);
+		Actor->ClientSpeech(Stage.Speech, (uint8)Line, Stage.Speaker, Written && Written->IsValidIndex(Line) ? (*Written)[Line] : FString(), (float)Left);
+		++Sent;
+		const FSimHeard& Said = Stage.Lines[Line];
+		if (Me.IsValid() && (Said.Kind != (uint8)EHeard::Fact || Heard::IsAboutFaith(Said.Subject)))
+		{
+			FSimHeard H = Said;
+			H.Player = Me;
+			Heard::Keep(Village, H);
+		}
+	}
+}
+
+void UNpcGatherSubsystem::TickServer(UNpcLandSubsystem& Land)
+{
+	FSimWorld& Village = *Land.GetVillage();
+	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
+	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
+	const AChunckManager* M = Land.GetManager();
+	if (!Town || !Town->GetPlan() || !Inside || !Talk || !M || !M->SettlementPlan.IsValid()) { return; }
+	const double Now = FPlatformTime::Seconds();
+	const int32 Today = (int32)(Village.Now / SimTime::Day), Minute = (int32)((Village.Now % SimTime::Day) / 60);
+
+	// Apres un saut d'horloge, le village rattrape son retard : ce qu'il traverse alors n'est pas maintenant.
+	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
+	const bool bLate = Clock && Clock->IsReady() && Clock->GetSimTime() - Village.Now > NpcGatLate;
+	TArray<FSimGatherView> Views;
+	if (!bLate) { GatherView::Collect(Village, Views); }
+	TArray<FStage> Old = MoveTemp(Stages);
+	Stages.Reset();
+	for (const FSimGatherView& V : Views)
+	{
+		const bool bMourn = NpcGatMourn(V);
+		const int32 Had = Old.IndexOfByPredicate([&](const FStage& X) { return X.Kind == V.Kind && X.Day == Today && X.Place == V.Place.Value && X.bMourn == bMourn; });
+		FStage& S = Had != INDEX_NONE ? Stages.Add_GetRef(MoveTemp(Old[Had])) : Stages.AddDefaulted_GetRef();
+		if (Had == INDEX_NONE)
+		{
+			S.Kind = V.Kind; S.Day = Today; S.Place = V.Place.Value; S.bMourn = bMourn;
+			S.RadiusCm = TownGather::RadiusFor(V.Kind, bMourn, NpcGatExpected(Village, V));
+			const FSimLocation* L = FindLocation(Village, V.Place);
+			FVector2D Near = L ? FVector2D(L->PositionMeters.X, L->PositionMeters.Y) * 100.0 : FVector2D::ZeroVector;
+			const int32 At = M->SettlementPlan->FindBuildingIndex(Inside->BuildingOf(V.Place));
+			if (At != INDEX_NONE) { Near = FVector2D(BuildingCenterXY(M->SettlementPlan->Buildings[At])) * FMath::Max(1.0, (double)M->VoxelSize); }
+			S.Near = Near;
+		}
+		if (!S.bReady)                                           // l'endroit se cherche hors du fil principal : la scene parait quand il est la
+		{
+			const EGatherSite Site = Town->GetGatherSite(S.Near, S.RadiusCm, S.Center);
+			if (Site == EGatherSite::Searching) { continue; }
+			S.bReady = true;
+			S.bFound = Site == EGatherSite::Found;
+			if (!S.bFound) { S.Center = S.Near; }                    // village sans place libre : autour du batiment, plutot que rien
+		}
+		FTownGatherView& W = S.View;
+		W.Kind = V.Kind; W.Sub = V.Sub; W.Power = V.Power; W.Contest = V.Contest; W.bMourn = bMourn; W.bVoted = V.bVoted; W.Yes = V.Yes; W.No = V.No; W.Total = V.Total; W.CenterCm = S.Center;
+		W.People.SetNum(V.People.Num());
+		for (int32 k = 0; k < V.People.Num(); ++k) { static_cast<FSimGatherPerson&>(W.People[k]) = V.People[k]; }
+		GiveSlots(S.Slots, W.People);
+		if (S.Kind != EGatherKind::Feast) { PlanSpeech(Land, S, Minute, Now); }
+	}
+
+	TArray<FViewer> Before = MoveTemp(Viewers);
+	Viewers.Reset();
+	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
+	{
+		APlayerController* PC = It->Get();
+		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+		if (!Pawn) { continue; }
+		FViewer V;
+		V.PC = PC;
+		if (const FViewer* K = Before.FindByPredicate([PC](const FViewer& X) { return X.PC == PC; })) { V = *K; }
+		if (!V.Actor.IsValid())
+		{
+			FActorSpawnParameters Params;
+			Params.Owner = PC;
+			Params.ObjectFlags |= RF_Transient;
+			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
+			V.Actor = GetWorld()->SpawnActor<ANpcGatherActor>(ANpcGatherActor::StaticClass(), FTransform::Identity, Params);
+		}
+		if (!V.Actor.IsValid()) { continue; }
+		const FVector2D At(Pawn->GetPawnViewLocation());               // la position du personnage, jamais celle de sa camera
+		TArray<FTownGatherView> Near;
+		bool bPraying = false;
+		for (const FStage& S : Stages)
+		{
+			if (!S.bReady) { continue; }
+			const double D = FVector2D::Distance(At, S.Center) - S.RadiusCm;
+			if (D <= TownGather::SendCm) { Near.Add(S.View); }
+			bPraying |= S.Kind == EGatherKind::Ceremony && D < 300.0;
+		}
+		V.Actor->SetScenes(Near);
+		// Un etranger au fond de la ceremonie est un fait. Il n'a rien d'autre a faire : il regarde.
+		if (!bPraying) { V.Since = 0.0; }
+		else if (V.Since == 0.0) { V.Since = Now; }
+		else if (Now - V.Since > NpcGatStayS && V.NoticedDay != Today)
+		{
+			ETalkLanguage Language = ETalkLanguage::French;
+			FNpcId Me;
+			if (Talk->ListenerOf(*PC, Language, Me) && Me.IsValid()) { V.NoticedDay = Today; Heard::NoticeStranger(Village, Me); }
+		}
+		Viewers.Add(V);
+	}
+	for (const FViewer& X : Before) { if (!X.PC.IsValid() && X.Actor.IsValid()) { X.Actor->Destroy(); } }
+	for (FStage& S : Stages) { Speak(Land, S, Now); }
+}
+
+FString UNpcGatherSubsystem::Describe() const
+{
+	FString Out = FString::Printf(TEXT("RASSEMBLEMENTS | %d scenes, %d joueurs, %d phrases envoyees, serveur %.3f ms au pire"), Stages.Num(), Viewers.Num(), Sent, WorstMs);
+	for (const FStage& S : Stages)
+	{
+		Out += FString::Printf(TEXT("\n  %s en (%.0f m, %.0f m)%s : %d presents, %d envoyes"), GatherView::KindName(S.Kind), S.Center.X / 100.0, S.Center.Y / 100.0, S.bFound ? TEXT("") : TEXT(", sans place libre"), S.View.Total, S.View.People.Num());
+		if (S.View.bVoted) { Out += FString::Printf(TEXT(", vote : %d mains pour, %d contre"), S.View.Yes, S.View.No); }
+		for (int32 k = 0; k < S.Speech.Lines.Num(); ++k) { Out += FString::Printf(TEXT("\n    %s : %s"), *TalkText::FirstName(S.Speech.Who[0].Name), *TalkText::SimpleLine(S.Speech, k, UNpcTalkSubsystem::LocalLanguage())); }
+	}
+	const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	if (Town && Town->GetCrowd()) { Out += TEXT("\n") + Town->GetCrowd()->DescribeGather(); }   // ce que l'ecran a coute, sur cette machine
+	return Out;
+}
+
+bool UNpcGatherSubsystem::GoTo()
+{
+	APlayerController* PC = GetWorld()->GetFirstPlayerController();
+	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	const AChunckManager* M = Land ? Land->GetManager() : nullptr;
+	if (!Pawn || !M || Stages.Num() == 0 || GetWorld()->GetNetMode() == NM_Client) { return false; }
+	const FStage& S = Stages[0];
+	if (!S.bReady) { return false; }
+	const double Vox = FMath::Max(1.0, (double)M->VoxelSize);
+	auto Ground = [&](const FVector2D& P) { return FVector(P, M->TerrainGenerator.ComputeHeight((float)(P.X / Vox), (float)(P.Y / Vox)) * Vox); };
+	// Du cote des arcs, un peu en hauteur, tourne vers celui qui parle.
+	const FVector To = Ground(S.Center) + FVector(0.0, 0.0, 120.0), From = Ground(S.Center + FVector2D(S.RadiusCm + 350.0, 0.0)) + FVector(0.0, 0.0, 380.0);
+	Pawn->SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics);
+	PC->SetControlRotation((To - From).Rotation());
+	return true;
+}
+
+namespace
+{
+	FAutoConsoleCommandWithWorldAndArgs GNpcGather(TEXT("VoxelAI.Gather"), TEXT("Ceremonies, assemblees et fetes en cours. « aller » : y emmene le joueur, pour regarder."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
+		{
+			UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(World);
+			if (!Gather) { return; }
+			if (Args.Num() > 0 && Args[0] == TEXT("aller")) { UE_LOG(LogVoxelAI, Display, TEXT("RASSEMBLEMENTS | aller : %s"), Gather->GoTo() ? TEXT("fait") : TEXT("aucune scene en ce moment")); }
+			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Gather->Describe());
+		}));
+
+	FAutoConsoleCommandWithWorldAndArgs GNpcHeard(TEXT("VoxelAI.Heard"), TEXT("La page « ce que j'ai entendu » de ce joueur."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
+		{
+			if (UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(World)) { Gather->TogglePage(); }
+		}));
+}
```

### `Source/VoxelAIModule/Private/NpcHeardWindow.cpp` (nouveau fichier)

La page elle-même, touche N.

```diff
--- avant
+++ apres
@@ -0,0 +1,160 @@
+#include "NpcGather.h"
+
+#include "Engine/Engine.h"
+#include "Engine/GameViewportClient.h"
+#include "Engine/World.h"
+#include "EngineUtils.h"
+#include "GameFramework/PlayerController.h"
+#include "InputCoreTypes.h"
+#include "Sim/SimFaith.h"
+#include "Sim/SimNames.h"
+#include "Sim/SimCalendar.h"
+#include "Styling/CoreStyle.h"
+#include "Talk/NpcTalkSubsystem.h"
+#include "UObject/UObjectIterator.h"
+#include "Widgets/Input/SButton.h"
+#include "Widgets/Layout/SBorder.h"
+#include "Widgets/Layout/SBox.h"
+#include "Widgets/Layout/SScrollBox.h"
+#include "Widgets/SBoxPanel.h"
+#include "Widgets/SCompoundWidget.h"
+#include "Widgets/Text/STextBlock.h"
+
+// Phase 11E : la page « ce que j'ai entendu ». Elle rapporte, elle ne corrige pas : vrai ou faux, avec qui l'a dit et quand.
+// Elle n'ajoute rien que le joueur n'ait entendu. Deux versions contraires restent cote a cote.
+class SNpcHeard : public SCompoundWidget
+{
+public:
+	SLATE_BEGIN_ARGS(SNpcHeard) {}
+	SLATE_END_ARGS()
+
+	virtual bool SupportsKeyboardFocus() const override { return true; }
+	virtual FReply OnKeyDown(const FGeometry& G, const FKeyEvent& Key) override
+	{
+		if ((Key.GetKey() == EKeys::Escape || Key.GetKey() == EKeys::N) && Gather.IsValid()) { Gather->TogglePage(); return FReply::Handled(); }
+		return SCompoundWidget::OnKeyDown(G, Key);
+	}
+
+	void Construct(const FArguments&, UNpcGatherSubsystem* In)
+	{
+		Gather = In;
+		ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)
+		[
+			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.018f, 0.015f, 0.93f)).Padding(FMargin(22.f, 16.f))
+			[
+				SNew(SBox).WidthOverride(860.f).HeightOverride(560.f)
+				[
+					SNew(SVerticalBox)
+					+ SVerticalBox::Slot().AutoHeight()[ Line(English() ? TEXT("What I have heard") : TEXT("Ce que j'ai entendu"), 18, FLinearColor::White, true) ]
+					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 8.f)[ Line(English() ? TEXT("True or false: only what was said, who said it, and when.") : TEXT("Vrai ou faux : seulement ce qui a été dit, par qui, et quand."), 11, FLinearColor(0.65f, 0.62f, 0.55f), false) ]
+					+ SVerticalBox::Slot().FillHeight(1.f)[ SAssignNew(Rows, SScrollBox) ]
+				]
+			]
+		];
+		Fill();
+	}
+
+	void Fill()
+	{
+		if (!Rows.IsValid() || !Gather.IsValid()) { return; }
+		Rows->ClearChildren();
+		const TArray<FNpcHeardRow>& Page = Gather->GetPage();
+		if (Page.Num() == 0) { Add(Line(English() ? TEXT("Nothing yet. Go and listen: a ceremony, an assembly, two people talking.") : TEXT("Rien encore. Va écouter : une cérémonie, une assemblée, deux personnes qui parlent."), 13, FLinearColor(0.8f, 0.8f, 0.8f), false)); return; }
+		// Une partie par ecole, dans l'ordre du catalogue ; puis ce que l'on raconte ; puis les assemblees.
+		TArray<FString> Schools;
+		if (const TSharedPtr<const FSchoolBook> Book = LoadDefaultSchools()) { for (const FSchoolDef& S : Book->List) { Schools.Add(S.Id.ToString()); } }
+		const TCHAR* Code = English() ? TEXT("en") : TEXT("fr");
+		for (const FString& S : Schools)
+		{
+			Part(Page, SimNameTextIn(Code, FString::Printf(TEXT("School.%s.The"), *S)), [&S](const FNpcHeardRow& R) { return R.School == S && R.Kind != (uint8)EHeard::Fact && R.Kind != (uint8)EHeard::Assembly; });
+		}
+		Part(Page, English() ? TEXT("What people say") : TEXT("Ce que l'on raconte"), [](const FNpcHeardRow& R) { return R.Kind == (uint8)EHeard::Fact; });
+		Part(Page, English() ? TEXT("At the assembly") : TEXT("À l'assemblée"), [](const FNpcHeardRow& R) { return R.Kind == (uint8)EHeard::Assembly; });
+	}
+
+private:
+	TWeakObjectPtr<UNpcGatherSubsystem> Gather;
+	TSharedPtr<SScrollBox> Rows;
+
+	static bool English() { return UNpcTalkSubsystem::LocalLanguage() == ETalkLanguage::English; }
+
+	static TSharedRef<SWidget> Line(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold)
+	{
+		return SNew(STextBlock).Text(FText::FromString(Text)).Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size)).ColorAndOpacity(Color).AutoWrapText(true);
+	}
+	void Add(const TSharedRef<SWidget>& W, float Above = 4.f) { Rows->AddSlot().Padding(0.f, Above, 12.f, 0.f)[W]; }
+
+	static TSharedRef<SWidget> Said(const FNpcHeardRow& R)
+	{
+		const FSimDate D = SimCalendar::ToDate((FSimTime)R.Day * SimTime::Day);
+		const FString By = FString::Printf(TEXT("%s, %s %d/%d/%lld"), *TalkText::FullName(R.Who), English() ? TEXT("on") : TEXT("le"), D.DayOfMonth, D.Month + 1, D.Year);
+		return SNew(SVerticalBox)
+			+ SVerticalBox::Slot().AutoHeight()[ Line(TEXT("« ") + R.Text(UNpcTalkSubsystem::LocalLanguage()) + TEXT(" »"), 13, FLinearColor(0.95f, 0.93f, 0.88f), false) ]
+			+ SVerticalBox::Slot().AutoHeight()[ Line(By, 10, FLinearColor(0.6f, 0.57f, 0.5f), false) ];
+	}
+
+	void Part(const TArray<FNpcHeardRow>& Page, const FString& Title, TFunctionRef<bool(const FNpcHeardRow&)> Keep)
+	{
+		TArray<const FNpcHeardRow*> Mine;
+		for (const FNpcHeardRow& R : Page) { if (Keep(R)) { Mine.Add(&R); } }
+		if (Mine.Num() == 0) { return; }
+		Add(Line(Title.Left(1).ToUpper() + Title.Mid(1), 15, FLinearColor(0.85f, 0.7f, 0.4f), true), 14.f);
+		TSet<int32> Done;
+		for (int32 k = 0; k < Mine.Num(); ++k)
+		{
+			if (Done.Contains(k)) { continue; }
+			int32 Other = INDEX_NONE;
+			for (int32 o = k + 1; o < Mine.Num() && Other == INDEX_NONE; ++o) { if (!Done.Contains(o) && Heard::Contrary(Mine[k]->Sim(), Mine[o]->Sim())) { Other = o; } }
+			if (Other == INDEX_NONE) { Add(Said(*Mine[k])); continue; }
+			Done.Add(Other);
+			Add(SNew(SHorizontalBox)
+				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 14.f, 0.f)[ Said(*Mine[k]) ]
+				+ SHorizontalBox::Slot().FillWidth(1.f)[ Said(*Mine[Other]) ]);
+		}
+	}
+};
+
+void UNpcGatherSubsystem::TakePage(bool bFirst, bool bLast, const TArray<FNpcHeardRow>& Rows)
+{
+	if (bFirst) { Coming.Reset(); }
+	if (Coming.Num() < 2 * Heard::MaxPerPlayer) { Coming.Append(Rows); }
+	if (!bLast) { return; }
+	Page = MoveTemp(Coming);
+	Coming.Reset();
+	if (Window.IsValid()) { Window->Fill(); }
+}
+
+void UNpcGatherSubsystem::ClosePage()
+{
+	if (!Window.IsValid()) { return; }
+	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr) { Viewport->RemoveViewportWidgetContent(Window.ToSharedRef()); }
+	Window.Reset();
+	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr) { PC->SetInputMode(FInputModeGameOnly()); PC->SetShowMouseCursor(false); }
+}
+
+void UNpcGatherSubsystem::TogglePage()
+{
+	if (Window.IsValid()) { ClosePage(); return; }
+	APlayerController* PC = GetWorld()->GetFirstPlayerController();
+	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
+	if (!PC || !PC->IsLocalController() || !Viewport) { return; }
+	for (TObjectIterator<ANpcGatherActor> It; It; ++It) { if (It->GetWorld() == GetWorld() && !It->IsTemplate() && It->GetOwner() == PC) { It->ServerAskPage(); break; } }
+	Window = SNew(SNpcHeard, this);
+	Viewport->AddViewportWidgetContent(Window.ToSharedRef(), 9);
+	FInputModeUIOnly Mode;
+	Mode.SetWidgetToFocus(Window);
+	PC->SetInputMode(Mode);
+	PC->SetShowMouseCursor(true);
+}
+
+void UNpcGatherSubsystem::TickScreen()
+{
+	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
+	if (PC && PC->IsLocalController() && !Window.IsValid() && PC->WasInputKeyJustPressed(EKeys::N)) { TogglePage(); }
+}
+
+void UNpcGatherSubsystem::Deinitialize()
+{
+	ClosePage();
+	Super::Deinitialize();
+}
```

### `Source/VoxelAIModule/Private/NpcInside.cpp` (modifié)

Envoyer ce décor aux joueurs proches.

```diff
--- avant
+++ apres
@@ -18,4 +18,5 @@
 #include "Settlement/FSettlementPlan.h"
 #include "Sim/SimDailyLife.h"
+#include "Sim/SimFaith.h"
 #include "Sim/SimJustice.h"
 #include "Sim/SimOutlaw.h"
@@ -43,4 +44,5 @@
 		if (Place == TEXT("Mill")) { return T == EBuildingType::Mill; }
 		if (Place == TEXT("Forge")) { return T == EBuildingType::Workshop; }
+		if (Place == TEXT("Church")) { return T == EBuildingType::Church; }
 		return false;                                            // champ, mine, coupe de bois, camp : dehors
 	}
@@ -81,4 +83,5 @@
 		R.Kind = In[i].Kind;
 		R.Type = In[i].Type;
+		R.Decor = In[i].Decor;
 		R.People.SetNum(In[i].People.Num());
 		for (int32 k = 0; k < In[i].People.Num(); ++k)
@@ -106,4 +109,5 @@
 		V.Kind = R.Kind;
 		V.Type = R.Type;
+		V.Decor = R.Decor;
 		for (const FNpcInsideRep& P : R.People)
 		{
@@ -171,5 +175,5 @@
 			}
 			// Un petit village n'a pas de batiment de ce type : on boit, ou l'on forge, dans la maison libre la plus proche.
-			if (Best == INDEX_NONE && Pass == 1 && (L.PlaceType == TEXT("Tavern") || L.PlaceType == TEXT("Forge")))
+			if (Best == INDEX_NONE && Pass == 1 && (L.PlaceType == TEXT("Tavern") || L.PlaceType == TEXT("Forge") || L.PlaceType == TEXT("Church")))
 			{
 				for (const FBuildingDesc& B : Plan.Buildings)
@@ -271,5 +275,6 @@
 			InteriorView::CollectInside(Village, FLocationId{ N.Place }, R.People);
 			if (Trade) { R.People.RemoveAll([Trade](const FSimInsideView& P) { return Trade->IsOutside(P.Npc); }); }   // phase 10E : il est derriere son etal, dehors
-			if (R.People.Num() > 0) { Rooms.Add(MoveTemp(R)); }
+			if (Village.Cult.Place.Value == N.Place && Village.Cult.Place.IsValid()) { R.Decor = (uint8)PowerOfSchool(Village, Village.Cult.Dominant); }   // phase 11E
+			if (R.People.Num() > 0 || R.Decor != 0) { Rooms.Add(MoveTemp(R)); }
 		}
 		if (Viewers.Num() == 0) { TickWounded(Rooms); }
```

### `Source/VoxelAIModule/Private/NpcLandSubsystem.cpp` (modifié)

`VoxelAI.VillageSchool` impose une école, pour essayer.

```diff
--- avant
+++ apres
@@ -28,4 +28,6 @@
 static TAutoConsoleVariable<int32> CVarNpcVillage(TEXT("VoxelAI.VillageSite"), -1,
 	TEXT("Site dont les habitants sont simules un par un (a regler avant la partie). -1 : le premier village. -2 : aucun."));
+static TAutoConsoleVariable<FString> CVarNpcVillageSchool(TEXT("VoxelAI.VillageSchool"), TEXT(""),
+	TEXT("Impose l'ecole du village simule, par sa cle dans Religions.json (a donner au lancement, pour un essai). Vide : celle du lieu."));
 static TAutoConsoleVariable<float> CVarNpcVillageBudgetMs(TEXT("VoxelAI.VillageBudgetMs"), 0.5f,
 	TEXT("Temps maximal par frame pour faire vivre le village simule, en ms."));
@@ -318,4 +320,5 @@
 	Config.Town.OriginMeters = FIntVector(NpcLandToMeters(Site->CenterVox.X, VoxCm), NpcLandToMeters(Site->CenterVox.Y, VoxCm), NpcLandToMeters(Site->GroundZ, VoxCm));
 	Config.Town.HousePositionsMeters = Houses;
+	Config.Faith.ForcedSchool = FName(*CVarNpcVillageSchool.GetValueOnGameThread());
 	Config.Town.bHasCemetery = bChurch;
 	Config.Town.CemeteryMeters = ChurchMeters;
```

### `Source/VoxelAIModule/Private/Talk/NpcTalkSubsystem.cpp` (modifié)

Faire écrire un discours, et garder les phrases sur la religion dans la page.

```diff
--- avant
+++ apres
@@ -219,4 +219,19 @@
 }
 
+bool UNpcTalkSubsystem::ListenerOf(const APlayerController& PC, ETalkLanguage& OutLanguage, FNpcId& OutNpc) const
+{
+	const FListener* L = Listeners.FindByPredicate([&PC](const FListener& X) { return X.PC == &PC; });
+	if (!L) { return false; }
+	OutNpc = L->Npc;
+	OutLanguage = L->Ear.IsValid() ? L->Ear->Language : LocalLanguage();
+	return true;
+}
+
+void UNpcTalkSubsystem::WriteSpeech(const FTalkScene& Scene, ETalkLanguage Language, TFunction<void(const TArray<FString>& Lines, const FString& Why)> OnLines)
+{
+	EnsureModel();
+	if (Writer->IsReady()) { Writer->RequestLines(Scene, Language, MoveTemp(OnLines)); }
+}
+
 void UNpcTalkSubsystem::TickServer(UNpcLandSubsystem& Land, double GameSeconds, double Scale)
 {
@@ -478,5 +493,5 @@
 {
 	using TalkHearing::EVoice;
-	const FSimWorld& Village = *Land.GetVillage();
+	FSimWorld& Village = *Land.GetVillage();
 	const FTalkLine& L = Talk.Scene.Lines[Line];
 	const FVector2D Spot[2] = { Talk.View.Who[0].In.Last(), Talk.View.Who[1].In.Last() };
@@ -544,4 +559,13 @@
 		++Sent;
 		++Ear->LinesSent;
+		// Phase 11E : ce qu'il entend dire de la foi entre dans sa page, vrai ou faux. Rien s'ils ont change de sujet devant lui.
+		if (Voice != EVoice::Changed && P.Npc.IsValid() && L.Topic == ETalkTopic::Fact && Talk.Scene.Facts.IsValidIndex(L.Fact) && Heard::IsAboutFaith(Talk.Scene.Facts[L.Fact].Type))
+		{
+			const FTalkFact& Told = Talk.Scene.Facts[L.Fact];
+			FSimHeard H;
+			H.Player = P.Npc; H.Who = FNpcId(Talk.View.Who[L.Who].Npc); H.About = FNpcId(Told.Subject.Id);
+			H.Kind = (uint8)EHeard::Fact; H.Subject = Told.Type; H.Degree = Told.Degree; H.Side = Told.bDenied ? -1 : 1;
+			Heard::Keep(Village, H);
+		}
 		Ear->ClientHear(Talk.Scene.Serial, (uint8)Line, Talk.View.Who[L.Who].Npc, TalkText::FirstName(Talk.Scene.Who[L.Who].Name), Text, (float)Left, Voice == EVoice::Low, Voice == EVoice::Changed);
 	}
```

### `Source/VoxelAIModule/Private/Talk/TalkPrompt.cpp` (modifié)

La demande d'un discours, et deux refus de plus.

```diff
--- avant
+++ apres
@@ -1,3 +1,5 @@
 #include "Talk/TalkScene.h"
+#include "Sim/SimLegend.h"
+#include "Sim/SimNames.h"
 #include "Sim/SimEmotion.h"
 #include "Dom/JsonObject.h"
@@ -100,4 +102,43 @@
 	}
 
+	// Phase 11E : le nom d'une legende ou d'un maitre. Il n'est jamais dans une demande, il ne doit donc jamais revenir.
+	bool TalkPromptLegend(const FString& Lower)
+	{
+		static const TSet<FString> Names = []
+		{
+			TSet<FString> Out;
+			const TSharedPtr<const FLegendBook> Book = LoadDefaultLegends();
+			auto Add = [&Out](const FString& Name) { TArray<FTalkPromptToken> Parts; TalkPromptTokens(Name, Parts); for (const FTalkPromptToken& P : Parts) { if (P.Text.Len() > 2) { Out.Add(P.Text.ToLower()); } } };
+			if (Book.IsValid()) { for (const FLegendDef& L : Book->Legends) { Add(L.Name); } for (const FMasterDef& M : Book->Masters) { Add(M.Name); } }
+			return Out;
+		}();
+		return Names.Contains(Lower);
+	}
+
+	// Phase 11E : la consigne d'un discours. Il recoit l'ecole, le sujet, les faits, le caractere et le public ; il ne decide de rien.
+	void TalkPromptSpeech(const FTalkScene& S, ETalkLanguage Language, FString& OutSystem, FString& OutUser)
+	{
+		const bool bFr = Language == ETalkLanguage::French;
+		const FTalkPerson& P = S.Who[0];
+		OutSystem = bFr
+			? TEXT("Tu donnes sa voix à une personne qui parle devant tout un village du Moyen Âge, dans un jeu. Chaque phrase est donnée avec son sens exact. Dis la même chose autrement, avec ses mots à elle : simple, à voix haute, sans emphase. ")
+			  TEXT("Règles : même nombre de répliques, même ordre, « qui » vaut toujours 0. Une phrase courte, deux au plus. N'ajoute aucun événement, aucun nom, aucun nombre, aucune force, aucun dieu. Garde tous les noms cités, et le doute (« on m'a dit »). Aucun mot moderne. Écris en français.")
+			: TEXT("You give a voice to one person who speaks before a whole medieval village, in a game. Each line is given with its exact meaning. Say the same thing differently, in their own words: plain, aloud, without pomp. ")
+			  TEXT("Rules: same number of lines, same order, \"qui\" is always 0. One short sentence, two at most. Add no event, no name, no number, no strength, no god. Keep every name given, and any doubt (\"I was told\"). No modern word. Write in English.");
+		const FString First = TalkText::FirstName(P.Name);
+		OutUser = bFr
+			? FString::Printf(TEXT("Saison : %s. Public : %d villageois.\n0 = %s, %d ans, %s"), TalkPromptSeasons[S.Season & 3].Fr, (int32)S.Audience, *First, (int32)P.Age, P.Name.bFemale ? TEXT("une femme") : TEXT("un homme"))
+			: FString::Printf(TEXT("Season: %s. Audience: %d villagers.\n0 = %s, %d years old, %s"), TalkPromptSeasons[S.Season & 3].En, (int32)S.Audience, *First, (int32)P.Age, P.Name.bFemale ? TEXT("a woman") : TEXT("a man"));
+		if (P.Trait != 0)
+		{
+			const FTalkPromptWord& W = TalkPromptTraits[(FMath::Abs(P.Trait) - 1) % UE_ARRAY_COUNT(TalkPromptTraits)][P.Trait < 0 ? 1 : 0];
+			OutUser += bFr ? FString::Printf(TEXT(", caractère %s"), W.Fr) : FString::Printf(TEXT(", %s by nature"), W.En);
+		}
+		if (!S.School.IsEmpty()) { OutUser += (bFr ? TEXT(", école : ") : TEXT(", school: ")) + SimNameTextIn(bFr ? TEXT("fr") : TEXT("en"), FString::Printf(TEXT("School.%s.The"), *S.School)); }
+		OutUser += bFr ? TEXT("\nRépliques :\n") : TEXT("\nLines:\n");
+		for (int32 i = 0; i < S.Lines.Num(); ++i) { OutUser += FString::Printf(TEXT("%d. qui 0 : %s\n"), i + 1, *TalkText::SimpleLine(S, i, Language)); }
+		OutUser += bFr ? TEXT("Écris ces répliques en français.") : TEXT("Write these lines in English.");
+	}
+
 	int32 TalkPromptNumber(const FString& Lower)
 	{
@@ -116,4 +157,5 @@
 	TArray<FString> Real;
 	const FTalkScene S = TalkPromptMask(Scene, Real);
+	if (S.IsSpeech()) { TalkPromptSpeech(S, Language, OutSystem, OutUser); return; }
 	const bool bFr = Language == ETalkLanguage::French;
 	OutSystem = bFr
@@ -231,5 +273,5 @@
 	const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
 	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Json), Root) || !Root.IsValid() || !Root->TryGetArrayField(TEXT("lignes"), Rows)) { return Fail(TEXT("JSON illisible")); }
-	if (Rows->Num() != Scene.Lines.Num() || Rows->Num() < TalkScene::MinLines || Rows->Num() > TalkScene::MaxLines) { return Fail(FString::Printf(TEXT("%d repliques au lieu de %d"), Rows->Num(), Scene.Lines.Num())); }
+	if (Rows->Num() != Scene.Lines.Num() || Rows->Num() < (Scene.IsSpeech() ? 1 : TalkScene::MinLines) || Rows->Num() > TalkScene::MaxLines) { return Fail(FString::Printf(TEXT("%d repliques au lieu de %d"), Rows->Num(), Scene.Lines.Num())); }
 
 	TArray<FString> Real;
@@ -289,4 +331,5 @@
 			const FString Lower = Word.ToLower();
 			if (Names.Contains(Lower)) { continue; }
+			if (TalkPromptLegend(Lower)) { return FString::Printf(TEXT("nom de legende absent de la demande : %s"), *Word); }
 			if (Lower.StartsWith(TEXT("joueur_"))) { return FString::Printf(TEXT("joueur inconnu : %s"), *Word); }
 			const bool bCapital = FChar::IsUpper(Word[0]);
```

### `Source/VoxelAIModule/Private/Talk/TalkScene.cpp` (modifié)

Préparer un discours avec des faits réels et leur vraie date.

```diff
--- avant
+++ apres
@@ -90,4 +90,37 @@
 }
 
+bool TalkScene::NameOf(const FSimWorld& World, uint32 Id, TFunctionRef<FString(uint32)> PlayerName, FTalkName& Out) { return TalkSceneName(World, Id, PlayerName, Out); }
+
+bool TalkScene::BuildSpeech(const FSimWorld& World, FNpcId Who, const FSimFact* Said, const TArray<FSimHeard>& Lines, int32 Audience, TFunctionRef<FString(uint32)> PlayerName, uint32 Serial, FTalkScene& Out)
+{
+	Out = FTalkScene();
+	Out.Serial = Serial;
+	const FSimDate Date = SimCalendar::ToDate(World.Now);
+	Out.Season = (uint8)Date.Season;
+	Out.Hour = (uint8)Date.Hour;
+	Out.Audience = (uint16)FMath::Clamp(Audience, 0, 65535);
+	if (Lines.Num() == 0 || Lines.Num() > MaxLines || !TalkScenePerson(World, Who, Who, PlayerName, Out.Who[0])) { return false; }
+	Out.Who[0].Likes = 0;
+	Out.Who[1] = Out.Who[0];
+	Out.Who[1].Name = FTalkName();                               // il ne parle a personne en particulier
+	Out.School = Lines[0].School.IsNone() ? FString() : Lines[0].School.ToString();
+	for (const FSimHeard& L : Lines)
+	{
+		FTalkLine& T = Out.Lines.AddDefaulted_GetRef();
+		Out.Speech.Add(Heard::SpeechKey(L));
+		if (L.Kind != (uint8)EHeard::Fact) { continue; }
+		FTalkFact F;
+		if (!Said || !TalkSceneName(World, Said->Subject.Value, PlayerName, F.Subject)) { return false; }
+		if (TalkSceneObjectIsNpc(Said->Type) && !TalkSceneName(World, Said->Object, PlayerName, F.Object)) { return false; }
+		F.Type = (uint8)Said->Type;
+		F.Degree = L.Degree;
+		if (const FNpcRecord* Teller = World.FindNpc(Who)) { F.DaysAgo = (uint16)FMath::Clamp((int32)(World.Now / SimTime::Day) - FactDay(*Teller, *Said), 0, FTalkFact::NoDate - 1); }
+		if (Said->Type == EFactType::Sick || Said->Type == EFactType::BroughtSickness) { F.Disease = (uint8)FMath::Clamp((int32)Said->Object - 1, 0, 255); }
+		T.Topic = ETalkTopic::Fact;
+		T.Fact = (int8)Out.Facts.Add(F);
+	}
+	return true;
+}
+
 void TalkScene::PlanLines(FTalkScene& Scene, bool bLand)
 {
@@ -140,5 +173,5 @@
 		F.Speaker = L.bFromA ? 0 : 1;
 		F.bDenied = L.bDenied;
-		F.DaysAgo = (uint16)FMath::Clamp(Today - L.Day, 0, 65535);
+		F.DaysAgo = (uint16)FMath::Clamp(Today - L.Day, 0, FTalkFact::NoDate - 1);
 		const bool bSeen = L.Fact.Source == Speaker || !L.Fact.Source.IsValid() || L.Fact.Subject == Speaker;
 		F.Degree = bSeen ? 0 : L.Fact.Certainty() >= 600 ? 1 : 2;
```

### `Source/VoxelAIModule/Private/Talk/TalkText.cpp` (modifié)

Les discours simples ; un fait de plus ; quatre phrases sans « Dieu ».

```diff
--- avant
+++ apres
@@ -1,3 +1,4 @@
 #include "Talk/TalkScene.h"
+#include "Sim/SimNames.h"
 #include "Internationalization/Text.h"
 #include "Internationalization/TextFormatter.h"
@@ -137,5 +138,5 @@
 				{ TEXT("{S} a tué {O}, on me l'a dit."), TEXT("{S} killed {O}, or so I was told.") },
 				{ TEXT("{S} aurait tué {O}, à ce qu'il paraît."), TEXT("They say {S} killed {O}.") },
-				{ TEXT("J'ai tué {O}. Dieu me pardonne."), TEXT("I killed {O}. God forgive me.") },
+				{ TEXT("J'ai tué {O}. Je ne me le pardonne pas."), TEXT("I killed {O}. I cannot forgive myself.") },
 				{ TEXT("On raconte que tu as tué {O}."), TEXT("They say you killed {O}.") } });
 			Add(EFactType::Stole, {
@@ -167,5 +168,5 @@
 				{ TEXT("{S} a mis le feu chez {O}, on me l'a dit."), TEXT("{S} set fire to the house of {O}, or so I was told.") },
 				{ TEXT("{S} aurait mis le feu chez {O}, à ce qu'il paraît."), TEXT("They say {S} set fire to the house of {O}.") },
-				{ TEXT("J'ai mis le feu chez {O}. Dieu me pardonne."), TEXT("I set fire to the house of {O}. God forgive me.") },
+				{ TEXT("J'ai mis le feu chez {O}. Je ne me le pardonne pas."), TEXT("I set fire to the house of {O}. I cannot forgive myself.") },
 				{ TEXT("On raconte que tu as mis le feu chez {O}."), TEXT("They say you set fire to the house of {O}.") } });
 			Add(EFactType::FalseWitness, {
@@ -349,4 +350,10 @@
 				{ TEXT("Un grand maître du ki est tombé. Je n'en dors plus."), TEXT("A great ki master has fallen. I cannot sleep.") },
 				{ TEXT("C'est toi qui racontes qu'un grand maître du ki est tombé ?"), TEXT("Are you the one saying a great ki master has fallen?") } });
+			Add(EFactType::StrangerAtPrayer, {
+				{ TEXT("{S} se tenait au fond, à la cérémonie. Je l'ai vu de mes yeux."), TEXT("{S} stood at the back during the ceremony. I saw it myself.") },
+				{ TEXT("{S} est venu à la cérémonie, on me l'a dit."), TEXT("{S} came to the ceremony, or so I was told.") },
+				{ TEXT("{S} serait venu à la cérémonie, à ce qu'il paraît."), TEXT("They say {S} came to the ceremony.") },
+				{ TEXT("Je suis venu à la cérémonie, pour écouter."), TEXT("I came to the ceremony, to listen.") },
+				{ TEXT("Tu étais à la cérémonie. On t'a remarqué."), TEXT("You were at the ceremony. People noticed you.") } });
 			// Seuls les membres le savent, et son importance est nulle : personne n'en parle de lui-meme. Ces phrases ne nomment rien.
 			Add(EFactType::JoinedSecret, {
@@ -395,5 +402,5 @@
 	const FTalkPhrase TalkTextSad[] = {
 		{ TEXT("Quelle misère."), TEXT("What a sorrow.") },
-		{ TEXT("Que Dieu nous garde."), TEXT("God keep us all.") } };
+		{ TEXT("Que le malheur passe loin de nous."), TEXT("May misfortune pass us by.") } };
 	const FTalkPhrase TalkTextNews[] = {
 		{ TEXT("C'est une bonne nouvelle."), TEXT("That is good news.") },
@@ -545,5 +552,5 @@
 				{ TEXT("{S} a mis le feu à ma maison."), TEXT("{S} set fire to my house.") },
 				{ TEXT("{S} a mis le feu à ta maison, à ce qu'on dit."), TEXT("They say {S} set fire to your house.") },
-				{ TEXT("J'ai mis le feu à ta maison. Dieu me pardonne."), TEXT("I set fire to your house. God forgive me.") },
+				{ TEXT("J'ai mis le feu à ta maison. Je ne me le pardonne pas."), TEXT("I set fire to your house. I cannot forgive myself.") },
 				{ TEXT("Tu as mis le feu à ma maison. Je ne l'oublie pas."), TEXT("You set fire to my house. I do not forget it.") } });
 			Table.Add((uint8)EFactType::FalseWitness, {
@@ -610,5 +617,5 @@
 		}
 		FString Text = TalkTextFormat(TalkTextPick(*P, Language), Scene, F.Speaker, &F, Language);
-		if (!Text.IsEmpty() && Type != EFactType::Sick && bWhen)
+		if (!Text.IsEmpty() && Type != EFactType::Sick && bWhen && F.DaysAgo != FTalkFact::NoDate)
 		{
 			const FString When = TalkTextPick(TalkTextWhen[TalkTextWhenIndex(F.DaysAgo)], Language);
@@ -671,4 +678,9 @@
 	if (!Scene.Lines.IsValidIndex(Line)) { return FString(); }
 	const FTalkLine& L = Scene.Lines[Line];
+	if (Scene.Speech.IsValidIndex(Line) && !Scene.Speech[Line].IsEmpty())   // phase 11E : une phrase d'un discours
+	{
+		const TCHAR* Code = Language == ETalkLanguage::English ? TEXT("en") : TEXT("fr");
+		if (HasSimName(Code, Scene.Speech[Line])) { return SimNameTextIn(Code, Scene.Speech[Line]).Left(TalkScene::MaxChars); }
+	}
 	const int32 Speaker = L.Who & 1;
 	const FTalkPerson& Me = Scene.Who[Speaker];
```

### `Source/VoxelAIModule/Private/Test/NpcGatherTest.cpp` (nouveau fichier)

Les essais des discours, de la page et des places.

```diff
--- avant
+++ apres
@@ -0,0 +1,167 @@
+#include "Misc/AutomationTest.h"
+#include "NpcGather.h"
+#include "Catalog/SimCatalog.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimLegend.h"
+#include "Sim/SimNames.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimWorld.h"
+#include "Talk/TalkScene.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 11E, cote jeu. Noms prefixes "NpcGatTest".
+namespace
+{
+	FTalkScene NpcGatTestSpeech()
+	{
+		FTalkScene S;
+		S.Serial = 77;
+		S.Audience = 120;
+		S.School = TEXT("KiHarmony");
+		S.Who[0].Name.Id = 5; S.Who[0].Name.First = 3; S.Who[0].Name.Family = 4;
+		S.Who[0].Age = 52;
+		for (const TCHAR* Key : { TEXT("Speech.Open.KiHarmony.1"), TEXT("Speech.Sermon.2.2"), TEXT("Speech.Pray.KiHarmony.3") }) { S.Lines.AddDefaulted(); S.Speech.Add(Key); }
+		return S;
+	}
+	FString NpcGatTestJson(TConstArrayView<FString> Texts)
+	{
+		FString Out = TEXT("{\"lignes\":[");
+		for (int32 i = 0; i < Texts.Num(); ++i) { Out += FString::Printf(TEXT("%s{\"qui\":0,\"texte\":\"%s\"}"), i ? TEXT(",") : TEXT(""), *Texts[i]); }
+		return Out + TEXT("]}");
+	}
+}
+
+#define NPCGAT_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelAI.Gather." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+
+NPCGAT_TEST(FNpcGatTestSpeech, "SpeechIsChecked")
+bool FNpcGatTestSpeech::RunTest(const FString&)
+{
+	const FTalkScene S = NpcGatTestSpeech();
+	TArray<FString> Lines;
+	FString Why;
+	for (const ETalkLanguage Language : { ETalkLanguage::French, ETalkLanguage::English })
+	{
+		TArray<FString> Plain;
+		for (int32 i = 0; i < 3; ++i) { Plain.Add(TalkText::SimpleLine(S, i, Language)); TestTrue(TEXT("le texte de la table"), Plain[i].Len() > 20 && !Plain[i].StartsWith(TEXT("Speech."))); }
+		TestTrue(FString::Printf(TEXT("les textes simples passent le controle : %s"), *Why), TalkText::CheckAnswer(S, Language, NpcGatTestJson(Plain), Lines, Why));
+		// La demande donne l'ecole, le public et le caractere. Ni force, ni nom de legende ou de maitre.
+		FString System, User;
+		TalkText::BuildPrompt(S, Language, System, User);
+		TestTrue(TEXT("le public"), User.Contains(TEXT("120")));
+		TestTrue(TEXT("l'ecole"), User.Contains(SimNameTextIn(Language == ETalkLanguage::French ? TEXT("fr") : TEXT("en"), TEXT("School.KiHarmony.The"))));
+		for (const FMasterDef& M : LoadDefaultLegends()->Masters) { if (!M.Name.IsEmpty()) { TestFalse(TEXT("aucun maitre dans la demande"), (System + User).Contains(M.Name)); } }
+	}
+	auto Refused = [&](const FString& First, const TCHAR* What)
+	{
+		TArray<FString> T = { First, TalkText::SimpleLine(S, 1, ETalkLanguage::French), TalkText::SimpleLine(S, 2, ETalkLanguage::French) };
+		TestFalse(What, TalkText::CheckAnswer(S, ETalkLanguage::French, NpcGatTestJson(T), Lines, Why));
+		TestTrue(TEXT("les autres phrases restent"), Lines.Num() == 3 && Lines[0].IsEmpty() && !Lines[1].IsEmpty());
+		AddInfo(FString::Printf(TEXT("%s -> %s"), *First, *Why));
+	};
+	Refused(TEXT("Sa force vaut 8000, sachez-le."), TEXT("une force chiffree"));
+	Refused(TEXT("Il est fort comme mille hommes."), TEXT("une force en lettres"));
+	for (const FMasterDef& M : LoadDefaultLegends()->Masters)
+	{
+		// En tete de phrase la majuscule ne prouve rien : c'est la liste des legendes qui l'arrete.
+		if (!M.Name.IsEmpty()) { Refused(M.Name + TEXT(" vous regarde, tenez vos promesses."), TEXT("un nom de legende absent de la demande")); }
+	}
+	// Une seule phrase : celle d'un orateur a l'assemblee.
+	FTalkScene One = S;
+	One.Speech = { TEXT("Speech.Assembly.4.For.2") };
+	One.Lines.SetNum(1);
+	const TArray<FString> Said = { TalkText::SimpleLine(One, 0, ETalkLanguage::French) };
+	TestTrue(TEXT("une phrase suffit pour un discours"), TalkText::CheckAnswer(One, ETalkLanguage::French, NpcGatTestJson(Said), Lines, Why));
+	return true;
+}
+
+NPCGAT_TEST(FNpcGatTestSlots, "PlacesAreKept")
+bool FNpcGatTestSlots::RunTest(const FString&)
+{
+	TArray<FTownGatherPerson> P;
+	for (uint32 k = 1; k <= 60; ++k) { FTownGatherPerson& X = P.AddDefaulted_GetRef(); X.Npc = k; X.Pose = (uint8)(k == 1 ? EGatherPose::Lead : EGatherPose::Listen); }
+	TMap<uint32, uint32> Slots;
+	UNpcGatherSubsystem::GiveSlots(Slots, P);
+	TMap<uint32, uint16> First;
+	for (const FTownGatherPerson& X : P) { First.Add(X.Npc, X.Slot); }
+	P.RemoveAt(10);                                                // quelqu'un part, trois autres arrivent, et on lit la liste a l'envers
+	for (uint32 k = 90; k < 93; ++k) { FTownGatherPerson& X = P.AddDefaulted_GetRef(); X.Npc = k; X.Pose = (uint8)EGatherPose::HandUp; }
+	Algo::Reverse(P);
+	UNpcGatherSubsystem::GiveSlots(Slots, P);
+	TSet<uint32> Used;
+	int32 Moved = 0;
+	for (const FTownGatherPerson& X : P)
+	{
+		bool bTwice = false;
+		Used.Add((uint32)TownGather::SeatOf((EGatherPose)X.Pose) << 16 | X.Slot, &bTwice);
+		TestFalse(TEXT("deux personnes a la meme place"), bTwice);
+		if (const uint16* Was = First.Find(X.Npc)) { Moved += *Was != X.Slot ? 1 : 0; }
+	}
+	TestEqual(TEXT("personne n'a bouge"), Moved, 0);
+	TestEqual(TEXT("la table suit les presents"), Slots.Num(), P.Num());
+	return true;
+}
+
+NPCGAT_TEST(FNpcGatTestRow, "PageLineReads")
+bool FNpcGatTestRow::RunTest(const FString&)
+{
+	FNpcHeardRow R;
+	R.Who.Id = 5; R.Who.First = 3; R.About.Id = 9; R.About.First = 7; R.Side = 1;
+	int32 Read = 0;
+	for (int32 t = 1; t < (int32)EFactType::Count; ++t)
+	{
+		if (!Heard::IsAboutFaith((uint8)t)) { continue; }
+		R.Kind = (uint8)EHeard::Fact; R.Subject = (uint8)t; R.Degree = 1;
+		for (const ETalkLanguage Language : { ETalkLanguage::French, ETalkLanguage::English })
+		{
+			const FString Text = R.Text(Language);
+			TestTrue(FString::Printf(TEXT("fait %d : %s"), t, *Text), Text.Contains(TalkText::FirstName(R.About)) && !Text.Contains(TEXT("{")));
+			// La page dit quand il l'a ENTENDU. « C'etait aujourd'hui », relu un mois plus tard, serait faux.
+			TestFalse(TEXT("la phrase ne dit pas quand"), Text.Contains(TEXT("aujourd'hui")) || Text.Contains(TEXT("today")));
+		}
+		++Read;
+	}
+	TestTrue(TEXT("au moins dix faits"), Read >= 10);
+	R.Kind = (uint8)EHeard::Prayer; R.School = TEXT("ManaNature"); R.Variant = 2;
+	TestTrue(TEXT("une priere"), R.Text(ETalkLanguage::French).Len() > 20 && !R.Text(ETalkLanguage::French).StartsWith(TEXT("Speech")));
+	AddInfo(R.Text(ETalkLanguage::French));
+	return true;
+}
+
+// Un sermon disait « c'etait aujourd'hui » d'un concours gagne quatre jours plus tot.
+NPCGAT_TEST(FNpcGatTestWhen, "SermonKnowsItsDate")
+bool FNpcGatTestWhen::RunTest(const FString&)
+{
+	FPopulationGenParams P;
+	P.WorldSeed = 6611; P.TownId = 9; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+	FSimWorldConfig Config;
+	Config.Catalog = LoadDefaultSimCatalog();
+	Config.DailyLife.bUseUtility = true;
+	FSimWorld World;
+	CreateSimWorld(World, P, FSimRules(), 20, Config);
+	EnableDailyLife(World);
+	TArray<FNpcId> Adults;
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 25) { Adults.Add(R.Identity.Id); } }
+	if (!TestTrue(TEXT("deux adultes"), Adults.Num() >= 2)) { return false; }
+	const FNpcId Who = Adults[0], Winner = Adults[1];
+	WitnessFact(World, Who, EFactType::WonContest, Winner, 1);
+	const FSimFact* Said = nullptr;
+	for (const FSimFact& F : FactsOf(World, Who)) { if (F.Type == EFactType::WonContest && F.Subject == Winner) { Said = &F; } }
+	if (!TestNotNull(TEXT("il l'a vu"), Said)) { return false; }
+	FSimHeard H;
+	H.Who = Who; H.About = Winner; H.Kind = (uint8)EHeard::Fact; H.Subject = (uint8)EFactType::WonContest;
+	const TPair<int32, const TCHAR*> Cases[] = { { 0, TEXT("aujourd'hui") }, { 1, TEXT("hier") }, { 4, TEXT("quelques jours") }, { 60, TEXT("mois") }, { 800, TEXT("années") } };
+	const FSimTime Start = World.Now;
+	for (const TPair<int32, const TCHAR*>& C : Cases)
+	{
+		World.Now = Start + (FSimTime)C.Key * SimTime::Day;        // seule la date de la phrase est essayee ici
+		FTalkScene S;
+		if (!TestTrue(TEXT("un discours"), TalkScene::BuildSpeech(World, Who, Said, { H }, 100, [](uint32) { return FString(); }, 7, S))) { return false; }
+		TestEqual(TEXT("les jours"), (int32)S.Facts[0].DaysAgo, C.Key);
+		const FString Text = TalkText::SimpleLine(S, 0, ETalkLanguage::French);
+		TestTrue(FString::Printf(TEXT("%d jours : %s"), C.Key, *Text), Text.Contains(C.Value));
+	}
+	return true;
+}
+
+#endif
```

### `Source/VoxelAIModule/Public/NpcGather.h` (nouveau fichier)

L'acteur qui apporte les scènes à un joueur.

```diff
--- avant
+++ apres
@@ -0,0 +1,168 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "GameFramework/Actor.h"
+#include "Subsystems/WorldSubsystem.h"
+#include "Sim/SimHeard.h"
+#include "Talk/TalkScene.h"
+#include "TownLife/TownGather.h"
+#include "NpcGather.generated.h"
+
+class APlayerController;
+class SNpcHeard;
+class UNpcLandSubsystem;
+
+USTRUCT()
+struct FNpcGatherRep
+{
+	GENERATED_BODY()
+
+	UPROPERTY() uint32 Npc = 0;
+	UPROPERTY() uint32 Look = 0;
+	UPROPERTY() uint16 HeightCm = 170;
+	UPROPERTY() uint16 Slot = 0;
+	UPROPERTY() uint8 Sex = 0;
+	UPROPERTY() uint8 Pose = 0;
+	UPROPERTY() uint8 Cloth = 0;
+	UPROPERTY() uint8 Badge = 0;
+};
+
+USTRUCT()
+struct FNpcGatherScene
+{
+	GENERATED_BODY()
+
+	UPROPERTY() uint8 Kind = 0;
+	UPROPERTY() uint8 Sub = 0;
+	UPROPERTY() uint8 Power = 0;
+	UPROPERTY() uint8 Contest = 0;
+	UPROPERTY() bool bMourn = false;
+	UPROPERTY() bool bVoted = false;
+	UPROPERTY() uint16 Yes = 0;
+	UPROPERTY() uint16 No = 0;
+	UPROPERTY() int32 Total = 0;
+	UPROPERTY() FVector2D Center = FVector2D::ZeroVector;
+	UPROPERTY() TArray<FNpcGatherRep> People;
+};
+
+/** Une ligne de la page « ce que j'ai entendu ». Le texte se fait chez le joueur, dans sa langue. */
+USTRUCT()
+struct FNpcHeardRow
+{
+	GENERATED_BODY()
+
+	UPROPERTY() FTalkName Who;
+	UPROPERTY() FTalkName About;
+	UPROPERTY() int32 Day = 0;
+	UPROPERTY() FString School;
+	UPROPERTY() uint8 Kind = 0;
+	UPROPERTY() uint8 Subject = 0;
+	UPROPERTY() uint8 Variant = 0;
+	UPROPERTY() uint8 Degree = 0;
+	UPROPERTY() int8 Side = 0;
+
+	FSimHeard Sim() const;
+	FString Text(ETalkLanguage Language) const;
+};
+
+/** PNJ, phase 11E : ce qu'UN joueur a le droit de voir et d'entendre des rassemblements. Il n'existe que chez lui et sur le serveur.
+ *  Rien n'y dit la vraie foi de quelqu'un, ni une force. */
+UCLASS(NotPlaceable, Transient)
+class VOXELAIMODULE_API ANpcGatherActor : public AActor
+{
+	GENERATED_BODY()
+
+public:
+	ANpcGatherActor();
+	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
+	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
+	void SetScenes(const TArray<FTownGatherView>& In);       // serveur
+
+	UPROPERTY(ReplicatedUsing = OnRep_Scenes) TArray<FNpcGatherScene> Scenes;
+
+	/** Une phrase d'un discours. Written vide : le joueur prend le texte simple, dans sa langue. */
+	UFUNCTION(Client, Reliable) void ClientSpeech(const FTalkScene& Speech, uint8 Line, uint32 Npc, const FString& Written, float Seconds);
+	/** La page, par paquets. La seule demande que ce joueur peut faire : revoir ce que LUI a entendu. */
+	UFUNCTION(Server, Reliable) void ServerAskPage();
+	UFUNCTION(Client, Reliable) void ClientPage(bool bFirst, bool bLast, const TArray<FNpcHeardRow>& Rows);
+
+private:
+	UFUNCTION() void OnRep_Scenes();
+	void Publish();
+	double NextPage = 0.0;
+};
+
+/**
+ * Les ceremonies, les assemblees et les fetes, pour chaque joueur, et ce qui s'y dit. PNJ, phase 11E.
+ *
+ *   VoxelAI.Gather             les scenes en cours, le temps passe, ce qui est envoye
+ *   VoxelAI.Gather aller       emmene le premier joueur au bord de la premiere scene, pour regarder
+ *   VoxelAI.Heard              ouvre ou ferme la page « ce que j'ai entendu » (touche N)
+ */
+UCLASS()
+class VOXELAIMODULE_API UNpcGatherSubsystem : public UTickableWorldSubsystem
+{
+	GENERATED_BODY()
+
+public:
+	static constexpr double SpeechCm = 2500.0;               // on entend celui qui parle devant tous
+	static constexpr double BehindWallCm = 800.0;
+
+	static UNpcGatherSubsystem* Get(const UWorld* World);
+	virtual void Tick(float DeltaTime) override;
+	virtual TStatId GetStatId() const override;
+	virtual void Deinitialize() override;
+
+	FString Describe() const;
+	bool GoTo();
+	void SendPage(ANpcGatherActor& Actor);                   // serveur
+	void TakePage(bool bFirst, bool bLast, const TArray<FNpcHeardRow>& Rows);
+	void TogglePage();
+	const TArray<FNpcHeardRow>& GetPage() const { return Page; }
+
+	/** La place de chacun, gardee tant qu'il fait la meme chose. Slots : numero -> (sorte de place, rang). Public pour les tests. */
+	static void GiveSlots(TMap<uint32, uint32>& Slots, TArray<FTownGatherPerson>& People);
+
+protected:
+	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
+
+private:
+	struct FViewer { TWeakObjectPtr<APlayerController> PC; TWeakObjectPtr<ANpcGatherActor> Actor; double Since = 0.0; int32 NoticedDay = -1; };
+	struct FStage
+	{
+		EGatherKind Kind = EGatherKind::None;
+		int32  Day = 0;
+		uint32 Place = 0;
+		bool   bMourn = false;
+		bool   bFound = false;
+		bool   bReady = false;                               // l'endroit est choisi
+		FVector2D Near = FVector2D::ZeroVector;
+		FVector2D Center = FVector2D::ZeroVector;
+		double RadiusCm = 0.0;
+		TMap<uint32, uint32> Slots;
+		FTownGatherView View;
+		// Ce qui se dit en ce moment
+		int32  Turn = INDEX_NONE;
+		double TurnAt = 0.0;
+		uint32 Speaker = 0;
+		double MouthZ = 0.0;
+		FTalkScene Speech;
+		TArray<FSimHeard> Lines;                             // ce que la page gardera
+		TMap<ETalkLanguage, TArray<FString>> Written;
+		TSet<ETalkLanguage> Asked;
+		TSet<TPair<uint32, uint8>> Served;                   // joueur, ligne
+	};
+	TArray<FViewer> Viewers;
+	TArray<FStage> Stages;
+	double NextTick = 0.0, WorstMs = 0.0;
+	int32 Sent = 0;
+
+	TArray<FNpcHeardRow> Page, Coming;
+	TSharedPtr<SNpcHeard> Window;
+
+	void TickServer(UNpcLandSubsystem& Land);
+	void PlanSpeech(UNpcLandSubsystem& Land, FStage& Stage, int32 Minute, double Now);
+	void Speak(UNpcLandSubsystem& Land, FStage& Stage, double Now);
+	void TickScreen();
+	void ClosePage();
+};
```

### `Source/VoxelAIModule/Public/NpcInside.h` (modifié)

Le lieu sacré sait de quelle religion il est.

```diff
--- avant
+++ apres
@@ -35,4 +35,5 @@
 	UPROPERTY() uint8 Kind = 0;
 	UPROPERTY() uint8 Type = 0;
+	UPROPERTY() uint8 Decor = 0;                             // phase 11E : EPowerSource, pour le lieu sacre
 	UPROPERTY() TArray<FNpcInsideRep> People;
 };
```

### `Source/VoxelAIModule/Public/Talk/NpcTalkSubsystem.h` (modifié)

Les discours passent par le même modèle, la même oreille et les mêmes murs que les conversations.

```diff
--- avant
+++ apres
@@ -78,4 +78,10 @@
 	/** Ceux que l'on dessine en train de se parler : pour savoir qui est a cet endroit. */
 	void ForEachView(TFunctionRef<void(const FSimTalkView&)> Do) const { for (const FLive& L : Live) { Do(L.View); } }
+	// Phase 11E : les discours passent par le meme modele, la meme oreille et les memes murs.
+	bool ListenerOf(const APlayerController& PC, ETalkLanguage& OutLanguage, FNpcId& OutNpc) const;
+	FString PlayerNameOf(uint32 Npc) const { const FString* N = PlayerNames.Find(Npc); return N ? *N : FString(); }
+	/** OnLines n'est pas appele si le modele est coupe, absent ou deborde : les phrases simples suffisent. */
+	void WriteSpeech(const FTalkScene& Scene, ETalkLanguage Language, TFunction<void(const TArray<FString>& Lines, const FString& Why)> OnLines);
+	bool IsWallBetween(const FVector& A, const FVector& B, const APlayerController* PC) const;
 
 protected:
@@ -135,5 +141,4 @@
 	void PublishViews(UNpcLandSubsystem& Land);
 	void EnsureModel();
-	bool IsWallBetween(const FVector& A, const FVector& B, const APlayerController* PC) const;
 	double NearestListenerCm(const FVector2D& Cm) const;
 };
```

### `Source/VoxelAIModule/Public/Talk/TalkScene.h` (modifié)

Une scène où un seul parle.

```diff
--- avant
+++ apres
@@ -2,8 +2,10 @@
 
 #include "CoreMinimal.h"
+#include "Sim/SimHeard.h"
 #include "TalkScene.generated.h"
 
 struct FSimWorld;
 struct FSimScene;
+struct FSimFact;
 
 // =====================================================================
@@ -67,4 +69,5 @@
 	UPROPERTY() uint8 Degree = 0;        // 0 : je l'ai vu ; 1 : on m'a dit ; 2 : il parait
 	UPROPERTY() uint8 Disease = 0;       // Sick, BroughtSickness : position dans la table des maladies
+	static constexpr uint16 NoDate = MAX_uint16;             // on ne dit pas quand : la page garde le jour ou on l'a ENTENDU, pas celui du fait
 	UPROPERTY() uint16 DaysAgo = 0;
 	UPROPERTY() bool bDenied = false;
@@ -98,4 +101,10 @@
 	UPROPERTY() TArray<FTalkLine> Lines; // 2 a 6
 
+	// Phase 11E : un discours. Un seul parle, Who[0]. Une cle de texte par replique ; vide : cette replique est un fait.
+	UPROPERTY() TArray<FString> Speech;
+	UPROPERTY() FString School;          // celle qu'il montre ; vide : aucune
+	UPROPERTY() uint16 Audience = 0;
+	bool IsSpeech() const { return Speech.Num() > 0; }
+
 	/** Vaut la peine d'etre ecrite a l'avance : mort, mariage, liaison, dispute, maladie, acte d'un joueur. */
 	bool IsImportant() const;
@@ -110,4 +119,7 @@
 	/** La simulation -> une scene. Faux si un des deux n'existe plus. PlayerName : le nom d'un joueur, d'apres son dossier. */
 	VOXELAIMODULE_API bool Build(const FSimWorld& World, const FSimScene& Source, TFunctionRef<FString(uint32)> PlayerName, FTalkScene& Out);
+	/** Phase 11E. Said : le fait raconte par le sermon, ou nul. Lines : ce que la page du joueur gardera, une entree par replique. */
+	VOXELAIMODULE_API bool BuildSpeech(const FSimWorld& World, FNpcId Who, const FSimFact* Said, const TArray<FSimHeard>& Lines, int32 Audience, TFunctionRef<FString(uint32)> PlayerName, uint32 Serial, FTalkScene& Out);
+	VOXELAIMODULE_API bool NameOf(const FSimWorld& World, uint32 Id, TFunctionRef<FString(uint32)> PlayerName, FTalkName& Out);
 	/** Les repliques, dans l'ordre, a partir des faits. */
 	VOXELAIMODULE_API void PlanLines(FTalkScene& Scene, bool bLand);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimAssembly.cpp` (modifié)

Les orateurs se calculent à un seul endroit, pour le vote et pour l'image.

```diff
--- avant
+++ apres
@@ -253,4 +253,51 @@
 }
 
+namespace
+{
+	/** Une voix par foyer : l'adulte present le plus age. Trie par maison, donc toujours le meme ordre. */
+	void AsmVoters(const FSimWorld& World, TArray<int32>& Voters)
+	{
+		TMap<uint32, int32> Eldest;                                // recherche seulement
+		for (int32 i = 0; i < World.Population.Num(); ++i)
+		{
+			const FNpcRecord& R = World.Population[i];
+			if (R.State.Activity.Type != ENpcActivity::Assembly || R.State.Activity.Arrive > World.Now || !AsmFit(World, R) || IsNoble(World, R)) { continue; }
+			int32* Had = Eldest.Find(R.State.Home.Value);
+			if (!Had) { Eldest.Add(R.State.Home.Value, Voters.Add(i)); }
+			else if (R.Identity.BirthTime < World.Population[Voters[*Had]].Identity.BirthTime) { Voters[*Had] = i; }
+		}
+		Voters.Sort([&World](int32 L, int32 R) { return World.Population[L].State.Home.Value < World.Population[R].State.Home.Value; });
+	}
+	/** Trois a cinq orateurs : l'audace et ce qu'ils ont a y gagner. */
+	void AsmTalkers(const FSimWorld& World, ETopic Topic, const TArray<int32>& Voters, TArray<int32>& Out)
+	{
+		const FAssemblyRules& X = World.Society.Assembly;
+		TArray<TPair<int32, int32>> Bold;
+		for (const int32 i : Voters)
+		{
+			const FNpcRecord& R = World.Population[i];
+			const int32 Note = PersonalityAt(World, R, EPersonalityAxis::Courage) + PersonalityAt(World, R, EPersonalityAxis::Ambition) / 2 + FMath::Abs(AsmInterest(World, R, Topic)) + (R.Identity.Id == World.Assembly.Mayor ? 60 : 0);
+			if (Note > 40) { Bold.Add({ Note, i }); }
+		}
+		Bold.Sort([](const TPair<int32, int32>& L, const TPair<int32, int32>& R) { return L.Key != R.Key ? L.Key > R.Key : L.Value < R.Value; });
+		const int32 Talkers = FMath::Min(Bold.Num(), FMath::Clamp(Voters.Num() / 15, X.SpeakersMin, X.SpeakersMax));
+		for (int32 k = 0; k < Talkers; ++k) { Out.Add(Bold[k].Value); }
+	}
+}
+
+void AssemblySpeakers(const FSimWorld& World, TArray<FNpcId>& Out, TArray<int32>* Sides)
+{
+	const ETopic Topic = (ETopic)World.Assembly.Topic;
+	if (!SocietyOn(World) || World.Assembly.Day != AsmToday(World) || Topic == ETopic::None) { return; }
+	TArray<int32> Voters, Talkers;
+	AsmVoters(World, Voters);
+	AsmTalkers(World, Topic, Voters, Talkers);
+	for (const int32 i : Talkers)
+	{
+		Out.Add(World.Population[i].Identity.Id);
+		if (Sides) { Sides->Add(AsmInterest(World, World.Population[i], Topic) >= 0 ? 1 : -1); }
+	}
+}
+
 void ExecuteAssembly(FSimWorld& World)
 {
@@ -261,31 +308,16 @@
 	if (!SocietyOn(World) || A.Day != Today || Topic == ETopic::None) { return; }
 	A.Day = 0; A.Topic = 0; A.LastDay = Today; A.LastTopic = (uint8)Topic;
-	// 1) Une voix par foyer : l'adulte present le plus age. Trie par maison, donc toujours le meme ordre.
-	TMap<uint32, int32> Eldest;                                    // recherche seulement
+	// 1) Une voix par foyer.
 	TArray<int32> Voters;
-	for (int32 i = 0; i < World.Population.Num(); ++i)
-	{
-		const FNpcRecord& R = World.Population[i];
-		if (R.State.Activity.Type != ENpcActivity::Assembly || R.State.Activity.Arrive > World.Now || !AsmFit(World, R) || IsNoble(World, R)) { continue; }
-		int32* Had = Eldest.Find(R.State.Home.Value);
-		if (!Had) { Eldest.Add(R.State.Home.Value, Voters.Add(i)); }
-		else if (R.Identity.BirthTime < World.Population[Voters[*Had]].Identity.BirthTime) { Voters[*Had] = i; }
-	}
-	Voters.Sort([&World](int32 L, int32 R) { return World.Population[L].State.Home.Value < World.Population[R].State.Home.Value; });
+	AsmVoters(World, Voters);
 	if (Voters.Num() < 5) { return; }                              // trop peu : on se reverra a la saison prochaine
 	// 2) Trois a cinq orateurs : l'audace et ce qu'ils ont a y gagner.
-	TArray<TPair<int32, int32>> Bold;
-	for (const int32 i : Voters)
-	{
-		const FNpcRecord& R = World.Population[i];
-		const int32 Note = PersonalityAt(World, R, EPersonalityAxis::Courage) + PersonalityAt(World, R, EPersonalityAxis::Ambition) / 2 + FMath::Abs(AsmInterest(World, R, Topic)) + (R.Identity.Id == A.Mayor ? 60 : 0);
-		if (Note > 40) { Bold.Add({ Note, i }); }
-	}
-	Bold.Sort([](const TPair<int32, int32>& L, const TPair<int32, int32>& R) { return L.Key != R.Key ? L.Key > R.Key : L.Value < R.Value; });
-	const int32 Talkers = FMath::Min(Bold.Num(), FMath::Clamp(Voters.Num() / 15, X.SpeakersMin, X.SpeakersMax));
+	TArray<int32> Bold;
+	AsmTalkers(World, Topic, Voters, Bold);
+	const int32 Talkers = Bold.Num();
 	TArray<FSpeakerView> Speakers;
 	for (int32 k = 0; k < Talkers; ++k)
 	{
-		const FNpcRecord& R = World.Population[Bold[k].Value];
+		const FNpcRecord& R = World.Population[Bold[k]];
 		FSpeakerView& S = Speakers.AddDefaulted_GetRef();
 		S.Talent = FMath::Clamp(50 + PersonalityAt(World, R, EPersonalityAxis::Sociability) / 2, 5, 100);
@@ -302,5 +334,5 @@
 		V.bAgainstLord = Topic == ETopic::Complaint;
 		V.School = Topic == ETopic::Aid ? (ValueAt(World, R, ESimValue::Faith) - 50) / 2 : 0;
-		for (int32 k = 0; k < Talkers; ++k) { const FNpcId S = World.Population[Bold[k].Value].Identity.Id; V.SpeakerOpinion.Add(S == R.Identity.Id ? 0 : GetOpinion(World, R.Identity.Id, S, World.Now)); }
+		for (int32 k = 0; k < Talkers; ++k) { const FNpcId S = World.Population[Bold[k]].Identity.Id; V.SpeakerOpinion.Add(S == R.Identity.Id ? 0 : GetOpinion(World, R.Identity.Id, S, World.Now)); }
 	}
 	const FVoteResult Vote = HoldVote(X, Views, Speakers);
@@ -308,4 +340,8 @@
 	FAssemblyStats& S = World.AssemblyStats;
 	++S.Held; S.Passed += A.bPassed; S.Present += Voters.Num(); S.Changed += Vote.Changed; ++S.Topics[(int32)Topic];
+	S.ShownDay = Today;
+	S.Hands.Reset();
+	for (int32 v = 0; v < Voters.Num(); ++v) { if (Vote.Hands[v]) { S.Hands.Add(World.Population[Voters[v]].Identity.Id.Value); } }
+	S.Hands.Sort();
 	// 4) La main se voit. Le prevot regarde pour le seigneur.
 	if (Topic == ETopic::Complaint)
@@ -320,5 +356,5 @@
 		}
 	}
-	const FNpcId First = Talkers > 0 ? World.Population[Bold[0].Value].Identity.Id : FNpcId();
+	const FNpcId First = Talkers > 0 ? World.Population[Bold[0]].Identity.Id : FNpcId();
 	S.Vote = FString::Printf(TEXT("jour %d, sujet : %s. %d foyers, %d orateurs (le premier : %u, %s). Pour %d, contre %d, %d ont change d'avis en ecoutant."), Today, TopicName(Topic), Voters.Num(), Talkers, First.Value,
 		Speakers.Num() > 0 && Speakers[0].Side > 0 ? TEXT("pour") : TEXT("contre"), Vote.Yes, Vote.No, Vote.Changed);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimCult.cpp` (modifié)

Le sermon se prépare à un seul endroit, pour l'effet et pour l'image.

```diff
--- avant
+++ apres
@@ -317,4 +317,36 @@
 }
 
+FSermonPlan PlanSermon(const FSimWorld& World)
+{
+	FSermonPlan Out;
+	const FNpcId Priest = FindClergy(World);
+	const FNpcRecord* P = CltLive(World, Priest);
+	if (!P) { return Out; }
+	const uint8 School = World.Faiths[*World.IndexById.Find(Priest.Value)].School;
+	const int32 Zeal = CltZeal(World, *P);
+	int32 Best = 0;
+	for (const FSimFact& F : FactsOf(World, Priest))
+	{
+		const FFactDef& D = FactDef(F.Type);
+		const FNpcRecord* Who = World.FindNpc(F.Subject);
+		if (!Who || F.Subject == Priest || D.Sensitivity > 500 || F.Certainty() < 600 || CltToday(World) - FactDay(*P, F) > 40) { continue; }
+		const bool bBad = D.Opinion < 0;
+		const FSimFaith* Theirs = FaithOf(World, *Who);
+		const bool bOther = Theirs && PowerOfSchool(World, Theirs->School) != PowerOfSchool(World, School);
+		// Designer quelqu'un d'une autre foi est une hostilite religieuse : le ki ne le fait jamais.
+		if (bBad && Zeal < World.FaithRules.ZealFrom) { continue; }
+		if (bBad && bOther && !MayStartReligiousHostility(World, School)) { ++Out.PassedOver; continue; }
+		const int32 Note = D.Importance + (bBad && bOther ? 200 : 0);
+		if (Note > Best) { Best = Note; Out.Said = &F; Out.Kind = bBad ? 3 : 0; Out.bOther = bBad && bOther; }
+	}
+	if (Out.Kind == 3) { return Out; }
+	Out.bOther = false;
+	if (World.HelpRequests.Num() > 0) { Out.Kind = 2; return Out; }
+	int32 Hot = 0;                                                 // de vraies haines dans le village : il appelle au calme
+	for (const FSimGrievance& G : World.Grievances) { Hot += G.Force >= 500 ? 1 : 0; }
+	Out.Kind = Hot > World.MouthsTotal / 60 ? 1 : 0;
+	return Out;
+}
+
 void ExecuteCeremony(FSimWorld& World)
 {
@@ -349,40 +381,12 @@
 
 	// Le sermon : un VRAI fait du village, pris dans le carnet du clerge.
-	const FSimFact* Said = nullptr;
-	int32 Kind = 0;
-	if (P)
-	{
-		const uint8 School = World.Faiths[*World.IndexById.Find(Priest.Value)].School;
-		const int32 Zeal = CltZeal(World, *P);
-		int32 Best = 0;
-		for (const FSimFact& F : FactsOf(World, Priest))
-		{
-			const FFactDef& D = FactDef(F.Type);
-			const FNpcRecord* Who = World.FindNpc(F.Subject);
-			if (!Who || F.Subject == Priest || D.Sensitivity > 500 || F.Certainty() < 600 || CltToday(World) - FactDay(*P, F) > 40) { continue; }
-			const bool bBad = D.Opinion < 0;
-			const FSimFaith* Theirs = FaithOf(World, *Who);
-			const bool bOther = Theirs && PowerOfSchool(World, Theirs->School) != PowerOfSchool(World, School);
-			// Designer quelqu'un d'une autre foi est une hostilite religieuse : le ki ne le fait jamais.
-			if (bBad && Zeal < World.FaithRules.ZealFrom) { continue; }
-			if (bBad && bOther && !MayStartReligiousHostility(World, School)) { ++S.KiPassedOver; continue; }
-			const int32 Note = D.Importance + (bBad && bOther ? 200 : 0);
-			if (Note > Best) { Best = Note; Said = &F; Kind = bBad ? 3 : 0; }
-		}
-		if (Kind != 3 && World.HelpRequests.Num() > 0) { Kind = 2; }
-		else if (Kind != 3)                                        // de vraies haines dans le village : il appelle au calme
-		{
-			int32 Hot = 0;
-			for (const FSimGrievance& G : World.Grievances) { Hot += G.Force >= 500 ? 1 : 0; }
-			Kind = Hot > World.MouthsTotal / 60 ? 1 : 0;
-		}
-		if (Kind == 3)
-		{
-			const FNpcRecord* Who = World.FindNpc(Said->Subject);
-			const FSimFaith* Theirs = Who ? FaithOf(World, *Who) : nullptr;
-			const bool bOther = Theirs && PowerOfSchool(World, Theirs->School) != PowerOfSchool(World, School);
-			int32& Count = PowerOfSchool(World, School) == EPowerSource::Ki ? S.KiHostile : S.OtherHostile;   // KiHostile mesure la regle : doit rester a zero
-			Count += bOther ? 1 : 0;
-		}
+	const FSermonPlan Sermon = PlanSermon(World);
+	const FSimFact* Said = Sermon.Said;
+	const int32 Kind = Sermon.Kind;
+	S.KiPassedOver += Sermon.PassedOver;
+	if (Kind == 3 && Sermon.bOther)
+	{
+		int32& Count = PowerOfSchool(World, World.Faiths[*World.IndexById.Find(Priest.Value)].School) == EPowerSource::Ki ? S.KiHostile : S.OtherHostile;   // KiHostile mesure la regle : doit rester a zero
+		++Count;
 	}
 	++S.Sermons[Kind];
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

Le contrôle du monde visite la page des joueurs.

```diff
--- avant
+++ apres
@@ -981,5 +981,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateFaith(World, OutError) || !ValidateRealm(World, OutError) || !ValidateSociety(World, OutError) || !ValidateLegends(World, OutError) || !ValidateFeasts(World, OutError)) { return false; }
+	if (!ValidateHeard(World, OutError) || !ValidateFaith(World, OutError) || !ValidateRealm(World, OutError) || !ValidateSociety(World, OutError) || !ValidateLegends(World, OutError) || !ValidateFeasts(World, OutError)) { return false; }
 	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidateTowns(World, OutError) || !ValidateJourneys(World, OutError) || !ValidateAdventure(World, OutError) || !ValidatePlayers(World, OutError) || !ValidatePlayerTrade(World, OutError)) { return false; }
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFaith.cpp` (modifié)

La fiche dit aussi ce que la personne montre.

```diff
--- avant
+++ apres
@@ -872,5 +872,5 @@
 	const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
 	if (!F) { return FString(); }
-	FString Text = FString::Printf(TEXT("Foi : %s, %d/100%s%s%s%s\n"), *SchoolText(World, F->School), F->Faith, F->Has(FaithFlag::Pretends) ? TEXT(" ; il fait semblant") : TEXT(""),
+	FString Text = FString::Printf(TEXT("Foi : %s, %d/100, energie %d%s%s%s%s\n"), *SchoolText(World, F->School), F->Faith, (int32)F->Potential, F->Has(FaithFlag::Pretends) ? *FString::Printf(TEXT(" ; il fait semblant, et montre %s"), *SchoolText(World, World.Cult.Dominant)) : TEXT(""),
 		F->Has(FaithFlag::Bearer) ? TEXT(" ; porteur") : TEXT(""), F->Has(FaithFlag::Changed) ? TEXT(" ; converti dans l'annee") : TEXT(""), F->Has(FaithFlag::Pupil) ? TEXT(" ; eleve du clerge") : TEXT(""));
 	if (const FSchoolDef* S = SchoolDef(World, F->School))
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFeast.cpp` (modifié)

Le concours que l'on voit est celui qui compte.

```diff
--- avant
+++ apres
@@ -136,5 +136,5 @@
 	}
 
-	void FstContest(FSimWorld& World, EFeast Kind, const TArray<int32>& Here)
+	EContest FstBold(const FSimWorld& World, const TArray<int32>& Here, TArray<FNpcId>& Who)
 	{
 		const FFeastRules& X = World.FeastRules;
@@ -149,8 +149,15 @@
 			if (Will >= 50) { Bold.Add({ Will, R.Identity.Id }); }
 		}
-		if (Bold.Num() < X.ContestMin) { return; }
+		if (Bold.Num() < X.ContestMin) { return EContest::None; }
 		Bold.Sort([](const TPair<int32, FNpcId>& A, const TPair<int32, FNpcId>& B) { return A.Key != B.Key ? A.Key > B.Key : A.Value.Value < B.Value.Value; });
+		for (int32 k = 0; k < FMath::Min(Bold.Num(), X.ContestMax); ++k) { Who.Add(Bold[k].Value); }
+		return C;
+	}
+
+	void FstContest(FSimWorld& World, EFeast Kind, const TArray<int32>& Here)
+	{
 		TArray<FNpcId> Who;
-		for (int32 k = 0; k < FMath::Min(Bold.Num(), X.ContestMax); ++k) { Who.Add(Bold[k].Value); }
+		const EContest C = FstBold(World, Here, Who);
+		if (C == EContest::None) { return; }
 		const FNpcId Won = HoldContest(World, C, Who);
 		World.Feasts.LastContest = (uint8)C;
@@ -169,4 +176,18 @@
 		World.FeastStats.Contest = FString::Printf(TEXT("jour %d : %s, %d concurrents. %u (%d ans) l'emporte."), FstToday(World), ContestName(C), Who.Num(), Won.Value, World.FindNpc(Won)->GetAgeYears(World.Now));
 	}
+}
+
+void FeastContenders(const FSimWorld& World, EContest& OutKind, TArray<FNpcId>& Out)
+{
+	OutKind = EContest::None;
+	const EFeast Kind = (EFeast)World.Feasts.Tonight.Kind;
+	if (World.Feasts.Tonight.Day != FstToday(World) || (Kind != EFeast::School && Kind != EFeast::Harvest && Kind != EFeast::Court)) { return; }
+	TArray<int32> Here;
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (R.State.Activity.Type == ENpcActivity::Feast && R.State.Activity.Arrive <= World.Now && IsSimulatedNpc(R)) { Here.Add(i); }
+	}
+	OutKind = FstBold(World, Here, Out);
 }
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimGather.cpp` (nouveau fichier)

Photographier le monde sans y toucher ; lire la table des tenues.

```diff
--- avant
+++ apres
@@ -0,0 +1,253 @@
+#include "Sim/SimGather.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimAssembly.h"
+#include "Sim/SimFaith.h"
+#include "Sim/SimFeast.h"
+#include "Sim/SimGroup.h"
+#include "Sim/SimRank.h"
+#include "Dom/JsonObject.h"
+#include "Misc/FileHelper.h"
+#include "Misc/Paths.h"
+#include "Serialization/JsonReader.h"
+#include "Serialization/JsonSerializer.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogSimGather, Log, All);
+
+// Phase 11E : ce que l'on voit d'un rassemblement. Noms prefixes "Gth".
+namespace
+{
+	int32 GthToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int32 GthMinute(const FSimWorld& World) { return (int32)((World.Now % SimTime::Day) / 60); }
+	uint32 GthMix(uint32 A, uint32 B) { return (uint32)SimSeed::Combine(A, B); }
+
+	FSimGatherPerson GthBody(const FSimWorld& World, const FNpcRecord& R)
+	{
+		FSimGatherPerson P;
+		P.Npc = R.Identity.Id.Value;
+		P.Look = R.Identity.AppearanceSeed;
+		const int32 Adult = R.Identity.AdultHeightCm > 0 ? R.Identity.AdultHeightCm : 170;
+		const int32 Age = R.GetAgeYears(World.Now);
+		P.HeightCm = (uint16)(Age >= 16 ? Adult : Adult * (45 + Age * 55 / 16) / 100);
+		P.Sex = (uint8)R.Identity.Sex;
+		GatherView::OutfitOf(World, R, P.Cloth, P.Badge);
+		return P;
+	}
+
+	EGatherPose GthPrayer(EPowerSource Power)
+	{
+		return Power == EPowerSource::Ki ? EGatherPose::PrayKi : Power == EPowerSource::Mana ? EGatherPose::PrayMana : Power == EPowerSource::Fruit ? EGatherPose::PrayFruit : EGatherPose::Listen;
+	}
+}
+
+// =====================================================================
+//  La table des tenues
+// =====================================================================
+bool ParseOutfits(const FString& Json, TArray<FOutfitDef>& Out, TArray<FString>& OutErrors)
+{
+	Out.Reset();
+	TArray<TSharedPtr<FJsonValue>> Rows;
+	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Json), Rows)) { OutErrors.Add(TEXT("Outfits.json : illisible")); return false; }
+	static const TCHAR* Shapes[] = { TEXT(""), TEXT("Disc"), TEXT("Bar"), TEXT("Ring"), TEXT("Diamond"), TEXT("Wave"), TEXT("Square") };
+	for (const TSharedPtr<FJsonValue>& V : Rows)
+	{
+		const TSharedPtr<FJsonObject>* O = nullptr;
+		FString Key;
+		if (!V.IsValid() || !V->TryGetObject(O) || !(*O)->TryGetStringField(TEXT("Key"), Key) || Key.IsEmpty()) { OutErrors.Add(TEXT("Outfits.json : une ligne sans cle")); continue; }
+		if (Out.ContainsByPredicate([&Key](const FOutfitDef& D) { return D.Key == FName(*Key); })) { OutErrors.Add(FString::Printf(TEXT("Outfits.json : '%s' en double"), *Key)); continue; }
+		FOutfitDef D;
+		D.Key = FName(*Key);
+		const TArray<TSharedPtr<FJsonValue>>* C = nullptr;
+		if ((*O)->TryGetArrayField(TEXT("Color"), C) && C->Num() == 3)
+		{
+			auto At = [C](int32 k) { double N = 0.0; (*C)[k]->TryGetNumber(N); return (uint8)FMath::Clamp((int32)N, 0, 255); };
+			D.Color = FColor(At(0), At(1), At(2));
+		}
+		else { OutErrors.Add(FString::Printf(TEXT("Outfits.json : '%s', une couleur est faite de trois nombres"), *Key)); }
+		(*O)->TryGetStringField(TEXT("Emblem"), D.Emblem);
+		(*O)->TryGetStringField(TEXT("Mesh"), D.Mesh);
+		(*O)->TryGetStringField(TEXT("Material"), D.Material);
+		bool bKnown = false;
+		for (const TCHAR* S : Shapes) { bKnown |= D.Emblem == S; }
+		if (!bKnown) { OutErrors.Add(FString::Printf(TEXT("Outfits.json : '%s', forme '%s' inconnue"), *Key, *D.Emblem)); D.Emblem.Empty(); }
+		if (Out.Num() < 255) { Out.Add(MoveTemp(D)); }
+	}
+	if (Out.Num() == 0 || Out[0].Key != FName(TEXT("None"))) { OutErrors.Add(TEXT("Outfits.json : la premiere ligne doit etre 'None'")); return false; }
+	return OutErrors.Num() == 0;
+}
+
+const TArray<FOutfitDef>& DefaultOutfits()
+{
+	static TArray<FOutfitDef> Table = []()
+	{
+		TArray<FOutfitDef> T;
+		TArray<FString> Errors;
+		FString Text;
+		const FString Path = FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Outfits.json"));
+		if (!FFileHelper::LoadFileToString(Text, *Path) || !ParseOutfits(Text, T, Errors))
+		{
+			for (const FString& E : Errors) { UE_LOG(LogSimGather, Warning, TEXT("%s"), *E); }
+			if (T.Num() == 0 || T[0].Key != FName(TEXT("None"))) { T.Reset(); FOutfitDef D; D.Key = TEXT("None"); T.Add(D); }   // tout le monde en tenue ordinaire
+		}
+		return T;
+	}();
+	return Table;
+}
+
+int32 FindOutfit(FName Key)
+{
+	const int32 At = DefaultOutfits().IndexOfByPredicate([Key](const FOutfitDef& D) { return D.Key == Key; });
+	return FMath::Max(0, At);
+}
+
+// =====================================================================
+//  Qui porte quoi
+// =====================================================================
+EPowerSource GatherView::ShownPower(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimFaith* F = FaithOf(World, R);
+	return F ? PowerOfSchool(World, F->Has(FaithFlag::Pretends) ? World.Cult.Dominant : F->School) : EPowerSource::None;
+}
+
+void GatherView::OutfitOf(const FSimWorld& World, const FNpcRecord& R, uint8& OutCloth, uint8& OutBadge)
+{
+	OutCloth = OutBadge = 0;
+	const FSimFaith* F = FaithOf(World, R);
+	// La foi affichee : qui se cache porte les couleurs de tout le monde. Une foi tiede ne se montre pas.
+	const uint8 School = !F ? FaithSchool::None : F->Has(FaithFlag::Pretends) ? World.Cult.Dominant : F->School;
+	const FSchoolDef* S = F && (F->Has(FaithFlag::Pretends) || F->Faith >= 40) ? SchoolDef(World, School) : nullptr;
+	OutBadge = S ? (uint8)FindOutfit(S->Id) : 0;
+	const FSimJobDef* Job = FindJob(World, R.State.Job);
+	if (Job && Job->bClergy) { OutCloth = (uint8)FindOutfit(TEXT("Clergy")); return; }
+	const ERank Rank = SocietyOn(World) ? RankOf(World, R) : ERank::Common;
+	if (Rank == ERank::Ruling || Rank == ERank::Sovereign) { OutCloth = (uint8)FindOutfit(TEXT("Ruling")); return; }
+	if (Rank == ERank::Notable) { OutCloth = (uint8)FindOutfit(TEXT("Notable")); return; }
+	if (Rank == ERank::Destitute) { OutCloth = (uint8)FindOutfit(TEXT("Destitute")); return; }
+	for (const FSimMember& M : MembershipsOf(World, R.Identity.Id))
+	{
+		const FSimGroup* G = FindGroup(World, M.Group);
+		// Jamais une societe secrete, jamais une bande : la tenue ne trahit personne.
+		if (!G) { continue; }
+		if (G->Kind == (uint8)EGroupKind::Craft) { OutCloth = (uint8)FindOutfit(TEXT("Craft")); return; }
+		if (G->Kind == (uint8)EGroupKind::Brotherhood) { OutCloth = (uint8)FindOutfit(TEXT("Brotherhood")); return; }
+		if (G->Kind == (uint8)EGroupKind::Adventurers) { OutCloth = (uint8)FindOutfit(TEXT("Adventurers")); return; }
+	}
+}
+
+// =====================================================================
+//  Les scenes
+// =====================================================================
+void GatherView::Collect(const FSimWorld& World, TArray<FSimGatherView>& Out)
+{
+	Out.Reset();
+	const int32 Today = GthToday(World), Minute = GthMinute(World);
+	const FAssemblyStats& Vote = World.AssemblyStats;
+	const bool bVoted = Vote.ShownDay == Today;
+	static_assert((int32)EGatherKind::Count == 4, "une scene par sorte de rassemblement");
+	FSimGatherView Views[(int32)EGatherKind::Count];
+	const FNpcRecord* Leads[(int32)EGatherKind::Count] = {};
+	if (FaithOn(World)) { const FNpcId P = FindClergy(World); Leads[(int32)EGatherKind::Ceremony] = P.IsValid() ? World.FindNpc(P) : nullptr; }
+
+	TArray<FNpcId> Speakers;
+	if (World.Assembly.Day == Today) { AssemblySpeakers(World, Speakers); }
+	if (Speakers.Num() > 0 && !bVoted)                             // chacun son tour, dix minutes
+	{
+		Leads[(int32)EGatherKind::Assembly] = World.FindNpc(Speakers[(Minute / 10) % Speakers.Num()]);
+	}
+	const FSimFeast& T = World.Feasts.Tonight;
+	// La fete est reglee dix minutes avant que l'on se quitte : on se souvient de laquelle c'etait.
+	const uint8 FeastKind = T.Day == Today ? T.Kind : World.Feasts.LastDay == Today ? World.Feasts.LastKind : 0;
+	TArray<FNpcId> Fighters;
+	EContest Contest = EContest::None;
+	if (T.Day == Today && Minute >= World.FeastRules.EndMinute - 40) { FeastContenders(World, Contest, Fighters); }
+
+	for (const FNpcRecord& R : World.Population)                   // une seule boucle ; Population est triee par numero
+	{
+		const FNpcActivity& A = R.State.Activity;
+		const EGatherKind Kind = A.Type == ENpcActivity::Ceremony ? EGatherKind::Ceremony : A.Type == ENpcActivity::Assembly ? EGatherKind::Assembly : A.Type == ENpcActivity::Feast ? EGatherKind::Feast : EGatherKind::None;
+		if (Kind == EGatherKind::None || A.Arrive > World.Now || !IsSimulatedNpc(R)) { continue; }
+		FSimGatherView& V = Views[(int32)Kind];
+		const FNpcId Id = R.Identity.Id;
+		++V.Total;
+		V.Place = A.Location;
+		const bool bLead = Leads[(int32)Kind] == &R;
+		const bool bHand = Kind == EGatherKind::Assembly && bVoted && Algo::BinarySearch(Vote.Hands, Id.Value) != INDEX_NONE;
+		// La liste est coupee a la fin, apres le tri. Ceux que l'on doit voir y entrent toujours.
+		if (!bLead && !bHand && !(Kind == EGatherKind::Feast && Fighters.Contains(Id)) && V.People.Num() >= MaxPeople) { continue; }
+		FSimGatherPerson P = GthBody(World, R);
+		EGatherPose Pose = EGatherPose::Listen;
+		switch (Kind)
+		{
+		case EGatherKind::Ceremony:
+			// On prie au debut et a la fin ; entre les deux, on ecoute.
+			if (Minute < World.FaithRules.CeremonyTo - 20 || Minute >= World.FaithRules.CeremonyEnd - 15) { Pose = GthPrayer(ShownPower(World, R)); }
+			break;
+		case EGatherKind::Assembly:
+			if (bHand) { Pose = EGatherPose::HandUp; }
+			break;
+		default:
+			if (FeastKind == (uint8)EFeast::Funeral) { Pose = EGatherPose::Mourn; break; }
+			Pose = EGatherPose::EatDrink;
+			// On danse par vagues : les plus sociables, jamais les tres vieux ni les tout petits.
+			if (const int32 Age = R.GetAgeYears(World.Now); Age >= 7 && Age <= 60 && (GthMix(Id.Value, (uint32)(Minute / 30)) % 100) < (uint32)FMath::Clamp(30 + PersonalityAt(World, R, EPersonalityAxis::Sociability) / 3, 5, 65)) { Pose = EGatherPose::Dance; }
+			break;
+		}
+		if (Fighters.Num() >= 2 && (Id == Fighters[(Minute / 10 * 2) % Fighters.Num()] || Id == Fighters[(Minute / 10 * 2 + 1) % Fighters.Num()])) { Pose = EGatherPose::Contest; }
+		if (bLead) { Pose = EGatherPose::Lead; }
+		P.Pose = (uint8)Pose;
+		if (bLead) { V.People.Insert(P, 0); } else { V.People.Add(P); }
+	}
+
+	for (int32 k = 1; k < (int32)EGatherKind::Count; ++k)
+	{
+		FSimGatherView& V = Views[k];
+		if (V.People.Num() == 0) { continue; }
+		V.Kind = (EGatherKind)k;
+		V.Power = (uint8)PowerOfSchool(World, World.Cult.Dominant);
+		if (V.Kind == EGatherKind::Ceremony) { V.Sub = V.Power; V.StartMinute = World.FaithRules.CeremonyFrom; V.EndMinute = World.FaithRules.CeremonyEnd; }
+		else if (V.Kind == EGatherKind::Assembly)
+		{
+			V.Sub = bVoted ? World.Assembly.LastTopic : World.Assembly.Topic;
+			V.bVoted = bVoted;
+			V.Yes = bVoted ? World.Assembly.Yes : 0;
+			V.No = bVoted ? World.Assembly.No : 0;
+			V.StartMinute = World.Society.Assembly.StartMinute; V.EndMinute = World.Society.Assembly.EndMinute;
+		}
+		else { V.Sub = FeastKind; V.Contest = Fighters.Num() >= 2 ? (uint8)Contest : 0; V.StartMinute = World.FeastRules.FromMinute; V.EndMinute = World.FeastRules.EndMinute; }
+		// Ceux qui se battent et ceux qui votent oui ne doivent jamais manquer sur l'image : ils passent devant.
+		V.People.StableSort([](const FSimGatherPerson& L, const FSimGatherPerson& R)
+		{
+			auto Rank = [](uint8 P) { return P == (uint8)EGatherPose::Lead ? 0 : P == (uint8)EGatherPose::Contest || P == (uint8)EGatherPose::HandUp ? 1 : 2; };
+			return Rank(L.Pose) < Rank(R.Pose);
+		});
+		if (V.People.Num() > MaxPeople) { V.People.SetNum(MaxPeople); }      // apres le tri : une main levee ne se perd pas dans la foule
+		Out.Add(MoveTemp(V));
+	}
+}
+
+const TCHAR* GatherView::PoseName(EGatherPose Pose)
+{
+	static const TCHAR* Names[] = { TEXT("ecoute"), TEXT("mene"), TEXT("prie, debout, le souffle lent"), TEXT("prie, les mains ouvertes"), TEXT("prie, la main sur la poitrine"), TEXT("leve la main"), TEXT("danse"), TEXT("mange et boit"), TEXT("concourt"), TEXT("se recueille") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EGatherPose::Count, "un nom par posture");
+	return Names[(int32)Pose < (int32)EGatherPose::Count ? (int32)Pose : 0];
+}
+const TCHAR* GatherView::KindName(EGatherKind Kind)
+{
+	static const TCHAR* Names[] = { TEXT("rien"), TEXT("ceremonie"), TEXT("assemblee"), TEXT("fete") };
+	return Names[(int32)Kind < (int32)EGatherKind::Count ? (int32)Kind : 0];
+}
+
+FString GatherView::Describe(const FSimWorld& World)
+{
+	TArray<FSimGatherView> Views;
+	Collect(World, Views);
+	FString Text = Views.Num() == 0 ? TEXT("Aucun rassemblement en ce moment") : FString();
+	for (const FSimGatherView& V : Views)
+	{
+		int32 Of[(int32)EGatherPose::Count] = {};
+		for (const FSimGatherPerson& P : V.People) { ++Of[P.Pose]; }
+		Text += FString::Printf(TEXT("%s%s, %d presents :"), Text.IsEmpty() ? TEXT("") : TEXT("\n"), KindName(V.Kind), V.Total);
+		for (int32 k = 0; k < (int32)EGatherPose::Count; ++k) { if (Of[k] > 0) { Text += FString::Printf(TEXT(" %s %d ;"), PoseName((EGatherPose)k), Of[k]); } }
+		if (V.bVoted) { Text += FString::Printf(TEXT(" vote : pour %d, contre %d"), V.Yes, V.No); }
+	}
+	return Text;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimHeard.cpp` (nouveau fichier)

Garder une ligne, reconnaître deux versions contraires, remarquer un étranger.

```diff
--- avant
+++ apres
@@ -0,0 +1,97 @@
+#include "Sim/SimHeard.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimTalk.h"
+
+// Phase 11E : la page du joueur. Noms prefixes "Hrd".
+namespace
+{
+	int32 HrdToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+}
+
+bool Heard::IsAboutFaith(uint8 FactType)
+{
+	switch ((EFactType)FactType)
+	{
+	case EFactType::BrokeTaboo: case EFactType::Unbeliever: case EFactType::SawSign: case EFactType::BrokeAsylum: case EFactType::ChangedFaith: case EFactType::Heresy:
+	case EFactType::Exploit: case EFactType::GodsAreMen: case EFactType::Emptied: case EFactType::SaysMasterFell: case EFactType::StrangerAtPrayer: return true;
+	default: return false;
+	}
+}
+
+void Heard::Keep(FSimWorld& World, const FSimHeard& Line)
+{
+	const FNpcRecord* P = World.FindNpc(Line.Player);
+	if (!P || P->Identity.Kind == ENpcKind::Npc || !World.FindNpc(Line.Who) || Line.Kind == 0 || Line.Kind >= (uint8)EHeard::Count) { return; }
+	const int32 Had = World.Heard.IndexOfByPredicate([&Line](const FSimHeard& X) { return X.Same(Line); });
+	if (Had != INDEX_NONE) { World.Heard.RemoveAt(Had); }           // il revient a la fin, avec la date du jour
+	int32 Mine = 0, Oldest = INDEX_NONE;
+	for (int32 k = 0; k < World.Heard.Num(); ++k) { if (World.Heard[k].Player == Line.Player) { Oldest = Oldest == INDEX_NONE ? k : Oldest; ++Mine; } }
+	if (Mine >= MaxPerPlayer) { World.Heard.RemoveAt(Oldest); }
+	FSimHeard& L = World.Heard.Add_GetRef(Line);
+	L.Day = HrdToday(World);
+}
+
+void Heard::Of(const FSimWorld& World, FNpcId Player, TArray<FSimHeard>& Out)
+{
+	Out.Reset();
+	for (const FSimHeard& L : World.Heard) { if (L.Player == Player) { Out.Add(L); } }
+}
+
+bool Heard::Contrary(const FSimHeard& A, const FSimHeard& B)
+{
+	if (A.Kind != B.Kind) { return false; }
+	if (A.Kind == (uint8)EHeard::Assembly) { return A.Subject == B.Subject && A.Side * B.Side < 0; }
+	if (A.Kind != (uint8)EHeard::Fact) { return false; }
+	if (A.Subject == B.Subject) { return A.About == B.About && A.Side * B.Side < 0; }   // l'un l'affirme, l'autre le nie
+	// « J'ai vu un prodige » contre « ces dieux sont des gens ».
+	auto Wonder = [](const FSimHeard& X) { return X.Side > 0 && (X.Subject == (uint8)EFactType::SawSign || X.Subject == (uint8)EFactType::Exploit); };
+	auto Doubt = [](const FSimHeard& X) { return X.Side > 0 && X.Subject == (uint8)EFactType::GodsAreMen; };
+	return (Wonder(A) && Doubt(B)) || (Doubt(A) && Wonder(B));
+}
+
+FString Heard::SpeechKey(const FSimHeard& L)
+{
+	switch ((EHeard)L.Kind)
+	{
+	case EHeard::Opening:  return FString::Printf(TEXT("Speech.Open.%s.%d"), *L.School.ToString(), L.Variant);
+	case EHeard::Prayer:   return FString::Printf(TEXT("Speech.Pray.%s.%d"), *L.School.ToString(), L.Variant);
+	case EHeard::Sermon:   return FString::Printf(TEXT("Speech.Sermon.%d.%d"), L.Subject, L.Variant);
+	case EHeard::Assembly: return FString::Printf(TEXT("Speech.Assembly.%d.%s.%d"), L.Subject, L.Side >= 0 ? TEXT("For") : TEXT("Against"), L.Variant);
+	default:               return FString();
+	}
+}
+
+int32 Heard::NoticeStranger(FSimWorld& World, FNpcId Player)
+{
+	const FNpcRecord* P = World.FindNpc(Player);
+	if (!P || P->Identity.Kind == ENpcKind::Npc) { return 0; }
+	TArray<FNpcId> Here;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Ceremony && R.State.Activity.Arrive <= World.Now && R.GetAgeYears(World.Now) >= 14) { Here.Add(R.Identity.Id); }
+	}
+	const int32 Num = FMath::Min(3, Here.Num());
+	// Les memes pour tout le monde : repartis dans l'assistance, sans tirage.
+	for (int32 k = 0; k < Num; ++k) { WitnessFact(World, Here[(k * Here.Num() + HrdToday(World)) / Num % Here.Num()], EFactType::StrangerAtPrayer, Player, 0); }
+	return Num;
+}
+
+void SerializeHeard(FArchive& Ar, FSimWorld& World)
+{
+	int32 Num = World.Heard.Num();
+	Ar << Num;
+	if (Num < 0 || Num > 100000) { Ar.SetError(); return; }
+	World.Heard.SetNum(Num);
+	for (FSimHeard& L : World.Heard)
+	{
+		FString School = Ar.IsSaving() ? L.School.ToString() : FString();   // par son nom : le catalogue peut changer
+		Ar << L.Player; Ar << L.Who; Ar << L.About; Ar << L.Day; Ar << School; Ar << L.Kind; Ar << L.Subject; Ar << L.Variant; Ar << L.Degree; Ar << L.Side;
+		if (Ar.IsLoading()) { L.School = FName(*School.Left(64)); }
+	}
+}
+
+bool ValidateHeard(const FSimWorld& World, FString& OutError)
+{
+	for (const FSimHeard& L : World.Heard) { if (L.Kind == 0 || L.Kind >= (uint8)EHeard::Count || !L.Player.IsValid()) { OutError = TEXT("Page du joueur : ligne inconnue"); return false; } }
+	return true;
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimInteriorView.cpp` (modifié)

Une courte prière avant le repas ou le travail.

```diff
--- avant
+++ apres
@@ -2,4 +2,6 @@
 
 #include "Sim/SimWorld.h"
+#include "Sim/SimFaith.h"
+#include "Sim/SimGather.h"
 #include "Sim/SimDailyLife.h"
 #include "Sim/SimHealth.h"
@@ -30,4 +32,20 @@
 	{
 		if (IsBedridden(World, R.Identity.Id)) { return EInsidePosture::SickBed; }
+		// Phase 11E : trois minutes de priere avant le repas ou le travail, pour qui montre une foi assez forte.
+		const FNpcActivity& A = R.State.Activity;
+		if ((A.Type == ENpcActivity::Eat || A.Type == ENpcActivity::Work) && World.Now >= A.Arrive && World.Now - A.Arrive < 180)
+		{
+			const FSimFaith* F = FaithOf(World, R);
+			if (F && (F->Faith >= 50 || F->Has(FaithFlag::Pretends)))
+			{
+				switch (GatherView::ShownPower(World, R))
+				{
+				case EPowerSource::Ki:    return EInsidePosture::PrayKi;
+				case EPowerSource::Mana:  return EInsidePosture::PrayMana;
+				case EPowerSource::Fruit: return EInsidePosture::PrayFruit;
+				default: break;
+				}
+			}
+		}
 		switch (R.State.Activity.Type)
 		{
@@ -62,4 +80,5 @@
 		if (A.Location != Where || !IsSimulatedNpc(R) || A.Arrive > World.Now || A.Type == ENpcActivity::None) { continue; }
 		if (JusticeOn(World) && FindHeld(World, R.Identity.Id)) { continue; }          // il est chez le prevot
+		if (A.Type == ENpcActivity::Ceremony || A.Type == ENpcActivity::Assembly || A.Type == ENpcActivity::Feast) { continue; }   // phase 11E : dehors, avec les autres
 		if (Out.Num() >= MaxPerRoom) { break; }
 		Out.Add(InsBody(World, R, InsPosture(World, R)));
@@ -114,5 +133,6 @@
 {
 	static const TCHAR* Names[] = { TEXT("debout"), TEXT("dort"), TEXT("assis"), TEXT("mange"), TEXT("boit"), TEXT("travaille"), TEXT("soigne"), TEXT("alite"),
-		TEXT("enferme"), TEXT("au pilori"), TEXT("interroge"), TEXT("interroge les autres"), TEXT("sous un drap"), TEXT("regarde") };
+		TEXT("enferme"), TEXT("au pilori"), TEXT("interroge"), TEXT("interroge les autres"), TEXT("sous un drap"), TEXT("regarde"),
+		TEXT("prie (ki)"), TEXT("prie (mana)"), TEXT("prie (fruits)") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EInsidePosture::Count);
 	return P < EInsidePosture::Count ? Names[(int32)P] : TEXT("?");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNames.cpp` (modifié)

Lire les discours simples, dans leurs propres fichiers.

```diff
--- avant
+++ apres
@@ -8,4 +8,18 @@
 namespace
 {
+	// Phase 11E : les discours simples, a part des noms.
+	FName NamSpeeches(const TCHAR* Language)
+	{
+		static const FName Fr = TEXT("SimSpeechesFr"), En = TEXT("SimSpeechesEn");
+		static const bool bLoaded = []
+		{
+			LOCTABLE_FROMFILE_GAME("SimSpeechesFr", "SimSpeechesFr", "SimCatalog/Speeches_fr.csv");
+			LOCTABLE_FROMFILE_GAME("SimSpeechesEn", "SimSpeechesEn", "SimCatalog/Speeches_en.csv");
+			return true;
+		}();
+		(void)bLoaded;
+		return FCString::Strcmp(Language, TEXT("en")) == 0 ? En : Fr;
+	}
+
 	FName NamTable(const TCHAR* Language)
 	{
@@ -24,5 +38,5 @@
 	bool NamFind(const TCHAR* Language, const FString& Key, FString& Out)
 	{
-		const FStringTableConstPtr Table = FStringTableRegistry::Get().FindStringTable(NamTable(Language));
+		const FStringTableConstPtr Table = FStringTableRegistry::Get().FindStringTable(Key.StartsWith(TEXT("Speech.")) ? NamSpeeches(Language) : NamTable(Language));
 		return Table.IsValid() && Table->GetSourceString(Key, Out);
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp` (modifié)

Le rang entre dans la fiche.

```diff
--- avant
+++ apres
@@ -150,4 +150,5 @@
 	if (const FSimSentence* S = FindHeld(World, Id)) { Text += FString::Printf(TEXT("  Peine en cours : %s, jusqu'au jour %d\n"), S->Kind == (uint8)ESentence::Pillory ? TEXT("pilori") : TEXT("cachot"), S->UntilDay); }
 	Text += FormatFaithSheet(World, Id);                       // phase 11A
+	Text += FormatRankSheet(World, Id);                        // phase 11C, dans la fiche depuis la 11E
 	if (const FSimOutlaw* O = FindOutlaw(World, Id)) { Text += FString::Printf(TEXT("  Hors-la-loi depuis le jour %d%s\n"), O->SinceDay, O->bKilled ? TEXT(", pour un meurtre") : TEXT("")); }
 	return Text;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimRank.cpp` (modifié)

Son texte : la place, et ce qui manque pour monter.

```diff
--- avant
+++ apres
@@ -184,4 +184,30 @@
 }
 
+FString FormatRankSheet(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R || !SocietyOn(World)) { return FString(); }
+	const FRankRules& X = World.Society.Rank;
+	const ERank Rank = RankOf(World, *R);
+	const FSimRank* L = RnkFind(World, Id);
+	FString Text = FString::Printf(TEXT("Rang : %s"), RankName(World, Rank));
+	if (R->GetAgeYears(World.Now) < 16) { Text += TEXT(", celui de ses parents"); }
+	else if (Rank == ERank::Common)
+	{
+		const ERankPath Path = RnkMeans(World, *R);
+		const FSimLocation* Home = FindLocation(World, R->State.Home);
+		if (Path == ERankPath::None && Home) { Text += FString::Printf(TEXT(" ; pour monter, il lui faut une charge, un groupe a mener, ou une bourse de %lld deniers (sa maison en a %lld)"), (long long)(X.RichTimes * RnkPurse(World, *Home)), (long long)Home->Money); }
+		else { Text += FString::Printf(TEXT(" ; il en a les moyens depuis %d ans sur %d. Il faut aussi une place libre, et l'accord de qui decide"), L ? (int32)L->Good : 0, X.RiseYears); }
+	}
+	else if (Rank == ERank::Notable && RnkBad(World, *R, true) != EFallCause::None) { Text += TEXT(" ; il est en train de le perdre"); }
+	Text += TEXT("\n");
+	for (const FSimMember& M : MembershipsOf(World, Id))
+	{
+		const FSimGroup* G = FindGroup(World, M.Group);
+		if (G) { Text += FString::Printf(TEXT("  Groupe %u : %s, %d membres ; loyaute %d%s\n"), G->Id, GroupKindName((EGroupKind)G->Kind), (int32)G->Members, (int32)M.Loyalty, G->Head == Id ? TEXT(" ; il le mene") : TEXT("")); }
+	}
+	return Text;
+}
+
 FString DescribeRanks(const FSimWorld& World)
 {
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTalk.cpp` (modifié)

Son importance.

```diff
--- avant
+++ apres
@@ -79,4 +79,5 @@
 		{ TEXT("est tombe sans raison"),      0,    0,  700,   365, ESimValue::Count,  false, false, false },
 		{ TEXT("annonce la chute d'un grand maitre"), 0, 100, 850, 1825, ESimValue::Count, false, false, false },
+		{ TEXT("a assiste a une ceremonie"),  0,    0,  350,    60, ESimValue::Count,  false, false, false },
 	};
 	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

La sauvegarde version 26.

```diff
--- avant
+++ apres
@@ -50,4 +50,5 @@
 		SimWorldSociety = 24,                                 // + les groupes, l'assemblee, les rangs, la servitude
 		SimWorldLegend = 25,                                  // + l'energie, les legendes, les branches, les fetes. Jamais la vraie force
+		SimWorldSeen = 26,                                    // + ce que chaque joueur a entendu dire
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -1082,4 +1083,8 @@
 	else if (Ar.IsLoading()) { World.Legends = FSimLegends(); World.Feasts = FSimFeasts(); if (!World.LegendBook.IsValid()) { World.LegendBook = LoadDefaultLegends(); } }
 
+	// --- Version 26 : la phase 11E. Plus ancien : la page est vide. ---
+	if (Version >= SimWorldSeen) { SerializeHeard(Ar, World); }
+	else if (Ar.IsLoading()) { World.Heard.Empty(); }
+
 	if (Ar.IsLoading() && !Ar.IsError())
 	{
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

La vieille sauvegarde reçoit le nouveau bloc.

```diff
--- avant
+++ apres
@@ -763,4 +763,5 @@
 		SerializeLegendBlock(Writer, P6);                         // la 11D
 		SerializeFeasts(Writer, P6);
+		SerializeHeard(Writer, P6);                               // la 11E
 		Bytes.SetNum(Bytes.Num() - Tail.Num());
 	}
```

### `Source/VoxelAISimulationModule/Private/Test/SimGatherTest.cpp` (nouveau fichier)

Les essais de la 11E.

```diff
--- avant
+++ apres
@@ -0,0 +1,293 @@
+#include "Misc/AutomationTest.h"
+#include "Algo/BinarySearch.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimAssembly.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimFaith.h"
+#include "Sim/SimFeast.h"
+#include "Sim/SimGather.h"
+#include "Sim/SimHeard.h"
+#include "Sim/SimNames.h"
+#include "Sim/SimPlayers.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimTown.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 11E : ce que l'on voit et ce que l'on entend. Noms prefixes "GthTest".
+namespace
+{
+	void GthTestWorld(FSimWorld& World, uint64 Seed, int32 Households)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
+		Config.Realm.bCourts = false;
+		CreateSimWorld(World, P, FSimRules(), Households, Config);
+		EnableDailyLife(World);
+	}
+	void GthTestSave(const FSimWorld& World, TArray<uint8>& Out) { Out.Reset(); FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); }
+	const FSimGatherView* GthTestFind(const TArray<FSimGatherView>& Views, EGatherKind Kind) { return Views.FindByPredicate([Kind](const FSimGatherView& V) { return V.Kind == Kind; }); }
+	int32 GthTestCount(const FSimGatherView& V, EGatherPose Pose) { int32 N = 0; for (const FSimGatherPerson& P : V.People) { N += P.Pose == (uint8)Pose ? 1 : 0; } return N; }
+
+	/** Jusqu'a la prochaine assemblee, a cette minute du jour. */
+	bool GthTestToAssembly(FSimWorld& World, int32 Minute)
+	{
+		auto When = [&World, Minute]() { return (FSimTime)World.Assembly.Day * SimTime::Day + Minute * 60; };
+		for (int32 Day = 0; Day < 300 && (World.Assembly.Day == 0 || When() < World.Now); ++Day) { AdvanceSimTo(World, (World.Now / SimTime::Day + 1) * SimTime::Day + 4 * 3600); }
+		if (World.Assembly.Day == 0 || When() < World.Now) { return false; }
+		AdvanceSimTo(World, When());
+		return true;
+	}
+
+	FNpcId GthTestPlayer(FSimWorld& World) { return RegisterPlayerCharacter(World, FGuid(1, 2, 3, 4), ENpcSex::Male); }
+}
+
+#define GTH_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Gather." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+
+GTH_TEST(FGthTestVote, "VoteIsVisibleVote")
+bool FGthTestVote::RunTest(const FString&)
+{
+	FSimWorld World;
+	GthTestWorld(World, 6203, 150);      // plus de quatre cents personnes : la liste est coupee, les mains doivent rester
+	const FAssemblyRules& X = World.Society.Assembly;
+	if (!TestTrue(TEXT("une assemblee est annoncee"), GthTestToAssembly(World, X.EndMinute - 30))) { return false; }
+	TArray<FSimGatherView> Views;
+	GatherView::Collect(World, Views);
+	const FSimGatherView* Before = GthTestFind(Views, EGatherKind::Assembly);
+	if (!TestNotNull(TEXT("on la voit"), Before)) { return false; }
+	TestFalse(TEXT("pas encore votee"), Before->bVoted);
+	TestEqual(TEXT("aucune main avant le vote"), GthTestCount(*Before, EGatherPose::HandUp), 0);
+	TestEqual(TEXT("un seul parle"), GthTestCount(*Before, EGatherPose::Lead), 1);
+	AdvanceSimTo(World, (World.Now / SimTime::Day) * SimTime::Day + (X.EndMinute - 5) * 60);
+	GatherView::Collect(World, Views);
+	const FSimGatherView* After = GthTestFind(Views, EGatherKind::Assembly);
+	if (!TestNotNull(TEXT("ils sont encore la"), After)) { return false; }
+	TestTrue(TEXT("votee"), After->bVoted);
+	AddInfo(FString::Printf(TEXT("%d presents, %d mains levees ; vote de la simulation : %d pour, %d contre"), After->Total, GthTestCount(*After, EGatherPose::HandUp), World.Assembly.Yes, World.Assembly.No));
+	TestTrue(TEXT("il en vient plus que l'on n'en montre"), After->Total > GatherView::MaxPeople && After->People.Num() == GatherView::MaxPeople);
+	TestEqual(TEXT("autant de mains que de voix pour"), GthTestCount(*After, EGatherPose::HandUp), (int32)World.Assembly.Yes);
+	for (const FSimGatherPerson& P : After->People) { if (P.Pose == (uint8)EGatherPose::HandUp && Algo::BinarySearch(World.AssemblyStats.Hands, P.Npc) == INDEX_NONE) { AddError(TEXT("une main qui n'a pas vote oui")); } }
+	return true;
+}
+
+GTH_TEST(FGthTestLead, "SomeoneLeads")
+bool FGthTestLead::RunTest(const FString&)
+{
+	// Cinq cents personnes devant personne : il arrive parfois en retard, mais a dix heures moins le quart il doit etre la.
+	int32 Seen = 0, Led = 0, Late = 0;
+	FString Why;
+	for (int32 k = 0; k < 6; ++k)
+	{
+		FSimWorld World;
+		GthTestWorld(World, 6220 + k, 90);
+		for (int32 Day = 0; Day < 70; ++Day)
+		{
+			const FSimTime Dawn = (World.Now / SimTime::Day + 1) * SimTime::Day;
+			AdvanceSimTo(World, Dawn + (9 * 60 + 45) * 60);
+			TArray<FSimGatherView> Views;
+			GatherView::Collect(World, Views);
+			const FSimGatherView* V = GthTestFind(Views, EGatherKind::Ceremony);
+			if (!V || V->Total < 40) { continue; }
+			++Seen;
+			if (GthTestCount(*V, EGatherPose::Lead) > 0) { ++Led; continue; }
+			const FNpcRecord* R = World.FindNpc(FindClergy(World));
+			Why += R ? FString::Printf(TEXT(" [%d activite %d du %lld au %lld min, la-bas %d]"), k, (int32)R->State.Activity.Type, (R->State.Activity.Start - Dawn) / 60, (R->State.Activity.End - Dawn) / 60, V->Total) : TEXT(" [personne]");
+			AdvanceSimTo(World, Dawn + (10 * 60) * 60);
+			GatherView::Collect(World, Views);
+			V = GthTestFind(Views, EGatherKind::Ceremony);
+			Late += V && GthTestCount(*V, EGatherPose::Lead) > 0 ? 1 : 0;
+		}
+	}
+	AddInfo(FString::Printf(TEXT("%d ceremonies vues a 9 h 45, %d menees ; %d fois il n'arrive qu'avant 10 h.%s"), Seen, Led, Late, *Why));
+	TestTrue(TEXT("presque toujours, quelqu'un mene"), Seen > 20 && Led * 100 >= Seen * 95);
+	return true;
+}
+
+GTH_TEST(FGthTestRead, "SeeingChangesNothing")
+bool FGthTestRead::RunTest(const FString&)
+{
+	FSimWorld World;
+	GthTestWorld(World, 6204, 60);
+	TArray<uint8> Before, After;
+	int32 Seen[(int32)EGatherKind::Count] = {};
+	for (int32 Hour = 0; Hour < 24 * 45; ++Hour)
+	{
+		AdvanceSimTo(World, World.Now + 3600);
+		const int32 H = (int32)((World.Now % SimTime::Day) / 3600);
+		if (H < 8 || H > 21) { continue; }
+		TArray<FSimGatherView> Views;
+		const bool bCheck = Hour % 50 == 0;
+		if (bCheck) { GthTestSave(World, Before); }
+		GatherView::Collect(World, Views);
+		if (bCheck) { GthTestSave(World, After); TestTrue(TEXT("lecture seule"), Before == After); }
+		for (const FSimGatherView& V : Views)
+		{
+			++Seen[(int32)V.Kind];
+			TestTrue(TEXT("jamais plus de gens que de presents"), V.People.Num() <= V.Total && V.People.Num() <= GatherView::MaxPeople);
+			// Qui fait semblant porte l'embleme de tout le monde : rien ne le trahit.
+			for (const FSimGatherPerson& P : V.People)
+			{
+				const FNpcRecord* R = World.FindNpc(FNpcId(P.Npc));
+				const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
+				const FSchoolDef* Main = F && F->Has(FaithFlag::Pretends) ? SchoolDef(World, World.Cult.Dominant) : nullptr;
+				if (Main) { TestEqual(TEXT("embleme de tout le monde"), (int32)P.Badge, FindOutfit(Main->Id)); }
+			}
+		}
+	}
+	AddInfo(FString::Printf(TEXT("heures vues : %d de ceremonie, %d d'assemblee, %d de fete"), Seen[1], Seen[2], Seen[3]));
+	TestTrue(TEXT("des ceremonies"), Seen[(int32)EGatherKind::Ceremony] > 0);
+	TestTrue(TEXT("des fetes"), Seen[(int32)EGatherKind::Feast] > 0);
+	return true;
+}
+
+GTH_TEST(FGthTestSpeech, "ThreeTextsEach")
+bool FGthTestSpeech::RunTest(const FString&)
+{
+	TSet<FString> All[2];
+	auto Three = [&](const FString& Stem)
+	{
+		for (int32 l = 0; l < 2; ++l) for (int32 v = 1; v <= 3; ++v)
+		{
+			const TCHAR* Language = l == 0 ? TEXT("fr") : TEXT("en");
+			const FString Key = FString::Printf(TEXT("%s.%d"), *Stem, v);
+			if (!HasSimName(Language, Key)) { AddError(FString::Printf(TEXT("%s manque en %s"), *Key, Language)); continue; }
+			const FString Text = SimNameTextIn(Language, Key);
+			TestTrue(FString::Printf(TEXT("%s : 160 caracteres au plus"), *Key), Text.Len() >= 20 && Text.Len() <= 160);
+			bool bNumber = false;
+			for (const TCHAR C : Text) { bNumber |= FChar::IsDigit(C) != 0; }
+			TestFalse(FString::Printf(TEXT("%s : aucun chiffre"), *Key), bNumber);
+			bool bTwice = false;
+			All[l].Add(Text, &bTwice);
+			TestFalse(FString::Printf(TEXT("%s : deja dit ailleurs"), *Key), bTwice);
+		}
+	};
+	const TSharedPtr<const FSchoolBook> Book = LoadDefaultSchools();
+	for (const FSchoolDef& S : Book->List) { Three(TEXT("Speech.Open.") + S.Id.ToString()); Three(TEXT("Speech.Pray.") + S.Id.ToString()); }
+	for (int32 k = 0; k < 4; ++k) { Three(FString::Printf(TEXT("Speech.Sermon.%d"), k)); }
+	for (int32 t = 1; t < (int32)ETopic::Count; ++t) { Three(FString::Printf(TEXT("Speech.Assembly.%d.For"), t)); Three(FString::Printf(TEXT("Speech.Assembly.%d.Against"), t)); }
+	AddInfo(FString::Printf(TEXT("%d textes par langue"), All[0].Num()));
+	return true;
+}
+
+GTH_TEST(FGthTestHeard, "HeardPageKeepsWhoAndWhen")
+bool FGthTestHeard::RunTest(const FString&)
+{
+	FSimWorld World;
+	GthTestWorld(World, 6205, 30);
+	const FNpcId Me = GthTestPlayer(World);
+	const FNpcId A = World.Population[0].Identity.Id, B = World.Population[1].Identity.Id;
+	FSimHeard H;
+	H.Player = Me; H.Who = A; H.About = B; H.School = TEXT("KiHarmony"); H.Kind = (uint8)EHeard::Fact; H.Subject = (uint8)EFactType::SawSign; H.Side = 1;
+	Heard::Keep(World, H);
+	AdvanceSimTo(World, World.Now + 3 * SimTime::Day);
+	Heard::Keep(World, H);
+	TArray<FSimHeard> Mine;
+	Heard::Of(World, Me, Mine);
+	if (!TestEqual(TEXT("la meme chose de la meme personne : une ligne"), Mine.Num(), 1)) { return false; }
+	TestEqual(TEXT("avec la date du jour"), Mine[0].Day, (int32)(World.Now / SimTime::Day));
+	FSimHeard Other = H;
+	Other.Who = B; Other.Side = -1;
+	Heard::Keep(World, Other);
+	Heard::Of(World, Me, Mine);
+	TestEqual(TEXT("les deux versions restent"), Mine.Num(), 2);
+	TestTrue(TEXT("et sont reconnues contraires"), Heard::Contrary(Mine[0], Mine[1]));
+	FSimHeard Npc = H;
+	Npc.Player = A;
+	Heard::Keep(World, Npc);
+	TestEqual(TEXT("un habitant n'a pas de page"), World.Heard.Num(), 2);
+	for (int32 k = 0; k < 300; ++k) { FSimHeard X = H; X.Kind = (uint8)EHeard::Opening; X.Subject = (uint8)(k % 250); X.Variant = (uint8)(k / 250); Heard::Keep(World, X); }
+	Heard::Of(World, Me, Mine);
+	TestEqual(TEXT("bornee"), Mine.Num(), Heard::MaxPerPlayer);
+
+	TArray<uint8> Bytes, Again;
+	GthTestSave(World, Bytes);
+	FSimWorld Back;
+	GthTestWorld(Back, 6205, 30);
+	{ FMemoryReader R(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(R, Back)); }
+	GthTestSave(Back, Again);
+	TestTrue(TEXT("sauvegarde identique"), Bytes == Again);
+
+	// Personne d'autre que le joueur ne la lit : deux villages, l'un avec une page pleine, vivent la meme vie.
+	FSimWorld Plain;
+	GthTestWorld(Plain, 6205, 30);
+	{ FMemoryReader R(Bytes, true); SerializeSimWorld(R, Plain); }
+	Plain.Heard.Empty();
+	AdvanceSimTo(Plain, Plain.Now + 60 * SimTime::Day);
+	AdvanceSimTo(Back, Back.Now + 60 * SimTime::Day);
+	Back.Heard.Empty();
+	GthTestSave(Plain, Bytes);
+	GthTestSave(Back, Again);
+	TestTrue(TEXT("aucune regle ne lit la page"), Bytes == Again);
+	return true;
+}
+
+GTH_TEST(FGthTestStranger, "StrangerIsNoticed")
+bool FGthTestStranger::RunTest(const FString&)
+{
+	FSimWorld World;
+	GthTestWorld(World, 6206, 60);
+	const FNpcId Me = GthTestPlayer(World);
+	TestEqual(TEXT("hors d'une ceremonie, personne"), Heard::NoticeStranger(World, Me), 0);
+	int32 There = 0;
+	for (int32 Day = 0; Day < 30 && There < 10; ++Day)
+	{
+		AdvanceSimTo(World, (World.Now / SimTime::Day + 1) * SimTime::Day + 9 * 3600 + 1800);
+		There = 0;
+		for (const FNpcRecord& R : World.Population) { There += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Ceremony && R.State.Activity.Arrive <= World.Now ? 1 : 0; }
+	}
+	if (!TestTrue(TEXT("une ceremonie"), There >= 10)) { return false; }
+	TArray<int32> Before;
+	for (const FNpcRecord& R : World.Population) { Before.Add(GetOpinion(World, R.Identity.Id, Me, World.Now)); }
+	TestEqual(TEXT("trois le remarquent"), Heard::NoticeStranger(World, Me), 3);
+	int32 Know = 0;
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		for (const FSimFact& F : FactsOf(World, World.Population[i].Identity.Id)) { Know += F.Type == EFactType::StrangerAtPrayer && F.Subject == Me ? 1 : 0; }
+		TestEqual(TEXT("sans jugement"), GetOpinion(World, World.Population[i].Identity.Id, Me, World.Now), Before[i]);
+	}
+	TestEqual(TEXT("trois carnets"), Know, 3);
+	return true;
+}
+
+GTH_TEST(FGthTestSave, "SaveMidEverything")
+bool FGthTestSave::RunTest(const FString&)
+{
+	// Au milieu d'une ceremonie, d'une assemblee, d'une fete : la partie relue vit la meme suite.
+	int32 Done = 0;
+	for (const EGatherKind Kind : { EGatherKind::Ceremony, EGatherKind::Assembly, EGatherKind::Feast })
+	{
+		FSimWorld A;
+		GthTestWorld(A, 6207, 60);
+		bool bThere = false;
+		for (int32 Half = 0; Half < 48 * 160 && !bThere; ++Half)
+		{
+			AdvanceSimTo(A, A.Now + 1800);
+			TArray<FSimGatherView> Views;
+			GatherView::Collect(A, Views);
+			bThere = GthTestFind(Views, Kind) != nullptr;
+		}
+		if (!TestTrue(FString::Printf(TEXT("%s trouvee"), GatherView::KindName(Kind)), bThere)) { continue; }
+		TArray<uint8> Bytes, After, Same;
+		GthTestSave(A, Bytes);
+		FSimWorld B;
+		GthTestWorld(B, 6207, 60);
+		{ FMemoryReader R(Bytes, true); if (!TestTrue(TEXT("relu"), SerializeSimWorld(R, B))) { continue; } }
+		AdvanceSimTo(A, A.Now + 20 * SimTime::Day);
+		AdvanceSimTo(B, B.Now + 20 * SimTime::Day);
+		GthTestSave(A, After);
+		GthTestSave(B, Same);
+		TestTrue(FString::Printf(TEXT("meme suite apres %s"), GatherView::KindName(Kind)), After == Same);
+		++Done;
+	}
+	TestEqual(TEXT("les trois"), Done, 3);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Sim/SimAssembly.h` (modifié)

Retenir qui a levé la main.

```diff
--- avant
+++ apres
@@ -98,4 +98,7 @@
 	int64 Aid = 0, WatchPaid = 0;
 	FString Vote, Fall;                  // des recits, pour le rapport
+	// ---------- Phase 11E : le dernier vote, pour le montrer. Un oubli au chargement est sans effet ----------
+	int32 ShownDay = -1;
+	TArray<uint32> Hands;                // qui a leve la main, tries
 };
 
@@ -103,4 +106,6 @@
 VOXELAISIMULATIONMODULE_API void AddAssemblyOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
 VOXELAISIMULATIONMODULE_API void ExecuteAssembly(FSimWorld& World);
+/** Ceux qui parlent (ou parleraient si l'on votait maintenant), du plus hardi au moins hardi. Sides : +1 pour, -1 contre. */
+VOXELAISIMULATIONMODULE_API void AssemblySpeakers(const FSimWorld& World, TArray<FNpcId>& Out, TArray<int32>* Sides = nullptr);
 /** Cette maison garde sa redevance. Lu a la moisson. */
 VOXELAISIMULATIONMODULE_API bool IsOnStrike(const FSimWorld& World, FLocationId Home);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFaith.h` (modifié)

Le plan d'un sermon.

```diff
--- avant
+++ apres
@@ -8,4 +8,5 @@
 
 struct FSimWorld;
+struct FSimFact;
 struct FSimDate;
 struct FSimEvent;
@@ -217,4 +218,13 @@
 VOXELAISIMULATIONMODULE_API void AddFaithOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
 VOXELAISIMULATIONMODULE_API void ExecuteCeremony(FSimWorld& World);
+/** Ce que dira le sermon : un vrai fait du carnet du clerge. Lecture seule ; ExecuteCeremony et l'affichage lisent la meme chose. */
+struct FSermonPlan
+{
+	const FSimFact* Said = nullptr;      // valide tant que les carnets ne bougent pas
+	int32 Kind = 0;                      // 0 espoir ; 1 calme ; 2 « aidez-les » ; 3 il designe quelqu'un
+	bool  bOther = false;                // celui qu'il designe est d'une autre religion
+	int32 PassedOver = 0;                // des reproches que le ki refuse de faire
+};
+VOXELAISIMULATIONMODULE_API FSermonPlan PlanSermon(const FSimWorld& World);
 VOXELAISIMULATIONMODULE_API void SeedFaiths(FSimWorld& World);
 VOXELAISIMULATIONMODULE_API void FaithVillageDay(FSimWorld& World, const FSimDate& Date);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimFeast.h` (modifié)

Qui se mesure ce soir.

```diff
--- avant
+++ apres
@@ -66,4 +66,6 @@
 /** Le vainqueur parmi ceux-ci. Les combats regles passent par IFightResolver : personne n'y est blesse. */
 VOXELAISIMULATIONMODULE_API FNpcId HoldContest(const FSimWorld& World, EContest Kind, TConstArrayView<FNpcId> Who);
+/** Ceux qui se mesureront ce soir, du plus hardi au moins hardi, et a quoi. None : pas de concours. Lecture seule. */
+VOXELAISIMULATIONMODULE_API void FeastContenders(const FSimWorld& World, EContest& OutKind, TArray<FNpcId>& Out);
 VOXELAISIMULATIONMODULE_API void SerializeFeasts(FArchive& Ar, FSimWorld& World);
 VOXELAISIMULATIONMODULE_API bool ValidateFeasts(const FSimWorld& World, FString& OutError);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimGather.h` (nouveau fichier)

Une scène telle qu'on la voit : qui, quelle posture, quelle tenue.

```diff
--- avant
+++ apres
@@ -0,0 +1,77 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimNames.h"
+
+struct FSimWorld;
+struct FSimFact;
+
+// =====================================================================
+//  PNJ, phase 11E : une ceremonie, une assemblee ou une fete, telle qu'on la VOIT.
+//
+//  Lecture seule : rien ne change dans la simulation, rien n'est sauvegarde. Le serveur appelle CollectGather, et n'envoie le
+//  resultat qu'aux joueurs proches. La vue montre la foi AFFICHEE, jamais la vraie, et jamais une societe secrete.
+// =====================================================================
+enum class EGatherKind : uint8 { None = 0, Ceremony = 1, Assembly = 2, Feast = 3, Count };
+
+enum class EGatherPose : uint8
+{
+	Listen = 0,
+	Lead,            // il preche, ou il parle devant tous : debout au milieu
+	PrayKi, PrayMana, PrayFruit,   // un geste par religion
+	HandUp,          // il vote oui. Leur nombre est le vrai vote
+	Dance, EatDrink, Contest, Mourn,
+	Count
+};
+
+struct FSimGatherPerson
+{
+	uint32 Npc = 0;
+	uint32 Look = 0;                     // FNpcIdentity::AppearanceSeed
+	uint16 HeightCm = 170;
+	uint8  Sex = 0;
+	uint8  Pose = 0;                     // EGatherPose
+	uint8  Cloth = 0, Badge = 0;         // rangs dans la table des tenues ; 0 : rien de particulier
+	bool operator==(const FSimGatherPerson& O) const { return Npc == O.Npc && Look == O.Look && HeightCm == O.HeightCm && Sex == O.Sex && Pose == O.Pose && Cloth == O.Cloth && Badge == O.Badge; }
+};
+
+struct FSimGatherView
+{
+	EGatherKind Kind = EGatherKind::None;
+	uint8  Sub = 0;                      // ceremonie : EPowerSource ; assemblee : ETopic ; fete : EFeast
+	uint8  Power = 0;                    // la religion du lieu : bannieres et decor
+	uint8  Contest = 0;                  // fete : EContest, si l'on se mesure en ce moment
+	bool   bVoted = false;
+	uint16 Yes = 0, No = 0;
+	int32  Total = 0;                    // tous les presents, meme ceux que l'on n'envoie pas
+	int32  StartMinute = 0, EndMinute = 0;
+	FLocationId Place;
+	TArray<FSimGatherPerson> People;     // ceux qui menent d'abord, puis par numero
+};
+
+/** Une ligne de Outfits.json : l'utilisateur y met ses propres modeles. */
+struct FOutfitDef
+{
+	FName  Key;                          // une ecole, "Clergy", "Guild", "Notable", "Ruling"...
+	FColor Color = FColor(110, 90, 70);
+	FString Emblem;                      // "Disc", "Bar", "Ring", "Diamond", "Wave", "Square" : une forme simple ; vide : aucun
+	FString Mesh, Material;              // chemins de ses propres ressources ; vides : la couleur et la forme
+};
+VOXELAISIMULATIONMODULE_API bool ParseOutfits(const FString& Json, TArray<FOutfitDef>& Out, TArray<FString>& OutErrors);
+VOXELAISIMULATIONMODULE_API const TArray<FOutfitDef>& DefaultOutfits();   // la ligne 0 est neutre
+VOXELAISIMULATIONMODULE_API int32 FindOutfit(FName Key);
+
+namespace GatherView
+{
+	constexpr int32 MaxPeople = 400;
+
+	/** Ce qui se passe en ce moment dans le village : 0, 1 ou plusieurs scenes. */
+	VOXELAISIMULATIONMODULE_API void Collect(const FSimWorld& World, TArray<FSimGatherView>& Out);
+	/** La tenue et l'embleme de quelqu'un, d'apres ce que TOUT LE MONDE sait de lui. */
+	VOXELAISIMULATIONMODULE_API void OutfitOf(const FSimWorld& World, const FNpcRecord& Record, uint8& OutCloth, uint8& OutBadge);
+	VOXELAISIMULATIONMODULE_API EPowerSource ShownPower(const FSimWorld& World, const FNpcRecord& Record);
+	VOXELAISIMULATIONMODULE_API const TCHAR* PoseName(EGatherPose Pose);
+	VOXELAISIMULATIONMODULE_API const TCHAR* KindName(EGatherKind Kind);
+	VOXELAISIMULATIONMODULE_API FString Describe(const FSimWorld& World);
+}
```

### `Source/VoxelAISimulationModule/Public/Sim/SimHeard.h` (nouveau fichier)

Une ligne de la page « ce que j'ai entendu ».

```diff
--- avant
+++ apres
@@ -0,0 +1,55 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  PNJ, phase 11E : ce qu'un joueur a ENTENDU dire des religions. Avec qui l'a dit, et quand.
+//
+//  Vrai ou faux : la page ne corrige jamais personne. Deux versions contraires restent cote a cote.
+//  Ces lignes ne servent qu'au joueur : aucune regle de la simulation ne les lit.
+// =====================================================================
+enum class EHeard : uint8
+{
+	None = 0,
+	Opening = 1,      // ce qu'une ecole enseigne
+	Prayer = 2,
+	Sermon = 3,       // Subject : ce que disait le sermon
+	Assembly = 4,     // Subject : ETopic ; Side : pour ou contre
+	Fact = 5,         // quelqu'un a raconte quelque chose qui touche a la foi. Subject : EFactType
+	Count
+};
+
+struct FSimHeard                         // World.Heard, dans l'ordre ou c'est arrive
+{
+	FNpcId Player, Who, About;
+	int32  Day = 0;
+	FName  School;                        // celle de celui qui parle, telle qu'il la montre. None : aucune
+	uint8  Kind = 0;                      // EHeard
+	uint8  Subject = 0;
+	uint8  Variant = 0;                   // lequel des textes
+	uint8  Degree = 0;                    // Fact : 0 vu, 1 on m'a dit, 2 il parait
+	int8   Side = 0;
+	bool   Same(const FSimHeard& O) const { return Player == O.Player && Who == O.Who && About == O.About && School == O.School && Kind == O.Kind && Subject == O.Subject && Variant == O.Variant && Side == O.Side; }
+};
+
+namespace Heard
+{
+	constexpr int32 MaxPerPlayer = 200;
+	/** Un type de fait qui parle de religion : seuls ceux-la entrent dans la page. */
+	VOXELAISIMULATIONMODULE_API bool IsAboutFaith(uint8 FactType);
+	/** Garde la ligne. La meme chose, de la meme personne : la date change, c'est tout. */
+	VOXELAISIMULATIONMODULE_API void Keep(FSimWorld& World, const FSimHeard& Line);
+	VOXELAISIMULATIONMODULE_API void Of(const FSimWorld& World, FNpcId Player, TArray<FSimHeard>& Out);
+	/** Deux versions contraires de la meme chose : la page les met cote a cote, sans dire qui a raison. */
+	VOXELAISIMULATIONMODULE_API bool Contrary(const FSimHeard& A, const FSimHeard& B);
+	/** La cle du texte, dans Speeches_fr.csv et Speeches_en.csv. Vide pour un fait. */
+	VOXELAISIMULATIONMODULE_API FString SpeechKey(const FSimHeard& Line);
+	/** Un joueur assiste a une ceremonie : trois presents le remarquent, au plus. C'est un fait, sans jugement. */
+	VOXELAISIMULATIONMODULE_API int32 NoticeStranger(FSimWorld& World, FNpcId Player);
+}
+
+VOXELAISIMULATIONMODULE_API void SerializeHeard(FArchive& Ar, FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateHeard(const FSimWorld& World, FString& OutError);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimInteriorView.h` (modifié)

Trois postures de prière.

```diff
--- avant
+++ apres
@@ -22,4 +22,5 @@
 	Covered,       // un corps sous un drap, sur l'estrade
 	Watch,         // dans la foule qui regarde (adultes seulement)
+	PrayKi, PrayMana, PrayFruit,   // phase 11E : une courte priere avant le repas ou le travail
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimRank.h` (modifié)

Cette partie de la fiche.

```diff
--- avant
+++ apres
@@ -48,4 +48,6 @@
 VOXELAISIMULATIONMODULE_API void RankNewYear(FSimWorld& World);
 VOXELAISIMULATIONMODULE_API const TCHAR* RankName(const FSimWorld& World, ERank Rank);
+/** Phase 11E, pour la fiche : ses groupes, sa loyaute, son rang et ce qui lui manque pour monter. */
+VOXELAISIMULATIONMODULE_API FString FormatRankSheet(const FSimWorld& World, FNpcId Id);
 VOXELAISIMULATIONMODULE_API FString DescribeRanks(const FSimWorld& World);
 VOXELAISIMULATIONMODULE_API bool ValidateRanks(const FSimWorld& World, FString& OutError);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTalk.h` (modifié)

Un fait de plus : un étranger à la cérémonie.

```diff
--- avant
+++ apres
@@ -77,4 +77,5 @@
 	Emptied = 56,             // il est tombe, sans fievre ni blessure
 	SaysMasterFell = 57,      // il raconte qu'un grand maitre est tombe
+	StrangerAtPrayer = 58,    // phase 11E. Object : 0. Subject : un joueur, vu a une ceremonie
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

La page de chaque joueur.

```diff
--- avant
+++ apres
@@ -45,4 +45,5 @@
 #include "Sim/SimLegend.h"
 #include "Sim/SimFeast.h"
+#include "Sim/SimHeard.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
@@ -395,4 +396,5 @@
 	FSimLegends                  Legends;           // phase 11D : l'energie, les prieres, les branches. Sauvegarde
 	FSimFeasts                   Feasts;            // phase 11D. Sauvegarde
+	TArray<FSimHeard>            Heard;             // phase 11E : la page de chaque joueur. Sauvegarde ; aucune regle ne la lit
 
 	// ---------- Statistiques et journal : transitoires, ni sauvegardes ni dans l'empreinte ----------
```

### `Source/VoxelTownLifeModule/Private/Test/TownGatherTest.cpp` (nouveau fichier)

Chacun a la place de se tenir.

```diff
--- avant
+++ apres
@@ -0,0 +1,32 @@
+#include "Misc/AutomationTest.h"
+#include "TownLife/TownGather.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownGatherTest, "TownLife.Gather.EveryoneHasRoom", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FTownGatherTest::RunTest(const FString&)
+{
+	using namespace TownGather;
+	struct FCase { EGatherKind Kind; bool bMourn; EGatherSeat Seat; int32 People; const TCHAR* Name; };
+	for (const FCase& C : { FCase{ EGatherKind::Ceremony, false, EGatherSeat::Crowd, 300, TEXT("ceremonie") }, FCase{ EGatherKind::Assembly, false, EGatherSeat::Crowd, 120, TEXT("assemblee") },
+		FCase{ EGatherKind::Feast, false, EGatherSeat::Crowd, 300, TEXT("tables") }, FCase{ EGatherKind::Feast, false, EGatherSeat::Dance, 60, TEXT("danse") }, FCase{ EGatherKind::Feast, true, EGatherSeat::Crowd, 60, TEXT("deuil") } })
+	{
+		const double Radius = RadiusFor(C.Kind, C.bMourn, C.People);
+		TArray<FVector2D> At;
+		double Closest = 1.0e9, Farthest = 0.0;
+		for (int32 k = 0; k < C.People; ++k)
+		{
+			const FTownGatherSpot S = Spot(C.Kind, C.bMourn, C.Seat, k, 12.0);
+			TestTrue(TEXT("la meme place partout"), Spot(C.Kind, C.bMourn, C.Seat, k, 12.0).Cm == S.Cm);
+			for (const FVector2D& O : At) { Closest = FMath::Min(Closest, FVector2D::Distance(O, S.Cm)); }
+			At.Add(S.Cm);
+			Farthest = FMath::Max(Farthest, S.Cm.Size());
+		}
+		AddInfo(FString::Printf(TEXT("%s, %d personnes : %.0f cm entre les deux plus proches, la plus loin a %.1f m, rayon annonce %.1f m"), C.Name, C.People, Closest, Farthest / 100.0, Radius / 100.0));
+		TestTrue(FString::Printf(TEXT("%s : personne l'un dans l'autre"), C.Name), Closest >= 70.0);
+		TestTrue(FString::Printf(TEXT("%s : tous dans le rayon"), C.Name), Farthest <= Radius);
+	}
+	return true;
+}
+
+#endif
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownCrowdGather.cpp` (nouveau fichier)

Dessiner la scène : 40 personnages, des silhouettes, le décor, sans à-coup.

```diff
--- avant
+++ apres
@@ -0,0 +1,389 @@
+#include "TownLife/TownCrowd.h"
+
+#include "ChunckManager.h"
+#include "Sim/SimFeast.h"
+#include "Sim/SimGather.h"
+#include "TownLife/TownCharacterSet.h"
+#include "TownLife/TownGather.h"
+#include "Components/InstancedStaticMeshComponent.h"
+#include "Components/PointLightComponent.h"
+#include "Components/SkeletalMeshComponent.h"
+#include "Engine/CollisionProfile.h"
+#include "Engine/StaticMesh.h"
+#include "Engine/World.h"
+#include "HAL/PlatformTime.h"
+#include "Materials/MaterialInstanceDynamic.h"
+
+// =====================================================================
+//  PNJ, phase 11E : une ceremonie, une assemblee, une fete, dehors.
+//
+//  Le serveur donne a chacun sa place ; ici on l'y conduit a pied. Les 40 plus proches sont des personnages, les autres des
+//  silhouettes de la couleur de leur tenue. Les mains levees se voient AUSSI sur les silhouettes : leur nombre est le vote.
+// =====================================================================
+namespace
+{
+	// Noms prefixes "Gth" : uniques dans le build unity de ce module.
+	constexpr double GthWalkCmS = 150.0;
+	constexpr double GthBudgetMs = 0.6;      // au-dela, les nouveaux personnages attendent l'image suivante
+	constexpr double GthArriveCm = 700.0;     // celui qui arrive entre par le bord
+	constexpr double GthLeaveS = 7.0;
+
+	void GthAct(const FTownGatherView& V, const FTownGatherPerson& P, const FTownGatherSpot& S, FTownAct& Act)
+	{
+		Act.bSit = S.bSit;
+		switch ((EGatherPose)P.Pose)
+		{
+		case EGatherPose::Lead:      Act.Gesture = ETownGesture::Preach; break;
+		case EGatherPose::PrayKi:    Act.Gesture = ETownGesture::PrayKi; break;
+		case EGatherPose::PrayMana:  Act.Gesture = ETownGesture::PrayMana; break;
+		case EGatherPose::PrayFruit: Act.Gesture = ETownGesture::PrayFruit; break;
+		case EGatherPose::HandUp:    Act.Gesture = ETownGesture::HandUp; break;
+		case EGatherPose::Dance:     Act.Gesture = ETownGesture::Dance; break;
+		case EGatherPose::EatDrink:  if (P.Npc % 3 == 0) { Act.bMug = true; } else { Act.Gesture = ETownGesture::Eat; } break;
+		case EGatherPose::Contest:   Act.Gesture = V.Contest == (uint8)EContest::Riddles ? ETownGesture::Speak : V.Contest == (uint8)EContest::Race ? ETownGesture::Pant : V.Contest == (uint8)EContest::Joust ? ETownGesture::SpearReady : ETownGesture::Spar; break;
+		case EGatherPose::Mourn:     Act.Gesture = ETownGesture::Mourn; break;
+		default:                     Act.Gesture = ETownGesture::Listen; break;
+		}
+	}
+	FLinearColor GthColor(const FOutfitDef& D) { return FLinearColor(D.Color); }
+}
+
+UMaterialInstanceDynamic* ATownCrowdActor::OutfitFor(int32 Outfit)
+{
+	const TArray<FOutfitDef>& Table = DefaultOutfits();
+	if (!Characters || !Characters->ClothMaterial || !Table.IsValidIndex(Outfit)) { return nullptr; }
+	if (OutfitCloths.Num() != Table.Num()) { OutfitCloths.SetNum(Table.Num()); }
+	TObjectPtr<UMaterialInstanceDynamic>& MID = OutfitCloths[Outfit];
+	if (!MID)
+	{
+		// Le materiau de l'utilisateur, s'il en a mis un dans la table ; sinon le tissu, a la couleur de la tenue.
+		UMaterialInterface* Mine = Table[Outfit].Material.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *Table[Outfit].Material);
+		MID = UMaterialInstanceDynamic::Create(Mine ? Mine : Characters->ClothMaterial.Get(), this);
+		if (MID && !Mine) { MID->SetVectorParameterValue(TEXT("Color"), GthColor(Table[Outfit])); }
+	}
+	return MID;
+}
+
+void ATownCrowdActor::Dress(ATownResidentActor& Actor, uint32 Look, float HeightCm, uint8 Cloth, uint8 Badge)
+{
+	const TArray<FOutfitDef>& Table = DefaultOutfits();
+	Actor.Assign(INDEX_NONE, Look, HeightCm, Cloth > 0 && Table.IsValidIndex(Cloth) ? OutfitFor(Cloth) : ClothFor(ETownTrade::Peasant), Characters->ClothSlot);
+	const FOutfitDef* D = Badge > 0 && Table.IsValidIndex(Badge) ? &Table[Badge] : nullptr;
+	Actor.SetEmblem(D ? D->Emblem : FString(), D ? OutfitFor(Badge) : nullptr, D && !D->Mesh.IsEmpty() ? LoadObject<UStaticMesh>(nullptr, *D->Mesh) : nullptr);
+}
+
+void ATownCrowdActor::EnsureGather()
+{
+	if (GatherProps.Num() > 0 || !PropLook.Cube) { return; }
+	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
+	auto Tint = [&](const FLinearColor& C) { UMaterialInstanceDynamic* M = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr; if (M) { M->SetVectorParameterValue(TEXT("Color"), C); } return M; };
+	auto Make = [&](const FString& Name, UStaticMesh* Mesh, UMaterialInterface* Look, bool bShadow)
+	{
+		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, *Name);
+		C->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
+		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
+		C->SetGenerateOverlapEvents(false);
+		C->SetCanEverAffectNavigation(false);
+		C->SetCastShadow(bShadow);
+		C->SetStaticMesh(Mesh);
+		C->SetMaterial(0, Look);
+		C->SetupAttachment(RootComponent);
+		C->RegisterComponent();
+		return C;
+	};
+	GatherBanner = Tint(FLinearColor(0.3f, 0.2f, 0.1f));
+	UMaterialInterface* Looks[7] = { PropLook.Wood, PropLook.Metal, PropLook.Straw, Tint(FLinearColor(0.16f, 0.155f, 0.145f)), PropLook.Wood, GatherBanner, Tint(FLinearColor(1.f, 0.32f, 0.04f)) };
+	for (int32 k = 0; k < 7; ++k) { GatherProps.Add(Make(FString::Printf(TEXT("Rassemblement_%d"), k), k == 4 ? PropLook.Cylinder : k == 6 ? PropLook.Cone : PropLook.Cube, Looks[k], k != 6)); }
+	const TArray<FOutfitDef>& Table = DefaultOutfits();
+	for (int32 k = 0; k < Table.Num(); ++k) { GatherCrowd.Add(Make(FString::Printf(TEXT("Assistance_%d"), k), PropLook.Cylinder, Tint(GthColor(Table[k])), false)); }
+	UMaterialInterface* Skin = Tint(FLinearColor(0.55f, 0.36f, 0.26f));
+	GatherHeads = Make(TEXT("Assistance_tetes"), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")), Skin, false);
+	GatherArms = Make(TEXT("Assistance_mains"), PropLook.Cylinder, Skin, false);
+	GatherFire = NewObject<UPointLightComponent>(this, TEXT("Rassemblement_feu"));
+	GatherFire->SetupAttachment(RootComponent);
+	GatherFire->RegisterComponent();
+	GatherFire->SetLightColor(FLinearColor(1.f, 0.55f, 0.22f));
+	GatherFire->SetAttenuationRadius(1800.f);
+	GatherFire->SetCastShadows(false);
+	GatherFire->SetVisibility(false);
+}
+
+void ATownCrowdActor::ReleaseGather()
+{
+	for (TPair<uint32, FGatherBody>& P : GatherBodies) { if (P.Value.Actor) { P.Value.Actor->GetBody()->SetComponentTickInterval(0.f); P.Value.Actor->SetEmblem(FString(), nullptr, nullptr); GiveBack(P.Value.Actor); } }
+	GatherBodies.Reset();
+	GatherActors.Reset();
+	GatherKnown.Reset();
+	GatherLeads.Reset();
+	for (UInstancedStaticMeshComponent* C : GatherProps) { if (C) { C->ClearInstances(); } }
+	for (UInstancedStaticMeshComponent* C : GatherCrowd) { if (C) { C->ClearInstances(); } }
+	if (GatherHeads) { GatherHeads->ClearInstances(); }
+	if (GatherArms) { GatherArms->ClearInstances(); }
+	if (GatherFire) { GatherFire->SetVisibility(false); }
+	GatherPropKey = GatherCrowdKey = 0;
+}
+
+void ATownCrowdActor::UpdateGather(const TArray<FTownGatherView>& Views, const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm)
+{
+	const double T0 = FPlatformTime::Seconds();
+	const float Dt = GatherLastReal > 0.0 ? (float)FMath::Clamp(T0 - GatherLastReal, 0.0, 0.25) : 0.f;
+	GatherLastReal = T0;
+	GatherStats.People = GatherStats.Simple = GatherStats.Hands = GatherStats.Scenes = 0;
+	if (Characters && !bGatherWarm && ViewersCm.Num() > 0)
+	{
+		// Au chargement, une image longue ne se voit pas : on y cree les corps de la premiere foule.
+		bGatherWarm = true;
+		TArray<ATownResidentActor*> New;
+		for (int32 i = 0; i < TownGather::MaxPeople * 2; ++i) { if (ATownResidentActor* A = TakeActor(i % 2 == 0)) { New.Add(A); } }
+		for (ATownResidentActor* A : New) { GiveBack(A); }
+	}
+	if (!Characters || ViewersCm.Num() == 0 || (Views.Num() == 0 && GatherBodies.Num() == 0))
+	{
+		if (GatherBodies.Num() > 0 || GatherPropKey != 0) { ReleaseGather(); }
+		GatherKnown.Reset();
+		return;
+	}
+	EnsureGather();
+	if (GatherProps.Num() == 0) { return; }
+	const double Real = GameSeconds / FMath::Max(TimeScale, 1.0);
+	const FVector2D Eye(ViewersCm[0]);
+
+	// 1) Qui est la, et ou est sa place. Les plus proches d'abord ; celui qui a deja un corps le garde un peu plus longtemps.
+	struct FPick { const FTownGatherView* View; const FTownGatherPerson* Who; FTownGatherSpot Spot; double Dist; };
+	TArray<FPick> Picks;
+	const FTownGatherView* Near = nullptr;
+	double NearCm = TownGather::ShowCm;
+	for (const FTownGatherView& V : Views)
+	{
+		const double D = FVector2D::Distance(V.CenterCm, Eye);
+		if (D > TownGather::ShowCm) { continue; }
+		++GatherStats.Scenes;
+		if (D < NearCm) { NearCm = D; Near = &V; }
+		for (const FTownGatherPerson& P : V.People)
+		{
+			if (TalkBodies.Contains(P.Npc) || SimBodies.Contains(P.Npc)) { continue; }
+			FPick K{ &V, &P, TownGather::Spot(V.Kind, V.bMourn, TownGather::SeatOf((EGatherPose)P.Pose), P.Slot, Real), 0.0 };
+			K.Spot.Cm += V.CenterCm;
+			K.Dist = FVector2D::Distance(K.Spot.Cm, Eye) - (GatherBodies.Contains(P.Npc) ? 200.0 : 0.0);
+			if (P.Pose == (uint8)EGatherPose::Lead) { K.Dist -= 1000.0; }     // celui que l'on ecoute se voit toujours en vrai
+			GatherStats.Hands += P.Pose == (uint8)EGatherPose::HandUp ? 1 : 0;
+			Picks.Add(K);
+		}
+	}
+	Picks.StableSort([](const FPick& A, const FPick& B) { return A.Dist < B.Dist; });
+
+	// 2) Les personnages.
+	TSet<uint32> Kept, Now;
+	const bool bFirst = GatherKnown.Num() == 0;
+	GatherLeads.Reset();
+	uint32 CrowdKey = 1;
+	bool bMoving = false;
+	const int32 Room = TownGather::MaxPeople;
+	int32 Fresh = 0, Changed = 0;
+	bool bWaiting = false;                                       // un corps vient d'etre cree : la suite a l'image suivante
+	double OneMs = 0.0;                                          // la plus longue arrivee de cette image
+	for (int32 i = 0; i < Picks.Num(); ++i)
+	{
+		const FPick& K = Picks[i];
+		const FTownGatherPerson& Who = *K.Who;
+		Now.Add(Who.Npc);
+		if (Who.Pose == (uint8)EGatherPose::Lead) { GatherLeads.Add(Who.Npc, FVector(K.Spot.Cm, GroundZ(Manager, K.Spot.Cm) + Who.HeightCm)); }
+		if (Kept.Num() >= Room)
+		{
+			CrowdKey = HashCombineFast(CrowdKey, HashCombineFast(Who.Npc, (uint32)Who.Pose * 65536u + Who.Slot));
+			bMoving |= K.Spot.SpeedCmS > 0.f;
+			continue;
+		}
+		FGatherBody* Body = GatherBodies.Find(Who.Npc);
+		if (!Body)
+		{
+			// Quarante personnages d'un coup coutaient douze millisecondes. On les sort tant qu'il reste du temps ; les autres
+			// attendent l'image suivante, en silhouette.
+			if (bWaiting || (Fresh > 0 && (FPlatformTime::Seconds() - T0) * 1000.0 > GthBudgetMs))
+			{
+				CrowdKey = HashCombineFast(CrowdKey, HashCombineFast(Who.Npc, (uint32)Who.Pose * 65536u + Who.Slot));
+				continue;
+			}
+			++Fresh;
+			const double One = FPlatformTime::Seconds();
+			// Creer un corps coute jusqu'a deux millisecondes, et ne se coupe pas. Une image pour le creer, la suivante pour l'habiller.
+			TArray<TObjectPtr<ATownResidentActor>>& Free = Who.Sex == (uint8)ENpcSex::Female ? FreeWomen : FreeMen;
+			if (Free.Num() == 0)
+			{
+				if (Fresh > 1) { --Fresh; }
+				else if (ATownResidentActor* New = TakeActor(Who.Sex == (uint8)ENpcSex::Female)) { GiveBack(New); OneMs = FMath::Max(OneMs, (FPlatformTime::Seconds() - One) * 1000.0); }
+				CrowdKey = HashCombineFast(CrowdKey, HashCombineFast(Who.Npc, (uint32)Who.Pose * 65536u + Who.Slot));
+				bWaiting = true;
+				continue;
+			}
+			ATownResidentActor* Actor = TakeActor(Who.Sex == (uint8)ENpcSex::Female);
+			if (!Actor) { continue; }
+			Body = &GatherBodies.Add(Who.Npc);
+			Body->Actor = Actor;
+			GatherActors.Add(Who.Npc, Actor);
+			Dress(*Actor, Who.Look, (float)Who.HeightCm, Who.Cloth, Who.Badge);
+			Body->Cloth = Who.Cloth;
+			Body->Badge = Who.Badge;
+			Body->Cm = K.Spot.Cm;
+			Body->Yaw = K.Spot.Yaw;
+			OneMs = FMath::Max(OneMs, (FPlatformTime::Seconds() - One) * 1000.0);
+			if (!bFirst && !GatherKnown.Contains(Who.Npc))        // il vient d'arriver : il entre par le bord, a pied
+			{
+				const FVector2D Out = (K.Spot.Cm - K.View->CenterCm).GetSafeNormal();
+				Body->Cm += (Out.IsNearlyZero() ? FVector2D(-1.0, 0.0) : Out) * GthArriveCm;
+			}
+		}
+		// Se changer coute autant qu'arriver : meme budget. Celui qui attend garde son ancien habit une image de plus.
+		else if ((Body->Cloth != Who.Cloth || Body->Badge != Who.Badge) && (Changed == 0 || (FPlatformTime::Seconds() - T0) * 1000.0 <= GthBudgetMs))
+		{
+			++Changed;
+			Dress(*Body->Actor, Who.Look, (float)Who.HeightCm, Who.Cloth, Who.Badge);
+			Body->Cloth = Who.Cloth;
+			Body->Badge = Who.Badge;
+		}
+		Kept.Add(Who.Npc);
+		Body->LeaveAt = 0.0;
+		Body->Away = K.View->CenterCm;
+		FTownAct Act;
+		GthAct(*K.View, Who, K.Spot, Act);
+		const FVector2D To = K.Spot.Cm - Body->Cm;
+		const double Left = To.Size();
+		float Speed = K.Spot.SpeedCmS;
+		const double Reach = K.Spot.SpeedCmS > 0.f ? 60.0 : 4.0;      // un danseur suit sa place qui tourne
+		if (Left > Reach && Left < 4000.0)
+		{
+			const double Step = FMath::Min(Left, (GthWalkCmS + K.Spot.SpeedCmS) * Dt);
+			Body->Cm += To / Left * Step;
+			Body->Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
+			Speed = (float)GthWalkCmS;
+			Act = FTownAct();
+		}
+		else
+		{
+			Body->Cm = K.Spot.Cm;
+			Body->Yaw = Dt > 0.f ? FMath::FixedTurn(Body->Yaw, K.Spot.Yaw, 240.f * Dt) : K.Spot.Yaw;
+			// On regarde celui qui parle.
+			if (Who.Pose == (uint8)EGatherPose::Listen || Who.Pose == (uint8)EGatherPose::HandUp) { Act.bLook = true; Act.LookAt = FVector(K.View->CenterCm, GroundZ(Manager, K.View->CenterCm) + 160.0); }
+		}
+		Body->Actor->GetBody()->SetComponentTickInterval(K.Dist > 2000.0 ? 0.1f : 0.f);
+		Body->Actor->Place(FVector(Body->Cm, GroundZ(Manager, Body->Cm)), Body->Yaw, Speed, Act, Real, Dt);
+	}
+
+	// 3) Ceux qui s'en vont marchent quelques secondes vers le dehors. Redevenir une silhouette est immediat.
+	for (auto It = GatherBodies.CreateIterator(); It; ++It)
+	{
+		FGatherBody& B = It.Value();
+		if (Kept.Contains(It.Key())) { continue; }
+		if (B.LeaveAt == 0.0 && !Now.Contains(It.Key()) && !TalkBodies.Contains(It.Key())) { B.LeaveAt = T0 + GthLeaveS; }
+		if (B.LeaveAt > T0)
+		{
+			FVector2D Out = (B.Cm - B.Away).GetSafeNormal();
+			if (Out.IsNearlyZero()) { Out = FVector2D(1.0, 0.0); }
+			B.Cm += Out * GthWalkCmS * Dt;
+			B.Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(Out.Y, Out.X));
+			B.Actor->Place(FVector(B.Cm, GroundZ(Manager, B.Cm)), B.Yaw, (float)GthWalkCmS, FTownAct(), Real, Dt);
+			continue;
+		}
+		B.Actor->GetBody()->SetComponentTickInterval(0.f);
+		B.Actor->SetEmblem(FString(), nullptr, nullptr);
+		GiveBack(B.Actor);
+		GatherActors.Remove(It.Key());
+		It.RemoveCurrent();
+	}
+	GatherKnown = MoveTemp(Now);
+	GatherStats.People = Kept.Num();
+	GatherStats.Simple = Picks.Num() - Kept.Num();
+
+	// 4) Les silhouettes : refaites si quelqu'un change, ou dix fois par seconde s'il y a des danseurs parmi elles.
+	const double T1 = FPlatformTime::Seconds();
+	if (T0 >= GatherNextCrowd && Fresh == 0 && (CrowdKey != GatherCrowdKey || bMoving))
+	{
+		GatherCrowdKey = CrowdKey;
+		GatherNextCrowd = T0 + 0.1;
+		TArray<TArray<FTransform>> Far;
+		Far.SetNum(GatherCrowd.Num());
+		TArray<FTransform> HeadXfs, Arms;
+		for (const FPick& K : Picks)
+		{
+			if (Kept.Contains(K.Who->Npc)) { continue; }
+			const double H = K.Who->HeightCm, Z = GroundZ(Manager, K.Spot.Cm) - (K.Spot.bSit ? 0.24 * H : 0.0);
+			const int32 Look = Far.IsValidIndex(K.Who->Cloth) ? K.Who->Cloth : 0;
+			const int32 Tint = Look == 0 && Far.IsValidIndex(K.Who->Badge) ? K.Who->Badge : Look;    // de loin, la couleur de son ecole
+			Far[Tint].Add(FTransform(FRotator::ZeroRotator, FVector(K.Spot.Cm, Z + 0.42 * H), FVector(0.0021 * H, 0.0021 * H, 0.0084 * H)));
+			HeadXfs.Add(FTransform(FRotator::ZeroRotator, FVector(K.Spot.Cm, Z + 0.93 * H), FVector(0.0013 * H)));
+			if (K.Who->Pose == (uint8)EGatherPose::HandUp)
+			{
+				const FVector2D Side = FVector2D(FRotator(0.f, K.Spot.Yaw + 90.f, 0.f).Vector()) * (0.13 * H);
+				Arms.Add(FTransform(FRotator::ZeroRotator, FVector(K.Spot.Cm + Side, Z + 1.02 * H), FVector(0.0005 * H, 0.0005 * H, 0.0038 * H)));
+			}
+		}
+		for (int32 k = 0; k < GatherCrowd.Num(); ++k)
+		{
+			if (GatherCrowd[k]->GetInstanceCount() > 0) { GatherCrowd[k]->ClearInstances(); }
+			if (Far[k].Num() > 0) { GatherCrowd[k]->AddInstances(Far[k], false, true); }
+		}
+		GatherHeads->ClearInstances();
+		if (HeadXfs.Num() > 0) { GatherHeads->AddInstances(HeadXfs, false, true); }
+		GatherArms->ClearInstances();
+		if (Arms.Num() > 0) { GatherArms->AddInstances(Arms, false, true); }
+	}
+
+	const double T2 = FPlatformTime::Seconds();
+	// 5) Le decor de la scene la plus proche, et les autres : il ne change qu'avec la scene.
+	uint32 PropKey = 1;
+	for (const FTownGatherView& V : Views) { PropKey = HashCombineFast(PropKey, HashCombineFast((uint32)V.Kind * 16u + (V.bMourn ? 1u : 0u), GetTypeHash(V.CenterCm) + (uint32)V.People.Num() / 20u)); }
+	if (PropKey != GatherPropKey)
+	{
+		GatherPropKey = PropKey;
+		TArray<FTransform> Xf[7];
+		for (const FTownGatherView& V : Views)
+		{
+			const double Z = GroundZ(Manager, V.CenterCm);
+			TArray<TownGather::FPiece> Pieces;
+			TownGather::Pieces(V.Kind, V.bMourn, TownGather::RadiusFor(V.Kind, V.bMourn, V.People.Num()), Pieces);
+			for (const TownGather::FPiece& P : Pieces)
+			{
+				const FVector2D At = V.CenterCm + FVector2D(P.Center);
+				const double Ground = FVector2D(P.Center).Size() > 250.0 ? GroundZ(Manager, At) : Z;
+				Xf[P.Look].Add(FTransform(FRotator(0.f, P.Yaw, 0.f), FVector(At, Ground + P.Center.Z), P.Size / 100.0));
+			}
+			for (const FTownGatherPerson& P : V.People)
+			{
+				const FTownGatherSpot S = TownGather::Spot(V.Kind, V.bMourn, TownGather::SeatOf((EGatherPose)P.Pose), P.Slot, 0.0);
+				if (!S.bSit) { continue; }
+				const FVector2D At = V.CenterCm + S.Cm;
+				const double G = GroundZ(Manager, At), Stool = FMath::Min(45.0, 0.26 * P.HeightCm);
+				Xf[4].Add(FTransform(FRotator::ZeroRotator, FVector(At, G + 0.5 * Stool), FVector(0.36, 0.36, Stool / 100.0)));
+				if (!S.bTable) { continue; }
+				const FVector2D Front = At + FVector2D(FRotator(0.f, S.Yaw, 0.f).Vector()) * 62.0;
+				Xf[0].Add(FTransform(FRotator(0.f, S.Yaw, 0.f), FVector(Front, G + 72.0), FVector(0.55, 1.6, 0.05)));
+				Xf[0].Add(FTransform(FRotator(0.f, S.Yaw, 0.f), FVector(Front, G + 35.0), FVector(0.10, 1.1, 0.70)));
+			}
+		}
+		for (int32 k = 0; k < 7; ++k) { GatherProps[k]->ClearInstances(); if (Xf[k].Num() > 0) { GatherProps[k]->AddInstances(Xf[k], false, true); } }
+	}
+	if (GatherBanner && Near)
+	{
+		const FLinearColor Colors[] = { FLinearColor(0.25f, 0.16f, 0.08f), FLinearColor(0.42f, 0.06f, 0.04f), FLinearColor(0.05f, 0.09f, 0.36f), FLinearColor(0.03f, 0.27f, 0.29f) };
+		GatherBanner->SetVectorParameterValue(TEXT("Color"), Colors[Near->Power < UE_ARRAY_COUNT(Colors) ? Near->Power : 0]);
+	}
+	const bool bFire = Near && Near->Kind == EGatherKind::Feast && !Near->bMourn;
+	if (GatherFire->IsVisible() != bFire) { GatherFire->SetVisibility(bFire); }
+	if (bFire)
+	{
+		GatherFire->SetWorldLocation(FVector(Near->CenterCm, GroundZ(Manager, Near->CenterCm) + 170.0));
+		GatherFire->SetIntensity(9000.f + 1800.f * (float)FMath::Sin(T0 * 9.0) + 900.f * (float)FMath::Sin(T0 * 23.0));   // il vacille
+	}
+	const double T3 = FPlatformTime::Seconds(), Ms = (T3 - T0) * 1000.0;
+	GatherStats.BodiesMs = FMath::Max(GatherStats.BodiesMs, (T1 - T0) * 1000.0);
+	GatherStats.CrowdMs = FMath::Max(GatherStats.CrowdMs, (T2 - T1) * 1000.0);
+	GatherStats.PropsMs = FMath::Max(GatherStats.PropsMs, (T3 - T2) * 1000.0);
+	GatherStats.AvgMs = GatherStats.AvgMs <= 0.0 ? Ms : FMath::Lerp(GatherStats.AvgMs, Ms, 0.02);
+	if (Ms > GatherStats.WorstMs) { GatherStats.WorstMs = Ms; GatherStats.WorstFresh = Fresh; GatherStats.WorstChanged = Changed; GatherStats.OneMs = OneMs; }
+}
+
+FString ATownCrowdActor::DescribeGather() const
+{
+	const FGatherStats& S = GatherStats;
+	return FString::Printf(TEXT("RASSEMBLEMENTS | %d scenes visibles ; %d personnages, %d silhouettes, %d mains levees dessinees ; %.3f ms en moyenne, %.3f ms au pire (%d arrivees, la plus longue %.2f, %d changes ; personnages %.2f, silhouettes %.2f, decor %.2f)"), S.Scenes, S.People, S.Simple, S.Hands, S.AvgMs, S.WorstMs, S.WorstFresh, S.OneMs, S.WorstChanged, S.BodiesMs, S.CrowdMs, S.PropsMs);
+}
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownCrowdInside.cpp` (modifié)

Prier dans une maison ; les objets du lieu sacré.

```diff
--- avant
+++ apres
@@ -6,4 +6,5 @@
 #include "Sim/SimTalkView.h"
 #include "TownLife/TownCharacterSet.h"
+#include "TownLife/TownGather.h"
 #include "TownLife/TownInterior.h"
 #include "Components/InstancedStaticMeshComponent.h"
@@ -45,4 +46,7 @@
 		case EInsidePosture::Pillory:    Act.Gesture = ETownGesture::Pilloried; break;
 		case EInsidePosture::Watch:      Act.Gesture = ETownGesture::Listen; break;
+		case EInsidePosture::PrayKi:     Act.Gesture = ETownGesture::PrayKi; break;
+		case EInsidePosture::PrayMana:   Act.Gesture = ETownGesture::PrayMana; break;
+		case EInsidePosture::PrayFruit:  Act.Gesture = ETownGesture::PrayFruit; break;
 		default: break;
 		}
@@ -248,8 +252,21 @@
 			{
 				const int32 At = P.Room->Spots.Num() - 1 - k;
-				if (At < 4 || At < P.View->People.Num()) { continue; }
+				if (At < 4 || At < P.View->People.Num() || P.View->Decor > 0) { continue; }
 				const FTownSpot& S = P.Room->Spots[At];
 				if (k == 0) { Put(4, S.Cm + FVector(0.0, 0.0, 45.0), 0.f, FVector(60.0, 60.0, 90.0)); }
 				else { Put(0, S.Cm + FVector(0.0, 0.0, 25.0), S.Yaw + 90.f, FVector(95.0, 48.0, 50.0)); }
+			}
+			// Le lieu sacre : des objets de sa religion, aux places que personne ne prend (les dernieres d'abord).
+			for (int32 k = 0; P.View->Decor > 0 && k < 6; ++k)
+			{
+				const int32 At = P.Room->Spots.Num() - 1 - k;
+				if (At < P.View->People.Num() || At < 0) { break; }
+				const FTownSpot& S = P.Room->Spots[At];
+				TArray<TownGather::FPiece> Pieces;
+				TownGather::ChurchPieces((EPowerSource)P.View->Decor, k, Pieces);
+				const FRotator Turn(0.f, S.Yaw, 0.f);
+				static const int32 Slot[7] = { 0, 1, 2, 3, 4, 5, 1 };       // la flamme d'une lampe : du metal clair
+				for (const TownGather::FPiece& B : Pieces) { Put(Slot[FMath::Min<int32>(B.Look, 6)], S.Cm + Turn.RotateVector(B.Center), S.Yaw + B.Yaw, B.Size); }
+				Key = HashCombineFast(Key, (uint32)At + 500u * P.View->Decor);
 			}
 			Key = HashCombineFast(Key, (uint32)P.View->BuildingId);
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownCrowdTalk.cpp` (modifié)

La bulle d'un discours se place au-dessus de celui qui parle.

```diff
--- avant
+++ apres
@@ -75,4 +75,5 @@
 	const FVector* Head = TalkFeet.Find(Npc);
 	if (!Head) { Head = InsideHeads.Find(Npc); }
+	if (!Head) { Head = GatherLeads.Find(Npc); }
 	if (Head) { OutCm = *Head; }
 	return Head != nullptr;
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownFieldsActor.cpp` (modifié)

Un nom de constante déjà pris par un autre fichier.

```diff
--- avant
+++ apres
@@ -26,7 +26,7 @@
 namespace
 {
-	constexpr int32 Segs = 20;               // un rang est coupe tous les ~1,94 m
-	constexpr double SegM = TownFields::RowLengthM / Segs;
-	constexpr int32 NodeRows = TownFields::Rows + 1;
+	constexpr int32 FieldSegs = 20;               // un rang est coupe tous les ~1,94 m
+	constexpr double SegM = TownFields::RowLengthM / FieldSegs;
+	constexpr int32 FieldNodeRows = TownFields::Rows + 1;
 	constexpr int32 MaxHoles = 4000;
 
@@ -204,8 +204,8 @@
 		if (View.Ground.Num() == 0)
 		{
-			View.Ground.SetNumUninitialized(NodeRows * (Segs + 1));
-			for (int32 r = 0; r < NodeRows; ++r)
-			{
-				for (int32 k = 0; k <= Segs; ++k) View.Ground[r * (Segs + 1) + k] = (float)Ground(RowPoint(Field, Strip, r - 0.5, k * SegM, VoxCm));
+			View.Ground.SetNumUninitialized(FieldNodeRows * (FieldSegs + 1));
+			for (int32 r = 0; r < FieldNodeRows; ++r)
+			{
+				for (int32 k = 0; k <= FieldSegs; ++k) View.Ground[r * (FieldSegs + 1) + k] = (float)Ground(RowPoint(Field, Strip, r - 0.5, k * SegM, VoxCm));
 			}
 		}
@@ -213,7 +213,7 @@
 		auto Point = [&](double Row, double AlongM)
 		{
-			const double R = FMath::Clamp(Row + 0.5, 0.0, NodeRows - 1.0001), K = FMath::Clamp(AlongM / SegM, 0.0, Segs - 0.0001);
+			const double R = FMath::Clamp(Row + 0.5, 0.0, FieldNodeRows - 1.0001), K = FMath::Clamp(AlongM / SegM, 0.0, FieldSegs - 0.0001);
 			const int32 r = (int32)R, k = (int32)K;
-			auto N = [&View](int32 a, int32 b) { return (double)View.Ground[a * (Segs + 1) + b]; };
+			auto N = [&View](int32 a, int32 b) { return (double)View.Ground[a * (FieldSegs + 1) + b]; };
 			const FVector2D P = RowPoint(Field, Strip, Row, AlongM, VoxCm);
 			return FVector(P.X, P.Y, FMath::Lerp(FMath::Lerp(N(r, k), N(r, k + 1), K - k), FMath::Lerp(N(r + 1, k), N(r + 1, k + 1), K - k), R - r));
@@ -247,5 +247,5 @@
 
 			// Les sillons : partout, sauf la ou le laboureur n'est pas encore passe, et en jachere.
-			for (int32 k = 0; k < Segs && S.Work != ETownFieldWork::Fallow; ++k)
+			for (int32 k = 0; k < FieldSegs && S.Work != ETownFieldWork::Fallow; ++k)
 			{
 				const double M0 = k * SegM, M1 = (k + 1) * SegM;
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownGather.cpp` (nouveau fichier)

Des cercles, des tables, un endroit libre loin de l'eau.

```diff
--- avant
+++ apres
@@ -0,0 +1,193 @@
+#include "TownLife/TownGather.h"
+
+#include "Settlement/FSettlementPlan.h"
+
+// Noms prefixes "Gat" : uniques dans le build unity.
+namespace
+{
+	constexpr double GatFireDanceCm = 300.0, GatTablesCm = 650.0, GatTableStepCm = 190.0, GatTableArc = 1.5 * UE_DOUBLE_PI;
+	constexpr double GatDanceCmS = 70.0;
+	const FVector2D GatArena(-850.0, 0.0);       // le concours : dans l'ouverture laissee par les tables
+}
+
+EGatherSeat TownGather::SeatOf(EGatherPose Pose)
+{
+	return Pose == EGatherPose::Lead ? EGatherSeat::Lead : Pose == EGatherPose::Dance ? EGatherSeat::Dance : Pose == EGatherPose::Contest ? EGatherSeat::Contest : EGatherSeat::Crowd;
+}
+
+void TownGather::RingSlot(int32 Slot, double R0, double StepCm, double Spacing, double ArcRad, double& OutR, double& OutAngle)
+{
+	Slot = FMath::Max(0, Slot);
+	double R = R0;
+	for (int32 Ring = 0; ; ++Ring, R += StepCm)
+	{
+		const int32 Room = FMath::Max(1, FMath::FloorToInt32(ArcRad * R / Spacing));
+		if (Slot >= Room) { Slot -= Room; continue; }
+		OutR = R;
+		// Un rang sur deux decale : on voit entre deux epaules.
+		OutAngle = ((Slot + 0.5 + 0.25 * (Ring & 1 ? 1.0 : -1.0)) / Room - 0.5) * ArcRad;
+		return;
+	}
+}
+
+FTownGatherSpot TownGather::Spot(EGatherKind Kind, bool bMourn, EGatherSeat Seat, int32 Slot, double RealSeconds)
+{
+	FTownGatherSpot S;
+	double R = 0.0, A = 0.0;
+	auto Facing = [&S](double Angle) { S.Yaw = (float)FMath::RadiansToDegrees(Angle) + 180.f; };
+	if (Seat == EGatherSeat::Lead)
+	{
+		if (Kind == EGatherKind::Assembly) { S.Yaw = (float)(FMath::Frac(RealSeconds / 40.0) * 360.0); }   // il parle a tout le cercle
+		return S;
+	}
+	if (Kind == EGatherKind::Feast && !bMourn)
+	{
+		if (Seat == EGatherSeat::Contest)
+		{
+			// Deux par deux, face a face, un peu plus loin pour chaque paire.
+			S.Cm = GatArena + FVector2D(Slot % 2 == 0 ? -70.0 : 70.0, 260.0 * (Slot / 2));
+			S.Yaw = Slot % 2 == 0 ? 0.f : 180.f;
+			return S;
+		}
+		if (Seat == EGatherSeat::Dance)
+		{
+			RingSlot(Slot, GatFireDanceCm, 110.0, 130.0, UE_DOUBLE_TWO_PI, R, A);
+			// Chaque cercle tourne, un sur deux dans l'autre sens.
+			const double Way = FMath::RoundToInt32((R - GatFireDanceCm) / 110.0) % 2 == 0 ? 1.0 : -1.0;
+			A += Way * FMath::Fmod(RealSeconds * GatDanceCmS / R, UE_DOUBLE_TWO_PI);
+			S.Cm = FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
+			S.Yaw = (float)FMath::RadiansToDegrees(A) + (Way > 0.0 ? 90.f : -90.f);
+			S.SpeedCmS = GatDanceCmS;
+			return S;
+		}
+		RingSlot(Slot, GatTablesCm, GatTableStepCm, 85.0, GatTableArc, R, A);
+		S.Cm = FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
+		S.bSit = true;
+		S.bTable = Slot % 2 == 0;
+		Facing(A);
+		return S;
+	}
+	if (Kind == EGatherKind::Ceremony) { RingSlot(Slot, 300.0, 100.0, SpacingCm, UE_DOUBLE_PI, R, A); }     // des arcs devant celui qui preche
+	else { RingSlot(Slot, bMourn ? 250.0 : FirstRingCm, 100.0, SpacingCm, UE_DOUBLE_TWO_PI, R, A); }        // des cercles
+	S.Cm = FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
+	Facing(A);
+	return S;
+}
+
+double TownGather::RadiusFor(EGatherKind Kind, bool bMourn, int32 People)
+{
+	double R = 0.0, A = 0.0;
+	const int32 Last = FMath::Max(0, People - 1);
+	if (Kind == EGatherKind::Feast && !bMourn) { RingSlot(Last, GatTablesCm, GatTableStepCm, 85.0, GatTableArc, R, A); return FMath::Max(R + 60.0, 950.0); }
+	if (Kind == EGatherKind::Ceremony) { RingSlot(Last, 300.0, 100.0, SpacingCm, UE_DOUBLE_PI, R, A); }
+	else { RingSlot(Last, bMourn ? 250.0 : FirstRingCm, 100.0, SpacingCm, UE_DOUBLE_TWO_PI, R, A); }
+	return R + 60.0;
+}
+
+bool TownGather::FindSite(const FSettlementPlan& Plan, const FVector2D& NearCm, double RadiusCm, int32 VoxCm, TConstArrayView<FVector> WetCm, FVector2D& OutCm)
+{
+	VoxCm = FMath::Max(1, VoxCm);
+	// Des points de controle dans le disque : tous les 3 m, et le tour.
+	TArray<FVector2D> Probe;
+	for (double Y = -RadiusCm; Y <= RadiusCm; Y += 300.0) { for (double X = -RadiusCm; X <= RadiusCm; X += 300.0) { if (X * X + Y * Y <= RadiusCm * RadiusCm) { Probe.Add(FVector2D(X, Y)); } } }
+	for (int32 k = 0; k < 16; ++k) { const double A = UE_DOUBLE_TWO_PI * k / 16.0; Probe.Add(FVector2D(FMath::Cos(A), FMath::Sin(A)) * RadiusCm); }
+	const FIntPoint Box(FMath::Max(1, 150 / VoxCm), FMath::Max(1, 150 / VoxCm));
+	const int32 Allowed = Probe.Num() / 25;                        // quelques bords pris : les places bloquees resteront vides
+	int32 Best = MAX_int32;
+	for (int32 r = 0; r <= 18; ++r)
+	{
+		for (int32 y = -r; y <= r; ++y)
+		{
+			for (int32 x = -r; x <= r; ++x)
+			{
+				if (FMath::Max(FMath::Abs(x), FMath::Abs(y)) != r) { continue; }
+				const FVector2D C = NearCm + FVector2D(x, y) * 500.0;
+				if (WetCm.ContainsByPredicate([&](const FVector& W) { return FVector2D::DistSquared(C, FVector2D(W)) < FMath::Square(W.Z + RadiusCm); })) { continue; }
+				int32 Bad = 0;
+				for (const FVector2D& P : Probe)
+				{
+					const FIntPoint At(FMath::FloorToInt32((C.X + P.X) / VoxCm) - Box.X / 2, FMath::FloorToInt32((C.Y + P.Y) / VoxCm) - Box.Y / 2);
+					Bad += Plan.IsFootprintFree(At, Box, 0) ? 0 : 1;
+					if (Bad >= Best) { break; }
+				}
+				if (Bad < Best) { Best = Bad; OutCm = C; }
+				if (Best <= Allowed) { return true; }
+			}
+		}
+	}
+	return Best < Probe.Num() / 2;
+}
+
+// =====================================================================
+//  Les objets
+// =====================================================================
+void TownGather::Pieces(EGatherKind Kind, bool bMourn, double RadiusCm, TArray<FPiece>& Out)
+{
+	Out.Reset();
+	auto Box = [&Out](double X, double Y, double Z, double SX, double SY, double SZ, uint8 Look, float Yaw = 0.f) { Out.Add({ FVector(X, Y, Z), FVector(SX, SY, SZ), Yaw, Look }); };
+	auto Banner = [&Box](double X, double Y, float Yaw)
+	{
+		Box(X, Y, 190.0, 10.0, 10.0, 380.0, 4);
+		Box(X, Y, 285.0, 6.0, 95.0, 150.0, 5, Yaw);
+	};
+	switch (Kind)
+	{
+	case EGatherKind::Ceremony:
+		Banner(-160.0, -220.0, 0.f);
+		Banner(-160.0, 220.0, 0.f);
+		Box(-20.0, 0.0, 8.0, 180.0, 260.0, 16.0, 3);               // un seuil de pierre sous celui qui preche
+		break;
+	case EGatherKind::Assembly:
+		Box(0.0, 0.0, 10.0, 200.0, 200.0, 20.0, 0);                // une estrade basse
+		break;
+	case EGatherKind::Feast:
+		if (bMourn) { Box(0.0, 0.0, 35.0, 200.0, 75.0, 10.0, 0); Box(0.0, 0.0, 15.0, 160.0, 50.0, 30.0, 0); Box(0.0, 0.0, 52.0, 185.0, 60.0, 24.0, 5); break; }   // un drap, rien d'autre
+		for (int32 k = 0; k < 5; ++k) { Box(0.0, 0.0, 18.0, 150.0, 18.0, 18.0, 4, 36.f * k); }
+		for (int32 k = 0; k < 6; ++k) { const double A = UE_DOUBLE_TWO_PI * k / 6.0; Box(30.0 * FMath::Cos(A), 30.0 * FMath::Sin(A), 70.0, 45.0, 45.0, 110.0 + 25.0 * (k % 3), 6); }
+		for (int32 k = 0; k < 6; ++k)
+		{
+			const double A = FMath::DegreesToRadians(-125.0 + 50.0 * k);
+			Banner((RadiusCm + 120.0) * FMath::Cos(A), (RadiusCm + 120.0) * FMath::Sin(A), (float)FMath::RadiansToDegrees(A));
+		}
+		break;
+	default: break;
+	}
+}
+
+void TownGather::ChurchPieces(EPowerSource Power, int32 Rank, TArray<FPiece>& Out)
+{
+	Out.Reset();
+	auto Box = [&Out](double X, double Y, double Z, double SX, double SY, double SZ, uint8 Look, float Yaw = 0.f) { Out.Add({ FVector(X, Y, Z), FVector(SX, SY, SZ), Yaw, Look }); };
+	switch (Power)
+	{
+	case EPowerSource::Ki:                                          // un mannequin d'entrainement, ou un ratelier de batons
+		if (Rank % 3 != 2)
+		{
+			Box(0.0, 0.0, 80.0, 12.0, 12.0, 160.0, 4);
+			Box(0.0, 0.0, 115.0, 34.0, 40.0, 60.0, 2);
+			Box(0.0, 0.0, 130.0, 10.0, 120.0, 8.0, 4);
+			Box(0.0, 0.0, 165.0, 24.0, 24.0, 26.0, 2);
+		}
+		else
+		{
+			Box(0.0, 0.0, 60.0, 12.0, 120.0, 8.0, 0);
+			for (int32 k = 0; k < 4; ++k) { Box(6.0, -45.0 + 30.0 * k, 90.0, 5.0, 5.0, 180.0, 4); }
+		}
+		break;
+	case EPowerSource::Mana:                                        // une etagere de livres et de bocaux, une lampe
+		Box(0.0, 0.0, 95.0, 4.0, 110.0, 190.0, 0);
+		for (int32 k = 0; k < 4; ++k) { Box(16.0, 0.0, 25.0 + 45.0 * k, 32.0, 110.0, 4.0, 0); }
+		for (int32 k = 0; k < 9; ++k) { Box(16.0, -46.0 + 11.0 * k, 84.0 + 45.0 * (k % 2), 20.0, 6.0, 24.0, (uint8)(k % 3 == 0 ? 5 : 2)); }
+		Box(16.0, 38.0, 172.0, 10.0, 10.0, 14.0, 6);
+		break;
+	case EPowerSource::Fruit:                                       // un bassin bas et des coquillages
+		if (Rank % 2 == 0)
+		{
+			Box(0.0, 0.0, 18.0, 120.0, 120.0, 36.0, 3);
+			Box(0.0, 0.0, 36.0, 100.0, 100.0, 3.0, 5);
+		}
+		else { for (int32 k = 0; k < 7; ++k) { const double A = 0.9 * k; Box(38.0 * FMath::Cos(A), 38.0 * FMath::Sin(A), 5.0, 14.0, 20.0, 9.0, 3, 51.f * k); } }
+		break;
+	default: break;
+	}
+}
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownGesture.cpp` (modifié)

Leurs poses.

```diff
--- avant
+++ apres
@@ -59,4 +59,12 @@
 	case ETownGesture::Slump:      return TEXT("abattu");
 	case ETownGesture::Pilloried:  return TEXT("au pilori");
+	case ETownGesture::Preach:     return TEXT("parle a tous");
+	case ETownGesture::PrayKi:     return TEXT("prie, le souffle lent");
+	case ETownGesture::PrayMana:   return TEXT("prie, les mains ouvertes");
+	case ETownGesture::PrayFruit:  return TEXT("prie, la main sur la poitrine");
+	case ETownGesture::HandUp:     return TEXT("leve la main");
+	case ETownGesture::Dance:      return TEXT("danse");
+	case ETownGesture::Spar:       return TEXT("se mesure");
+	case ETownGesture::Mourn:      return TEXT("se recueille");
 	default:                       return TEXT("?");
 	}
@@ -249,4 +257,72 @@
 		P.Bend = 14.f;
 		P.HeadPitch = -24.f + 4.f * Wave01(T, 0.13, 0.f);
+		break;
+
+	case ETownGesture::Preach:
+	{
+		// Un bras monte sur les mots forts, puis redescend ; l'autre s'ouvre vers la foule.
+		const int64 N = Cycle(T, 6.0, X);
+		const float Up = Pulse(0.05f, 0.25f, 0.55f, 0.85f, X);
+		const int32 Side = Roll(Seed, N, 9u) < 0.6f ? 0 : 1;
+		const float Y = Side == 0 ? 1.f : -1.f;
+		SetHand(P, Side, FMath::Lerp(FVector(30.f, 22.f * Y, 108.f), FVector(34.f, 30.f * Y, 176.f), Up));
+		SetHand(P, 1 - Side, FVector(36.f + 5.f * Wave01(T, 0.4, 0.f), -34.f * Y, 112.f + 6.f * Wave01(T, 0.55, 0.3f)));
+		P.HeadYaw = 32.f * Wave01(T, 0.09, 0.f);
+		P.HeadPitch = 6.f * Up;
+		P.Twist = 8.f * Wave01(T, 0.09, 0.f);
+		break;
+	}
+	case ETownGesture::PrayKi:
+	{
+		const float Breath = Wave01(RealSeconds, 0.14, 0.f);              // tous respirent ensemble
+		SetHand(P, 0, FVector(26.f + 3.f * Breath, 9.f, 104.f + 9.f * Breath), 0.2f);
+		SetHand(P, 1, FVector(26.f + 3.f * Breath, -9.f, 104.f + 9.f * Breath), 0.2f);
+		P.Bend = 2.f - 2.f * Breath;
+		P.HeadPitch = -5.f;
+		break;
+	}
+	case ETownGesture::PrayMana:
+		SetHand(P, 0, FVector(36.f, 17.f, 122.f + 3.f * Wave01(T, 0.17, 0.f)));
+		SetHand(P, 1, FVector(36.f, -17.f, 122.f + 3.f * Wave01(T, 0.17, 0.f)));
+		P.HeadPitch = -14.f + 4.f * Wave01(T, 0.11, 0.2f);                // il lit
+		P.HeadYaw = 5.f * Wave01(T, 0.2, 0.f);
+		break;
+	case ETownGesture::PrayFruit:
+		SetHand(P, 0, FVector(17.f, -5.f, 131.f), 0.3f);
+		P.HeadPitch = 7.f;
+		P.HeadYaw = 10.f * Wave01(T, 0.05, 0.f);                          // l'horizon
+		break;
+	case ETownGesture::HandUp:
+		SetHand(P, 0, FVector(12.f, 24.f + 2.f * Wave01(T, 0.3, 0.f), 200.f));
+		P.HeadPitch = 5.f;
+		break;
+	case ETownGesture::Dance:
+	{
+		const float Beat = Wave01(RealSeconds, 1.0, 0.f);                 // une seule mesure pour tous
+		SetHand(P, 0, FVector(18.f, 46.f, 132.f + 14.f * Beat));
+		SetHand(P, 1, FVector(18.f, -46.f, 132.f - 14.f * Beat));
+		P.Twist = 13.f * Beat;
+		P.Bend = 4.f + 3.f * Wave01(RealSeconds, 2.0, 0.f);
+		P.HeadPitch = 6.f;
+		break;
+	}
+	case ETownGesture::Spar:
+	{
+		const int64 N = Cycle(T, 1.8, X);
+		const float Hit = Roll(Seed, N, 10u) < 0.55f ? Pulse(0.1f, 0.22f, 0.26f, 0.45f, X) : 0.f;
+		const int32 Side = Roll(Seed, N, 11u) < 0.5f ? 0 : 1;
+		FVector Guard[2] = { FVector(30.f, 13.f, 138.f), FVector(36.f, -13.f, 134.f) };
+		Guard[Side] = FMath::Lerp(Guard[Side], FVector(58.f, Side == 0 ? 5.f : -5.f, 142.f), Hit);
+		SetHand(P, 0, Guard[0], 1.f);
+		SetHand(P, 1, Guard[1], 1.f);
+		P.Bend = 12.f + 4.f * Hit;
+		P.Twist = (Side == 0 ? -16.f : 16.f) * Hit;
+		break;
+	}
+	case ETownGesture::Mourn:
+		SetHand(P, 0, FVector(23.f, 3.f, 96.f), 0.4f);
+		SetHand(P, 1, FVector(24.f, -3.f, 94.f), 0.4f);
+		P.Bend = 7.f;
+		P.HeadPitch = -22.f + 2.f * Wave01(T, 0.12, 0.f);
 		break;
 
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownIdle.cpp` (modifié)

Un nom de fonction déjà pris par un autre fichier.

```diff
--- avant
+++ apres
@@ -19,5 +19,5 @@
 
 	// Tirage 0..1 de l'etape N d'un habitant (N peut etre negatif : avant le jour 0).
-	float Roll(uint32 Seed, int64 N, uint32 K)
+	float IdleRoll(uint32 Seed, int64 N, uint32 K)
 	{
 		return ToFloat01(Hash3(Seed, (uint32)(N & 0xffffffff), K));
@@ -193,5 +193,5 @@
 		const int64 N = (int64)FMath::FloorToDouble(U);
 		const double In = (U - (double)N) * S.PeriodS;
-		auto PointOf = [&S](int64 K) { return S.Points[FMath::Min((int32)(Roll(S.Seed, K, 20u) * S.Points.Num()), S.Points.Num() - 1)]; };
+		auto PointOf = [&S](int64 K) { return S.Points[FMath::Min((int32)(IdleRoll(S.Seed, K, 20u) * S.Points.Num()), S.Points.Num() - 1)]; };
 		const FVector2D A = PointOf(N - 1);
 		const FVector2D B = PointOf(N);
@@ -206,5 +206,5 @@
 		{
 			Out.Cm = B;
-			Out.Yaw = S.bFaceCenter ? YawOf(S.Center - B) : Roll(S.Seed, N, 21u) * 360.f - 180.f;
+			Out.Yaw = S.bFaceCenter ? YawOf(S.Center - B) : IdleRoll(S.Seed, N, 21u) * 360.f - 180.f;
 		}
 		break;
@@ -255,5 +255,5 @@
 		// Face au milieu du cercle ; son regard passe d'un voisin a l'autre.
 		const int64 N = (int64)FMath::FloorToDouble(T / S.PeriodS);
-		Out.Yaw = YawOf(S.Center - Out.Cm) + (Roll(S.Seed, N, 22u) - 0.5f) * 80.f;
+		Out.Yaw = YawOf(S.Center - Out.Cm) + (IdleRoll(S.Seed, N, 22u) - 0.5f) * 80.f;
 		break;
 	}
@@ -261,5 +261,5 @@
 	{
 		const int64 N = (int64)FMath::FloorToDouble(T / S.PeriodS);
-		Out.Yaw = ToFloat01(Hash3(S.Seed, 2u, 0u)) * 360.f - 180.f + (Roll(S.Seed, N, 23u) - 0.5f) * 100.f;
+		Out.Yaw = ToFloat01(Hash3(S.Seed, 2u, 0u)) * 360.f - 180.f + (IdleRoll(S.Seed, N, 23u) - 0.5f) * 100.f;
 		break;
 	}
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownLifeSubsystem.cpp` (modifié)

Chercher la place hors du fil principal.

```diff
--- avant
+++ apres
@@ -585,4 +585,5 @@
 	Crowd->UpdateSimWorkers(SimView, *M, GameSeconds, Population.TimeScale, Viewers);
 	Crowd->UpdateInside(SimRooms, [this](int32 Id) { return GetRoom(Id); }, GetPrison(SimSiteId), SimTalks, *M, GameSeconds, Population.TimeScale, Viewers);
+	Crowd->UpdateGather(SimGathers, *M, GameSeconds, Population.TimeScale, Viewers);
 }
 
@@ -599,4 +600,5 @@
 	SimTalks.Reset();
 	SimRooms.Reset();
+	SimGathers.Reset();
 }
 
@@ -634,4 +636,48 @@
 }
 
+void UTownLifeSubsystem::CollectWet(double ExtraCm, TArray<FVector>& Out) const
+{
+	const AChunckManager* M = Manager.Get();
+	if (!M) return;
+	for (const FRiverTrace& R : M->GetGeneratedRivers())
+	{
+		for (int32 k = 0; k < R.Points.Num(); ++k)
+		{
+			const double Bed = R.WidthM.IsValidIndex(k) ? R.WidthM[k] * 50.0 : 500.0;
+			Out.Emplace(R.Points[k].X * (double)VoxelSizeCm, R.Points[k].Y * (double)VoxelSizeCm, Bed + ExtraCm);
+		}
+	}
+}
+
+EGatherSite UTownLifeSubsystem::GetGatherSite(const FVector2D& NearCm, double RadiusCm, FVector2D& OutCm)
+{
+	if (!BuiltFrom.IsValid()) return EGatherSite::Searching;
+	if (GatherPlan != BuiltFrom.Get()) { GatherPlan = BuiltFrom.Get(); GatherSites.Reset(); }
+	// Le rayon par pas de 3 m : dix personnes de plus ne deplacent pas l'assemblee.
+	const int32 Size = FMath::DivideAndRoundUp((int32)RadiusCm, 300);
+	const FIntVector Key((int32)(NearCm.X / 100.0), (int32)(NearCm.Y / 100.0), Size);
+	if (const TSharedPtr<FGatherSite, ESPMode::ThreadSafe>* Known = GatherSites.FindByPredicate([&Key](const TSharedPtr<FGatherSite, ESPMode::ThreadSafe>& X) { return X->Key == Key; }))
+	{
+		const FGatherSite& S = **Known;
+		if (!S.bDone) return EGatherSite::Searching;
+		OutCm = S.Cm;
+		return S.bFound ? EGatherSite::Found : EGatherSite::None;
+	}
+	// La recherche prend jusqu'a 15 ms dans une rue serree : hors du fil principal, comme les interieurs.
+	const TSharedPtr<FGatherSite, ESPMode::ThreadSafe> S = MakeShared<FGatherSite, ESPMode::ThreadSafe>();
+	S->Key = Key;
+	GatherSites.Add(S);
+	TArray<FVector> Wet;
+	CollectWet(200.0, Wet);
+	UE::Tasks::Launch(UE_SOURCE_LOCATION, [S, Plan = BuiltFrom, NearCm, Size, Vox = VoxelSizeCm, Wet = MoveTemp(Wet)]()
+	{
+		const double T0 = FPlatformTime::Seconds();
+		S->bFound = TownGather::FindSite(*Plan, NearCm, Size * 300.0, Vox, Wet, S->Cm);
+		UE_LOG(LogTownLife, Display, TEXT("RASSEMBLEMENTS | %s en (%.0f m, %.0f m), rayon %d m, %.2f ms hors du fil principal"), S->bFound ? TEXT("une place") : TEXT("AUCUNE place"), S->Cm.X / 100.0, S->Cm.Y / 100.0, Size * 3, (FPlatformTime::Seconds() - T0) * 1000.0);
+		S->bDone = true;
+	});
+	return EGatherSite::Searching;
+}
+
 const TownPrison::FSite& UTownLifeSubsystem::GetPrison(int32 SiteId)
 {
@@ -641,16 +687,5 @@
 		// Les rivieres : le plan des rues ne les connait pas, et le decor se posait dans l'eau.
 		TArray<FVector> Wet;
-		if (const AChunckManager* M = Manager.Get())
-		{
-			const double Half = 0.5 * FMath::Max(TownPrison::WidthCm, TownPrison::DepthCm) * UE_SQRT_2;
-			for (const FRiverTrace& R : M->GetGeneratedRivers())
-			{
-				for (int32 k = 0; k < R.Points.Num(); ++k)
-				{
-					const double Bed = R.WidthM.IsValidIndex(k) ? R.WidthM[k] * 50.0 : 500.0;
-					Wet.Emplace(R.Points[k].X * (double)VoxelSizeCm, R.Points[k].Y * (double)VoxelSizeCm, Bed + Half + 600.0);
-				}
-			}
-		}
+		CollectWet(0.5 * FMath::Max(TownPrison::WidthCm, TownPrison::DepthCm) * UE_SQRT_2 + 600.0, Wet);
 		PrisonSite = SiteId == INDEX_NONE ? TownPrison::FSite() : TownPrison::FindSite(*BuiltFrom, SiteId, VoxelSizeCm, Wet);
 		if (PrisonSite.bFound) UE_LOG(LogTownLife, Display, TEXT("INTERIEURS | decor du prevot en (%.0f m, %.0f m)"), PrisonSite.Cm.X / 100.0, PrisonSite.Cm.Y / 100.0);
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownResidentActor.cpp` (modifié)

Le coudre, ou poser ton modèle.

```diff
--- avant
+++ apres
@@ -103,4 +103,5 @@
 {
 	ResidentIndex = INDEX_NONE;
+	SetEmblem(FString(), nullptr, nullptr);
 	SetActorHiddenInGame(true);
 	Body->SetComponentTickEnabled(false);
@@ -202,4 +203,39 @@
 }
 
+void ATownResidentActor::SetEmblem(const FString& Shape, UMaterialInterface* Look, UStaticMesh* Mesh)
+{
+	// Des formes simples, plates, cousues sur la poitrine. X : l'os (vers le haut), Y : devant, Z : le cote.
+	struct FPart { bool bRound; FVector At, Size; float Roll; };
+	TArray<FPart, TInlineAllocator<2>> Parts;
+	if (Mesh) { Parts.Add({ false, FVector(9.0, 12.0, 0.0), FVector(100.0), 0.f }); }
+	else if (Shape == TEXT("Disc")) { Parts.Add({ true, FVector(9.0, 13.0, 0.0), FVector(12.0, 12.0, 2.0), 0.f }); }
+	else if (Shape == TEXT("Ring")) { Parts.Add({ true, FVector(9.0, 13.0, 0.0), FVector(14.0, 14.0, 2.0), 0.f }); Parts.Add({ true, FVector(9.0, 14.2, 0.0), FVector(8.0, 8.0, 1.6), 0.f }); }
+	else if (Shape == TEXT("Bar")) { Parts.Add({ false, FVector(9.0, 13.0, 0.0), FVector(16.0, 2.0, 4.5), 0.f }); }
+	else if (Shape == TEXT("Square")) { Parts.Add({ false, FVector(9.0, 13.0, 0.0), FVector(11.0, 2.0, 11.0), 0.f }); }
+	else if (Shape == TEXT("Diamond")) { Parts.Add({ false, FVector(9.0, 13.0, 0.0), FVector(10.0, 2.0, 10.0), 45.f }); }
+	else if (Shape == TEXT("Wave")) { Parts.Add({ false, FVector(12.0, 13.0, -1.5), FVector(3.0, 2.0, 13.0), 0.f }); Parts.Add({ false, FVector(6.5, 13.0, 1.5), FVector(3.0, 2.0, 13.0), 0.f }); }
+	static const FName Bone(TEXT("spine_03"));
+	for (int32 k = 0; k < 2; ++k)
+	{
+		const bool bOn = Parts.IsValidIndex(k) && Body->GetBoneIndex(Bone) != INDEX_NONE;
+		if (bOn && !Emblem[k])
+		{
+			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
+			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
+			C->SetCastShadow(false);
+			C->SetupAttachment(Body, Bone);
+			C->RegisterComponent();
+			Emblem[k] = C;
+		}
+		if (!Emblem[k]) continue;
+		Emblem[k]->SetVisibility(bOn);
+		if (!bOn) continue;
+		Emblem[k]->SetStaticMesh(Mesh ? Mesh : Parts[k].bRound ? PropLook.Cylinder : PropLook.Cube);
+		if (!Mesh) Emblem[k]->SetMaterial(0, k == 1 && Shape == TEXT("Ring") ? PropLook.Cloth : Look);
+		const FQuat Turn = Parts[k].bRound ? FRotator(0.f, 0.f, 90.f).Quaternion() : FRotator(Parts[k].Roll, 0.f, 0.f).Quaternion();
+		Emblem[k]->SetRelativeTransform(FTransform(Turn, Parts[k].At, Parts[k].Size / 100.0));
+	}
+}
+
 void ATownResidentActor::UpdateProp()
 {
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownCrowd.h` (modifié)

Les données du dessin des scènes.

```diff
--- avant
+++ apres
@@ -11,4 +11,6 @@
 class AChunckManager;
 struct FSimFieldView;
+struct FTownGatherView;
+class UPointLightComponent;
 struct FSimTalkView;
 class UInstancedStaticMeshComponent;
@@ -67,5 +69,5 @@
 	int32 Indoors = 0;           // caches derriere une porte par une reaction
 	int32 Sheltered = 0, Fled = 0, Alerted = 0;   // depuis le debut : abrites de la pluie, en fuite, gardes en alerte
-	int32 Gestures[24] = {};     // personnages animes par geste (indice : ETownGesture)
+	int32 Gestures[(int32)ETownGesture::Count] = {};     // personnages animes par geste (indice : ETownGesture)
 	int32 Looking = 0;           // parmi eux : regardent quelqu'un
 	int32 Waved = 0;             // saluts au joueur, depuis le debut
@@ -115,4 +117,9 @@
 		const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm);
 	void ReleaseInside();
+	// PNJ, phase 11E (TownCrowdGather.cpp) : ceremonies, assemblees et fetes, dehors.
+	void UpdateGather(const TArray<FTownGatherView>& Views, const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm);
+	void ReleaseGather();
+	FString DescribeGather() const;
+	void ResetGatherWorst() { GatherStats.WorstMs = 0.0; }
 	virtual void ShowWound(uint32 Npc, uint8 Part, uint8 Severity, uint8 Weapon) override;
 	FString DescribeInside() const;
@@ -266,4 +273,25 @@
 	double InsideLastReal = 0.0;
 	void EnsureFurniture();
+	// Phase 11E : dans un rassemblement.
+	struct FGatherBody { ATownResidentActor* Actor = nullptr; FVector2D Cm = FVector2D::ZeroVector, Away = FVector2D::ZeroVector; float Yaw = 0.f; double LeaveAt = 0.0; uint8 Cloth = 0, Badge = 0; };
+	struct FGatherStats { int32 Scenes = 0, People = 0, Simple = 0, Hands = 0; double AvgMs = 0.0, WorstMs = 0.0, BodiesMs = 0.0, CrowdMs = 0.0, PropsMs = 0.0, OneMs = 0.0; int32 WorstFresh = 0, WorstChanged = 0; };
+	TMap<uint32, FGatherBody> GatherBodies;
+	UPROPERTY() TMap<uint32, TObjectPtr<ATownResidentActor>> GatherActors;   // les memes, gardes en vie
+	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> GatherProps;
+	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> GatherCrowd;   // une par tenue
+	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> GatherHeads;
+	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> GatherArms;
+	UPROPERTY() TObjectPtr<UPointLightComponent> GatherFire;
+	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GatherBanner;
+	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> OutfitCloths;
+	TSet<uint32> GatherKnown;
+	TMap<uint32, FVector> GatherLeads;                                  // celui qui parle a tous : haut de la tete
+	FGatherStats GatherStats;
+	bool bGatherWarm = false;
+	uint32 GatherPropKey = 0, GatherCrowdKey = 0;
+	double GatherLastReal = 0.0, GatherNextCrowd = 0.0;
+	void EnsureGather();
+	UMaterialInstanceDynamic* OutfitFor(int32 Outfit);
+	void Dress(ATownResidentActor& Actor, uint32 Look, float HeightCm, uint8 Cloth, uint8 Badge);
 	void GiveBack(ATownResidentActor* Actor);                           // rendu a la reserve de son sexe
 	bool bCharactersLoaded = false;
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownGather.h` (nouveau fichier)

Où se tient chacun, et les objets posés autour.

```diff
--- avant
+++ apres
@@ -0,0 +1,60 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Sim/SimGather.h"
+
+struct FSettlementPlan;
+
+// =====================================================================
+//  PNJ, phase 11E : ou se tient chacun, dehors, dans une ceremonie, une assemblee ou une fete.
+//
+//  Le serveur choisit l'endroit et donne a chacun une place (Slot) qu'il garde tant qu'il fait la meme chose. Ces fonctions
+//  sont pures : la meme place donne le meme point sur toutes les machines. Rien n'est ecrit dans les voxels.
+// =====================================================================
+enum class EGatherSite : uint8 { Searching = 0, Found, None };   // la recherche d'un endroit tourne hors du fil principal
+enum class EGatherSeat : uint8 { Crowd = 0, Lead, Dance, Contest, Count };
+
+struct FTownGatherSpot
+{
+	FVector2D Cm = FVector2D::ZeroVector;    // autour du centre du rassemblement
+	float Yaw = 0.f;
+	float SpeedCmS = 0.f;                    // les danseurs tournent
+	bool  bSit = false;
+	bool  bTable = false;                    // une table devant lui (une pour deux)
+};
+
+struct FTownGatherPerson : FSimGatherPerson { uint16 Slot = 0; };
+struct FTownGatherView
+{
+	EGatherKind Kind = EGatherKind::None;
+	uint8  Sub = 0, Power = 0, Contest = 0;  // Contest : EContest, si l'on se mesure en ce moment
+	bool   bMourn = false, bVoted = false;
+	uint16 Yes = 0, No = 0;
+	int32  Total = 0;
+	FVector2D CenterCm = FVector2D::ZeroVector;
+	TArray<FTownGatherPerson> People;
+};
+
+namespace TownGather
+{
+	constexpr double FirstRingCm = 400.0;    // [D] cercle de l'assemblee : 4 m, une personne tous les 90 cm
+	constexpr double SpacingCm = 90.0;
+	constexpr double ShowCm = 9000.0;
+	constexpr double SendCm = 12000.0;       // au-dela, le serveur n'envoie rien
+	constexpr int32  MaxPeople = 40;         // personnages animes ; les autres sont des silhouettes
+
+	VOXELTOWNLIFEMODULE_API EGatherSeat SeatOf(EGatherPose Pose);
+	/** Le rang d'une place dans des arcs de plus en plus larges : rayon et angle. */
+	VOXELTOWNLIFEMODULE_API void RingSlot(int32 Slot, double R0, double StepCm, double Spacing, double ArcRad, double& OutR, double& OutAngle);
+	VOXELTOWNLIFEMODULE_API FTownGatherSpot Spot(EGatherKind Kind, bool bMourn, EGatherSeat Seat, int32 Slot, double RealSeconds);
+	VOXELTOWNLIFEMODULE_API double RadiusFor(EGatherKind Kind, bool bMourn, int32 People);
+	/** Un endroit degage pres de ce batiment : le premier assez libre, sinon le plus libre. Lecture seule du plan.
+	 *  WetCm : X, Y, demi-largeur des rivieres. Faux : rien a moins de 90 m. */
+	VOXELTOWNLIFEMODULE_API bool FindSite(const FSettlementPlan& Plan, const FVector2D& NearCm, double RadiusCm, int32 VoxCm, TConstArrayView<FVector> WetCm, FVector2D& OutCm);
+
+	/** Les objets poses autour : boites et cylindres. Look : 0 bois, 1 fer, 2 paille, 3 pierre, 4 bois rond, 5 banniere, 6 flamme. */
+	struct FPiece { FVector Center, Size; float Yaw; uint8 Look; };
+	VOXELTOWNLIFEMODULE_API void Pieces(EGatherKind Kind, bool bMourn, double RadiusCm, TArray<FPiece>& Out);
+	/** Le decor du lieu sacre, a une place libre : mannequin, etagere et lampe, ou bassin et coquillages. Rank change l'objet. */
+	VOXELTOWNLIFEMODULE_API void ChurchPieces(EPowerSource Power, int32 Rank, TArray<FPiece>& Out);
+}
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownGesture.h` (modifié)

Huit gestes de plus.

```diff
--- avant
+++ apres
@@ -41,4 +41,14 @@
 	Slump,       // assis, abattu
 	Pilloried,   // debout, les mains a hauteur du cou, tete basse
+	// Phase 11E, dans un rassemblement :
+	Preach,      // parle a une foule : un bras se leve, l'autre s'ouvre
+	PrayKi,      // le ki : bien campe, les mains devant le ventre, un souffle lent
+	PrayMana,    // le mana : les mains ouvertes devant soi, comme un livre
+	PrayFruit,   // les fruits : la main sur la poitrine, le regard au loin
+	HandUp,      // il vote oui
+	Dance,
+	Spar,        // un concours a mains nues : garde haute, coups retenus
+	Mourn,       // les mains jointes, la tete basse
+	Count
 };
 
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownInterior.h` (modifié)

Le décor d'une pièce.

```diff
--- avant
+++ apres
@@ -35,4 +35,5 @@
 	uint8 Kind = 0;
 	uint8 Type = 0;                     // EBuildingType : quels meubles
+	uint8 Decor = 0;                    // EPowerSource : le decor du lieu sacre (phase 11E). 0 : aucun
 	TArray<FSimInsideView> People;
 };
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownLifeSubsystem.h` (modifié)

Demander une place, recevoir les scènes.

```diff
--- avant
+++ apres
@@ -6,4 +6,5 @@
 #include "Sim/SimFieldView.h"
 #include "Sim/SimTalkView.h"
+#include "TownLife/TownGather.h"
 #include "TownLife/TownInterior.h"
 #include "TownLifeSubsystem.generated.h"
@@ -98,4 +99,9 @@
 	const FTownRoom* GetRoom(int32 BuildingId);
 	const TownPrison::FSite& GetPrison(int32 SiteId);
+	// Phase 11E : les rassemblements proches de CE joueur (ANpcGatherActor).
+	void SetSimGathers(const TArray<FTownGatherView>& Views) { SimGathers = Views; }
+	const TArray<FTownGatherView>& GetSimGathers() const { return SimGathers; }
+	// Serveur : ou se rassembler pres de ce batiment. Garde en memoire : le meme endroit a chaque fois. Searching : redemander un peu plus tard.
+	EGatherSite GetGatherSite(const FVector2D& NearCm, double RadiusCm, FVector2D& OutCm);
 	const FSimFieldView& GetSimView() const { return SimView; }
 
@@ -143,4 +149,9 @@
 	int32 SimSiteId = INDEX_NONE;
 	TArray<FTownRoomView> SimRooms;
+	TArray<FTownGatherView> SimGathers;
+	struct FGatherSite { FIntVector Key; bool bFound = false; FVector2D Cm = FVector2D::ZeroVector; TAtomic<bool> bDone{ false }; };
+	TArray<TSharedPtr<FGatherSite, ESPMode::ThreadSafe>> GatherSites;
+	const FSettlementPlan* GatherPlan = nullptr;
+	void CollectWet(double ExtraCm, TArray<FVector>& Out) const;
 	struct FRoomJob { FTownRoom Room; double Ms = 0.0; TAtomic<bool> bDone{ false }; };
 	TSharedPtr<FRoomJob, ESPMode::ThreadSafe> RoomJob;
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownResidentActor.h` (modifié)

L'emblème sur la poitrine.

```diff
--- avant
+++ apres
@@ -63,4 +63,6 @@
 	// Phase 9D : un bandage par partie du corps blessee (2 bits par EFightPart). 0 : aucun.
 	void SetWounds(uint8 Wounds);
+	// Phase 11E : l'embleme sur la poitrine. Shape vide et Mesh nul : aucun. Mesh : le modele de l'utilisateur.
+	void SetEmblem(const FString& Shape, UMaterialInterface* Look, UStaticMesh* Mesh);
 
 private:
@@ -71,4 +73,5 @@
 	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bandages[4];
 	uint8 WoundsShown = 0;
+	UPROPERTY() TObjectPtr<UStaticMeshComponent> Emblem[2];
 
 	enum class EGait : uint8 { Idle, Walk, Run };   // dans l'ordre des animations de UTownAnimInstance
```
