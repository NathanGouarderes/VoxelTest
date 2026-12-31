#include "Sim/SimFaith.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimArchive.h"
#include "Catalog/SimCatalog.h"
#include "Random/SimSeed.h"
#include "Dom/JsonObject.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimFaith, Log, All);

// Phase 11A : les ecoles, la foi de chacun, expliquer, changer. Le clerge et le lieu sacre : SimCult.cpp. Noms prefixes "Fth".
namespace
{
	constexpr int32 FthOne = 1000;
	int32 FthToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 FthDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Faith), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	int32 FthIndex(const FSimWorld& World, const FNpcRecord& R)
	{
		const UPTRINT Base = (UPTRINT)World.Population.GetData(), At = (UPTRINT)&R;
		if (At >= Base && At < Base + (UPTRINT)World.Population.Num() * sizeof(FNpcRecord)) { return (int32)((At - Base) / sizeof(FNpcRecord)); }
		const int32* i = World.IndexById.Find(R.Identity.Id.Value);
		return i ? *i : INDEX_NONE;
	}

	FSimFaith* FthOf(FSimWorld& World, FNpcId Id)
	{
		const int32* i = World.IndexById.Find(Id.Value);
		return i && World.Faiths.IsValidIndex(*i) ? &World.Faiths[*i] : nullptr;
	}

	const TCHAR* const FthTabooKeys[] = { TEXT("None"), TEXT("Drink"), TEXT("StrikeFirst"), TEXT("ClearLand"), TEXT("Beg"), TEXT("InformOnFriend"), TEXT("FalseWitness"),
		TEXT("WorkRestDay"), TEXT("LendForGain"), TEXT("RefuseHelp"), TEXT("BreakContract"), TEXT("WelcomeBearer") };
	static_assert(UE_ARRAY_COUNT(FthTabooKeys) == (int32)ETaboo::Count, "une cle par interdit");
	const TCHAR* const FthExplainKeys[] = { TEXT("Natural"), TEXT("Magic"), TEXT("Fault"), TEXT("Balance"), TEXT("Trial"), TEXT("Culprit"), TEXT("Abandoned") };
	static_assert(UE_ARRAY_COUNT(FthExplainKeys) == (int32)EExplain::Count, "une cle par explication");
	const TCHAR* const FthTraitKeys[] = { TEXT("Courage"), TEXT("Ambition"), TEXT("Sociability"), TEXT("Aggressiveness"), TEXT("Honesty"), TEXT("Curiosity"), TEXT("Discipline"), TEXT("Loyalty") };
	static_assert(UE_ARRAY_COUNT(FthTraitKeys) == (int32)EPersonalityAxis::Count, "une cle par axe");
	struct FFthLean { const TCHAR* Key; EActivityOption Option; };
	const FFthLean FthLeans[] = { { TEXT("Craft"), EActivityOption::Craft }, { TEXT("Field"), EActivityOption::Field }, { TEXT("Help"), EActivityOption::Help },
		{ TEXT("Relax"), EActivityOption::Relax }, { TEXT("Idle"), EActivityOption::Idle }, { TEXT("Visit"), EActivityOption::Visit }, { TEXT("Mourn"), EActivityOption::Mourn } };

	int32 FthHabit(const FSimWorld& World, const FNpcRecord& R)
	{
		return FMath::Clamp((R.GetAgeYears(World.Now) - 14) * World.FaithRules.HabitPerYear, 0, World.FaithRules.HabitMax);
	}

	bool FthIsClergy(const FSimWorld& World, const FNpcRecord& R)
	{
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		return Job && Job->bClergy;
	}

	// Il ne croit plus. Le cacher n'a d'interet que la ou l'on juge, ou s'il a une charge a perdre.
	void FthLoseBelief(FSimWorld& World, FNpcId Id)
	{
		FSimFaith* F = FthOf(World, Id);
		const FNpcRecord* R = World.FindNpc(Id);
		const FSchoolDef* Was = F ? SchoolDef(World, F->School) : nullptr;
		if (!F || !R || !Was) { return; }
		const bool bClergy = FthIsClergy(World, *R);
		const FNpcId Priest = FindClergy(World);
		const FNpcRecord* P = Priest.IsValid() ? World.FindNpc(Priest) : nullptr;
		const int32 Gaze = IsCivilised(World) ? 0 : 100 + World.Cult.DominantShare / 4 + (P ? FMath::Max(0, PersonalityAt(World, *P, EPersonalityAxis::Aggressiveness)) * 2 : 0);
		const int32 Lie = 250 + 2 * PersonalityAt(World, *R, EPersonalityAxis::Honesty) + 2 * PersonalityAt(World, *R, EPersonalityAxis::Courage);
		F->School = FaithSchool::None;
		F->Flags &= (uint8)~(FaithFlag::Bearer | FaithFlag::Pupil);
		if (bClergy || (Gaze > 0 && Gaze > Lie))                   // personne ne juge : rien a cacher, meme pour un menteur
		{
			F->Flags |= FaithFlag::Pretends;
			++World.FaithStats.Pretenders;
			const FSimJobDef* Job = FindJob(World, R->State.Job);
			World.FaithStats.Pretender = FString::Printf(TEXT("jour %d : %u (%s, %d ans) ne croit plus a %s, foi %d. Il le cache : peur du regard %d, poids du mensonge %d%s."), FthToday(World), Id.Value,
				Job ? *Job->Name : TEXT("sans metier"), R->GetAgeYears(World.Now), *Was->Id.ToString(), F->Faith, Gaze, Lie, bClergy ? TEXT(" ; il a une charge a perdre") : TEXT(""));
			return;
		}
		if (!IsCivilised(World)) { WitnessHome(World, R->State.Home, EFactType::Unbeliever, Id, 0); }
	}

	// Celui qu'il admire le plus parmi ses proches, d'une autre ecole.
	FNpcId FthAdmired(const FSimWorld& World, FNpcId Id, int32& OutOpinion)
	{
		OutOpinion = 0;
		FNpcId Best;
		const int32* Me = World.IndexById.Find(Id.Value);
		if (!Me || !World.Faiths.IsValidIndex(*Me) || !World.CloseOfIndex.IsValidIndex(*Me)) { return Best; }
		for (const FSimLinkRef& L : World.CloseOfIndex[*Me].Link)
		{
			if (!World.Faiths.IsValidIndex(L.Target)) { continue; }
			const FSimFaith& O = World.Faiths[L.Target];
			const FNpcRecord& R = World.Population[L.Target];
			if (O.School == World.Faiths[*Me].School || !SchoolDef(World, O.School) || O.Faith < 50 || !IsSimulatedNpc(R)) { continue; }
			const int32 Opinion = GetOpinion(World, Id, R.Identity.Id, World.Now);
			if (Opinion > OutOpinion || (Opinion == OutOpinion && Best.IsValid() && R.Identity.Id.Value < Best.Value)) { OutOpinion = Opinion; Best = R.Identity.Id; }
		}
		return Best;
	}

	void FthCount(FSimWorld& World)
	{
		int32 Same = 0, All = 0;
		for (int32 i = 0; i < World.Faiths.Num() && i < World.Population.Num(); ++i)
		{
			if (!IsSimulatedNpc(World.Population[i])) { continue; }
			++All;
			Same += World.Faiths[i].School == World.Cult.Dominant ? 1 : 0;
		}
		World.Cult.DominantShare = All > 0 ? Same * FthOne / All : 0;
	}

	uint8 FthPotential(const FSimWorld& World, uint64 Seed)   // le produit de deux tirages : beaucoup de petits, peu de grands
	{
		return (uint8)(FthDraw(World, 1, Seed, 1, 100) * FthDraw(World, 1, Seed, 2, 100) / 100);
	}

	// Les nouveau-nes, et ceux que la population a gagnes depuis hier.
	void FthNewcomers(FSimWorld& World)
	{
		for (int32 i = World.Faiths.Num(); i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			FSimFaith F;
			F.Faith = (uint8)FMath::Clamp(BirthValue(World, R, ESimValue::Faith), 0, 100);
			F.Potential = FthPotential(World, R.Identity.Seed);
			if (World.Legends.bSeeded)                             // phase 11D : l'energie vient des parents
			{
				const FSimFaith* M = FthOf(World, R.Identity.Mother);
				const FSimFaith* D = FthOf(World, R.Identity.Father);
				const uint64 Seed = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Legend), R.Identity.Seed);
				F.Potential = (uint8)(M && D ? BornPotential(World.LegendRules, M->Potential, D->Potential, Seed) : SettledPotential(World.LegendRules, Seed));
			}
			const FSimFaith* Best = nullptr;
			for (const FNpcId P : { R.Identity.Mother, R.Identity.Father })
			{
				const int32* k = P.IsValid() ? World.IndexById.Find(P.Value) : nullptr;
				if (k && *k < i && (!Best || World.Faiths[*k].Faith > Best->Faith)) { Best = &World.Faiths[*k]; }
			}
			if (Best) { F.School = Best->School; F.Faith = (uint8)(((int32)F.Faith + Best->Faith) / 2); }
			else if (R.Identity.Kind == ENpcKind::Npc) { F.School = World.Cult.Dominant; }
			World.Faiths.Add(F);
		}
	}

	// Un point par an vers les siens ; a quatorze ans, un enfant de deux ecoles choisit ; l'ecole faconne un peu.
	void FthNewYear(FSimWorld& World)
	{
		TArray<int32> Sum, Num;
		Sum.SetNumZeroed(World.Locations.Num());
		Num.SetNumZeroed(World.Locations.Num());
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			const int32 h = (int32)R.State.Home.Value - 1;
			if (IsSimulatedNpc(R) && Sum.IsValidIndex(h)) { Sum[h] += World.Faiths[i].Faith; ++Num[h]; }
		}
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			const int32 h = (int32)R.State.Home.Value - 1;
			if (!IsSimulatedNpc(R) || !Num.IsValidIndex(h) || Num[h] == 0) { continue; }
			FSimFaith& F = World.Faiths[i];
			const FNpcId Id = R.Identity.Id;
			const int32 Age = R.GetAgeYears(World.Now);
			World.FaithStats.AdultYears += Age >= 16 ? 1 : 0;
			F.Flags &= (uint8)~FaithFlag::Changed;
			const int32 Gap = Sum[h] / Num[h] - F.Faith;
			if (FMath::Abs(Gap) > World.FaithRules.HomeGap && !(World.Legends.bSeeded && F.Has(FaithFlag::Bearer))) {   // phase 11D : un porteur sait, les siens ne le font plus douter
				F.Faith = (uint8)(F.Faith + (Gap > 0 ? 1 : -1));
			}
			if (Age == 14)
			{
				const FSimFaith* M = R.Identity.Mother.IsValid() ? FthOf(World, R.Identity.Mother) : nullptr;
				const FSimFaith* D = R.Identity.Father.IsValid() ? FthOf(World, R.Identity.Father) : nullptr;
				if (M && D && M->School != D->School) { F.School = GetOpinion(World, Id, R.Identity.Mother, World.Now) >= GetOpinion(World, Id, R.Identity.Father, World.Now) ? M->School : D->School; }
			}
			const FSchoolDef* S = SchoolDef(World, F.School);
			if (!S || Age < 14 || F.Faith < World.FaithRules.BearerFaith || FthDraw(World, 2, Id.Value, (uint64)FthToday(World)) >= 250) { continue; }
			for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { DriftPersonality(World, Id, (EPersonalityAxis)a, S->Traits[a]); }
		}
	}

	// Les porteurs, une fois par mois : parfois, quelqu'un voit.
	void FthSigns(FSimWorld& World)
	{
		const FFaithRules& X = World.FaithRules;
		const int32 Num = World.Population.Num();
		for (int32 i = 0; i < Num; ++i)
		{
			FSimFaith& F = World.Faiths[i];
			if (F.Potential < X.BearerPotential && !F.Has(FaithFlag::Bearer)) { continue; }
			const FNpcRecord& R = World.Population[i];
			const FNpcId Id = R.Identity.Id;
			const bool bGifted = IsSimulatedNpc(R) && F.Potential >= X.BearerPotential && SchoolDef(World, F.School) && R.GetAgeYears(World.Now) >= 16;
			// Phase 11D : il a vu une preuve, chez un autre ou en lui-meme.
			if (bGifted && F.Faith >= X.OwnSignFaith && !F.Has(FaithFlag::Pretends) && X.bProofs && World.Legends.bSeeded && !F.Has(FaithFlag::SawProof) && FthDraw(World, 10, Id.Value, (uint64)FthToday(World)) < X.OwnSignPerMille)
			{
				F.Flags |= FaithFlag::SawProof;
				F.Faith = (uint8)FMath::Max<int32>(F.Faith, X.BearerFaith);
			}
			const bool bCould = bGifted && F.Faith >= X.BearerFaith;
			const bool bIs = bCould && (!World.Legends.bSeeded || F.Has(FaithFlag::SawProof));
			F.Flags = (uint8)(bIs ? F.Flags | FaithFlag::Bearer : F.Flags & ~FaithFlag::Bearer);
			if (!bIs || !X.bProofs || FthDraw(World, 3, Id.Value, (uint64)FthToday(World)) >= X.SignPerMille) { continue; }
			++World.FaithStats.Signs;
			TArray<FNpcId, TInlineAllocator<16>> Near;                 // ses proches, et ceux de sa maison
			if (World.CloseOfIndex.IsValidIndex(i))
			{
				for (const FSimLinkRef& L : World.CloseOfIndex[i].Link)
				{
					if (World.Population.IsValidIndex(L.Target) && IsSimulatedNpc(World.Population[L.Target])) { Near.AddUnique(World.Population[L.Target].Identity.Id); }
				}
			}
			for (const FNpcRecord& O : World.Population)
			{
				if (O.State.Home == R.State.Home && O.Identity.Id != Id && IsSimulatedNpc(O) && O.GetAgeYears(World.Now) >= 14) { Near.AddUnique(O.Identity.Id); }
			}
			if (Near.Num() > 0) { FaithProof(World, Near[FthDraw(World, 4, Id.Value, (uint64)FthToday(World), Near.Num() - 1)], Id); }
		}
	}

	// Un secret pese : il le dit a un ami.
	void FthConfide(FSimWorld& World)
	{
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcId Id = World.Population[i].Identity.Id;
			if (!World.Faiths[i].Has(FaithFlag::Pretends) || !IsSimulatedNpc(World.Population[i]) || FthDraw(World, 5, Id.Value, (uint64)FthToday(World)) >= World.FaithRules.ConfidePerMille) { continue; }
			TArray<FNpcId> Friends;
			FriendsOf(World, Id, Friends);
			const FNpcId* To = Friends.FindByPredicate([&World, Id](const FNpcId& F) { return TrustPerMille(World, Id, F) >= 600; });
			if (!To) { continue; }
			WitnessFact(World, *To, EFactType::Unbeliever, Id, 0);
			++World.FaithStats.Confided;
		}
	}
}

