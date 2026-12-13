#pragma once

#include "CoreMinimal.h"

// =====================================================================
//  Code HLSL des noeuds "Custom" des materiaux de la meteo (phase 3).
//  Le commandlet UWeatherAssetsCommandlet le recopie dans les materiaux qu'il genere : c'est ICI qu'on lit
//  et qu'on modifie le rendu, puis on relance le commandlet. Dans un noeud Custom :
//    - chaque entree arrive sous son nom ; une texture arrive avec son echantillonneur, nomme <Nom>Sampler ;
//    - une entree en coordonnees "grand monde" (LWC) arrive en float3 deja ramene pres de zero ;
//    - les sorties supplementaires sont des variables a remplir, sous leur nom ; "return" donne la sortie principale.
// =====================================================================
namespace WeatherMaterialCode
{
	// -----------------------------------------------------------------
	//  Nuages : densite d'un echantillon de la couche nuageuse (Volumetric Cloud).
	//  Entrees :
	//    Pos      position relative au coin de la fenetre meteo (cm) ; seuls x et y servent
	//    NormAlt  0 = base de la couche, 1 = sommet (noeud Cloud Sample Attributes)
	//    Cov      fenetre meteo : r = nuages, g = pluie (racine de l'intensite), b = orage
	//    Shape    bruit 3D de forme ; Erosion : bruit 3D plus fin, qui ronge les bords
	//    Win      xy = taille de la fenetre (cm), z = epaisseur de la couche (cm), w = extinction par metre
	//    Wind     xy = decalage du bruit par le vent (cm), z = taille d'une tuile du bruit de forme (cm)
	//    Flash    xy = eclair relatif au coin de la fenetre (cm), z = altitude dans la couche (cm), w = intensite
	//    Extra    x = rayon de la lueur d'un eclair (cm), y = luminance ambiante du ciel (cd/m2)
	//  Sorties : return = albedo ; Extinction ; Emissive (lueur des eclairs)
	// -----------------------------------------------------------------
	inline const TCHAR* const CloudDensity = TEXT(R"HLSL(
float2 UV = Pos.xy / Win.xy;
float4 W = Texture2DSampleLevel(Cov, CovSampler, UV, 0.0);
float Cover = W.r;
float Rain = W.g;
float Storm = W.b;
// Hauteur des nuages : 15 a 40 % de la couche selon la couverture ; un orage (cumulonimbus) monte au sommet.
float Top = lerp(lerp(0.15, 0.4, Cover), 1.0, Storm);
// Profil : base nette (5 % de la couche), sommet arrondi (sur la moitie haute du nuage).
float Profile = saturate(NormAlt / 0.05) * saturate((Top - NormAlt) / max(0.5 * Top, 0.02));
// Bruit de forme, deplace par le vent. La couverture fixe le seuil : couverture 1 -> le bruit entier est nuage.
float3 P = float3(Pos.xy + Wind.xy, NormAlt * Win.z);
float Base = Texture3DSampleLevel(Shape, ShapeSampler, P / Wind.z, 0.0).r;
float D = saturate((Base * Profile - (1.0 - Cover)) / max(Cover, 0.05));
if (D > 0.0)
{
	// Bords ronges par un bruit 8 fois plus fin (la tuile fine divise la grosse : pas de saut au bouclage du vent).
	float Detail = Texture3DSampleLevel(Erosion, ErosionSampler, P * (8.0 / Wind.z), 0.0).r;
	D = saturate(D - (1.0 - D) * Detail * 0.5);
}
// Nuages de pluie et d'orage un peu plus denses (au plus x2), donc plus sombres par en dessous. Plus fort,
// la base vue de loin devient noire : la lumiere n'y entre plus du tout.
Extinction = D * Win.w * (1.0 + 0.5 * Rain + 0.5 * Storm);
// Albedo : un peu plus gris sous la pluie et l'orage.
float3 Albedo = lerp(float3(0.92, 0.92, 0.94), float3(0.62, 0.64, 0.68), saturate(0.6 * Rain + Storm));
// Lueur d'un eclair : gaussienne autour du point de l'eclair, seulement dans le nuage.
float3 F = float3(Pos.xy, NormAlt * Win.z) - Flash.xyz;
float Glow = Flash.w * exp(-dot(F, F) / max(Extra.x * Extra.x, 1.0));
// Lumiere du ciel diffusee dans le nuage. Le moteur ajoute "Emissive" par metre traverse : en le liant a
// l'extinction, un nuage epais tend vers la luminance Extra.y au lieu du noir (base d'un nuage vue de loin).
Emissive = float3(0.75, 0.82, 1.0) * Glow * D + Albedo * Extra.y * Extinction;
return Albedo;
)HLSL");

