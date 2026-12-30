#pragma once

#include "CoreMinimal.h"

// =====================================================================
//  Les noms provisoires (phase 11A) : un seul endroit a changer, Content/SimCatalog/Names_fr.csv et Names_en.csv.
//  Le code et les sauvegardes ne connaissent que des cles. L'essai Faith.NamesLiveInOneFile le verifie.
// =====================================================================
enum class EPowerSource : uint8 { None = 0, Ki = 1, Mana = 2, Fruit = 3, Count };

// Quatre formes : une phrase ne colle jamais « du » et un nom.
enum class ENameForm : uint8 { One = 0, Many = 1, The = 2, Of = 3, Count };

/** Un texte de la table, dans la langue du jeu (francais, sinon anglais). La cle elle-meme si elle manque : cela se voit. */
VOXELAISIMULATIONMODULE_API FString SimNameText(const FString& Key);
/** La meme, dans une langue choisie : "fr" ou "en". */
VOXELAISIMULATIONMODULE_API FString SimNameTextIn(const TCHAR* Language, const FString& Key);
VOXELAISIMULATIONMODULE_API bool    HasSimName(const TCHAR* Language, const FString& Key);

VOXELAISIMULATIONMODULE_API const TCHAR* PowerKey(EPowerSource Power);      // "Ki", "Mana", "Fruit"
VOXELAISIMULATIONMODULE_API const TCHAR* NameFormKey(ENameForm Form);
VOXELAISIMULATIONMODULE_API FString PowerName(EPowerSource Power, ENameForm Form = ENameForm::The);
VOXELAISIMULATIONMODULE_API FString SchoolName(FName School, ENameForm Form = ENameForm::The);
