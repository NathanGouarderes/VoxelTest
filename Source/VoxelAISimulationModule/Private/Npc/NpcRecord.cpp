#include "Npc/NpcRecord.h"
#include "Serialization/CustomVersion.h"   // FCustomVersionRegistration

// =====================================================================
//  CONSTANTES ET OUTILS PRIVES A CE FICHIER
// =====================================================================
namespace
{
	constexpr int32 NeedMin = 0;                                 // besoin satisfait
	constexpr int32 NeedMax = 1000;                              // besoin critique

	constexpr int32    BirthHeightCm = 50;                       // taille a la naissance
	constexpr FSimTime GrowthEnd = 20 * SimTime::Year;       // fin de croissance

	// --- Versions du format de sauvegarde -----------------------------
	// GUID propre a TON format : genere le tien (Visual Studio > Outils > Creer un GUID).
	const FGuid NpcSaveGuid(0x3F2A6C11, 0x48D24B90, 0xA17E5C3D, 0x92B04E71);

	enum ENpcSaveVersion : int32
	{
		Initial = 0,                                             // version 0 : activite (From, Arrive...), Kind, bPresent
		NpcActivityRecipe = 1,                                   // + FNpcActivity::Recipe (nom de la recette en cours)
		NpcErrands = 2,                                          // + FNpcActivity::Via, FNpcState::HungryDays
		// AjoutXxx,                                             // une ligne par evolution du format, toujours AVANT LatestPlusOne
		// (avant : "NpcPlayersAndActivity" etait place APRES LatestPlusOne, donc jamais pris en compte ;
		//  ses champs etaient deja ecrits sans condition en version 0. Ligne retiree.)
		LatestPlusOne,
		Latest = LatestPlusOne - 1                               // se met a jour tout seul
	};

	// Enregistre la version courante aupres d'Unreal au demarrage du module.
	FCustomVersionRegistration GRegisterNpcSaveVersion(NpcSaveGuid, ENpcSaveVersion::Latest, TEXT("NpcSaveVersion"));

	constexpr uint32 NpcSaveMagic = 0x4E504353;                  // "NPCS" : reconnait un fichier de PNJ

	// --- Besoin : total exact, en 1/3600 de point ---------------------
	// Toute la precision est ici : la valeur, sa fraction, et la variation depuis Stamp.
	int64 ComputeNeedTotal(const FNpcNeed& Need, FSimTime Now)
	{
		FSimTime Elapsed = Now - Need.Stamp;                     // secondes depuis la derniere ecriture
		if (!ensureMsgf(Elapsed >= 0, TEXT("FNpcNeed : Now (%lld) anterieur a Stamp (%lld)"), Now, Need.Stamp))
		{
			Elapsed = 0;                                         // on ne lit jamais le passe
		}
		const int64 Total = (int64)Need.ValueAtStamp * SimTime::Hour   // valeur figee, en 1/3600 de point
			+ Need.Fraction                                      // reste du dernier figeage
			+ (int64)Need.RatePerHour * Elapsed;                 // variation : int64, sinon debordement
		return FMath::Clamp<int64>(Total, (int64)NeedMin * SimTime::Hour, (int64)NeedMax * SimTime::Hour);
	}

	// --- Duree de vie : "vivant -> maintenant, mort -> date du deces" --
	// La regle n'existe qu'ICI : l'age et la taille l'utilisent tous les deux.
	FSimTime LivedSeconds(const FNpcRecord& Record, FSimTime Now)
	{
		const FSimTime Reference = Record.State.bAlive ? Now : Record.State.DeathTime;
		const FSimTime Lived = Reference - Record.Identity.BirthTime;
		if (!ensureMsgf(Lived >= 0, TEXT("PNJ %u : reference anterieure a la naissance"), Record.Identity.Id.Value))
		{
			return 0;                                            // donnee incoherente : on ne renvoie jamais un age negatif
		}
		return Lived;
	}

	// --- Serialisation d'un enum via uint8, avec controle des bornes --
	template <typename TEnum>
	void SerializeEnum(FArchive& Ar, TEnum& Value)
	{
		uint8 Raw = static_cast<uint8>(Value);                   // en sauvegarde : la valeur a ecrire
		Ar << Raw;                                               // ecrit OU lit selon le sens de l'archive
		if (Ar.IsLoading())
		{
			if (Raw >= static_cast<uint8>(TEnum::Count))         // fichier corrompu ou format incompatible
			{
				Ar.SetError();                                   // l'appelant le verra avec Ar.IsError()
				Raw = 0;
			}
			Value = static_cast<TEnum>(Raw);
		}
	}

