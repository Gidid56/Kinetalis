# Roadmap to 1.0

Prioritize productive research use, verification and measured performance improvements.
Versions before 1.0 are development milestones, not fixed release dates.

## 0.7.1 — Architectural consolidation

- [x] Separate immutable lattice geometry from mutable physical state and share geometry across independent samples.
- [x] Introduce model-defined processes, kinetic classification and microstate environments; separate physical descriptors from scheduler bookkeeping.
- [x] Adapt setup, analysis, output and viewer interfaces to the separated architecture.
- [x] Reduce retained memory through compact topology and site storage, compact event slots, optional site-rate caching and optional geometry data.
- [ ] Complete production validation and regression testing; resolve remaining correctness, numerical and build issues.
- [ ] Verify process memory use and geometry sharing on parallel production workloads, including the current critical-potential validation.
- [ ] Audit index and offset limits and construction peaks; demonstrate construction, initialization and KMC execution close to the 32-bit site-index limit (target: four billion sites, four independent replicates).
- [ ] Document the current implementation and tag v0.7.1 as a reproducible reference revision.

**Goal:** A verified architectural and scalability baseline. Current storage choices are provisional, not final performance defaults.

## 0.7.2 — Simulation infrastructure, performance and API stabilization

- [ ] Run the [comparative performance tests](apps/benchmark/PLAN.md) on the tagged baseline and candidate implementations. Measure individual changes before testing combined configurations.
- [ ] Select throughput-oriented defaults and a memory-efficiency configuration from the measurements; preserve independent control where useful. Keep geometry data retention separate from computational storage policy.
- [x] Separate shared simulation infrastructure from KMC-specific functionality, including setup, analysis sessions, typed observers, stopping criteria and batch execution. Remove the output inheritance hierarchy.
- [x] Implement the viewer's generic session, physical-visualization and scientific-visualization interfaces, independent snapshot publication, generic plots, state synchronization and bounded replay.
- [ ] Verify the new graphics application on supported hardware, including picking, rendering, overlays, controls, replay and performance.
- [x] Distinguish attempted and accepted moves for equilibrium sampling and preserve KMC accepted-step scheduling.
- [ ] Perform a final, focused API review across lattice, microstate, KMC, setup, analysis, output, batch, viewer and foundational libraries. Define public interfaces and model-extension contracts separately from replaceable implementation details.
- [ ] Strengthen end-to-end and independent reference-scheduler checks for event eligibility, local updates, rate sums and class populations; verify replay restoration, seed provenance and geometry sharing.
- [ ] Calibrate numerical tolerances against independent geometric references: coordinate transformations, topology, plane grouping, monolayer selection, curved boundaries and GTC geometry across representative scales, orientations and builds.
- [ ] Verify supported Windows and Linux builds, optional applications, documentation examples and research workflows.

**Goal:** Algorithm-independent simulation infrastructure, an intentionally stable public API and evidence-based computational defaults. Subsequent development should be primarily additive; internal optimization remains possible without changing public interfaces.

## 0.8.0 — Spin systems and Metropolis Monte Carlo

- [x] Implement spin microstates and the classical nearest-neighbor exchange model (Ising, XY and Heisenberg).
- [x] Implement the generic Metropolis engine using shared simulation, analysis, output and batch interfaces.
- [ ] Verify builds, sampling behavior and batch execution of the new algorithm.
- [x] Extend the viewer to render and inspect spin configurations and display magnetic observables.
- [ ] Validate spin rendering, picking, slicing and live synchronization on OpenGL hardware; measure rendering throughput and simulation overhead.
- [ ] Validate equilibrium sampling against analytical or exactly enumerated reference systems; include representative magnetic ensemble studies and regression tests.
- [ ] Extend equilibrium analysis with reusable statistics (moments, distributions, autocorrelation and uncertainty) and derived heat capacity and susceptibility, after defining production sampling.
- [ ] Document the new models and their use of the common framework.

**Goal:** Demonstrate extensibility across physical microstates and simulation algorithms.

## 0.8.1 and later — Molecular systems and independent KMC validation

- [ ] Implement a minimal lattice-gas model with known equilibrium or kinetic reference results.
- [ ] Extend chemical species and occupation representations to molecules and adsorbates (e.g. CO, O₂, O), including distinct adsorption sites and multi-site occupations where required.
- [ ] Generalize elementary reactions as needed for adsorption, desorption, dissociative adsorption, surface reactions and molecular diffusion. Review event size and dependency footprints using concrete models rather than speculative abstractions.
- [ ] Implement and validate a published kmos example, preferably ZGB CO oxidation, matching the reaction protocol, topology and physical parameters. Consider RuO₂(110) CO oxidation as a second, more demanding example.
- [ ] Reproduce representative published observables and statistical behavior; exact random trajectories need not match between independent engines.
- [ ] Benchmark matched workloads against kmos on the same hardware. Record time per accepted event, rejection fractions, lattice size, memory use and local update costs. Include different event densities and descriptor complexities; evaluate alternative event storage only if measurements justify it.
- [ ] Document the new studies, add regression tests and integrate representative workloads into the benchmark application.

**Goal:** Extend KMC to more complex physical systems and establish independent evidence of numerical correctness, physical validity and computational performance.

## 1.0 — Release maturity

1.0 is a conceptual maturity target, not a separately scheduled development phase.
It may follow the 0.8 series directly if the framework demonstrates sufficient correctness,
reproducibility, performance, portability, usability, documentation and API stability.
Address remaining deficiencies as needed rather than planning additional versions in advance.

## Ongoing and deferred development

- Refactor the internal KMC scheduler (`simulation.h`, `simulation_impl.hpp`) for clarity and separation of responsibilities. Review event selection, kinetic classification, local rate updates and scheduler state; move model-independent implementation into compiled source files where practical. Preserve the public simulation and study APIs, numerical behavior and measured performance.

- Maintain and extend mathematics, physics and chemistry libraries as scientific needs arise.
- Improve lattice geometry, state storage and execution efficiency based on measured workloads.
- Evaluate further geometry-pool optimizations and checkpoint/restart support if production workloads justify them.
- Consider additional catalysis systems (e.g. PdO with lateral interactions) after the initial non-dealloying models are established.

Avoid adding generality without a concrete use case. Preserve scientific reproducibility through tagged revisions and explicit model, seed and build provenance.
