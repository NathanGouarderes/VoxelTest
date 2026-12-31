#include "Player/NpcTrade.h"
#include "ChunckManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Net/UnrealNetwork.h"
#include "NpcFieldViewActor.h"
#include "NpcInside.h"
#include "NpcLandSubsystem.h"
#include "NpcMarketActor.h"
#include "Settlement/FSettlementPlan.h"
#include "Sim/SimCraft.h"
#include "Sim/SimMarket.h"
#include "Sim/SimOrder.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimPlayerCrime.h"
#include "Sim/SimPlayerShop.h"
#include "Sim/SimTalk.h"
#include "Sim/SimTenure.h"
#include "Sim/SimWorld.h"
#include "Talk/LlamaServer.h"
#include "Talk/TalkScene.h"
#include "VoxelAIModule.h"

DEFINE_LOG_CATEGORY_STATIC(LogNpcTrade, Log, All);

// La fenetre du joueur et les commandes d'essai sont dans NpcTradeWindow.cpp.
namespace
{
	// Noms prefixes "Ntd" : uniques dans le build unity.
	constexpr double NtdReachCm = 350.0;                     // d'un etal, ou d'une personne
	constexpr double NtdLeaveCm = 250.0;                     // en plus : on peut faire un pas sans fermer la fenetre
	constexpr double NtdIdleSeconds = 60.0;                  // un client qui ne dit plus rien laisse sa place
	constexpr double NtdReadSeconds = 3.0;                   // au-dela, les boutons suffisent
	constexpr int32  NtdHoleSteps = 10;                      // un batiment : mille morceaux

	FVector NtdPawnCm(const ANpcTradeActor& Desk)
	{
		const APlayerController* PC = Cast<APlayerController>(Desk.GetOwner());
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		return Pawn ? Pawn->GetActorLocation() : FVector(1e12);
	}
	FVector2D NtdPlaceCm(const FSimLocation& L) { return FVector2D(L.PositionMeters.X * 100.0 + 50.0, L.PositionMeters.Y * 100.0 + 50.0); }
	FString NtdName(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		if (!R || R->Identity.Kind != ENpcKind::Npc) { return TEXT("quelqu'un"); }
		FTalkName N;
		N.Id = Id.Value;
		N.First = R->Identity.FirstNameIndex;
		N.Family = R->Identity.FamilyNameIndex;
		N.bFemale = R->Identity.Sex == ENpcSex::Female;
		return TalkText::FullName(N);
	}
	FString NtdGood(const FSimWorld& World, FName Good)
	{
		const FGoodIndex G = World.Catalog.IsValid() ? World.Catalog->FindGood(Good) : FGoodIndex();
		return G.IsValid() ? World.Catalog->Good(G).DisplayName : Good.ToString();
	}
	// Quelqu'un tient-il la boutique en ce moment ? Eveille, et sur place.
	bool NtdKept(const FSimWorld& World, FLocationId Place)
	{
		if (Place == World.Eco.Hall) { const int64 H = World.Now % SimTime::Day / 3600; return H >= 7 && H < 19; }
		for (const FNpcRecord& R : World.Population)
		{
			const FNpcActivity& A = R.State.Activity;
			if (A.Location == Place && A.Arrive <= World.Now && A.Type != ENpcActivity::Sleep && IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 12 && (R.State.Home == Place || FindWorkplaceOf(World, R) == Place)) { return true; }
		}
		return false;
	}
	FNpcId NtdWorker(const FSimWorld& World, FLocationId Place)
	{
		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16 && FindWorkplaceOf(World, R) == Place) { return R.Identity.Id; } }
		return FNpcId();
	}
	void NtdLine(FString& Text, const FString& Line) { Text += (Text.IsEmpty() ? TEXT("") : TEXT("\n")) + Line; }
}

// =====================================================================
//  Le guichet
// =====================================================================
ANpcTradeActor::ANpcTradeActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	SetNetUpdateFrequency(4.f);
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

bool ANpcTradeActor::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const { return RealViewer && RealViewer == GetOwner(); }

void ANpcTradeActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANpcTradeActor, Near);
	DOREPLIFETIME(ANpcTradeActor, Reminder);
	DOREPLIFETIME(ANpcTradeActor, Money);
}

bool ANpcTradeActor::MayAsk()
{
	const double Now = FPlatformTime::Seconds();
	if (Now - LastAsk < 0.3) { return false; }
	LastAsk = LastUse = Now;
	return true;
}

