# Benchmark application

`kinetalis_benchmark` measures single-threaded simulation performance across physical models, without graphical rendering or disk output.

See the [reference benchmark results](RESULTS.md).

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

Each setup runs in two modes:

- **Minimal:** simulation with a fixed stopping condition, without scientific observers.
- **Analysis:** the study's statistics plan, including event subscriptions, snapshot calculations and observable construction, without plot-history storage, rendering or file output. Output-only calculations may be skipped.

Each mode has a separate 1,000-sampling-step warm-up and three measured runs. All runs start from the same seed (1..8); the warm-up state is discarded and the execution order of the modes alternates. The benchmark checks the site count, accepted and attempted transitions, and final simulation time where applicable, for consistency across runs and modes.

## Output

The header records software and build provenance, runtime hardware and sampling limits. Source revision and dirty status are reported when Git metadata is available. Startup and maximum clock frequencies are OS-reported values rather than measured frequencies under benchmark load. Cache capacities are host-wide totals, counting each shared cache once.

| Metric | Definition |
|---|---|
| ns/step | Mean ± sample standard deviation of execution time per accepted KMC step or Metropolis attempt, including in-loop scientific analysis. Geometry construction, initialization and callbacks outside the timed loop are excluded. |
| Reject (%) | Fraction of attempted transitions rejected, in percent. |
| RSS (B/site) | Largest sampled resident process memory across repetitions divided by the lattice site count, measured after execution while the simulation is alive. |

RSS includes executable and library pages, geometry, simulation state, observers, allocator overhead and retained allocations from earlier cases. Small lattices therefore have large apparent per-site costs, and differences between sessions do not necessarily indicate model-specific memory regressions.

Compare the same workload, hardware, compiler configuration and execution environment. Viewer timings are not directly comparable because they include synchronization and rendering.
