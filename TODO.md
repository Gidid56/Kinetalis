# Roadmap to 1.0

Prioritize productive research use, verification and measured performance improvements.
Versions before 1.0 are development milestones, not fixed release dates.

## 0.8.0 — Architecture and model expansion

- [x] Separate immutable lattice geometry, mutable physical microstates, simulation algorithms and model-specific physics; share geometry across independent samples.
- [x] Introduce compact event slots, model-defined processes and kinetic classes, optional site-rate caching and optional geometry data retention.
- [x] Separate shared simulation infrastructure, setup, analysis sessions, stopping criteria and batch execution from KMC; remove the output inheritance hierarchy.
- [x] Introduce generic viewer sessions, physical and scientific visualization, snapshot publication, state synchronization and bounded replay.
- [x] Implement spin microstates, classical magnetic Hamiltonians and Metropolis Monte Carlo, including attempt-based equilibrium sampling and spin visualization.
- [x] Implement molecular species, adsorption-site microstates and representative catalysis models (adsorption, lateral interactions, ZGB, RuO2 and PdO).
- [x] Implement implicit lattice geometry using precomputed linear neighbor-offset stencils derived from commensurate rectangular computational cells, including multibasis and oriented cubic supercells. Handle periodic wrapping and open boundaries; retain explicit construction as the fallback for unsupported geometries. Allow explicit selection of either representation for comparison, cache compact per-site stencil identifiers for fast neighbor access and compress retained explicit coordinates.
- [x] Provide static model and observer geometry-data declarations (positions and basis indices); combine them with the requirements of the selected analysis plan, initializer and viewer before geometry construction. Avoid constructing or retaining unnecessary per-site data; reconstruct positions and basis indices on demand where supported. Preserve shared immutable geometry with explicit per-setup sharing and validate required data availability.
- [ ] Complete geometry-data declarations for remaining study-specific models, observers and initializers; audit direct setup usage.
- [ ] Verify implicit and explicit geometry equivalence, including oriented cells, boundary coordination, periodic-image multiplicity and index limits. Benchmark construction time, peak memory and simulation throughput before selecting defaults.
- [ ] Complete focused code cleanup, documentation and release regression checks; tag v0.8.0 as a reproducible development milestone.

**Goal:** Demonstrate a common framework across physical microstates, models and simulation algorithms.

## 0.8.1 — API consolidation and physical verification

- [ ] Define public extension contracts and review interfaces across lattice, microstate, simulation, KMC, Metropolis, analysis, batch, viewer and foundational libraries.
- [ ] Generalize elementary reaction and Hamiltonian composition where concrete models justify it; keep implementation details replaceable.
- [ ] Resolve KMC classification scope at compile time for each process–kinetics combination, rather than globally for the kinetic model. Support mixed source- and location-classified processes in one model; select shared-key or independent slot records accordingly, and dispatch classification and partial invalidation consistently. Validate source-classification compatibility for packed transformations, preserve existing defaults and verify event rates, class populations, memory and throughput against the reference scheduler.
- [ ] Strengthen independent reference-scheduler checks for event eligibility, local updates, rate sums and class populations; verify replay, seed provenance and geometry sharing.
- [ ] Validate equilibrium spin sampling against analytical or exactly enumerated systems and add representative magnetic ensemble studies.
- [ ] Extend equilibrium analysis with reusable moments, distributions, autocorrelation, uncertainty and derived heat capacity and susceptibility after defining production sampling.
- [ ] Validate adsorption and catalysis against analytical or published reference results, including matched ZGB and oxide reaction protocols, topology and physical parameters.
- [ ] Benchmark matched workloads against kmos on the same hardware; record time per accepted event, rejection fractions, lattice size, memory use and local update costs.
- [ ] Compare KMC performance against tagged baselines; select measured throughput and memory-efficiency defaults while keeping geometry retention independent of computational storage policy.
- [ ] Verify production memory use and geometry sharing; audit index and offset limits and construction peaks (target: four billion sites, four independent replicates).
- [ ] Calibrate numerical tolerances against independent geometric references, including coordinate transformations, topology, plane grouping, monolayers, curved boundaries and GTC geometry.
- [ ] Verify supported Windows and Linux builds, optional applications, documentation examples and research workflows; validate viewer rendering, picking, slicing, replay, synchronization and overhead.

**Goal:** Establish evidence of numerical correctness, physical validity, computational performance and a stable public API.

## 1.0 — Release maturity

1.0 is a conceptual maturity target, not a separately scheduled development phase.
It may follow the 0.8 series directly if the framework demonstrates sufficient correctness,
reproducibility, performance, portability, usability, documentation and API stability.
Address remaining deficiencies as needed rather than planning additional versions in advance.

## Ongoing and deferred development

- Refactor the internal KMC scheduler (`simulation.h`, `simulation_impl.hpp`) for clarity and separation of responsibilities. Move model-independent implementation into compiled source files where practical; preserve behavior and measured performance.
- Maintain and extend mathematics, physics and chemistry libraries as scientific needs arise.
- Improve lattice geometry, state storage and execution efficiency based on measured workloads.
- Evaluate geometry-pool optimizations, seed hierarchy and checkpoint/restart support if production workloads justify them.
- Extend molecular occupations and reaction footprints only when supported by concrete physical models.

Avoid adding generality without a concrete use case. Preserve scientific reproducibility through tagged revisions and explicit model, seed and build provenance.