// =====================================================================
//  Le livre des ecoles
// =====================================================================
bool ParseSchools(const FString& Json, FSchoolBook& Out, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	TArray<TSharedPtr<FJsonValue>> Rows;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Rows)) { OutErrors.Add(TEXT("Religions.json : JSON illisible")); return false; }
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!Rows[i].IsValid() || !Rows[i]->TryGetObject(Obj)) { OutErrors.Add(FString::Printf(TEXT("Ecole %d : une fiche est attendue"), i)); continue; }
		FSchoolDef S;
		FString Id, Power;
		(*Obj)->TryGetStringField(TEXT("Id"), Id);
		S.Id = FName(*Id);
		if (Id.IsEmpty() || Out.List.ContainsByPredicate([&S](const FSchoolDef& X) { return X.Id == S.Id; })) { OutErrors.Add(FString::Printf(TEXT("Ecole %d : Id vide ou en double"), i)); }
		(*Obj)->TryGetStringField(TEXT("Power"), Power);
		for (uint8 p = 1; p < (uint8)EPowerSource::Count; ++p) { if (Power == PowerKey((EPowerSource)p)) { S.Power = (EPowerSource)p; } }
		if (S.Power == EPowerSource::None) { OutErrors.Add(FString::Printf(TEXT("Ecole '%s' : Power inconnu"), *Id)); }
		auto Whole = [&OutErrors, &Id](const TSharedPtr<FJsonObject>& In, const TCHAR* Field, int32& Value, int32 Min, int32 Max)
		{
			if (!In->HasField(Field)) { return; }
			double V = 0;
			if (!In->TryGetNumberField(Field, V) || V != FMath::FloorToDouble(V) || V < Min || V > Max)
			{
				OutErrors.Add(FString::Printf(TEXT("Ecole '%s' : %s doit etre un entier de %d a %d"), *Id, Field, Min, Max));
				return;
			}
			Value = (int32)V;
		};
		Whole(*Obj, TEXT("FeastMonth"), S.FeastMonth, 1, 12);
		Whole(*Obj, TEXT("FeastDay"), S.FeastDay, 1, 31);
		Whole(*Obj, TEXT("Share"), S.Share, 1, 1000);
		const TSharedPtr<FJsonObject>* Sub = nullptr;
		if ((*Obj)->TryGetObjectField(TEXT("Values"), Sub))
		{
			static const TCHAR* const Keys[4] = { TEXT("Honour"), TEXT("Faith"), TEXT("Family"), TEXT("Money") };
			for (int32 v = 0; v < 4; ++v) { Whole(*Sub, Keys[v], S.Values[v], -20, 20); }
		}
		if ((*Obj)->TryGetObjectField(TEXT("Traits"), Sub)) { for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { Whole(*Sub, FthTraitKeys[a], S.Traits[a], -2, 2); } }
		if ((*Obj)->TryGetObjectField(TEXT("Explain"), Sub)) { for (int32 e = 0; e < (int32)EExplain::Count; ++e) { Whole(*Sub, FthExplainKeys[e], S.Explain[e], -400, 400); } }
		if ((*Obj)->TryGetObjectField(TEXT("Lean"), Sub)) { for (const FFthLean& L : FthLeans) { Whole(*Sub, L.Key, S.Lean[(int32)L.Option], -150, 150); } }
		const TArray<TSharedPtr<FJsonValue>>* Taboos = nullptr;
		if ((*Obj)->TryGetArrayField(TEXT("Taboos"), Taboos))
		{
			for (const TSharedPtr<FJsonValue>& V : *Taboos)
			{
				const TSharedPtr<FJsonObject>* T = nullptr;
				FString Act;
				if (!V.IsValid() || !V->TryGetObject(T) || !(*T)->TryGetStringField(TEXT("Act"), Act)) { OutErrors.Add(FString::Printf(TEXT("Ecole '%s' : un interdit sans Act"), *Id)); continue; }
				bool bInactive = false;
				(*T)->TryGetBoolField(TEXT("bInactive"), bInactive);
				FTabooRule Rule;
				Rule.Name = FName(*Act);
				Whole(*T, TEXT("Weight"), Rule.Weight, 1, 1000);
				for (int32 k = 1; k < (int32)ETaboo::Count; ++k) { if (Act == FthTabooKeys[k]) { Rule.Act = (ETaboo)k; } }
				if (Rule.Act == ETaboo::None && !bInactive) { OutErrors.Add(FString::Printf(TEXT("Ecole '%s' : le code ne connait pas l'interdit '%s' ; note-le bInactive"), *Id, *Act)); }
				if (Rule.Act != ETaboo::None && !bInactive) { S.TabooWeight[(int32)Rule.Act] = Rule.Weight; }
				S.Taboos.Add(Rule);
			}
		}
		Out.List.Add(S);
	}
	if (Out.List.Num() == 0 || Out.List.Num() > 250) { OutErrors.Add(TEXT("Religions.json : de 1 a 250 ecoles")); }
	return OutErrors.Num() == Before;
}

