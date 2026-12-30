# SandPandaAnalytics — annexe technique

*[English version](TECHNICAL.md)*

Ce document décrit les données lues, les calculs et les fichiers produits par SandPandaAnalytics
(branche `main`). Pour une présentation générale, voir le [README](../README.fr.md).

Toutes les grandeurs sont en unités SI.

## Données lues

| Fichier | Usage |
|---|---|
| `Out/grain_<n>.txt` | positions, vitesses et rayons des sphères ; lus à partir de `grain_0.txt` tant que les numéros se suivent |
| `Out/container_<n>.txt` | géométrie du container : premier cône s'il y en a un, sinon boîte formée par les plans |

Tous les enregistrements sont chargés en mémoire. L'ordre des sphères est fixé par le premier fichier.

## Options

| Option | Effet |
|---|---|
| `-d dossier/`, `-directory` | dossier de la simulation (défaut : dossier courant) |
| `-h`, `-help` | aide |

Les options `-p`/`-parallel` et `-s`/`-sequential` sont acceptées mais n'ont pas d'effet sur les calculs.

## Calculs

Le container fournit la hauteur du fond z_min, le haut z_max et l'aire de la section A. Pour un cône,
c'est la section du rayon r0. Pour une boîte, c'est l'aire de la face horizontale.

### Profil de compacité

Pour chaque enregistrement, φ est calculée sur des plans horizontaux espacés de Δz = r_min/10 :

φ(z) = (1/A) Σ_grains π (r² − (z − z_i)²), pour les grains tels que |z − z_i| < r

C'est la fraction exacte de la section occupée par les grains au niveau z.

### Compacité de l'empilement

Le profil est coupé à son premier zéro (au-dessus de la surface libre). On écarte ensuite les 10 % les
plus bas et les 10 % les plus hauts, on borne les valeurs entre 0 et 1, et on prend la **médiane** de la
zone centrale.

### Énergies

Avec une masse volumique ρ = 2500 kg/m³, m = ρ (4/3) π r³ et I = (2/5) m r² :

- énergie potentielle : Σ m g (z_i − z_min), avec g = 9,81 m/s² ;
- énergie cinétique de translation : Σ ½ m v² ;
- énergie cinétique de rotation : Σ ½ I ω².

### Données de convection

Pour chaque grain et chaque paire d'enregistrements successifs (n−1, n) : déplacement vertical
Δz = z_n − z_(n−1), et position radiale r = √(x² + y²) à l'enregistrement n−1, mesurée depuis l'axe
x = y = 0.

## Fichiers produits

Colonnes séparées par des tabulations, 17 chiffres significatifs.

| Fichier | Colonnes |
|---|---|
| `PackingFraction/profile_<n>.txt` | `z  φ(z)` |
| `PackingFraction/packing_fraction.txt` | `n  φ` |
| `Energy/energy.txt` | `n  E_potentielle  E_cinétique_translation  E_cinétique_rotation` |
| `ConvectionData/convection_data.txt` | `Δz  r`, une ligne par grain et par paire d'enregistrements |

## Limites connues

- La masse volumique (2500 kg/m³) et la gravité (9,81 m/s² selon −z) sont fixées dans le code.
- La section utilisée pour un cône est celle du rayon r0 : le profil n'est exact que pour un cylindre.
- L'axe de la position radiale est supposé en x = y = 0.
- `Sources/Model/plan.cpp` inclut `GL/glu.h` sans s'en servir, ce qui empêche la compilation sans
  OpenGL. La PR #1 retire cette dépendance.
