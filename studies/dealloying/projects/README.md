# Dealloying research projects

**Independent scientific investigations using shared physical models and simulation infrastructure.**

Projects define scientific campaigns, calibrations, measurement protocols and postprocessing using the general setup factories.

| Project | Scientific scope | Status |
| --- | --- | --- |
| [Mechanism](mechanism/README.md) | Critical potential, passivation, pore evolution and morphology selection | Research campaigns |
| [Film detachment](film_detachment/README.md) | Thin-film decohesion and composition-profile mitigation | Publication-based workflows |
| [Nanoparticle](nanoparticle/README.md) | Spherical size and composition scans | Exploratory |
| [Nanorod](nanorod/README.md) | Cylinders and junctions | Exploratory |
| [Monolayer](monolayer/README.md) | Lateral dealloying and lattice-gas coarsening | Demonstration |
| [Ternary](ternary/README.md) | Ag–Cu–Au extension | Planned |

## Run a project

~~~cpp
#include "batch/runner.h"
#include "dealloying/projects/mechanism/campaigns.h"

batch::Runner runner{"results", 8};
runner.run<study::dealloying::Simulation>(study::dealloying::project::mechanism::pore_growth);
~~~

Use `kinetalis_batch --info dealloying.pore-growth` to inspect this campaign and `kinetalis_batch dealloying.pore-growth` to run it. Each project documents its rate convention, calibration, geometry and validation scope. See [batch usage](../../../apps/batch/README.md).
