# Mechanism postprocessing

**Size-resolved ensemble analysis of pore growth and surface excess.**

These reductions operate on completed campaign data, complementing step-aligned generic aggregation with physical coordinates appropriate to the investigation.

## First-passage pore growth

~~~cpp
#include "dealloying/projects/mechanism/postprocess/pore_growth.h"

namespace reduction = study::dealloying::project::mechanism::postprocess;
reduction::generate_pore_growth("results/pore-growth", 0.1);
~~~

The spacing is in nanometers. The reduction uses the mean of eight signed {111} support distances and interpolates the first recorded crossing of each size threshold. Each threshold contributes its first recorded passage per replicate. Measurements cease contributing at the first invalid boundary-contact observation.

Outputs under `pore_growth/`:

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
