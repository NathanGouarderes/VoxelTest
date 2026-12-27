# Phase 7 : le cimetiere a dessiner (plus tard, en voxels)

La simulation a maintenant un lieu « cimetiere » (`ELocationKind::Cemetery`, type de lieu `Cemetery`). Il n'a **aucun decor** :
les PNJ en deuil y vont, y restent 45 minutes, et repartent. Ce qui suit decrit ce qu'il faudra dessiner ; rien n'est ecrit.

## Ou il est

- **Le village du plan a une eglise** (`EBuildingType::Church`, la premiere du site dans l'ordre du plan) : le point du cimetiere
  est le centre de l'eglise (`FSimTownLayout::CemeteryMeters`, rempli par `UNpcLandSubsystem`). Le decor devra donc se poser **a cote** de l'eglise, cote
  oppose a la rue, sur la parcelle de l'eglise ou juste derriere.
- **Pas d'eglise** (village de test, banc) : premiere cellule libre de 20 m sur des anneaux qui commencent juste au-dela de la
  maison la plus eloignee du centre du village. C'est le bord du village, la ou un cimetiere de campagne se trouvait.
- La cellule de 20 m est marquee « batiment » : aucune parcelle ne s'y installera.

## Ce qu'il faudrait

- Un enclos d'environ 20 m x 20 m (une cellule), muret de pierres seches de 1 m, une entree de 2 m tournee vers l'eglise ou la rue.
- Une croix de bois ou de pierre au centre, 3 a 4 m.
- Des tombes : une par mort du village depuis le debut de la simulation serait trop ; une rangee de 10 a 20 tertres bas
  (0,5 m) avec une petite croix de bois suffit. Plus tard, le nombre de tertres pourrait suivre la chronique des deces.
- Un if ou un tilleul dans un coin (les cimetieres de village en ont souvent un).
- Rien qui bloque le passage : les PNJ entrent jusqu'au centre et restent debout.

## Ce que voient les joueurs aujourd'hui

Rien : les PNJ du village simule marchent jusqu'au point du cimetiere, y restent, puis reviennent. Pendant une fuite courte
sans famille ailleurs, un fugitif s'y isole le jour (c'est le bord du village).
