# Benchmark application

**Measure geometry construction, memory footprint and KMC performance under a reproducible workload.**

The standalone `kinetalis_benchmark` executable provides controlled computational performance measurements independently of unit tests, CTest, graphical rendering and production output. The executable uses the KMC and dealloying libraries directly.

## Build and run

Select **Windows | Benchmark | Release** in Visual Studio, or use an MSVC Developer PowerShell:

~~~powershell
cmake --preset windows-benchmark-release
cmake --build --preset build-windows-benchmark-release
.\build\windows-benchmark-release\Release\bin\kinetalis_benchmark.exe
~~~

To measure one box size in a fresh process (recommended for memory comparisons), pass its nominal side length in nm:

~~~powershell
.\build\windows-benchmark-release\Release\bin\kinetalis_benchmark.exe 20
~~~

The supported arguments are `5`, `10` and `20`. Without an argument, all three sizes run in ascending order in the same process.

The target is independently enabled by `KINETALIS_BUILD_BENCHMARK`. See the [root README](../../README.md) for custom CMake configurations. A Release build is essential for meaningful performance comparisons.

## Benchmark workload

The [benchmark entry point](main.cpp) defines a fixed-seed Ag–Au internal-cavity workload:

| Parameter | Value |
| --- | --- |
| Geometry | Periodic FCC boxes, nominal sides 5, 10 and 20 nm |
| Composition | 10 at.% Au |
| Model conditions | 300 K, 0.86 V |
| Warm-up | One 1,000-accepted-step run in the 5 nm box |
| Measured runs | Five per box size |
| Run length | 100,000 accepted KMC steps |
| Seed | Fixed 256-bit seed, identical for each run |
| Observers | Accepted-step stopping criterion |

Adjust the workload in `main.cpp` and rebuild:

~~~cpp
constexpr simulation::Step target_steps{ 100'000 };
constexpr simulation::Step warmup_steps{ 1'000 };
constexpr std::size_t measured_runs{ 5 };
constexpr std::array box_sides{ 5_nm, 10_nm, 20_nm };
constexpr bool retain_positions{ true };
constexpr bool retain_basis_indices{ true };
~~~

Both retention switches default to true. The initializer selects the center site when positions are retained and site zero for topology-only geometry. For paired comparisons, use the same initial vacancy index. Configure the benchmark in C++; its header reports both retention options and the site-rate cache setting. Successful runs reach the configured accepted-step limit.

## Interpret the measurements

| Reported metric | What it measures |
| --- | --- |
| Lattice construction | Geometry, sites and neighbor lists. |
| Process resident memory | Maximum OS-reported resident memory sampled after execution while each simulation is still alive, in MiB and B/site. |
| Process peak resident / peak so far | OS-reported lifetime peak resident memory, including temporary construction allocations. |
| KMC time/accepted step | Execution time divided by accepted steps, in nanoseconds. |

Timed runs follow the warm-up and use a preconstructed analysis plan. Timings are arithmetic mean ± sample standard deviation across repeated runs of the same seeded workload. Memory is measured by [utility::process::memory()](../../source/utility/process.h) using Windows working-set counters or Linux `/proc/self/status` (VmRSS and VmHWM). These are OS-reported resident-page estimates, not allocation totals. They include geometry, simulation state, executable and library pages, allocator overhead and any retained allocations. Bytes per site is total process memory divided by the site count, not incremental storage per site. Peak memory includes warm-up and all preceding runs in the process; when running all box sizes, the cumulative peak is reported only in MiB. Run one size per process for independent peak comparisons. OS residency and allocator behavior can affect measurements; compare on the same platform.

Execution time includes all event selections; the per-step metric uses accepted events as its denominator.

## Reproducible comparisons

Use a Release build and match hardware, compiler settings, initial microstate, physical parameters and random seeds across comparisons. Record the software revision and selected retention and rate-cache settings. Repeated runs quantify timing dispersion.

See [reference measurements](RESULTS.md) for an example dataset and its provenance.

**Further documentation:** [KMC scheduler](../../source/kmc/README.md) · [lattice construction](../../source/lattice/README.md) · [batch execution](../batch/README.md).
