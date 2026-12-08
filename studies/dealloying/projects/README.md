# Dealloying research projects

**Independent scientific investigations using shared physical models and simulation infrastructure.**

Projects own their scientific campaigns, calibration, measurement protocols and postprocessing rather than modifying the general setup factories.

| Project | Scientific scope | Status |
| --- | --- | --- |
| [Mechanism](mechanism/README.md) | Critical potential, passivation, pore evolution and morphology selection | Research campaigns |
| [Film detachment](film_detachment/README.md) | Thin-film decohesion and composition-profile mitigation | Reconstructed publication workflows |
| [Nanoparticle](nanoparticle/README.md) | Spherical size and composition scans | Exploratory |
| [Nanorod](nanorod/README.md) | Cylinders and junctions | Exploratory |
| [Monolayer](monolayer/README.md) | Lateral dealloying and lattice-gas coarsening | Demonstration |
| [Ternary](ternary/README.md) | Ag–Cu–Au extension | Planned |

## Run a project

~~~cpp
#include "batch/runner.h"
#include "dealloying/projects/mechanism/campaigns.h"

batch::Runner<studies::dealloying::Model> runner{"results", 8};
runner.run(studies::dealloying::projects::mechanism::pore_growth);
~~~

Select the factory in the [batch entry point](../../../apps/batch/main.cpp) and rebuild. The monolayer project requires its own model type. Research workflows differ in rate convention, calibration, geometry and maturity; reconstruction does not establish quantitative reproduction. See [batch usage](../../../apps/batch/README.md).