void ANpcTradeActor::ServerOpen_Implementation() { if (UNpcTradeSubsystem* S = MayAsk() ? UNpcTradeSubsystem::Get(GetWorld()) : nullptr) { S->Open(*this); } }
void ANpcTradeActor::ServerClose_Implementation() { Place = FLocationId(); bPending = false; }
void ANpcTradeActor::ServerAct_Implementation(uint8 InAct, FName Good, int32 Quantity, int64 Price, bool bSell)
{
	UNpcTradeSubsystem* S = MayAsk() && InAct < (uint8)ETradeAct::Count ? UNpcTradeSubsystem::Get(GetWorld()) : nullptr;
	if (!S) { return; }
	FTradeOffer O;
	O.Act = (ETradeAct)InAct;
	O.Good = Good;
	O.Quantity = Quantity;
	O.Price = Price;
	O.bSell = bSell;
	S->Act(*this, O);
}
void ANpcTradeActor::ServerSay_Implementation(const FString& Text, FName Current, bool bSelling)
{
	if (Text.Len() > 4 * TradeWords::MaxChars) { return; }   // pas un joueur : une fenetre n'en laisse passer que deux cents
	if (UNpcTradeSubsystem* S = MayAsk() ? UNpcTradeSubsystem::Get(GetWorld()) : nullptr) { S->Say(*this, Text.Left(TradeWords::MaxChars), Current, bSelling); }
}
void ANpcTradeActor::ServerConfirm_Implementation()
{
	UNpcTradeSubsystem* S = MayAsk() && bPending ? UNpcTradeSubsystem::Get(GetWorld()) : nullptr;
	if (S) { bPending = false; S->Act(*this, Pending); }
}
void ANpcTradeActor::ServerWish_Implementation(ENpcTradeWish What, FName Good, int32 Quantity, int64 Price)
{
	if (UNpcTradeSubsystem* S = MayAsk() && What < ENpcTradeWish::Count ? UNpcTradeSubsystem::Get(GetWorld()) : nullptr) { S->Wish(*this, What, Good, Quantity, Price); }
}

void ANpcTradeActor::ClientShelf_Implementation(const FString& Title, const TArray<FNpcShelfRow>& Rows, uint8 Shop, int32 Day)
{
	UNpcTradeSubsystem* S = UNpcTradeSubsystem::Get(GetWorld());
	if (!S) { return; }
	S->Screen.bOpen = true;
	S->Screen.Title = Title;
	S->Screen.Rows = Rows;
	S->Screen.Shop = Shop;
	S->Screen.Day = Day;
	++S->Screen.Version;
	for (const FNpcShelfRow& R : Rows)
	{
		if (R.bMine || R.Price <= 0) { continue; }
		UNpcTradeSubsystem::FSeenPrice* P = S->Notebook.FindByPredicate([&](const UNpcTradeSubsystem::FSeenPrice& X) { return X.Where == Title && X.Good == R.Text; });
		if (!P) { P = &S->Notebook.AddDefaulted_GetRef(); P->Where = Title; P->Good = R.Text; }
		P->Price = R.Price;
		P->Day = Day;
	}
	if (S->Notebook.Num() > 200)
	{
		S->Notebook.StableSort([](const UNpcTradeSubsystem::FSeenPrice& X, const UNpcTradeSubsystem::FSeenPrice& Y) { return X.Day > Y.Day; });
		S->Notebook.SetNum(200);
	}
}
void ANpcTradeActor::ClientSaid_Implementation(const FString& Text)
{
	if (UNpcTradeSubsystem* S = UNpcTradeSubsystem::Get(GetWorld())) { S->Screen.Said = Text; S->Screen.SaidUntil = FPlatformTime::Seconds() + 8.0; S->Screen.Understood.Reset(); }
}
void ANpcTradeActor::ClientUnderstood_Implementation(const FString& Text) { if (UNpcTradeSubsystem* S = UNpcTradeSubsystem::Get(GetWorld())) { S->Screen.Understood = Text; } }
void ANpcTradeActor::ClientClosed_Implementation(const FString& Why) { ClientSaid_Implementation(Why); if (UNpcTradeSubsystem* S = UNpcTradeSubsystem::Get(GetWorld())) { S->CloseWindow(); } }

// =====================================================================
//  Serveur
// =====================================================================
UNpcTradeSubsystem* UNpcTradeSubsystem::Get(const UWorld* World) { return World ? World->GetSubsystem<UNpcTradeSubsystem>() : nullptr; }
bool UNpcTradeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
TStatId UNpcTradeSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcTradeSubsystem, STATGROUP_Tickables); }

ANpcTradeActor* UNpcTradeSubsystem::FindDesk(const APlayerController* PC) const
{
	for (const TWeakObjectPtr<ANpcTradeActor>& D : Desks) { if (D.IsValid() && D->GetOwner() == PC) { return D.Get(); } }
	return nullptr;
}

