# Benchmark application

**Measure geometry construction, memory footprint and KMC performance under a reproducible workload.**

The standalone `kinetalis_benchmark` executable provides controlled computational performance measurements independently of unit tests, CTest, graphical rendering and production output. It uses the same KMC and dealloying libraries as the other applications, without a third-party benchmarking framework.

## Build and run

Select **Windows | Benchmark | Release** in Visual Studio, or use an MSVC Developer PowerShell:

~~~powershell
cmake --preset windows-benchmark-release
cmake --build --preset build-windows-benchmark-release
.\build\windows-benchmark-release\Release\bin\kinetalis_benchmark.exe
~~~

The target is independently enabled by `KINETALIS_BUILD_BENCHMARK`. See the [root README](../../README.md) for custom CMake configurations. A Release build is essential for meaningful performance comparisons.

## Benchmark workload

The current [benchmark entry point](main.cpp) defines a fixed-seed Ag–Au internal-cavity workload:

| Parameter | Value |
| --- | --- |
| Geometry | Periodic FCC boxes, nominal sides 5, 10 and 20 nm |
| Composition | 10 at.% Au |
| Model conditions | 300 K, 0.86 V |
| Warm-up | One 1,000-accepted-step run in the 5 nm box |
| Measured runs | Five per box size |
| Run length | 100,000 accepted KMC steps |
| Seed | Fixed 256-bit seed, identical for each run |
| Observers | Step-limit criterion only; no snapshot writers |

Adjust the workload in `main.cpp` and rebuild:

~~~cpp
constexpr kmc::Step target_steps{ 100'000 };
constexpr kmc::Step warmup_steps{ 1'000 };
constexpr std::size_t measured_runs{ 5 };
constexpr std::array box_sides{ 5_nm, 10_nm, 20_nm };
constexpr bool retain_positions{ true };
constexpr bool retain_basis_indices{ true };
~~~

Both retention switches default to true. Disabling position retention moves the initial vacancy to site zero, so it changes the seeded workload. The switches are printed in the benchmark header. There are no runtime benchmark parameters. A run fails if it does not reach the requested accepted-step limit.

## Interpret the measurements

| Reported metric | What it measures |
| --- | --- |
| Lattice construction | Geometry, sites and neighbor lists. |
| Shared geometry memory | Retained geometry object, site positions, topology and unit-cell basis. |
| Simulation memory | Retained independent simulation storage, including microstate, event slots, optional site-rate cache, allocated rate tree, class catalogue and update buffers. |
| KMC time/accepted step | Execution time divided by accepted steps, in nanoseconds. |

The analysis plan is constructed outside the measured intervals. Warm-up measurements are excluded. Timings are arithmetic mean ± sample standard deviation across repeated runs of the same seeded workload. Memory is the largest retained footprint measured after execution across those runs, reported in MiB and bytes per lattice site. It uses object sizes and allocated container capacities (including allocated rate-tree branches), not process RSS or peak memory during construction. Shared geometry is excluded from independent simulation memory. Allocator metadata, shared-pointer control blocks, strings, observers and model-specific auxiliary allocations are excluded. The cache setting is printed in the benchmark header.

Rejected selections contribute to execution time, even though the reported per-step denominator counts accepted events only.

## Planned performance evaluation for 0.7.2

The tagged v0.7.1 implementation will serve as the reproducible baseline.
Compare each performance-sensitive choice independently before evaluating combined
configurations. The current benchmark executable is a starting point; the
following tests and instrumentation are planned, not implemented or measured.

### Implementation comparisons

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

### Workloads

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

### Measurement and decision criteria

Record geometry construction, microstate and scheduler initialization separately;
then record steady-state KMC execution time per accepted step and per attempted
selection (including rejection fraction), retained geometry and per-simulation
bytes/site, and peak process/job memory. Where a difference needs explanation,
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

## Reference measurements

Historical results supplied from a local **Windows | Benchmark | Release** run. The exact source revision was not recorded; these are reference measurements, not verified timings of the current code:

| Box side | Lattice sites | Lattice construction (s) | Total simulation initialization (s) | KMC execution (s) | KMC time/accepted step (ns) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 5 nm | 8,788 | 0.0066 ± 0.0003 | 0.0069 ± 0.0002 | 0.0874 ± 0.0006 | **874.4 ± 6.3** |
| 10 nm | 62,500 | 0.0435 ± 0.0008 | 0.0458 ± 0.0009 | 0.0878 ± 0.0008 | **878.1 ± 7.8** |
| 20 nm | 500,000 | 0.3356 ± 0.0013 | 0.3553 ± 0.0020 | 0.0900 ± 0.0006 | **900.2 ± 5.8** |

### Hardware

| Property | Reported microstate |
| --- | --- |
| Processor | 13th Gen Intel Core i7-13700KF |
| Base clock | 3.40 GHz |
| Cores / logical processors | 16 / 24 (one socket) |
| Cache | L1: 1.4 MB; L2: 24.0 MB; L3: 30.0 MB |
| Observed CPU speed | 5.31 GHz (Task Manager snapshot, not a fixed benchmark clock) |
| CPU utilization at snapshot | 5% |
| Virtualization | Enabled |

The processor's reported speed and utilization are snapshots rather than
controlled benchmark conditions. The exact MSVC compiler version, Windows
version, CPU affinity, and effective core frequency during the timed runs
were not recorded. The measurements are single-simulation,
single-thread execution, not a multi-core scaling benchmark.

## Interpretation and reproducibility

The measured cost rises from 874.4 to 900.2 ns per accepted step as the site
count increases from 8,788 to 500,000. This describes the **specific fixed-step
dealloying workload**, not an isolated complexity measurement of the event
selector: different lattice sizes may have different proportions of diffusion,
dissolution, and rejected events.

For meaningful comparisons between commits or implementations, use the same
hardware, compiler settings, fixed seed, and physical workload, and minimize
competing system activity. These are diagnostic measurements, not CI pass/fail
thresholds. See the [main README](../../README.md) for project context.


**Further documentation:** [KMC scheduler](../../source/kmc/README.md) · [lattice construction](../../source/lattice/README.md) · [batch execution](../batch/README.md).
