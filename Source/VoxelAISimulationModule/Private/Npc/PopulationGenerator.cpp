#include "Npc/PopulationGenerator.h"
#include "Random/SimSeed.h"

namespace
{
	constexpr FSimTime Years(int64 N) { return N * SimTime::Year; }

	constexpr int32 MinParentGapYears = 14;                    // ecart d'age minimal parent -> enfant
	constexpr int32 PlausibleMinHeightCm = 100;                  // bornes absolues du validateur
	constexpr int32 PlausibleMaxHeightCm = 250;

	FSimTime EndOfLife(const FNpcRecord& R, FSimTime Now)
	{
		return R.State.bAlive ? Now : R.State.DeathTime;
	}

	FSimRandom StructureStream(uint64 HouseholdSeed, uint64 Generation)
	{
		return FSimRandom(SimSeed::Combine(SimSeed::Purpose(HouseholdSeed, ESeedPurpose::HouseholdStructure), Generation));
	}

	// =================================================================
	//  HERITAGE (genetique quantitative)
	//  enfant = moyenne + h x (moyenne des parents - moyenne) + bruit
	//  Var(bruit) = Sigma^2 x (1 - h^2/2) : c'est ce qui garde la diversite constante (QG.10).
	// =================================================================
	int32 NoiseSigma(int32 Sigma, int32 HeritabilityPerMille)
	{
		const double H = HeritabilityPerMille / 1000.0;
		// Une constante calculee une fois, avec sqrt : IEEE 754 impose un arrondi exact pour sqrt,
		// donc le resultat est identique sur toute machine. (Ce n'est PAS garanti pour sin, cos, exp...)
		return FMath::RoundToInt32(Sigma * FMath::Sqrt(1.0 - H * H / 2.0));
	}

	// Ecart a la moyenne de la culture. Sans parents : tirage direct dans la population.
	int64 InheritDeviation(FSimRandom& Rng, bool bHasParents, int64 MidParentDeviation, int32 Sigma, int32 HeritabilityPerMille)
	{
		if (!bHasParents)
		{
			return Rng.BellInt(0, Sigma);                        // fondateur ou conjoint "venu d'ailleurs"
		}
		const int64 Inherited = MidParentDeviation * HeritabilityPerMille / 1000;   // part transmise
		return Inherited + Rng.BellInt(0, NoiseSigma(Sigma, HeritabilityPerMille));  // part propre a l'enfant
	}

	// Taille, personnalite, passions, apparence. Chaque caractere dans SON flux (etape 1).
	void DrawHeritableTraits(const FPopulationGenParams& P, uint64 MemberSeed, FNpcRecord& R,
		const FNpcRecord* Father, const FNpcRecord* Mother)
	{
		const FCultureProfile& C = P.Profile;
		const bool bParents = (Father != nullptr) && (Mother != nullptr);

		// --- Taille : on herite des ECARTS a la moyenne de chaque sexe (QG.9), pas des centimetres ---
		{
			FSimRandom Rng(SimSeed::Purpose(MemberSeed, ESeedPurpose::Height));
			int64 MidDeviation = 0;
			if (bParents)
			{
				const int64 FatherDev = (int64)Father->Identity.AdultHeightCm - C.MeanHeightCm[(int32)ENpcSex::Male];
				const int64 MotherDev = (int64)Mother->Identity.AdultHeightCm - C.MeanHeightCm[(int32)ENpcSex::Female];
				MidDeviation = (FatherDev + MotherDev) / 2;
			}
			const int64 Deviation = InheritDeviation(Rng, bParents, MidDeviation, C.HeightSigmaCm, C.HeightHeritabilityPerMille);
			const int64 Height = C.MeanHeightCm[(int32)R.Identity.Sex] + Deviation;   // applique au sexe de l'enfant
			R.Identity.AdultHeightCm = (uint16)FMath::Clamp<int64>(Height, C.MinHeightCm, C.MaxHeightCm);
		}

		// --- Personnalite : un seul flux, les axes dans l'ordre de l'enum ---
		// Un axe ajoute A LA FIN de l'enum ne change pas les axes existants.
		{
			FSimRandom Rng(SimSeed::Purpose(MemberSeed, ESeedPurpose::Personality));
			for (int32 Axis = 0; Axis < (int32)EPersonalityAxis::Count; ++Axis)
			{
				const int64 Mean = C.PersonalityMean[Axis];
				const int64 MidDeviation = bParents
					? ((int64)Father->Identity.Personality[Axis] + Mother->Identity.Personality[Axis]) / 2 - Mean
					: 0;
				const int64 Deviation = InheritDeviation(Rng, bParents, MidDeviation, C.PersonalitySigma, C.PersonalityHeritabilityPerMille);
				R.Identity.Personality[Axis] = (int8)FMath::Clamp<int64>(Mean + Deviation, -100, 100);
			}
		}

		// --- Passions : meme principe, heritabilite faible (des vocations familiales, mais pas toujours) ---
		{
			FSimRandom Rng(SimSeed::Purpose(MemberSeed, ESeedPurpose::Interests));
			for (int32 Interest = 0; Interest < (int32)EInterest::Count; ++Interest)
			{
				const int64 Mean = C.InterestMean;
				const int64 MidDeviation = bParents
					? ((int64)Father->State.Interests[Interest] + Mother->State.Interests[Interest]) / 2 - Mean
					: 0;
				const int64 Deviation = InheritDeviation(Rng, bParents, MidDeviation, C.InterestSigma, C.InterestHeritabilityPerMille);
				R.State.Interests[Interest] = (uint8)FMath::Clamp<int64>(Mean + Deviation, 0, 255);
			}
		}

		// --- Apparence : une graine propre ; un "genome visuel" herite viendra avec la chaine MetaHuman ---
		{
			FSimRandom Rng(SimSeed::Purpose(MemberSeed, ESeedPurpose::Appearance));
			R.Identity.AppearanceSeed = (uint32)Rng.Next64();
		}
	}