bool UNpcTradeSubsystem::IsNear(const ANpcTradeActor& Desk, FLocationId Place, double Extra) const
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	const FSimLocation* L = V ? FindLocation(*V, Place) : nullptr;
	const AChunckManager* M = Land ? Land->GetManager() : nullptr;
	if (!L) { return false; }
	const FVector P = NtdPawnCm(Desk);
	if (Market.IsValid())
	{
		for (const FNpcStallRep& S : Market->GetStalls()) { if (S.Place == Place.Value && FVector::Dist(FVector(S.Cm), P) <= NtdReachCm + Extra) { return true; } }
	}
	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
	const int32 At = M && M->SettlementPlan.IsValid() && Inside ? M->SettlementPlan->FindBuildingIndex(Inside->BuildingOf(Place)) : INDEX_NONE;
	if (At == INDEX_NONE) { return FVector2D::Distance(NtdPlaceCm(*L), FVector2D(P)) <= NtdReachCm + Extra; }
	// Dans le batiment, ou devant sa porte.
	const FBuildingDesc& B = M->SettlementPlan->Buildings[At];
	const double Vox = FMath::Max((double)M->VoxelSize, 1.0);
	const FVector2D D = (FVector2D(P) - FVector2D(BuildingCenterXY(B)) * Vox).GetRotated(-B.Yaw * 360.0 / 4096.0);
	return FMath::Abs(D.X) <= 0.5 * B.SizeXY.X * Vox + 150.0 + Extra && FMath::Abs(D.Y) <= 0.5 * B.SizeXY.Y * Vox + 150.0 + Extra && FMath::Abs(P.Z - B.BaseZ * Vox) < 1200.0;
}

FLocationId UNpcTradeSubsystem::SellerNear(const ANpcTradeActor& Desk) const
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	FLocationId Best;
	if (!V) { return Best; }
	const FVector P = NtdPawnCm(Desk);
	if (const uint32 Stall = Market.IsValid() ? Market->StallNear(P, NtdReachCm) : 0) { Best.Value = Stall; return Best; }
	double Nearest = TNumericLimits<double>::Max();
	for (const FSimLocation& L : V->Locations)
	{
		if (L.Kind != ELocationKind::House && L.Kind != ELocationKind::Workplace) { continue; }
		const double D = FVector2D::Distance(NtdPlaceCm(L), FVector2D(P));
		if (D < Nearest && D < 3000.0 && IsNear(Desk, L.Id, 0.0) && NtdKept(*V, L.Id)) { Nearest = D; Best = L.Id; }
	}
	return Best;
}

FString UNpcTradeSubsystem::PlaceName(FLocationId Place) const
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	const FSimLocation* L = V ? FindLocation(*V, Place) : nullptr;
	if (!L) { return FString(); }
	if (Place == V->Eco.Hall) { return TEXT("l'intendant de la halle"); }
	if (L->Kind == ELocationKind::House) { return NtdName(*V, HouseholdHead(*V, Place)); }
	const FNpcId Worker = NtdWorker(*V, Place);
	return Worker.IsValid() ? NtdName(*V, Worker) + TEXT(" (atelier)") : FString(TEXT("un atelier vide"));
}

void UNpcTradeSubsystem::GoodsHere(const ANpcTradeActor& Desk, TArray<FTradeGoodName>& Out) const
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	Out.Reset();
	if (!V) { return; }
	auto Add = [&](FName Good) { if (!Out.ContainsByPredicate([Good](const FTradeGoodName& X) { return X.Good == Good; })) { Out.Add({ Good, NtdGood(*V, Good) }); } };
	TArray<FTradeShelf> Shelf;
	PlayerSees(*V, Desk.Place, Shelf);
	for (const FTradeShelf& S : Shelf) { Add(S.Good); }
	for (const FSimPlayerGood& G : V->PlayerGoods) { if (G.Player == Desk.Player) { Add(G.Good); } }
	// Un artisan peut faire ce qu'il n'a plus en rayon.
	const FSimLocation* L = FindLocation(*V, Desk.Place);
	const FSimJobDef* Job = L && L->Kind == ELocationKind::Workplace && L->Job.IsValid() ? FindJob(*V, L->Job) : nullptr;
	if (!Job || !Job->CatalogJobIndex.IsValid()) { return; }
	for (const FRecipeIndex RI : V->Catalog->Job(Job->CatalogJobIndex).Recipes) { for (const FSimQuantity& Q : V->Catalog->Recipe(RI).Outputs) { Add(V->Catalog->Good(Q.Good).Id); } }
}

