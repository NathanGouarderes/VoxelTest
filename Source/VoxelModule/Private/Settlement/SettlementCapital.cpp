#include "Settlement/SettlementCapital.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"

namespace
{
	// Caractere de la carte -> code CapitalCell. false : caractere inconnu.
	bool CellOfChar(TCHAR Ch, uint8& Out)
	{
		switch (Ch)
		{
		case TEXT(' '): Out = CapitalCell::None;   return true;
		case TEXT('.'): Out = CapitalCell::Street; return true;
		case TEXT('P'): Out = CapitalCell::Plaza;  return true;
		case TEXT('+'): Out = CapitalCell::Block;  return true;
		case TEXT('g'): Out = CapitalCell::Garden; return true;
		case TEXT('X'): Out = CapitalCell::Void;   return true;
		case TEXT('#'): Out = CapitalCell::Wall;   return true;
		case TEXT('O'): Out = CapitalCell::Tower;  return true;
		case TEXT('G'): Out = CapitalCell::Gate;   return true;
		case TEXT('E'): Out = CapitalCell::Church; return true;
		case TEXT('H'): Out = CapitalCell::Hall;   return true;
		case TEXT('C'): Out = CapitalCell::Castle; return true;
		default:        Out = CapitalCell::Block;  return false;
		}
	}
}