	// =================================================================
	//  DECES, NAISSANCES (inchanges)
	// =================================================================
	void DrawDeath(const FPopulationGenParams& P, uint64 MemberSeed, FNpcRecord& R)
	{
		R.State.bAlive = true;
		R.State.DeathTime = 0;
		FSimRandom Rng(SimSeed::Purpose(MemberSeed, ESeedPurpose::Death));
		const int32 NumDecades = UE_ARRAY_COUNT(P.MortalityPerMillePerDecade);

		for (int32 Decade = 0; ; ++Decade)
		{
			const FSimTime Start = R.Identity.BirthTime + Years(10 * (int64)Decade);
			if (Start >= P.Now)
			{
				return;
			}
			const FSimTime End = Start + Years(10);
			const FSimTime Lived = FMath::Min(End, P.Now) - Start;
			const int32 Table = P.MortalityPerMillePerDecade[FMath::Min(Decade, NumDecades - 1)];
			const int64 Chance = (int64)Table * Lived / Years(10);
			if (Rng.RangeInt(0, 999) < Chance)
			{
				R.State.bAlive = false;
				R.State.DeathTime = Start + Rng.RangeInt(0, Lived - 1);
				return;
			}
		}
	}

	FSimTime DrawFounderBirth(const FPopulationGenParams& P, uint64 MemberSeed)
	{
		FSimRandom Rng(SimSeed::Purpose(MemberSeed, ESeedPurpose::BirthDate));
		const int64 Age = Rng.RangeInt(P.FounderMinAgeYears, P.FounderMaxAgeYears);
		return P.Now - Years(Age) - Rng.RangeInt(0, SimTime::Year - 1);
	}

	FSimTime DrawPartnerBirth(const FPopulationGenParams& P, uint64 MemberSeed, FSimTime PartnerBirth,
		int32 MinDeltaYears, int32 MaxDeltaYears)
	{
		FSimRandom Rng(SimSeed::Purpose(MemberSeed, ESeedPurpose::BirthDate));
		const FSimTime Birth = PartnerBirth + Years(Rng.RangeInt(MinDeltaYears, MaxDeltaYears))
			+ Rng.RangeInt(0, SimTime::Year - 1);
		return FMath::Min(Birth, P.Now - Years(16));
	}