void UNpcTradeSubsystem::SendShelf(ANpcTradeActor& Desk)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	if (!V || !Desk.Place.IsValid()) { return; }
	TArray<FTradeShelf> Shelf;
	PlayerSees(*V, Desk.Place, Shelf);
	TArray<FTradeGoodName> Known;
	GoodsHere(Desk, Known);
	TArray<FNpcShelfRow> Rows;
	for (const FTradeGoodName& G : Known)
	{
		const FTradeShelf* S = Shelf.FindByPredicate([&G](const FTradeShelf& X) { return X.Good == G.Good; });
		const int32 Mine = CountPlayerGood(*V, Desk.Player, G.Good);
		auto Row = [&](int32 Quantity, int64 Price, bool bMine)
		{
			FNpcShelfRow& R = Rows.AddDefaulted_GetRef();
			R.Good = G.Good;
			R.Text = G.Text;
			R.Quantity = Quantity;
			R.Price = (int32)FMath::Min<int64>(Price, MAX_int32);
			R.bMine = bMine;
		};
		if (S || Mine == 0) { Row(S ? S->Quantity : 0, S ? S->Price : 0, false); }
		if (Mine > 0) { Row(Mine, 0, true); }
	}
	const FSimPlayerShop* Own = FindPlayerShop(*V, Desk.Place);
	const uint8 Shop = Own ? (Own->Player == Desk.Player ? 2 : 0) : PlayerShopPrice(*V, Desk.Place) > 0 ? 1 : 0;
	Desk.ClientShelf(PlaceName(Desk.Place), Rows, Shop, (int32)(V->Now / SimTime::Day));
}

void UNpcTradeSubsystem::Open(ANpcTradeActor& Desk)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	const FLocationId Where = V && Desk.Player.IsValid() ? SellerNear(Desk) : FLocationId();
	if (!Where.IsValid()) { Desk.ClientClosed(TEXT("Il n'y a personne à qui parler affaires.")); return; }
	// Un client a la fois.
	const double Now = FPlatformTime::Seconds();
	for (const TWeakObjectPtr<ANpcTradeActor>& D : Desks)
	{
		if (!D.IsValid() || D.Get() == &Desk || D->Place != Where) { continue; }
		if (Now - D->LastUse < NtdIdleSeconds) { Desk.ClientClosed(TEXT("Il s'occupe de quelqu'un d'autre. Attends ton tour.")); return; }
		Close(*D, TEXT("Le vendeur passe au client suivant."));
	}
	Desk.Place = Where;
	Desk.bPending = false;
	const int32 Got = PlayerFetchesOrders(*V, Desk.Player, Where);
	if (Got > 0) { Land->NoteVillageChanged(); }
	Desk.ClientSaid(Got > 0 ? FString::Printf(TEXT("« Voilà ta commande. » (objets : %d)"), Got) : FString(TEXT("« Bonjour. »")));
	SendShelf(Desk);
}

void UNpcTradeSubsystem::Close(ANpcTradeActor& Desk, const FString& Why)
{
	Desk.Place = FLocationId();
	Desk.bPending = false;
	Desk.ClientClosed(Why);
}

void UNpcTradeSubsystem::Act(ANpcTradeActor& Desk, FTradeOffer Offer)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	if (!V || !Desk.Place.IsValid() || !Desk.Player.IsValid()) { return; }
	if (!IsNear(Desk, Desk.Place, NtdLeaveCm)) { Close(Desk, TEXT("Tu es trop loin.")); return; }
	Offer.bRude = Desk.bRude;
	Desk.bRude = false;
	Desk.bPending = false;
	const FTradeAnswer A = PlayerTrade(*V, Desk.Player, Desk.Place, Offer);
	if (A.Reply == ETradeReply::Deal || A.Reply == ETradeReply::Ordered) { Land->NoteVillageChanged(); NextMarket = 0.0; }   // l'etal se vide tout de suite
	UE_LOG(LogNpcTrade, Verbose, TEXT("Joueur %u, lieu %u : acte %d, %d %s pour %lld -> reponse %d, %lld"), Desk.Player.Value, Desk.Place.Value, (int32)Offer.Act, Offer.Quantity, *Offer.Good.ToString(), (long long)Offer.Price, (int32)A.Reply, (long long)A.Price);
	const FString Said = TradeWords::Say(A, NtdGood(*V, Offer.Good), Offer.bSell);
	if (A.Reply == ETradeReply::Bye) { Close(Desk, Said); return; }
	Desk.ClientSaid(Said);
	SendShelf(Desk);
}

void UNpcTradeSubsystem::Heard(ANpcTradeActor& Desk, const FTradeHeard& H)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	if (!V) { return; }
	Desk.bRude |= H.Offer.bRude;
	if (!H.bUnderstood) { Desk.ClientSaid(TEXT("« Que veux-tu dire ? » (Tu peux aussi te servir des boutons.)")); return; }
	Desk.Pending = H.Offer;
	Desk.bPending = true;
	Desk.ClientUnderstood(TradeWords::Understood(H.Offer, NtdGood(*V, H.Offer.Good)));
}

