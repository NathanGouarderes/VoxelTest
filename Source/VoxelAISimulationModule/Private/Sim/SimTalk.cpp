#include "Sim/SimTalk.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"
#include "Sim/SimHealth.h"
#include "Sim/SimBelief.h"
#include "Sim/SimMind.h"
#include "Sim/SimUtility.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 8C : les faits et les conversations. Noms prefixes "Tlk" : uniques dans le build unity.
namespace
{
	constexpr int32 TlkOne = 1000;
	constexpr int32 TlkCellMeters = 20;

	const FFactDef TlkDefs[(int32)EFactType::Count] =
	{
		//  nom                            opin. sensib. import. memoire  valeur               a deux  famille  un auteur
		{ TEXT("rien"),                       0,    0,    0,     1, ESimValue::Count,  false, false, false },
		{ TEXT("a aide"),                    12,  100,  450,  1825, ESimValue::Count,  false, false, false },
		{ TEXT("a refuse son aide a"),      -10,  200,  500,  1095, ESimValue::Faith,  false, false, false },
		{ TEXT("a mange ses semences"),     -10,  400,  500,  1095, ESimValue::Family, false, false, true  },
		{ TEXT("a fui en laissant"),        -25,  400,  800,  3650, ESimValue::Family, false, false, true  },
		{ TEXT("a pris la terre que voulait"), -15, 100, 800, 14600, ESimValue::Count, false, true,  true  },
		{ TEXT("a dispute l'heritage de"),  -15,  200,  800, 14600, ESimValue::Count,  false, true,  true  },
		{ TEXT("s'est marie contre l'avis de"), -8, 100, 500, 1825, ESimValue::Family, false, false, false },
		{ TEXT("a une liaison avec"),       -25,  900,  900,  3650, ESimValue::Family, true,  false, false },
		{ TEXT("vit en couple avec"),       -10,  900,  700,  3650, ESimValue::Faith,  true,  false, false },
		{ TEXT("n'a pas reconnu l'enfant"), -20,  600,  800,  3650, ESimValue::Honour, false, false, true  },
		{ TEXT("a menti"),                  -20,  200,  600,  1095, ESimValue::Honour, false, false, false },
		{ TEXT("est malade"),                 0,    0,  600,    30, ESimValue::Count,  false, false, false },
		{ TEXT("a apporte la maladie"),     -30,  200,  800,   730, ESimValue::Count,  false, false, true  },
		{ TEXT("est ne de"),                  0,    0,  450,   365, ESimValue::Count,  false, false, false },
		{ TEXT("a epouse"),                   0,    0,  550,   365, ESimValue::Count,  true,  false, false },
		{ TEXT("est mort"),                   0,    0,  700,   365, ESimValue::Count,  false, false, false },
		{ TEXT("a creuse un trou en"),      -10,    0,  800,  1825, ESimValue::Count,  false, false, true  },
		{ TEXT("a aide le village"),         25,    0,  800,  1825, ESimValue::Count,  false, false, false },
		{ TEXT("a tue"),                    -60,  500, 1000, 43800, ESimValue::Count,  false, false, true  },
		{ TEXT("a vole"),                   -20,  300,  800,  1825, ESimValue::Honour, false, false, false },
		{ TEXT("a menace"),                 -15,  200,  700,  1095, ESimValue::Count,  false, false, false },
		{ TEXT("a saccage le bien de"),     -25,  300,  800,  1825, ESimValue::Honour, false, false, false },
		{ TEXT("a frappe"),                 -20,  200,  800,  1825, ESimValue::Count,  false, false, false },
		{ TEXT("a mis le feu chez"),        -45,  400, 1000, 14600, ESimValue::Count,  false, false, true  },
		{ TEXT("a accuse a tort"),          -35,  500,  900,  7300, ESimValue::Honour, false, false, false },
		{ TEXT("a paye le prevot"),         -25,  700,  800,  3650, ESimValue::Honour, false, false, false },
		{ TEXT("a ete juge coupable"),      -20,  100,  900,  7300, ESimValue::Honour, false, false, false },
		{ TEXT("est hors la loi"),          -20,  100,  900,  7300, ESimValue::Count,  false, false, false },
		{ TEXT("aide le hors-la-loi"),      -15,  700,  800,  3650, ESimValue::Count,  false, false, false },
		{ TEXT("doit de l'argent a"),         0,  400,  350,   365, ESimValue::Count,  false, false, false },
		{ TEXT("ne paie pas sa dette a"),   -12,  200,  650,  1825, ESimValue::Honour, false, false, false },
		{ TEXT("a prete avec usure a"),     -15,  400,  700,  1825, ESimValue::Faith,  false, false, false },
		{ TEXT("a trompe a la vente"),      -20,  200,  800,  1825, ESimValue::Honour, false, false, false },
		{ TEXT("fait de bons objets"),        8,    0,  400,  1095, ESimValue::Count,  false, false, false },
		{ TEXT("garde son grain"),          -15,  300,  800,   365, ESimValue::Faith,  false, false, false },
		{ TEXT("vend trop cher a"),          -6,  100,  450,   365, ESimValue::Money,  false, false, false },
		{ TEXT("cherche du travail"),         0,    0,  300,    60, ESimValue::Count,  false, false, false },
		{ TEXT("cherche des bras"),           0,    0,  300,    60, ESimValue::Count,  false, false, false },
		{ TEXT("a nourri les pauvres"),      15,    0,  700,  1095, ESimValue::Count,  false, false, false },
		{ TEXT("a refuse du pain aux pauvres"), -25, 100, 900, 1825, ESimValue::Count, false, false, false },
		{ TEXT("a triche sur l'impot"),      -5,  500,  400,   365, ESimValue::Count,  false, false, false },
		{ TEXT("a mene l'emeute"),            5,  400,  900,  1825, ESimValue::Count,  false, false, false },
		{ TEXT("a brise un interdit"),       -5,  300,  400,   365, ESimValue::Faith,  false, false, false },
		{ TEXT("ne croit plus"),            -10,  900,  600,  1825, ESimValue::Faith,  false, false, false },
		{ TEXT("porte un vrai pouvoir"),      0,  100,  950,  7300, ESimValue::Count,  false, false, false },
		{ TEXT("a brise l'asile"),          -30,  100,  950,  7300, ESimValue::Faith,  false, false, false },
		{ TEXT("a change de foi"),            0,  200,  600,  1095, ESimValue::Count,  false, false, false },
		{ TEXT("prie comme la loi le defend"), 0, 700,  500,   730, ESimValue::Count,  false, false, false },
		{ TEXT("a vote contre le seigneur"),  0,  500,  500,   730, ESimValue::Count,  false, false, false },
		{ TEXT("a fonde un groupe"),          0,  100,  350,   365, ESimValue::Count,  false, false, false },
		{ TEXT("est d'une societe secrete"),  0, 1000,    0,  3650, ESimValue::Count,  false, false, false },
		{ TEXT("a fait un exploit"),         25,    0,  950,  7300, ESimValue::Count,  false, false, false },
		{ TEXT("dit que les dieux sont des gens"), -6, 300, 500, 1095, ESimValue::Faith, false, false, false },
		{ TEXT("a gagne un concours"),        8,    0,  600,  1095, ESimValue::Count,  false, false, false },
		{ TEXT("a festoye en pleine disette"), -15, 100, 650,  1095, ESimValue::Count, false, false, false },
		{ TEXT("est tombe sans raison"),      0,    0,  700,   365, ESimValue::Count,  false, false, false },
		{ TEXT("annonce la chute d'un grand maitre"), 0, 100, 850, 1825, ESimValue::Count, false, false, false },
		{ TEXT("a assiste a une ceremonie"),  0,    0,  350,    60, ESimValue::Count,  false, false, false },
		{ TEXT("a sorti des gravats"),       25,    0,  900,  3650, ESimValue::Count,  false, false, false },
		{ TEXT("a tout detruit"),           -45,  100, 1000,  7300, ESimValue::Count,  false, false, true  },
		{ TEXT("a crie au danger pour rien"), -6,   0,  500,   365, ESimValue::Count,  false, false, false },
	};
	static_assert(UE_ARRAY_COUNT(TlkDefs) == (int32)EFactType::Count, "une ligne par type de fait");

	int32 TlkToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 TlkBirthDay(const FNpcRecord& R) { return (int32)FMath::FloorToInt64((double)R.Identity.BirthTime / (double)SimTime::Day); }
	int32 TlkIndex(const FSimWorld& World, const FNpcRecord& R) { return (int32)(&R - World.Population.GetData()); }
	bool  TlkSeen(const FSimFact& F, FNpcId Owner) { return F.Source == Owner && F.Relays() == 0; }

