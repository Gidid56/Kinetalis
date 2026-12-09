# Roadmap to 1.0

Version 0.7.0 establishes the current architectural and scientific foundation. Prioritize productive research use and verification before undertaking the next major refactoring. The roadmap is ordered by development goals, not fixed release dates.

## 0.7.x — Research use and verification

- [ ] Use the current framework for production research; correct bugs and document limitations as they arise.
- [ ] Establish time and memory baselines for representative Ag–Au workloads.
- [ ] Add end-to-end regression cases and strengthen numerical and physical validation.
- [ ] Implement a simple reference calculation that recomputes all event rates, to verify local rate updates, event eligibility, rate sums and class populations.
- [ ] Check documentation examples, links and optional application builds.

## 0.8 — Architectural generalization

- [ ] **Separate lattice geometry from physical state.** Keep positions, basis-site information, connectivity and periodicity in the lattice. Move chemical occupancy and chemical initialization into model-defined state and setup components.
- [ ] **Separate physical descriptors from scheduler bookkeeping.** Let the simulation own mutable state and caches, with model-defined coordination, species-specific neighbor counts and optional history tracking. Keep eligibility, update flags and rate management in the KMC engine.
- [ ] Remove global active-element definitions, FCC-specific coordination limits and other dealloying-specific assumptions from the core. Allow different model configurations to coexist in one executable.
- [ ] Replace the fixed physical event vocabulary with model-defined process identities and explicit state changes. Review event locations and local rate invalidation contracts, distinguishing affected states from rate dependencies.
- [ ] Adapt initialization, observers, output and viewer/replay interfaces to the separated state representation. Verify correct restoration of live simulation state after replay.
- [ ] Verify geometry sharing across setups and independent replicates, setup-major dispatch, and unchanged seed assignments and trajectories.
- [ ] Preserve efficient static dispatch and local updates. Verify existing dealloying behavior and compare performance and memory use against the 0.7 baseline.

**Goal:** A geometry-focused lattice library and a physically generic KMC engine, with dealloying-specific configuration owned by the study.

## 0.9 — New physical systems and independent validation

- [ ] Implement a minimal lattice-gas model with known equilibrium or kinetic reference results.
- [ ] Extend chemical species and occupation representations to molecules and adsorbates (e.g. CO, O₂, O), including distinct adsorption sites and multi-site occupations where required.
- [ ] Generalize elementary reactions as needed for adsorption, desorption, dissociative adsorption, surface reactions and molecular diffusion. Review event size and dependency footprints using concrete models rather than speculative abstractions.
- [ ] Implement and validate a published kmos example, preferably ZGB CO oxidation, matching the reaction protocol, topology and physical parameters. Consider RuO₂(110) CO oxidation as a second, more demanding example.
- [ ] Reproduce representative published observables and statistical behavior; exact random trajectories need not match between independent engines.
- [ ] Benchmark matched workloads against kmos on the same hardware. Record time per accepted event, rejection fractions, lattice size, memory use and local update costs. Include different event densities and descriptor complexities; evaluate alternative event storage only if measurements justify it.
- [ ] Document the new studies, add regression tests and integrate representative workloads into the benchmark application.

**Goal:** Demonstrate generality beyond dealloying and establish independent evidence of numerical correctness and physical validity.

## 1.0 — Stabilization and release maturity

- [ ] Consolidate and document the principal public APIs and model-extension contracts.
- [ ] Complete representative end-to-end, reference-scheduler and statistical validation tests.
- [ ] Calibrate local numerical tolerances against independent geometric reference solutions. Measure normalized errors for coordinate transformations, rectangularity, neighbor topology, plane grouping and monolayer selection across representative scales, orientations, aspect ratios and builds; validate curved boundaries and GTC geometry separately. Add numerical diagnostics to the benchmark application and retain targeted regression tests.
- [ ] Characterize performance and memory consumption across the supported models and parallel workloads.
- [ ] Verify supported Windows and Linux builds, optional applications, viewer replay and reproducibility metadata.
- [ ] Verify documentation examples and ensure research workflows have clear configuration and validation instructions.
- [ ] Resolve known correctness and reliability issues before stabilizing the interfaces.

**Goal:** A stable, documented and validated research framework, rather than another major expansion of scope.

## Ongoing and deferred development

- Maintain and extend the mathematics, physics and chemistry libraries as scientific needs arise.
- Improve lattice geometry, state storage and execution efficiency based on measured workloads.
- Evaluate further geometry-pool optimizations and checkpoint/restart support if production workloads justify them.
- Consider additional catalysis systems (e.g. PdO with lateral interactions) after the initial non-dealloying models are established.

Avoid adding generality without a concrete use case. Preserve scientific reproducibility through tagged revisions and explicit model, seed and build provenance.