bool FCapitalMap::Parse(const FString& Text, FCapitalMap& Out, FString& OutError)
{
	Out = FCapitalMap();

	// Lignes, sans les \r d'un fichier Windows : la meme carte donne la meme empreinte quelle que soit la fin de ligne.
	TArray<FString> Lines;
	Text.Replace(TEXT("\r"), TEXT("")).ParseIntoArray(Lines, TEXT("\n"), /*InCullEmpty*/ false);

	// ---- En-tete ----
	int32 L = 0;
	bool bSeparator = false;
	bool bHasAnchor = false;
	for (; L < Lines.Num(); ++L)
	{
		const FString Line = Lines[L].TrimStartAndEnd();
		if (Line == TEXT("---"))
		{
			bSeparator = true;
			++L;
			break;
		}
		if (Line.IsEmpty() || Line.StartsWith(TEXT("//"))) continue;

		FString Key, Value;
		if (!Line.Split(TEXT("="), &Key, &Value))
		{
			OutError = FString::Printf(TEXT("ligne %d : « cle = valeur » attendu, lu « %s »"), L + 1, *Line);
			return false;
		}
		Key = Key.TrimStartAndEnd().ToLower();
		Value = Value.TrimStartAndEnd();
		if (Key == TEXT("nom"))
		{
			Out.Name = Value;
		}
		else if (Key == TEXT("cellule_m"))
		{
			Out.CellM = FCString::Atof(*Value);
		}
		else if (Key == TEXT("angle"))
		{
			Out.bFixedAngle = !Value.Equals(TEXT("auto"), ESearchCase::IgnoreCase);
			Out.AngleDeg = Out.bFixedAngle ? FCString::Atod(*Value) : 0.0;
		}
		else if (Key == TEXT("centre"))
		{
			FString A, B;
			if (!Value.Split(TEXT(","), &A, &B))
			{
				OutError = FString::Printf(TEXT("ligne %d : centre = <colonne>,<ligne> attendu"), L + 1);
				return false;
			}
			Out.Anchor = FIntPoint(FCString::Atoi(*A.TrimStartAndEnd()), FCString::Atoi(*B.TrimStartAndEnd()));
			bHasAnchor = true;
		}
		else if (Key == TEXT("ruelles"))
		{
			Out.bInnerLanes = !Value.Equals(TEXT("non"), ESearchCase::IgnoreCase);
		}
		else if (Key == TEXT("routes"))
		{
			Out.bRoadsCut = !Value.Equals(TEXT("non"), ESearchCase::IgnoreCase);
		}
		else
		{
			OutError = FString::Printf(TEXT("ligne %d : cle inconnue « %s »"), L + 1, *Key);
			return false;
		}
	}
	if (!bSeparator)
	{
		OutError = TEXT("ligne « --- » introuvable : elle separe l'en-tete de la carte");
		return false;
	}

	// ---- Carte ----
	// Les lignes vides de la fin ne comptent pas ; celles du milieu sont des lignes hors carte.
	int32 Last = Lines.Num() - 1;
	while (Last >= L && Lines[Last].TrimEnd().IsEmpty()) --Last;
	Out.H = Last - L + 1;
	for (int32 k = L; k <= Last; ++k)
	{
		Out.W = FMath::Max(Out.W, Lines[k].TrimEnd().Len());
	}
	if (Out.W < 3 || Out.H < 3 || Out.W > 2000 || Out.H > 2000)
	{
		OutError = FString::Printf(TEXT("carte de %d x %d cellules : il en faut de 3 a 2000 de cote"), Out.W, Out.H);
		return false;
	}
	Out.Cells.SetNumZeroed(Out.W * Out.H);
	int32 Drawn = 0;
	for (int32 Row = 0; Row < Out.H; ++Row)
	{
		const FString& Line = Lines[L + Row];
		for (int32 Col = 0; Col < Out.W && Col < Line.Len(); ++Col)
		{
			uint8 Code = CapitalCell::None;
			if (!CellOfChar(Line[Col], Code)) ++Out.UnknownChars;
			Out.Cells[Row * Out.W + Col] = Code;
			Drawn += (Code != CapitalCell::None) ? 1 : 0;
		}
	}
	if (Drawn == 0)
	{
		OutError = TEXT("carte vide : aucune cellule dessinee");
		return false;
	}
	if (!bHasAnchor)
	{
		Out.Anchor = FIntPoint(Out.W / 2, Out.H / 2);
	}
	if (Out.CellM <= 0.f)
	{
		OutError = TEXT("cellule_m doit etre positive");
		return false;
	}
	if (Out.Name.IsEmpty())
	{
		Out.Name = TEXT("(sans nom)");
	}

	// Empreinte : cellules, taille, ancre, angle, ruelles, routes. Deux machines qui lisent deux fichiers differents
	// produiront des plans differents : la somme du journal le montrera.
	uint32 C = FCrc::MemCrc32(Out.Cells.GetData(), Out.Cells.Num());
	const int32 Meta[7] = { Out.W, Out.H, Out.Anchor.X, Out.Anchor.Y, Out.bFixedAngle ? FMath::RoundToInt(Out.AngleDeg * 1000.0) : -1,
		Out.bInnerLanes ? 1 : 0, Out.bRoadsCut ? 1 : 0 };
	C = FCrc::MemCrc32(Meta, sizeof(Meta), C);
	Out.Crc = C;
	return true;
}

TSharedPtr<const FCapitalMap, ESPMode::ThreadSafe> FCapitalMap::Load(const FString& Name, FString& OutError)
{
	// Un nom, pas un chemin : on ne lit que dans le dossier des capitales.
	if (Name.IsEmpty() || Name.Contains(TEXT("..")) || Name.Contains(TEXT("/")) || Name.Contains(TEXT("\\")) || Name.Contains(TEXT(":")))
	{
		OutError = FString::Printf(TEXT("nom de carte invalide « %s » (un nom de fichier sans dossier ni extension)"), *Name);
		return nullptr;
	}
	const FString Path = FPaths::ProjectContentDir() / TEXT("Settlement") / TEXT("Capitals") / (Name + TEXT(".txt"));
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		OutError = FString::Printf(TEXT("fichier introuvable : %s"), *Path);
		return nullptr;
	}
	TSharedPtr<FCapitalMap, ESPMode::ThreadSafe> Map = MakeShared<FCapitalMap, ESPMode::ThreadSafe>();
	if (!Parse(Text, *Map, OutError))
	{
		OutError = FString::Printf(TEXT("%s : %s"), *Path, *OutError);
		return nullptr;
	}
	return Map;
}
