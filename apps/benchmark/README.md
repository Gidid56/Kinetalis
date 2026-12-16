# Benchmark application

`kinetalis_benchmark` measures single-threaded simulation performance across physical models, without graphical rendering or disk output.

See the [frozen reference benchmark results](RESULTS.md). Retain the reference workloads, model configuration (including site-rate caching), seeds, sampling limits, timing interval and measurement definitions when assessing performance changes.

## Build and run

Select **Windows | Benchmark | Release** or **TUHH HPC | Benchmark | Release** in Visual Studio. On Windows, the equivalent commands are:

~~~powershell
cmake --preset windows-benchmark-release
cmake --build --preset build-windows-benchmark-release
.\build\windows-benchmark-release\Release\bin\kinetalis_benchmark.exe
~~~

On TUHH:

~~~sh
cmake --preset tuhh-hpc-benchmark-release
cmake --build --preset build-tuhh-hpc-benchmark-release
./build/tuhh-hpc-benchmark-release/Release/bin/kinetalis_benchmark
~~~

Use a Release build for performance comparisons. The independent CMake option is `KINETALIS_BUILD_BENCHMARK`; no viewer is required. The executable runs the complete suite and takes no runtime arguments. Modify `main.cpp` and rebuild to change the suite.

## Workloads

| Model | Setup | Sampling limit per run |
|---|---|---:|
| Dealloying | Ag–Au internal cavity, 25³, 50³ and 100³ conventional FCC cells | 100,000 accepted steps each |
| Heisenberg | Classical chiral Heisenberg, 20 nm FCC | 1,000,000 attempts |
| ZGB | 200 × 200 square lattice, CO fraction 0.45 | 100,000 accepted steps |
| RuO₂ | RuO₂(110), 32 × 32 two-site cells | 100,000 accepted steps |
| PdO | PdO(101), 32 × 32 two-site cells | 100,000 accepted steps |

Dealloying uses 10 at.% Au, 300 K and 0.86 V. Heisenberg uses 50 K, a 1 T field and the chiral energy parameters. The oxide cases use their setup defaults (see the [catalysis study](../../studies/catalysis/README.md)).

The benchmark distinguishes three modes:

- **Minimal:** performance policy, fixed stopping condition, without scientific observers.
- **Analysis:** performance policy, with the study's statistics plan, including event subscriptions, snapshot calculations and observable construction, without plot-history storage, rendering or file output. Output-only calculations may be skipped.
- **Memory:** memory policy, otherwise identical to minimal mode.

KMC runs all three modes. Metropolis omits memory mode because it currently has no policy-dependent optimization. Compare memory with minimal to isolate the policy effect, and analysis with minimal to isolate analysis overhead. The frozen results cover all applicable modes using compile-time simulation specializations for KMC policies. Build the benchmark with the study analysis plans configured for the performance policy; memory mode instantiates its own simulation type.

Each mode has three runs with identical initial seeds (1..8). The first 20% of sampling steps are excluded from timing; the remaining 80% are timed within the same simulation and analysis session. Execution order of the modes alternates. The benchmark checks the site count, accepted and attempted transitions, and final simulation time where applicable, for consistency across runs and modes.

## Output

Each row identifies the study, model (setup name followed by the algorithm in parentheses), mode, followed by lattice site count and performance metrics.

The header records the benchmark start timestamp (UTC, ISO 8601), software and build provenance, runtime hardware and sampling limits. Source revision and dirty status are reported when Git metadata is available. Startup and maximum clock frequencies are OS-reported values rather than measured frequencies under benchmark load. Cache capacities are host-wide totals, counting each shared cache once.

| Metric | Definition |
|---|---|
| ns/step | Mean ± sample standard deviation of execution time per accepted KMC step or Metropolis attempt over the final 80% of each run, including in-loop scientific analysis. Geometry construction, initialization and callbacks outside the timed loop are excluded. |
| Reject (%) | Fraction of attempted transitions rejected over the entire run, in percent. |
| RSS (B/site) | Largest sampled resident process memory across repetitions divided by the lattice site count, measured after execution while the simulation is alive. |

On Linux with glibc, the benchmark calls `malloc_trim(0)` immediately before sampling RSS, outside the timed interval. RSS includes executable and library pages, geometry, simulation state, observers, allocator overhead and any retained allocations that cannot be released. Other platforms retain the original measurement behavior. Small lattices therefore have large apparent per-site costs, and differences between sessions do not necessarily indicate model-specific memory regressions. The frozen reference uses allocator trimming.

Compare the same workload, hardware, compiler configuration and execution environment. Viewer timings are not directly comparable because they include synchronization and rendering.
