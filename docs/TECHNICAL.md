# SandPandaAnalytics — technical appendix

*[Version française](TECHNIQUE.md)*

This document describes the data read, the computations and the files produced by SandPandaAnalytics
(`main` branch). For a general presentation, see the [README](../README.md).

All quantities are in SI units.

## Data read

| File | Use |
|---|---|
| `Out/grain_<n>.txt` | positions, velocities and radii of the spheres; read from `grain_0.txt` as long as the numbers are consecutive |
| `Out/container_<n>.txt` | container geometry: the first cone if there is one, otherwise the box made of planes |

All records are loaded into memory. The order of the spheres is set by the first file.

## Options

| Option | Effect |
|---|---|
| `-d directory/`, `-directory` | simulation directory (default: current directory) |
| `-h`, `-help` | help |

The `-p`/`-parallel` and `-s`/`-sequential` options are accepted but have no effect on the
computations.

## Computations

The container gives the bottom height z_min, the top z_max and the cross-section area A. For a cone,
this is the cross-section of radius r0. For a box, it is the area of the horizontal face.

### Packing fraction profile

For each record, φ is computed on horizontal planes spaced Δz = r_min/10 apart:

φ(z) = (1/A) Σ_grains π (r² − (z − z_i)²), over the grains such that |z − z_i| < r

This is the exact fraction of the cross-section occupied by the grains at height z.

### Packing fraction of the packing

The profile is cut at its first zero (above the free surface). The lowest 10 % and the highest 10 %
are then discarded, the values are bounded between 0 and 1, and the **median** of the central zone is
taken.

### Energies

With a density ρ = 2500 kg/m³, m = ρ (4/3) π r³ and I = (2/5) m r²:

- potential energy: Σ m g (z_i − z_min), with g = 9.81 m/s²;
- translational kinetic energy: Σ ½ m v²;
- rotational kinetic energy: Σ ½ I ω².

### Convection data

For each grain and each pair of successive records (n−1, n): vertical displacement
Δz = z_n − z_(n−1), and radial position r = √(x² + y²) at record n−1, measured from the axis
x = y = 0.

## Files produced

Tab-separated columns, 17 significant digits.

| File | Columns |
|---|---|
| `PackingFraction/profile_<n>.txt` | `z  φ(z)` |
| `PackingFraction/packing_fraction.txt` | `n  φ` |
| `Energy/energy.txt` | `n  E_potential  E_kinetic_translation  E_kinetic_rotation` |
| `ConvectionData/convection_data.txt` | `Δz  r`, one line per grain and per pair of records |

## Known limitations

- The density (2500 kg/m³) and gravity (9.81 m/s² along −z) are fixed in the code.
- The cross-section used for a cone is that of radius r0: the profile is exact only for a cylinder.
- The axis for the radial position is assumed to be at x = y = 0.
- `Sources/Model/plan.cpp` includes `GL/glu.h` without using it, which prevents building without
  OpenGL. PR #1 removes this dependency.
