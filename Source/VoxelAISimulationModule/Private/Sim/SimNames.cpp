#include "Sim/SimNames.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/StringTableRegistry.h"
#include "Internationalization/StringTableCore.h"

// Phase 11A : les noms. Prefixe "Nam".
namespace
{
	// Phase 11E : les discours simples, a part des noms.
	FName NamSpeeches(const TCHAR* Language)
	{
		static const FName Fr = TEXT("SimSpeechesFr"), En = TEXT("SimSpeechesEn");
		static const bool bLoaded = []
		{
			LOCTABLE_FROMFILE_GAME("SimSpeechesFr", "SimSpeechesFr", "SimCatalog/Speeches_fr.csv");
			LOCTABLE_FROMFILE_GAME("SimSpeechesEn", "SimSpeechesEn", "SimCatalog/Speeches_en.csv");
			return true;
		}();
		(void)bLoaded;
		return FCString::Strcmp(Language, TEXT("en")) == 0 ? En : Fr;
	}

	FName NamTable(const TCHAR* Language)
	{
		// Une table par langue, chargee une fois. Le fichier est dans Content : DefaultGame.ini l'empaquete deja.
		static const FName Fr = TEXT("SimNamesFr"), En = TEXT("SimNamesEn");
		static const bool bLoaded = []
		{
			LOCTABLE_FROMFILE_GAME("SimNamesFr", "SimNamesFr", "SimCatalog/Names_fr.csv");
			LOCTABLE_FROMFILE_GAME("SimNamesEn", "SimNamesEn", "SimCatalog/Names_en.csv");
			return true;
		}();
		(void)bLoaded;
		return FCString::Strcmp(Language, TEXT("en")) == 0 ? En : Fr;
	}

	bool NamFind(const TCHAR* Language, const FString& Key, FString& Out)
	{
		const FStringTableConstPtr Table = FStringTableRegistry::Get().FindStringTable(Key.StartsWith(TEXT("Speech.")) ? NamSpeeches(Language) : NamTable(Language));
		return Table.IsValid() && Table->GetSourceString(Key, Out);
	}
}

bool HasSimName(const TCHAR* Language, const FString& Key) { FString S; return NamFind(Language, Key, S); }

FString SimNameTextIn(const TCHAR* Language, const FString& Key)
{
	FString S;
	return NamFind(Language, Key, S) ? S : Key;
}

FString SimNameText(const FString& Key)
{
	const FCulturePtr Culture = FInternationalization::Get().GetCurrentLanguage();
	return SimNameTextIn(Culture.IsValid() && Culture->GetTwoLetterISOLanguageName() == TEXT("en") ? TEXT("en") : TEXT("fr"), Key);
}

const TCHAR* PowerKey(EPowerSource Power)
{
	switch (Power)
	{
	case EPowerSource::Ki:    return TEXT("Ki");
	case EPowerSource::Mana:  return TEXT("Mana");
	case EPowerSource::Fruit: return TEXT("Fruit");
	default:                  return TEXT("None");
	}
}

const TCHAR* NameFormKey(ENameForm Form)
{
	static const TCHAR* Keys[] = { TEXT("One"), TEXT("Many"), TEXT("The"), TEXT("Of") };
	return Form < ENameForm::Count ? Keys[(int32)Form] : Keys[0];
}

FString PowerName(EPowerSource Power, ENameForm Form) { return SimNameText(FString::Printf(TEXT("Power.%s.%s"), PowerKey(Power), NameFormKey(Form))); }
FString SchoolName(FName School, ENameForm Form) { return SimNameText(FString::Printf(TEXT("School.%s.%s"), *School.ToString(), NameFormKey(Form))); }
