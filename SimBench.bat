@echo off
rem =====================================================================
rem  Banc d'essai de la simulation (tuto Phase 0.7) : trois graines, 365 jours chacune.
rem  Chaque graine ecrit dans Saved\SimBench\seed_N : summary.csv, fingerprints.txt, timings.txt, journal\.
rem  S'arrete au premier echec (catalogue invalide = 1, invariant viole = 2, ecriture = 3).
rem  Ajoute -utility a ARGS pour la decision par utilite (phase B) au lieu de la regle bete.
rem  Profil : ajoute -trace=cpu -tracefile=SimBench.utrace et ouvre le fichier dans Unreal Insights.
rem  L'editeur doit etre compile (VoxelTestEditor Win64 Development).
rem =====================================================================
setlocal
if "%UE_ROOT%"=="" set UE_ROOT=F:\UE\UE5.8
set PROJ=%~dp0VoxelTest.uproject
set OUT=%~dp0Saved\SimBench
set ARGS=-days=365 -households=20 %*

for %%S in (1 2 3) do (
  echo === Graine %%S ===
  "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJ%" -run=SimBench -seed=%%S -out="%OUT%" %ARGS% -unattended -nullrhi -nosplash -nopause -stdout
  if errorlevel 1 (
    echo Graine %%S : ECHEC
    exit /b 1
  )
)
echo Termine. Resultats dans %OUT%
endlocal
