# SandPandaAnalytics

*[Version française](README.fr.md)*

**SandPandaAnalytics** is the post-processing tool for [SandPanda](https://github.com/francoisludewig/SandPanda)
simulations. It reads all the records of a simulation and computes the quantities used to study
packings: packing fraction profile, mean packing fraction, energies, grain displacements for the study
of convection.

It is a command-line program, suited to batch processing, for example on a compute server after each
simulation.

> SandPandaAnalytics is part of a suite of five programs (see [The SandPanda ecosystem](#the-sandpanda-ecosystem)).
> Definitions and file formats are in the appendix [docs/TECHNICAL.md](docs/TECHNICAL.md).

## Features

- **Packing fraction profile** φ(z) for each record, computed exactly from sphere cross-sections.
- **Packing fraction of the packing** for each record: median of the profile without its edges (the
  bottom and top 10 % are discarded).
- **Energies** for each record: potential energy and translational and rotational kinetic energies.
- **Convection data**: vertical displacement of each grain between two records, with its radial
  position.
- **Containers**: cone or cylinder, or box made of planes.

## Building

Requirements: a C++20 compiler, CMake ≥ 3.5, OpenMP.

```bash
git clone https://github.com/francoisludewig/SandPandaAnalytics.git
cd SandPandaAnalytics
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j
make install        # installs SandPandaAnalytics in ~/.local/bin
```

## Usage

```bash
SandPandaAnalytics -d /path/to/simulation/
```

The program reads `Out/grain_<n>.txt` and `Out/container_<n>.txt`, then writes into the simulation
directory:

| Directory | Files |
|---|---|
| `PackingFraction/` | `profile_<n>.txt` (φ(z) per record), `packing_fraction.txt` (packing fraction per record) |
| `Energy/` | `energy.txt` |
| `ConvectionData/` | `convection_data.txt` |

The files are tab-separated columns, directly readable by gnuplot or Python.

## The SandPanda ecosystem

```mermaid
flowchart LR
    D["SandPandaDesign<br/>setup design"] -->|"Export/"| S["SandPanda<br/>DEM simulation"]
    Q["SandPandaScheduler<br/>job queue"] -->|starts| S
    S -->|"Out/"| V["SandPandaViewer<br/>visualisation"]
    S -->|"Out/"| A["SandPandaAnalytics<br/>post-processing"]
    S -->|"Start_stop/"| D
```

| Program | Role |
|---|---|
| [SandPandaDesign](https://github.com/francoisludewig/SandPandaDesign) | Graphical interface: builds the container and the grains, sets the parameters |
| [SandPanda](https://github.com/francoisludewig/SandPanda) | DEM simulation engine |
| [SandPandaScheduler](https://github.com/francoisludewig/SandPandaScheduler) | Job queue for simulations on a compute server |
| [SandPandaViewer](https://github.com/francoisludewig/SandPandaViewer) | 3D visualisation, image and video export |
| **SandPandaAnalytics** | Post-processing |

## Work in progress

- Analysis of contact forces: stresses per slice as a function of depth (between grains and on the
  wall), Janssen effect and its reverse, apparent mass, coordination number, anisotropies, force
  distribution, gnuplot scripts —
  [PR #1](https://github.com/francoisludewig/SandPandaAnalytics/pull/1).

## Author

François Ludewig.

## Licence

No licence has been chosen for this repository yet. Without a licence, the code can be read, but all
rights remain reserved by the author.
