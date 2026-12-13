#include "Weather/WeatherClientComponent.h"
#include "VoxelWeatherModule.h"

// =====================================================================
//  Compression d'une cellule : 12 octets
//    0 temperature  : (T + 64) x 2            -> -64 .. +63,5 C, pas de 0,5 C
//    1 humidite     : x 255
//    2 nuages       : x 255
//    3 pluie        : racine(p / 50) x 255    -> 0 .. 50 mm/h ; fine pres de zero (0,1 mm/h = code 11)
//    4 neige (4 bits de poids faible) | orage (4 bits de poids fort) : x 15
//    5 vent est     : signe, x 3,5            -> +-36 m/s, pas de 0,3 m/s
//    6 vent nord    : idem
//    7 pression     : signe, x 2              -> +-63 hPa, pas de 0,5 hPa
//  Phase 5 (sol et saison), 4 octets de plus :
//    8 neige au sol : racine(cm / 400) x 255   -> 0 .. 4 m ; fine pres de zero (1 cm = code 13)
//    9 glace        : cm                       -> 0 .. 255 cm
//   10 vegetation   : x 255
//   11 automne      : x 255
// =====================================================================
namespace WeatherNet
{
	namespace
	{
		uint8 ToByte(float V, float Scale, float Offset)
		{
			return (uint8)FMath::Clamp(FMath::RoundToInt((V + Offset) * Scale), 0, 255);
		}
		uint8 ToSigned(float V, float Scale)
		{
			return (uint8)(int8)FMath::Clamp(FMath::RoundToInt(V * Scale), -127, 127);
		}
	}

	void EncodeCell(const FWeatherCell& C, uint8* Out)
	{
		Out[0] = ToByte(C.TempC, 2.0f, 64.0f);
		Out[1] = ToByte(C.Humidity, 255.0f, 0.0f);
		Out[2] = ToByte(C.Cloud, 255.0f, 0.0f);
		Out[3] = ToByte(FMath::Sqrt(FMath::Max(C.PrecipMmH, 0.0f) / 50.0f), 255.0f, 0.0f);
		const uint8 Snow = (uint8)FMath::Clamp(FMath::RoundToInt(C.Snow * 15.0f), 0, 15);
		const uint8 Storm = (uint8)FMath::Clamp(FMath::RoundToInt(C.Storm * 15.0f), 0, 15);
		Out[4] = (uint8)(Snow | (Storm << 4));
		Out[5] = ToSigned(C.WindU, 3.5f);
		Out[6] = ToSigned(C.WindV, 3.5f);
		Out[7] = ToSigned(C.PressureHPa, 2.0f);
		Out[8] = ToByte(FMath::Sqrt(FMath::Max(C.SnowDepthCm, 0.0f) / 400.0f), 255.0f, 0.0f);
		Out[9] = ToByte(C.IceCm, 1.0f, 0.0f);
		Out[10] = ToByte(C.Green, 255.0f, 0.0f);
		Out[11] = ToByte(C.Autumn, 255.0f, 0.0f);
	}

	FWeatherCell DecodeCell(const uint8* In)
	{
		FWeatherCell C;
		C.TempC = In[0] / 2.0f - 64.0f;
		C.Humidity = In[1] / 255.0f;
		C.Cloud = In[2] / 255.0f;
		const float P = In[3] / 255.0f;
		C.PrecipMmH = P * P * 50.0f;
		C.Snow = (In[4] & 15) / 15.0f;
		C.Storm = (In[4] >> 4) / 15.0f;
		C.WindU = (int8)In[5] / 3.5f;
		C.WindV = (int8)In[6] / 3.5f;
		C.PressureHPa = (int8)In[7] / 2.0f;
		const float S = In[8] / 255.0f;
		C.SnowDepthCm = S * S * 400.0f;
		C.IceCm = (float)In[9];
		C.Green = In[10] / 255.0f;
		C.Autumn = In[11] / 255.0f;
		return C;
	}

	/** A + (B - A) x T, champ par champ. */
	FWeatherCell LerpCell(const FWeatherCell& A, const FWeatherCell& B, float T)
	{
		FWeatherCell R;
		R.TempC = FMath::Lerp(A.TempC, B.TempC, T);
		R.Humidity = FMath::Lerp(A.Humidity, B.Humidity, T);
		R.Cloud = FMath::Lerp(A.Cloud, B.Cloud, T);
		R.PrecipMmH = FMath::Lerp(A.PrecipMmH, B.PrecipMmH, T);
		R.Snow = FMath::Lerp(A.Snow, B.Snow, T);
		R.Storm = FMath::Lerp(A.Storm, B.Storm, T);
		R.WindU = FMath::Lerp(A.WindU, B.WindU, T);
		R.WindV = FMath::Lerp(A.WindV, B.WindV, T);
		R.PressureHPa = FMath::Lerp(A.PressureHPa, B.PressureHPa, T);
		R.Lift = FMath::Lerp(A.Lift, B.Lift, T);
		R.SnowDepthCm = FMath::Lerp(A.SnowDepthCm, B.SnowDepthCm, T);
		R.IceCm = FMath::Lerp(A.IceCm, B.IceCm, T);
		R.Green = FMath::Lerp(A.Green, B.Green, T);
		R.Autumn = FMath::Lerp(A.Autumn, B.Autumn, T);
		return R;
	}
}

