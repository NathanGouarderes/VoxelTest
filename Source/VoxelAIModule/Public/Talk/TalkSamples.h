#pragma once

#include "CoreMinimal.h"
#include "Talk/TalkScene.h"

// PNJ, phase 8D : vingt scenes fixes, une par situation. Le banc des modeles les fait ecrire dans les deux langues (40 textes),
// et les tests s'en servent. Toujours les memes : deux modeles se comparent sur le meme travail.
namespace TalkSamples
{
	constexpr int32 Num = 20;
	VOXELAIMODULE_API FTalkScene Make(int32 Index);
}
