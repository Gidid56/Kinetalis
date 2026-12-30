# Mechanism postprocessing

**Size-resolved ensemble analysis of pore growth and surface excess.**

These reductions operate on completed campaign data, complementing step-aligned generic aggregation with physical coordinates appropriate to the investigation.

## Compact campaign export

The `pore_growth` and `pore_growth_pilot` campaign callbacks write the compact tables directly under `pore_growth/` by default. Transfer these tables for manuscript analysis; do not include the optional `detailed/` subdirectory. No merged snapshot table or per-replicate first-passage table is created by the compact callback; the native observer files in each sample directory remain unchanged.

| File | Contents |
| --- | --- |
| `ensemble.csv` | First-passage time and cumulative Ag counts at the existing 0.1 nm directional-radius spacing, median and sample standard deviation; total Ag count and local dissolution yield (ratio of count increments between successive first passages, evaluated separately per replicate when the Ag9 increment is positive). |
| `population_ensemble.csv` | Coordination-resolved Ag/Au surface populations and accepted dissolution/diffusion events, respectively, in intervals between adjacent first passages of the directional radius (details below). |
| `amplitude_ensemble.csv` | Surface excess at first passages of volume-equivalent radius, on the same absolute spacing. |
| `relaxation_ensemble.csv` | Arrested runs only: elapsed physical time after the first recorded observation with $R^V \ge 0.95 R^V_{\mathrm{last}}$, excess relative to each run's median of the last ten valid snapshots, and relative volume radius. At least ten valid snapshots and a positive remaining duration are required. Logarithmic time spacing is ten points per decade from 1 s, plus zero. |
| `replicates.csv` | One row per replicate: terminal regime, valid snapshot count, measured maximum excess and its radius/time, last valid radius/time, median excess of up to the last ten valid snapshots, and radii at first recorded crossings of selected amplitude thresholds. |
| Metadata | Setup mapping, seed mapping, regime totals and available campaign/observer settings. |

Each ensemble row includes the number of contributing replicates. There is no extrapolation beyond a replicate's measured trajectory. Single-replicate standard deviations and unobserved crossings are blank. The relaxation curves are unfiltered arrested-run summaries, not fits; mixtures of growth outcomes are retained in the other ensembles. Derivative estimates, fitted exponents, different alignment or binning choices, and population-based mechanistic diagnostics can still be calculated from the original sample histories. The generic step-aligned campaign aggregation is unchanged, and the compact export does not reduce the raw simulation storage requirement.

The population ensemble has one row per setup, directional-radius bin and element. For each replicate, the time integral of each coordination-resolved site population is divided by elapsed physical time over the bin; accepted event counts are differences of cumulative counts over the same bin. Snapshot intervals cut by a first passage are apportioned by the crossing fraction (uniform interval-average approximation). The species-normalized population and event fractions are computed before aggregation. Each observable has median and sample standard deviation; distinct contributor counts distinguish measured populations, nonzero species totals, accepted events and nonzero event totals. Surface-site populations cover coordination 0–11; accepted counts cover 0–12. A retreat contributes elapsed residence time to the enclosing first-passage interval. Missing population histories and unknown zero-duration weights are not silently replaced by zero. The same bins also retain the independently reduced total populations and event counts. No per-replicate histories are duplicated.

To regenerate the compact tables independently, use `generate_pore_growth(path, 0.1)`. For an optional detailed export pass `true` as the third argument; this writes under `pore_growth/detailed/` without replacing the compact ensemble. Existing exports in older layouts are not deleted. Fit growth, amplification and relaxation exponents downstream to the fully supported ensemble curves; distinguish those fits from distributions of replicate-level fit parameters.

## Optional detailed first-passage pore growth

~~~cpp
#include "dealloying/projects/mechanism/postprocess/pore_growth.h"

namespace reduction = study::dealloying::project::mechanism::postprocess;
reduction::generate_pore_growth("results/pore-growth", 0.1, true);
~~~

The spacing is in nanometers. The reduction uses the mean of eight signed {111} support distances and interpolates the first recorded crossing of each size threshold. Each threshold contributes its first recorded passage per replicate. Measurements cease contributing at the first invalid boundary-contact observation.

Outputs under `pore_growth/detailed/`:

- `samples.csv`: raw, time-resolved histories, retaining the original columns and appending the eight signed support distances, pore geometry, Au diffusion counts, additional active-event classes and interval site populations.
- `first_passages.csv` and `ensemble.csv`: unchanged size-resolved reductions of time, cumulative Ag dissolution counts and active Ag9 event counts. The size coordinate is the mean of four opposite directional half-widths. New interval populations are **not** interpolated or averaged at first passage.

The new histories are joined at the original snapshot coordinates (accepted step and physical simulation time); kinetic files also carry a snapshot index. The geometry follows the same convention as the amplitude reduction: $V_P = \phi_P N d_{nn}^3/\sqrt{2}$ for the fcc lattice, $R^V = (3V_P/(4\pi))^{1/3}$, $R^A = 3\ell_P/4$, $A = R^V/R^A - 1$, and $S_P = 3V_P/R^A$. These are correlation-length/inventory-based quantities, not a triangulated area. The lattice nearest-neighbor distance is included in `dnn/nm`. The root campaign's `setups.csv` maps setup IDs to the nominal composition, temperature and absolute applied potential; each sample retains its original metadata.

`Ag0`–`Ag12` count cumulative accepted Ag dissolutions; `Au0_accepted`–`Au12_accepted` count cumulative accepted Au diffusion events. The `*_active` fields count kinetic candidates at each snapshot, not atoms or interval event totals. Absent event classes are zero-filled. The `*_time_weighted_sites` fields are physical-time averages of the surface-site population for the interval ending at that snapshot (coordination 0–11); the total sums both species. Initial and zero-residence intervals are blank. Older CSVs may round different physical times to the same displayed value; existing population rows are matched by step and time even in this case. Equal serialized timestamps must not be used to calculate finite-difference rates. New pore extent, phase and population histories retain round-trip time precision. Historical datasets lacking the phase or site-population files retain their original reductions with corresponding unmeasured fields blank. A present history with incompatible snapshot coordinates is rejected.

To estimate local growth and passivation rates, use differences between consecutive raw snapshots of the same replicate, not differences between ensemble means. Directional support distances can include detached vacancies; neither the directional extent nor a kinetic candidate count alone determines an exact active-terrace area. No active/passive partition, smoothing or growth-law fit is imposed by this reduction.

## Amplitude profiles

~~~cpp
#include "dealloying/projects/mechanism/postprocess/amplitude_profiles.h"

reduction::generate_amplitude_profiles("results/amplitude-scan", 0.01);
~~~

The dimensionless bin width groups surface excess by volume-equivalent radius divided by an inventory-based reference passivation radius. Sample profiles, ensemble summaries and peak measurements are stored under `amplitude_profiles/`.

Use matching campaign and observer protocols. The `process_...` functions provide campaign callbacks.

**Explore:** [pore growth](pore_growth.cpp) · [amplitude profiles](amplitude_profiles.cpp) · [analysis plans](../plans.cpp).