TSharedPtr<const FSchoolBook> LoadDefaultSchools()
{
	static TSharedPtr<const FSchoolBook> Cached;
	if (Cached.IsValid()) { return Cached; }
	TSharedPtr<FSchoolBook> Book = MakeShared<FSchoolBook>();
	FString Text;
	TArray<FString> Errors;
	const FString Path = FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Religions.json"));
	if (!FFileHelper::LoadFileToString(Text, *Path) || !ParseSchools(Text, *Book, Errors))
	{
		for (const FString& E : Errors) { UE_LOG(LogSimFaith, Error, TEXT("%s"), *E); }
		UE_LOG(LogSimFaith, Warning, TEXT("%s absent ou refuse : aucune religion"), *Path);
		Book->List.Reset();
	}
	Cached = Book;
	return Cached;
}

// =====================================================================
//  Lire
// =====================================================================
bool FaithRuled(const FSimWorld& World)
{
	return World.FaithRules.bEnabled && CraftOn(World) && World.Lord.bEnabled && World.Market.bEnabled && World.Catalog.IsValid();
}

bool FaithOn(const FSimWorld& World) { return World.Cult.bSeeded && World.bDailyLifeEnabled && World.Faiths.Num() > 0 && World.Schools.IsValid() && FaithRuled(World); }

const FSimFaith* FaithOf(const FSimWorld& World, const FNpcRecord& R)
{
	if (World.Faiths.Num() == 0) { return nullptr; }
	const int32 i = FthIndex(World, R);
	return World.Faiths.IsValidIndex(i) ? &World.Faiths[i] : nullptr;
}

const FSchoolDef* SchoolDef(const FSimWorld& World, uint8 School)
{
	return World.Schools.IsValid() && World.Schools->List.IsValidIndex((int32)School - 1) ? &World.Schools->List[(int32)School - 1] : nullptr;
}

