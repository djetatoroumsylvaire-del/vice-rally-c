# Offroad Rush

Jeu de course automobile tout-terrain en C11 + SDL3, inspiré de l'univers open-world de
GTA 6 (Vice City) : soleil tropical, dunes de sable, mares de boue, palmiers — et une
physique de dérapage qui pardonne tout.

**Zéro asset externe** : monde, graphismes, sons et police bitmap sont 100 % générés
par le code. Une seule graine (`time(NULL)`) génère un monde unique à chaque partie.

## Compilation

Prérequis : CMake ≥ 3.16, un compilateur C11 (GCC, Clang, MSVC) et SDL3.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
build/Release/OffroadRush.exe     # Windows
./build/OffroadRush               # Linux/macOS
```

## Tests

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

15 tests unitaires couvrent : génération du monde (contenu, déterminisme, bornes),
physique de la voiture (départ, accélération, freinage, surfaces, collisions, bornes),
course (checkpoints, tours, décompte, IA, classement, mode libre).

## Jouer

| Touche | Action |
|---|---|
| `Z` / `W` / `↑` | Accélérer |
| `S` / `↓` | Freiner / marche arrière |
| `Q` / `A` / `←` | Tourner à gauche |
| `D` / `→` | Tourner à droite |
| `Échap` / `M` | Retour au menu |
| `R` | Rejouer (fin de course) |
| `F11` | Plein écran |

Le menu propose **Course** (1 à 5 tours, 0 à 3 adversaires IA) ou **Balade libre**
(sans décompte ni classement, pour explorer l'île).

## Terrain

| Surface | Vitesse max | Adhérence | Effet |
|---|---|---|---|
| Piste | 400 px/s | Excellente | Rapide, précis |
| Pelouse | 280 px/s | Bonne | Glisse légère, poussière |
| Sable | 190 px/s | Moyenne | Dérapages, nuages de poussière |
| Boue | 140 px/s | Faible | Très lent, projections |
| Mare | 70 px/s | Très faible | Quasi arrêt, éclaboussures |
| Rocher / palmier | — | — | Collision solide, rebond amorti |

## Architecture

```
src/
  world.h/.c   Monde procédural : terrains par bruit de valeur, piste en boucle
               à harmoniques, points de passage, obstacles (aucune dépendance SDL)
  car.h/.c     Physique 2 roues motrices simplifiée : traction + dérapage latéral,
               adhérence par surface, collisions avec rebond (aucune dépendance SDL)
  race.h/.c    Modes de jeu, checkpoints, tours, chronomètre, IA qui suit les
               waypoints et ralentit dans les virages (aucune dépendance SDL)
  render.h/.c  Caméra poursuite avec tremblement, tuiles texturées, voiture
               vectorielle, particules, mini-carte, HUD
  font.h/.c    Police bitmap 5×7 dessinée en code (atlas généré à l'init)
  sfx.h/.c     Sons synthétisés : moteur en boucle variable, dérapage, collision,
               checkpoint, tour, victoire, décompte
  main.c       Boucle de jeu, menu, entrées ZQSD + WASD + flèches
tests/
  test_logic.c 15 tests unitaires de la logique pure
```

La logique (`world`, `car`, `race`) ne contient **aucun** include SDL : elle compile
et se teste seule. Le rendu, la police et l'audio vivent dans des modules séparés.
