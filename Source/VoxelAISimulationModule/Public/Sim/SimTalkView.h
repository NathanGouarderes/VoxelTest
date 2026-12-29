#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

// =====================================================================
//  PNJ, phase 8D : voir deux habitants se parler.
//
//  Le serveur prevoit la scene (qui, ou, quand, combien de repliques) et l'envoie a toutes les machines ; chacune en DEDUIT
//  ou sont les corps a chaque image. Aucune position n'est envoyee en continu. AUCUN TEXTE ici : ce que l'on entend ne part
//  qu'aux joueurs assez pres (ANpcEarActor).
//
//  Le jeu va plus vite que le reel (24 fois) : l'instant est en secondes de jeu, la marche en cm par seconde REELLE. Scale
//  convertit l'un en l'autre.
// =====================================================================
struct FSimTalkerView
{
	uint32  Npc = 0;
	uint32  Look = 0;                    // FNpcIdentity::AppearanceSeed
	ENpcSex Sex = ENpcSex::Female;
	uint16  HeightCm = 170;
	TArray<FVector2D> In;                // le chemin d'arrivee, en cm ; le dernier point est l'endroit ou il parle
	TArray<FVector2D> Out;               // le chemin du depart ; le premier point est le meme endroit
};

struct FSimTalkView
{
	uint32   Serial = 0;
	FSimTime Meet = 0;                   // les deux sont arrives
	FSimTime End = 0;                    // la derniere replique est finie
	int32    Slot = 0;                   // duree d'une replique, en secondes de jeu
	uint8    Lines = 0;                  // nombre de repliques
	uint8    SpokenByB = 0;              // un bit par replique : 1 = c'est B qui parle
	FSimTalkerView Who[2];
};

namespace TalkView
{
	constexpr double WalkCmS = 140.0;    // au pas, en temps reel
	constexpr double TurnDegS = 60.0;    // [D] le corps ne tourne pas plus vite ; la tete, elle, tourne tout de suite

	struct FPose
	{
		FVector2D Cm = FVector2D::ZeroVector;
		float Yaw = 0.f;
		float SpeedCmS = 0.f;
		bool  bTalking = false;            // il est arrive : il regarde l'autre
		bool  bSpeaking = false;           // c'est lui qui parle en ce moment
	};

	/** Ou est ce personnage a l'instant T ? Faux s'il n'est pas encore apparu ou deja parti. */
	VOXELAISIMULATIONMODULE_API bool PoseAt(const FSimTalkView& V, int32 Who, double T, double Scale, FPose& Out);
	/** La replique en cours, INDEX_NONE avant et apres. */
	VOXELAISIMULATIONMODULE_API int32 LineAt(const FSimTalkView& V, double T);
	VOXELAISIMULATIONMODULE_API double PathLength(const TArray<FVector2D>& Path);
	/** Garde les MaxCm derniers centimetres d'un chemin (bFromEnd), ou les premiers. */
	VOXELAISIMULATIONMODULE_API void ClipPath(TArray<FVector2D>& Path, double MaxCm, bool bFromEnd);
	/** Premier et dernier instant ou quelque chose se voit. */
	VOXELAISIMULATIONMODULE_API void Window(const FSimTalkView& V, double Scale, double& OutFirst, double& OutLast);
}
