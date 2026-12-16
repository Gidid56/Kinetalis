# Kinetic Monte Carlo

**An extensible, model-independent scheduler for continuous-time, lattice-based kinetic Monte Carlo.**

The KMC library separates the specification of physical processes and their rates from the numerical algorithm that samples and executes them. Developed around electrochemical dealloying, the scheduler can be reused for other systems with a compatible physical microstate and fixed lattice geometry.

A study defines **what can happen and at what rate**. The core handles event selection, physical time, local rate updates and the delivery of observations.

## Getting started

The [dealloying study](../../studies/dealloying/) provides a complete working model. A small simulation can be configured and run directly:

~~~cpp
#include "dealloying/setups/setups.h"
#include "kmc/simulation.h"
#include "simulation/analysis_plan.h"
#include "simulation/limits.h"
#include "kmc/observers/time.h"

using namespace physics::unit::literals;
namespace dealloying = study::dealloying;

// Inside a function:
auto setup = dealloying::setup::internal_cavity(
    0.10, 0.85_V, 300_K, 5_nm);

dealloying::AnalysisPlan plan;
plan.add<kmc::observer::Time>("results");
plan.add<simulation::limit::Steps>().set_limit(100);

setup.prepare_geometry(plan);
dealloying::Simulation simulation{ setup };
auto status = simulation.run(plan);
~~~

This runs until the accepted-step limit is reached or no selectable events remain. For parameter sweeps and independent replicates, use the [batch library](../batch/README.md).

The analysis plan and all its observers use the same concrete simulation type. Pass an observer template to `add`, `find` or `get` to let the plan supply that type, or pass an explicitly instantiated or study-specific observer.

## Key features

### 1. Physical processes as composable C++ types

A process specifies its geometric slots, candidate predicates and microstate changes. Process IDs are assigned from the model's process tuple. Display names default to the model-defined physical category; an explicit name is optional, for example to distinguish reactions that share a category. Processes satisfy a C++ concept and use static polymorphism.

For example, a simplified single-site removal process:

~~~cpp
#include "kmc/processes.h"
#include "microstate/element/elements.h"

struct Removal : kmc::transition::AnyRemoval<chemistry::Element>
{
    static constexpr std::string_view name{ "removal" };

    bool is_candidate(auto const& site) const
    {
        return site.is_occupied() and site.is_surface();
    }
};

static_assert(kmc::IsProcess<Removal, microstate::Elements<>>);
~~~

The process specifies a possible physical change; kinetics assign its rate. Settings for composed occupation transitions are generated automatically from the lattice occupation changes and the microstate's species names. A process may optionally provide `settings()` for additional model-specific parameters; gas-phase chemistry and reaction identities are not inferred from lattice occupations. Each process declares its slot layout (`site` or `neighbor`) and maximum slot count; KMC constructs event locations from that layout. Optional predicates refine slot availability, location eligibility and postselection rejection.

Reusable elementary occupation transitions are defined in [transition.h](transition.h). `transition::Site<from, to>` describes a single-site change; `transition::Pair<Source, Target>` composes two such transitions in endpoint order. Eligibility is evaluated through lightweight site views (`state.site(index)`), using `site.is_vacant()` for vacancy, `site.is_occupied()` for unrestricted occupied species, and `site.occupation()` for explicit species comparisons. These predicates do not resolve a neighborhood. The pair supplies the occupation predicates, exchange or replacement, and the eligibility radii; concrete processes specify neighbor slot capacity, kinetic identity and any additional constraints. Identical initial and final endpoint transitions are deduplicated by index order. Occupation microstates reserve the value-initialized occupation as [vacancy](../microstate/occupation.h), exposed by `microstate::vacancy<Occupation>`. `transition::Removal<species>`, `transition::Insertion<species>` and `transition::Diffusion<species>` compose the same elementary transitions with the corresponding typed vacancy; the species must be nonvacant. Removal and diffusion also accept a homogeneous compile-time species set, e.g. `transition::Diffusion<Ag, Au>`; the source occupation uniquely determines the change, so the slot layout does not grow with the number of species. `transition::Diffusion<>` accepts any occupied source and vacant target, independent of the microstate's occupation type. `AnyRemoval<Occupation>` accepts any nonvacant occupation of the specified type. Packed removal's species population change requires the actual source occupation. Insertion remains single-species because different products from vacancy are distinct events. `Pair` composes fixed endpoint transitions, not packed removals. `transition::PairInsertion<source, target>` and `transition::PairRemoval<source, target>` compose two fixed insertions or removals, respectively. Their symmetry is determined by the complete endpoint transformations, and unlike endpoints retain their order. `transition::PairRemovalSet<SpeciesPair<a, b>, SpeciesPair<c, d>, ...>` packs distinct occupied pairs into one neighbor slot; identical species pairs are deduplicated by index order, unlike pairs retain their declared orientation, and repeated or reversed pair declarations are rejected. Kinetics may classify from the source alone only when that occupation determines the reaction.