	// -----------------------------------------------------------------
	//  Nuages : densite "conservatrice" (rapide). Le moteur ne calcule la vraie densite que la ou celle-ci
	//  n'est pas nulle : il saute le ciel vide. Elle doit etre > 0 partout ou la vraie l'est.
	//  Entrees : Pos, NormAlt, Cov, Win (comme ci-dessus). Sortie : x = 1 si un nuage est possible.
	// -----------------------------------------------------------------
	inline const TCHAR* const CloudConservative = TEXT(R"HLSL(
float4 W = Texture2DSampleLevel(Cov, CovSampler, Pos.xy / Win.xy, 0.0);
float Top = lerp(lerp(0.15, 0.4, W.r), 1.0, W.b);
return float4((W.r > 0.001 && NormAlt <= Top) ? 1.0 : 0.0, 0.0, 0.0, 0.0);
)HLSL");

	// -----------------------------------------------------------------
	//  Pluie et neige : place de chaque goutte (deplacement des sommets, World Position Offset).
	//  Chaque instance du maillage (un carre de 1 m) est UNE goutte ou UN flocon. Sa place ne depend que de son
	//  hasard (InstRand) et d'un decalage commun calcule par le C++ (chute + vent - camera, modulo la boite) : les
	//  gouttes restent fixes dans le monde quand la camera bouge, et la boite les ramene toujours autour d'elle.
	//  Entrees :
	//    VPos      position du sommet relative a la camera (cm), avant ce deplacement
	//    UV        coin du carre (0..1)
	//    InstRand      hasard de l'instance (0..1)
	//    Box       xyz = taille de la boite (cm), w = part des gouttes visibles (intensite)
	//    RainOff   xyz = decalage des gouttes (cm), w = vitesse de chute de la pluie (cm/s)
	//    SnowOff   xyz = decalage des flocons (cm), w = part de flocons (0 = pluie, 1 = neige)
	//    Look      x = longueur d'une goutte (cm), y = largeur (cm), z = taille d'un flocon (cm), w = temps (s)
	//    Wind      xy = vent (cm/s), z = 1 si l'abri est actif, w = demi-cote de la carte d'abri (cm)
	//    OccCenter xyz = centre de la capture d'abri relatif a la camera (cm)
	//    Occ       profondeur vue du dessus (cm sous la capture)
	//  Sortie : le deplacement a appliquer au sommet.
	// -----------------------------------------------------------------
	inline const TCHAR* const PrecipOffset = TEXT(R"HLSL(
// Trois hasards de plus tires de InstRand (meme valeur pour les 4 coins de la goutte).
float3 Seed = frac(sin(float3(InstRand * 12.9898, InstRand * 78.233, InstRand * 37.719)) * 43758.5453);
float RShow = frac(sin(InstRand * 93.989) * 24634.6345);
float RSnow = frac(sin(InstRand * 51.977) * 12345.6789);
bool bSnow = RSnow < SnowOff.w;
bool bShow = RShow < Box.w;
// Place dans la boite, relative a la camera.
float3 Off = bSnow ? SnowOff.xyz : RainOff.xyz;
float3 P = frac(Seed + Off / Box.xyz) * Box.xyz - 0.5 * Box.xyz;
if (bSnow)
{
	// Les flocons tourbillonnent un peu (30 cm), chacun a son rythme.
	P.xy += 30.0 * float2(sin(Look.w * 1.3 + InstRand * 60.0), cos(Look.w * 0.9 + InstRand * 80.0));
}
// Abri : sous un toit (ou sous la roche), la goutte disparait.
// Capture vue du dessus : l'image va vers +Y a droite et vers -X en bas.
if (bShow && Wind.z > 0.5)
{
	float2 D = (P.xy - OccCenter.xy) / (2.0 * Wind.w);
	float2 OccUV = float2(0.5 + D.y, 0.5 - D.x);
	if (all(OccUV > 0.0) && all(OccUV < 1.0))
	{
		float Depth = Texture2DSampleLevel(Occ, OccSampler, OccUV, 0.0).r;
		if (P.z < OccCenter.z - Depth - 20.0)
		{
			bShow = false;
		}
	}
}
float2 C = UV * 2.0 - 1.0;
float3 ToDrop = normalize(P + float3(0.0, 0.0, 0.001));
float3 Q;
if (bSnow)
{
	// Flocon : petit carre face a la camera.
	float3 Right = normalize(cross(float3(0.0, 0.0, 1.0), ToDrop) + float3(0.0001, 0.0, 0.0));
	float3 Up = cross(ToDrop, Right);
	Q = P + (Right * C.x + Up * C.y) * (0.5 * Look.z);
}
else
{
	// Goutte : trait allonge dans le sens de sa chute (vent compris), tourne vers la camera.
	float3 Axis = normalize(float3(Wind.xy, -RainOff.w));
	float3 Side = normalize(cross(Axis, ToDrop) + float3(0.0, 0.0001, 0.0));
	Q = P + Side * (C.x * 0.5 * Look.y) + Axis * (C.y * 0.5 * Look.x);
}
if (!bShow)
{
	Q = P;   // les 4 coins au meme point : un carre vide, rien a dessiner
}
return Q - VPos;
)HLSL");

