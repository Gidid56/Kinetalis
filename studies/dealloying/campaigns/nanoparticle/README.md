# Nanoparticle dealloying

Geometry inspired by McCue et al., *Apparent Inverse Gibbs-Thomson Effect in Dealloyed Nanoporous Nanoparticles*, Phys. Rev. Lett. **108**, 225503 (2012), https://doi.org/10.1103/PhysRevLett.108.225503.

A spherical, randomly occupied FCC Ag-Au alloy particle is cut from a cubic lattice surrounded by vacant sites. All boundaries are periodic, with vacant padding separating periodic images. The default initial clearance is 1 nm per side. No Wulff relaxation, initial pore, or substrate is imposed. The simulation uses a centered particle; the reusable geometry factory also supports inverted geometry and random center offsets.

The initial size scan uses radii of 8, 11, 18 and 30 Au atom diameters (approximately particle diameters of 4, 6, 10 and 17 nm) and Au contents of 15, 25 and 35 at.%. The atom diameter is twice the Au display radius, consistent with the FCC nearest-neighbor spacing used to construct the lattice. The temperature is 300 K.

This is a geometry-oriented exploratory campaign, not a reproduction of the published kinetic results. It uses Kinetalis's existing LinearBondBreaking model with the Erlebacher rate-law preset, an illustrative fixed model potential of 0.98 V (inspired by Fig. 1), one replicate per setup, and a one-minute wall-clock limit per simulation. No mechanism-investigation calibration is used. Change these settings before conducting a quantitative potential scan. The paper also permits Ag diffusion; the current study model need not reproduce that process selection.

## Interactive viewer

The viewer entry point in `apps/viewer/main.cpp` starts with a 25 at.% Au nanoparticle of radius 30 atom diameters (8.64 nm, diameter 17.28 nm), at 0.98 V and 300 K, with 1 nm of initial vacuum padding. Edit the setup arguments directly to explore different conditions. The basic analysis plan imposes no campaign time limit or pore-regime stopping conditions.

## Optional batch campaign

Select the campaign with:

```cpp
#include "dealloying/campaigns/nanoparticle/campaigns.h"
// ...
batch.run(dealloying::campaigns::nanoparticle::size_scan);
```
