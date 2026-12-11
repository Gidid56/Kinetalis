# Output

**Composable scientific measurements, diagnostics and data export for lattice-based simulations.**

The output library separates the measurement of a simulation from its physical model and event-selection algorithm. Observers track structural evolution, kinetic activity, chemical composition and performance through a common measurement interface.

The goal is to make scientific observables reusable, independently testable and consistently defined across different studies.

## Getting started

Create an analysis plan by combining the measurements needed for a particular scientific question.

~~~cpp
#include "simulation/analysis_plan.h"
#include "kmc/control.h"
#include "output/diagnostics.h"
#include "kmc/observers/time.h"
#include "output/composition.h"
#include "output/surface.h"

simulation::AnalysisPlan<kmc::RejectionTreeSimulation<Model>> plan;

plan.add<output::Settings<>>("results");
plan.add<kmc::observers::Time>("results");
plan.add<output::Composition<>>("results")
    .set_elements({ chemistry::Element::Ag, chemistry::Element::Au });
plan.add<output::Surface<>>("results")
    .set_resolution({ 100, 1.2 });
plan.add<control::StepLimit>(10000);
~~~

Pass the plan to a configured simulation's `run(plan)` function. In a batch campaign, a factory creates a fresh plan and destination for each sample.

## Key features

### 1. Reusable measurement catalogue

The library provides observers for common structural, chemical and kinetic questions:

| Observer | Measurement | Details |
| --- | --- | --- |
| `Settings<>` | Kinetics, processes, geometry, microstate, seed and build provenance | [Diagnostics](diagnostics.h) |
| `Time`, `Performance` | Physical time, runtime and cost per accepted step | [Diagnostics](diagnostics.h) |
| `Microstate<>` | XYZ microstate snapshots | [Diagnostics](diagnostics.h) |
| `Composition<>` | Elemental fractions among occupied sites | [Composition](composition.h) |
| `CompositionProfile<>` | Layer-resolved elemental and vacancy fractions | [Profiles](composition_profile.h) |
| `Surface<>` | Surface-site counts and broken bonds | [Surface](surface.h) |
| `dealloying::analysis::Phases` | Phase populations and nearest-neighbor length proxies | [Phases](../../studies/dealloying/analysis/phases.h) |
| `SitePopulation<>` | Physical surface-site populations by species and coordination | [Site populations](site_population.h) |
| `RateClasses<Model>` | Registered descriptors and rate values | [Rate classes](../kmc/observers/rate_classes.h) |
| `KineticStatistics<Model>` | Active slots and accepted/rejected selections | [Statistics](../kmc/observers/kinetic_statistics.h) |
| `KineticActivity<Model>` | Selection- and time-weighted class activity | [Activity](../kmc/observers/kinetic_activity.h) |
| `GroupedKineticActivity<Model>` | Activity grouped by event, species and coordination | [Grouped activity](../kmc/observers/grouped_kinetic_activity.h) |
| `dealloying::analysis::EventFlux` | Residence-time-averaged candidate selection intensity | [Event flux](../../studies/dealloying/analysis/event_flux.h) |

Generic observers can be registered with any model. Model-specific kinetic observers declare their model requirement, which the typed analysis plan checks at registration. Their descriptor interface and formatting specialization must also be available. Atomic observers declare their microstate requirements, and dealloying-specific phase and flux observers live in the study. Atomic composition outputs accept an explicit species list (otherwise inferred from the initial occupation).

### 2. Flexible snapshots and microstate export

Different observables can use different measurement schedules. For example, record inexpensive time measurements more frequently than full atomic configurations.

~~~cpp
plan.add<kmc::observers::Time>("results")
    .set_resolution({ 100, 1.1 });

plan.add<output::Microstate<>>("results")
    .set_save_bulk(false)
    .set_resolution({ 10000, 1.5 });

plan.add<output::Performance>("results");
~~~

The schedule uses accepted steps, with a minimum step interval and a multiplicative growth factor. Writers capture an initial snapshot and, where applicable, a final snapshot at a distinct accepted step. Finalization remains separate, so a rejection-only tail can advance the terminal physical time without creating a duplicate snapshot key.

