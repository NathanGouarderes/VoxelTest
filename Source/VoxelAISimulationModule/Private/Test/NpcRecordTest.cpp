#include "Misc/AutomationTest.h"            // IMPLEMENT_SIMPLE_AUTOMATION_TEST, TestTrue, TestEqual
#include "Serialization/MemoryWriter.h"     // FMemoryWriter : archive qui ecrit dans un TArray<uint8>
#include "Serialization/MemoryReader.h"     // FMemoryReader : archive qui lit un TArray<uint8>
#include "Math/RandomStream.h"              // FRandomStream : aleatoire A GRAINE, donc reproductible
#include "Npc/NpcRecord.h"

#if WITH_DEV_AUTOMATION_TESTS               // le test disparait des builds Shipping

namespace
{
	// Instant "present" du test : 100 ans apres l'origine du monde.
	constexpr FSimTime TestNow = 100 * SimTime::Year;

	// -----------------------------------------------------------------
	//  ETAPE 1 : une population variee, toujours la MEME pour une graine donnee.
	//  Si le test echoue un jour, il echouera a l'identique a chaque lancement.
	// -----------------------------------------------------------------
	TArray<FNpcRecord> MakeTestPopulation(int32 Count, int32 Seed)
	{
		FRandomStream Rng(Seed);                                 // jamais FMath::Rand : non reproductible
		TArray<FNpcRecord> Population;
		Population.SetNum(Count);                                // Count dossiers par defaut

		for (int32 i = 0; i < Count; ++i)
		{
			FNpcRecord& R = Population[i];

			// --- Identite ---
			R.Identity.Id.Value = (uint32)(i + 1);         // 0 est reserve a "aucun"
			R.Identity.Seed = ((uint64)Rng.GetUnsignedInt() << 32) | Rng.GetUnsignedInt();   // 64 bits complets
			R.Identity.BirthTime = TestNow
				- (FSimTime)Rng.RandRange(0, 80) * SimTime::Year                 // 0 a 80 ans...
				- (FSimTime)Rng.RandRange(0, (int32)(SimTime::Year - 1));        // ...plus une fraction d'annee
			R.Identity.Sex = (ENpcSex)(i % (int32)ENpcSex::Count);
			R.Identity.Culture.Value = (uint32)Rng.RandRange(1, 5);
			R.Identity.FirstNameIndex = (uint16)Rng.RandRange(0, 999);
			R.Identity.FamilyNameIndex = (uint16)Rng.RandRange(0, 999);
			R.Identity.AdultHeightCm = (uint16)Rng.RandRange(150, 205);
			R.Identity.Kind = (i % 7 == 0) ? ENpcKind::PlayerCharacter : ENpcKind::Npc;
			R.State.bPresent = (i % 5 != 0);                       // 1 sur 5 absent
			if (i % 4 != 0)                                        // 3 sur 4 ont une activite ; les autres gardent None
			{
				FNpcActivity& Activity = R.State.Activity;
				Activity.Type = (ENpcActivity)Rng.RandRange(1, (int32)ENpcActivity::Count - 1);   // jamais None
				Activity.From.Value = (uint32)Rng.RandRange(1, 400);
				Activity.Location.Value = (uint32)Rng.RandRange(1, 400);
				Activity.Start = TestNow - Rng.RandRange(0, 3600);
				Activity.Arrive = Activity.Start + Rng.RandRange(0, 1800);
				Activity.End = Activity.Arrive + Rng.RandRange(900, 8 * 3600);
				Activity.Partner.Value = (i % 3 == 0) ? (uint32)Rng.RandRange(1, Count) : 0u;
				Activity.EndEventSeq = 5'000'000'000ull + (uint64)i;   // > 2^32 : une troncature 32 bits serait vue
			}
			if (i >= 10)                                         // des parents parmi les dossiers deja crees
			{
				R.Identity.Father.Value = (uint32)Rng.RandRange(1, i);
				R.Identity.Mother.Value = (uint32)Rng.RandRange(1, i);
			}
			for (int8& Axis : R.Identity.Personality)
			{
				Axis = (int8)Rng.RandRange(-100, 100);           // bornes extremes incluses
			}
			R.Identity.AppearanceSeed = Rng.GetUnsignedInt();

			// --- Etat lent ---
			R.State.bAlive = (i % 50 != 0);                      // 1 sur 50 est mort : au moins 20 morts
			if (!R.State.bAlive)
			{
				R.State.DeathTime = R.Identity.BirthTime + (FSimTime)Rng.RandRange(1, 70) * SimTime::Year;
			}
			R.State.Job.Value = (uint32)Rng.RandRange(0, 30);   // 0 = sans metier : identifiant invalide teste aussi
			R.State.Home.Value = (uint32)Rng.RandRange(1, 400);
			R.State.CurrentLocation.Value = (uint32)Rng.RandRange(1, 400);
			R.State.Spouse.Value = (i % 3 == 0) ? (uint32)Rng.RandRange(1, Count) : 0u;
			R.State.Faction.Value = (uint32)Rng.RandRange(0, 12);
			R.State.FactionRank = (uint8)Rng.RandRange(0, 255);
			R.State.Money = (int64)Rng.RandRange(0, 1000000) * 10000;   // depasse volontairement un int32
			for (uint16& Attribute : R.State.Attributes) { Attribute = (uint16)Rng.RandRange(0, 65535); }
			for (int32& Capacity : R.State.DomainCapacity) { Capacity = Rng.RandRange(0, 100000); }
			for (uint8& Interest : R.State.Interests) { Interest = (uint8)Rng.RandRange(0, 255); }

			const int32 NumSkills = (i % 10 == 0) ? 8 : Rng.RandRange(0, 3);   // 1 guerrier sur 10, des civils sans competence
			for (int32 s = 0; s < NumSkills; ++s)
			{
				FNpcSkill& Skill = R.State.Skills.AddDefaulted_GetRef();
				Skill.Skill.Value = (uint32)(s * 37 + 1);        // identifiants distincts dans un meme dossier
				Skill.Mastery = (uint16)Rng.RandRange(0, 1000);
				Skill.Experience = Rng.GetUnsignedInt();
			}

			const int32 NumStacks = Rng.RandRange(0, 5);
			for (int32 s = 0; s < NumStacks; ++s)
			{
				FNpcItemStack& Stack = R.State.Stacks.AddDefaulted_GetRef();
				Stack.Type.Value = (uint32)Rng.RandRange(1, 200);
				Stack.Quantity = Rng.RandRange(1, 500);
			}

			const int32 NumUnique = Rng.RandRange(0, 3);
			for (int32 u = 0; u < NumUnique; ++u)
			{
				R.State.UniqueItems.Add(FItemInstanceId{ Rng.GetUnsignedInt() | 1u });   // jamais 0
			}
			R.State.Ambition.Value = (uint32)Rng.RandRange(0, 20);

			// --- Besoins, avec des fractions NON nulles ---
			// Valeur posee 2 h avant TestNow, puis changement de rythme a un nombre de secondes
			// quelconque : SetRate fige alors une partie entiere ET un reste dans Fraction.
			for (FNpcNeed& Need : R.Needs)
			{
				const FSimTime T0 = TestNow - 2 * SimTime::Hour;
				Need.SetValue(Rng.RandRange(0, 1000), T0);
				Need.RatePerHour = Rng.RandRange(-50, 50);
				Need.SetRate(Rng.RandRange(-50, 50), T0 + Rng.RandRange(1, 7199));
			}
		}
		return Population;
	}