	int32 TlkDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, uint64 C, int32 Max)
	{
		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Talk), Use);
		Key = SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Key, A), B), C);
		FSimRandom Rng(Key);
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	TArray<FSimFact>& TlkBook(FSimWorld& World, const FNpcRecord& R)
	{
		const int32 At = TlkIndex(World, R);
		if (World.Facts.Num() <= At) { World.Facts.SetNum(World.Population.Num()); }
		return World.Facts[At];
	}

	// Une personne a fait l'acte.
	bool TlkDid(const FSimFact& F, FNpcId Id) { return F.Subject == Id || (FactDef(F.Type).bBoth && F.Object == Id.Value); }

	// Un acte a deux s'ecrit toujours dans le meme ordre : la meme nouvelle, dite par deux bouches, reste la meme.
	void TlkCanon(FSimFact& F)
	{
		if (FactDef(F.Type).bBoth && F.Object != 0 && F.Object < F.Subject.Value) { const uint32 S = F.Subject.Value; F.Subject.Value = F.Object; F.Object = S; }
	}

	bool TlkSameObject(EFactType Type, uint32 A, uint32 B)
	{
		if (A == B) { return true; }
		if (Type != EFactType::DugHole) { return false; }
		const FIntPoint D = UnpackFactCell(A) - UnpackFactCell(B);
		return FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y)) <= 20 * TlkCellMeters;   // deux deformations du lieu de suite : 400 m. Sinon chacun portait quatre versions du meme trou
	}

	bool TlkNear(const FSimWorld& World, int32 DayA, int32 DayB, bool bBeforeBirth) { return bBeforeBirth || FMath::Abs(DayA - DayB) <= World.Talk.PeriodDays; }

	bool TlkSameAct(const FSimFact& A, const FSimFact& B) { return A.Type == B.Type && A.Subject == B.Subject && TlkSameObject(A.Type, A.Object, B.Object); }

	// Deux versions qui ne peuvent pas etre vraies toutes les deux.
	bool TlkConflict(const FSimFact& A, const FSimFact& B)
	{
		const bool bAid = (A.Type == EFactType::Helped && B.Type == EFactType::RefusedHelp) || (A.Type == EFactType::RefusedHelp && B.Type == EFactType::Helped);
		if (bAid) { return A.Subject == B.Subject && A.Object == B.Object; }
		if (A.Type != B.Type) { return false; }
		if (FactDef(A.Type).bOneAuthor) { return A.Subject != B.Subject && A.Object != 0 && TlkSameObject(A.Type, A.Object, B.Object); }
		if (A.Type == EFactType::Affair)
		{
			const int32 Shared = (A.Subject == B.Subject || A.Subject.Value == B.Object ? 1 : 0) + (A.Object == B.Object || A.Object == B.Subject.Value ? 1 : 0);
			return Shared == 1;                                    // « avec lui » ou « avec un autre » ?
		}
		return false;
	}

	bool TlkIsKin(const FSimWorld& World, const FNpcRecord& A, uint32 Other)
	{
		if (Other == A.Identity.Id.Value) { return true; }
		const FNpcRecord* B = World.FindNpc(FNpcId(Other));
		return B && (A.State.Spouse.Value == Other || AreNearKin(World, A, *B));
	}

	// La meme reponse que TlkIsKin, pour UNE personne comparee a beaucoup d'autres : ses ancetres ne sont lus qu'une fois, et seulement s'il le faut.
	struct FTlkKin
	{
		const FSimWorld& World;
		const FNpcRecord& Me;
		TArray<FNpcId, TInlineAllocator<7>> Mine;
		bool Is(uint32 Other)
		{
			if (Other == Me.Identity.Id.Value || (Other != 0 && Me.State.Spouse.Value == Other && World.FindNpc(FNpcId(Other)))) { return true; }
			const FNpcRecord* B = World.FindNpc(FNpcId(Other));
			if (!B) { return false; }
			if (Mine.Num() == 0) { NearAncestors(World, Me, Mine); }
			TArray<FNpcId, TInlineAllocator<7>> Theirs;
			NearAncestors(World, *B, Theirs);
			for (const FNpcId& X : Mine) { if (Theirs.Contains(X)) { return true; } }
			return false;
		}
	};

	// L'acte touche-t-il ma famille ou ma maison ? Un enfant eleve ailleurs partage les griefs de CETTE maison.
	bool TlkTouchesMe(const FSimWorld& World, const FNpcRecord& Me, const FSimFact& F)
	{
		if (TlkIsKin(World, Me, F.Object)) { return true; }
		const FNpcRecord* S = F.Source != Me.Identity.Id ? World.FindNpc(F.Source) : nullptr;
		return S && S->State.Home == Me.State.Home;
	}

	void TlkRecord(FSimWorld& World, FNpcId From, FNpcId To, const FSimFact& Said, int32 SaidDay, const FSimFact& Heard, int32 HeardDay,
		int32 SaidCertainty, int32 HeardCertainty, int32 Relays, EDistortion Distortion, ETalkOutcome Outcome, bool bLie)
	{
		if (!World.Talk.bRecordTalks) { return; }
		if (World.TalkLog.Num() >= FMath::Max(2, World.Talk.RecordMax)) { World.TalkLog.RemoveAt(0, World.TalkLog.Num() / 2); }
		FSimTalkRecord& L = World.TalkLog.AddDefaulted_GetRef();
		L.Minute = (int32)(World.Now / 60);
		L.From = From;
		L.To = To;
		L.SaidType = Said.Type;
		L.Type = Heard.Type;
		L.SaidSubject = Said.Subject;
		L.SaidObject = Said.Object;
		L.SaidDay = SaidDay;
		L.HeardSubject = Heard.Subject;
		L.HeardObject = Heard.Object;
		L.HeardDay = HeardDay;
		L.SaidCertainty = (int16)SaidCertainty;
		L.HeardCertainty = (int16)HeardCertainty;
		L.Relays = (uint8)Relays;
		L.Distortion = Distortion;
		L.Outcome = Outcome;
		L.bLie = bLie;
	}

	// Phase 8D : note ce qui vient d'etre dit, sans rien changer.
	void TlkScene(FSimWorld& World, const FNpcRecord& From, bool bFromA, const FSimFact& F, bool bDenied = false)
	{
		if (!World.bSceneOpen || World.Scenes.Num() == 0) { return; }
		FSimSceneLine& L = World.Scenes.Last().Lines.AddDefaulted_GetRef();
		L.Fact = F;
		L.Day = FactDay(From, F);
		L.bFromA = bFromA;
		L.bDenied = bDenied;
	}

	void TlkOpenScene(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where, FIntPoint Meters)
	{
		if (!World.Talk.bRecordScenes) { return; }
		if (World.Scenes.Num() >= 64) { World.Scenes.RemoveAt(0, 32); }    // personne ne les prend : on garde les dernieres
		FSimScene& S = World.Scenes.AddDefaulted_GetRef();
		S.Serial = ++World.SceneSerial;
		S.Time = World.Now;
		S.A = A;
		S.B = B;
		S.Where = Where;
		S.Meters = Meters;
		World.bSceneOpen = true;
	}

	int32 TlkLeftPerMille(const FNpcRecord& Owner, const FSimFact& F, int32 Today)
	{
		const int32 Total = FMath::Max<int32>(1, FactDef(F.Type).MemoryDays);
		return (int32)((int64)FMath::Clamp(Total - (Today - FactDay(Owner, F)), 0, Total) * TlkOne / Total);
	}

	// Marquant = importance x certitude x ce qu'il en reste, double pour un proche.
	int64 TlkMark(const FNpcRecord& Owner, const FSimFact& F, int32 Today)
	{
		return (int64)FactDef(F.Type).Importance * F.Certainty() * TlkLeftPerMille(Owner, F, Today);
	}

	uint64 TlkPardonKey(const FSimPardon& P) { return MakeOpinionPairKey(P.Holder, P.Target); }
	int32 TlkPardonIndex(const FSimWorld& World, FNpcId Holder, FNpcId Target)
	{
		if (World.Pardons.Num() == 0) { return INDEX_NONE; }
		const uint64 Key = MakeOpinionPairKey(Holder, Target);
		const int32 At = Algo::LowerBoundBy(World.Pardons, Key, TlkPardonKey);
		return World.Pardons.IsValidIndex(At) && TlkPardonKey(World.Pardons[At]) == Key ? At : INDEX_NONE;
	}
	FSimPardon& TlkPardonRow(FSimWorld& World, FNpcId Holder, FNpcId Target)
	{
		const int32 Found = TlkPardonIndex(World, Holder, Target);
		if (Found != INDEX_NONE) { return World.Pardons[Found]; }
		FSimPardon P;
		P.Holder = Holder;
		P.Target = Target;
		const int32 At = Algo::LowerBoundBy(World.Pardons, TlkPardonKey(P), TlkPardonKey);
		World.Pardons.Insert(P, At);
		return World.Pardons[At];
	}

	void TlkReact(FSimWorld& World, FNpcId Owner, const FSimFact& F, FNpcId From);

	uint64 TlkMaskBit(uint32 Id) { return 1ull << ((Id * 0x9E3779B1u) >> 26); }
	// Un filtre, jamais une reponse : un bit en trop coute une lecture, un bit manquant changerait le resultat. Refait a chaque ajout ;
	// les retraits peuvent laisser un bit en trop.
	void TlkRefreshMask(FSimWorld& World, int32 At)
	{
		if (World.FactMask.Num() < World.Facts.Num()) { World.FactMask.SetNumZeroed(World.Facts.Num()); }
		uint64 Mask = 0;
		for (const FSimFact& F : World.Facts[At])
		{
			const FFactDef& D = FactDef(F.Type);
			if (D.Opinion != 0) { Mask |= TlkMaskBit(F.Subject.Value) | (D.bBoth ? TlkMaskBit(F.Object) : 0); }
		}
		World.FactMask[At] = Mask;
	}

	// Ecrit un fait NEUF dans un carnet plein ou non, puis laisse son proprietaire reagir.
	bool TlkStore(FSimWorld& World, const FNpcRecord& Owner, const FSimFact& F)
	{
		const int32 Today = TlkToday(World);
		const FNpcId Id = Owner.Identity.Id;
		TArray<FSimFact>& Book = TlkBook(World, Owner);
		Book.RemoveAll([&](const FSimFact& X) { return TlkLeftPerMille(Owner, X, Today) == 0; });   // stable
		if (Book.Num() >= World.Talk.MaxFacts)
		{
			int32 Worst = 0;
			int64 WorstMark = MAX_int64;
			FTlkKin Kin{ World, Owner };
			for (int32 i = 0; i < Book.Num(); ++i)
			{
				// La parente DOUBLE la note : si la note simple depasse deja la plus faible, inutile de la chercher.
				// Sans ce raccourci, ranger une nouvelle lisait les ancetres de 24 personnes : la moitie du temps de la phase 8C.
				int64 M = TlkMark(Owner, Book[i], Today);
				if (M > WorstMark) { continue; }
				if (M > 0 && Kin.Is(Book[i].Subject.Value)) { M *= 2; }
				const FSimFact& W = Book[Worst];
				const bool bOlder = Book[i].DayFromBirth != W.DayFromBirth ? Book[i].DayFromBirth < W.DayFromBirth : Book[i].Type < W.Type;
				if (M < WorstMark || (M == WorstMark && bOlder)) { Worst = i; WorstMark = M; }
			}
			const int64 New = TlkMark(Owner, F, Today);
			if (New < WorstMark && (2 * New < WorstMark || !Kin.Is(F.Subject.Value))) { return false; }
			Book.RemoveAt(Worst);
		}
		Book.Add(F);
		TlkRefreshMask(World, TlkIndex(World, Owner));
		if (FactDef(F.Type).Opinion < 0)
		{
			const int32 P = TlkPardonIndex(World, Id, F.Subject);
			if (P != INDEX_NONE) { World.Pardons.RemoveAt(P); }        // un nouvel acte ravive tout
		}
		return true;
	}

	uint64 TlkToldKey(FNpcId From, FNpcId To, EFactType Type, uint32 Subject, uint32 Object)
	{
		return SimSeed::Combine(SimSeed::Combine(MakeOpinionPairKey(From, To), ((uint64)Subject << 32) | Object), (uint64)Type);
	}
	bool TlkMarkTold(FSimWorld& World, uint64 Key)
	{
		bool bAlready = false;
		World.ToldKeys.Add(Key, &bAlready);
		if (bAlready) { return false; }
		FSimTold T;
		T.Key = Key;
		T.Day = TlkToday(World);
		World.Told.Add(T);
		return true;
	}

	// Un parent du meme nom : celui avec qui l'on confond.
	FNpcId TlkLookalike(const FSimWorld& World, FNpcId Who, FNpcId From, FNpcId To, uint32 Object, int32 Draw)
	{
		const FNpcRecord* R = World.FindNpc(Who);
		if (!R || R->Identity.Kind != ENpcKind::Npc) { return FNpcId(); }
		TArray<FNpcId, TInlineAllocator<16>> Pool;
		auto Add = [&](FNpcId Id)
		{
			const FNpcRecord* O = Id.IsValid() ? World.FindNpc(Id) : nullptr;
			if (O && IsSimulatedNpc(*O) && Id != Who && Id != From && Id != To && Id.Value != Object && O->Identity.FamilyNameIndex == R->Identity.FamilyNameIndex
				&& O->GetAgeYears(World.Now) >= 18) { Pool.AddUnique(Id); }
		};
		const FNpcId Parents[2] = { R->Identity.Father, R->Identity.Mother };
		for (const FNpcId& P : Parents)
		{
			Add(P);
			if (const TArray<uint32>* Kids = P.IsValid() ? World.ChildrenByParent.Find(P.Value) : nullptr) { for (const uint32 K : *Kids) { Add(FNpcId(K)); } }
		}
		if (const TArray<uint32>* Kids = World.ChildrenByParent.Find(Who.Value)) { for (const uint32 K : *Kids) { Add(FNpcId(K)); } }
		return Pool.Num() > 0 ? Pool[Draw % Pool.Num()] : FNpcId();
	}

	// A chaque relais, un detail au plus change. L'acte, jamais.
	EDistortion TlkDistort(const FSimWorld& World, FNpcId From, FNpcId To, FSimFact& F, int32& Day)
	{
		const FTalkRules& T = World.Talk;
		const uint64 Pair = MakeOpinionPairKey(From, To);
		const uint64 When = SimSeed::Combine((uint64)TlkToday(World), (uint64)F.Type);
		if (TlkDraw(World, 1, Pair, When, F.Subject.Value, 999) >= T.DistortPerMille) { return EDistortion::None; }
		const bool bPlace = F.Type == EFactType::DugHole;
		const int32 Total = T.DistortPersonWeight + T.DistortOtherWeight * (bPlace ? 2 : 1);
		int32 Pick = TlkDraw(World, 2, Pair, When, F.Subject.Value, FMath::Max(1, Total) - 1);
		const int32 Detail = TlkDraw(World, 3, Pair, When, F.Subject.Value, 9999);
		if (Pick < T.DistortPersonWeight)
		{
			const FNpcId Other = TlkLookalike(World, F.Subject, From, To, F.Object, Detail);
			if (!Other.IsValid()) { return EDistortion::None; }
			F.Subject = Other;
			TlkCanon(F);
			return EDistortion::Person;
		}
		Pick -= T.DistortPersonWeight;
		if (bPlace && Pick < T.DistortOtherWeight)
		{
			static const FIntPoint Dirs[] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
			F.Object = PackFactCell(UnpackFactCell(F.Object) + Dirs[Detail % 4] * (TlkCellMeters * (1 + Detail / 4 % 10)));
			return EDistortion::Place;
		}
		const int32 Today = TlkToday(World), Shift = FMath::Max(1, (Today - Day) / 10);
		const int32 New = FMath::Min(Today, Day + (Detail % 2 == 0 ? -Shift : Shift));
		if (New == Day) { return EDistortion::None; }
		Day = New;
		return EDistortion::Date;
	}

	void TlkLearnLiar(FSimWorld& World, FNpcId Owner, FNpcId Liar, int32 Certainty)
	{
		const FNpcRecord* R = World.FindNpc(Owner);
		if (!R || Owner == Liar || FindFact(World, Owner, EFactType::Lied, Liar)) { return; }
		FSimFact F;
		F.Type = EFactType::Lied;
		F.Subject = Liar;
		F.Source = Owner;
		F.DayFromBirth = (uint16)FMath::Clamp(TlkToday(World) - TlkBirthDay(*R), 0, 65535);
		F.SetTrust(Certainty, 0);
		if (!TlkStore(World, *R, F)) { return; }
		++World.TalkStats.LiarsFound;
		++World.TalkStats.BornByType[(int32)EFactType::Lied];
		TlkRecord(World, Owner, Owner, F, TlkToday(World), F, TlkToday(World), Certainty, Certainty, 0, EDistortion::None, ETalkOutcome::Witnessed, false);
		TlkReact(World, Owner, F, Liar);
	}

	// Trois malades en dix jours : certains cherchent un coupable. Une croyance faible, souvent fausse.
	void TlkSeekCulprit(FSimWorld& World, FNpcId Owner, uint32 Disease)
	{
		const FTalkRules& T = World.Talk;
		const FNpcRecord& R = *World.FindNpc(Owner);
		const int32 Today = TlkToday(World);
		int32 Known = 0, FirstDay = MAX_int32, Worst = -20;
		FNpcId First, Enemy;
		for (const FSimFact& F : FactsOf(World, Owner))
		{
			if (F.Type == EFactType::BroughtSickness) { return; }      // il a deja son coupable
			if (F.Subject == Owner || TlkIsKin(World, R, F.Subject.Value)) { continue; }
			const int32 Day = FactDay(R, F);
			if (F.Type == EFactType::Sick && Today - Day <= T.CulpritDays)
			{
				++Known;
				if (Day < FirstDay || (Day == FirstDay && F.Subject.Value < First.Value)) { First = F.Subject; FirstDay = Day; }
			}
			else if (FactDef(F.Type).Opinion < 0)
			{
				const int32 O = GetOpinion(World, Owner, F.Subject, World.Now);
				if (O < Worst) { Worst = O; Enemy = F.Subject; }
			}
		}
		if (Known < T.CulpritSick) { return; }
		const int32 Chance = T.CulpritPerMille + EmotionLevel(World, R, EEmotion::Fear) / 2 - 2 * PersonalityAt(World, R, EPersonalityAxis::Curiosity);
		if (TlkDraw(World, 6, Owner.Value, (uint64)Today, 0, 999) >= Chance) { return; }
		const FNpcId Culprit = Enemy.IsValid() && PersonalityAt(World, R, EPersonalityAxis::Aggressiveness) > 0 ? Enemy : First;
		FSimFact F;
		F.Type = EFactType::BroughtSickness;
		F.Subject = Culprit;
		F.Object = Disease;
		F.Source = Owner;
		F.DayFromBirth = (uint16)FMath::Clamp(Today - TlkBirthDay(R), 0, 65535);
		F.SetTrust(T.CulpritCertainty, 1);                              // un relais : il le suppose, il ne l'a pas vu
		if (!TlkStore(World, R, F)) { return; }
		++World.TalkStats.Culprits;
		++World.TalkStats.BornByType[(int32)F.Type];
		TlkRecord(World, Owner, Owner, F, Today, F, Today, T.CulpritCertainty, T.CulpritCertainty, 1, EDistortion::None, ETalkOutcome::Witnessed, false);
	}

	// Ce que l'on ressent en apprenant. On reagit a ce que l'on CROIT.
	void TlkReact(FSimWorld& World, FNpcId Owner, const FSimFact& F, FNpcId From)
	{
		const FTalkRules& T = World.Talk;
		const FNpcRecord* R = World.FindNpc(Owner);
		const FFactDef& D = FactDef(F.Type);
		if (!R || TlkDid(F, Owner)) { return; }
		if (F.Type == EFactType::Sick) { TlkSeekCulprit(World, Owner, F.Object); return; }
		const FNpcId Spouse = R->State.Spouse;
		if (F.Type == EFactType::Affair && Spouse.IsValid() && TlkDid(F, Spouse))
		{
			++World.TalkStats.SpousesTold;
			const FSimCourtship* C = FindCourtship(World, Spouse);     // statistique seulement : aucune decision ne lit la verite
			World.TalkStats.FalseJealousy += C && C->Kind == (uint8)ECourtshipKind::Affair ? 0 : 1;
			AddFeeling(World, Owner, EEmotion::Jealousy, T.JealousyForce * F.Certainty() / TlkOne, EFeelingCause::Betrayed, Spouse.Value);
			ConflictOnRival(World, Owner, F.Subject == Spouse ? FNpcId(F.Object) : F.Subject);   // phase 9 : jamais contre le conjoint
			return;
		}
		if (D.Opinion < 0 && D.Value != ESimValue::Count && ValueAt(World, *R, D.Value) >= T.ContemptValue && GetOpinion(World, Owner, F.Subject, World.Now) <= 0)
		{
			AddFeeling(World, Owner, EEmotion::Contempt, T.ContemptForce * F.Certainty() / TlkOne, EFeelingCause::Despised, F.Subject.Value);
		}
	}

	// To entend un fait. Day : jour absolu, deja deforme.
	bool TlkHear(FSimWorld& World, FNpcId From, FNpcId To, FSimFact F, int32 Day, int32 SaidCertainty, const FSimFact& Said, int32 SaidDay, EDistortion Distortion, bool bLie)
	{
		const FTalkRules& T = World.Talk;
		const FNpcRecord* R = World.FindNpc(To);
		if (!R || !IsSimulatedNpc(*R)) { return false; }
		// La confiance demande une opinion entiere : on ne la calcule que si un cas la lit. Un tiers des nouvelles sont des echos.
		int32 HeardOnce = -1;
		auto HeardNow = [&]() { if (HeardOnce < 0) { HeardOnce = (int32)((int64)SaidCertainty * TrustPerMille(World, To, From) / TlkOne * T.RelayPerMille / TlkOne); } return HeardOnce; };
		const int32 Relays = FMath::Min(7, Said.Relays() + 1);
		auto Note = [&](ETalkOutcome O, int32 Certainty) { TlkRecord(World, From, To, Said, SaidDay, F, Day, SaidCertainty, Certainty, Relays, Distortion, O, bLie); };

		TArray<FSimFact>& Book = TlkBook(World, *R);
		for (int32 i = 0; i < Book.Num(); ++i)
		{
			FSimFact& Mine = Book[i];
			if (!TlkNear(World, FactDay(*R, Mine), Day, Mine.DayFromBirth == 0 && Day <= TlkBirthDay(*R))) { continue; }
			if (TlkSameAct(Mine, F))
			{
				// L'echo : ma propre parole qui revient, la meme bouche, ou une version plus lointaine que la mienne.
				if (Said.Source == To || Mine.Source == From || Relays > Mine.Relays() || TlkSeen(Mine, To) || HeardNow() < T.ForgetUnder)
				{
					++World.TalkStats.Echoes;
					Note(ETalkOutcome::Echo, Mine.Certainty());
					return false;
				}
				const int32 C1 = Mine.Certainty(), Heard = HeardNow();
				Mine.SetTrust(FMath::Max(C1, FMath::Min(T.ConfirmCap, C1 + Heard * (TlkOne - C1) / TlkOne)), Mine.Relays());
				++World.TalkStats.Confirmed;
				Note(ETalkOutcome::Confirmed, Mine.Certainty());
				return true;
			}
			if (!TlkConflict(Mine, F)) { continue; }
			const int32 C = Mine.Certainty(), Heard = HeardNow();
			if (Heard > C && !TlkSeen(Mine, To))
			{
				Mine.SetTrust(C * (TlkOne - T.LoserPerMille) / TlkOne, Mine.Relays());
				if (Mine.Certainty() < T.ForgetUnder) { Book.RemoveAt(i--); }
				continue;
			}
			// Ma version tient. Si je l'ai vue, ou si j'en suis sur, l'autre ment : sincere ou pas, je ne peux pas le savoir.
			const bool bLiar = TlkSeen(Mine, To) || C > T.SureOver;
			if (bLiar) { Note(ETalkOutcome::LiarFound, C); TlkLearnLiar(World, To, From, C); return false; }
			const int32 Kept = Heard * (TlkOne - T.LoserPerMille) / TlkOne;
			if (Kept < T.ForgetUnder) { Note(ETalkOutcome::Lost, 0); return false; }
			F.Source = From;
			F.DayFromBirth = (uint16)FMath::Clamp(Day - TlkBirthDay(*R), 0, 65535);
			F.SetTrust(Kept, Relays);
			const bool bKept = TlkStore(World, *R, F);
			Note(bKept ? ETalkOutcome::Doubted : ETalkOutcome::Lost, Kept);
			return bKept;
		}
		const int32 Heard = HeardNow();
		if (Heard < T.ForgetUnder) { Note(ETalkOutcome::Weak, Heard); return false; }
		F.Source = From;
		F.DayFromBirth = (uint16)FMath::Clamp(Day - TlkBirthDay(*R), 0, 65535);
		F.SetTrust(Heard, Relays);
		if (!TlkStore(World, *R, F)) { Note(ETalkOutcome::Weak, 0); return false; }
		Note(ETalkOutcome::Learned, Heard);
		if (FactDef(F.Type).bFamilyOnly && TlkTouchesMe(World, *R, F)) { ++World.TalkStats.Grudges; }
		TlkReact(World, To, F, From);
		return true;
	}

	// Un ennemi a qui faire porter la faute : quelqu'un dont il a deja du mal a dire, et qu'il n'aime pas.
	FNpcId TlkEnemy(const FSimWorld& World, FNpcId Me, FNpcId NotHim, uint32 NorObject)
	{
		FNpcId Best;
		int32 Worst = -19;
		for (const FSimFact& F : FactsOf(World, Me))
		{
			if (FactDef(F.Type).Opinion >= 0 || F.Subject == Me || F.Subject == NotHim || F.Subject.Value == NorObject) { continue; }
			const int32 O = GetOpinion(World, Me, F.Subject, World.Now);
			if (O < Worst || (O == Worst && F.Subject.Value < Best.Value)) { Worst = O; Best = F.Subject; }
		}
		return Best;
	}

	enum class ETlkWay : uint8 { Truth, Silent, Lie };
	// Sa propre faute : dire vrai, se taire ou mentir. Il ne lit PAS le carnet de l'autre : il estime ce qu'il risque de savoir.
	ETlkWay TlkOwnFault(const FSimWorld& World, const FNpcRecord& Me, const FNpcRecord& To, const FSimFact& F, int32 Age, int32& OutKnown)
	{
		const FNpcRecord* Victim = World.FindNpc(FNpcId(F.Object));
		OutKnown = To.Identity.Id.Value == F.Object || (Victim && Victim->State.Home == To.State.Home) || To.State.Home == Me.State.Home ? 800 : FMath::Min(700, Age * 20);
		const int32 Honesty = PersonalityAt(World, Me, EPersonalityAxis::Honesty), Honour = ValueAt(World, Me, ESimValue::Honour) - 50;
		const int32 Truth = 300 + 3 * Honesty + 3 * Honour + EmotionLevel(World, Me, EEmotion::Guilt) / 3 + 3 * GetOpinion(World, Me.Identity.Id, To.Identity.Id, World.Now)
			- FactDef(F.Type).Sensitivity / 4;
		const int32 Silent = 550 + 2 * PersonalityAt(World, Me, EPersonalityAxis::Discipline);
		const int32 Lie = World.Talk.bLies ? 250 - 4 * Honesty - 2 * Honour - 10 * FactDef(F.Type).Opinion + EmotionLevel(World, Me, EEmotion::Fear) / 4 + (OutKnown - 400) / 2 : -1;
		return Lie > Silent && Lie > Truth ? ETlkWay::Lie : Truth > Silent ? ETlkWay::Truth : ETlkWay::Silent;
	}

	struct FTlkItem { int32 Desire = 0; bool bFromA = true; FSimFact Fact; };

	void TlkGather(FSimWorld& World, const FNpcRecord& From, const FNpcRecord& To, bool bFromA, TArray<FTlkItem, TInlineAllocator<16>>& Out)
	{
		const int32 At = TlkIndex(World, From);
		if (!World.Facts.IsValidIndex(At) || World.Facts[At].Num() == 0) { return; }
		const FTalkRules& T = World.Talk;
		const int32 Today = TlkToday(World);
		const FNpcId IdFrom = From.Identity.Id, IdTo = To.Identity.Id;
		const bool bMyChild = To.Identity.Father == IdFrom || To.Identity.Mother == IdFrom || (From.State.Home == To.State.Home && From.GetAgeYears(World.Now) >= To.GetAgeYears(World.Now) + 16);
		int32 Contempt = -1;
		FTlkKin Kin{ World, To };
		for (const FSimFact& F : World.Facts[At])
		{
			const FFactDef& D = FactDef(F.Type);
			const int32 Age = Today - FactDay(From, F);
			if (Age >= T.FreshDays && (D.Opinion >= 0 || (!bMyChild && !To.State.Spouse.IsValid()))) { continue; }   // trop vieux, et ni grief pour son enfant, ni affaire de conjoint
			int32 Fresh = FMath::Clamp(TlkOne - TlkOne * Age / T.FreshDays, 0, TlkOne);
			// Le filtre rapide : presque tous les faits d'un carnet sont trop vieux pour qu'on en parle encore.
			// Ce que fait SON conjoint ne vieillit pas pour lui : celui qui veut le prevenir attend l'occasion, il n'oublie pas de le faire.
			if (D.Opinion < 0 && To.State.Spouse.IsValid() && TlkDid(F, To.State.Spouse) && TlkLeftPerMille(From, F, Today) > 0) { Fresh = FMath::Max(Fresh, T.SpouseFresh); }
			const bool bMayGrudge = bMyChild && D.Opinion < 0 && Fresh < T.GrudgeFresh;
			if (!bMayGrudge && D.Importance * Fresh / TlkOne * 2 < T.DesireMin) { continue; }
			if (F.Source == IdTo || TlkDid(F, IdTo)) { continue; }
			if (World.ToldKeys.Contains(TlkToldKey(IdFrom, IdTo, F.Type, F.Subject.Value, F.Object))) { continue; }   // d'abord : c'est le cas le plus courant
			int64 Mood = TlkOne;
			if (bMayGrudge)
			{
				if (TlkLeftPerMille(From, F, Today) == 0 || !TlkTouchesMe(World, From, F) || TlkDid(F, IdFrom)) { continue; }
				Fresh = T.GrudgeFresh;
				// Un parent rancunier en parle au repas, un autre se tait. Le pardon fait taire aussi.
				Mood = FMath::Clamp(TlkOne + 4 * PersonalityAt(World, From, EPersonalityAxis::Aggressiveness) + 4 * (ValueAt(World, From, ESimValue::Honour) - 50), 200, 1800);
				Mood = Mood * (TlkOne - PardonOf(World, IdFrom, F.Subject)) / TlkOne;
			}
			const FNpcRecord* S = World.FindNpc(F.Subject);
			int32 Interest = T.InterestBase;
			if (S && (S->State.Home == To.State.Home || World.OpinionsByPair.Contains(MakeOpinionPairKey(IdTo, F.Subject)))) { Interest += T.InterestKnows; }
			if (S && S->State.Job.IsValid() && S->State.Job == To.State.Job) { Interest += T.InterestTrade; }
			if (F.Type == EFactType::Sick || F.Type == EFactType::DugHole || F.Type == EFactType::BroughtSickness) { Interest += T.InterestDanger; }
			if (Kin.Is(F.Subject.Value) || (F.Object != 0 && F.Type != EFactType::DugHole && F.Type != EFactType::Sick && Kin.Is(F.Object))) { Interest += T.InterestFamily; }
			int32 Desire = (int32)((int64)D.Importance * Fresh / TlkOne * Interest / TlkOne * Mood / TlkOne);
			if (D.Opinion < 0)
			{
				if (Contempt < 0) { Contempt = EmotionLevel(World, From, EEmotion::Contempt); }
				if (Contempt > 0) { Desire += T.ContemptDesire * Contempt / FMath::Max(1, T.ContemptForce); }
			}
			if (Desire < T.DesireMin) { continue; }
			FTlkItem& I = Out.AddDefaulted_GetRef();
			I.Desire = Desire;
			I.bFromA = bFromA;
			I.Fact = F;
		}
	}

	// Peut-il le dire a cette personne ? Le coupable et sa maison n'entendent rien, sauf si on les prefere nettement a lui.
	bool TlkMaySay(const FSimWorld& World, const FNpcRecord& From, FNpcId Listener, const FSimFact& F, int32* Trust = nullptr)
	{
		const FTalkRules& T = World.Talk;
		const FFactDef& D = FactDef(F.Type);
		const FNpcRecord* L = World.FindNpc(Listener);
		if (!L) { return false; }
		if (D.Sensitivity > 0 && TlkDid(F, Listener)) { return false; }
		const int32 Mine = Trust && *Trust >= 0 ? *Trust : TrustPerMille(World, From.Identity.Id, Listener);
		if (Trust) { *Trust = Mine; }
		if (Mine < T.SpeakBase + D.Sensitivity * T.SpeakPerSensitivity / TlkOne) { return false; }
		if (D.Opinion >= 0) { return true; }
		const uint32 Guilty[2] = { F.Subject.Value, D.bBoth ? F.Object : 0 };
		for (const uint32 G : Guilty)
		{
			const FNpcRecord* C = G != 0 ? World.FindNpc(FNpcId(G)) : nullptr;
			if (!C || C->State.Home != L->State.Home || !C->State.Home.IsValid()) { continue; }
			if (C->Identity.Id == From.Identity.Id) { return false; }     // sa propre faute, chez lui : il se tait
			if (GetOpinion(World, From.Identity.Id, Listener, World.Now) < GetOpinion(World, From.Identity.Id, C->Identity.Id, World.Now) + T.PreferListener) { return false; }
		}
		return true;
	}

	void TlkPassEmotion(FSimWorld& World, FNpcId From, FNpcId To)
	{
		const FTalkRules& T = World.Talk;
		const FNpcRecord* R = World.FindNpc(From);
		if (!R || !FindMood(World, From)) { return; }
		const FSimMood M = GetMood(World, From);
		if (M.Emotion == EEmotion::Count || M.Cause == EFeelingCause::Talk || M.Cause == EFeelingCause::Contagion) { return; }   // jamais plus loin
		const int32 Pass = M.Intensity * T.PassEmotionPerMille / TlkOne;
		if (Pass < T.PassEmotionMin || GetOpinion(World, To, From, World.Now) < T.PassEmotionOpinion) { return; }
		// On monte jusqu'a cette force, pas au-dela : le meme ami triste vu dix jours de suite ne rend pas dix fois plus triste.
		const FNpcRecord* L = World.FindNpc(To);
		int32 Have = 0;
		if (const FSimMoodRecord* Mood = FindMood(World, To))
		{
			for (const FSimFeeling& F : Mood->Slots) { if (F.Type == M.Emotion && F.Cause == EFeelingCause::Talk) { Have = FeelingIntensity(World, *L, F, World.Now); } }
		}
		if (Have < Pass) { AddFeeling(World, To, M.Emotion, (Pass - Have) * TlkOne / (TlkOne - Have), EFeelingCause::Talk, From.Value); }
	}

	// Demander pardon a sa victime : une fois. Elle peut refuser.
	void TlkApologise(FSimWorld& World, FNpcId From, FNpcId To)
	{
		const FNpcRecord& Me = *World.FindNpc(From);
		bool bFault = false;
		for (const FSimFact& F : FactsOf(World, From))
		{
			bFault |= F.Subject == From && F.Object == To.Value && FactDef(F.Type).Opinion < 0 && !FactDef(F.Type).bBoth;
		}
		if (!bFault) { return; }
		const int32 Row = TlkPardonIndex(World, To, From);
		if (Row != INDEX_NONE && World.Pardons[Row].bApologised) { return; }
		const int32 Want = 300 + EmotionLevel(World, Me, EEmotion::Guilt) / 2 + 3 * (ValueAt(World, Me, ESimValue::Honour) - 50) + 2 * PersonalityAt(World, Me, EPersonalityAxis::Loyalty)
			- 3 * PersonalityAt(World, Me, EPersonalityAxis::Aggressiveness) + 2 * GetOpinion(World, From, To, World.Now);
		if (Want < 500) { return; }
		const FNpcRecord& Victim = *World.FindNpc(To);
		TlkPardonRow(World, To, From).bApologised = 1;
		++World.TalkStats.Apologies;
		const int32 Accept = 500 + 5 * GetOpinion(World, To, From, World.Now) + 3 * (ValueAt(World, Victim, ESimValue::Faith) - 50) - 3 * PersonalityAt(World, Victim, EPersonalityAxis::Aggressiveness);
		if (Accept < 400) { return; }
		++World.TalkStats.Accepted;
		Forgive(World, To, From, World.Talk.ForgiveApology);
	}
}

