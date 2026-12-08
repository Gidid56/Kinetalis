# Monolayer dealloying and lattice-gas coarsening

**Compare selective dissolution with diffusion-driven lateral structure formation in a single mobile atomic plane.**

The two campaigns compare the development of lateral structure in one FCC(111) monolayer on Au:

- dealloying(): Ag75Au25 monolayer, with model potentials 0.75, 0.85, 0.95 and 1.05 V.
- coarsening(): randomly occupied Au monolayer at 25% coverage. Diffusion alone drives phase separation and coarsening.

Both use the TST preset, 0.15 eV bond cost, 300 K, lateral periodic boundaries and a nominal 30 nm side length. One replicate and one million accepted steps are adjustable demonstration defaults, not recovered historical settings.

## Geometry and restricted processes

The Au substrate is immobile. Project-local source and target predicates restrict both dissolution and diffusion to the same crystallographic plane; the substrate contributes ordinary nearest-neighbor coordination to the mobile atoms. No Pt surrogate or extra kinetic species is required. The simulation retains only the mobile plane and the minimum fixed Au and vacant planes needed to complete its nearest-neighbor shell. The normal extent of an FCC nearest-neighbor bond is at most a(|h|max + |h|mid)/(2 sqrt(h²+k²+l²)). Dividing by the atomic plane spacing gives the number of supporting and vacuum planes on each side. Thus (111) and (100) use three planes in total, and (110) uses five. Only lateral dimensions are rounded to periodic supercell multiples; the normal direction is nonperiodic. The orientation is optional (default [111]); both geometry and kinetic predicates use the same central atomic-plane interval. Explicit vacuum restores the ordinary surface predicate and standard surface snapshots. The master-alloy metadata describes the support; the setup name records the adsorbate composition.

## Scientific measurements

Only standard diagnostic and configuration output is enabled for now. The historical analysis used broken in-plane bonds to estimate the effective circumference-to-area ratio of Au domains. This can be recovered from snapshots later: count boundary bonds from Au to non-Au sites in the mobile plane only, and normalize by the Au site count (with the corresponding lattice-geometric conversion if a dimensional perimeter/area is required). The ratio is a characteristic size proxy, not a complete size distribution. Neither cluster counting nor a new observer is needed at present.

The lattice-gas run illustrates phase separation; a thermodynamic spinodal assignment has not been validated.


## Configure and run

~~~cpp
#include "batch/runner.h"
#include "dealloying/projects/monolayer/campaigns.h"

namespace monolayer = studies::dealloying::projects::monolayer;
batch::Runner<monolayer::Model> runner{"results", 4};
runner.run(monolayer::dealloying);
~~~

Select `monolayer::coarsening` instead to study the pure-Au lattice gas. Both campaigns use the project-local model, not the unrestricted default model.

For a custom setup, include the same header and use the physical-unit literals:

~~~cpp
auto setup = monolayer::gas(0.25, 30_nm, {1, 1, 1});
~~~

**Explore:** [restricted processes and setup factories](campaigns.h) · [campaigns](campaigns.cpp) · [geometry](../../configurations/README.md) · [batch application](../../../../apps/batch/README.md).
