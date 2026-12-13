# Benchmark application

**Measure computational performance across physical studies and analysis workloads, without graphical rendering.**

The standalone `kinetalis_benchmark` executable runs single-threaded simulations with fixed seeds and controlled stopping criteria. Geometry construction, simulation initialization and execution are measured separately.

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

| Case | Setup | Sampling limit per run |
|---|---|---:|
| dealloying-5 | Ag–Au internal cavity, 5 nm | 100,000 accepted steps |
| dealloying-10 | Ag–Au internal cavity, 10 nm | 100,000 accepted steps |
| dealloying-20 | Ag–Au internal cavity, 20 nm | 100,000 accepted steps |
| heisenberg | Classical chiral Heisenberg, 20 nm FCC | 100,000 attempts |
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

- Geometry construction and simulation initialization, separately.
- Simulation runtime from `sim.run_duration()`, excluding run preparation, observer initialization, the initial snapshot and terminal callbacks outside the timed loop. In-loop event and snapshot observation remain included.
- Time per accepted KMC step (including rejected selections), or per Metropolis attempt.
- Time per attempted KMC event and transition throughput.
- Rejection fraction, accepted/attempted counters and final model time.
- Resident process memory and cumulative process lifetime peak.
- Analysis/minimal simulation-runtime ratio for each case.

Timings are arithmetic mean ± sample standard deviation. Resident memory is the largest OS-reported resident memory sampled after execution while the simulation remains alive, in MiB and bytes per lattice site. It includes executable and library pages, geometry, simulation, observers, allocator overhead and retained allocations. The lifetime peak includes all preceding warm-up and measured runs in the same process and is therefore reported only in MiB. For independent memory comparisons, restrict the fixed suite in `main.cpp` and rebuild.

For controlled comparisons, match hardware, compiler, model parameters, initial microstates, seeds, step limits and diagnostics. Record the build metadata printed by the executable. Viewer measurements additionally include synchronization and rendering contention and are not equivalent to the headless analysis profile.

See [historical reference measurements](RESULTS.md) for earlier dealloying results. They are not measurements of the current benchmark suite.

## Comparing lattice representations

Select the representation in the benchmark's setup specifications. The default follows `lattice::Specification`; forced implicit construction rejects unsupported geometries. Compare timings and memory for the same workload; different site orderings do not generally produce identical seeded trajectories across representations. Geometry data requirements are resolved before timing construction.
