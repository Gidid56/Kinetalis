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