	// -----------------------------------------------------------------
	//  Pluie et neige : couleur et opacite d'un pixel.
	//  Entrees : UV, InstRand, SnowOff (w = part de flocons), Tint (rgb lumiere du ciel, a opacite d'une goutte),
	//            PPos (position du pixel relative a la camera, cm).
	//  Sorties : return = couleur ; Opacity.
	// -----------------------------------------------------------------
	inline const TCHAR* const PrecipLook = TEXT(R"HLSL(
float RSnow = frac(sin(InstRand * 51.977) * 12345.6789);   // meme tirage que pour le deplacement
bool bSnow = RSnow < SnowOff.w;
float2 C = UV * 2.0 - 1.0;
float A = bSnow
	? saturate(1.0 - dot(C, C))                                        // flocon : disque doux
	: saturate(1.0 - abs(C.x)) * saturate(1.0 - C.y * C.y) * Tint.a;   // goutte : trait fin, pointes effacees
// Rien a moins de 30 cm de l'oeil, puis apparition sur 1,2 m : pas de grosse goutte collee a l'ecran.
A *= saturate((length(PPos) - 30.0) / 120.0);
Opacity = A;
return Tint.rgb * (bSnow ? 1.0 : 0.7);
)HLSL");

	// -----------------------------------------------------------------
	//  Surfaces mouillees : opacite du decal qui assombrit et fait briller le sol autour de la camera.
	//  Entrees : PPos (position du point du sol relative a la camera, cm),
	//            Wet (x opacite, y demi-cote du decal (cm), z abri actif, w demi-cote de l'abri (cm)),
	//            OccCenter, Occ (comme pour la pluie).
	//  Sortie : opacite du decal.
	// -----------------------------------------------------------------
	inline const TCHAR* const WetDecal = TEXT(R"HLSL(
float A = Wet.x;
// Fondu en cercle, sur les 60 % exterieurs du rayon : vu en rasant, un fondu court ferait un bord net au loin.
A *= saturate((Wet.y - length(PPos.xy)) / (0.6 * Wet.y));
if (A > 0.0 && Wet.z > 0.5)
{
	// Sous un toit : sec.
	float2 D = (PPos.xy - OccCenter.xy) / (2.0 * Wet.w);
	float2 OccUV = float2(0.5 + D.y, 0.5 - D.x);
	if (all(OccUV > 0.0) && all(OccUV < 1.0))
	{
		float Depth = Texture2DSampleLevel(Occ, OccSampler, OccUV, 0.0).r;
		if (PPos.z < OccCenter.z - Depth - 30.0)
		{
			A = 0.0;
		}
	}
}
return A;
)HLSL");