void UNpcTradeSubsystem::Say(ANpcTradeActor& Desk, const FString& Text, FName Current, bool bSelling)
{
	if (!Desk.Place.IsValid() || Text.TrimStartAndEnd().IsEmpty()) { return; }
	const uint32 Serial = ++Desk.SaySerial;
	Desk.bPending = false;
	Desk.bRude |= TradeWords::IsRude(Text);
	TArray<FTradeGoodName> Goods;
	GoodsHere(Desk, Goods);
	if (!Goods.ContainsByPredicate([Current](const FTradeGoodName& G) { return G.Good == Current; })) { Current = FName(); }
	const FTradeHeard Quick = TradeWords::Read(Text, Goods, bSelling, Current);
	if (Quick.bUnderstood) { Heard(Desk, Quick); return; }
	// Les regles n'ont pas compris : le modele du SERVEUR essaie, trois secondes au plus. Jamais celui du client.
	if (!Reader.IsValid()) { Reader = FLlamaServer::Shared(); }
	if (!Reader->IsReady()) { Heard(Desk, Quick); return; }
	const TWeakObjectPtr<UNpcTradeSubsystem> Weak = this;
	const TWeakObjectPtr<ANpcTradeActor> WeakDesk = &Desk;
	Reader->Send(TradeWords::BuildRequest(Text, Goods, Reader->ModelName()), NtdReadSeconds, [Weak, WeakDesk, Serial, Goods](bool bOk, const FString& Answer)
	{
		if (!Weak.IsValid() || !WeakDesk.IsValid() || WeakDesk->SaySerial != Serial || !WeakDesk->Place.IsValid()) { return; }
		Weak->Heard(*WeakDesk, bOk ? TradeWords::ReadModel(Answer, Goods) : FTradeHeard());
	});
}

void UNpcTradeSubsystem::Wish(ANpcTradeActor& Desk, ENpcTradeWish What, FName Good, int32 Quantity, int64 Price)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	if (!V || !Desk.Place.IsValid() || !Desk.Player.IsValid()) { return; }
	if (!IsNear(Desk, Desk.Place, NtdLeaveCm)) { Close(Desk, TEXT("Tu es trop loin.")); return; }
	const FNpcId Me = Desk.Player;
	const FLocationId Where = Desk.Place;
	const FSimLocation* L = FindLocation(*V, Where);
	const FNpcId Head = L && L->Kind == ELocationKind::House ? HouseholdHead(*V, Where) : FNpcId();
	const int32 Sum = (int32)FMath::Clamp<int64>(Price, 0, 1000000000);
	FString Said;
	switch (What)
	{
	case ENpcTradeWish::Carry:
		Said = TEXT("« Je n'ai rien à te faire porter. »");
		if (PlayerTakesTask(*V, Me, Where))
		{
			const FSimPlayerTask T = *FindPlayerTask(*V, Me);
			Said = FString::Printf(TEXT("« Va chercher %d kg de %s chez %s et rapporte-les ici. %d deniers. »"), T.Kg, *NtdGood(*V, T.Good), *PlaceName(T.From), T.Pay);
		}
		break;
	case ENpcTradeWish::Lend:
		Said = Head.IsValid() && PlayerLends(*V, Me, Head, Sum) ? FString::Printf(TEXT("« Merci. Je te rendrai %d deniers. »"), Sum) : FString(TEXT("« Non, merci. Je n'en ai pas besoin, ou c'est trop pour moi. »"));
		break;
	case ENpcTradeWish::Borrow:
		Said = Head.IsValid() && PlayerBorrows(*V, Me, Head, Sum) ? FString::Printf(TEXT("« Voilà %d deniers. Tu as %d jours pour me les rendre. »"), Sum, V->PlayerTrade.LoanDays) : FString(TEXT("« Je ne te connais pas assez pour te prêter cela. »"));
		break;
	case ENpcTradeWish::Repay:
	{
		const int32 Paid = Head.IsValid() ? PlayerRepays(*V, Me, Head) : 0;
		Said = Paid > 0 ? FString::Printf(TEXT("« %d deniers. C'est bien. »"), Paid) : FString(TEXT("« Tu ne me dois rien. »"));
		break;
	}
	case ENpcTradeWish::BuyShop:
	{
		const int64 Cost = PlayerShopPrice(*V, Where);
		if (Cost > 0 && Price < Cost) { Said = FString::Printf(TEXT("Le seigneur en veut %lld deniers, avec le stock et la caisse. Mets ce prix pour dire oui."), (long long)Cost); break; }
		static const TCHAR* Why[] = { TEXT("L'atelier est à toi."), TEXT("Ce lieu n'est pas à vendre."), TEXT("Il est déjà pris."), TEXT("Un hors-la-loi n'achète pas d'atelier."), TEXT("Le seigneur refuse."), TEXT("Tu n'as pas assez d'argent.") };
		static_assert(UE_ARRAY_COUNT(Why) == (int32)EShopAnswer::Count);
		Said = Why[(int32)PlayerBuysShop(*V, Me, Where)];
		break;
	}
	case ENpcTradeWish::ShopOrders:
	{
		const int32 Rate = Sum > 0 ? Sum : 1000;
		Said = PlayerShopOrders(*V, Me, Where, Good, Quantity, 0, Rate) ? FString::Printf(TEXT("« Entendu : %s, jusqu'à %d en rayon, à %d pour cent du prix. »"), *NtdGood(*V, Good), Quantity, Rate / 10)
			: FString(TEXT("« Cela, nous ne savons pas le faire. » (Prix : de 500 à 2000 pour mille.)"));
		break;
	}
	case ENpcTradeWish::ShopCash:
	{
		const int64 Moved = PlayerShopCash(*V, Me, Where, FMath::Clamp<int64>(Price, -1000000000, 1000000000));
		Said = Moved == 0 ? FString(TEXT("Rien n'a bougé.")) : Moved > 0 ? FString::Printf(TEXT("Tu prends %lld deniers dans la caisse."), (long long)Moved) : FString::Printf(TEXT("Tu mets %lld deniers dans la caisse."), (long long)-Moved);
		break;
	}
	case ENpcTradeWish::ShopReport: Said = PlayerShopReport(*V, Me, Where); break;
	case ENpcTradeWish::LeaveShop:  Said = PlayerLeavesShop(*V, Me, Where) ? TEXT("L'atelier redevient celui du village.") : TEXT("Il n'est pas à toi."); break;
	case ENpcTradeWish::AskPrice:
	{
		const int64 P = PriceHeard(*V, Head.IsValid() ? Head : NtdWorker(*V, Where), Good);
		Said = P > 0 ? FString::Printf(TEXT("« %s ? Autour de %lld deniers, à ce qu'on m'a dit. »"), *NtdGood(*V, Good), (long long)P) : FString(TEXT("« Je n'en sais rien. »"));
		break;
	}
	default: return;
	}
	Land->NoteVillageChanged();
	Desk.ClientSaid(Said);
	SendShelf(Desk);
}