	void ComputeFertileWindow(const FPopulationGenParams& P, const FNpcRecord& Father, const FNpcRecord& Mother,
		FSimTime& OutStart, FSimTime& OutEnd)
	{
		OutStart = FMath::Max(Mother.Identity.BirthTime + Years(P.MotherMinAgeAtBirthYears),
			Father.Identity.BirthTime + Years(P.FatherMinAgeAtBirthYears));
		OutEnd = FMath::Min(Mother.Identity.BirthTime + Years(P.MotherMaxAgeAtBirthYears), P.Now);
		OutEnd = FMath::Min(OutEnd, EndOfLife(Mother, P.Now));
		OutEnd = FMath::Min(OutEnd, EndOfLife(Father, P.Now));
	}

	// =================================================================
	//  CONSTRUCTION D'UN MEMBRE
	//  MODIFIE : recoit les DOSSIERS des parents (nullptr = inconnus), car l'heritage lit leurs valeurs.
	// =================================================================

	FNpcRecord BuildPerson(const FPopulationGenParams& P, FNpcId Id, uint64 MemberSeed, TOptional<ENpcSex> ForcedSex, FSimTime Birth, const FNpcRecord* Father, const FNpcRecord* Mother)
	{
		FNpcRecord R;
		R.Identity.Id = Id;
		R.Identity.Seed = MemberSeed;
		R.Identity.BirthTime = Birth;
		R.Identity.Culture = P.Culture;
		R.Identity.Father = Father ? Father->Identity.Id : FNpcId();
		R.Identity.Mother = Mother ? Mother->Identity.Id : FNpcId();

		if (ForcedSex.IsSet())
		{
			R.Identity.Sex = ForcedSex.GetValue();
		}
		else
		{
			FSimRandom SexRng(SimSeed::Purpose(MemberSeed, ESeedPurpose::Sex));
			R.Identity.Sex = (ENpcSex)SexRng.RangeInt(0, (int64)ENpcSex::Count - 1);
		}

		FSimRandom NameRng(SimSeed::Purpose(MemberSeed, ESeedPurpose::Name));
		R.Identity.FirstNameIndex = (uint16)NameRng.RangeInt(0, P.FirstNameCount - 1);
		R.Identity.FamilyNameIndex = (uint16)NameRng.RangeInt(0, P.FamilyNameCount - 1);

		DrawHeritableTraits(P, MemberSeed, R, Father, Mother);   // NOUVEAU : apres le sexe, qui choisit la moyenne de taille
		DrawDeath(P, MemberSeed, R);
		return R;
	}


	FNpcRecord BuildMember(const FPopulationGenParams& P, uint64 HouseholdSeed, uint32 HouseholdIndex, uint32 MemberIndex,
		TOptional<ENpcSex> ForcedSex, FSimTime Birth, const FNpcRecord* Father, const FNpcRecord* Mother)
	{
		const uint64 MemberSeed = SimSeed::Member(HouseholdSeed, MemberIndex);

		
		FNpcId Id = MakeNpcId(P.TownId, HouseholdIndex, MemberIndex);
 
		return BuildPerson(P, Id, MemberSeed, ForcedSex, Birth, Father, Mother);
	}

	

	void BuildChildren(const FPopulationGenParams& P, uint64 HouseholdSeed, uint32 HouseholdIndex, FSimRandom& Structure,
		const FNpcRecord& Father, const FNpcRecord& Mother, uint32 FirstMember, int32 MaxCount, TArray<FNpcRecord>& Out)
	{
		const int32 Wanted = (int32)Structure.RangeInt(0, MaxCount);
		FSimTime Start, End;
		ComputeFertileWindow(P, Father, Mother, Start, End);
		TArray<FSimTime> Births;
		const int32 Count = PlaceBirths(Structure, Start, End, Years(P.MinBirthGapYears), Wanted, Births);

		for (int32 i = 0; i < Count; ++i)
		{
			FNpcRecord Child = BuildMember(P, HouseholdSeed, HouseholdIndex, FirstMember + i, NullOpt,
				Births[i], &Father, &Mother);                    // MODIFIE : les dossiers, pas les Id
			Child.Identity.FamilyNameIndex = Father.Identity.FamilyNameIndex;
			Out.Add(MoveTemp(Child));
		}
	}
}



