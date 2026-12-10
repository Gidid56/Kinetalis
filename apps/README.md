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

The same physical model can be explored interactively with the viewer and subsequently used in a batch campaign. For computational performance comparisons, use the benchmark to isolate computational performance.

## Where to extend the framework

- [Studies](../studies/) — physical processes, kinetic laws, geometry factories, scientific observables and research campaigns.
- [Core libraries](../source/) — reusable numerical infrastructure, simulation machinery, measurements and execution.
- [Applications](./) — executable entry points and user-facing controls.