void UNpcTradeSubsystem::NoteHole(UNpcLandSubsystem& Land, const FVoxelBrushOp& Op, TArray<TPair<FLocationId, int32>>* Missing)
{
	const AChunckManager* M = Land.GetManager();
	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
	FSimWorld* V = Land.GetVillage();
	const ANpcFieldViewActor* Fields = Land.GetFieldActor();
	if (!V || !M || !Inside || !Fields || !M->SettlementPlan.IsValid() || Op.MaterialId != 0 || Op.RadiusVoxels <= 0) { return; }
	for (const FBuildingDesc& B : M->SettlementPlan->Buildings)
	{
		if (B.SettlementId != Fields->GetSiteId()) { continue; }
		auto Touches = [&B](const FVoxelBrushOp& H) { return H.MaterialId == 0 && FVector2D::Distance(FVector2D(H.CenterVoxel.X, H.CenterVoxel.Y), FVector2D(BuildingCenterXY(B))) <= H.RadiusVoxels + FVector2D(B.SizeXY).Size(); };
		if (!Touches(Op)) { continue; }
		const double High = FMath::Max(1, B.Floors) * FMath::Max(10, B.FloorHeightVox);
		TBitArray<>& Gone = Holes.FindOrAdd(B.Id);
		auto Mark = [&](const FVoxelBrushOp& H)
		{
			const FVector2D D = (FVector2D(H.CenterVoxel.X, H.CenterVoxel.Y) - FVector2D(BuildingCenterXY(B))).GetRotated(-B.Yaw * 360.0 / 4096.0);
			const double R2 = FMath::Square((double)H.RadiusVoxels);
			for (int32 k = 0; k < Gone.Num(); ++k)
			{
				const double X = ((k % NtdHoleSteps + 0.5) / NtdHoleSteps - 0.5) * B.SizeXY.X, Y = ((k / NtdHoleSteps % NtdHoleSteps + 0.5) / NtdHoleSteps - 0.5) * B.SizeXY.Y;
				const double Z = B.BaseZ + (k / (NtdHoleSteps * NtdHoleSteps) + 0.5) / NtdHoleSteps * High;
				if (FMath::Square(X - D.X) + FMath::Square(Y - D.Y) + FMath::Square(Z - H.CenterVoxel.Z) <= R2) { Gone[k] = true; }
			}
		};
		if (Gone.Num() == 0)                                     // premier trou de cette partie : les anciens, relus dans le journal, ont deja compte
		{
			Gone.Init(false, NtdHoleSteps * NtdHoleSteps * NtdHoleSteps);
			for (const FVoxelEditEntry& E : M->EditJournal.Items) { if (E.Op.Seq < Op.Seq && Touches(E.Op)) { Mark(E.Op); } }
		}
		const int32 Was = Gone.CountSetBits();
		Mark(Op);
		const int32 New = Gone.CountSetBits() - Was;
		if (New == 0) { continue; }
		const int32 PerMille = New * 1000 / FMath::Max(1, Gone.Num() - Was);   // la part de ce qui tenait encore debout
		TArray<FLocationId> Hit;
		for (const FSimLocation& L : V->Locations) { if (Inside->BuildingOf(L.Id) == B.Id) { Hit.Add(L.Id); } }
		for (const FLocationId L : Hit)
		{
			if (Missing) { Missing->Emplace(L, (Was + New) * 1000 / FMath::Max(1, Gone.Num())); continue; }
			const int32 Lost = BreakStock(*V, L, PerMille);
			if (Lost > 0) { UE_LOG(LogNpcTrade, Display, TEXT("Batiment %d touche : %d pour mille du stock de %s est perdu, %d unites"), B.Id, PerMille, *PlaceName(L), Lost); Land.NoteVillageChanged(); }
		}
	}
}