	// Pour le diagnostic : premier octet different entre deux sauvegardes (INDEX_NONE si identiques).
	int32 FindFirstDifference(const TArray<uint8>& A, const TArray<uint8>& B)
	{
		const int32 Common = FMath::Min(A.Num(), B.Num());
		for (int32 i = 0; i < Common; ++i)
		{
			if (A[i] != B[i])
			{
				return i;
			}
		}
		return (A.Num() == B.Num()) ? INDEX_NONE : Common;       // tailles differentes : ecart a la fin du plus court
	}

	// Vrai si les deux activites sont identiques, champ par champ.
	bool SameActivity(const FNpcActivity& A, const FNpcActivity& B)
	{
		return A.Type == B.Type
			&& A.From == B.From
			&& A.Location == B.Location
			&& A.Start == B.Start
			&& A.Arrive == B.Arrive
			&& A.End == B.End
			&& A.Partner == B.Partner
			&& A.EndEventSeq == B.EndEventSeq;
	}
}

// Nom dans l'outil de test : VoxelSim > Npc > SaveRoundTrip
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcSaveRoundTripTest, "VoxelSim.Npc.SaveRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FNpcSaveRoundTripTest::RunTest(const FString& Parameters)
{
	// ---------------- ETAPE 1 : la population d'origine ----------------
	TArray<FNpcRecord> Original = MakeTestPopulation(1000, 12345);

	// Le test teste aussi ses propres donnees : sans morts ni fractions, il ne prouverait rien.
	int32 NumDead = 0;
	int32 NumNonZeroFractions = 0;
	for (const FNpcRecord& R : Original)
	{
		NumDead += R.State.bAlive ? 0 : 1;
		for (const FNpcNeed& Need : R.Needs)
		{
			NumNonZeroFractions += (Need.Fraction != 0) ? 1 : 0;
		}
	}
	TestTrue(TEXT("La population contient des morts"), NumDead > 0);
	TestTrue(TEXT("La population contient des fractions non nulles"), NumNonZeroFractions > 0);

	int32 NumPlayers = 0;
	int32 NumAbsent = 0;
	int32 NumBigSeq = 0;
	for (const FNpcRecord& R : Original)
	{
		NumPlayers += (R.Identity.Kind == ENpcKind::PlayerCharacter) ? 1 : 0;
		NumAbsent += R.State.bPresent ? 0 : 1;
		NumBigSeq += (R.State.Activity.EndEventSeq > 0xFFFFFFFFull) ? 1 : 0;
	}
	TestTrue(TEXT("La population contient des personnages joueurs"), NumPlayers > 0);
	TestTrue(TEXT("La population contient des absents"), NumAbsent > 0);
	TestTrue(TEXT("La population contient des Seq au-dela de 32 bits"), NumBigSeq > 0);

	// ---------------- ETAPE 2 : sauvegarde A ----------------
	TArray<uint8> BytesA;
	{
		FMemoryWriter Writer(BytesA, /*bIsPersistent*/ true);   // "persistant" = sauvegarde, pas un transfert temporaire
		TestTrue(TEXT("Sauvegarde A reussie"), SerializeNpcPopulation(Writer, Original));
	}   // le Writer est detruit ici : BytesA est complet

	// ---------------- ETAPE 3 : rechargement dans une NOUVELLE population ----------------
	TArray<FNpcRecord> Reloaded;                                 // vide : tout doit venir du fichier
	{
		FMemoryReader Reader(BytesA, /*bIsPersistent*/ true);
		const bool bLoaded = SerializeNpcPopulation(Reader, Reloaded);
		TestTrue(TEXT("Rechargement reussi"), bLoaded);
		TestFalse(TEXT("Archive sans erreur"), Reader.IsError());
		// Tout le fichier doit avoir ete consomme : un octet restant = un champ ecrit mais jamais relu.
		TestEqual(TEXT("Fichier lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	if (!TestEqual(TEXT("Meme nombre de dossiers"), Reloaded.Num(), Original.Num()))
	{
		return false;                                            // la suite n'aurait pas de sens
	}

	// ---------------- ETAPE 4 : sauvegarde B de la population rechargee ----------------
	TArray<uint8> BytesB;
	{
		FMemoryWriter Writer(BytesB, /*bIsPersistent*/ true);
		TestTrue(TEXT("Sauvegarde B reussie"), SerializeNpcPopulation(Writer, Reloaded));
	}

	// ---------------- ETAPE 5 : A == B, octet pour octet ----------------
	const int32 FirstDiff = FindFirstDifference(BytesA, BytesB);
	if (FirstDiff != INDEX_NONE)
	{
		AddError(FString::Printf(TEXT("Sauvegardes differentes : %d octets contre %d, premier ecart a l'octet %d"),
			BytesA.Num(), BytesB.Num(), FirstDiff));
	}

	// Controle de sens, en plus des octets : les fonctions donnent les memes reponses.
	for (int32 i = 0; i < Original.Num(); i += 97)               // un echantillon suffit
	{
		const FNpcRecord& O = Original[i];
		const FNpcRecord& L = Reloaded[i];
		TestEqual(TEXT("Age identique"), L.GetAgeYears(TestNow), O.GetAgeYears(TestNow));
		TestEqual(TEXT("Taille identique"), L.GetHeightCm(TestNow), O.GetHeightCm(TestNow));
		for (int32 n = 0; n < (int32)ENeed::Count; ++n)
		{
			TestEqual(TEXT("Besoin identique dans 10 h"),
				L.Needs[n].ValueAt(TestNow + 10 * SimTime::Hour),
				O.Needs[n].ValueAt(TestNow + 10 * SimTime::Hour));
		}
	}

	// Les nouveaux champs, sur TOUS les dossiers : la comparaison des octets ne verrait pas un oubli.
	for (int32 i = 0; i < Original.Num(); ++i)
	{
		const FNpcRecord& O = Original[i];
		const FNpcRecord& L = Reloaded[i];
		if (L.Identity.Kind != O.Identity.Kind)
		{
			AddError(FString::Printf(TEXT("Dossier %d : Kind non conserve"), i));
			break;                                               // une erreur suffit pour diagnostiquer
		}
		if (L.State.bPresent != O.State.bPresent)
		{
			AddError(FString::Printf(TEXT("Dossier %d : bPresent non conserve"), i));
			break;
		}
		if (!SameActivity(L.State.Activity, O.State.Activity))
		{
			AddError(FString::Printf(TEXT("Dossier %d : activite non conservee (Seq %llu -> %llu)"),
				i, O.State.Activity.EndEventSeq, L.State.Activity.EndEventSeq));
			break;
		}
	}

	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS