# PNJ phase 6 : le moteur de decision general

Ecrite pendant la nuit du 17/12, recompilee et verifiee le 27/12, commitee le 27/12.

## Ce qui change

Chaque activite de la journee (artisanat, champ, entraide, cuisine, transport, sommeil, repas, detente, visite, fuite)
devient une **option notee**. La note est un produit de termes lisibles (capacite, zele, interet, urgence, faim, fatigue,
nuit, stress, soiree, place libre, inertie, habitude, projet, sociabilite, famille, danger). La fiche PNJ affiche, pour
le dernier choix, les options, leur note et leurs termes.

- **Pas d'oscillation** : on ne change d'activite en cours que si la nouvelle note depasse l'ancienne de 30 %
  (`FMindRules::SwitchMargin`), et une nouvelle ne peut interrompre qu'apres une heure.
- **Habitudes** : faire la meme chose a la meme heure les jours precedents donne un bonus (jusqu'a 15 %).
- **Projets** : reserve de grain, epargne, visite a la famille, repos ; recalcules au reveil, ils poussent les activites
  qui les servent. La visite a la famille est une nouvelle activite (`ENpcActivity::Visit`).
- **Interruptions** : un danger (cratere, commande `VoxelAI.Danger`) interrompt tout de suite ceux qui l'entendent ;
  ils fuient vers un abri (`ENpcActivity::Flee`) et gagnent du stress. Le travail interrompu est garde 3 jours et
  repris ensuite.
- Sauvegarde version 8 (`SimWorldMind`).

## Tests

`VoxelSim.Mind.NoOscillation`, `DangerInterrupts`, `SheetScores`, `HabitsAndProjects` ; les 66 tests `VoxelSim` passent.

## Bancs de 20 ans (100 foyers, morts de faim)

| banc | phase 5 | phase 6 |
|---|---|---|
| none1 | 97 | 103 |
| none2..5 | 0 | 0 |
| plain1 | 256 | 288 |
| plain2 | 99 | 104 |
| plain3 | 1 | 1 |

Environ +9 % de morts de faim, concentres sur les memes mauvaises annees (prix au plus haut). Le bug des foyers sans
terre (plain1) est corrige a part, dans le commit suivant.