const FFactDef& FactDef(EFactType Type) { return TlkDefs[(int32)Type < (int32)EFactType::Count ? (int32)Type : 0]; }

bool TalkOn(const FSimWorld& World) { return World.Talk.bEnabled && World.Bond.bEnabled && World.bDailyLifeEnabled; }

uint32 PackFactCell(FIntPoint M)
{
	const int32 X = FMath::FloorToInt32((double)M.X / TlkCellMeters), Y = FMath::FloorToInt32((double)M.Y / TlkCellMeters);
	return ((uint32)(uint16)(int16)X << 16) | (uint32)(uint16)(int16)Y;
}

FIntPoint UnpackFactCell(uint32 Cell) { return FIntPoint((int32)(int16)(Cell >> 16) * TlkCellMeters, (int32)(int16)(Cell & 0xFFFF) * TlkCellMeters); }

// =====================================================================
//  Lire
// =====================================================================
TConstArrayView<FSimFact> FactsOf(const FSimWorld& World, FNpcId Id)
{
	const int32* At = World.IndexById.Find(Id.Value);
	return At && World.Facts.IsValidIndex(*At) ? TConstArrayView<FSimFact>(World.Facts[*At]) : TConstArrayView<FSimFact>();
}

const FSimFact* FindFact(const FSimWorld& World, FNpcId Holder, EFactType Type, FNpcId Subject, uint32 Object)
{
	for (const FSimFact& F : FactsOf(World, Holder))
	{
		if (F.Type != Type) { continue; }
		const bool bDirect = F.Subject == Subject && (Object == 0 || TlkSameObject(Type, F.Object, Object));
		const bool bSwapped = FactDef(Type).bBoth && F.Object == Subject.Value && (Object == 0 || F.Subject.Value == Object);
		if (bDirect || bSwapped) { return &F; }
	}
	return nullptr;
}

