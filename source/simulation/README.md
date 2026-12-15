# Simulation

**Reproducible random sampling and shared simulation-state infrastructure for scientific C++ software.**

The simulation module provides the foundations needed by stochastic atomistic models: deterministic random-number generation, seed management, randomized initialization and consistent tracking of simulation state. It is separate from the KMC event-selection algorithm.

## Key features

### 1. Reproducible random-number generation

[`RNG`](rng.h) implements xoshiro256+ 1.0 with an instance-owned 256-bit state. Each RNG can be initialized from a recorded seed or from the system's random device.

~~~cpp
#include "simulation/rng.h"

simulation::RNG rng;

auto fraction = rng.fraction();       // uniform on [0, 1)
auto probability = rng.probability(); // same distribution, probabilistic semantics
auto signed_fraction = rng.signed_fraction(); // uniform symmetric midpoint grid in (-1, 1)
auto index = rng.integer(99u);         // uniform integer on [0, 99]
auto coin = rng.coin_flip();
~~~

Fractions and probabilities are dimensionless, physically typed values with identical sampling behavior. The generator constructs exactly representable binary64 fractions from its high 53 bits. Signed fractions instead use the upper 52 bits for midpoint magnitudes `(k + 0.5) * 2^-52` and the next bit for the sign. All 2^53 possible results are distinct, exactly representable, and equally probable for a uniform random word. The grid is symmetric about zero and excludes zero and both endpoints. Both signed and unsigned sampling consume one engine output word. Bounded integers use rejection sampling for unbiased uniform draws.

**Explore:** [RNG](rng.h) · [reference sequences and numerical tests](../../tests/simulation/rng.cpp).

### 2. Seed serialization and hierarchical sampling

Seeds are eight 32-bit words, serialized as eight hexadecimal groups separated by hyphens. An all-zero seed is invalid. A recorded seed initializes an RNG using the library's sampling algorithms.

~~~cpp
auto seed = simulation::RNG::random_seed();
auto text = simulation::RNG::seed_to_string(seed);

simulation::RNG first{ seed };
simulation::RNG second{ text };

auto a = first.probability();
auto b = second.probability(); // same value
~~~

New seeds can be generated from a parent RNG:

~~~cpp
simulation::RNG campaign;

simulation::RNG setup{ campaign.generate_seed() };
simulation::RNG replicate{ setup.generate_seed() };
~~~

