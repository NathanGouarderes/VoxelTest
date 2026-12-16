#pragma once

#include "CoreMinimal.h"
#include "Settlement/SettlementTypes.h"
#include "TownLife/TownGesture.h"

// =====================================================================
//  VIE DES VILLES, phase 9 : la vie d'un champ.
//
//  Le champ lui-meme (ou il est, qui l'a choisi) vient du plan des villes : FSettlementField, choisi par le vote des
//  foyers (SettlementFields.cpp). Ici : ou en est chaque LOPIN a une heure donnee, et ce qu'y fait chaque paysan.
//
//  Fonctions PURES de l'heure du monde, comme l'emploi du temps : rien a sauvegarder ni a envoyer. Toutes les machines
//  voient le meme sillon avancer au meme rythme, et un joueur qui revient une semaine plus tard trouve le ble mur.
//
//  Le cycle d'un lopin dure 12 jours de travail, soit deux semaines avec les dimanches (14 h reelles a 24x) :
//     2 jours de labour, 1 de semis, 7 de pousse (on sarcle), 2 de moisson ; puis on laboure de nouveau.
//  C'est un raccourci voulu : au rythme du calendrier, un joueur ne verrait jamais un champ changer. Les lopins voisins
//  ne sont pas au meme point du cycle : on voit donc du labour, du vert et du mur dans le meme champ.
//  Les cultures tournent : ble, feves, avoine, choux (les feves nourrissent la terre entre deux cereales).
// =====================================================================

enum class ETownFieldWork : uint8
{
	Plough,   // on ouvre les sillons, rang par rang
	Sow,      // on seme a la volee
	Grow,     // ca pousse ; on sarcle entre les rangs
	Reap,     // on coupe, rang par rang, et l'on dresse les gerbes
	Fallow,   // personne ne tient ce lopin : jachere
};

enum class ETownCrop : uint8 { Wheat, Beans, Oats, Cabbage, Count };

struct FTownStripState
{
	ETownFieldWork Work = ETownFieldWork::Fallow;
	double Progress = 0.0;                    // 0 .. 1 dans ce travail
	float Growth = 0.f;                       // 0 (semis) .. 1 (mur)
	ETownCrop Crop = ETownCrop::Wheat;
	ETownCrop LastCrop = ETownCrop::Wheat;    // celle d'avant : son chaume reste tant qu'on n'a pas laboure
};

struct FTownFieldPose
{
	FVector2D Cm = FVector2D::ZeroVector;
	float Yaw = 0.f;
	float SpeedCmS = 0.f;
	ETownGesture Gesture = ETownGesture::None;
};

namespace TownFields
{
	constexpr int32 Rows = 9;              // rangs par lopin
	constexpr double RowM = 0.8;           // d'un rang a l'autre
	constexpr double FirstRowM = 0.8;      // du bord du lopin au premier rang
	constexpr double RowStartM = 0.6;      // du passage au debut du rang
	constexpr double RowLengthM = 38.8;

	VOXELTOWNLIFEMODULE_API const TCHAR* WorkName(ETownFieldWork Work);
	VOXELTOWNLIFEMODULE_API const TCHAR* CropName(ETownCrop Crop);
	inline bool IsGrain(ETownCrop Crop) { return Crop == ETownCrop::Wheat || Crop == ETownCrop::Oats; }

	// Workers : combien de paysans tiennent ce lopin (0 : jachere).
	VOXELTOWNLIFEMODULE_API FTownStripState StateOf(const FSettlementField& Field, int32 Strip, int32 Workers, double GameSeconds);
	// Les paysans d'un lopin se partagent ses rangs : ceux de Rank vont de First a End (exclu).
	inline int32 FirstRowOf(int32 Rank, int32 Workers) { return Rank * Rows / FMath::Clamp(Workers, 1, Rows); }
	// Ou en est un rang (metres faits, 0 .. RowLengthM) quand le travail avance rang par rang (labour, moisson).
	// bOutFromEnd : commence par le bout oppose au passage (un rang sur deux : on revient en travaillant).
	VOXELTOWNLIFEMODULE_API double RowDoneM(const FTownStripState& State, int32 Row, int32 Workers, bool& bOutFromEnd);
	// Ce que fait le paysan numero Rank (parmi Workers) de ce lopin, et ou il se tient. Seed : sa graine.
	// TimeScale : secondes de jeu par seconde reelle (ses pas et ses gestes sont a vitesse reelle).
	VOXELTOWNLIFEMODULE_API FTownFieldPose WorkerPose(const FSettlementField& Field, int32 Strip, int32 Rank, int32 Workers, uint32 Seed,
		double VoxCm, double GameSeconds, double TimeScale);
	// Un point d'un rang (cm, monde). AlongM : depuis le debut du rang, cote passage.
	inline FVector2D RowPoint(const FSettlementField& Field, int32 Strip, double Row, double AlongM, double VoxCm)
	{
		return Field.StripToWorld(Strip, FirstRowM + Row * RowM, RowStartM + AlongM) * VoxCm;
	}
}
