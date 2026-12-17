#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimFarm.h"

struct FSimWorld;
struct FSimParcel;

// =====================================================================
//  PNJ, phase 5 : voir le travail.
//
//  Ce que les joueurs voient d'un champ se DEDUIT de l'etat de la parcelle : l'etape de chaque sole, la part deja
//  faite, la culture et sa pousse. Cette vue est petite (88 octets par parcelle, 40 par paysan au travail) : c'est
//  elle qu'on envoie aux clients, jamais chaque sillon. Chaque machine en tire les memes rangs et les memes gestes.
//
//  Le travail avance par seances (SimDailyLife) : la sole ne change qu'a la FIN d'une seance. Pour qu'un joueur voie le
//  sillon avancer pendant la seance, la vue garde, pour chaque sole, le travail fait a un instant (Base a Since) et,
//  pour chaque paysan au travail, sa vitesse. Le travail montre a l'instant T = Base + ce que les paysans presents ont
//  fait depuis Since. Il ne recule jamais : quand la vraie sole est relue, on garde le plus grand des deux.
//
//  Rien ici n'est sauvegarde : la vue se refait a partir de la simulation.
// =====================================================================

// Ce que l'on voit sur une partie de sole.
enum class EFieldLook : uint8
{
	Grass = 0,   // jachere, prairie : herbe et mauvaises herbes
	Stubble,     // chaume de la derniere recolte
	Dunged,      // fumier etale sur la jachere
	Ploughed,    // sillons frais
	Harrowed,    // terre hersee, emiettee
	Sown,        // semee : rien ne leve encore
	CropWeedy,   // la culture, et des herbes entre les rangs
	Crop,        // la culture, desherbee
	Reaped,      // coupee : le chaume
	Sheaves,     // coupee, et les gerbes dressees attendent le fleau
	Count
};

namespace FieldViewFlag
{
	constexpr uint8 RowSoles = 1 << 0;   // comme ParcelFlag::RowSoles : soles et sillons vont d'ouest en est
	constexpr uint8 Clearing = 1 << 1;   // terre en preparation : prairie a retourner, bois a defricher
}

// Une sole vue de loin. 24 octets.
struct FSimFieldSoleView
{
	FSimTime   Since = 0;                // instant ou Base a ete mesure (secondes de jeu)
	uint32     Base = 0;                 // travail de l'etape fait a Since, en millioniemes de la sole
	uint16     Growth = 0;               // pousse de la culture : 0 (semis) a 1000 (mure)
	EFarmStep  Step = EFarmStep::Rest;   // l'etape en cours
	EFieldLook Before = EFieldLook::Grass;   // la ou l'etape n'est pas encore passee
	EFieldLook After = EFieldLook::Grass;    // la ou elle est passee
	ECrop      Crop = ECrop::None;       // ce qui pousse, ou ce qui a ete coupe (chaume, gerbes)
	uint8      Pad[2] = {};

	bool operator==(const FSimFieldSoleView& O) const
	{
		return Since == O.Since && Base == O.Base && Growth == O.Growth && Step == O.Step && Before == O.Before && After == O.After && Crop == O.Crop;
	}
};
static_assert(sizeof(FSimFieldSoleView) == 24, "FSimFieldSoleView : 24 octets prevus");

// Une parcelle : sa place et ses trois soles. 88 octets.
struct FSimFieldParcelView
{
	uint32 Place = 0;                    // FLocationId du champ : la cle, et l'ordre de la liste
	int32  CellX = 0, CellY = 0;         // coin sud-ouest, en cellules de 20 m (SimLand::CellMeters)
	uint8  SizeX = 0, SizeY = 0;
	uint8  Flags = 0;                    // FieldViewFlag
	uint8  Pad = 0;
	FSimFieldSoleView Soles[FFarmRules::NumSoles];

	bool operator==(const FSimFieldParcelView& O) const
	{
		if (Place != O.Place || CellX != O.CellX || CellY != O.CellY || SizeX != O.SizeX || SizeY != O.SizeY || Flags != O.Flags) { return false; }
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s) { if (!(Soles[s] == O.Soles[s])) { return false; } }
		return true;
	}
};
static_assert(sizeof(FSimFieldParcelView) == 88, "FSimFieldParcelView : 88 octets prevus");

// Une seance de travail au champ, en cours ou en chemin. 40 octets.
struct FSimFieldWorkerView
{
	FSimTime  Arrive = 0;                // il est au champ de Arrive a End
	FSimTime  End = 0;
	uint32    Npc = 0;                   // FNpcId
	uint32    Place = 0;                 // le champ
	uint32    Look = 0;                  // FNpcIdentity::AppearanceSeed : la meme personne a chaque visite
	int32     Rate = 0;                  // travail par minute de jeu, en millioniemes de la sole (0 : battre, defricher)
	EFarmStep Step = EFarmStep::Rest;    // son geste
	uint8     Sole = 0;
	ENpcSex   Sex = ENpcSex::Female;
	uint8     Pad = 0;
	uint16    HeightCm = 170;
	uint16    Pad2 = 0;