void UNpcTradeSubsystem::TickServer(UNpcLandSubsystem& Land, double Now)
{
	FSimWorld& V = *Land.GetVillage();
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (!Market.IsValid()) { Market = GetWorld()->SpawnActor<ANpcMarketActor>(ANpcMarketActor::StaticClass(), FTransform::Identity, Params); }
	if (Market.IsValid() && Now >= NextMarket)
	{
		NextMarket = Now + 2.0;
		Market->Refresh(Land);
		Outside.Reset();
		for (const FNpcStallRep& S : Market->GetStalls())
		{
			if (const FSimStall* X = V.Stalls.FindByPredicate([&S](const FSimStall& Y) { return Y.Place.Value == S.Place; })) { Outside.Add(X->Who.Value); }
		}
	}
	for (int32 k = Desks.Num() - 1; k >= 0; --k)
	{
		if (Desks[k].IsValid() && Cast<APlayerController>(Desks[k]->GetOwner())) { continue; }
		if (Desks[k].IsValid()) { Desks[k]->Destroy(); }
		Desks.RemoveAtSwap(k);
	}
	const int32 Today = (int32)(V.Now / SimTime::Day);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || !PC->GetPawn()) { continue; }
		ANpcTradeActor* D = FindDesk(PC);
		if (!D)
		{
			Params.Owner = PC;
			D = GetWorld()->SpawnActor<ANpcTradeActor>(ANpcTradeActor::StaticClass(), FTransform::Identity, Params);
			if (!D) { continue; }
			Desks.Add(D);
		}
		if (!D->Player.IsValid()) { D->Player = Land.NpcOfPlayer(*PC); }
		const FNpcRecord* Me = V.FindNpc(D->Player);
		if (!Me) { continue; }
		PlayerIsHere(V, D->Player);                              // connecte : ses dettes courent. Absent trois jours reels : on l'attend
		D->Money = (int32)FMath::Clamp<int64>(Me->State.Money, 0, MAX_int32);
		if (D->Place.IsValid() && !IsNear(*D, D->Place, NtdLeaveCm)) { Close(*D, TEXT("Tu t'éloignes.")); }

		// Le chargement : passer au depart, puis chez celui qui paie.
		if (const FSimPlayerTask* T = FindPlayerTask(V, D->Player))
		{
			const FLocationId Goal = T->bLoaded ? T->To : T->From;
			const bool bWas = T->bLoaded;
			if (IsNear(*D, Goal, 0.0))
			{
				const int32 Pay = PlayerCarries(V, D->Player, Goal);
				Land.NoteVillageChanged();
				if (Pay > 0) { D->ClientSaid(FString::Printf(TEXT("« Merci. Voilà %d deniers. »"), Pay)); }
				else if (Pay < 0) { D->ClientSaid(TEXT("Il n'y a plus rien à porter.")); }
				else if (!bWas) { D->ClientSaid(TEXT("Tu as chargé le sac.")); }
			}
		}
		FString Text;
		if (const FSimPlayerTask* T = FindPlayerTask(V, D->Player)) { NtdLine(Text, FString::Printf(TEXT("%s %d kg de %s : %s (%d deniers)"), T->bLoaded ? TEXT("Livre") : TEXT("Va chercher"), T->Kg, *NtdGood(V, T->Good), *PlaceName(T->bLoaded ? T->To : T->From), T->Pay)); }
		if (PlayerOrderReady(V, D->Player)) { NtdLine(Text, TEXT("Ta commande est prête : passe à l'atelier.")); }
		for (const FSimPlayerLoan& X : V.PlayerLoans)
		{
			if (X.Player != D->Player) { continue; }
			const FString Who = NtdName(V, X.Npc);
			const int32 Left = X.DueDay - Today;
			NtdLine(Text, X.bPlayerLends ? FString::Printf(TEXT("%s te doit %d deniers (dans %d jours)"), *Who, X.Amount, Left) : FString::Printf(TEXT("Tu dois %d deniers à %s (dans %d jours)"), X.Amount, *Who, Left));
		}
		D->Reminder = Text.Left(600);
		D->Near = PlaceName(D->Place.IsValid() ? D->Place : SellerNear(*D));
	}
}

