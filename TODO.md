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
- [x] Construct topology from shared linear neighbor-offset stencils and compact per-site stencil identifiers, including oriented cubic supercells, multibasis cells, periodic wrapping and fractional open boundaries.
- [x] Retain Cartesian positions, basis indices and bond directions only when requested by the model, initializer, analysis plan or viewer; share immutable geometry across independent samples.
- [x] Simplify process composition, resolved-neighborhood execution and observer composition while preserving local updates and compact storage.
- [x] Record the final [reference benchmark](apps/benchmark/RESULTS.md) and consolidate release documentation and version metadata.
- [ ] Confirm release CI and tag v0.8.0 as a development milestone.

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
- [ ] Repeat the reference benchmark for v0.8.1 on the same TUHH `hpc3` hardware and matched workload/build settings; retain the embedded revision, dirty status and build provenance in the results.
- [ ] Audit study-specific geometry-data requirements and direct setup usage; extend independent topology checks for oriented cells, open and periodic boundaries, and stored bond directions.
- [ ] Verify production memory use and geometry sharing; audit index and offset limits, construction time and peak memory (target: four billion sites, four independent replicates).
- [ ] Calibrate numerical tolerances against independent geometric references, including coordinate transformations, topology, plane grouping, monolayers, curved boundaries and GTC geometry.
- [ ] Verify supported Windows and Linux builds, optional applications, documentation examples and research workflows; validate viewer rendering, picking, slicing, replay, synchronization and overhead.

- [ ] Archive the tagged v0.8.1 release on Zenodo; add the resulting software DOI to `CITATION.cff` and the README badge and citation section.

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