int32 FactDay(const FNpcRecord& Holder, const FSimFact& F) { return TlkBirthDay(Holder) + F.DayFromBirth; }

int32 ReputationValue(const FSimWorld& World, const FNpcRecord& Holder, FNpcId Target, FSimTime Now)
{
	const int32 At = TlkIndex(World, Holder);
	if (!World.FactMask.IsValidIndex(At) || !(World.FactMask[At] & TlkMaskBit(Target.Value)) || !TalkOn(World)) { return 0; }   // appele des dizaines de millions de fois
	const FTalkRules& T = World.Talk;
	const FNpcId Me = Holder.Identity.Id;
	const int32 Today = (int32)(Now / SimTime::Day);
	int64 Good = 0, Bad = 0;                                        // en milliemes de point
	for (const FSimFact& F : World.Facts[At])                       // 24 lignes contigues au plus
	{
		if (F.Subject != Target && F.Object != Target.Value) { continue; }
		if (!TlkDid(F, Target)) { continue; }
		const FFactDef& D = FactDef(F.Type);
		// Ce qui M'est arrive a deja sa raison stockee (service recu, rancune de terre, refus) : ne pas le compter deux fois.
		if (D.Opinion == 0 || (F.Object == Me.Value && F.Type != EFactType::DugHole)) { continue; }
		if (D.bFamilyOnly && !TlkTouchesMe(World, Holder, F)) { continue; }
		int64 V = (int64)D.Opinion * F.Certainty() * (TlkOne - T.RelayLoss * F.Relays()) / TlkOne * TlkLeftPerMille(Holder, F, Today) / TlkOne;
		if (D.Value != ESimValue::Count) { V = V * ValueAt(World, Holder, D.Value) / 50; }
		if (F.Type == EFactType::DugHole)
		{
			// Dans son champ, c'est bien pire.
			const FSimParcel* P = FindParcel(World, Holder.State.Home);
			const FSimLocation* Field = P ? FindLocation(World, P->Place) : nullptr;
			const FIntPoint C = UnpackFactCell(F.Object);
			if (Field && FMath::Max(FMath::Abs(Field->PositionMeters.X - C.X), FMath::Abs(Field->PositionMeters.Y - C.Y)) <= 100) { V *= T.HoleMyLandFactor; }
		}
		(V > 0 ? Good : Bad) += V;
	}
	if (Good == 0 && Bad == 0) { return 0; }
	if (Bad < 0) { Bad = Bad * (TlkOne - PardonOf(World, Me, Target)) / TlkOne; }
	return FMath::Clamp((int32)((Good + Bad) / TlkOne), T.ReputationMin, T.ReputationMax);
}