uint8 SchoolByName(const FSimWorld& World, FName Id)
{
	const int32 i = World.Schools.IsValid() ? World.Schools->List.IndexOfByPredicate([Id](const FSchoolDef& S) { return S.Id == Id; }) : INDEX_NONE;
	return i == INDEX_NONE ? FaithSchool::None : (uint8)(i + 1);
}

EPowerSource PowerOfSchool(const FSimWorld& World, uint8 School)
{
	const FSchoolDef* S = SchoolDef(World, School);
	return S ? S->Power : EPowerSource::None;
}

FString SchoolText(const FSimWorld& World, uint8 School, ENameForm Form)
{
	if (const FSchoolDef* S = SchoolDef(World, School)) { return SchoolName(S->Id, Form); }
	return SchoolName(School == FaithSchool::Many ? FName(TEXT("Many")) : FName(TEXT("None")), Form == ENameForm::One ? ENameForm::One : ENameForm::The);
}

bool MayStartReligiousHostility(const FSimWorld& World, uint8 School)
{
	const EPowerSource P = PowerOfSchool(World, School);
	return P != EPowerSource::None && P != EPowerSource::Ki;       // le ki se defend, il ne commence jamais. Qui ne croit a rien n'a pas de foi a imposer
}

int32 SeesConjuredPerMille(int32 Learning, int32 Letters) { return FMath::Clamp((Learning + Letters) * 5, 0, 950); }

bool IsCivilised(const FSimWorld& World)
{
	const FCountryDef& C = CountryOf(World);
	return C.Learning >= World.FaithRules.CivilFrom && C.Tolerance >= World.FaithRules.CivilFrom;
}

int32 TabooCost(const FSimWorld& World, const FNpcRecord& R, ETaboo Act)
{
	if (World.Faiths.Num() == 0 || !FaithOn(World)) { return 0; }
	const FSimFaith* F = FaithOf(World, R);
	const FSchoolDef* S = F ? SchoolDef(World, F->School) : nullptr;
	const int32 Weight = S ? BranchTabooWeight(World, R.Identity.Id, Act, S->TabooWeight[(int32)Act]) : 0;   // phase 11D : une branche change une ou deux regles
	if (Weight == 0) { return 0; }
	// Plein poids au milieu des siens ; la moitie au moins, car lui, il sait.
	const int32 Seen = F->School == World.Cult.Dominant ? 500 + World.Cult.DominantShare / 2 : 500;
	return (int32)F->Faith * Weight / 100 * Seen / FthOne;
}

int32 FaithOptionPerMille(const FSimWorld& World, const FNpcRecord& R, const FActivityOption& O)
{
	const FSimFaith* F = FaithOf(World, R);
	const FSchoolDef* S = F ? SchoolDef(World, F->School) : nullptr;
	if (!S) { return FthOne; }
	int32 Weight = FthOne + S->Lean[(int32)O.Option] * F->Faith / 100;
	if (O.Option == EActivityOption::Relax) { Weight -= TabooCost(World, R, ETaboo::Drink); }
	return FMath::Clamp(Weight, 200, 1150);
}

int32 RestDayWeight(const FSimWorld& World, const FNpcRecord& R)
{
	if (World.Faiths.Num() == 0 || !FaithOn(World)) { return FthOne; }
	const FSimFaith* F = FaithOf(World, R);
	const FSchoolDef* S = F ? SchoolDef(World, F->School) : nullptr;
	const int32 Holy = S ? S->TabooWeight[(int32)ETaboo::WorkRestDay] : 0;
	return Holy > 0 ? FthOne + Holy : S ? 700 : 300;
}

int32 FaithValueBonus(const FSimWorld& World, const FSimFaith& F, int32 Value)
{
	const FSchoolDef* S = F.School == FaithSchool::None ? nullptr : SchoolDef(World, F.School);
	return S ? S->Values[Value] * F.Faith / 100 : 0;
}

int32 FaithAccord(const FSimWorld& World, const FNpcRecord& Decider, const FNpcRecord& Mine, const FNpcRecord& Suitor)
{
	if (!FaithOn(World)) { return 0; }
	const FSimFaith* A = FaithOf(World, Mine);
	const FSimFaith* B = FaithOf(World, Suitor);
	const FSimFaith* D = FaithOf(World, Decider);
	if (!A || !B || !D) { return 0; }
	auto Shown = [&World](const FSimFaith& F) { return F.Has(FaithFlag::Pretends) ? World.Cult.Dominant : F.School; };   // on juge ce que l'on voit
	const uint8 Sa = Shown(*A), Sb = Shown(*B);
	if (Sa == Sb) { return 0; }
	const EPowerSource Pa = PowerOfSchool(World, Sa), Pb = PowerOfSchool(World, Sb);
	if (Pa == Pb) { return -50; }
	if ((Pa == EPowerSource::None || Pb == EPowerSource::None) && IsCivilised(World)) { return 0; }
	return -50 - 250 * (100 - CountryOf(World).Tolerance) / 100 * D->Faith / 100;
}

int32 TitheRate(const FSimWorld& World) { return World.Cult.bSeeded && World.Cult.Place.IsValid() && FaithRuled(World) ? CountryOf(World).Tithe : 0; }
int32 OvenRate(const FSimWorld& World) { return FMath::Max(0, CountryOf(World).Oven - TitheRate(World) / 2); }

bool LendsForGain(const FSimWorld& World, const FNpcRecord& R)
{
	const int32 Pious = World.Market.Debt.PiousFrom, Faith = ValueAt(World, R, ESimValue::Faith);
	if (!FaithOn(World)) { return Faith < Pious; }
	const FSimFaith* F = FaithOf(World, R);
	const FSchoolDef* S = F ? SchoolDef(World, F->School) : nullptr;
	return !S || S->TabooWeight[(int32)ETaboo::LendForGain] == 0 || Faith < Pious - 20;   // l'interdit appartient a certaines ecoles
}

void ApplyFaithRules(FSimWorld& World)
{
	if (!World.Schools.IsValid()) { World.Schools = LoadDefaultSchools(); }
	if (!FaithRuled(World)) { return; }
	World.Couple.bUnderFive = true;                                // de 30 a 50 pour mille, jamais plus
	World.Couple.SameSexMarriagePerMille = IsBarbarous(CountryOf(World)) ? 0 : FthOne;
}

int32 MinorityPerMille(const FSimWorld& World)
{
	const EPowerSource Main = PowerOfSchool(World, World.Cult.Dominant);
	int32 Other = 0, All = 0;
	for (int32 i = 0; i < World.Faiths.Num() && i < World.Population.Num(); ++i)
	{
		if (!IsSimulatedNpc(World.Population[i])) { continue; }
		++All;
		const EPowerSource P = PowerOfSchool(World, World.Faiths[i].School);
		Other += P != EPowerSource::None && P != Main ? 1 : 0;
	}
	return All > 0 ? Other * FthOne / All : 0;
}

// =====================================================================
//  Bouger
// =====================================================================
void DriftFaith(FSimWorld& World, FNpcId Id, int32 Points)
{
	if (FSimFaith* F = FthOf(World, Id)) { F->Faith = (uint8)FMath::Clamp((int32)F->Faith + Points, 0, 100); }
}

