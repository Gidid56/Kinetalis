# Benchmark application

**Measure computational performance across physical studies and analysis workloads, without graphical rendering.**

The standalone `kinetalis_benchmark` executable runs single-threaded simulations with fixed seeds and controlled stopping criteria. The reported timings measure simulation execution.

## Build and run

Select **Windows | Benchmark | Release** in Visual Studio, or use an MSVC Developer PowerShell:

~~~powershell
cmake --preset windows-benchmark-release
cmake --build --preset build-windows-benchmark-release
.\build\windows-benchmark-release\Release\bin\kinetalis_benchmark.exe
~~~

The executable runs every case sequentially, with both minimal and analysis profiles. It accepts no runtime options. To change the suite, edit `main.cpp` and rebuild. A Release build is essential for meaningful comparisons. The independent CMake option is `KINETALIS_BUILD_BENCHMARK`; the viewer is not required.

## Physical workloads

The benchmark uses existing study setup and analysis-plan factories. It does not duplicate physical models.

| Model | Setup | Sampling limit per run |
|---|---|---:|
| dealloying | Ag–Au internal cavity, 25³, 50³ and 100³ conventional FCC cells (62,500, 500,000 and 4,000,000 sites) | 100,000 accepted steps each |
| heisenberg | Classical chiral Heisenberg, 20 nm FCC | 1,000,000 attempts |
| zgb | 200 × 200 square lattice, CO fraction 0.45 | 100,000 accepted steps |
| ruo2 | RuO₂(110), 32 × 32 two-site cells | 100,000 accepted steps |
| pdo | PdO(101), 32 × 32 two-site cells | 100,000 accepted steps |

Dealloying uses 10 at.% Au, 300 K and 0.86 V. Magnetism uses the chiral energy parameters, 50 K and a 1 T field. The oxide cases retain their setup defaults. See the [catalysis study](../../studies/catalysis/README.md) for the parameter provenance and limitations of comparisons with kmos.

Each case/profile uses a separate 1,000-step (or attempt) warm-up and three measured runs. Each measured run reconstructs the original seeded simulation; the warm-up state is discarded. The execution order of the two profiles alternates between repetitions. The seed is identical in every run. The benchmark checks that repeated and paired runs agree on site count, accepted and attempted transitions, and final simulation time, when applicable. This is a consistency check, not a comparison of complete microstates.

## Diagnostic profiles

| Profile | Stopping criterion | Scientific observers | Observable construction | Disk output |
|---|---|---|---|---|
| minimal | Yes | No | No | No |
| analysis | Yes | Study statistics plan | Yes | No |

The minimal profile measures the simulation engine with the fixed stopping condition. The analysis profile measures normal event subscriptions, class counting where required, snapshot calculations and scientific observable construction. It does not retain or render plot histories. Observers receive an empty output path; calculations dedicated exclusively to file output may be skipped.

The dealloying statistics plan includes phases, event flux, surface, kinetic statistics and composition, in addition to basic diagnostics. The magnetism statistics plan tracks energy, acceptance and magnetization. The catalysis plans track coverage and process activity. Observer sampling resolutions are unchanged from the study plans. All profiles add exactly one fixed step or attempt limit, without additional physical stopping conditions.

## Reported metrics

The header identifies the executable's version, source revision and dirty status (when Git metadata is available), compiler, configuration, compiler flags and configured LTO status. It also reports the warm-up and sampling limits, runtime host, processor model, OS-reported mean startup clock frequency and maximum reported frequency, physical memory and aggregate L1/L2/L3 cache capacities. Clock frequencies are OS estimates or reported limits, not measurements of effective frequency under benchmark load. Cache totals count each shared cache once and include instruction and data caches. Hardware values describe the OS-visible host, not necessarily the process's CPU affinity or Slurm allocation. Missing hardware or Git metadata is reported as unknown; a remote source copy without a Git checkout cannot supply a revision.

Each setup has two rows (minimal and analysis) in one table, identified by model, algorithm and lattice site count. The sampling coordinate is an accepted KMC step or a Metropolis attempt.

- Time per sampling step in ns, arithmetic mean ± sample standard deviation over the measured runs. Timing uses `sim.run_duration()`, excluding geometry construction, initialization and callbacks outside the timed loop.
- Rejection fraction in percent. Repeated and paired runs have identical accepted and attempted counts; zero denotes no rejected proposals.
- Maximum sampled process resident memory (RSS) divided by the lattice site count, in bytes per site. RSS is sampled after execution while the simulation remains alive.

RSS includes executable and library pages, geometry, simulation, observers, allocator overhead and retained allocations from preceding runs. Consequently, bytes per site include fixed process overhead and can be large for small lattices. For independent memory comparisons, restrict the fixed suite in `main.cpp` and rebuild.

For controlled comparisons, match hardware, compiler, model parameters, initial microstates, seeds, step limits and diagnostics. Record the revision, build preset and compiler alongside the hardware header and result table. Viewer measurements additionally include synchronization and rendering contention and are not equivalent to the headless analysis profile.

See [benchmark reference measurements](RESULTS.md) for the fixed TUHH refactor and consolidation baseline and earlier historical Windows results.

## Geometry construction

Geometry data requirements are resolved before construction. All lattices use compact neighbor-offset stencils.
