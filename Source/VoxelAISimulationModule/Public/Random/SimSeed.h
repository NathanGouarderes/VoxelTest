#pragma once

#include "CoreMinimal.h"

// =====================================================================
//  HACHAGE ET DERIVATION DE GRAINES
//  Aucune dependance au moteur : ces valeurs ne doivent JAMAIS changer,
//  sinon toutes les villes deja visitees se transforment.
// =====================================================================
namespace SimSeed
{
	// Constante de SplitMix64 (partie fractionnaire du nombre d'or x 2^64).
	inline constexpr uint64 Golden = 0x9E3779B97F4A7C15ull;

	// Finaliseur SplitMix64 : melange bijectif des 64 bits.
	// Bijectif = deux entrees differentes donnent toujours deux sorties differentes.
	constexpr uint64 Mix(uint64 Z)
	{
		Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;  // les debordements de multiplication non signee sont definis en C++
		Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
		return Z ^ (Z >> 31);
	}

	// Graine d'un enfant a partir de celle du parent et d'une cle.
	// Non commutatif : Combine(A, B) != Combine(B, A).
	// Le + Golden evite que la cle 0 donne Mix(0) = 0, qui laisserait le parent inchange.
	constexpr uint64 Combine(uint64 Parent, uint64 Key)
	{
		return Mix(Parent ^ Mix(Key + Golden));
	}

	// Garde-fou a la compilation : premiere sortie de SplitMix64 depuis la graine 0,
	// valeur de reference publiee. Si le melangeur est modifie, le projet ne compile plus.
	static_assert(Mix(0 + Golden) == 0xE220A8397B1DCDAFull, "SimSeed::Mix a ete modifie : toutes les villes changeraient");
}

// Niveaux de la hierarchie. Valeurs ECRITES et DEFINITIVES : ne jamais renumeroter.
enum class ESeedDomain : uint64
{
	Town      = 1,
	Household = 2,
	Member    = 3,
	Purpose   = 4,
	Event = 5,   // graine d'un evenement, derivee de ce qu'il EST (type, personnes, date), jamais de son numero
	Newborn = 6,   // graine d'un enfant ne pendant la simulation, derivee de son Id
	InitSchedule = 7,   // programmation initiale de la vie d'un habitant genere
	JobAssignment = 8,   // attribution initiale des metiers (Phase A)
	DailyLifeStart  = 9,     // premiere activite de chaque PNJ a l'allumage
	PlayerCharacter = 10,    // graine d'un dossier joueur
	Weather = 11,            // la meteo simple, par jour
	FarmPlan = 12,           // choix des cultures d'un foyer, par an
	Calves = 13,             // naissances a l'etable, par foyer et par an
	FarmStart = 14,          // betes de trait de depart, par foyer
	LandChoice = 15,         // terres tirees au hasard parmi celles qu'un foyer connait, par foyer et par jour
	Belief = 16,             // croyances de depart d'un foyer, et prejuges d'une lignee sur chaque terre
	Rumor = 17,              // avec qui l'on parle a la taverne, ce que l'on retient d'un voisin
	Values = 18,             // phase 7 : valeurs de naissance (honneur, foi, famille, argent), par habitant
	Emotion = 19,            // phase 7 : hasard des emotions (duree d'une fuite...), par personne et par date
	Bond = 20,               // phase 8 : rencontres, voisins salues, liens de depart
	Couple = 21,             // phase 8 : attirance, recherche, frequentation
	Health = 22,             // phase 8 : maladies, contagion, soins
	Family = 23,             // phase 8 : naissances, metiers, heritage
	Conflict = 25,           // phase 9 : griefs, actes, combats
	Talk = 24,               // phase 8 : deformations, liaisons vues, coupables
	Fight = 26,              // phase 9 : echanges d'un combat
	Justice = 27,            // phase 9B : temoins, enquete, peines
	Outlaw = 28,             // phase 9C : bannis
	CraftNeeds = 29,         // phase 10A : usure de depart des affaires d'une maison
	CraftWork = 30,          // phase 10A : qualite d'une piece
	Animals = 31,            // phase 10A : betes
	Trade = 32,              // phase 10A : choix du metier
	Debt = 33,               // phase 10B : dettes
	Lord = 34,               // phase 10C : le seigneur, son prevot, les crises
	Journey = 35,            // phase 10D : voyages
	Faith = 36,              // phase 11A : les ecoles, la foi, le clerge
	Realm = 37,              // phase 11B : les pays, les lois, les cours
	Society = 38,            // phase 11C : les groupes, l'assemblee, les rangs, la servitude
	Legend = 39,             // phase 11D : l'energie, les legendes, les fetes
	Disaster = 40,           // phase 12A : qui est touche, qui reagit, qui survit dessous
	// Ajouts uniquement a la fin, avec un nouveau numero.
};

