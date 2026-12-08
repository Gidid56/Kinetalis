# Nanoparticle dealloying

**Explore how particle size and composition influence dealloying and morphology evolution.**

The geometry is inspired by McCue et al., *Apparent Inverse Gibbs-Thomson Effect in Dealloyed Nanoporous Nanoparticles*, Phys. Rev. Lett. **108**, 225503 (2012), [DOI](https://doi.org/10.1103/PhysRevLett.108.225503).

## Campaign

[`size_scan()`](campaigns.h) constructs spherical random FCC Ag–Au particles, with a fixed center and explicit vacuum padding in a fully periodic cubic lattice. No Wulff relaxation, initial pore or substrate is imposed.

| Parameter | Current setting |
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
window.create_simulation(setup, analysis::plans::statistics);
return window.run().exec();
~~~

This illustrates the former viewer nanoparticle configuration without assuming that it is still the current application entry point.

## Run the scan

~~~cpp
#include "dealloying/projects/nanoparticle/campaigns.h"

// Given a batch runner for the default dealloying model:
runner.run(studies::dealloying::projects::nanoparticle::size_scan);
~~~

This is a geometry-oriented exploratory campaign, not a validated reproduction of the cited paper's kinetic results. The potential is illustrative; no mechanism-project calibration is used. Check process selection and kinetic parameters before quantitative comparisons, and increase replication and run duration as appropriate.

**Explore:** [campaign implementation](campaigns.cpp) · [geometry factories](../../configurations/README.md) · [viewer application](../../../../apps/viewer/README.md) · [batch application](../../../../apps/batch/README.md).