	// --- Serialisation d'un tableau C de taille fixe -------------------
	template <typename T, int32 N>
	void SerializeFixed(FArchive& Ar, T(&Array)[N])
	{
		for (int32 i = 0; i < N; ++i)
		{
			Ar << Array[i];                                      // chaque case, dans l'ordre
		}
	}
}

// =====================================================================
//  BESOINS
// =====================================================================
int32 FNpcNeed::ValueAt(FSimTime Now) const
{
	// Total en 1/3600 de point, divise par 3600 : la partie entiere est la valeur lisible.
	return (int32)(ComputeNeedTotal(*this, Now) / SimTime::Hour);
}

void FNpcNeed::SetValue(int32 NewValue, FSimTime Now)
{
	ValueAtStamp = FMath::Clamp(NewValue, NeedMin, NeedMax);     // un appelant ne casse jamais la borne
	Fraction = 0;                                            // valeur posee d'un coup : aucun reste
	Stamp = Now;                                          // la variation repart de maintenant
	// RatePerHour inchange : il a mange, mais il continue d'avoir faim au meme rythme.
}

void FNpcNeed::SetRate(int32 NewRate, FSimTime Now)
{
	// 1) Figer avec l'ANCIEN rythme : on garde la partie entiere ET le reste.
	const int64 Total = ComputeNeedTotal(*this, Now);
	ValueAtStamp = (int32)(Total / SimTime::Hour);
	Fraction = (int32)(Total % SimTime::Hour);               // Total >= 0 (borne) : le reste est dans [0, 3599]
	Stamp = Now;
	// 2) Seulement ensuite, changer la pente.
	RatePerHour = NewRate;
}

// =====================================================================
//  AGE ET TAILLE
// =====================================================================
int32 FNpcRecord::GetAgeYears(FSimTime Now) const
{
	// Division entiere : il a 36 ans jusqu'a la veille de ses 37 ans.
	return (int32)(LivedSeconds(*this, Now) / SimTime::Year);
}

int32 FNpcRecord::GetHeightCm(FSimTime Now) const
{
	const int32 Adult = Identity.AdultHeightCm;
	if (Adult <= BirthHeightCm)
	{
		return Adult;                                            // non genere ou incoherent : pas d'interpolation absurde
	}

	const FSimTime Lived = LivedSeconds(*this, Now);             // en secondes : pas de saut aux anniversaires
	if (Lived >= GrowthEnd)
	{
		return Adult;                                            // croissance terminee
	}

	// Lineaire : naissance -> adulte. Multiplication AVANT division, en int64.
	const int64 Gain = (int64)(Adult - BirthHeightCm) * Lived / GrowthEnd;
	return BirthHeightCm + (int32)Gain;
}

// =====================================================================
//  COMPETENCES
// =====================================================================
const FNpcSkill* FNpcRecord::FindSkill(FSkillId Skill) const
{
	for (const FNpcSkill& Entry : State.Skills)                  // quelques elements contigus : parcours quasi gratuit
	{
		if (Entry.Skill == Skill)
		{
			return &Entry;                                       // pointeur DANS le tableau : invalide apres un Add
		}
	}
	return nullptr;                                              // reponse normale pour un civil
}

FNpcSkill* FNpcRecord::FindSkill(FSkillId Skill)
{
	// Idiome classique : la version modifiable reutilise la version const, sans dupliquer la boucle.
	// Le const_cast est sur : *this n'est pas const ici, donc l'element ne l'est pas non plus.
	return const_cast<FNpcSkill*>(static_cast<const FNpcRecord&>(*this).FindSkill(Skill));
}