XYZ output can omit bulk sites from intermediate snapshots while retaining a full final microstate. Diagnostic metadata records the scientific microstate independently of its measurement data. `geometry.txt` describes the unit cell, constructed geometry and neighbor topology; `microstate.txt` describes the model-specific physical occupation. XYZ snapshots are written under `microstate/`; the settings observer is named `settings`.

**Explore:** [writer lifecycle](writer.cpp) · [snapshot scheduling](../kmc/observer.h) · [diagnostics](diagnostics.cpp).

### 3. Structural and chemical evolution

Several structural observers track microstate evolution by updating populations incrementally from accepted events.

~~~cpp
#include "output/composition_profile.h"
#include "dealloying/analysis/phases.h"
#include "output/site_population.h"

plan.add<output::CompositionProfile<>>("results", math::Axis::z)
    .set_elements({ chemistry::Element::Ag, chemistry::Element::Au });
plan.add<studies::dealloying::analysis::Phases>("results");
plan.add<output::SitePopulation<>>("results")
    .set_elements({ chemistry::Element::Ag, chemistry::Element::Au });
~~~

These measurements answer distinct questions:

- Global composition measures species fractions among occupied sites; a completely empty solid gives undefined fractions.
- Composition profiles resolve actual crystallographic layers along a Cartesian axis, normalizing by all sites within each layer, including vacancies.
- Surface and site-population observers characterize the local atomic environment. Their incremental updates assume at most one occupied event site before and after each accepted event (e.g. dissolution, deposition, substitution or a single-atom hop). They subtract the initial occupation and add the final occupation relative to an empty event location, deriving neighborhood changes locally. This update rule applies to single-atom occupancy changes.
- Phase observations provide phase fractions and characteristic lengths derived from nearest-neighbor interfacial densities.

This distinction is important when interpreting porosity, enrichment and morphological evolution. Converting surface-site and broken-bond counts to continuum areas requires a geometric model.