void TabooBroken(FSimWorld& World, FNpcId Id, ETaboo Act)
{
	const FNpcRecord* R = World.Faiths.Num() > 0 ? World.FindNpc(Id) : nullptr;
	const int32 Cost = R ? TabooCost(World, *R, Act) : 0;
	if (Cost <= 0) { return; }
	++World.FaithStats.Broken[(int32)Act];
	const FNpcId Spouse = R->State.Spouse;
	if (Cost >= 150) { AddFeeling(World, Id, EEmotion::Guilt, Cost, EFeelingCause::Sin, 0); }
	const FNpcRecord* S = Spouse.IsValid() ? World.FindNpc(Spouse) : nullptr;
	if (S && IsSimulatedNpc(*S) && TabooCost(World, *S, Act) > 0) { WitnessFact(World, Spouse, EFactType::BrokeTaboo, Id, 0); }   // celui qui partage sa foi le voit
}

bool ConsiderSchool(FSimWorld& World, FNpcId Id, uint8 New, int32 Pull)
{
	const FNpcRecord* R = World.FindNpc(Id);
	FSimFaith* F = FthOf(World, Id);
	if (!FaithOn(World) || !R || !F || !SchoolDef(World, New) || F->School == New || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) < 14 || FthIsClergy(World, *R)) { return false; }
	const FFaithRules& X = World.FaithRules;
	bool bFamily = false;
	for (const FNpcId K : { R->State.Spouse, R->Identity.Mother, R->Identity.Father })
	{
		const FNpcRecord* O = K.IsValid() ? World.FindNpc(K) : nullptr;
		const FSimFaith* OF = O && IsSimulatedNpc(*O) ? FthOf(World, K) : nullptr;
		bFamily |= OF && OF->School == F->School;
	}
	int32 Attach = X.FaithWeight * F->Faith + (bFamily ? X.FamilyWeight : 0) + FthHabit(World, *R);
	const EPowerSource Old = PowerOfSchool(World, F->School), Now = PowerOfSchool(World, New);
	if (Old != EPowerSource::None && Old != Now) { Attach *= X.PowerFactor; }
	if (F->Has(FaithFlag::Bearer)) { Attach *= X.BearerFactor; }   // un porteur perd tout en changeant
	if (Pull <= Attach) { return false; }
	const FSchoolDef* Was = SchoolDef(World, F->School);
	F->School = New;
	F->Faith = (uint8)FMath::Clamp((int32)F->Faith, 40, 70);
	F->Flags = (uint8)((F->Flags | FaithFlag::Changed) & ~(FaithFlag::Bearer | FaithFlag::Pretends | FaithFlag::Pupil));
	(Old == EPowerSource::None || Old == Now ? World.FaithStats.SchoolChanges : World.FaithStats.PowerChanges) += 1;
	World.FaithStats.Change = FString::Printf(TEXT("jour %d : %u quitte %s pour %s (attrait %d, attachement %d)."), FthToday(World), Id.Value,
		Was ? *Was->Id.ToString() : TEXT("rien"), *SchoolDef(World, New)->Id.ToString(), Pull, Attach);
	WitnessHome(World, R->State.Home, EFactType::ChangedFaith, Id, 0);
	return true;
}

void FaithProof(FSimWorld& World, FNpcId Witness, FNpcId Bearer)
{
	const FNpcRecord* W = World.FindNpc(Witness);
	FSimFaith* F = FthOf(World, Witness);
	const FSimFaith* B = FthOf(World, Bearer);
	if (!FaithOn(World) || !W || !F || !B || !SchoolDef(World, B->School)) { return; }
	++World.FaithStats.Proofs;
	F->Flags |= FaithFlag::SawProof;
	const uint8 Theirs = B->School;
	WitnessFact(World, Witness, EFactType::SawSign, Bearer, 0);
	if (PowerOfSchool(World, Theirs) == PowerOfSchool(World, F->School)) { DriftFaith(World, Witness, 10); return; }
	if (TabooCost(World, *W, ETaboo::WelcomeBearer) > 0) { MergeOpinion(World, Witness, Bearer, EOpinionReason::FaithGap, -15, 40, 5 * SimTime::Year); return; }
	const int32 Pull = World.FaithRules.ProofPull + 3 * GetOpinion(World, Witness, Bearer, World.Now) + PersonalityAt(World, *W, EPersonalityAxis::Curiosity) + FthDraw(World, 6, Witness.Value, (uint64)World.Now, 200);
	ConsiderSchool(World, Witness, Theirs, Pull);
}

void FaithOnMarriage(FSimWorld& World, FNpcId A, FNpcId B)
{
	if (!FaithOn(World)) { return; }
	CultFee(World, A);
	const FSimFaith* Fa = FthOf(World, A);
	const FSimFaith* Fb = FthOf(World, B);
	if (!Fa || !Fb || Fa->School == Fb->School) { return; }
	const bool bAMoves = Fa->Faith != Fb->Faith ? Fa->Faith < Fb->Faith : A.Value > B.Value;   // le moins croyant y pense
	const FNpcId Me = bAMoves ? A : B, Other = bAMoves ? B : A;
	const uint8 To = bAMoves ? Fb->School : Fa->School;
	ConsiderSchool(World, Me, To, 100 + 3 * GetOpinion(World, Me, Other, World.Now) + FthDraw(World, 22, Me.Value, Other.Value, 150));
}