**Explore:** [process concept and collections](processes.h) · [event representation](event.h) · [dealloying processes](../../studies/dealloying/processes.h).

### 2. Independent physical rate laws and kinetic equivalence classes

Kinetic models classify candidate events by their physical environment. A descriptor represents the information needed by the rate law; a key identifies events with equivalent rates.

For example, a simple descriptor may contain event type, chemical element and local coordination. A more detailed model may also encode the surrounding chemical environment or transition-state geometry.

~~~cpp
#include "dealloying/kinetics/linear_bond_breaking.h"

using Kinetics = study::dealloying::kinetics::LinearBondBreaking;

Kinetics kinetics;
kinetics.set_temperature(300_K);
kinetics.set_bond_energy(0.15_eV);
~~~

The scheduler caches the computed rate for each registered class. A kinetic model may select an unsigned `SlotKey` type for the per-site slot array (default: `RateClassKey`, 32 bits). Class identities, event records and observer interfaces retain the full-width key. The scheduler checks the key against the storage capacity before registering it; the linear bond-breaking model uses byte-sized keys. Physical rates use dimension-aware frequencies. Static and dynamically registered class mappings are supported.

A kinetic model provides classification, key and descriptor mappings, rate evaluation, class-count information through `number_keys()`, and settings. Each process can declare its source-relative eligibility radius with `static constexpr std::size_t invalidation_hops`. A kinetic law can declare its source-relative rate radius with `template <class Process> static constexpr std::size_t rate_invalidation_hops`. The effective radius of a process is the maximum of the two, and the model derives the overall maximum automatically. Kinetics that do not declare process-specific rate radii retain their conservative model-wide `invalidation_hops` as a fallback.

