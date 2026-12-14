# Applications

**Executable entry points for scientific studies, interactive exploration and performance measurements.**

Applications select and execute scientific workloads using the reusable Kinetalis libraries.

## Choose an application

| Executable | When to use it | CMake option |
| --- | --- | --- |
| [`kinetalis_batch`](batch/README.md) | Run parameter sweeps, independent replicates and automated analysis. | `KINETALIS_BUILD_BATCH` |
| [`kinetalis_viewer`](viewer/README.md) | Explore atomic configurations, observe live dynamics and replay individual events. | `KINETALIS_BUILD_VIEWER` |
| [`kinetalis_benchmark`](benchmark/README.md) | Measure computational performance under a controlled workload. | `KINETALIS_BUILD_BENCHMARK` |

Each executable has its own entry point and can be enabled independently through CMake. See the [root README](../README.md#get-started) for compiler requirements and build presets.

## Configure a scientific workload

The applications provide ready-to-use workloads from the [dealloying study](../studies/dealloying/). Select the desired setup, analysis plan or campaign in the corresponding `main.cpp`, then rebuild the executable.

The same physical model can be explored interactively with the viewer and subsequently used in a batch campaign. For computational performance comparisons, use the headless benchmark with identical seeded workloads in minimal and analysis modes.

## Benchmark results

The benchmark reports the runtime hardware and a compact table of sampling-step timings, rejection fractions and resident memory per site. It covers three dealloying lattice sizes, Heisenberg spin simulations and three catalysis models (ZGB, RuO₂ and PdO).

The [reference results](benchmark/RESULTS.md) contain the TUHH HPC benchmark suite, including both workload modes and all measured uncertainties. See the [benchmark guide](benchmark/README.md) for execution and measurement details.

## Where to extend the framework

- [Studies](../studies/) — physical processes, kinetic laws, geometry factories, scientific observables and research campaigns.
- [Core libraries](../source/) — reusable numerical infrastructure, simulation machinery, measurements and execution.
- [Applications](./) — executable entry points and user-facing controls.