void FaithOnEvent(FSimWorld& World, FNpcId Id, EFaithEvent Event, uint32 CauseId)
{
	const FNpcRecord* R = World.FindNpc(Id);
	const FSimFaith* F = FthOf(World, Id);
	if (!FaithOn(World) || !R || !F || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) < 14) { return; }
	const FFaithRules& X = World.FaithRules;
	const int32 Today = FthToday(World);
	const uint64 When = SimSeed::Combine((uint64)Today, CauseId);
	const FSchoolDef* S = SchoolDef(World, F->School);
	const int32 Faith = F->Faith;
	if (Event == EFaithEvent::GoodHarvest)                         // il avait prie, et c'est arrive
	{
		if (S && FthDraw(World, 7, Id.Value, When) < X.ThankPerMille * Faith / 50) { DriftFaith(World, Id, 3 + FthDraw(World, 8, Id.Value, When, 7)); }
		return;
	}
	const int32 Learning = CountryOf(World).Learning, Letters = LettersOf(World, Id);
	const int32 Courage = PersonalityAt(World, *R, EPersonalityAxis::Courage), Discipline = PersonalityAt(World, *R, EPersonalityAxis::Discipline);
	const bool bLand = Event == EFaithEvent::BadHarvest || Event == EFaithEvent::Flood;
	const int32 Hit = Event == EFaithEvent::DeathOfChild ? 200 : Event == EFaithEvent::DeathOfSpouse ? 130 : bLand ? 40 : 50;

	// 1) Expliquer. Les raisons sont gardees : la fiche les montre.
	FSimExplanation E;
	E.Npc = Id;
	E.Day = Today;
	E.CauseId = CauseId;
	E.Event = (uint8)Event;
	int32 Note[(int32)EExplain::Count];
	Note[(int32)EExplain::Natural] = 130 + (Learning >= X.LearnedFrom ? X.LearnedBonus : Learning < X.IgnorantBelow ? -X.LearnedBonus : 0) + 2 * Letters + (Event == EFaithEvent::DeathOfParent ? 120 : 0);
	Note[(int32)EExplain::Magic] = 40 + PersonalityAt(World, *R, EPersonalityAxis::Curiosity) / 2;
	Note[(int32)EExplain::Fault] = 70 + Faith / 2 + PersonalityAt(World, *R, EPersonalityAxis::Honesty) / 2 + EmotionLevel(World, *R, EEmotion::Guilt) / 4;
	Note[(int32)EExplain::Balance] = 40 + (bLand ? 120 : 0);
	Note[(int32)EExplain::Trial] = 80 + Faith + (Courage + Discipline) / 2;
	Note[(int32)EExplain::Culprit] = 20 + PersonalityAt(World, *R, EPersonalityAxis::Aggressiveness);
	Note[(int32)EExplain::Abandoned] = S ? 40 + Hit - Faith / 2 - (Courage + Discipline) / 2 : -20000;   // on n'est pas abandonne par ce a quoi on ne croit pas
	if (bLand && World.Weather.IsValid() && World.Weather->DayAt(Today).Cause == EWeatherCause::Conjured && FthDraw(World, 23, Id.Value, When) < SeesConjuredPerMille(Learning, Letters)) { Note[(int32)EExplain::Magic] += 2000; }   // il a vu juste
	int32 Best = 0;
	for (int32 e = 0; e < (int32)EExplain::Count; ++e)
	{
		Note[e] += S ? S->Explain[e] : e != (int32)EExplain::Natural ? -150 : 0;
		Note[e] += FthDraw(World, 9 + e, Id.Value, When, 2 * X.Draw) - X.Draw;
		E.Score[e] = (int16)FMath::Clamp(Note[e], -30000, 30000);
		if (E.Score[e] > E.Score[Best]) { Best = e; }
	}
	const EExplain Choice = (EExplain)Best;
	E.Choice = (uint8)Best;
	++World.FaithStats.Explained[Best];

	// 2) En tirer une conclusion.
	const int32 Roll = FthDraw(World, 20, Id.Value, When);
	switch (Choice)
	{
	case EExplain::Trial:
	case EExplain::Fault:     E.Move = S ? (int8)(2 + Roll * 7 / FthOne) : 0; break;
	case EExplain::Balance:   E.Move = S ? 2 : 0; break;
	case EExplain::Abandoned: E.Move = (int8)-(5 + Hit / 20 + Roll * 6 / FthOne); break;
	default: break;
	}
	DriftFaith(World, Id, E.Move);
	const int32 After = FthOf(World, Id)->Faith;

	// Le meme deuil, deux conclusions : c'est ainsi qu'un couple se separe sur la foi.
	if (Event == EFaithEvent::DeathOfChild && R->State.Spouse.IsValid() && E.Move != 0)
	{
		for (int32 k = World.Explanations.Num() - 1; k >= 0 && World.Explanations[k].Day == Today; --k)
		{
			const FSimExplanation& O = World.Explanations[k];
			const FSimFaith* OF = O.Npc == R->State.Spouse && O.CauseId == CauseId && (int32)O.Move * E.Move < 0 ? FthOf(World, O.Npc) : nullptr;
			if (!OF) { continue; }
			++World.FaithStats.Split;
			World.FaithStats.Couple = FString::Printf(TEXT("jour %d : %u et %u perdent leur enfant %u. %u y voit : %s (foi %d, %+d). %u y voit : %s (foi %d, %+d)."), Today, O.Npc.Value, Id.Value, CauseId,
				O.Npc.Value, ExplainName((EExplain)O.Choice), OF->Faith, (int32)O.Move, Id.Value, ExplainName(Choice), After, (int32)E.Move);
			break;
		}
	}
	if (World.Explanations.Num() >= X.KeepExplanations) { World.Explanations.RemoveAt(0, World.Explanations.Num() - X.KeepExplanations + 1); }
	World.Explanations.Add(E);

	if (Choice == EExplain::Culprit)                               // un soupcon, jamais une preuve : la justice garde ses regles
	{
		FNpcId Who;
		int32 Least = -10;
		for (const FOpinionModifier& M : World.Opinions)               // celui qu'il aimait deja le moins
		{
			if (M.Holder != Id || M.BaseValue >= 0) { continue; }
			const FNpcRecord* O = World.FindNpc(M.Target);
			const int32 V = O && IsSimulatedNpc(*O) && O->GetAgeYears(World.Now) >= 16 ? GetOpinion(World, Id, M.Target, World.Now) : 0;
			if (V >= Least) { continue; }
			const FSimFaith* Theirs = FaithOf(World, *O);              // accuser celui d'une autre foi : le ki ne commence jamais
			if (Theirs && PowerOfSchool(World, Theirs->School) != PowerOfSchool(World, F->School) && !MayStartReligiousHostility(World, F->School)) { continue; }
			Least = V;
			Who = M.Target;
		}
		if (Who.IsValid()) { MergeOpinion(World, Id, Who, EOpinionReason::Blamed, -15, 45, 3 * SimTime::Year); }
	}

	// 3) Un choc : il ecoute celui qu'il admire. Decu, il l'ecoute davantage.
	int32 Opinion = 0;
	const FNpcId Model = FthAdmired(World, Id, Opinion);
	const FSimFaith* M = Model.IsValid() ? FthOf(World, Model) : nullptr;
	const bool bLost = Choice == EExplain::Abandoned;
	const bool bChanged = M && ConsiderSchool(World, Id, M->School, (bLost ? 150 : 0) + (bLost ? 4 : 3) * Opinion + FthDraw(World, 21, Id.Value, When, 250));
	if (bLost && !bChanged && Faith >= X.PretendBelow && After < X.PretendBelow) { FthLoseBelief(World, Id); }
}