int32 TrustPerMille(const FSimWorld& World, FNpcId Listener, FNpcId Speaker)
{
	const FTalkRules& T = World.Talk;
	const int32 Liar = FindFact(World, Listener, EFactType::Lied, Speaker) ? T.LiarPenalty : 0;
	return FMath::Clamp(T.TrustBase + T.TrustPerOpinion * GetOpinion(World, Listener, Speaker, World.Now) - Liar, T.TrustMin, T.TrustMax);
}

bool KnowsSick(const FSimWorld& World, FNpcId Holder, FNpcId Patient)
{
	const FNpcRecord* R = World.FindNpc(Holder);
	const FSimFact* F = R ? FindFact(World, Holder, EFactType::Sick, Patient) : nullptr;
	return F && TlkToday(World) - FactDay(*R, *F) <= World.Talk.SickKnownDays;
}

bool KnowsSickHome(const FSimWorld& World, const FNpcRecord& Holder, FLocationId Home)
{
	const int32 Today = TlkToday(World);
	for (const FSimFact& F : FactsOf(World, Holder.Identity.Id))
	{
		if (F.Type != EFactType::Sick || Today - FactDay(Holder, F) > World.Talk.SickKnownDays) { continue; }
		const FNpcRecord* S = World.FindNpc(F.Subject);
		if (S && S->State.bAlive && S->State.Home == Home) { return true; }
	}
	return false;
}

int32 ContemptPerMille(const FSimWorld& World, const FNpcRecord& Me, FLocationId Home)
{
	const FSimMoodRecord* M = TalkOn(World) ? FindMood(World, Me.Identity.Id) : nullptr;
	if (!M) { return TlkOne; }
	for (const FSimFeeling& F : M->Slots)
	{
		if (F.Peak == 0 || F.Type != EEmotion::Contempt) { continue; }
		const FNpcRecord* O = World.FindNpc(FNpcId(F.CauseId));
		if (O && O->State.Home == Home) { return TlkOne - 400 * FeelingIntensity(World, Me, F, World.Now) / TlkOne; }
	}
	return TlkOne;
}

// =====================================================================
//  Voir
// =====================================================================
void WitnessFact(FSimWorld& World, FNpcId Witness, EFactType Type, FNpcId Subject, uint32 Object, int32 Certainty)
{
	const FNpcRecord* R = TalkOn(World) ? World.FindNpc(Witness) : nullptr;
	if (!R || !IsSimulatedNpc(*R) || !Subject.IsValid() || Certainty < World.Talk.ForgetUnder) { return; }
	const int32 Today = TlkToday(World);
	FSimFact F;
	F.Type = Type;
	F.Subject = Subject;
	F.Object = Object;
	F.Source = Witness;
	F.DayFromBirth = (uint16)FMath::Clamp(Today - TlkBirthDay(*R), 0, 65535);
	F.SetTrust(Certainty, 0);
	TlkCanon(F);
	// Il en avait entendu parler, ou l'a deja vu : maintenant il l'a vu.
	TArray<FSimFact>& Book = TlkBook(World, *R);
	for (int32 i = Book.Num() - 1; i >= 0; --i)
	{
		if (!TlkNear(World, FactDay(*R, Book[i]), Today, false)) { continue; }
		if (TlkSameAct(Book[i], F))
		{
			// Deja vu de ses yeux : au mieux il en est plus sur. La nouvelle reste LA MEME, il ne la raconte pas deux fois.
			if (TlkSeen(Book[i], Witness)) { if (F.Certainty() > Book[i].Certainty()) { Book[i].SetTrust(F.Certainty(), 0); } return; }
			Book.RemoveAt(i);
		}
		else if (TlkConflict(Book[i], F) && Certainty > Book[i].Certainty())
		{
			const FNpcId Teller = Book[i].Source;
			Book.RemoveAt(i);
			if (Teller != Witness) { TlkLearnLiar(World, Witness, Teller, Certainty); return WitnessFact(World, Witness, Type, Subject, Object, Certainty); }
		}
	}
	if (!TlkStore(World, *R, F)) { return; }
	++World.TalkStats.BornByType[(int32)Type];
	TlkRecord(World, Witness, Witness, F, Today, F, Today, F.Certainty(), F.Certainty(), 0, EDistortion::None, ETalkOutcome::Witnessed, false);
	TlkReact(World, Witness, F, Witness);
}

