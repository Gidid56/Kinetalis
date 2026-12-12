# Performance evaluation for 0.7.2

The tagged v0.7.1 implementation will serve as the reproducible baseline.
Compare each performance-sensitive choice independently before evaluating combined
configurations. The current benchmark executable is a starting point; the
following tests and instrumentation are planned, not implemented or measured.

## Implementation comparisons

| Component | Variants to compare | Main question |
| --- | --- | --- |
| Site-rate cache | Enabled / disabled | Cost of reconstructing rates versus an additional 8 B/site |
| Event-slot representation | Source-classified shared class key and location mask / independent slot keys, with identical source-classified kinetics | Cost of decoding masks and reconstructing class rates versus denser storage |
| Kinetic class key width | 8-bit / 32-bit where both can represent the same descriptor catalogue | Effect of compact records on memory traffic and update performance |
| Scheduler site flags | Separate packed bit vectors / byte flags (one byte per site containing both flags) | Bit access overhead versus memory footprint |
| Rate-tree leaf block size | 8, 16 (current), 32, 64 sites | Trade-off between tree storage, traversal, local block recomputation and site selection; repeat with cache enabled and disabled |
| Uniform-degree topology | Implicit offsets / explicit offsets for the same ordered neighbors | Address computation versus offset loads and memory traffic |
| Geometry site storage | Separate position/basis arrays and lazy views / previous owning-site representation | Construction cost, access locality and iteration overhead on position-dependent workloads |
| Optional geometry data | Retain both / omit positions / omit basis indices / omit both | Retained and peak memory; effects on construction and execution where data are not required |
| Shared immutable geometry | Shared / independent copies at matched concurrency where feasible | Aggregate memory, startup costs, throughput and NUMA locality |

Do not change physical classification to compare slot representations.
Use identical ordered neighbors and identical site identities wherever possible.
For position-retention comparisons, explicitly initialize the vacancy at the same
index in every variant rather than relying on the current conditional initializer.
A representation that changes floating-point summation order may change seeded
trajectories; check reference rates and statistical equivalence in that case.

## Workloads

- **Single replicate:** retain the existing 5, 10 and 20 nm Ag–Au workloads as
  reference cases (8,788 to 500,000 sites); extend to approximately 4 million and
  62.5 million sites (40.7 and 101.75 nm for a 0.407 nm FCC cell).
- **Event density:** compare early cavity growth with advanced porous morphology
  and late-stage/passivating configurations. Start from matched physical
  microstates; record active-event populations and rejection fractions. Use
  representative compositions and subcritical/supercritical potentials rather
  than relying on a single fixed-step trajectory.
- **Parallel production:** measure 1, 4, 14 and 28 concurrent replicates where
  memory permits, sharing a geometry; include the approximately 500-million-site
  workload with memory-efficient settings on the TUHH HPC cluster. Compare
  aggregate throughput, per-replicate slowdown and peak process/job memory;
  record CPU affinity and socket placement.
- **Scalability validation (0.7.1):** target four billion sites per replicate and
  four independent replicates after auditing index/offset limits, available
  memory and construction peaks. A short accepted-step run is sufficient to
  demonstrate construction, initialization and scheduling. This is a capacity
  test, not a routine throughput benchmark.

Use smaller and medium workloads for the initial one-factor comparisons.
Promote relevant configurations to large systems, event-density comparisons
and parallel tests rather than running the entire Cartesian product.

## Measurement and decision criteria

Record geometry construction, microstate and scheduler initialization separately;
then record steady-state KMC execution time per accepted step and per attempted
selection (including rejection fraction), process resident bytes/site and peak
process/job memory. Run independent workloads in fresh processes for peak comparisons. Where a difference needs explanation,
measure selection and rate-update costs separately outside the primary
throughput runs. Measure observer-free execution first and confirm selected
configurations with representative production analysis enabled.

Use the same hardware, Release build, compiler/options, physical parameters,
initial state and seeds within each comparison. Record the commit, configuration,
hardware, concurrency, affinity and workload; use warm-up and repeated runs
(at least five for routine comparisons) and report dispersion as well as means.
For comparisons against v0.7.0, control physical workloads and record any
unavoidable initialization or numerical differences rather than assuming
bitwise equivalence across architectural revisions.

Choose throughput-oriented defaults based on measured performance and a
memory-efficiency configuration based on total memory savings and acceptable
throughput costs. Verify combined configurations because individual effects
may interact. Keep explicit geometry retention independent of those policies:
discarding required spatial or basis information is not an equivalent
computational representation. Do not select final defaults or introduce
additional storage abstractions before the evidence warrants them.