FString UNpcTradeSubsystem::Describe() const
{
	FString Out = Market.IsValid() ? Market->Describe() : FString(TEXT("pas de marche"));
	for (const TWeakObjectPtr<ANpcTradeActor>& D : Desks)
	{
		if (D.IsValid()) { NtdLine(Out, FString::Printf(TEXT("joueur %u : %d deniers, pres de « %s », lieu ouvert %u ; %s"), D->Player.Value, D->Money, *D->Near, D->Place.Value, *D->Reminder)); }
	}
	NtdLine(Out, Screen.Said);
	return Out;
}

bool UNpcTradeSubsystem::GoToSeller(bool bStall)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	const AChunckManager* M = Land ? Land->GetManager() : nullptr;
	if (!V || !M) { return false; }
	int32 Moved = 0;                                         // tous les joueurs, cote a cote
	auto Go = [&](const FVector& At, const FVector& Side, double Yaw)
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
			if (Pawn && Pawn->TeleportTo(At + Side * 90.0 * Moved, FRotator(0, Yaw, 0), false, true)) { ++Moved; }
		}
		return Moved > 0;
	};
	if (Market.IsValid() && Market->GetStalls().Num() > 0)
	{
		const FNpcStallRep& S = Market->GetStalls()[0];
		const FRotator Turn(0, S.Yaw, 0);
		return Go(FVector(S.Cm) + Turn.RotateVector(FVector(180, 0, 0)) + FVector(0, 0, 110), Turn.RotateVector(FVector(0, 1, 0)), S.Yaw + 180.0);
	}
	if (bStall) { return false; }
	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
	for (const FSimLocation& L : V->Locations)
	{
		TArray<FTradeShelf> Shelf;
		if (L.Kind == ELocationKind::Workplace && NtdKept(*V, L.Id)) { PlayerSees(*V, L.Id, Shelf); }
		const int32 At = Shelf.Num() > 0 && Inside && M->SettlementPlan.IsValid() ? M->SettlementPlan->FindBuildingIndex(Inside->BuildingOf(L.Id)) : INDEX_NONE;
		if (Shelf.Num() == 0) { continue; }
		const FVector2D Cm = NtdPlaceCm(L);
		const double Z = At != INDEX_NONE ? M->SettlementPlan->Buildings[At].BaseZ * (double)M->VoxelSize : L.PositionMeters.Z * 100.0;
		return Go(FVector(Cm, Z + 130.0), FVector(1, 0, 0), 0.0);
	}
	return false;
}

bool UNpcTradeSubsystem::GoToCart()
{
	FVector At;
	FVector2D Way;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn || !Market.IsValid() || !Market->FirstCart(At, Way)) { return false; }
	const FVector Aside(-Way.Y * 900.0 + Way.X * 300.0, Way.X * 900.0 + Way.Y * 300.0, 200.0);
	const FRotator Look(-8.0, FMath::RadiansToDegrees(FMath::Atan2(-Aside.Y, -Aside.X)), 0.0);
	PC->SetControlRotation(Look);
	return Pawn->TeleportTo(At + Aside, FRotator(0.0, Look.Yaw, 0.0), false, true);
}

bool UNpcTradeSubsystem::SayAsFirst(const FString& Text)
{
	ANpcTradeActor* D = FindDesk(GetWorld()->GetFirstPlayerController());
	if (!D) { return false; }
	if (!D->Place.IsValid()) { Open(*D); }
	if (!D->Place.IsValid()) { return false; }
	TArray<FTradeGoodName> Goods;
	GoodsHere(*D, Goods);
	Say(*D, Text, Goods.Num() > 0 ? Goods[0].Good : FName(), false);
	UE_LOG(LogNpcTrade, Display, TEXT("« %s » -> compris %d, acte %d, %d %s, %lld deniers"), *Text, D->bPending, (int32)D->Pending.Act, D->Pending.Quantity, *D->Pending.Good.ToString(), (long long)D->Pending.Price);
	if (D->bPending) { Act(*D, FTradeOffer(D->Pending)); }
	return true;
}
