#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weather/WeatherSim.h"
#include "WeatherClientComponent.generated.h"

// =====================================================================
//  Ce qu'un joueur recoit de la meteo : une FENETRE de cellules autour de lui, compressee a 8 octets par cellule.
//  Le serveur l'envoie a chaque pas de simulation (toutes les 10 minutes de jeu = 25 s reelles a la vitesse 24).
//  Le client garde les deux dernieres et interpole entre elles : le temps change en douceur, sans a-coup.
// =====================================================================

/** Octets par cellule dans FWeatherNetSnapshot::Bytes. */
namespace WeatherNet
{
	constexpr int32 BytesPerCell = 8;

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
 * Pose par le SERVEUR sur chaque PlayerController (UWeatherSubsystem), repliquee vers son seul proprietaire.
 * Chez le client, c'est la seule source de meteo : le rendu (phase 3) et le brouillard (phase 4) la liront.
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

	bool HasData() const { return Current.IsValid(); }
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
};
