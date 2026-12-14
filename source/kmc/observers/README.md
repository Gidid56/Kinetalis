# KMC observers

The KMC observers bind measurements to continuous-time event selection and accepted occupancy changes. All observers are parameterized by the concrete simulation type; the analysis plan can supply the argument automatically.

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

using Simulation = studies::dealloying::Simulation;
simulation::AnalysisPlan<Simulation> plan;
plan.add<kmc::observers::Surface>("results");
plan.add<kmc::observers::KineticStatistics>("results");
~~~

Structural observers initialize their atomic measurement state once and update affected sites before and after accepted events. The observer owns its measurement state and update algorithm directly. Surface and site-population updates retain the single-occupied-site transition assumption. Physical residence-time accumulation belongs to KMC.

Observers perform measurements and optionally serialize their results using `utility::file`. Empty destinations permit in-memory measurements; no writer inheritance is required.

## Kinetic measurement conventions

`KineticStatistics` records active populations and cumulative accepted/rejected selections. For a group $g$, the activity observers distinguish the selection-weighted mean of $\Gamma_g/\Gamma$ from its residence-time-weighted mean. Both activity observers use [Activity](activity.h) to integrate nonnegative individual-class intensities lazily using accumulated factors $1/\Gamma$ and $\Delta t/\Gamma$ and the rate-tree total. They integrate only changed class intensities and flush pending contributions at snapshots. Grouped activity caches the group of each encountered class (event, element and initial coordination) and sums its completed contributions at snapshots, avoiding subtractive updates of disparate rates. SitePopulation stores surface counts in dense coordination bins for encountered elements and maintains the total surface population incrementally; its count and fraction averages are integrated lazily using the same normalization principle. Its ordered `counts()` representation is materialized on request. These three observers periodically rebase accumulated factors to limit cancellation and directly integrate a selection if its normalization factors are not representable as normal floating-point values. For the study's phase and flux definitions, see [dealloying analysis](../../../studies/dealloying/analysis/README.md#measurement-definitions).

## Composition profile conventions

Configure the axis with `set_axis()` (default: `math::Axis::z`). CompositionProfile groups actual site coordinates along a chosen Cartesian axis into monolayers within a local roundoff tolerance derived from the box extent and coordinate origin. Layer positions and the indexing origin are zero-reference Cartesian positions. Regularly spaced planes permit direct indexing from position using a dimensioned reciprocal spacing; irregular planes use nearest-plane lookup. Only the final nondimensional index is extracted as a scalar. Layer indices are calculated from site coordinates on demand. Only accepted occupancy changes update the layer counters; the observer compares affected sites before and after execution. The observer measures Cartesian monolayers. The geometry must remain fixed during observation.

## Related modules

- [Simulation observers and lifecycle](../../simulation/README.md)
- [Dealloying analysis](../../../studies/dealloying/analysis/README.md)