void WitnessHome(FSimWorld& World, FLocationId Home, EFactType Type, FNpcId Subject, uint32 Object, int32 Certainty)
{
	if (!TalkOn(World) || !Home.IsValid()) { return; }
	for (int32 i = 0; i < World.Population.Num(); ++i)              // rare : quelques fois par jour
	{
		const FNpcRecord& R = World.Population[i];
		if (IsSimulatedNpc(R) && R.State.Home == Home && R.GetAgeYears(World.Now) >= 10) { WitnessFact(World, R.Identity.Id, Type, Subject, Object, Certainty); }
	}
}

void TalkOnService(FSimWorld& World, FNpcId Owner, FNpcId Helper, int32 Weight)
{
	if (!TalkOn(World)) { return; }
	Forgive(World, Owner, Helper, World.Talk.ForgiveService);
	if (Weight < World.Talk.NotableService) { return; }
	const FNpcRecord* O = World.FindNpc(Owner);
	const FNpcRecord* H = World.FindNpc(Helper);
	if (!O || !H) { return; }
	const FLocationId Homes[2] = { O->State.Home, H->State.Home };
	WitnessHome(World, Homes[0], EFactType::Helped, Helper, Owner.Value);
	if (Homes[1] != Homes[0]) { WitnessHome(World, Homes[1], EFactType::Helped, Helper, Owner.Value); }
}

static void TlkTellKin(FSimWorld& World, FNpcId Of, EFactType Type, FNpcId Subject, uint32 Object)
{
	const FNpcRecord* R = World.FindNpc(Of);
	if (!R) { return; }
	const FNpcId Parents[2] = { R->Identity.Father, R->Identity.Mother };
	const FLocationId Home = R->State.Home;
	WitnessHome(World, Home, Type, Subject, Object);
	for (const FNpcId& P : Parents) { if (P.IsValid()) { WitnessFact(World, P, Type, Subject, Object); } }
	if (const TArray<uint32>* Kids = World.ChildrenByParent.Find(Of.Value))
	{
		const TArray<uint32> Copy = *Kids;
		for (const uint32 K : Copy) { WitnessFact(World, FNpcId(K), Type, Subject, Object); }
	}
}

void TalkOnMarriage(FSimWorld& World, FNpcId A, FNpcId B)
{
	if (!TalkOn(World)) { return; }
	TlkTellKin(World, A, EFactType::Marriage, A, B.Value);
	TlkTellKin(World, B, EFactType::Marriage, A, B.Value);
}

void TalkOnBirth(FSimWorld& World, FNpcId Child, FNpcId Mother, FNpcId Father)
{
	if (!TalkOn(World)) { return; }
	TlkTellKin(World, Mother, EFactType::Birth, Child, Mother.Value);
	TlkTellKin(World, Father, EFactType::Birth, Child, Mother.Value);
}

void TalkOnDeath(FSimWorld& World, FNpcId Dead)
{
	const int32* At = World.IndexById.Find(Dead.Value);
	if (!TalkOn(World) || !At) { return; }
	TlkTellKin(World, Dead, EFactType::Death, Dead, 0);
	if (World.Facts.IsValidIndex(*At)) { World.Facts[*At].Empty(); }   // il emporte ses secrets
}

int32 TalkOnHole(FSimWorld& World, FIntPoint Center, TConstArrayView<FSimSeenPlayer> Players)
{
	if (!TalkOn(World)) { return 0; }
	const FTalkRules& T = World.Talk;
	auto Dist = [](FIntPoint A, FIntPoint B) { return (int32)FMath::Sqrt((double)(((int64)A.X - B.X) * ((int64)A.X - B.X) + ((int64)A.Y - B.Y) * ((int64)A.Y - B.Y))); };
	const int32 Light = FMath::Max(200, SimUtility::Daylight(World.Now % SimTime::Day));
	const int32 Sight = T.HoleSightMeters * Light / TlkOne;
	int32 Accusers = 0;
	const int32 Num = World.Population.Num();
	for (int32 i = 0; i < Num; ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (!IsSimulatedNpc(R) || R.State.Activity.Type == ENpcActivity::Sleep || R.GetAgeYears(World.Now) < 5) { continue; }
		const FIntPoint Me = NpcPositionMeters(World, R, World.Now);
		FNpcId Who;
		int32 Nearest = T.HolePlayerMeters + 1, Seen = 0;
		for (const FSimSeenPlayer& P : Players)
		{
			const int32 ToHole = Dist(P.Meters, Center), ToMe = Dist(P.Meters, Me);
			if (ToMe > Sight || ToHole >= Nearest) { continue; }         // il accuse celui qu'il VOIT le plus pres du trou : peut-etre le mauvais
			Nearest = ToHole;
			Who = P.Npc;
			Seen = ToMe;
		}
		if (!Who.IsValid()) { continue; }
		WitnessFact(World, R.Identity.Id, EFactType::DugHole, Who, PackFactCell(Center), (TlkOne - 600 * Seen / FMath::Max(1, Sight)) * (500 + Light / 2) / TlkOne);
		++Accusers;
	}
	return Accusers;
}

// =====================================================================
//  Dire
// =====================================================================
bool TellFact(FSimWorld& World, FNpcId From, FNpcId To, const FSimFact& Fact, bool bLie)
{
	const FNpcRecord* R = TalkOn(World) ? World.FindNpc(From) : nullptr;
	if (!R || From == To) { return false; }
	const int32 SaidDay = FactDay(*R, Fact);
	FSimFact F = Fact;
	int32 Day = SaidDay;
	const EDistortion Distortion = TlkDistort(World, From, To, F, Day);
	World.TalkStats.Distorted += Distortion != EDistortion::None ? 1 : 0;
	++World.TalkStats.Told;
	++World.TalkStats.ToldByType[(int32)F.Type];
	return TlkHear(World, From, To, F, Day, Fact.Certainty(), Fact, SaidDay, Distortion, bLie);
}

int32 Converse(FSimWorld& World, FNpcId A, FNpcId B, int32 MaxItems, TConstArrayView<FNpcId> Hearers)
{
	const FNpcRecord* RA = TalkOn(World) ? World.FindNpc(A) : nullptr;
	const FNpcRecord* RB = RA ? World.FindNpc(B) : nullptr;
	if (!RB || A == B || !IsSimulatedNpc(*RA) || !IsSimulatedNpc(*RB)) { return 0; }
	const FTalkRules& T = World.Talk;
	++World.TalkStats.Talks;
	TArray<FTlkItem, TInlineAllocator<16>> Items;
	TlkGather(World, *RA, *RB, true, Items);
	TlkGather(World, *RB, *RA, false, Items);
	Items.Sort([](const FTlkItem& X, const FTlkItem& Y)
	{
		return X.Desire != Y.Desire ? X.Desire > Y.Desire : X.Fact.Type != Y.Fact.Type ? X.Fact.Type < Y.Fact.Type
			: X.Fact.Subject != Y.Fact.Subject ? X.Fact.Subject.Value < Y.Fact.Subject.Value : X.Fact.Object != Y.Fact.Object ? X.Fact.Object < Y.Fact.Object : X.bFromA && !Y.bFromA;
	});
	int32 Said = 0;
	int32 Rely[2] = { -1, -1 };                                     // A vers B, B vers A ; oublies des que quelqu'un apprend quelque chose
	for (const FTlkItem& I : Items)
	{
		if (Said >= MaxItems) { break; }
		const FNpcId From = I.bFromA ? A : B, To = I.bFromA ? B : A;
		const FNpcRecord& Me = *World.FindNpc(From);
		const FNpcRecord& Other = *World.FindNpc(To);
		FSimFact F = I.Fact;
		const uint64 Key = TlkToldKey(From, To, F.Type, F.Subject.Value, F.Object);
		const FFactDef& D = FactDef(F.Type);
		if (D.Opinion < 0 && TlkDid(F, From))
		{
			Rely[0] = Rely[1] = -1;                               // un mensonge ou un aveu peut tout changer
			// Une fois qu'il a choisi quoi dire de SA faute a cette personne, il s'y tient.
			int32 Known = 0;
			const ETlkWay Way = TlkOwnFault(World, Me, Other, F, TlkToday(World) - FactDay(Me, F), Known);
			if (Way == ETlkWay::Silent) { ++World.TalkStats.Silences; TlkMarkTold(World, Key); continue; }
			if (Way == ETlkWay::Lie)
			{
				TlkMarkTold(World, Key);
				const FNpcId Enemy = D.bOneAuthor ? TlkEnemy(World, From, To, F.Object) : FNpcId();
				if (F.Type == EFactType::RefusedHelp) { F.Type = EFactType::Helped; ++World.TalkStats.Embellished; }        // embellir : « je l'ai aide »
				else if (Enemy.IsValid()) { F.Subject = Enemy; ++World.TalkStats.Accused; }                                    // accuser
				else if (Known >= 500)
				{
					// Nier : il n'y a rien a retenir pour qui ne savait rien. Qui savait compare les deux versions.
					++World.TalkStats.Denied;
					TlkScene(World, Me, I.bFromA, F, true);
					++World.TalkStats.Lies;
					++Said;
					TArray<FSimFact>& Book = TlkBook(World, Other);
					const int32 Trust = TrustPerMille(World, To, From);
					for (FSimFact& M : Book)
					{
						if (!TlkSameAct(M, F)) { continue; }
						const int32 C = M.Certainty();
						TlkRecord(World, From, To, F, FactDay(Me, F), M, FactDay(Other, M), TlkOne, C, 1, EDistortion::None, ETalkOutcome::Denied, true);
						if (TlkSeen(M, To) || C > T.SureOver) { TlkLearnLiar(World, To, From, C); }
						else if (Trust * T.RelayPerMille / TlkOne > C) { M.SetTrust(C * (TlkOne - T.LoserPerMille) / TlkOne, M.Relays()); }
						break;
					}
					continue;
				}
				else { ++World.TalkStats.Silences; continue; }
				++World.TalkStats.Lies;
				++Said;
				F.SetTrust(TlkOne, 0);
				TlkScene(World, Me, I.bFromA, F);
				TellFact(World, From, To, F, true);
				continue;
			}
			++World.TalkStats.Truths;
		}
		bool bMay = TlkMaySay(World, Me, To, F, &Rely[I.bFromA ? 0 : 1]);
		// Les oreilles autour : le seuil doit etre passe pour chacune.
		for (int32 h = 0; h < Hearers.Num() && bMay && D.Sensitivity > 0; ++h) { bMay = Hearers[h] == A || Hearers[h] == B || TlkMaySay(World, Me, Hearers[h], F); }
		if (!bMay) { ++World.TalkStats.Withheld; continue; }
		TlkMarkTold(World, Key);
		++Said;
		TlkScene(World, Me, I.bFromA, F);
		TellFact(World, From, To, F);
		Rely[0] = Rely[1] = -1;
	}
	// La terre : la croyance reste dans FSimHouseBelief. On n'en parle que l'annee ou il s'est passe quelque chose.
	if (Said < MaxItems && RA->State.Home != RB->State.Home)
	{
		const FSimHouseBelief* BA = FindBelief(World, RA->State.Home);
		const FSimHouseBelief* BB = FindBelief(World, RB->State.Home);
		if (((BA && BA->YearFlags) || (BB && BB->YearFlags))
			&& TlkMarkTold(World, TlkToldKey(FNpcId(FMath::Min(A.Value, B.Value)), FNpcId(FMath::Max(A.Value, B.Value)), EFactType::None, (uint32)(World.Now / SimTime::Year), 0)))
		{
			BeliefTalk(World, A, B);
			if (World.bSceneOpen && World.Scenes.Num() > 0) { World.Scenes.Last().bLand = true; }
			++Said;
		}
	}
	TlkApologise(World, A, B);
	TlkApologise(World, B, A);
	TlkPassEmotion(World, A, B);
	TlkPassEmotion(World, B, A);
	return Said;
}