// =====================================================================
//  Au depart, et chaque nuit
// =====================================================================
void SeedFaiths(FSimWorld& World)
{
	if (!FaithRuled(World) || World.Cult.bSeeded || !World.Schools.IsValid() || World.Schools->List.Num() == 0) { return; }
	const TArray<FSchoolDef>& List = World.Schools->List;
	const FFaithRules& X = World.FaithRules;
	// L'ecole du village : une religion par zone de quatre kilometres, puis une de ses ecoles.
	World.Cult.Dominant = SchoolByName(World, X.ForcedSchool);
	if (World.Cult.Dominant == FaithSchool::None)
	{
		const uint64 Land = FCrc::StrCrc32(*World.Country.ToString());
		const uint64 Zone = SimSeed::Combine((uint64)(uint32)FMath::FloorToInt32(World.Town.OriginMeters.X / 4000.0), (uint64)(uint32)FMath::FloorToInt32(World.Town.OriginMeters.Y / 4000.0));
		const EPowerSource Power = (EPowerSource)(1 + FthDraw(World, 30, Land, Zone, (int32)EPowerSource::Count - 2));
		int32 Total = 0;
		for (const FSchoolDef& S : List) { Total += S.Power == Power ? S.Share : 0; }
		int32 Pick = Total > 0 ? FthDraw(World, 31, Land, Zone, Total - 1) : 0;
		World.Cult.Dominant = 1;
		for (int32 s = 0; s < List.Num() && Total > 0; ++s)
		{
			if (List[s].Power != Power) { continue; }
			if (Pick < List[s].Share) { World.Cult.Dominant = (uint8)(s + 1); break; }
			Pick -= List[s].Share;
		}
	}
	const uint8 Main = World.Cult.Dominant;
	const EPowerSource MainPower = List[Main - 1].Power;
	TArray<uint8> Sisters, Others;
	for (int32 s = 0; s < List.Num(); ++s) { if (s + 1 != Main) { (List[s].Power == MainPower ? Sisters : Others).Add((uint8)(s + 1)); } }
	const int32 Kept = X.Same + X.Sister + X.Other;
	const int32 Rest = IsCivilised(World) ? X.OpenRest : FMath::Max(0, FthOne - Kept);

	TArray<FSimFaith> Out;
	Out.SetNum(World.Population.Num());
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		FSimFaith& F = Out[i];
		const uint64 Seed = R.Identity.Seed;
		F.Faith = (uint8)FMath::Clamp(ValueAt(World, R, ESimValue::Faith), 0, 100);   // la valeur de la phase 7, sans la changer
		F.Potential = FthPotential(World, Seed);
		if (R.Identity.Kind != ENpcKind::Npc) { continue; }
		// Un enfant suit celui de ses parents qui croit le plus. Les parents sont plus haut dans le tableau.
		const FSimFaith* Parent = nullptr;
		for (const FNpcId P : { R.Identity.Mother, R.Identity.Father })
		{
			const int32* k = P.IsValid() ? World.IndexById.Find(P.Value) : nullptr;
			if (k && *k < i && (!Parent || Out[*k].Faith > Parent->Faith)) { Parent = &Out[*k]; }
		}
		const int32 Roll = FthDraw(World, 32, Seed, 0);
		if (Parent) { F.School = Parent->School; }
		else if (Roll < Rest) { F.School = FthDraw(World, 33, Seed, 0) < 500 ? FaithSchool::None : FaithSchool::Many; }
		else
		{
			const int32 In = (Roll - Rest) * Kept / FMath::Max(1, FthOne - Rest);
			const TArray<uint8>& From = In < X.Same + X.Sister ? Sisters : Others;
			F.School = In < X.Same || From.Num() == 0 ? Main : From[FthDraw(World, 34, Seed, 0, From.Num() - 1)];
		}
		if (F.School == FaithSchool::None) { F.Faith = (uint8)FMath::Min<int32>(F.Faith, X.PretendBelow - 1); }
	}
	World.Faiths = MoveTemp(Out);
	AddMissingWorkplaces(World);                                   // une ancienne sauvegarde n'a pas de lieu sacre
	for (const FSimLocation& L : World.Locations) { if (L.PlaceType == FName(TEXT("Church"))) { World.Cult.Place = L.Id; break; } }
	World.Cult.bSeeded = true;
	FthCount(World);

	// Le premier clerge : le plus croyant de l'ecole du village, un journalier s'il y en a.
	FNpcId First;
	int32 BestNote = MIN_int32, Living = 0;
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (!IsSimulatedNpc(R)) { continue; }
		++Living;
		const int32 Age = R.GetAgeYears(World.Now);
		if (Age < 28 || Age > 55 || World.Faiths[i].School != Main || IsNoble(World, R)) { continue; }
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		if (Job && Job->bEssential) { continue; }                  // le village a besoin de son meunier
		const int32 N = World.Faiths[i].Faith * 4 + LettersOf(World, R.Identity.Id) + (!Job || Job->bLabourer ? 400 : Job->bWorksLand ? 100 : 0);
		if (N > BestNote) { BestNote = N; First = R.Identity.Id; }
	}
	if (First.IsValid() && Living >= 150) { AppointClergy(World, First); }
}

void FaithVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!FaithRuled(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Faith);
	if (!World.Cult.bSeeded) { SeedFaiths(World); }
	if (!FaithOn(World)) { return; }
	FthNewcomers(World);
	if (Date.DayOfYear == 0) { FthNewYear(World); }
	if (Date.DayOfMonth == 1) { FthCount(World); FthSigns(World); FthConfide(World); }
	CultVillageDay(World, Date);
}

// =====================================================================
//  Sauver, verifier, montrer
// =====================================================================
void SerializeFaithBlock(FArchive& Ar, FSimWorld& World)
{
	// Une ecole est ecrite par sa CLE : le fichier peut changer d'ordre, une sauvegarde reste vraie.
	TArray<FName> Names;
	if (Ar.IsSaving() && World.Schools.IsValid()) { for (const FSchoolDef& S : World.Schools->List) { Names.Add(S.Id); } }
	int32 Num = Names.Num();
	Ar << Num;
	if (Num < 0 || Num > 250) { Ar.SetError(); return; }
	Names.SetNum(Num);
	for (FName& N : Names) { SimArchive::SerializeName(Ar, N); }
	uint8 Now[256] = {};
	Now[FaithSchool::Many] = FaithSchool::Many;
	if (Ar.IsLoading())
	{
		if (!World.Schools.IsValid()) { World.Schools = LoadDefaultSchools(); }
		for (int32 i = 0; i < Num; ++i) { Now[i + 1] = SchoolByName(World, Names[i]); }   // une ecole retiree : aucune
	}
	int32 Count = World.Faiths.Num();
	Ar << Count;
	if (Count < 0 || Count > World.Population.Num()) { Ar.SetError(); return; }
	if (Ar.IsLoading()) { World.Faiths.SetNum(Count); }
	for (FSimFaith& F : World.Faiths)
	{
		Ar << F.School; Ar << F.Faith; Ar << F.Potential; Ar << F.Flags;
		if (Ar.IsLoading()) { F.School = Now[F.School]; }
	}
	FSimCult& C = World.Cult;
	Ar << C.Place; Ar << C.Pupil; Ar << C.EmptySince; Ar << C.EnvoyDay; Ar << C.Dominant; Ar << C.DominantShare; Ar << C.GoneDay; Ar << C.bSeeded;
	if (Ar.IsLoading()) { C.Dominant = Now[C.Dominant]; if (C.bSeeded && C.Dominant == FaithSchool::None) { C.Dominant = 1; } }
	int32 Told = World.Explanations.Num();
	Ar << Told;
	if (Told < 0 || Told > 100000) { Ar.SetError(); return; }
	if (Ar.IsLoading()) { World.Explanations.SetNum(Told); }
	for (FSimExplanation& E : World.Explanations)
	{
		Ar << E.Npc; Ar << E.Day; Ar << E.CauseId;
		for (int16& S : E.Score) { Ar << S; }
		Ar << E.Event; Ar << E.Choice; Ar << E.Move;
	}
}

bool ValidateFaith(const FSimWorld& World, FString& OutError)
{
	if (World.Faiths.Num() > World.Population.Num()) { OutError = TEXT("Plus de fois que d'habitants"); return false; }
	for (int32 i = 0; i < World.Faiths.Num(); ++i)
	{
		const FSimFaith& F = World.Faiths[i];
		const uint32 Id = World.Population[i].Identity.Id.Value;
		if (F.Faith > 100 || F.Potential > 100 || (F.School != FaithSchool::None && F.School != FaithSchool::Many && !SchoolDef(World, F.School)))
		{
			OutError = FString::Printf(TEXT("%u : foi %d, energie %d, ecole %d"), Id, F.Faith, F.Potential, F.School);
			return false;
		}
		if (F.Has(FaithFlag::Pretends) && SchoolDef(World, F.School)) { OutError = FString::Printf(TEXT("%u : il croit et fait semblant"), Id); return false; }
	}
	if (World.Cult.Place.IsValid() && !FindLocation(World, World.Cult.Place)) { OutError = TEXT("Lieu sacre inconnu"); return false; }
	if (World.FaithStats.KiHostile > 0) { OutError = TEXT("Une ecole du ki a commence une hostilite religieuse"); return false; }
	return true;
}

