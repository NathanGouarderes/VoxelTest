#pragma once

#include "CoreMinimal.h"

// =====================================================================
//  VIE DES VILLES, phase 8 : les GESTES des personnages proches.
//
//  Le pack d'animations n'a que l'arret, la marche et la course. Un geste est donc fabrique par le code, par-dessus
//  l'animation : ou vont les mains, combien le dos se penche, ou regarde la tete, et quel outil est tenu.
//   1) TownGesture::Sample (ici)      : geste + temps -> une pose, dans le repere du corps. Fonction pure, aucun os.
//   2) ATownResidentActor             : passe d'une pose a l'autre en douceur, place l'outil.
//   3) UTownAnimInstance              : plie les os pour que les mains arrivent la (bras : cinematique inverse).
//
//  Repere du corps : X devant, Y a droite, Z en haut, en cm, pour une personne de 180 cm (l'echelle du personnage fait
//  le reste : un enfant a les memes gestes, en plus petit). Origine : entre les pieds.
// =====================================================================

enum class ETownGesture : uint8
{
	None,        // l'animation seule
	Speak,       // parle avec les mains
	Listen,      // ecoute : bras croises, mains sur les hanches ou bras le long du corps
	Hoe,         // beche son champ, se repose de temps en temps sur le manche
	HoeCarry,    // outil sur l'epaule, en marchant
	Spear,       // garde : lance tenue droite
	SpearReady,  // garde en alerte : lance en avant
	Sell,        // marchand : ouvre les bras, hele les passants
	Browse,      // client : se penche sur l'etal, montre du doigt, reflechit
	Pant,        // enfant essouffle, mains sur les cuisses
	Cower,       // accroupi de peur, mains sur la tete
	CoverHead,   // court sous la pluie, un bras au-dessus de la tete
	Wave,        // salue de la main
	Sow,         // seme a la volee : puise dans son sac, lance devant lui
	Weed,        // sarcle : petits coups de houe au ras du sol
	Reap,        // moissonne a la faucille, courbe
	SheafCarry,  // rentre de la moisson, une gerbe sur l'epaule
	// Phase 9D, dans les batiments :
	Eat,         // assis, porte le pain a sa bouche
	Craft,       // travaille sur un etabli
	Nurse,       // penche sur un malade
	Slump,       // assis, abattu
	Pilloried,   // debout, les mains a hauteur du cou, tete basse
	// Phase 11E, dans un rassemblement :
	Preach,      // parle a une foule : un bras se leve, l'autre s'ouvre
	PrayKi,      // le ki : bien campe, les mains devant le ventre, un souffle lent
	PrayMana,    // le mana : les mains ouvertes devant soi, comme un livre
	PrayFruit,   // les fruits : la main sur la poitrine, le regard au loin
	HandUp,      // il vote oui
	Dance,
	Spar,        // un concours a mains nues : garde haute, coups retenus
	Mourn,       // les mains jointes, la tete basse
	Count
};

enum class ETownProp : uint8 { None, Hoe, Spear, Mug, SeedBag, Sickle, Sheaf };

struct FTownGesturePose
{
	float Bend = 0.f;        // degres : dos penche en avant
	float Twist = 0.f;       // degres : buste tourne vers la droite
	float Sit = 0.f;         // 1 : assis sur un tabouret de 45 cm
	float HeadYaw = 0.f;     // degres, vers la droite
	float HeadPitch = 0.f;   // degres, vers le haut
	FVector Hand[2] = { FVector(0.0, 25.0, 90.0), FVector(0.0, -25.0, 90.0) };   // paumes : droite, gauche
	float HandAlpha[2] = { 0.f, 0.f };   // 0 : la main suit l'animation ; 1 : elle est la ou le geste la met
	float Grip[2] = { 0.f, 0.f };        // 1 : doigts fermes
	// L'outil passe par la main droite, dans cette direction (du manche vers le fer).
	ETownProp Prop = ETownProp::None;
	FVector PropDir = FVector::UpVector;
};

namespace TownGesture
{
	// RealSeconds : temps reel commun a toutes les machines (secondes de jeu / rythme). Seed : l'habitant.
	// bMug : il tient une chope (taverne), quel que soit le geste.
	VOXELTOWNLIFEMODULE_API FTownGesturePose Sample(ETownGesture Gesture, double RealSeconds, uint32 Seed, bool bMug = false);
	VOXELTOWNLIFEMODULE_API const TCHAR* Name(ETownGesture Gesture);
}
