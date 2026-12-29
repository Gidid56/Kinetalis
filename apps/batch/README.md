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

Use an exact ID from the [shared catalogue](../../studies/campaigns/README.md). Running without arguments prints help. Discovery commands only inspect definitions and create no result files.

~~~sh
kinetalis_batch --list
kinetalis_batch --info magnetism.ising
kinetalis_batch magnetism.ising --concurrency 2
kinetalis_batch catalysis.zgb --results-dir /scratch/results
~~~

## Command-line options

| Option | Meaning |
| --- | --- |
| `--list` | List examples and research campaigns. |
| `--info ID` | Show algorithm, sample counts, numbered setups and analysis plan. |
| `--seed SEED` | Override the campaign seed with eight hyphen-separated 8-digit hexadecimal words, or use `random` for a new seed. |
| `--concurrency N` | Maximum concurrent simulations, positive integer, default 16. |
| `--results-dir PATH` | Default output is `./results`. Explicit relative paths resolve under `HOME`. Absolute paths work independently of `HOME`. |
| `--version` | Print embedded build provenance. |
| `--help`, `-h` | Show available options. |

## Start with a small campaign

`kinetalis_batch dealloying.cavity --concurrency 1` runs two potentials sequentially with a limit of 10 million attempts each. Research IDs can launch very large scans. In particular, `dealloying.validation` currently uses 2 at.% Au and a nominal width of 203.5 nm. Check memory per worker before choosing concurrency.

## Results and deployment

Each run creates a unique campaign directory. The six introductory campaigns use fixed seeds by default. Use `--seed random` for independent repetitions. To [reproduce a sample in the viewer](../viewer/README.md#reproduce-a-batch-sample), use the campaign seed from `campaign.txt` and the setup and replicate numbers from `samples.csv`. Campaign metadata records the software build, setup descriptions, sample seeds and measurement protocol; individual results remain available alongside aggregated data. A failed sample prevents automatic postprocessing and causes the application to return a failure exit code.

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