**Explore:** [surface counts](surface.h) · [layer profiles](#composition-profile-conventions) · [dealloying-specific analysis](../../studies/dealloying/analysis/README.md).

### 4. Detailed kinetic measurements

The library distinguishes physical populations, candidate event intensities and actual selected-event outcomes. This makes it possible to investigate kinetic mechanisms alongside overall microstate evolution.

~~~cpp
#include "dealloying/model.h"
#include "dealloying/analysis/descriptor_format.h"
#include "kmc/observers/rate_classes.h"
#include "kmc/observers/kinetic_statistics.h"
#include "kmc/observers/grouped_kinetic_activity.h"
#include "dealloying/analysis/event_flux.h"

using Model = studies::dealloying::Model;

plan.add<kmc::observers::RateClasses<Model>>("results");
plan.add<kmc::observers::KineticStatistics<Model>>("results")
    .set_outcomes({ kmc::event::Outcome::accepted,
                    kmc::event::Outcome::rejected });
plan.add<kmc::observers::GroupedKineticActivity<Model>>("results");
plan.add<studies::dealloying::analysis::EventFlux>("results");
~~~

For a kinetic class with $N_j$ candidate slots and rate $r_j$, its selection intensity is $\Gamma_j=N_jr_j$. This is different from the number of occupied surface sites and from the number of accepted transitions.

Activity observers provide selection-weighted and residence-time-weighted statistics. Event flux measures the residence-time-averaged candidate intensity; accepted-event counts per elapsed time define realized flux. These observables can differ substantially for fluctuating rates and frequent rejection.

**Explore:** [kinetic measurement definitions](#kinetic-measurement-conventions) · [descriptor formatting](types.h) · [study formatting example](../../studies/dealloying/analysis/descriptor_format.h).

### 5. In-memory measurements

A writer with an empty destination operates in memory through its capture hooks. This is useful for interactive analysis, programmatic stopping criteria and tests.

~~~cpp
// With the default dealloying model and its phase observer header:
simulation::AnalysisPlan<kmc::RejectionTreeSimulation<studies::dealloying::Model>> plan;
auto& surface = plan.add<output::Surface<>>();
auto& phases = plan.add<studies::dealloying::analysis::Phases>();
plan.add<control::StepLimit>(100);

// Given a configured simulation:
simulation.run(plan);

auto surface_sites = surface.sites();
auto broken_bonds = surface.bonds();
auto solid = phases.fraction(studies::dealloying::analysis::Phases::Phase::solid);
~~~

Consult each writer's public accessors for its retained data, typically the latest measurement or observer state. Filesystem hooks require an output destination.

**Explore:** [writer interface](writer.h) · [observer tests](../../tests/output/observers.cpp).

### 6. Implement new scientific observables

Derive from `output::Writer` to reuse the scheduling and file-output lifecycle. Override capture hooks for measurement and write hooks for serialization. For example, a minimal solid-fraction observer:

~~~cpp
#include "output/writer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/atomic.h"

class SolidFraction : public output::Writer
{
public:
    using Writer::Writer;

    physics::Fraction value() const { return fraction_; }

private:
    std::string_view name() const override { return "solid_fraction"; }

    void capture_snapshot(kmc::Simulation const& sim) override
    {
        fraction_ = simulation::microstate_of<microstate::Atomic<>>(sim).solid_fraction();
    }

    physics::Fraction fraction_{};
};
~~~

This example captures the latest fraction in memory; a `write_snapshot()` override could serialize it. For incremental observables, subscribe to selected and processed events and compare the relevant pre-event and post-event states. Observers extend the measurement protocol independently of the physical model.

**Explore:** [writer hooks](writer.h) · [observer subscriptions](../kmc/observer.h) · [example incremental observer](surface.h).

### 7. Structured data for ensemble analysis

Tabular outputs use explicit units and identifiable key columns. For example:

~~~csv
key:step,time/s
0,0
100,0.002
200,0.005
~~~

The leading `key:` fields identify rows for the [batch aggregation library](../batch/README.md). A composition profile additionally uses a layer key, so matching layers and accepted steps can be compared across replicates.

Step-aligned aggregation uses accepted steps as its common key; physical-time alignment requires a corresponding measurement protocol. Dynamically keyed rate models may produce different activity-column schemas across samples; verify compatibility before aggregating them.

**Explore:** [batch statistics](../batch/README.md).

## Design principles

- **Measurement independent of dynamics:** scientific observables measure the simulation independently of event-rate definitions.
- **Explicit meaning:** distinguish counts, rates, occupancies, averages and numerical proxies.
- **Selective overhead:** subscribe only to needed events and update locally where practical.
- **Independent output:** separate capture from serialization, with configurable measurement schedules.
- **Extensibility:** extend measurement through observer and descriptor-format interfaces.
- **Scientific reproducibility:** retain microstate metadata, units, keys and raw per-sample results.

## Kinetic measurement conventions

`KineticStatistics` records active populations and cumulative accepted/rejected selections. For a group $g$, the activity observers distinguish the selection-weighted mean of $\Gamma_g/\Gamma$ from its residence-time-weighted mean. Grouped activity uses event, element and initial coordination as the group key and integrates piecewise-constant intensities lazily using accumulated factors $1/\Gamma$ and $\Delta t/\Gamma$. Individual class activity uses the corresponding class intensity. For the study's phase and flux definitions, see [dealloying analysis](../../studies/dealloying/analysis/README.md#measurement-definitions).

## Composition profile conventions

CompositionProfile groups actual site coordinates along a chosen Cartesian axis into monolayers within a local roundoff tolerance derived from the box extent and coordinate origin. Layer positions and the indexing origin are zero-reference Cartesian positions. Regularly spaced planes permit direct indexing from position using a dimensioned reciprocal spacing; irregular planes use nearest-plane lookup. Only the final nondimensional index is extracted as a scalar. Layer indices are calculated from site coordinates on demand. Only accepted occupancy changes update the layer counters; the observer compares affected sites before and after execution. The observer measures Cartesian monolayers. The geometry must remain fixed during observation.

Generic stopping criteria live in [`kmc/control.h`](../kmc/control.h), independently of diagnostic output writers.

## Further documentation

- [Output tests](../../tests/output/) — measurement and lifecycle regression tests.
- [KMC observers](../kmc/README.md) — analysis plans and event callbacks.
- [Batch](../batch/README.md) — ensemble statistics and postprocessing.