int32 GenerateHousehold(const FPopulationGenParams& P, uint32 HouseholdIndex, TArray<FNpcRecord>& Out)
{
	using namespace HouseholdLayout;
	check(HouseholdIndex < NpcIdLayout::MaxHouseholds);

	const uint64 HouseholdSeed = SimSeed::Household(SimSeed::Town(P.WorldSeed, P.TownId), HouseholdIndex);
	const int32  FirstOut = Out.Num();

	// ---------- 1) Le couple fondateur (parents inconnus : tires dans la culture) ----------
	const FSimTime FatherBirth = DrawFounderBirth(P, SimSeed::Member(HouseholdSeed, FounderMale));
	FNpcRecord Father = BuildMember(P, HouseholdSeed, HouseholdIndex, FounderMale, ENpcSex::Male, FatherBirth, nullptr, nullptr);

	const FSimTime MotherBirth = DrawPartnerBirth(P, SimSeed::Member(HouseholdSeed, FounderFemale), FatherBirth, 0, 10);
	FNpcRecord Mother = BuildMember(P, HouseholdSeed, HouseholdIndex, FounderFemale, ENpcSex::Female, MotherBirth, nullptr, nullptr);

	Father.State.Spouse = Mother.Identity.Id;
	Mother.State.Spouse = Father.Identity.Id;

	// ---------- 2) Leurs enfants ----------
	TArray<FNpcRecord> Children;
	{
		FSimRandom Structure = StructureStream(HouseholdSeed, 0);
		BuildChildren(P, HouseholdSeed, HouseholdIndex, Structure, Father, Mother, FirstChild, MaxChildren, Children);
	}

	// ---------- 3) Heritier, conjoint, petits-enfants ----------
	TOptional<FNpcRecord> InLaw;
	TArray<FNpcRecord> Grandchildren;
	{
		FSimRandom Structure = StructureStream(HouseholdSeed, 1);
		const bool bWantsHeir = Structure.ChancePerMille(P.HeirChancePerMille);

		TArray<int32> Candidates;
		for (int32 i = 0; i < Children.Num(); ++i)
		{
			if (EndOfLife(Children[i], P.Now) - Children[i].Identity.BirthTime >= Years(P.HeirMinAgeYears))
			{
				Candidates.Add(i);
			}
		}

		if (bWantsHeir && Candidates.Num() > 0)
		{
			FNpcRecord& Heir = Children[Candidates[(int32)Structure.RangeInt(0, Candidates.Num() - 1)]];
			const ENpcSex SpouseSex = (Heir.Identity.Sex == ENpcSex::Male) ? ENpcSex::Female : ENpcSex::Male;
			const FSimTime SpouseBirth = DrawPartnerBirth(P, SimSeed::Member(HouseholdSeed, InLawSpouse),
				Heir.Identity.BirthTime, -5, 5);

			FNpcRecord Spouse = BuildMember(P, HouseholdSeed, HouseholdIndex, InLawSpouse, SpouseSex, SpouseBirth, nullptr, nullptr);
			Heir.State.Spouse = Spouse.Identity.Id;
			Spouse.State.Spouse = Heir.Identity.Id;

			const FNpcRecord& Dad = (Heir.Identity.Sex == ENpcSex::Male) ? Heir : Spouse;
			const FNpcRecord& Mom = (Heir.Identity.Sex == ENpcSex::Male) ? Spouse : Heir;
			BuildChildren(P, HouseholdSeed, HouseholdIndex, Structure, Dad, Mom, FirstGrandchild, MaxGrandchildren, Grandchildren);

			InLaw = MoveTemp(Spouse);                            // APRES BuildChildren : Mom ou Dad y fait reference
		}
	}

	// ---------- 4) Sortie, dans l'ordre des numeros de membre ----------
	Out.Add(MoveTemp(Father));
	Out.Add(MoveTemp(Mother));
	Out.Append(MoveTemp(Children));
	if (InLaw.IsSet())
	{
		Out.Add(MoveTemp(InLaw.GetValue()));
	}
	Out.Append(MoveTemp(Grandchildren));
	return Out.Num() - FirstOut;
}

void GenerateTown(const FPopulationGenParams& P, uint32 NumHouseholds, TArray<FNpcRecord>& Out)
{
	check(NumHouseholds <= NpcIdLayout::MaxHouseholds);
	for (uint32 h = 0; h < NumHouseholds; ++h)
	{
		GenerateHousehold(P, h, Out);
	}
}