// Usages dans un habitant. Un flux par usage : ajouter un champ ne decale pas les autres.
// Valeurs ECRITES et DEFINITIVES : ne jamais renumeroter.
enum class ESeedPurpose : uint64
{
	Sex         = 1,
	Name        = 2,
	BirthDate   = 3,
	Height      = 4,
	Personality = 5,
	Appearance  = 6,
	Interests   = 7,
	Skills      = 8,
	HouseholdStructure = 9,
	Death = 10,
	DailyHabits = 11,        // habitudes personnelles (heure de lever...)
	// Ajouts uniquement a la fin, avec un nouveau numero.
};

namespace SimSeed
{
	// Monde -> ville
	constexpr uint64 Town(uint64 WorldSeed, uint32 TownId)
	{
		return Combine(Combine(WorldSeed, (uint64)ESeedDomain::Town), TownId);
	}

	// Ville -> foyer (unite de generation : un foyer se regenere seul)
	constexpr uint64 Household(uint64 TownSeed, uint32 HouseholdIndex)
	{
		return Combine(Combine(TownSeed, (uint64)ESeedDomain::Household), HouseholdIndex);
	}

	// Foyer -> membre (0 = premier fondateur, 1 = second, puis les enfants...)
	constexpr uint64 Member(uint64 HouseholdSeed, uint32 MemberIndex)
	{
		return Combine(Combine(HouseholdSeed, (uint64)ESeedDomain::Member), MemberIndex);
	}

	// Membre -> usage. C'est cette graine qui initialise un FSimRandom.
	constexpr uint64 Purpose(uint64 MemberSeed, ESeedPurpose InPurpose)
	{
		return Combine(Combine(MemberSeed, (uint64)ESeedDomain::Purpose), (uint64)InPurpose);
	}
}

// =====================================================================
//  GENERATEUR DETERMINISTE (flux SplitMix64)
//  Un objet par usage : FSimRandom Rng(SimSeed::Purpose(Graine, ESeedPurpose::Height));
// =====================================================================
struct FSimRandom
{
	explicit FSimRandom(uint64 InSeed) : State(InSeed) {}

	// 64 bits pseudo-aleatoires. L'etat avance d'un pas fixe, la sortie est melangee.
	uint64 Next64()
	{
		State += SimSeed::Golden;
		return SimSeed::Mix(State);
	}

	// Entier uniforme dans [Min, Max], bornes INCLUSES, sans biais.
	int64 RangeInt(int64 Min, int64 Max)
	{
		if (Max < Min)
		{
			Swap(Min, Max);                                      // tolere les bornes inversees
		}
		const uint64 Range = (uint64)Max - (uint64)Min + 1;     // en non signe : correct meme pour [-2^63, 2^63-1]
		if (Range == 0)
		{
			return (int64)Next64();                              // l'intervalle couvre les 2^64 valeurs
		}
		// Rejet des valeurs du "bout" qui feraient pencher le modulo :
		// on garde un nombre de valeurs exactement multiple de Range.
		const uint64 Threshold = (0 - Range) % Range;            // = 2^64 mod Range
		uint64 X;
		do
		{
			X = Next64();
		} while (X < Threshold);
		return (int64)((uint64)Min + X % Range);
	}

	// Vrai avec une probabilite de PerMille / 1000. Entier : pas de flottant, donc deterministe partout.
	bool ChancePerMille(int32 PerMille)
	{
		return RangeInt(0, 999) < PerMille;
	}

	int64 BellInt(int64 Mean, int64 Sigma)
	{
		if(Sigma <= 0)
		{
			return Mean;
		}
		const int64 A = FMath::Max<int64>(1, (Sigma * 866 + 500) / 1000);   // arrondi entier
		int64 Sum = 0;
		for (int32 i = 0; i < 4; ++i)
		{
			Sum += RangeInt(-A, A);
		}
		return Mean + Sum;
	}

	uint64 GetState() const { return State; }                   // pour le debogage

private:
	uint64 State;
};