void TalkOnEncounter(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
{
	if (!TalkOn(World)) { return; }
	const FTalkRules& T = World.Talk;
	const int32 L = (int32)Where.Value - 1;
	TArray<FNpcId, TInlineAllocator<8>> Around;
	if (Where.IsValid() && World.OccupantsOfLocation.IsValidIndex(L))
	{
		for (const FSimOccupant& O : World.OccupantsOfLocation[L])
		{
			if (O.Id == A || O.Id == B || !World.Population.IsValidIndex(O.Index)) { continue; }
			const FNpcRecord& X = World.Population[O.Index];
			// Le type d'activite compte : sans lui, celui qui reste sur place a faire autre chose etait temoin, sauf apres un chargement.
			if (IsSharingPlace(X, Where, World.Now) && X.State.Activity.Arrive <= World.Now) { Around.Add(O.Id); }
			if (Around.Num() >= World.Bond.MaxScan) { break; }
		}
	}
	const FSimCourtship* C = World.Courtships.Num() > 0 ? FindCourtship(World, A) : nullptr;
	if (C && (C->A == B || C->B == B) && C->Kind != (uint8)ECourtshipKind::Courting)
	{
		const EFactType Type = C->Kind == (uint8)ECourtshipKind::Affair ? EFactType::Affair : EFactType::UnrecognisedCouple;
		const bool bNight = SimUtility::Daylight(World.Now % SimTime::Day) < 300;
		for (const FNpcId& W : Around)
		{
			if (TlkDraw(World, 4, W.Value, MakeOpinionPairKey(A, B), (uint64)World.Now, 999) >= T.AffairSeenPerMille) { continue; }
			FNpcId Who = A;
			if (bNight && TlkDraw(World, 5, W.Value, MakeOpinionPairKey(A, B), (uint64)World.Now, 999) < T.NightMistakePerMille)
			{
				const FNpcId Other = TlkLookalike(World, A, W, FNpcId(), B.Value, (int32)(World.Now % 997));
				if (Other.IsValid()) { Who = Other; }
			}
			++World.TalkStats.AffairsSeen;
			WitnessFact(World, W, Type, Who, B.Value, bNight ? T.NightCertainty : 900);
		}
	}
	// On voit que l'autre est malade.
	if (World.Illnesses.Num() > 0)
	{
		const FNpcId Pair[2] = { A, B };
		for (int32 i = 0; i < 2; ++i)
		{
			if (const FSimIllness* I = FindVisibleIllness(World, Pair[i])) { const uint32 Disease = I->Disease + 1u; WitnessFact(World, Pair[1 - i], EFactType::Sick, Pair[i], Disease); }
		}
	}
	// Phase 8D : un joueur a portee de voix est une oreille de plus. Les temoins d'une liaison, plus haut, restent des habitants.
	const FNpcRecord* RA = World.PlayersNear.Num() > 0 || T.bRecordScenes ? World.FindNpc(A) : nullptr;
	if (RA)
	{
		const FIntPoint Meters = NpcPositionMeters(World, *RA, World.Now);
		for (const FSimSeenPlayer& P : World.PlayersNear)
		{
			const FIntPoint D = P.Meters - Meters;
			if (D.X * D.X + D.Y * D.Y <= T.HearMeters * T.HearMeters) { Around.Add(P.Npc); }
		}
		TlkOpenScene(World, A, B, Where, Meters);
	}
	Converse(World, A, B, Where.IsValid() ? T.MaxItems : T.MaxItemsCrossing, Around);
	World.bSceneOpen = false;
}

void SetPlayersNear(FSimWorld& World, TConstArrayView<FSimSeenPlayer> Players)
{
	World.PlayersNear.Reset();
	World.PlayersNear.Append(Players.GetData(), Players.Num());
	World.PlayersNear.Sort([](const FSimSeenPlayer& A, const FSimSeenPlayer& B) { return A.Npc.Value < B.Npc.Value; });
}

bool MaySayBefore(const FSimWorld& World, FNpcId From, FNpcId Listener, const FSimFact& Fact)
{
	const FNpcRecord* Me = World.FindNpc(From);
	// Un grief contre celui qui ecoute : on ne le dit pas devant lui, meme si le sujet n'est pas secret.
	if (!Me || (FactDef(Fact.Type).Opinion < 0 && TlkDid(Fact, Listener))) { return false; }
	return TlkMaySay(World, *Me, Listener, Fact);
}

bool ForceTalk(FSimWorld& World, FNpcId A, FNpcId B, FIntPoint Meters)
{
	const FNpcRecord* RA = TalkOn(World) ? World.FindNpc(A) : nullptr;
	const FNpcRecord* RB = RA ? World.FindNpc(B) : nullptr;
	if (!RB || A == B || !IsSimulatedNpc(*RA) || !IsSimulatedNpc(*RB)) { return false; }
	TlkOpenScene(World, A, B, FLocationId(), Meters);
	TArray<FNpcId, TInlineAllocator<4>> Ears;
	for (const FSimSeenPlayer& P : World.PlayersNear) { Ears.Add(P.Npc); }
	Converse(World, A, B, World.Talk.MaxItems, Ears);
	World.bSceneOpen = false;
	return true;
}

void TalkVillageDay(FSimWorld& World)
{
	if (!TalkOn(World)) { return; }
	const int32 Today = TlkToday(World);
	// Une maladie qui vient de se declarer : la maison le voit.
	const TArray<FSimIllness> Sick = World.Illnesses;
	for (const FSimIllness& I : Sick)
	{
		const FNpcRecord* R = World.FindNpc(I.Npc);
		const int32 Shown = I.StartMinute + World.Health.Diseases[I.Disease].IncubationDays * 24 * 60, Now = (int32)(World.Now / 60);
		if (R && Now >= Shown && Now - Shown < 24 * 60) { WitnessHome(World, R->State.Home, EFactType::Sick, I.Npc, I.Disease + 1u); }
	}
	if (SimCalendar::ToDate(World.Now).DayOfMonth != 1) { return; }
	World.Told.RemoveAll([&World, Today](const FSimTold& X) { return Today - X.Day > World.Talk.ToldDays; });
	World.Pardons.RemoveAll([&World](const FSimPardon& P)
	{
		const FNpcRecord* H = World.FindNpc(P.Holder);
		const FNpcRecord* X = World.FindNpc(P.Target);
		return !H || !X || !H->State.bAlive || !X->State.bAlive;
	});
	RebuildTalkDerived(World);
}

// =====================================================================
//  Pardonner
// =====================================================================
int32 PardonOf(const FSimWorld& World, FNpcId Holder, FNpcId Target)
{
	const int32 At = TlkPardonIndex(World, Holder, Target);
	return At != INDEX_NONE ? World.Pardons[At].PerMille : 0;
}

void Forgive(FSimWorld& World, FNpcId Holder, FNpcId Target, int32 PerMille)
{
	if (!TalkOn(World) || PerMille <= 0 || Holder == Target) { return; }
	bool bGrudge = false, bMurder = false;
	for (const FSimFact& F : FactsOf(World, Holder))
	{
		if (FactDef(F.Type).Opinion < 0 && TlkDid(F, Target)) { bGrudge = true; bMurder |= F.Type == EFactType::Killed; }
	}
	const TArray<int32>* Lines = World.OpinionsByPair.Find(MakeOpinionPairKey(Holder, Target));
	if (Lines) { for (const int32 P : *Lines) { bGrudge |= World.Opinions[P].BaseValue < 0 && !World.Opinions[P].IsExpired(World.Now); } }
	if (!bGrudge) { return; }
	if (bMurder) { PerMille /= FMath::Max(1, World.Talk.ForgiveMurderDivisor); }
	if (Lines)
	{
		for (const int32 P : *Lines)
		{
			FOpinionModifier& M = World.Opinions[P];
			if (M.BaseValue < 0) { M.BaseValue = (int16)(M.BaseValue - M.BaseValue * PerMille / TlkOne); }
		}
	}
	FSimPardon& Row = TlkPardonRow(World, Holder, Target);
	Row.PerMille = (uint16)FMath::Min(TlkOne, Row.PerMille + (TlkOne - Row.PerMille) * PerMille / TlkOne);
	++World.TalkStats.Forgiven;
}

// =====================================================================
//  Derive, verification, debug, sauvegarde
// =====================================================================
void RebuildTalkDerived(FSimWorld& World)
{
	World.ToldKeys.Reset();
	for (const FSimTold& T : World.Told) { World.ToldKeys.Add(T.Key); }
	World.FactMask.Reset();
	for (int32 i = 0; i < World.Facts.Num(); ++i) { TlkRefreshMask(World, i); }
}

bool ValidateTalk(const FSimWorld& World, FString& OutError)
{
	if (World.Facts.Num() > World.Population.Num()) { OutError = TEXT("Plus de carnets que d'habitants"); return false; }
	for (int32 i = 0; i < World.Facts.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (World.Facts[i].Num() > World.Talk.MaxFacts) { OutError = FString::Printf(TEXT("Carnet de %u : %d faits"), R.Identity.Id.Value, World.Facts[i].Num()); return false; }
		for (const FSimFact& F : World.Facts[i])
		{
			const bool bSelf = F.Source == R.Identity.Id;
			if (F.Type == EFactType::None || (int32)F.Type >= (int32)EFactType::Count || !World.FindNpc(F.Subject) || !World.FindNpc(F.Source) || F.Certainty() == 0
				|| (!bSelf && F.Relays() == 0) || FactDay(R, F) > TlkToday(World) + 1)
			{
				OutError = FString::Printf(TEXT("Carnet de %u : fait %d sans sens (sujet %u, source %u, certitude %d, relais %d)"), R.Identity.Id.Value, (int32)F.Type, F.Subject.Value, F.Source.Value, F.Certainty(), F.Relays());
				return false;
			}
		}
	}
	for (int32 i = 1; i < World.Pardons.Num(); ++i) { if (TlkPardonKey(World.Pardons[i - 1]) >= TlkPardonKey(World.Pardons[i])) { OutError = TEXT("Pardons mal tries"); return false; } }
	return true;
}

FString DescribeTalk(const FSimWorld& World)
{
	const FTalkStats& S = World.TalkStats;
	int64 Facts = 0;
	int32 Full = 0, Holders = 0;
	for (const TArray<FSimFact>& B : World.Facts) { Facts += B.Num(); Holders += B.Num() > 0 ? 1 : 0; Full += B.Num() >= World.Talk.MaxFacts ? 1 : 0; }
	FString Text = FString::Printf(TEXT("Paroles : %lld conversations, %lld nouvelles dites, %lld tues ; deformees %lld, confirmees %lld, echos %lld ; %lld faits chez %d habitants (%d carnets pleins), %d octets par habitant"),
		(long long)S.Talks, (long long)S.Told, (long long)S.Withheld, (long long)S.Distorted, (long long)S.Confirmed, (long long)S.Echoes, (long long)Facts, Holders, Full,
		Holders > 0 ? (int32)(Facts * sizeof(FSimFact) / Holders) : 0);
	for (int32 t = 1; t < (int32)EFactType::Count; ++t)
	{
		if (S.BornByType[t] > 0) { Text += FString::Printf(TEXT("\n  %s : vu %lld, dit %lld"), TlkDefs[t].Name, (long long)S.BornByType[t], (long long)S.ToldByType[t]); }
	}
	Text += FString::Printf(TEXT("\n  Sa propre faute : avouee %d, tue %d, mensonges %d (embellir %d, accuser %d, nier %d) ; menteurs decouverts %d"),
		S.Truths, S.Silences, S.Lies, S.Embellished, S.Accused, S.Denied, S.LiarsFound);
	Text += FString::Printf(TEXT("\n  Liaisons : %d commencees, %d finies (%lld pour mille des couples par an), vues %d fois ; conjoints au courant %d, dont a tort %d"),
		S.Affairs, S.AffairsEnded, S.CoupleMonths > 0 ? (long long)(12000 * (int64)S.Affairs / S.CoupleMonths) : 0ll, S.AffairsSeen, S.SpousesTold, S.FalseJealousy);
	Text += FString::Printf(TEXT("\n  Tentations (personnes x mois) : %lld mal maries, %lld attires, %lld estimes en retour, %lld passent les freins ; meilleure estime mutuelle %d"),
		(long long)S.Temptation[0], (long long)S.Temptation[1], (long long)S.Temptation[2], (long long)S.Temptation[3], S.TemptationBest);
	Text += FString::Printf(TEXT("\n  Rancunes de famille apprises %d ; pardons %d ; excuses %d, acceptees %d ; coupables designes de la maladie %d"), S.Grudges, S.Forgiven, S.Apologies, S.Accepted, S.Culprits);
	return Text;
}

// La verite a cote, quand la simulation la connait : pour la fiche de debug SEULEMENT.
static FString TlkTruth(const FSimWorld& World, const FSimFact& F)
{
	if (F.Type == EFactType::Affair || F.Type == EFactType::UnrecognisedCouple)
	{
		const FSimCourtship* C = FindCourtship(World, F.Subject);
		return C && (C->A.Value == F.Object || C->B.Value == F.Object) && C->Kind != (uint8)ECourtshipKind::Courting ? TEXT("vrai en ce moment") : TEXT("rien de tel en ce moment");
	}
	if (F.Type == EFactType::Sick) { return FindVisibleIllness(World, F.Subject) ? TEXT("vrai") : TEXT("gueri, mort ou faux"); }
	if (F.Type == EFactType::Death) { const FNpcRecord* R = World.FindNpc(F.Subject); return R && R->State.bAlive ? TEXT("FAUX, il vit") : TEXT("vrai"); }
	if (F.Type == EFactType::Marriage)
	{
		const FNpcRecord* R = World.FindNpc(F.Subject);
		return R && R->State.Spouse.Value == F.Object ? TEXT("vrai") : TEXT("plus maries, ou FAUX");
	}
	if (F.Type == EFactType::BroughtSickness) { return TEXT("une croyance"); }
	const FSimFact* Own = FindFact(World, F.Subject, F.Type, F.Subject, F.Object);
	return Own && Own->Source == F.Subject ? TEXT("vrai, il le sait lui-meme") : TEXT("aucune trace chez lui");
}

FString FormatFact(const FSimWorld& World, const FNpcRecord& Holder, const FSimFact& F)
{
	const int32 Day = FactDay(Holder, F);
	FString What = F.Type == EFactType::DugHole ? FString::Printf(TEXT(" (%d m, %d m)"), UnpackFactCell(F.Object).X, UnpackFactCell(F.Object).Y)
		: F.Type == EFactType::Sick || F.Type == EFactType::BroughtSickness ? FString::Printf(TEXT(" (%s)"), World.Health.Diseases.IsValidIndex((int32)F.Object - 1) ? World.Health.Diseases[F.Object - 1].Name : TEXT("?"))
		: F.Object != 0 && F.Type != EFactType::AteSeeds ? FString::Printf(TEXT(" %u"), F.Object) : FString();
	return FString::Printf(TEXT("%u %s%s, an %d jour %d ; %s ; certitude %d, relais %d ; %s"), F.Subject.Value, FactDef(F.Type).Name, *What,
		Day / SimCalendar::DaysPerYear, Day % SimCalendar::DaysPerYear, TlkSeen(F, Holder.Identity.Id) ? TEXT("il l'a vu") : F.Source == Holder.Identity.Id ? TEXT("il le suppose") : *FString::Printf(TEXT("dit par %u"), F.Source.Value),
		F.Certainty(), F.Relays(), *TlkTruth(World, F));
}

FString FormatTalkSheet(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	const TConstArrayView<FSimFact> Book = FactsOf(World, Id);
	FString Text = FString::Printf(TEXT("  Ce qu'il sait : %d faits"), Book.Num());
	if (R) { for (const FSimFact& F : Book) { Text += TEXT("\n    ") + FormatFact(World, *R, F); } }
	return Text;
}

FString FormatRumour(const FSimWorld& World, EFactType Type, FNpcId Subject, uint32 Object)
{
	FString Text = FString::Printf(TEXT("Rumeur : %u %s %u"), Subject.Value, FactDef(Type).Name, Object);
	TArray<const FNpcRecord*> Holders;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && FindFact(World, R.Identity.Id, Type, Subject, Object)) { Holders.Add(&R); } }
	TSet<uint32> Done;
	// Parcours en profondeur depuis les temoins ; un porteur dont la source a oublie part d'une racine.
	TFunction<void(const FNpcRecord&, int32)> Print = [&](const FNpcRecord& R, int32 Depth)
	{
		if (Done.Contains(R.Identity.Id.Value)) { return; }
		Done.Add(R.Identity.Id.Value);
		Text += TEXT("\n  ") + FString::ChrN(2 * FMath::Min(Depth, 20), TEXT(' ')) + FString::Printf(TEXT("%u : "), R.Identity.Id.Value) + FormatFact(World, R, *FindFact(World, R.Identity.Id, Type, Subject, Object));
		for (const FNpcRecord* O : Holders) { if (FindFact(World, O->Identity.Id, Type, Subject, Object)->Source == R.Identity.Id) { Print(*O, Depth + 1); } }
	};
	for (const FNpcRecord* R : Holders) { if (FindFact(World, R->Identity.Id, Type, Subject, Object)->Source == R->Identity.Id) { Print(*R, 0); } }
	for (const FNpcRecord* R : Holders) { Print(*R, 0); }
	int32 Shown = 0;
	for (const FSimTalkRecord& L : World.TalkLog)
	{
		if (L.Type != Type || L.Distortion == EDistortion::None || (L.SaidSubject != Subject && L.HeardSubject != Subject) || ++Shown > 20) { continue; }
		Text += FString::Printf(TEXT("\n  deforme par %u en parlant a %u : (%u, %u, jour %d) devient (%u, %u, jour %d)"), L.From.Value, L.To.Value, L.SaidSubject.Value, L.SaidObject, L.SaidDay, L.HeardSubject.Value, L.HeardObject, L.HeardDay);
	}
	return Text + FString::Printf(TEXT("\n  %d porteurs"), Holders.Num());
}

