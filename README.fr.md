# SandPandaAnalytics

*[English version](README.md)*

**SandPandaAnalytics** est l'outil de post-traitement des simulations
[SandPanda](https://github.com/francoisludewig/SandPanda). Il lit tous les enregistrements d'une
simulation et calcule les grandeurs utiles à l'étude des empilements : profil de compacité, compacité
moyenne, énergies, déplacements des grains pour l'étude de la convection.

C'est un programme en ligne de commande, adapté au traitement par lots, par exemple sur un serveur de
calcul après chaque simulation.

> SandPandaAnalytics fait partie d'une suite de cinq logiciels (voir [L'écosystème SandPanda](#lécosystème-sandpanda)).
> Les définitions et formats de fichiers sont dans l'annexe [docs/TECHNIQUE.md](docs/TECHNIQUE.md).

## Fonctionnalités

- **Profil de compacité** φ(z) pour chaque enregistrement, calculé exactement par sections de sphères.
- **Compacité de l'empilement** pour chaque enregistrement : médiane du profil sans les bords (les
  10 % du bas et du haut sont écartés).
- **Énergies** pour chaque enregistrement : énergie potentielle et énergies cinétiques de translation
  et de rotation.
- **Données de convection** : déplacement vertical de chaque grain entre deux enregistrements, avec sa
  position radiale.
- **Containers** : cône ou cylindre, ou boîte formée de plans.

## Compilation

Prérequis : un compilateur C++20, CMake ≥ 3.5, OpenMP.

```bash
git clone https://github.com/francoisludewig/SandPandaAnalytics.git
cd SandPandaAnalytics
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j
make install        # installe SandPandaAnalytics dans ~/.local/bin
```

## Utilisation

```bash
SandPandaAnalytics -d /chemin/vers/simulation/
```

Le programme lit `Out/grain_<n>.txt` et `Out/container_<n>.txt`, puis écrit dans le dossier de la
simulation :

| Dossier | Fichiers |
|---|---|
| `PackingFraction/` | `profile_<n>.txt` (φ(z) par enregistrement), `packing_fraction.txt` (compacité par enregistrement) |
| `Energy/` | `energy.txt` |
| `ConvectionData/` | `convection_data.txt` |

Les fichiers sont des colonnes séparées par des tabulations, lisibles directement par gnuplot ou Python.

## L'écosystème SandPanda

```mermaid
flowchart LR
    D["SandPandaDesign<br/>conception du dispositif"] -->|"Export/"| S["SandPanda<br/>simulation DEM"]
    Q["SandPandaScheduler<br/>file d'attente"] -->|lance| S
    S -->|"Out/"| V["SandPandaViewer<br/>visualisation"]
    S -->|"Out/"| A["SandPandaAnalytics<br/>post-traitement"]
    S -->|"Start_stop/"| D
```

| Logiciel | Rôle |
|---|---|
| [SandPandaDesign](https://github.com/francoisludewig/SandPandaDesign) | Interface graphique : construction du container, des grains et choix des paramètres |
| [SandPanda](https://github.com/francoisludewig/SandPanda) | Moteur de simulation DEM |
| [SandPandaScheduler](https://github.com/francoisludewig/SandPandaScheduler) | File d'attente de simulations sur un serveur de calcul |
| [SandPandaViewer](https://github.com/francoisludewig/SandPandaViewer) | Visualisation 3D, export d'images et de vidéos |
| **SandPandaAnalytics** | Post-traitement |

## Développements en cours

- Analyse des forces de contact : contraintes par tranche en fonction de la profondeur (entre les grains
  et sur la paroi), effet Janssen et son inverse, masse apparente, coordinence, anisotropies,
  distribution des forces, scripts gnuplot —
  [PR #1](https://github.com/francoisludewig/SandPandaAnalytics/pull/1).

## Auteur

François Ludewig.

## Licence

Aucune licence n'est encore définie pour ce dépôt. En l'absence de licence, le code peut être consulté,
mais tous les droits restent réservés à l'auteur.
