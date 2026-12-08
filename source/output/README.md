# Output

**Composable scientific measurements, diagnostics and data export for lattice-based simulations.**

The output library separates the measurement of a simulation from its physical model and event-selection algorithm. Observers can track structural evolution, kinetic activity, chemical composition and performance without embedding analysis logic into the scheduler.

The goal is to make scientific observables reusable, independently testable and consistently defined across different studies.

## Getting started

Create an analysis plan by combining the measurements needed for a particular scientific question.

~~~cpp
#include "kmc/analysis_plan.h"
#include "kmc/control.h"
#include "output/diagnostics.h"
#include "output/composition.h"
#include "output/surface.h"

kmc::AnalysisPlan<Model> plan;

plan.add<output::Config<Model>>("results");
plan.add<output::Time>("results");
plan.add<output::Composition<>>("results");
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
| `Config<Model>` | Model, processes, lattice, seed and build provenance | [Diagnostics](diagnostics.h) |
| `Time`, `Performance` | Physical time, runtime and cost per accepted step | [Diagnostics](diagnostics.h) |
| `Lattice<>` | XYZ configuration snapshots | [Diagnostics](diagnostics.h) |
| `Composition<>` | Elemental fractions among occupied sites | [Composition](composition.h) |
| `CompositionProfile<>` | Layer-resolved elemental and vacancy fractions | [Profiles](composition_profile.h) |
| `Surface<>` | Surface-site counts and broken bonds | [Surface](surface.h) |
| `dealloying::analysis::Phases` | Phase populations and nearest-neighbor length proxies | [Phases](../../studies/dealloying/analysis/phases.h) |
| `SitePopulation<>` | Physical surface-site populations by species and coordination | [Site populations](site_population.h) |
| `RateClasses<Model>` | Registered descriptors and rate values | [Rate classes](rate_classes.h) |
| `KineticStatistics<Model>` | Active slots and accepted/rejected selections | [Statistics](kinetic_statistics.h) |
| `KineticActivity<Model>` | Selection- and time-weighted class activity | [Activity](kinetic_activity.h) |
| `GroupedKineticActivity<Model>` | Activity grouped by event, species and coordination | [Grouped activity](grouped_kinetic_activity.h) |
| `dealloying::analysis::EventFlux` | Residence-time-averaged candidate selection intensity | [Event flux](../../studies/dealloying/analysis/event_flux.h) |

Generic observers can be registered with any model. Model-specific kinetic observers declare their model requirement, which the typed analysis plan checks at registration. Their descriptor interface and formatting specialization must also be available. Atomic observers declare their configuration requirements, and dealloying-specific phase and flux observers live in the study. Atomic composition outputs accept an explicit species list (otherwise inferred from the initial occupation).

### 2. Flexible snapshots and configuration export

Different observables can use different measurement schedules. For example, record inexpensive time measurements more frequently than full atomic configurations.

~~~cpp
plan.add<output::Time>("results")
    .set_resolution({ 100, 1.1 });

plan.add<output::Lattice<>>("results")
    .set_save_bulk(false)
    .set_resolution({ 10000, 1.5 });

plan.add<output::Performance>("results");
~~~

The schedule uses accepted steps, with a minimum step interval and a multiplicative growth factor. Writers capture an initial snapshot and, where applicable, a final snapshot at a distinct accepted step. Finalization remains separate, so a rejection-only tail can advance the terminal physical time without creating a duplicate snapshot key.

XYZ output can omit bulk sites from intermediate snapshots while retaining a full final configuration. Diagnostic metadata records the scientific configuration independently of its measurement data.

**Explore:** [writer lifecycle](writer.cpp) · [snapshot scheduling](../kmc/observer.h) · [diagnostics](diagnostics.cpp).

### 3. Structural and chemical evolution

Track changes in the configuration without repeatedly reconstructing the entire lattice. Several observers update their populations incrementally from accepted events.

~~~cpp
#include "output/composition_profile.h"
#include "output/phases.h"
#include "output/site_population.h"

plan.add<output::CompositionProfile>("results", math::Axis::z);
plan.add<output::Phases>("results");
plan.add<output::SitePopulation>("results");
~~~

These measurements answer distinct questions:

- Global composition measures species fractions among occupied sites; a completely empty solid gives undefined fractions.
- Composition profiles resolve actual crystallographic layers along a Cartesian axis, normalizing by all sites within each layer, including vacancies.
- Surface and site-population observers characterize the local atomic environment.
- Phase observations provide phase fractions and nearest-neighbor interfacial-density proxies, not fitted spatial correlation lengths.

This distinction is important when interpreting porosity, enrichment and morphological evolution. Surface-site and broken-bond counts are not automatically continuum surface areas.