This is the basis of the [batch runner's](../batch/README.md) hierarchical seed assignment. Each worker owns its RNG. Hierarchical seeds are deterministic for a given parent seed and draw sequence; statistical stream independence is a separate consideration.

**Explore:** [seed types](types.h) · [serialization and seed generation](rng.cpp).

### 3. Random sampling in physical systems

The RNG also provides reusable sampling operations for atomic and geometric configurations, using shared transformations of uniform random numbers.

~~~cpp
#include "chemistry/chemistry.h"
#include "lattice/shapes.h"

using enum chemistry::Element;
using namespace physics::unit::literals;

chemistry::Composition alloy{{ Ag, 0.75 }, { Au, 0.25 }};

auto element = rng.element(alloy);
auto direction = rng.direction(); // typed unit vector on the sphere
auto planar = rng.direction<2>(); // typed unit vector on the circle
auto position = rng.position(lattice::shape::sphere(5_nm));
~~~

By default directions use double-precision `physics::SignedFraction` components and the trigonometric sampler: one fraction draw in 2D, one fraction and one signed fraction in 3D. `rng.direction<2, float>()` and `rng.direction<3, float>()` return float-backed signed fractions directly. The float sampler uses two independent-coordinate midpoint grids from disjoint 24-bit fields in the upper 48 bits of one engine word, rejecting samples outside the unit disk. The planar double-angle transformation uses a reciprocal; the spherical Marsaglia transformation uses a square root. Both avoid trigonometry and consume about 4/pi engine words per direction on average. Sampling remains symmetric and uniform in the continuous limit; finite-precision rounding and disk discretization limit exact isotropy. Use `.values()` to extract raw components. The two precision paths consume different random streams.

Element sampling respects physical site fractions, including implicit vacancies. Position sampling selects a point inside the given shape.

**Explore:** [sampling algorithms](rng.cpp) · [chemistry](../chemistry/README.md) · [lattice geometry](../lattice/README.md).

### 4. Simulation setup and shared state

[`simulation::Base`](base.h) owns the RNG, accepted-step and rejection counters, and the computational timer. `attempts()` is the sum of accepted steps and rejections. [`simulation::Setup<Model_>`](setup.h) bundles a model, geometry specification, seeded microstate initializer, name and optional seed. It depends only on the model's `Microstate` and the geometry interface, not on KMC. The simulation type selects its optimization policy independently of the setup: `Policy::performance` (default) prioritizes execution speed, while `Policy::memory` prioritizes storage. KMC specializes the execution path at compile time; both policies preserve the physical model and sampling semantics. The concrete simulation owns the physical microstate. Its initializer receives shared immutable geometry and the simulation RNG; history-dependent measurements belong to analysis observers. `Setup::create_geometry()` constructs the immutable geometry separately. A simulation can receive that shared reference explicitly, or construct its own when none is provided.

The concrete simulation exposes its microstate directly through `microstate()`. Typed observers use this interface without an intermediate microstate-access capability.

~~~cpp
#include "kmc/simulation.h"

// Given a configured concrete KMC simulation:
auto const& crystal = sim.microstate();
auto const& seed = sim.rng().seed();
auto accepted_steps = sim.step();
auto runtime = sim.run_duration();
auto physical_time = sim.time();
~~~

Physical time describes stochastic evolution under the KMC scheduler; computational runtime measures execution on the computer. The read-only public state interface helps keep lattice occupancy, cached rates and random-number consumption consistent.

**Explore:** [base state](base.h) · [setup](setup.h) · [simulation types](types.h) · [KMC](../kmc/README.md).

## Shared execution and analysis

The common `Base::run()` function manages the analysis session, pause/resume, stopping criteria and computational timing. It uses C++23 explicit-object static dispatch to call the concrete algorithm's `iterate(plan)` function. The `prepare_iteration(plan)` hook binds algorithm-specific run-local state and returns the iteration callable. Algorithms without run-local state inherit a default that calls `iterate(plan)`.

`simulation::AnalysisPlan<Simulation_>` owns heterogeneous observers through `simulation::Observer<Simulation_>`. All callbacks receive the concrete simulation type, without a separate dispatch table. Snapshot scheduling uses the algorithm's `sampling_step()`: accepted steps for KMC, attempted moves for Metropolis. The resolution fields refer to this sampling coordinate. The observer owns metadata, snapshot scheduling and snapshot numbering. The plan alone owns the optional snapshot consumer. Snapshot observation defaults to enabled; stopping checks are opt-in. The plan calls `initialize`, `snapshot` and `finalize` directly. All observers initialize before initial snapshots; snapshot subscribers capture the initial and terminal sampling coordinates once each. Finalization always sees the terminal simulation state, including a rejection-only tail. Algorithm-specific event subscriptions are prepared by the concrete algorithm before execution. KMC retains accepted-selection, rejected-selection and processed observer lists only for the duration of a run; the generic analysis plan owns no algorithm-specific dispatch state. Generic stopping criteria ([limit.h](limits.h)) include `simulation::limit::Steps`, `simulation::limit::Attempts`, `simulation::limit::Rejections`, `simulation::limit::Runtime` and `simulation::limit::TimedSampling`.

The simulation tracks consecutive rejections in addition to accepted steps and total attempts. `simulation::limit::Rejections` stops after a session-relative consecutive rejection streak: a new plan excludes earlier attempts, while pausing and resuming preserves the streak.

Physical time and event-specific measurements remain algorithm-specific. Rejection-sensitive equilibrium averages must account for all attempted moves. Metropolis observers use attempted moves, including repeated configurations after rejection. For statistical averages, use regularly spaced samples after equilibration; the initial and forced terminal snapshots need not lie on that production sampling grid.

Register a reusable observer template without repeating the simulation type:

~~~cpp
simulation::AnalysisPlan<Simulation_> plan;
auto& limit = plan.add<simulation::limit::Steps>().set_limit(1000);
auto& same_limit = plan.get<simulation::limit::Steps>();
~~~

Stopping observers use the fluent `set_limit()` setter. Unconfigured limits default to the maximum representable value. The explicitly instantiated form `plan.add<simulation::limit::Steps<Simulation_>>().set_limit(1000)` is also available. Concrete study-specific observers use the same registration interface. An observer instantiated for a different simulation type is rejected at compile time.

The reusable [`simulation::Performance`](performance.h) observer writes computational runtime and performance per sampling step (accepted event for KMC, attempt for Metropolis). For a single timing interval without periodic snapshots or file output, register `simulation::limit::TimedSampling` with the start and limit expressed as absolute sampling coordinates:

~~~cpp
auto& timing = plan.add<simulation::limit::TimedSampling>().set_limit(100'000).set_start(20'000);
sim.run(plan);
auto duration_per_step = timing.time_per_step();
~~~

The simulation stops at the last coordinate. Timing excludes execution before the first coordinate, preserves the analysis session across pauses, and returns an optional duration per sampling step, populated only when the interval completes.

## Scientific observables

An observer may override `describe(Observables&)` to expose its completed measurement as named scalars, historical series, profiles or distributions. This is a value-owned scientific contract without graphics-library types. `simulation::Observables` is the measurement container; the supporting plot, curve and coordinate types are in `simulation::observable` ([observable.h](observable.h)). The plan can install a snapshot consumer before execution; it runs after each observer's own snapshot and receives the exact simulation coordinates. When no consumer is attached, scientific descriptions are not evaluated. File output and measurement scheduling are unchanged.

~~~cpp
void describe(simulation::Observables& out) const override
{
    out.series("Surface sites", "", static_cast<double>(sites_));
}
~~~

The viewer attaches a consumer and maintains plotting history independently. See [scientific visualization](../viewer/README.md).

## Design principles

- **Reproducibility:** explicit seed representation and documented random-number transformations.
- **Isolation:** each simulation owns its random state and physical microstate; immutable geometry may be shared.
- **Reusable sampling:** chemical and geometric distributions share a common numerical foundation.
- **Consistent initialization:** random filling is part of the seeded simulation.
- **Separation of concerns:** computational timing and state ownership are independent of the event-selection algorithm.

For bitwise reproduction, retain the seed, source revision, model, geometry, initialization procedure and build environment. The RNG is designed for scientific simulation.

## Further documentation

- [RNG tests](../../tests/simulation/rng.cpp).
- [Batch](../batch/README.md) — reproducible ensembles and seed hierarchies.
- [KMC](../kmc/README.md) — event selection and physical time.
- [Metropolis](../metropolis/README.md) — equilibrium sampling.

Runtime limits check every attempt by default. Use `set_poll_interval(n)` to check only after every `n` attempts during a run. The first check of every run invocation (including resumption) is immediate, and explicit `stop_requested()` queries always evaluate the actual stopping predicates. Polling permits runtime overshoot between checks; long individual transitions or snapshots can increase that overshoot.
