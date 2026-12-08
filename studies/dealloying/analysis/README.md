# Dealloying analysis

**Scientific observables for electrochemical dissolution and morphology selection.**

These observers extend the [output library](../../../source/output/README.md) with physically motivated measurements. They measure the configuration and event history rather than prescribe the dynamics.

## Key features

### 1. Reusable analysis plans

~~~cpp
#include "dealloying/analysis/plans.h"

auto plan = studies::dealloying::analysis::plans::statistics("results");
~~~

The basic plan records configuration, rate classes, composition and performance. The statistics plan adds time, phase fractions and characteristic lengths, surface statistics, event flux and kinetic statistics.

**Explore:** [plan factories](plans.h) · [implementation](plans.cpp).

### 2. Operational regime detection

~~~cpp
#include "dealloying/analysis/regime.h"

using Regime = studies::dealloying::analysis::Regime;
using enum Regime::Condition;

plan.add<Regime>("results")
    .set_marker_conditions(bifurcated | passivated)
    .set_threshold(bifurcated, 1.0)
    .set_threshold(passivated, 1.0)
    .set_stop_conditions(passivated);
~~~

Bifurcation is detected from the volume-equivalent radius divided by a nearest-neighbor length proxy; passivation is detected from the released noble inventory relative to the number of surface sites. These are operational indicators, not explicit branch counts or direct coverage measurements. Porous, arrested and coarsening conditions are also represented in the interface.

**Explore:** [regime observer](regime.h) · [physical definitions](REFERENCE.md#regime-detection) · [mechanism plans](../projects/mechanism/plans.cpp).

### 3. Directional pore growth

~~~cpp
#include "dealloying/analysis/pore_extent.h"

auto& extent = plan.add<studies::dealloying::analysis::PoreExtent>("results");
extent.set_resolution({100, 1.05});
~~~

Eight support distances along signed FCC {111} normals track a pore initialized from a single vacancy. Their mean is a directional half-width, not a volume-equivalent radius. The observer requires an aligned fully periodic FCC box and marks measurements invalid after boundary contact.

**Explore:** [pore extent](pore_extent.h) · [directional definition](REFERENCE.md#directional-pore-extent) · [first-passage analysis](../projects/mechanism/postprocess/README.md).

### 4. Electrochemical current

~~~cpp
#include "dealloying/analysis/electrochemistry.h"

plan.add<studies::dealloying::analysis::Electrochemistry>("results");
~~~

The observer counts accepted charge-transfer events and measures interval currents from charge increments divided by elapsed physical time. Current output tracks monovalent dissolution. Unlike EventFlux, this measures realized transfers, not expected candidate intensity. Divide by the appropriate physical area for current density.

**Explore:** [electrochemistry observer](electrochemistry.h) · [implementation](electrochemistry.cpp).

### 5. Kinetic descriptor presentation

Study-owned `output::DescriptorFormat` specializations provide CSV keys, rows and labels for linear, composition-dependent and GTC kinetic descriptors without introducing presentation dependencies into the scheduler.

**Explore:** [descriptor formatting](descriptor_format.h).

## Scope

Internal-pore inventory and extent criteria are not suitable for arbitrary external-vacuum geometries. Detection thresholds and stopping protocols belong to individual projects. See the [technical reference](REFERENCE.md) for mathematical definitions and [project documentation](../projects/README.md) for concrete research protocols.