**Explore:** [structural observables](REFERENCE.md#geometrical-observables) · [layer profiles](REFERENCE.md#composition-profiles) · [dealloying-specific analysis](../../studies/dealloying/analysis/README.md).

### 4. Detailed kinetic measurements

The library distinguishes physical populations, candidate event intensities and actual selected-event outcomes. This makes it possible to investigate kinetic mechanisms rather than only track the overall evolution of a configuration.

~~~cpp
#include "dealloying/model.h"
#include "dealloying/analysis/descriptor_format.h"
#include "output/rate_classes.h"
#include "output/kinetic_statistics.h"
#include "output/grouped_kinetic_activity.h"
#include "output/event_flux.h"

using Model = studies::dealloying::Model;

plan.add<output::RateClasses<Model>>("results");
plan.add<output::KineticStatistics<Model>>("results")
    .set_outcomes({ kmc::event::Outcome::accepted,
                    kmc::event::Outcome::rejected });
plan.add<output::GroupedKineticActivity<Model>>("results");
plan.add<output::EventFlux>("results");
~~~

For a kinetic class with $N_j$ candidate slots and rate $r_j$, its selection intensity is $\Gamma_j=N_jr_j$. This is different from the number of occupied surface sites and from the number of accepted transitions.

Activity observers provide selection-weighted and residence-time-weighted statistics. Event flux measures the residence-time-averaged candidate intensity, not the measured accepted-event count divided by time. These observables can differ substantially for fluctuating rates and frequent rejection.

**Explore:** [kinetic measurement definitions](REFERENCE.md#kinetic-observables) · [descriptor formatting](types.h) · [study formatting example](../../studies/dealloying/analysis/descriptor_format.h).

### 5. Measurements without file output

A writer may be instantiated without a destination. Its capture hooks still execute, but filesystem writing is skipped. This is useful for interactive analysis, programmatic stopping criteria and tests.

~~~cpp
kmc::AnalysisPlan<Model> plan;
auto& surface = plan.add<output::Surface<>>();
auto& phases = plan.add<output::Phases>();
plan.add<control::StepLimit>(100);

// Given a configured simulation:
simulation.run(plan);

auto surface_sites = surface.sites();
auto broken_bonds = surface.bonds();
auto solid = phases.fraction(output::Phases::Phase::solid);
~~~

Not every writer retains a complete measurement history in memory; inspect its public accessors for the state or most recent data it exposes. A writer that only implements filesystem hooks will not produce those files when its destination is empty.

**Explore:** [writer interface](writer.h) · [observer tests](../../tests/output/observers.cpp).

### 6. Implement new scientific observables

Derive from `output::Writer` to reuse the scheduling and file-output lifecycle. Override capture hooks for measurement and write hooks for serialization. For example, a minimal solid-fraction observer:

~~~cpp
#include "output/writer.h"
#include "kmc/simulation.h"

class SolidFraction : public output::Writer
{
public:
    using Writer::Writer;

    physics::Fraction value() const { return fraction_; }

private:
    std::string_view name() const override { return "solid_fraction"; }

    void capture_snapshot(kmc::Simulation const& sim) override
    {
        fraction_ = sim.lattice().solid_fraction();
    }

    physics::Fraction fraction_{};
};
~~~

This example captures the latest fraction in memory; a `write_snapshot()` override could serialize it. For incremental observables, subscribe to selected and processed events and compare the relevant pre-event and post-event states. The model does not need to be changed.

**Explore:** [writer hooks](writer.h) · [observer subscriptions](../kmc/observer.h) · [example incremental observer](surface.cpp).

### 7. Structured data for ensemble analysis

Tabular outputs use explicit units and identifiable key columns. For example:

~~~csv
key:step,time/s
0,0
100,0.002
200,0.005
~~~

The leading `key:` fields identify rows for the [batch aggregation library](../batch/README.md). A composition profile additionally uses a layer key, so matching layers and accepted steps can be compared across replicates.

Step-aligned aggregation does not imply physical-time alignment. Dynamically keyed rate models may produce different activity-column schemas across samples; verify compatibility before aggregating them.

**Explore:** [batch statistics](../batch/README.md) · [measurement conventions](REFERENCE.md).

## Design principles

- **Measurement independent of dynamics:** scientific observables do not prescribe event rates.
- **Explicit meaning:** distinguish counts, rates, occupancies, averages and numerical proxies.
- **Selective overhead:** subscribe only to needed events and update locally where practical.
- **Independent output:** separate capture from serialization, with configurable measurement schedules.
- **Extensibility:** add new observers and descriptor formatters without modifying the scheduler.
- **Scientific reproducibility:** retain configuration metadata, units, keys and raw per-sample results.

## Further documentation

- [Technical reference](REFERENCE.md) — exact kinetic, structural and composition-profile definitions.
- [Output tests](../../tests/output/) — measurement and lifecycle regression tests.
- [KMC observers](../kmc/README.md) — analysis plans and event callbacks.
- [Batch](../batch/README.md) — ensemble statistics and postprocessing.