// =====================================================================
//  SAUVEGARDE / RECHARGEMENT
//  Une fonction par type, pour les deux sens : l'ordre est identique par construction.
// =====================================================================
FArchive& operator<<(FArchive& Ar, FNpcNeed& Need)
{
	Ar << Need.ValueAtStamp;
	Ar << Need.Fraction;
	Ar << Need.RatePerHour;
	Ar << Need.Stamp;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FNpcActivity& Activity)
{
	SerializeEnum(Ar, Activity.Type);
	Ar << Activity.Location;
	Ar << Activity.Start;
	Ar << Activity.From;
	Ar << Activity.Arrive;
	Ar << Activity.End;
	Ar << Activity.Partner;
	Ar << Activity.EndEventSeq;
	if (Ar.CustomVer(NpcSaveGuid) >= ENpcSaveVersion::NpcActivityRecipe)
	{
		// Le NOM de la recette, jamais son indice (QS3.1). L'indice se recalcule au chargement.
		FString Recipe = Activity.Recipe.IsNone() ? FString() : Activity.Recipe.ToString();
		Ar << Recipe;
		if (Ar.IsLoading())
		{
			Activity.Recipe = Recipe.IsEmpty() ? FName() : FName(*Recipe);
		}
	}
	else if (Ar.IsLoading())
	{
		Activity.Recipe = FName();
	}
	if (Ar.CustomVer(NpcSaveGuid) >= ENpcSaveVersion::NpcErrands) { Ar << Activity.Via; }
	else if (Ar.IsLoading()) { Activity.Via = FLocationId(); }
	if (Ar.IsLoading())
	{
		Activity.RecipeIndex = FRecipeIndex();
	}
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FNpcIdentity& Identity)
{
	Ar << Identity.Id;                                           // operateur de TSimId : son entier
	Ar << Identity.Seed;
	Ar << Identity.BirthTime;
	SerializeEnum(Ar, Identity.Sex);
	Ar << Identity.Culture;
	Ar << Identity.FirstNameIndex;
	Ar << Identity.FamilyNameIndex;
	Ar << Identity.AdultHeightCm;
	Ar << Identity.Father;
	Ar << Identity.Mother;
	SerializeFixed(Ar, Identity.Personality);
	Ar << Identity.AppearanceSeed;
	Ar << Identity.Kind;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FNpcSkill& Skill)
{
	Ar << Skill.Skill;
	Ar << Skill.Mastery;
	Ar << Skill.Experience;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FNpcItemStack& Stack)
{
	Ar << Stack.Type;
	Ar << Stack.Quantity;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FNpcState& State)
{
	Ar << State.bAlive;
	Ar << State.DeathTime;
	Ar << State.Job;
	Ar << State.Home;
	Ar << State.CurrentLocation;
	Ar << State.Spouse;
	Ar << State.Faction;
	Ar << State.FactionRank;
	Ar << State.Money;
	SerializeFixed(Ar, State.Attributes);
	SerializeFixed(Ar, State.DomainCapacity);
	SerializeFixed(Ar, State.Interests);
	Ar << State.Skills;                                          // nombre d'elements, puis chacun via TON operateur
	Ar << State.Stacks;
	Ar << State.UniqueItems;
	Ar << State.Ambition;
	Ar << State.Activity;
	Ar << State.bPresent;
	if (Ar.CustomVer(NpcSaveGuid) >= ENpcSaveVersion::NpcErrands) { Ar << State.HungryDays; }
	else if (Ar.IsLoading()) { State.HungryDays = 0; }
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FNpcRecord& Record)
{
	Ar << Record.Identity;
	Ar << Record.State;
	SerializeFixed(Ar, Record.Needs);                            // FNpcNeed[Count] : chaque besoin via son operateur

	// Le jour ou le format evolue (ex. version AjoutXxx) :
	//   if (Ar.CustomVer(NpcSaveGuid) >= ENpcSaveVersion::AjoutXxx) { Ar << Record.NouveauChamp; }
	//   else if (Ar.IsLoading())                                    { Record.NouveauChamp = ValeurParDefaut; }
	return Ar;
}

bool SerializeNpcPopulation(FArchive& Ar, TArray<FNpcRecord>& Records)
{
	// 1) Signature : refuse tout de suite un fichier qui n'est pas une sauvegarde de PNJ.
	uint32 Magic = NpcSaveMagic;
	Ar << Magic;
	if (Ar.IsLoading() && Magic != NpcSaveMagic)
	{
		Ar.SetError();
		return false;
	}

	// 2) Version, ecrite UNE fois pour tout le fichier (pas 4 octets x 20 millions).
	int32 Version = 0;
	if (Ar.IsSaving())
	{
		Ar.UsingCustomVersion(NpcSaveGuid);                      // declare la version courante a l'archive
		Version = Ar.CustomVer(NpcSaveGuid);                     // = ENpcSaveVersion::Latest
	}
	Ar << Version;
	if (Ar.IsLoading())
	{
		if (Version < 0 || Version > ENpcSaveVersion::Latest)    // fichier d'une version future : on ne devine pas
		{
			Ar.SetError();
			return false;
		}
		Ar.SetCustomVersion(NpcSaveGuid, Version, TEXT("NpcSaveVersion"));   // les operateurs liront CETTE version
	}

	// 3) Tous les dossiers.
	Ar << Records;
	return !Ar.IsError();
}