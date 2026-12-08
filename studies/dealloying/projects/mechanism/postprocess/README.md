# Mechanism postprocessing

**Size-resolved ensemble analysis of pore growth and surface excess.**

These reductions operate on completed campaign data, complementing step-aligned generic aggregation with physical coordinates appropriate to the investigation.

## First-passage pore growth

~~~cpp
#include "dealloying/projects/mechanism/postprocess/pore_growth.h"

namespace reduction = studies::dealloying::projects::mechanism::postprocess;
reduction::generate_pore_growth("results/pore-growth", 0.1);
~~~

The spacing is in nanometers. The reduction uses the mean of eight signed {111} support distances and interpolates the first recorded crossing of each size threshold. Retreats do not generate repeated observations at earlier thresholds. Measurements cease contributing at the first invalid boundary-contact observation.

Outputs under `pore_growth/` include raw snapshots, first passages and equal-replicate ensemble statistics. The size is a directional half-width, not a volume-equivalent radius.

## Amplitude profiles

~~~cpp
#include "dealloying/projects/mechanism/postprocess/amplitude_profiles.h"

reduction::generate_amplitude_profiles("results/amplitude-scan", 0.01);
~~~

The dimensionless bin width groups surface excess by volume-equivalent radius divided by an inventory-based reference passivation radius. Sample profiles, ensemble summaries and peak measurements are stored under `amplitude_profiles/`.

Use matching campaign and observer protocols. The `process_...` functions provide campaign callbacks.

**Explore:** [pore growth](pore_growth.cpp) · [amplitude profiles](amplitude_profiles.cpp) · [analysis plans](../plans.cpp).
