#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "TalkBenchCommandlet.generated.h"

// PNJ, phase 8D : fait ecrire les quarante memes textes a un modele, avec le vrai programme et le vrai controle.
//   -run=TalkBench -model=fichier.gguf [-threads=4] [-gpu=0] [-out=resultat.json]
UCLASS()
class UTalkBenchCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