FWeatherCell FWeatherNetSnapshot::GetCell(int32 I, int32 J) const
{
	if (!IsValid())
	{
		return FWeatherCell();
	}
	const int32 CI = FMath::Clamp(I, 0, SizeX - 1);
	const int32 CJ = FMath::Clamp(J, 0, SizeY - 1);
	return WeatherNet::DecodeCell(&Bytes[(CI + CJ * SizeX) * WeatherNet::BytesPerCell]);
}

bool FWeatherNetSnapshot::Sample(const FVector& WorldCm, FWeatherCell& Out) const
{
	if (!IsValid())
	{
		return false;
	}
	// Position en cellules, comptee depuis le CENTRE de la premiere : l'interpolation va de centre en centre.
	const double FX = (WorldCm.X / 100.0 - OriginXM) / CellM - 0.5;
	const double FY = (WorldCm.Y / 100.0 - OriginYM) / CellM - 0.5;
	if (FX < -0.5 || FY < -0.5 || FX > SizeX - 0.5 || FY > SizeY - 0.5)
	{
		return false;
	}
	const double CX = FMath::Clamp(FX, 0.0, (double)(SizeX - 1));
	const double CY = FMath::Clamp(FY, 0.0, (double)(SizeY - 1));
	const int32 X0 = FMath::Min((int32)CX, SizeX - 1);
	const int32 Y0 = FMath::Min((int32)CY, SizeY - 1);
	const float TX = (float)(CX - X0);
	const float TY = (float)(CY - Y0);
	const FWeatherCell Bottom = WeatherNet::LerpCell(GetCell(X0, Y0), GetCell(X0 + 1, Y0), TX);
	const FWeatherCell Top = WeatherNet::LerpCell(GetCell(X0, Y0 + 1), GetCell(X0 + 1, Y0 + 1), TX);
	Out = WeatherNet::LerpCell(Bottom, Top, TY);
	return true;
}

UWeatherClientComponent::UWeatherClientComponent()
{
	PrimaryComponentTick.bCanEverTick = false;   // rien a faire a chaque image : le rendu viendra lire
	SetIsReplicatedByDefault(true);
}

void UWeatherClientComponent::ClientReceiveWeather_Implementation(const FWeatherNetSnapshot& Snapshot)
{
	if (!Snapshot.IsValid())
	{
		return;
	}
	ReceivedBytes += Snapshot.Bytes.Num() + 32;   // + l'en-tete (heure, origine, tailles), environ
	++ReceivedCount;
	Previous = MoveTemp(Current);
	Current = Snapshot;
	if (ReceivedCount == 1)
	{
		// Une seule fois : preuve que la chaine serveur -> client fonctionne (Weather.Info donne la suite).
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | premiere meteo recue : fenetre %d x %d cellules, %d octets"),
			Snapshot.SizeX, Snapshot.SizeY, Snapshot.Bytes.Num());
	}
}

bool UWeatherClientComponent::SampleAt(const FVector& WorldCm, double GameSeconds, FWeatherCell& Out) const
{
	FWeatherCell Cur;
	if (!Current.Sample(WorldCm, Cur))
	{
		return false;
	}
	FWeatherCell Prev;
	const double Span = Current.GameSeconds - Previous.GameSeconds;
	if (!Previous.IsValid() || Span <= 0.0 || !Previous.Sample(WorldCm, Prev))
	{
		Out = Cur;
		return true;
	}
	// Affichage avec un pas de retard : a l'arrivee d'un etat, on part du precedent et on glisse vers lui.
	const float T = (float)FMath::Clamp((GameSeconds - Current.StepSeconds - Previous.GameSeconds) / Span, 0.0, 1.0);
	Out = WeatherNet::LerpCell(Prev, Cur, T);
	return true;
}

void UWeatherClientComponent::ClientLightning_Implementation(const FWeatherLightningNet& Strike)
{
	++ReceivedStrikes;
	// File bornee : si le rendu ne lit pas (fenetre reduite, rendu coupe), on ne garde que les 16 derniers.
	if (PendingStrikes.Num() >= 16)
	{
		PendingStrikes.RemoveAt(0);
	}
	PendingStrikes.Add(Strike);
}

void UWeatherClientComponent::TakeStrikes(TArray<FWeatherLightningNet>& Out)
{
	Out = MoveTemp(PendingStrikes);
	PendingStrikes.Reset();
}
