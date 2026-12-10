# Mechanism of structure formation during electrochemical dealloying

**Investigate the transition from compact pore growth and passivation to bifurcation and porous morphology.**

This project combines controlled kinetic perturbations, internal-pore geometry, regime detection and ensemble analysis to investigate morphology selection in initially dense Ag–Au alloys.

## Scientific campaigns

| Factory | Research question |
| --- | --- |
| `critical_potential_validation` | Reduced consistency and performance scan at 10 at.% Au |
| `critical_potential_vs_composition` | Composition dependence of the transition |
| `critical_potential_vs_temperature` | Temperature dependence of the transition |
| `subcritical_passivation` | Arrest below the transition |
| `subcritical_amplitude_profiles` | Surface excess versus reduced radius |
| `pore_growth` | Directional size, time and kinetic counts |
| `pore_morphology` | Morphological evolution |
| `surface_excess_scan` | Surface excess near the transition |
| `rate_sensitivity` | Influence of individual kinetic classes |
| `bifurcation_radius` | Detected bifurcation size |
| `spherical_geometry_scan` | Particle and cavity geometry |
| `regime_postprocessing` | Regime reduction workflow |

Exact scans, seeds and replicate counts are in [campaigns.cpp](campaigns.cpp). The validation scan uses the default bifurcation box (40.7 nm), 300 K, overpotentials from −30 to +10 mV in 2 mV increments, eight replicates and the standard regime-outcome plan with its wall-time cap increased to one hour per simulation.

## 1. Project-local calibration

~~~cpp
#include "dealloying/projects/mechanism/reference_critical_potential.h"
#include "dealloying/projects/mechanism/setups.h"

using namespace physics::unit::literals;
namespace mechanism = studies::dealloying::projects::mechanism;

auto reference = mechanism::reference_critical_potential(0.10, 300_K);
auto setup = mechanism::internal_cavity(
    mechanism::BoxSizePreset::bifurcation, 0.10, 10_mV, 300_K);
~~~

The reference table covers discrete Au fractions from 2 to 40 at.% and interpolates temperatures from 250 to 350 K. Arbitrary compositions are not interpolated. Box-size presets increase the domain at low Au fractions. The overpotential is relative to this bulk-cavity calibration, not an absolute experimental potential or a universal thin-film reference.

**Explore:** [reference potentials](reference_critical_potential.h) · [box sizes](box_size.h) · [setup factory](setups.h).

## 2. Regime and measurement protocols

| Condition | Current threshold |
| --- | --- |
| Bifurcated | Volume-equivalent radius / pore length proxy = 1.0 |
| Passivated | Noble inventory / surface-site count = 1.0 |
| Porous | Remaining pristine fraction threshold = 0.8 |
| Arrested | Relative dissolution candidate flux threshold = $10^{-6}$ |

The regime-outcome plan marks these conditions and stops at porous or arrested conditions or a one-minute computational limit. The amplitude plan instead stops at passivated or porous conditions. The geometry plan disables regime-based stopping and adds grouped kinetic activity and site population measurements.

**Explore:** [plans](plans.cpp) · [physical definitions](../../analysis/README.md#measurement-definitions).

## 3. Scientific reductions

The pore-growth plan measures eight directional support distances and synchronized active and accepted kinetic statistics. Its postprocessor aligns independent replicates by first passage through size thresholds. The amplitude reduction groups surface excess by an inventory-based reduced volume-equivalent radius.

**Explore:** [postprocessing](postprocess/README.md).

## Run a campaign

~~~cpp
#include "dealloying/projects/mechanism/campaigns.h"

// Given the batch application's configured runner:
runner.run(studies::dealloying::projects::mechanism::pore_growth);
~~~

See [batch usage](../../../../apps/batch/README.md). The spherical geometry scan covers positive radii from 0.5 to 29.5 nm in 0.5 nm increments for particles and cavities. Keep historical settings and calibrations associated with their original source revisions.