const TCHAR* ExplainName(EExplain Choice)
{
	static const TCHAR* Names[] = { TEXT("la nature"), TEXT("de la magie"), TEXT("une faute a expier"), TEXT("un equilibre brise"), TEXT("une epreuve"), TEXT("un coupable"), TEXT("il m'a abandonne") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EExplain::Count, "un nom par explication");
	return Choice < EExplain::Count ? Names[(int32)Choice] : TEXT("?");
}

const TCHAR* TabooName(ETaboo Act)
{
	static const TCHAR* Names[] = { TEXT("rien"), TEXT("s'enivrer"), TEXT("frapper le premier"), TEXT("defricher"), TEXT("mendier"), TEXT("livrer un ami"), TEXT("mentir devant temoins"),
		TEXT("travailler le jour saint"), TEXT("preter avec gain"), TEXT("refuser son aide"), TEXT("rompre un contrat"), TEXT("accueillir un porteur") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)ETaboo::Count, "un nom par interdit");
	return Act < ETaboo::Count ? Names[(int32)Act] : TEXT("?");
}

FString DescribeFaith(const FSimWorld& World)
{
	if (!World.Cult.bSeeded || World.Faiths.Num() == 0) { return TEXT("Foi : coupee"); }
	const FFaithStats& S = World.FaithStats;
	int32 By[256] = {};
	int32 All = 0, Sum = 0, Bearers = 0, Hide = 0;
	for (int32 i = 0; i < World.Faiths.Num() && i < World.Population.Num(); ++i)
	{
		if (!IsSimulatedNpc(World.Population[i])) { continue; }
		const FSimFaith& F = World.Faiths[i];
		++All; ++By[F.School]; Sum += F.Faith;
		Bearers += F.Has(FaithFlag::Bearer) ? 1 : 0;
		Hide += F.Has(FaithFlag::Pretends) ? 1 : 0;
	}
	const FSchoolDef* Main = SchoolDef(World, World.Cult.Dominant);
	FString Text = FString::Printf(TEXT("Foi : ecole du village %s, foi moyenne %d, autre religion %d pour mille, porteurs %d, font semblant %d ;"), Main ? *Main->Id.ToString() : TEXT("?"), All > 0 ? Sum / All : 0, MinorityPerMille(World), Bearers, Hide);
	for (int32 s = 0; World.Schools.IsValid() && s < World.Schools->List.Num(); ++s) { if (By[s + 1] > 0) { Text += FString::Printf(TEXT(" %s %d"), *World.Schools->List[s].Id.ToString(), By[s + 1]); } }
	Text += FString::Printf(TEXT(" ; aucune %d ; un peu toutes %d"), By[FaithSchool::None], By[FaithSchool::Many]);
	const double Years = FMath::Max<double>(1.0, (double)S.AdultYears) / 1000.0;
	Text += FString::Printf(TEXT("\n  Changements : ecole %d (%.1f pour 1000 adultes et par an), religion %d (%.1f) ; preuves %d, signes %d ; ont cesse de croire et le cachent %d, se sont confies %d ; couples separes par un deuil %d"),
		S.SchoolChanges, S.SchoolChanges / Years, S.PowerChanges, S.PowerChanges / Years, S.Proofs, S.Signs, S.Pretenders, S.Confided, S.Split);
	Text += TEXT("\n  Explications :");
	for (int32 e = 0; e < (int32)EExplain::Count; ++e) { Text += FString::Printf(TEXT(" %s %d ;"), ExplainName((EExplain)e), S.Explained[e]); }
	Text += TEXT("\n  Interdits brises :");
	for (int32 t = 1; t < (int32)ETaboo::Count; ++t) { if (S.Broken[t] > 0) { Text += FString::Printf(TEXT(" %s %d ;"), TabooName((ETaboo)t), S.Broken[t]); } }
	const FSimLocation* Place = FindLocation(World, World.Cult.Place);
	Text += FString::Printf(TEXT("\n  Ceremonies %d, presents en moyenne %d ; sermons : encourager %d, calmer %d, aider %d, designer %d ; caisse %lld"),
		S.Ceremonies, S.Ceremonies > 0 ? S.Present / S.Ceremonies : 0, S.Sermons[0], S.Sermons[1], S.Sermons[2], S.Sermons[3], (long long)(Place ? Place->Money : 0));
	Text += FString::Printf(TEXT(" ; dime %lld kg, dons %lld, services %lld, salaires %lld, chantiers %lld, voles %lld ; aides %d foyers, %lld kg, %lld deniers"),
		(long long)S.TitheKg, (long long)S.Gifts, (long long)S.Fees, (long long)S.Wages, (long long)S.Works, (long long)S.Stolen, S.Aided, (long long)S.AidKg, (long long)S.AidMoney);
	Text += FString::Printf(TEXT("\n  Clerge : %u, successions %d, envoyes %d ; asile %d, se sont rendus %d, exiles %d, violes %d"), FindClergy(World).Value, S.Successions, S.Envoys, S.Asylum, S.AsylumSurrender, S.AsylumExile, S.AsylumBroken);
	for (const FString* Story : { &S.Couple, &S.Pretender, &S.Clergy, &S.Change }) { if (!Story->IsEmpty()) { Text += TEXT("\n  ") + *Story; } }
	return Text;
}

FString FormatFaithSheet(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
	if (!F) { return FString(); }
	FString Text = FString::Printf(TEXT("Foi : %s, %d/100, energie %d%s%s%s%s\n"), *SchoolText(World, F->School), F->Faith, (int32)F->Potential, F->Has(FaithFlag::Pretends) ? *FString::Printf(TEXT(" ; il fait semblant, et montre %s"), *SchoolText(World, World.Cult.Dominant)) : TEXT(""),
		F->Has(FaithFlag::Bearer) ? TEXT(" ; porteur") : TEXT(""), F->Has(FaithFlag::Changed) ? TEXT(" ; converti dans l'annee") : TEXT(""), F->Has(FaithFlag::Pupil) ? TEXT(" ; eleve du clerge") : TEXT(""));
	if (const FSchoolDef* S = SchoolDef(World, F->School))
	{
		Text += TEXT("  Interdits :");
		for (const FTabooRule& T : S->Taboos)
		{
			Text += T.Act != ETaboo::None ? FString::Printf(TEXT(" %s (%d) ;"), TabooName(T.Act), TabooCost(World, *R, T.Act)) : FString::Printf(TEXT(" %s (sans effet) ;"), *T.Name.ToString());
		}
		Text += TEXT("\n");
	}
	for (int32 k = World.Explanations.Num() - 1; k >= 0; --k)
	{
		const FSimExplanation& E = World.Explanations[k];
		if (E.Npc != Id) { continue; }
		Text += FString::Printf(TEXT("  Dernier malheur, jour %d : il y voit %s ("), E.Day, ExplainName((EExplain)E.Choice));
		for (int32 e = 0; e < (int32)EExplain::Count; ++e) { Text += FString::Printf(TEXT("%s%s %d"), e > 0 ? TEXT(", ") : TEXT(""), ExplainName((EExplain)e), E.Score[e]); }
		Text += FString::Printf(TEXT(") ; foi %+d\n"), (int32)E.Move);
		break;
	}
	return Text;
}
