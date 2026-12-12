# Nanoparticle dealloying

**Explore how particle size and composition influence dealloying and morphology evolution.**

The geometry is inspired by McCue et al., *Apparent Inverse Gibbs-Thomson Effect in Dealloyed Nanoporous Nanoparticles*, Phys. Rev. Lett. **108**, 225503 (2012), [DOI](https://doi.org/10.1103/PhysRevLett.108.225503).

## Campaign

[`size_scan()`](campaigns.h) constructs spherical random FCC Ag–Au particles, with a fixed center and explicit vacuum padding in a fully periodic cubic lattice. The initial microstate is a dense spherical alloy with a free surface on a fixed lattice.

| Parameter | Setting |
| --- | --- |
| Radius | 8, 11, 18, 30 Au display diameters |
| Au fraction | 15, 25, 35 at.% |
| Temperature | 300 K |
| Model potential | 0.98 V |
| Kinetics | LinearBondBreaking, historical Erlebacher preset |
| Vacuum padding | 1 nm nominal |
| Replicates | 1 per setup |
| Stop | One-minute computational limit |

The radii correspond to nominal particle diameters of approximately 4.6, 6.3, 10.4 and 17.3 nm. The Au display diameter is 0.288 nm and defines the FCC nearest-neighbor spacing used here. The campaign records basic diagnostics, time and surface statistics.

## Interactive exploration

~~~cpp
#include "dealloying/setups/setups.h"
#include "dealloying/analysis/plans.h"
#include "viewer/viewer.h"

using namespace physics::unit::literals;
using namespace studies::dealloying;

viewer::Viewer window;
auto setup = setups::nanoparticle(0.25, 0.98_V, 300_K, 8.64_nm);
window.create<Simulation>(setup, analysis::plans::statistics);
return window.run().exec();
~~~

The example displays a particle with 25 at.% Au and nominal radius 8.64 nm.

## Run the scan

~~~cpp
#include "dealloying/projects/nanoparticle/campaigns.h"

// Given a batch runner for the default dealloying model:
runner.run<studies::dealloying::Simulation>(studies::dealloying::projects::nanoparticle::size_scan);
~~~

This exploratory campaign uses illustrative kinetic parameters to investigate geometry effects. Quantitative comparison with the cited work requires matching its kinetic calibration, measurement protocol and ensemble statistics.

**Explore:** [campaign implementation](campaigns.cpp) · [geometry factories](../../setups/README.md) · [viewer application](../../../../apps/viewer/README.md) · [batch application](../../../../apps/batch/README.md).
