# Mechanism of structure formation during electrochemical dealloying

**Investigate the transition from compact pore growth and passivation to bifurcation and porous morphology.**

This project combines controlled kinetic perturbations, internal-pore geometry, regime detection and ensemble analysis to investigate morphology selection in initially dense Ag–Au alloys.

## Scientific campaigns

| Factory | Research question |
| --- | --- |
| `critical_potential_validation` | Reduced consistency and performance scan at 10 at.% Au |
| `critical_potential_vs_composition` | Composition dependence of the transition (TST) |
| `critical_potential_vs_temperature` | Temperature dependence of the transition (TST) |
| `subcritical_passivation` | Arrest below the transition |
| `subcritical_amplitude_profiles` | Surface excess versus reduced radius |
| `pore_growth` | Synchronized pore geometry, dissolution, diffusion and surface populations |
| `pore_growth_pilot` | Same scan and measurements, three replicates and 30-minute runtime limit |
| `pore_morphology` | Morphological evolution |
| `surface_excess_scan` | Surface excess near the transition |
| `rate_sensitivity` | Influence of individual kinetic classes (TST) |
| `bifurcation_radius` | Detected bifurcation size |
| `spherical_geometry_scan` | Particle and cavity geometry |
| `regime_postprocessing` | Regime reduction workflow |

The [campaign definitions](campaigns.cpp) specify scans, seeds and replicate counts. The validation scan uses the bifurcation box (40.7 nm), 300 K, overpotentials from −4 to +4 mV in 2 mV increments and eight replicates per setup. It uses topology-only geometry and a one-minute computational limit per simulation.

## 1. Project-local calibration

~~~cpp
#include "dealloying/projects/mechanism/reference_critical_potential.h"
#include "dealloying/projects/mechanism/setups.h"

using namespace physics::unit::literals;
namespace mechanism = study::dealloying::project::mechanism;

auto reference = mechanism::reference_critical_potential(0.10, 300_K);
auto setup = mechanism::internal_cavity(
    mechanism::BoxSizePreset::bifurcation, 0.10, 10_mV, 300_K);
~~~

The reference table covers discrete Au fractions from 2 to 40 at.% and provides temperature interpolation from 250 to 350 K at those compositions. Box-size presets increase the domain at low Au fractions. Overpotential is defined relative to the bulk-cavity calibration for the chosen composition and temperature.

**Explore:** [reference potentials](reference_critical_potential.h) · [box sizes](box_size.h) · [setup factory](setups.h).

The two critical-potential campaigns and the rate-sensitivity campaign use the existing transition-state-theory parameters (`kinetics::parameters::tst`): charge-transfer coefficient 1, reference potential 0.535737864 V, attempt frequency $k_\mathrm{B}T/h$, and nonnegative activation barriers. All other campaigns retain their existing rate-law settings. The composition scan covers 4–40 at.% Au at 300 K, and the temperature scan covers 250–350 K in 25 K increments at 10 at.% Au. Each scans 21 potentials in 2 mV increments and uses 20 replicates per setting (3,780 and 2,100 realizations, respectively).

The historical reference table is used only to locate the transitions. Its temperature-dependent scan centers are shifted by $E_0(1-T/300\,\mathrm{K})$ (rounded to the 2 mV grid), matching the unclamped relative dissolution/diffusion rates of the historical law. The critical potentials themselves are fitted independently from the terminal outcomes. The new result directory names are `critical composition (TST)` and `critical temperature (TST)`, with catalogue IDs unchanged. Historical outputs remain separate.