	// -----------------------------------------------------------------
	//  Neige au sol (phase 5) : opacite du decal. Entrees : PPos (position relative a la camera, cm),
	//  Snow (x epaisseur cm, y rayon du decal cm, z abri actif, w demi-cote de l'abri cm), NoiseOff (xy camera
	//  modulo 100 m), OccCenter, Occ (carte d'abri, comme la pluie).
	//  La neige ne tient que sur les faces tournees vers le ciel : la normale vient des derivees de la position
	//  a l'ecran (les voxels ont des faces planes, elle est donc exacte) ; un decal ne lit pas la normale du sol.
	//  Sous 8 cm, elle fait des plaques : bruit de valeur de 1 m (et 25 cm), qui se repete tous les 100 m pour
	//  rester precis en float loin de l'origine.
	// -----------------------------------------------------------------
	inline const TCHAR* const SnowDecal = TEXT(R"HLSL(
float3 Nrm = normalize(cross(ddx(PPos), ddy(PPos)));
if (dot(Nrm, -PPos) < 0.0)
{
	Nrm = -Nrm;   // tournee vers la camera
}
float Up = saturate((Nrm.z - 0.55) / 0.3);
float A = Up * saturate((Snow.y - length(PPos.xy)) / (0.4 * Snow.y));
if (A <= 0.0)
{
	return 0.0;
}
// Bruit de valeur periodique : cellule I (entiers), periode Per cellules.
float Noise = 0.0;
float Scale = 100.0;
float Weight = 0.65;
float Per = 100.0;
for (int Oct = 0; Oct < 2; ++Oct)
{
	float2 P = (PPos.xy + NoiseOff.xy) / Scale;
	float2 I = floor(P);
	float2 F = P - I;
	F = F * F * (3.0 - 2.0 * F);
	float4 C = float4(I, I + 1.0);
	C = C - Per * floor(C / Per);
	float H00 = frac(sin(dot(C.xy, float2(12.9898, 78.233))) * 43758.5453);
	float H10 = frac(sin(dot(C.zy, float2(12.9898, 78.233))) * 43758.5453);
	float H01 = frac(sin(dot(C.xw, float2(12.9898, 78.233))) * 43758.5453);
	float H11 = frac(sin(dot(C.zw, float2(12.9898, 78.233))) * 43758.5453);
	Noise += Weight * lerp(lerp(H00, H10, F.x), lerp(H01, H11, F.x), F.y);
	Scale *= 0.25;
	Per *= 4.0;
	Weight = 0.35;
}
// Couverture : pleine des 8 cm ; en dessous, les plaques grandissent avec l'epaisseur.
float Cover = saturate(Snow.x / 8.0);
A *= Cover >= 1.0 ? 1.0 : saturate((Cover * 1.2 - Noise) * 6.0);
if (A > 0.0 && Snow.z > 0.5)
{
	// Sous un toit : pas de neige (meme lecture que la pluie et le sol mouille).
	float2 D = (PPos.xy - OccCenter.xy) / (2.0 * Snow.w);
	float2 OccUV = float2(0.5 + D.y, 0.5 - D.x);
	if (all(OccUV > 0.0) && all(OccUV < 1.0))
	{
		float Depth = Texture2DSampleLevel(Occ, OccSampler, OccUV, 0.0).r;
		if (PPos.z < OccCenter.z - Depth - 30.0)
		{
			A = 0.0;
		}
	}
}
return A;
)HLSL");

	// -----------------------------------------------------------------
	//  Eclair : couleur emise. Entrees : VC (couleur des sommets : a = 1 tronc, 0,45 branche),
	//  Bolt (rgb couleur, a intensite). Sortie : couleur emise (materiau additif, sans eclairage).
	// -----------------------------------------------------------------
	inline const TCHAR* const BoltEmissive = TEXT(R"HLSL(
return Bolt.rgb * Bolt.a * VC.a;
)HLSL");
}
