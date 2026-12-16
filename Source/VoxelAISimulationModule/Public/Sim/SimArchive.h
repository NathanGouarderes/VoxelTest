#pragma once

#include "CoreMinimal.h"

namespace SimArchive
{
	// Enum <-> uint8, avec controle des bornes au chargement (fichier corrompu ou incompatible).
	template <typename TEnum>
	void SerializeEnum(FArchive& Ar, TEnum& Value)
	{
		uint8 Raw = static_cast<uint8>(Value);
		Ar << Raw;
		if (Ar.IsLoading())
		{
			if (Raw >= static_cast<uint8>(TEnum::Count))
			{
				Ar.SetError();
				Raw = 0;
			}
			Value = static_cast<TEnum>(Raw);
		}
	}

	// FName <-> texte. Une archive "brute" (fichier) ne sait pas toujours ecrire un FName :
	// on ecrit donc sa chaine, lisible par toutes les archives et stable d'une execution a l'autre.
	inline void SerializeName(FArchive& Ar, FName& Name)
	{
		FString Text;
		if (Ar.IsSaving() && !Name.IsNone())
		{
			Text = Name.ToString();                                  // None = chaine vide
		}
		Ar << Text;
		if (Ar.IsLoading())
		{
			Name = Text.IsEmpty() ? FName() : FName(*Text);
		}
	}
}