TArray<FString> ValidatePopulation(const TArray<FNpcRecord>& Pop, FSimTime Now)
{
	TArray<FString> Errors;

	TMap<uint32, int32> IndexById;
	IndexById.Reserve(Pop.Num());
	for (int32 i = 0; i < Pop.Num(); ++i)
	{
		const uint32 Id = Pop[i].Identity.Id.Value;
		if (Id == 0)
		{
			Errors.Add(FString::Printf(TEXT("Dossier %d : identifiant 0 (reserve a \"aucun\")"), i));
			continue;
		}
		if (IndexById.Contains(Id))
		{
			Errors.Add(FString::Printf(TEXT("Identifiant %u en double"), Id));
			continue;
		}
		IndexById.Add(Id, i);
	}

	auto Find = [&](FNpcId Id) -> const FNpcRecord*
		{
			const int32* Index = IndexById.Find(Id.Value);
			return Index ? &Pop[*Index] : nullptr;
		};

	auto CheckParent = [&](const FNpcRecord& Child, FNpcId ParentId, ENpcSex ExpectedSex, const TCHAR* Role)
		{
			if (!ParentId.IsValid())
			{
				return;
			}
			const uint32 ChildId = Child.Identity.Id.Value;
			const FNpcRecord* Parent = Find(ParentId);
			if (!Parent)
			{
				Errors.Add(FString::Printf(TEXT("%u : %s %u introuvable"), ChildId, Role, ParentId.Value));
				return;
			}
			if (Parent->Identity.Sex != ExpectedSex)
			{
				Errors.Add(FString::Printf(TEXT("%u : %s %u n'a pas le bon sexe"), ChildId, Role, ParentId.Value));
			}
			if (Child.Identity.BirthTime - Parent->Identity.BirthTime < Years(MinParentGapYears))
			{
				Errors.Add(FString::Printf(TEXT("%u : %s %u n'a pas %d ans de plus (couvre aussi \"son propre parent\" et les cycles)"),
					ChildId, Role, ParentId.Value, MinParentGapYears));
			}
			if (!Parent->State.bAlive && Child.Identity.BirthTime > Parent->State.DeathTime)
			{
				Errors.Add(FString::Printf(TEXT("%u : ne apres la mort de son %s %u"), ChildId, Role, ParentId.Value));
			}
		};

	for (const FNpcRecord& R : Pop)
	{
		const uint32 Id = R.Identity.Id.Value;
		if (R.Identity.BirthTime > Now)
		{
			Errors.Add(FString::Printf(TEXT("%u : ne apres l'instant present"), Id));
		}
		if (!R.State.bAlive && (R.State.DeathTime < R.Identity.BirthTime || R.State.DeathTime > Now))
		{
			Errors.Add(FString::Printf(TEXT("%u : date de deces hors de sa vie"), Id));
		}

		// NOUVEAU : bornes des caracteres herites.
		if (R.Identity.AdultHeightCm < PlausibleMinHeightCm || R.Identity.AdultHeightCm > PlausibleMaxHeightCm)
		{
			Errors.Add(FString::Printf(TEXT("%u : taille adulte %u cm implausible"), Id, (uint32)R.Identity.AdultHeightCm));
		}
		for (int32 Axis = 0; Axis < (int32)EPersonalityAxis::Count; ++Axis)
		{
			const int32 Value = R.Identity.Personality[Axis];
			if (Value < -100 || Value > 100)                     // un int8 peut valoir -128 : hors de l'echelle
			{
				Errors.Add(FString::Printf(TEXT("%u : axe de personnalite %d hors bornes (%d)"), Id, Axis, Value));
			}
		}

		CheckParent(R, R.Identity.Father, ENpcSex::Male, TEXT("pere"));
		CheckParent(R, R.Identity.Mother, ENpcSex::Female, TEXT("mere"));

		if (R.State.Spouse.IsValid())
		{
			const FNpcRecord* Spouse = Find(R.State.Spouse);
			if (R.State.Spouse == R.Identity.Id)
			{
				Errors.Add(FString::Printf(TEXT("%u : marie avec lui-meme"), Id));
			}
			else if (!Spouse)
			{
				Errors.Add(FString::Printf(TEXT("%u : conjoint %u introuvable"), Id, R.State.Spouse.Value));
			}
			else if (R.State.bAlive && Spouse->State.bAlive && Spouse->State.Spouse != R.Identity.Id)
			{
				// Seulement entre vivants : un defunt garde le lien vers son conjoint (historique).
				Errors.Add(FString::Printf(TEXT("%u : mariage non reciproque avec %u (tous deux vivants)"), Id, R.State.Spouse.Value));
			}
		}
	}
	return Errors;
}

