# Dealloying analysis

**Scientific observables for electrochemical dissolution and morphology selection.**

These observers extend the [KMC observer infrastructure](../../../source/kmc/observers/README.md) with physically motivated measurements. They measure physical microstates and event histories independently of the dynamics.

## Key features

### 1. Reusable analysis plans

~~~cpp
#include "dealloying/analysis/plans.h"

auto plan = study::dealloying::analysis::plan::statistics("results");
~~~

The basic plan records microstate, rate classes, composition and performance. The statistics plan adds time, phase fractions and characteristic lengths, surface statistics, event flux and kinetic statistics.

**Explore:** [plan factories](plans.h) · [implementation](plans.cpp).

### 2. Operational regime detection

~~~cpp
#include "dealloying/analysis/regime.h"

using Regime = study::dealloying::analysis::Regime;
using enum Regime::Condition;

plan.add<Regime>("results")
    .set_marker_conditions(bifurcated | passivated)
    .set_threshold(bifurcated, 1.0)
    .set_threshold(passivated, 1.0)
    .set_stop_conditions(passivated);
~~~

Bifurcation is detected from the volume-equivalent radius divided by a nearest-neighbor length proxy; passivation is detected from the released noble inventory relative to the number of surface sites. These operational indicators quantify pore shape and the noble inventory available for surface coverage. Porous, arrested and coarsening conditions are also represented in the interface. Regime composes Phases, Surface and EventFlux, sharing a single initialization traversal and evaluating the occupied event endpoint and coordination once. In the compact configuration, pore and solid correlations and pristine population are maintained incrementally; silver and pristine correlations are reconstructed only at recorded conditions and finalization. Surface-site counts are maintained only when passivation is requested, and only dissolution-class populations are tracked for arrest detection. Use `set_save_pore_history(true)` for the compact `phases.csv` pore history, or `set_save_detailed_history(true)` for complete phase, surface and event-flux histories at the same snapshot resolution. Detailed output takes precedence over compact output. Standalone observers remain available for independent analyses.

**Explore:** [regime observer](regime.h) · [physical definitions](#regime-detection) · [mechanism plans](../projects/mechanism/plans.cpp).

### 3. Directional pore growth

~~~cpp
#include "dealloying/analysis/pore_extent.h"

auto& extent = plan.add<study::dealloying::analysis::PoreExtent>("results");
extent.set({100, 1.05});
~~~

Eight support distances along signed FCC {111} normals track a pore initialized from a single vacancy. Their mean represents the directional half-width of the pore. The observer requires an aligned fully periodic FCC box and marks measurements invalid after boundary contact.

**Explore:** [pore extent](pore_extent.h) · [directional definition](#directional-pore-extent) · [first-passage analysis](../projects/mechanism/postprocess/README.md).

### 4. Electrochemical current

~~~cpp
#include "dealloying/analysis/electrochemistry.h"

plan.add<study::dealloying::analysis::Electrochemistry>("results");
~~~

The observer counts accepted charge-transfer events and measures interval currents from charge increments divided by elapsed physical time. Current output tracks monovalent dissolution. This measures realized charge transfers; EventFlux measures expected candidate intensity. Divide by the appropriate physical area for current density.

**Explore:** [electrochemistry observer](electrochemistry.h) · [implementation](electrochemistry.cpp).

### 5. Kinetic descriptor presentation

Study-owned `kmc::observer::DescriptorFormat` specializations provide CSV keys, rows and labels for linear, composition-dependent and GTC kinetic descriptors through the observer's descriptor-format interface.

**Explore:** [descriptor formatting](descriptor_format.h).

## Measurement definitions

### Phase length proxy

Phases counts lattice sites and directed same-phase nearest-neighbor pairs. By default all correlations are maintained incrementally; `set_incremental_correlations({Phase::pore, Phase::solid})` defers the expensive pristine and silver correlations to complete captures. Pore and solid correlations always remain incremental. The `Phases::History` setting selects full, pore-only or no scheduled history; `capture(simulation)` always returns complete phase data. With $N_p$ sites in phase $p$, $C_p$ directed same-phase pairs, nominal coordination $z$ and neighbor cutoff $d$, its reported length is

$$c_p=\frac{C_p}{zN_p},\qquad \ell_p=\frac{d}{1-c_p}.$$

This length is derived directly from nearest-neighbor interfacial density. It is zero for an absent phase and can diverge for a fully correlated phase. Comparisons presume compatible lattice topology and cutoff. The phase definitions (pore, solid, pristine, silver) are specific to this study; pristine means occupied and with unchanged element identity since the start of the analysis session. The phase observer stores pristine membership directly: initially occupied sites are pristine, initially vacant sites are not, and accepted transitions permanently remove their event sites from that phase. For the study's dissolution and atom–vacancy diffusion processes, each event site changes occupation. Pausing and resuming the same session preserves that history; a new session establishes a new reference.

### Regime detection

Regime uses the total vacancy volume $V_p$ to form the volume-equivalent spherical radius $R_V=(3V_p/4\pi)^{1/3}$. Bifurcation is detected from $R_V/\ell_p$ exceeding a configured threshold, where $\ell_p$ is the [nearest-neighbor correlation-length proxy](#phase-length-proxy). The ratio provides an operational shape criterion for bifurcation.

Passivation is evaluated from the inventory ratio

$$f_{\rm pas}=\frac{x_0}{1-x_0}\frac{N_p}{N_s},$$

where $x_0=N_{\rm Au}/N_{\rm sites}$ is the realized noble site fraction at the start of the analysis session, $N_p$ the number of vacant sites and $N_s$ the number of surface sites. The reference fraction is fixed throughout the session; its denominator includes initial vacancies and it is independent of the nominal filling composition. The criterion applies for $x_0<1$ and a positive surface-site count. In a binary alloy initially without appreciable porosity, selective dissolution of the less noble species releases a noble inventory proportional to $x_0 N_p/(1-x_0)$. The ratio compares that inventory with the number of sites available for a passivating layer. The ratio estimates the noble inventory available for a passivating layer.

Porous is detected from the remaining pristine fraction; arrested is detected from the dissolution flux relative to its historical maximum. Arrest is defined by a configurable threshold in relative dissolution activity. These criteria presume internal dealloying of a binary alloy; external vacuum or unrelated cavities would contaminate the inventory and volume.

### Directional pore extent

PoreExtent measures eight support distances along the positive and negative {111} normals relative to the original vacancy. It requires an aligned, rectangular, fully periodic FCC box with one initial vacancy. Each directional support distance is the maximum projection over all vacancies. Data become invalid once any vacancy enters the boundary margin of one neighbor distance, avoiding interpretation of wrapped positions as a continuous pore.

### Event flux

EventFlux tracks all physical event categories by default, or a single category selected with `set(Event)`. It requests only the corresponding kinetic-class populations. EventFlux calculates the residence-time average $\sum_k\Gamma_j^{(k)}\Delta t_k/\sum_k\Delta t_k$ (summed by event type). This quantifies expected candidate-selection intensity; the accepted-event count per elapsed time defines realized flux. Relative flux is normalized by its historical maximum snapshot average. Here $\Gamma_j=N_jr_j$ is the candidate selection intensity of kinetic class $j$. See [kinetic measurements](../../../source/kmc/observers/README.md#kinetic-measurement-conventions) for the generic activity observers.

## Scope

Internal-pore inventory and extent criteria apply to the specified initially dense cavity geometries. Detection thresholds and stopping protocols belong to individual projects. See the [project documentation](../projects/README.md) for concrete research protocols.
