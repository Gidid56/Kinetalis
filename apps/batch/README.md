# Batch application

**Execute reproducible simulation campaigns on workstations and HPC systems.**

The batch executable runs a selected scientific campaign using a configurable number of concurrent simulations. The [batch library](../../source/batch/README.md) handles seed assignment, worker scheduling, results organization, statistical aggregation and optional postprocessing.

## Build and run

On Windows, select **Windows | Batch | Release** in Visual Studio, or run from an MSVC Developer PowerShell:

~~~powershell
cmake --preset windows-batch-release
cmake --build --preset build-windows-batch-release
.\build\windows-batch-release\Release\bin\kinetalis_batch.exe --help
~~~

Windows Release presets (batch, benchmark and viewer) enable MSVC `/O2 /Ob3 /DNDEBUG /arch:AVX2` and CMake interprocedural optimization (LTO). Release binaries require an AVX2-capable processor. Debug configurations retain their normal settings.

On Linux with GCC 14:

~~~sh
cmake --preset ubuntu-batch-release
cmake --build --preset build-ubuntu-batch-release --parallel
./build/ubuntu-batch-release/Release/bin/kinetalis_batch --help
~~~

See the [root build instructions](../../README.md#get-started) for prerequisites and alternative compiler configurations.

## Select a campaign

Select a scientific workload by passing a campaign factory to the runner in the [entry point](main.cpp):

~~~cpp
batch::Runner runner{
    options.results_directory,
    options.concurrency_count
};

const auto successful = runner.run<dealloying::Simulation>(
    dealloying::projects::mechanism::critical_potential_vs_composition);
~~~

The model and campaign are selected in C++. Rebuild the executable after configuring the entry point.

| Example campaign | Scientific purpose |
| --- | --- |
| `critical_potential_validation` | Reduced transition scan at 10 at.% Au, eight replicates and a one-minute per-simulation limit. |
| `pore_growth` | Investigate pore growth kinetics. |
| `pore_morphology` | Record morphological evolution. |
| `subcritical_passivation` | Investigate passivation below the critical potential. |
| `critical_potential_vs_composition` | Examine the composition dependence of the critical potential. |
| `critical_potential_vs_temperature` | Examine the temperature dependence of the critical potential. |

See the [mechanism campaign catalogue](../../studies/dealloying/projects/mechanism/campaigns.h) and [project documentation](../../studies/dealloying/projects/mechanism/README.md).

## Command-line options

With the executable available in the current directory or on the command path:

~~~sh
kinetalis_batch --concurrency 8
kinetalis_batch --concurrency 4 --results-dir /scratch/results
kinetalis_batch --version
~~~

| Option | Meaning |
| --- | --- |
| `--concurrency N` | Maximum concurrent simulations; positive integer, default 16. |
| `--results-dir PATH` | Output directory; default `results/` relative to the working directory. |
| `--version` | Print embedded build provenance without running the campaign. |
| `--help`, `-h` | Show available options. |

Set `HOME` when supplying `--results-dir`. Explicit relative paths are resolved under `HOME`; absolute paths identify their destination directly. See [options.h](options.h).

## Start with a small campaign

Research campaigns can contain many long-running simulations. For a smoke test, replace the factory passed to `runner.run<dealloying::Simulation>()` with a small, bounded workload. Include `dealloying/setups/setups.h`, `dealloying/analysis/plans.h` and `simulation/limit.h`:

~~~cpp
using namespace physics::unit::literals;

const auto successful = runner.run<dealloying::Simulation>([] {
    return dealloying::Campaign{
        .parameters = {
            .name = "smoke-test",
            .replicate_count = 2,
        },
        .setups = {
            dealloying::setups::internal_cavity(0.10, 0.85_V, 300_K, 5_nm)
        },
        .analysis_plan = [](std::filesystem::path const& path) {
            auto plan = dealloying::analysis::plans::basic(path);
            plan.add<simulation::limit::Steps>().set_limit(1000);
            return plan;
        }
    };
});
~~~

This runs two independently seeded samples, each capped at 1,000 accepted steps. Event exhaustion can terminate a sample earlier.

## Results and deployment

Each run creates a unique campaign directory. Campaign metadata records the software build, setup descriptions, sample seeds and measurement protocol; individual results remain available alongside aggregated data. A failed sample prevents automatic postprocessing and causes the application to return a failure exit code.

For HPC execution, select a suitable Release build and match concurrency to the allocated CPU cores **and** available memory. Each worker owns a complete simulation. The runner executes independent samples concurrently using threads within one process. Submit the executable through the HPC scheduler for cluster execution. The repository also provides a site-specific `tuhh-hpc-batch-release` preset. It enables GCC `-O3 -DNDEBUG -march=x86-64-v3` and CMake interprocedural optimization (LTO). The explicit architecture target avoids generating instructions specific to the compilation host that may be unsupported on older compute nodes. Execution requires x86-64-v3-compatible processors.

~~~sh
cmake --preset tuhh-hpc-batch-release
cmake --build --preset build-tuhh-hpc-batch-release --parallel 8
~~~

The `tuhh-hpc-benchmark-release` preset uses the same compiler and LTO as the HPC batch release, but targets the build host with `-march=native`. This allows fully optimized benchmarks on the compilation server. Build and execute on the same host, or on CPUs with compatible instruction sets; do not submit the native benchmark binary to arbitrary compute nodes.

~~~sh
cmake --preset tuhh-hpc-benchmark-release
cmake --build --preset build-tuhh-hpc-benchmark-release --parallel 8
~~~

Run the benchmark on the compilation server for stable local comparisons, or build and run on an allocated compute node for representative HPC measurements. No fast-math flags are enabled.

**Further documentation:** [batch features and data layout](../../source/batch/README.md) · [statistical semantics](../../source/batch/README.md#5-statistical-aggregation-of-replicates) · [output observers](../../source/kmc/observers/README.md) · [simulation and seeds](../../source/simulation/README.md).
