#pragma once

#include "CoreMinimal.h"

// Capitale dessinee a la main (option D, phase 6). Une carte texte : un caractere = une cellule de la grille du
// generateur (LotCellM, 4 m). Fichier : Content/Settlement/Capitals/<nom>.txt, mode d'emploi dans LISEZMOI.txt du
// meme dossier.
//
//   En-tete (avant la ligne « --- ») : lignes « cle = valeur », commentaires commencant par « // ».
//     nom       = Aurelle          nom affiche dans le journal
//     cellule_m = 4                taille d'une cellule : doit etre egale a LotCellM, sinon la carte est refusee
//     angle     = auto | <degres>  orientation : auto = celle du site (sa route principale), sinon l'angle donne
//     centre    = <col>,<ligne>    case posee sur le centre du site (defaut : le milieu de la carte)
//     ruelles   = oui | non        oui : le generateur coupe les ilots trop profonds par des ruelles (comme ailleurs)
//     routes    = oui | non        oui : une route du monde taille sa rue dans les ilots ('+') et ouvre une porte la
//                                  ou elle croise le mur ; non : elle s'arrete au bord du dessin (son revetement de
//                                  terrain passe alors sous ce qui est dessine)
//
//   Carte (apres « --- ») : colonne -> +X du plan du site, ligne -> +Y (la premiere ligne est au bord -Y, comme
//   sur le plan PNG de Settlement.DumpSite). Les lignes courtes sont completees par des espaces.
//     (espace) hors de la carte : le generateur procedural decide (faubourgs, champs)
//     .  rue            P  place          +  ilot : parcelles et maisons tracees par le generateur
//     g  jardin, verger, cimetiere (jamais bati)                 X  vide (ni rue ni maison)
//     #  mur d'enceinte O  tour sur le mur G  porte (passage dans le mur)
//     E  eglise (les E voisins forment UNE eglise : leur rectangle englobant ; clocher a l'arriere)
//     H  halle (meme regle)               C  chateau (rectangle : murs, tours, porte et donjon generes)
namespace CapitalCell
{
	constexpr uint8 None   = 0;    // ' '
	constexpr uint8 Street = 1;    // '.'
	constexpr uint8 Plaza  = 2;    // 'P'
	constexpr uint8 Block  = 3;    // '+'
	constexpr uint8 Garden = 4;    // 'g'
	constexpr uint8 Void   = 5;    // 'X'
	constexpr uint8 Wall   = 6;    // '#'
	constexpr uint8 Tower  = 7;    // 'O'
	constexpr uint8 Gate   = 8;    // 'G'
	constexpr uint8 Church = 9;    // 'E'
	constexpr uint8 Hall   = 10;   // 'H'
	constexpr uint8 Castle = 11;   // 'C'

	// Mur, tour ou porte : la ligne de l'enceinte.
	FORCEINLINE bool IsRampart(uint8 C) { return C == Wall || C == Tower || C == Gate; }
}

struct VOXELMODULE_API FCapitalMap
{
	FString Name;
	int32 W = 0;                       // colonnes
	int32 H = 0;                       // lignes
	TArray<uint8> Cells;               // CapitalCell, index Ligne * W + Colonne
	FIntPoint Anchor = FIntPoint::ZeroValue;   // case (colonne, ligne) posee sur le centre du site
	bool bFixedAngle = false;          // angle donne par la carte (sinon : celui du site)
	double AngleDeg = 0.0;
	bool bInnerLanes = true;
	bool bRoadsCut = true;             // « routes = oui »
	float CellM = 4.f;
	uint32 Crc = 0;                    // empreinte du contenu : a comparer entre machines (journal)
	int32 UnknownChars = 0;            // caracteres inconnus, lus comme '+'

	FORCEINLINE uint8 At(int32 Col, int32 Row) const
	{
		return (Col >= 0 && Col < W && Row >= 0 && Row < H) ? Cells[Row * W + Col] : CapitalCell::None;
	}

	// Lit le texte d'une carte. false (et OutError) si elle est inutilisable ; Out n'est alors pas a utiliser.
	static bool Parse(const FString& Text, FCapitalMap& Out, FString& OutError);
	// Content/Settlement/Capitals/<Name>.txt. Nul (et OutError) si le fichier manque ou si la carte est invalide.
	static TSharedPtr<const FCapitalMap, ESPMode::ThreadSafe> Load(const FString& Name, FString& OutError);
};
