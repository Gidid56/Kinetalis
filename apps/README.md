# Applications

Applications select concrete study configurations and invoke the reusable libraries. They are the entry points for choosing a simulation workload, not the location for new physical models.

| Executable | Purpose |
| --- | --- |
| [kinetalis_batch](batch/README.md) | Run parameter studies and independent replicates |
| [kinetalis_viewer](viewer/README.md) | Interactive simulation and static lattice visualization |
| [kinetalis_benchmark](benchmark/README.md) | Controlled performance measurements |

See the [root README](../README.md#get-started) for build presets. Each target is independently enabled by its CMake build option.
