#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "SimBenchCommandlet.generated.h"

/**
 * Banc d'essai de la simulation (tuto Phase 0.7), sans affichage ni monde Unreal.
 *
 *   UnrealEditor-Cmd.exe VoxelTest.uproject -run=SimBench -seed=1 -days=365 [-households=20] [-utility]
 *                        [-out=<dossier>] [-nojournal] -unattended -nullrhi -nosplash
 *
 * Compile le catalogue (Content/SimCatalog), cree un village, allume la vie quotidienne, puis avance jour par jour :
 * invariants (arret au premier manquement), empreinte de l'etat, ligne du resume CSV, journal d'actions.
 * Ecrit dans <out>/seed_<graine>/ : summary.csv, fingerprints.txt, timings.txt, journal/mois_XX.csv.
 *
 * Code de retour : 0 = tout va bien ; 1 = catalogue invalide ; 2 = invariant viole ; 3 = erreur d'ecriture.
 * Le .bat SimBench.bat (racine du projet) lance trois graines et s'arrete au premier echec.
 * Profil : ajouter -trace=cpu -tracefile=<fichier>.utrace et ouvrir le fichier dans Unreal Insights.
 */
UCLASS()
class USimBenchCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	USimBenchCommandlet();
	virtual int32 Main(const FString& Params) override;
};
