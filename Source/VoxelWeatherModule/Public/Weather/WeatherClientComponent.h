#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weather/WeatherSim.h"
#include "WeatherClientComponent.generated.h"

// =====================================================================
//  Ce qu'un joueur recoit de la meteo : une FENETRE de cellules autour de lui, compressee a 12 octets par cellule
//  (8 pour l'air, 4 pour le sol et la saison depuis la phase 5).
//  Le serveur l'envoie a chaque pas de simulation (toutes les 10 minutes de jeu = 25 s reelles a la vitesse 24).
//  Le client garde les deux dernieres et interpole entre elles : le temps change en douceur, sans a-coup.
// =====================================================================

/** Octets par cellule dans FWeatherNetSnapshot::Bytes. */
namespace WeatherNet
{
	constexpr int32 BytesPerCell = 12;

	/** Compresse une cellule (precision : 0,5 C, 1/255, ~0,3 m/s, 0,5 hPa ; pluie sur une echelle en racine). */
	VOXELWEATHERMODULE_API void EncodeCell(const FWeatherCell& C, uint8* Out);
	VOXELWEATHERMODULE_API FWeatherCell DecodeCell(const uint8* In);
}

USTRUCT()
struct VOXELWEATHERMODULE_API FWeatherNetSnapshot
{
	GENERATED_BODY()

	/** Heure de jeu de cet etat (fin du pas de simulation). */
	UPROPERTY()
	double GameSeconds = 0.0;

	/** Duree d'un pas (s de jeu) : l'ecart attendu jusqu'au prochain etat. */
	UPROPERTY()
	float StepSeconds = 600.0f;

	/** Coin (X min, Y min) de la fenetre, en METRES du monde Unreal (cm / 100). Le client n'a pas besoin de la carte. */
	UPROPERTY()
	int32 OriginXM = 0;
	UPROPERTY()
	int32 OriginYM = 0;

	UPROPERTY()
	int32 CellM = 4000;

	UPROPERTY()
	uint8 SizeX = 0;
	UPROPERTY()
	uint8 SizeY = 0;

	/** SizeX * SizeY cellules, ligne par ligne (X croissant, puis Y croissant), WeatherNet::BytesPerCell chacune. */
	UPROPERTY()
	TArray<uint8> Bytes;

	bool IsValid() const { return SizeX > 0 && SizeY > 0 && Bytes.Num() == (int32)SizeX * SizeY * WeatherNet::BytesPerCell; }

	/** Etat interpole (bilineaire) au point du monde. Faux si le point sort de la fenetre. */
	bool Sample(const FVector& WorldCm, FWeatherCell& Out) const;
	/** Cellule (I, J) de la fenetre, decompressee. */
	FWeatherCell GetCell(int32 I, int32 J) const;
};

/**
 * Un eclair, decide par le serveur : quelques octets (environ 24), jamais de geometrie. Chaque client en tire
 * le meme trace (meme graine) et le dessine lui-meme.
 */
USTRUCT()
struct VOXELWEATHERMODULE_API FWeatherLightningNet
{
	GENERATED_BODY()

	/** Heure de jeu de l'eclair (le client le joue a reception ; l'heure sert au debug et aux phases suivantes). */
	UPROPERTY()
	double GameSeconds = 0.0;

	/** Point d'impact (ou centre de la lueur), en METRES du monde Unreal. */
	UPROPERTY()
	int32 XM = 0;
	UPROPERTY()
	int32 YM = 0;

	/** Altitude du sol au point d'impact selon la carte (cm du monde). Le client l'affine en visant le vrai terrain. */
	UPROPERTY()
	int32 GroundZCm = 0;

	/** Graine du trace (zigzags, branches) et du scintillement. */
	UPROPERTY()
	uint16 Seed = 0;

	/** Puissance 0..255 : eclat de la lumiere. */
	UPROPERTY()
	uint8 Energy = 0;

	/** Bit 0 : l'eclair touche le sol (sinon il reste dans le nuage). */
	UPROPERTY()
	uint8 Flags = 0;

	bool HitsGround() const { return (Flags & 1) != 0; }
};

/**
 * Pose par le SERVEUR sur chaque PlayerController (UWeatherSubsystem), repliquee vers son seul proprietaire.
 * Chez le client, c'est la seule source de meteo : le rendu (UWeatherRenderSubsystem, phase 3) la lit, le brouillard (phase 4) la lira.
 */
UCLASS(ClassGroup = (Weather))
class VOXELWEATHERMODULE_API UWeatherClientComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWeatherClientComponent();

	/** Serveur -> proprietaire. Fiable : un message tous les 25 s, il ne doit pas se perdre (sinon 50 s sans mise a jour). */
	UFUNCTION(Client, Reliable)
	void ClientReceiveWeather(const FWeatherNetSnapshot& Snapshot);

	/**
	 * Serveur -> proprietaire : un eclair a moins de LightningSendRadiusKm. Non fiable : un eclair perdu ne manque
	 * a personne, et le renvoyer en retard (apres une perte) le montrerait au mauvais moment.
	 */
	UFUNCTION(Client, Unreliable)
	void ClientLightning(const FWeatherLightningNet& Strike);

	/** Rendu : prend les eclairs recus depuis le dernier appel (au plus 16 ; les plus vieux sont jetes). */
	void TakeStrikes(TArray<FWeatherLightningNet>& Out);
	int32 GetReceivedStrikes() const { return ReceivedStrikes; }

	bool HasData() const { return Current.IsValid(); }
	const FWeatherNetSnapshot& GetPrevious() const { return Previous; }
	const FWeatherNetSnapshot& GetCurrent() const { return Current; }

	/**
	 * Meteo au point du monde a l'heure de jeu GameSeconds, interpolee dans l'espace ET dans le temps.
	 * Le client affiche avec un pas de retard (10 min de jeu) : il interpole entre les deux derniers etats recus.
	 */
	bool SampleAt(const FVector& WorldCm, double GameSeconds, FWeatherCell& Out) const;

	/** Octets recus depuis le debut (debug : Weather.Info). */
	int64 GetReceivedBytes() const { return ReceivedBytes; }
	int32 GetReceivedCount() const { return ReceivedCount; }

	// Tenue de compte du SERVEUR (jamais repliquee) : le premier envoi attend une seconde apres la creation
	// du composant, le temps qu'il soit cree chez le client (un RPC vers un composant pas encore cree serait perdu).
	double ServerCreatedRealSeconds = -1.0;
	bool bServerSentOnce = false;

private:
	FWeatherNetSnapshot Previous;
	FWeatherNetSnapshot Current;
	int64 ReceivedBytes = 0;
	int32 ReceivedCount = 0;
	TArray<FWeatherLightningNet> PendingStrikes;
	int32 ReceivedStrikes = 0;
};
