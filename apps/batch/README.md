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

For HPC execution, select a suitable Release build and match concurrency to the allocated CPU cores **and** available memory. Each worker owns a complete simulation. The runner executes independent samples concurrently using threads within one process. Submit the executable through the HPC scheduler for cluster execution. The repository also provides a site-specific `tuhh-hpc-batch-release` preset. It enables GCC `-O3 -DNDEBUG -march=native` and CMake interprocedural optimization (LTO). Configure and build on a compute node representative of the intended execution hardware: native compilation targets the build host's CPU, not the CPU of a subsequent Slurm job. Use a portable baseline or an explicit compatible architecture for heterogeneous nodes.

~~~sh
cmake --preset tuhh-hpc-batch-release
cmake --build --preset build-tuhh-hpc-batch-release --parallel 8
~~~

For a controlled benchmark comparison, the two HPC benchmark presets use the same Release workload and compiler. The baseline uses `-O3 -DNDEBUG` without LTO; the optimized preset additionally enables native architecture targeting and LTO.

~~~sh
cmake --preset tuhh-hpc-benchmark-baseline
cmake --build --preset build-tuhh-hpc-benchmark-baseline --parallel 8

cmake --preset tuhh-hpc-benchmark-release
cmake --build --preset build-tuhh-hpc-benchmark-release --parallel 8
~~~

Run both executables on the same allocated compute node, using the same CPU allocation and alternating runs. No fast-math flags are enabled.

**Further documentation:** [batch features and data layout](../../source/batch/README.md) · [statistical semantics](../../source/batch/README.md#5-statistical-aggregation-of-replicates) · [output observers](../../source/kmc/observers/README.md) · [simulation and seeds](../../source/simulation/README.md).
