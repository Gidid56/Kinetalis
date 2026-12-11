# KMC observers

The KMC observers bind measurements to continuous-time event selection and accepted occupancy changes. Observers that access a particular physical model or microstate are parameterized by the concrete simulation type.

| Observer | Measurement |
| --- | --- |
| [Settings](settings.h) | Kinetics, processes, geometry, microstate, seed and provenance |
| [Time](time.h) | Physical time |
| [Composition](composition.h) | Species fractions among occupied sites |
| [CompositionProfile](composition_profile.h) | Cartesian layer-resolved populations, including vacancies |
| [Surface](surface.h) | Surface sites and broken bonds |
| [SitePopulation](site_population.h) | Selection- and time-weighted surface populations |
| [RateClasses](rate_classes.h) | Registered kinetic descriptors and rates |
| [KineticStatistics](kinetic_statistics.h) | Active slots and accepted/rejected selections |
| [KineticActivity](kinetic_activity.h) | Individual-class activity |
| [GroupedKineticActivity](grouped_kinetic_activity.h) | Activity grouped by event, element and coordination |

~~~cpp
#include "dealloying/model.h"
#include "dealloying/analysis/descriptor_format.h"
#include "kmc/observers/surface.h"
#include "kmc/observers/kinetic_statistics.h"

using Simulation = studies::dealloying::SimulationType;
simulation::AnalysisPlan<Simulation> plan;
plan.add<kmc::observers::Surface<Simulation>>("results");
plan.add<kmc::observers::KineticStatistics<Simulation>>("results");
~~~

Structural observers initialize their atomic measurement state once and update affected sites before and after accepted events. The measurement implementations live in [microstate/atomic/measurements](../../microstate/atomic/measurements/). Surface and site-population updates retain the single-occupied-site transition assumption. Physical residence-time accumulation belongs to KMC.

The [writer](writer.h) supplies KMC snapshot metadata and event subscriptions to the generic output lifecycle. Empty output destinations permit in-memory measurements.

## Kinetic measurement conventions

`KineticStatistics` records active populations and cumulative accepted/rejected selections. For a group $g$, the activity observers distinguish the selection-weighted mean of $\Gamma_g/\Gamma$ from its residence-time-weighted mean. Grouped activity uses event, element and initial coordination as the group key and integrates piecewise-constant intensities lazily using accumulated factors $1/\Gamma$ and $\Delta t/\Gamma$. Individual class activity uses the corresponding class intensity. For the study's phase and flux definitions, see [dealloying analysis](../../../studies/dealloying/analysis/README.md#measurement-definitions).

## Composition profile conventions

CompositionProfile groups actual site coordinates along a chosen Cartesian axis into monolayers within a local roundoff tolerance derived from the box extent and coordinate origin. Layer positions and the indexing origin are zero-reference Cartesian positions. Regularly spaced planes permit direct indexing from position using a dimensioned reciprocal spacing; irregular planes use nearest-plane lookup. Only the final nondimensional index is extracted as a scalar. Layer indices are calculated from site coordinates on demand. Only accepted occupancy changes update the layer counters; the observer compares affected sites before and after execution. The observer measures Cartesian monolayers. The geometry must remain fixed during observation.

## Related modules

- [Simulation observers and lifecycle](../../simulation/README.md)
- [Output](../../output/README.md)
- [Dealloying analysis](../../../studies/dealloying/analysis/README.md)