**Explore:** [kinetic class cache](kinetics.h) · [example rate laws](../../studies/dealloying/kinetics/) · [rate storage contracts](#rate-storage-and-updates).

### 3. Compose physical models

A concrete model combines a physical microstate type, a kinetic law and a compile-time collection of processes. For example, the dealloying model combines:

~~~cpp
using namespace study::dealloying;

using Processes = kmc::Processes<
    process::Dissolution<chemistry::Element::Ag>,
    process::Diffusion<>>;
using Model = kmc::Model<microstate::Elements<>, kinetics::LinearBondBreaking, Processes>;
using Setup = simulation::Setup<Model>;
~~~

Site-rate caching is selected at compile time, independently of the physical model and kinetic classification. The default `kmc::Simulation<Model>` uses `simulation::Policy::performance`; `kmc::Simulation<Model, simulation::Policy::memory>` reconstructs site rates on demand. Both accept the same setup. The dealloying study selects its simulation specialization through the `policy` constant in [model.h](../../studies/dealloying/model.h).

A setup bundles the model, geometry specification (`geometry`), physical initializer (`initialize`), name and optional random seed. Configure physical parameters before constructing the simulation. `create_microstate(rng, cache)` realizes the initial state with the supplied RNG, optionally sharing immutable geometry through a cache.

~~~cpp
auto setup = dealloying::setup::internal_cavity(
    0.10, 0.85_V, 300_K, 5_nm);

setup.model.kinetics().set_temperature(350_K);
~~~

Static dispatch keeps the model-specific event path independent of virtual process calls. Reusable observers are parameterized by the simulation type.

**Explore:** [model](model.h) · [setup](../simulation/setup.h) · [simulation interface](simulation.h) · [model example](../../studies/dealloying/model.h).

### 4. Efficient stochastic event selection

The scheduler samples a continuous-time Markov jump process. For candidate rates $r_i$, the total selection intensity is $\Gamma=\sum_i r_i$.

$$P(i)=\frac{r_i}{\Gamma},\qquad
\Delta t=-\frac{\ln(1-u)}{\Gamma}.$$

Independent uniform draws select the event and its waiting time. Optional postselection rejection produces a null transition: physical time advances, but occupancy and the accepted-step count do not change.

The implementation uses a hierarchical rate-sum tree over blocks of sites and event-slot class keys. The performance policy caches individual site rates; the memory policy reconstructs them on demand. After an accepted change, only affected local environments and their rate-tree sums are updated. Binary64 interval selection is bounded to avoid indexing outside valid positive-rate intervals.

The scheduler combines rejection predicates, weighted selection and local updates through a common execution interface.

**Explore:** [rate tree](rate_tree.h) · [scheduler implementation](simulation_impl.hpp) · [algorithm details](#algorithm).

### 5. Configurable measurement and stopping

An analysis plan composes observers independently of the kinetic model. It may record structural evolution, event statistics or custom scientific observables, and terminate the run according to physical or computational criteria.

~~~cpp
#include "kmc/observers/surface.h"
#include "dealloying/analysis/event_flux.h"

simulation::AnalysisPlan<kmc::Simulation<dealloying::Model>> plan;

plan.add<kmc::observer::Surface>("results")
    .set({ 100, 1.2 });

plan.add<dealloying::analysis::EventFlux>("results");
plan.add<simulation::limit::Steps>().set_limit(10000);
plan.add<simulation::limit::Runtime>().set_limit(10_min);
plan.add<simulation::limit::Rejections>().set_limit(4096);
~~~

`simulation::limit::Steps` and `simulation::limit::Runtime` subscribe only to stopping checks; the wall-time criterion measures computational runtime. The run timer starts after observer initialization and class-population preparation, immediately before the KMC loop, and stops before pause/completion callbacks. The timed interval includes regular observer updates and snapshots inside the loop. `simulation::limit::Rejections` stops the session after the specified number of consecutive rejected attempts. An accepted selection resets the count; pausing and resuming the same session preserves it. A new plan starts a new count.

The snapshot schedule is based on accepted steps, combining a minimum interval with a growing interval. Snapshots are enabled by default. Observers explicitly opt in to selection, accepted processing and stopping checks by overriding `observes_selected()`, `observes_processed()` and `observes_stopping()`. Selection includes rejected attempts by default; observers can refine this subscription with `observes_accepted_selection()` and `observes_rejected_selection()`. Each selection list preserves registration order. Processing is delivered only for accepted events after state and rate updates. Observers request class populations per process by overriding `requires_class_counts(ProcessId)`. The simulation tracks the union of these subscriptions; unsubscribed entries in `class_counts()` remain zero. `class_counts_enabled(id)` queries a process subscription. During accepted processing, `changed_class_keys()` reports each subscribed class with a net population change exactly once, in first-change order. Classes whose population returns to its initial value are omitted. [ClassPopulations](class_populations.h) owns the subscriptions, populations and net changes. Its scratch storage scales with the kinetic catalogue, not the lattice.

**Explore:** [analysis plan](../simulation/analysis_plan.h) · [observer interface](observer.h) · [stopping criteria](../simulation/limits.h) · [observer catalogue](observers/README.md).

### 6. Controlled simulation sessions

An analysis plan represents one measurement session. An external stop request pauses the simulation while preserving observer state; resuming with the same plan continues that session.

~~~cpp
#include <stop_token>

// Given a configured simulation and a fresh analysis plan:
std::stop_source stop;
auto status = simulation.run(plan, stop.get_token());
~~~

The stop source may be requested from another thread. After a pause, use a non-requested token to resume the same session. Once a plan is completed by a stopping criterion or event exhaustion, create a fresh plan to continue the simulation.

~~~cpp
auto steps = simulation.step();
auto time = simulation.time();
auto rejection_fraction = simulation.rejection_fraction();
~~~

Accepted steps, physical time and rejection fraction describe different aspects of the trajectory. The live model, microstate, RNG and rate cache are exposed for read-only inspection.

**Explore:** [simulation](simulation.h) · [analysis session implementation](../simulation/analysis_plan.h) · [observer contract](#observer-contract).

## Design principles and scope

- **Physical model independence:** studies supply process definitions and rate laws.
- **Physical correctness:** selection probabilities and waiting times use the same total candidate intensity, including rejected events.
- **Locality:** reuse rate classes and update only the environments affected by accepted events.
- **Static composition:** model and process types are resolved at compile time while observers use a shared interface.
- **Independent measurements:** compose observables and termination criteria independently of physical processes.
- **Explicit microstate:** the model and lattice topology remain fixed during a run; uncontrolled mutation would invalidate cached rates.

The scheduler supports one- and two-site events on fixed lattice graphs, with process identities assigned by the process collection. Physical model parameters remain fixed during a run, and rates are constant between selections. Continuously varying external conditions require an integrated-hazard treatment.

## Algorithm

### Rejection sampling

For a fixed state, postselection rejection is a thinning procedure that gives each accepted transition its original physical rate. Removing rejected events from the clock without changing the sampling distribution would be incorrect. See the selection and waiting-time equations in [feature 4](#4-efficient-stochastic-event-selection).

### Rate storage and updates

- [process.h](processes.h): compile-time process collection and fixed source-site slot layout. Process IDs are one-based. Processes may change primary state only at their declared locations.
- [kinetics.h](kinetics.h): cached class rates, keyed by a model-defined descriptor. Key zero is reserved for inactive slots. Keys must distinguish different processes as well as every environment with a different rate.
- [rate_tree.h](rate_tree.h): binary rate-sum tree over blocks of 16 consecutive sites. A draw descends the tree, then scans site rates and finally slot rates by subtraction. With caching disabled, site rates are reconstructed from the stored class keys and masks. Each tree leaf represents a block of sites, with event rates represented by their slot keys.
- [simulation_impl.hpp](simulation_impl.hpp): local reclassification after an accepted event. Affected source sites are collected within the maximum process radius (neighbor hops); changed block sums and their ancestors are recomputed. For mixed radii, complete process records are reconstructed only within their own radius; unaffected records retain their keys and contribute their existing rates to the site sum. Formerly eligible sources must also be updated so stale rates are removed.

A kinetic law explicitly declares its classification scope using the static member `classification`:
- `Classification::source`: implement `classify(process, site)`. All eligible slots of a process at the source have the same descriptor.
- `Classification::location` (default): implement `classify(process, location, microstate)`. The descriptor can differ between locations.

The scheduler bounds slot iteration once by the process slot count and, for neighbor slots, by the resolved stencil size. Within those bounds it evaluates only optional process-specific slot predicates (`is_slot_candidate`); `has_slot` also checks bounds for callers without a bounded range. Partial reconstruction similarly bounds the dirty-slot mask by stencil size and process slot count. [Slot storage](slot_storage.h) holds one vector of typed records per process. Source-classified processes use a shared key and packed eligibility masks when smaller than independent keys. The linear bond-breaking model needs four bytes per site for thirteen logical slots. Logical keys are available through `slot_class_key(site, slot)`, and total record size through `slot_storage_bytes_per_site`. Updates build a new record before replacing the old one, preserving class populations. Shared records compute their process rate as the class rate times the population count of their eligibility mask; independent records sum their individual slot rates. The same record-rate calculation is used during updates and on-demand reconstruction. Slot storage owns the optional site-rate cache. The memory specialization leaves the site-rate vector empty, saving eight bytes per site with binary64 rates. During classification, the scheduler accumulates process-record rates in process order and caches the resulting site total; `rate()` reads the cached value or reconstructs it. Both modes use identical rate arithmetic. `site_rate_cache_bytes_per_site` exposes the cache cost at compile time. Rate summation order affects floating-point rounding and seeded reproducibility. Class populations count candidate event slots. Scheduler source eligibility and site-update queue flags are stored independently of physical state in two packed bit vectors (two bits per site, plus capacity rounding). [AffectedSites and AffectedBlocks](affected_sites.h) collect local dependencies and rate-tree updates while preserving the traversal and summation order.

### Numerical event selection

Rate sums and residuals use binary64. The tree bounds residuals to positive child intervals, and both site and event-slot scans are bounded to their actual arrays. A rounded upper endpoint saturates to the rightmost positive interval; an empty selected interval is an error. These bounds keep traversal within positive-rate intervals while preserving the physical rate law. Extreme rate ratios remain limited by binary64 sampling resolution.

## Observer contract

`observe_selected` sees the pre-event microstate and the advanced clock; `observe_processed` sees the accepted change after rate updates. Typed observers obtain read-only state directly through `simulation.microstate()`. Observers measuring physical changes compare the event location before and after execution. The plan's first run initializes observers from the current simulation state; an external pause preserves their accumulators and schedules. Resumption requires the same simulation at the paused accepted-step and attempt counts. Configure the plan before its first run. Snapshots are scheduled by accepted steps relative to the session origin, but output retains absolute simulation steps and physical time. Stopping criteria refer to absolute simulation state. See [KMC observers](observers/README.md) for measurement semantics.

## Further documentation

- [KMC tests](../../tests/kmc/) — rate selection, processes, observers and simulation behavior.
- [Dealloying study](../../studies/dealloying/) — physical processes and rate models.
- [Simulation](../simulation/README.md), [KMC observers](../kmc/observers/README.md) and [batch](../batch/README.md).

### Local update contracts

Every process implements `execute(std::span<lattice::Neighborhood const> sites, Microstate&)`. The span contains immutable, self-identifying neighborhoods in event-location order; each exposes its center through `index()`. Occupation microstates accept resolved neighborhoods directly for mutation and exchange, without separate endpoint indices. Index-based mutation remains available for initialization and other algorithms. Site views remain lightweight and resolve their neighborhood only when `neighbors()` is called. The simulation resolves the source neighborhood immediately after slot selection and uses it to construct the event location. After acceptance it resolves any remaining endpoints, independently of the invalidation radius, and shares these neighborhoods with mutation and rate invalidation. During reclassification, neighbor slots share a lazily resolved neighborhood, held in one optional per affected site and passed by reference through the update functions. Slot locations use an index for site-local slots or a self-identifying resolved neighborhood for either layout; neighbor slots require the resolved neighborhood. Event records and rejection predicates retain index-based locations. A single process visitation covers record construction, acceptance and execution; the selected concrete process is retained through the accepted-event handler. Rate invalidation remains a shared, process-independent operation.

A static, constexpr `number_keys()` declares a fixed kinetic-class catalogue: all valid nonzero keys must lie below that count and consistently identify their associated process. Its capacity is checked at compile time. Non-static or non-constexpr counts retain checked, dynamically growing class registration. Both paths validate rates on first registration and refresh.

The simulation validates the total rate once before sampling; tree descent uses the validated total and RNG-derived residual. The checked rate-tree entry point remains available for arbitrary residuals, and both paths preserve floating-point endpoint protection. Slot selection traverses process records directly. Shared records visit only active mask bits and load their class rate once. Positive intervals are still subtracted in logical slot order, including the last-positive fallback for rounding; no extra RNG draw is required. Under the performance policy, independent slot records accumulate rates during full reconstruction in logical slot order, avoiding a second traversal. Shared records retain their class rate multiplied by population. Site-rate caches are refreshed during record reconstruction, and inactive sites have zero cached rate. Under the memory policy, reconstruction reports changed slot records or source eligibility instead of computing old and new site rates. Changed blocks are conservatively marked even when their total rate is unchanged, and their rates are recomputed from the final slot records in the existing summation order. Registered class rates are constant during an event; parameter changes still use full rate refresh. Affected sites are deduplicated before their process predicates are evaluated. Accepted endpoint ranges are reused for mutation, invalidation and reclassification.

Uniform zero- and one-hop models use direct collection in the original order. Mixed-radius and multi-hop models use a multi-source breadth-first traversal with the existing affected-site queue and visited flags. Shell boundaries identify the minimum neighbor distance from any changed endpoint. The traversal supplies resolved endpoint neighborhoods and, for multi-hop models, retains the neighborhoods already acquired while expanding inner shells in an event-local vector. Outer-shell neighborhoods are still resolved lazily. Shell-based traversal does not search for endpoints outside shell zero; the uniform short-range path preserves its original collection order without the extra cache. The shell-specific process-update paths are compiled statically; no extra per-site dependency table is stored. The declared radii must cover all mutable information used by source predicates, slot eligibility, and rate classification, including cached environments. Postselection rejection does not affect the cached candidate rate. Traversal order can change the discovery order of dynamic rate classes, but not the physical dependency scope. For ordered nearest-neighbor pair processes, the optional `source_invalidation_hops` declares a source-local eligibility radius. A kinetic law can narrow its source-local rate radius using `rate_source_invalidation_hops<Process>`; otherwise its full rate radius is used. Outside the combined source radius, remaining mutable dependencies must be within the effective full radius minus one around the slot's target. Source-classified kinetics must also guarantee that the shared class cannot change outside the source radius. The engine can then update only dirty neighbor slots at the outermost affected shell of each process. This optimization is used for fixed catalogues and at most 64 ordered neighbor slots per process; larger or undeclared processes retain full reconstruction. Shells are processed outside-in for these models, clearing each shell's visited flags before updating it. The remaining flags identify the inner shells and a temporary neighbor mask is shared by the affected processes. No additional lattice-sized storage or model-specific update engine is required. Site-rate sums retain their original process and slot order.