FString DescribePopulation(const TArray<FNpcRecord>& Pop, FSimTime Now)
{
	int32 Alive = 0;
	int32 Dead = 0;
	int32 Pyramid[10] = {};
	for (const FNpcRecord& R : Pop)
	{
		if (!R.State.bAlive)
		{
			++Dead;
			continue;
		}
		++Alive;
		++Pyramid[FMath::Min(R.GetAgeYears(Now) / 10, 9)];
	}

	FString Text = FString::Printf(TEXT("%d habitants : %d vivants, %d morts\n"), Pop.Num(), Alive, Dead);
	for (int32 d = 0; d < 10; ++d)
	{
		Text += (d < 9)
			? FString::Printf(TEXT("  %2d-%2d ans : %d\n"), d * 10, d * 10 + 9, Pyramid[d])
			: FString::Printf(TEXT("  90 ans et + : %d\n"), Pyramid[d]);
	}
	return Text;
}



FNpcRecord BuildNewborn(const FPopulationGenParams& P, FNpcId Id, uint64 Seed, FSimTime Birth,
	const FNpcRecord& Father, const FNpcRecord& Mother)
{
	check(Birth >= P.Now);
	// Meme construction que le generateur : sexe tire, noms, caracteres herites, deces.
	// Les deux parents sont passes : l'heritage s'applique comme pour un enfant genere.
	FNpcRecord Child = BuildPerson(P, Id, Seed, NullOpt, Birth, &Father, &Mother);

	// Comme dans BuildChildren : l'enfant porte le nom de famille de son pere.
	Child.Identity.FamilyNameIndex = Father.Identity.FamilyNameIndex;

	return Child;   // une VALEUR : elle ne pointe pas dans le tableau de population
}	

FSimTime DrawFutureDeath(const FPopulationGenParams& P, uint64 Seed, FSimTime BirthTime, FSimTime From)
{
	check(From >= BirthTime);
	// Sous-flux "futur" (cle 1) : le flux Death de la generation a deja servi a tirer le passe.
	FSimRandom Rng(SimSeed::Combine(SimSeed::Purpose(Seed, ESeedPurpose::Death), 1));
	const int32    NumDecades = UE_ARRAY_COUNT(P.MortalityPerMillePerDecade);
	const FSimTime DecadeLength = Years(10);

	int64    Decade = (From - BirthTime) / DecadeLength;           // decennie de vie qui contient From
	FSimTime Start = From;                                       // debut de la part RESTANTE de cette decennie
	for (;; ++Decade)
	{
		const FSimTime DecadeEnd = BirthTime + (Decade + 1) * DecadeLength;
		const FSimTime Remaining = DecadeEnd - Start;              // >= 1
		const int32    Table = P.MortalityPerMillePerDecade[FMath::Min<int64>(Decade, NumDecades - 1)];
		const int64    Chance = (int64)Table * Remaining / DecadeLength;   // au prorata de ce qui reste
		if (Rng.RangeInt(0, 999) < Chance)
		{
			return Start + Rng.RangeInt(0, Remaining - 1);         // un instant uniforme dans la part restante
		}
		Start = DecadeEnd;                                         // decennies suivantes : entieres
	}                                                              // termine : une decennie entiere a 1000 est certaine
}

int32 PlaceBirths(FSimRandom& Rng, FSimTime Start, FSimTime End, FSimTime Gap, int32 Wanted, TArray<FSimTime>& OutBirths)
{
	OutBirths.Reset();
	if (Wanted <= 0 || End < Start)
	{
		return 0;
	}
	const FSimTime Length = End - Start;
	const int32    Possible = (int32)(Length / Gap) + 1;
	const int32    Count = FMath::Min(Wanted, Possible);
	const FSimTime Slack = Length - (FSimTime)(Count - 1) * Gap;

	TArray<FSimTime> Offsets;
	Offsets.Reserve(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		Offsets.Add(Rng.RangeInt(0, Slack));
	}
	Offsets.Sort();
	for (int32 i = 0; i < Count; ++i)
	{
		OutBirths.Add(Start + Offsets[i] + (FSimTime)i * Gap);
	}
	return Count;
}