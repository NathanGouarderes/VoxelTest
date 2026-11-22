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
}