The rate-sensitivity campaign uses the same TST rate law and regime-outcome protocol at 10 at.% Au and 300 K. It scans Ag7–Ag10 dissolution and Au5–Au7 diffusion independently with rate multipliers 0.5, 1/√2, √2 and 2, and includes an unmodulated reference. All scans use 2 mV increments and 20 replicates per potential. To avoid unnecessary computation, the unmodulated reference and weakly sensitive Ag7, Ag10, Au5 and Au7 use 0.830–0.856 V (14 points); Ag8 uses 0.828–0.856 V (15 points) shifted by +4, +2, −2 and −4 mV, respectively. Ag9 and Au6 use 0.828–0.860 V (17 points), shifted by +14, +8, −8 and −14 mV for Ag9 and −16, −8, +8 and +16 mV for Au6. These offsets are rounded estimates from historical sensitivity data, only used for scan placement; the fits remain independent. Check transition bracketing after the campaign and extend incomplete scans if necessary. There are 434 settings (8,680 realizations). The catalogue ID remains `dealloying.rate-sensitivity`; results are stored in `sensitivity test (TST)` separately from the historical campaign.

## 2. Regime and measurement protocols

| Condition | Threshold |
| --- | --- |
| Bifurcated | Volume-equivalent radius / pore length proxy = 1.0 |
| Passivated | Noble inventory / surface-site count = 1.0 |
| Porous | Remaining pristine fraction threshold = 0.8 |
| Arrested | Relative dissolution candidate flux threshold = $10^{-4}$ |

The regime-outcome plan detects these conditions and stops at porous or arrested conditions or a 24-hour computational limit. All derived plans use a separate arrest flux observer with fixed windows of 10,000 accepted KMC steps (snapshot scale factor 1.0), independent of the logarithmic morphology histories. The historical maximum is based on complete fixed windows; one qualifying window is sufficient, and incomplete terminal windows are ignored. The validation campaign specifies a one-minute limit. The amplitude plan stops at passivated or porous conditions, while the geometry plan runs to its computational limit and records grouped kinetic activity and site populations.

**Explore:** [plans](plans.cpp) · [physical definitions](../../analysis/README.md#measurement-definitions).

## 3. Scientific reductions

The pore-growth campaign uses 7, 10, 15 and 20 at.% Au, seven overpotentials (−40, −20, −10, 0, +10, +20 and +40 mV relative to the project calibration), and 20 replicates at 300 K (560 simulations). It measures eight directional support distances, pore fraction and correlation length, cumulative accepted events, active kinetic populations and time-weighted surface site counts on the same regime snapshot schedule (minimum increment 10, scale factor 1.01). Its postprocessor exports compact median and standard-deviation ensembles directly under `pore_growth/` for directional growth, coordination-resolved populations and events, surface excess and late relaxation, together with a small per-replicate summary and campaign metadata. Native sample histories remain available for detailed analysis; the merged detailed export can be generated separately under `pore_growth/detailed/`. Exponents are fitted downstream to ensemble curves with consistent contributor coverage. The pilot (`dealloying.pore-growth-pilot`) retains the 28 setups and seed, reduces the replicate count to three (84 samples), and limits each simulation to 30 minutes of computation. The full campaign (`dealloying.pore-growth`) limits each simulation to one hour of computation; its Slurm job walltime is a separate resource setting. The amplitude reduction groups surface excess by an inventory-based reduced volume-equivalent radius.

**Explore:** [postprocessing](postprocess/README.md).

## Run a campaign

~~~cpp
#include "dealloying/projects/mechanism/campaigns.h"

// Given the batch application's configured runner:
runner.run<study::dealloying::Simulation>(study::dealloying::project::mechanism::pore_growth);
~~~

See [batch usage](../../../../apps/batch/README.md). The spherical geometry scan covers positive radii from 0.5 to 29.5 nm in 0.5 nm increments for particles and cavities. For reproducible studies, record the source revision and associated calibration.

The regime-outcome plan writes `regimes.csv` and `surface_excess.csv`, without implicitly recording detailed observer histories. The amplitude-profile plan also records the pore fraction and pore correlation length in `phases.csv` at the regime resolution. The geometry plan explicitly adds the full phase, surface and event-flux histories.