FString ListRumours(const FSimWorld& World, int32 Max)
{
	struct FRow { EFactType Type; uint32 Subject; uint32 Object; int32 Count; int32 Relays; };
	TArray<FRow> Rows;
	TMap<uint64, int32> At;                                          // recherche seulement
	for (int32 i = 0; i < World.Facts.Num(); ++i)
	{
		for (const FSimFact& F : World.Facts[i])
		{
			const uint64 Key = SimSeed::Combine(((uint64)F.Subject.Value << 32) | F.Object, (uint64)F.Type);
			int32* Found = At.Find(Key);
			if (!Found) { Found = &At.Add(Key, Rows.Add({ F.Type, F.Subject.Value, F.Object, 0, 0 })); }
			++Rows[*Found].Count;
			Rows[*Found].Relays = FMath::Max(Rows[*Found].Relays, F.Relays());
		}
	}
	Rows.StableSort([](const FRow& A, const FRow& B) { return A.Count > B.Count; });
	FString Text = TEXT("Ce qui se raconte (VoxelAI.Rumour type sujet objet pour l'arbre) :");
	for (int32 i = 0; i < FMath::Min(Max, Rows.Num()); ++i)
	{
		Text += FString::Printf(TEXT("\n  %d %u %u : « %s », %d porteurs, jusqu'a %d relais"), (int32)Rows[i].Type, Rows[i].Subject, Rows[i].Object, FactDef(Rows[i].Type).Name, Rows[i].Count, Rows[i].Relays);
	}
	return Text;
}

FArchive& operator<<(FArchive& Ar, FSimFact& F)
{
	Ar << F.Subject; Ar << F.Object; Ar << F.Source; Ar << F.DayFromBirth; Ar << F.Type; Ar << F.Trust;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimPardon& P)
{
	Ar << P.Holder; Ar << P.Target; Ar << P.PerMille; Ar << P.bApologised;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimTold& T)
{
	Ar << T.Key; Ar << T.Day;
	return Ar;
}