	bool operator==(const FSimFieldWorkerView& O) const
	{
		return Arrive == O.Arrive && End == O.End && Npc == O.Npc && Place == O.Place && Look == O.Look && Rate == O.Rate
			&& Step == O.Step && Sole == O.Sole && Sex == O.Sex && HeightCm == O.HeightCm;
	}
};
static_assert(sizeof(FSimFieldWorkerView) == 40, "FSimFieldWorkerView : 40 octets prevus");

// Tout ce que l'on voit des champs d'un village.
struct FSimFieldView
{
	TArray<FSimFieldParcelView> Parcels;   // par Place croissant
	TArray<FSimFieldWorkerView> Workers;   // par (Arrive, Npc) croissants : le premier arrive mene le rang
	uint32 Version = 0;                    // +1 a chaque changement
};

/** Relit la simulation. Garde Base et Since d'une sole tant que la prevision tient : rien n'a change, rien a envoyer.
 *  Vrai si la vue a change (Version augmente alors de un). */
VOXELAISIMULATIONMODULE_API bool UpdateFieldView(const FSimWorld& World, FSimFieldView& View);

namespace FieldView
{
	constexpr int32 Million = 1000000;
	constexpr int32 RowCm = 100;           // d'un sillon au suivant

	/** La parcelle de ce champ dans la vue, INDEX_NONE si absente. */
	VOXELAISIMULATIONMODULE_API int32 FindParcel(const FSimFieldView& View, uint32 Place);
	/** Travail fait d'une sole a l'instant Time, en millioniemes : Base, plus ce que les paysans presents ont fait depuis. */
	VOXELAISIMULATIONMODULE_API int64 WorkAt(const FSimFieldView& View, int32 Parcel, int32 Sole, FSimTime Time);
	/** Meme chose en fraction (0 a 1), a l'instant exact d'une image : le sillon avance sans a-coups. */
	VOXELAISIMULATIONMODULE_API double DoneAt(const FSimFieldView& View, int32 Parcel, int32 Sole, double TimeSeconds);
	/** Son rang parmi les paysans presents sur la meme sole a cet instant (0 : celui qui mene), et leur nombre. */
	VOXELAISIMULATIONMODULE_API int32 RankAt(const FSimFieldView& View, int32 Worker, double TimeSeconds, int32& OutCount);
	/** Somme de controle de la vue : deux machines qui ont la meme vue ont la meme somme. */
	VOXELAISIMULATIONMODULE_API uint32 Checksum(const FSimFieldView& View);

	// ---------- Les sillons d'une sole ----------
	// Les sillons suivent la longueur de la sole : du sud au nord, ou d'ouest en est (RowSoles, le long des courbes de niveau).
	// Le travail avance par PASSAGES, en serpentin : un passage aller, le suivant retour. Un passage couvre un sillon a la
	// charrue, six au semis a la volee : chacun marche ainsi a son pas, et non six fois trop vite (le jeu va 24 fois plus vite).
	struct FRows
	{
		FVector2D Origin = FVector2D::ZeroVector;   // coin de la sole ou commence le premier sillon, en cm
		FVector2D Along = FVector2D(0.0, 1.0);      // le long des sillons
		FVector2D Across = FVector2D(1.0, 0.0);     // d'un sillon au suivant
		int32  Rows = 0;
		int32  Pass = 1;                            // sillons par passage, selon l'etape (PassRows)
		double LengthCm = 0.0;
		int32 Passes() const { return (Rows + Pass - 1) / FMath::Max(Pass, 1); }
	};
	/** Sillons couverts d'un seul passage : la largeur de la charrue, du sac de semence, de la herse... */
	VOXELAISIMULATIONMODULE_API int32 PassRows(EFarmStep Step);
	/** Les sillons de cette sole, et le passage de l'etape en cours. */
	VOXELAISIMULATIONMODULE_API FRows SoleRows(const FSimFieldParcelView& Parcel, int32 Sole);
	/** Un point du sillon Row (le premier a 0), a AlongCm de son bout cote Origin. Row peut etre fractionnaire. */
	inline FVector2D RowPoint(const FRows& R, double Row, double AlongCm)
	{
		return R.Origin + R.Across * ((Row + 0.5) * RowCm) + R.Along * AlongCm;
	}
	/** Le passage en cours et la longueur faite, pour un travail fait Done (0 a 1). */
	VOXELAISIMULATIONMODULE_API void Frontier(const FRows& R, double Done, int32& OutPass, double& OutDoneCm);
	/** Vrai si ce passage va de l'autre bout vers Origin. */
	inline bool IsReturnPass(int32 Pass) { return (Pass & 1) != 0; }
	/** Le sillon du milieu de ce passage (fractionnaire si le passage a un nombre pair de sillons). */
	inline double PassMiddleRow(const FRows& R, int32 Pass)
	{
		const int32 First = Pass * R.Pass, Last = FMath::Min(R.Rows, First + R.Pass) - 1;
		return 0.5 * (First + Last);
	}
	/** Vrai si l'etape est deja passee au point (Row, AlongCm). */
	VOXELAISIMULATIONMODULE_API bool IsDone(const FRows& R, double Done, int32 Row, double AlongCm);
	/** Vrai si l'etape avance par passages (le reste : battre, defricher, attendre). */
	VOXELAISIMULATIONMODULE_API bool WorksRows(EFarmStep Step);

	VOXELAISIMULATIONMODULE_API const TCHAR* LookName(EFieldLook Look);
}
