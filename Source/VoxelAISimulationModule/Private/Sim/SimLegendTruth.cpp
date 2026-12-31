#include "Sim/SimLegendTruth.h"
#include "Sim/SimWorld.h"
#include "Sim/SimLegend.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimLegendTruth, Log, All);

// Phase 11D. Noms prefixes "Tru". Aucun UE_LOG de ce fichier ne prend un nombre.
bool ParseLegendTruth(const FString& Json, const FSimWorld& World, FLegendTruth& Out, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { OutErrors.Add(TEXT("LegendSecrets.json : JSON illisible")); return false; }
	if (!World.LegendBook.IsValid()) { return false; }
	auto Read = [&OutErrors, &Out, &Root](const TCHAR* Table, FName Key, int64 Min, int64 Max)
	{
		const TSharedPtr<FJsonObject>* Rows = nullptr;
		double V = 0;
		if (!Root->TryGetObjectField(Table, Rows) || !(*Rows)->TryGetNumberField(Key.ToString(), V) || V == 0) { return; }   // vide ou 0 : pas encore remplie
		if (V != FMath::FloorToDouble(V) || V < (double)Min || V > (double)Max) { OutErrors.Add(FString::Printf(TEXT("LegendSecrets.json : la force de '%s' est hors des bornes"), *Key.ToString())); return; }
		Out.Own.Add(Key, (int64)V);
	};
	for (const FLegendDef& L : World.LegendBook->Legends) { Read(TEXT("Legends"), L.Key, LegendLimits::GodMin, LegendLimits::GodMax); }
	const FMasterDef* First = nullptr;
	for (const FMasterDef& M : World.LegendBook->Masters)
	{
		Read(TEXT("Masters"), M.Key, LegendLimits::MasterMin, 1000000000);
		if (M.Rank == 1) { First = &M; }
	}
	// Le premier est strictement au-dessus de tous. On dit QUI casse l'ordre, jamais de combien.
	if (const int64* Top = First ? Out.Own.Find(First->Key) : nullptr)
	{
		for (const FMasterDef& M : World.LegendBook->Masters)
		{
			const int64* Its = M.Rank != 1 ? Out.Own.Find(M.Key) : nullptr;
			if (Its && *Its >= *Top) { OutErrors.Add(FString::Printf(TEXT("LegendSecrets.json : '%s' ne peut pas egaler le premier des grands maitres"), *M.Key.ToString())); }
		}
	}
	return OutErrors.Num() == Before;
}

void LoadLegendTruth(FSimWorld& World)
{
	World.LegendTruth.Reset();
	FString Text;
	const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("SimServer"), TEXT("LegendSecrets.json"));
	if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToString(Text, *Path)) { return; }
	const TSharedPtr<FLegendTruth> Truth = MakeShared<FLegendTruth>();
	TArray<FString> Errors;
	if (!ParseLegendTruth(Text, World, *Truth, Errors))
	{
		for (const FString& E : Errors) { UE_LOG(LogSimLegendTruth, Error, TEXT("%s"), *E); }
		return;                                                     // une fiche fausse : aucune valeur, plutot qu'un ordre du monde casse
	}
	World.LegendTruth = Truth;
}

int64 LegendForce(const FSimWorld& World, FName Key)
{
	const int64* Own = World.LegendTruth.IsValid() ? World.LegendTruth->Own.Find(Key) : nullptr;
	if (!Own) { return -1; }
	const int32 God = FindLegend(World, Key);
	return *Own + (God != INDEX_NONE ? PrayerForce(LegendPrayer(World, God)) : 0);   // un grand maitre ne prend RIEN a personne
}

FString AdminLegendForce(const FSimWorld& World, FName Key)
{
	const int64 Force = LegendForce(World, Key);
	return Force < 0 ? FString(TEXT("force non remplie dans LegendSecrets.json")) : FString::Printf(TEXT("force %lld"), (long long)Force);
}
