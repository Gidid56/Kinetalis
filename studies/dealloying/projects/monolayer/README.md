# Monolayer dealloying and lattice-gas coarsening

**Compare selective dissolution with diffusion-driven lateral structure formation in a single mobile atomic plane.**

The two campaigns compare the development of lateral structure in one FCC(111) monolayer on Au:

- dealloying(): Ag75Au25 monolayer, with model potentials 0.75, 0.85, 0.95 and 1.05 V.
- coarsening(): randomly occupied Au monolayer at 25% coverage. Diffusion alone drives phase separation and coarsening.

Both use the TST preset, 0.15 eV bond cost, 300 K, lateral periodic boundaries and a nominal 30 nm side length. The demonstration protocol uses one replicate and a limit of one million accepted steps; both are configurable.

## Geometry and restricted processes

The Au substrate is immobile. Project-local source and target predicates restrict both dissolution and diffusion to the same crystallographic plane; the substrate contributes ordinary nearest-neighbor coordination to the mobile atoms. The geometry consists of the mobile plane and the minimum fixed Au and vacant planes needed to complete its nearest-neighbor shell. The normal extent of an FCC nearest-neighbor bond is at most a(|h|max + |h|mid)/(2 sqrt(h²+k²+l²)). Dividing by the atomic plane spacing gives the number of supporting and vacuum planes on each side. Thus (111) and (100) use three planes in total, and (110) uses five. Only lateral dimensions are rounded to periodic supercell multiples; the normal direction is nonperiodic. The orientation is optional (default [111]); both geometry and kinetic predicates use the same central atomic-plane interval. Explicit vacuum provides the geometric surface environment for standard surface measurements. The setup name records the adsorbate composition.

## Scientific measurements

The campaigns record standard diagnostics and microstate snapshots. To estimate the characteristic perimeter-to-area ratio of Au domains, count in-plane nearest-neighbor bonds from Au to other occupations and normalize by the Au site count. Apply the lattice-geometric conversion for dimensional perimeter per area. This ratio provides a characteristic size proxy.

The lattice-gas run illustrates phase separation. A thermodynamic spinodal assignment requires separate validation.


## Configure and run

~~~cpp
#include "batch/runner.h"
#include "dealloying/projects/monolayer/campaigns.h"

namespace monolayer = studies::dealloying::projects::monolayer;
batch::Runner<monolayer::SimulationType> runner{"results", 4};
runner.run(monolayer::dealloying);
~~~

Select `monolayer::coarsening` to study the pure-Au lattice gas. Both campaigns use the project-local model with plane-restricted processes.

For a custom setup, include the same header and use the physical-unit literals:

~~~cpp
auto setup = monolayer::gas(0.25, 30_nm, {1, 1, 1});
~~~

**Explore:** [restricted processes and setup factories](campaigns.h) · [campaigns](campaigns.cpp) · [geometry](../../setups/README.md) · [batch application](../../../../apps/batch/README.md).
