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
| `--postprocess [PATH]` | Run only the selected campaign's custom postprocessor; without a path, find the latest successfully completed matching run. |
| `--results-dir PATH` | Default output is `./results`. Explicit relative paths resolve under `HOME`. Absolute paths work independently of `HOME`. |
| `--version` | Print embedded build provenance. |
| `--help`, `-h` | Show available options. |

## Repeat postprocessing

After a completed simulation campaign, rerun its campaign-specific reduction without allocating lattices or launching simulations:

~~~sh
kinetalis_batch dealloying.pore-growth --postprocess
kinetalis_batch dealloying.pore-growth --postprocess --results-dir /scratch/results
~~~

By default, the application searches the results root (`./results` or `--results-dir`) for the directory named by the selected campaign, including the runner's numbered repetitions (for example, `pore growth (scan) (2)`). It selects the successfully completed matching run with the most recently updated `campaign.txt` and prints its chosen path. Incomplete and failed runs are skipped.

To select an older or renamed directory explicitly, supply its path:

~~~sh
kinetalis_batch dealloying.pore-growth --postprocess "/path/to/pore growth (scan)"
~~~

The explicit directory must contain `campaign.txt`, `setups/` and the individual sample outputs; relative paths resolve from the current working directory. Postprocessing reruns the custom callback only and replaces its derived outputs, not the underlying simulation histories.

## Start with a small campaign

`kinetalis_batch dealloying.cavity --concurrency 1` runs two potentials sequentially with a limit of 10 million attempts each. Research IDs can launch very large scans. In particular, `dealloying.validation` currently uses 2 at.% Au and a nominal width of 203.5 nm. Check memory per worker before choosing concurrency.

## Results and deployment

Each run creates a unique campaign directory. The six introductory campaigns use fixed seeds by default. Use `--seed random` for independent repetitions. To [reproduce a sample in the viewer](../viewer/README.md#reproduce-a-batch-sample), use the campaign seed from `campaign.txt` and the setup and replicate numbers from `samples.csv`. Campaign metadata records the software build, setup descriptions, sample seeds and measurement protocol; individual results remain available alongside aggregated data. A failed sample prevents automatic postprocessing and causes the application to return a failure exit code.

For HPC execution, select a suitable Release build and match concurrency to the allocated CPU cores **and** available memory. Each worker owns a complete simulation. The runner executes independent samples concurrently using threads within one process. Submit the executable through the HPC scheduler for cluster execution. The repository also provides a site-specific `tuhh-hpc-batch-release` preset. It enables GCC `-O3 -DNDEBUG -march=x86-64-v3` and CMake interprocedural optimization (LTO). The explicit architecture target avoids generating instructions specific to the compilation host that may be unsupported on older compute nodes. Execution requires x86-64-v3-compatible processors.

~~~sh
cmake --preset tuhh-hpc-batch-release
cmake --build --preset build-tuhh-hpc-batch-release --parallel 8
~~~

### Submit a specific campaign from Visual Studio

The `submit_batch` CMake target is available when `sbatch` is found on the remote host. It builds the batch executable and submits the selected campaign using the existing [Slurm script](../../cmake/slurm_batch.sh). Select the campaign through the `KINETALIS_SLURM_CAMPAIGN` cache variable; an empty value prevents submission. Optionally set `KINETALIS_SLURM_WALLTIME` to override the job walltime in the script (this is independent of the per-simulation runtime limit).

For an existing Visual Studio remote connection to TUHH, create or extend your local, Git-ignored `CMakeUserPresets.json`:

~~~json
{
  "version": 6,
  "configurePresets": [
    {
      "name": "tuhh-pore-growth-pilot",
      "displayName": "TUHH HPC | Pore growth pilot",
      "inherits": "tuhh-hpc-batch-release",
      "cacheVariables": {
        "KINETALIS_SLURM_CAMPAIGN": "dealloying.pore-growth-pilot",
        "KINETALIS_SLURM_WALLTIME": "02:30:00"
      }
    }
  ],
  "buildPresets": [
    {
      "name": "submit-tuhh-pore-growth-pilot",
      "displayName": "Submit pore growth pilot",
      "configurePreset": "tuhh-pore-growth-pilot",
      "targets": ["submit_batch"]
    }
  ]
}
~~~

Select the existing remote host and the new configure preset, then explicitly build the `submit_batch` target from CMake Targets View (or select the submit build preset and build). Do not use the submission target for ordinary compilation: building it launches a new job each time. The Slurm job writes logs under `$HOME/slurm` and campaign results under `$WORK/kinetalis/`. The pilot's 84 samples and default 28 CPUs require up to three 30-minute waves plus initialization and postprocessing; adjust job resources as needed. To select another campaign change the cache variable to an exact catalogue ID.

### Recover completed campaign results from Visual Studio

Use the separate `submit_postprocess` target with the same campaign ID as for simulation, for example:

~~~json
"cacheVariables": {
  "KINETALIS_SLURM_CAMPAIGN": "dealloying.pore-growth"
}
~~~

The job automatically selects the latest successfully completed matching campaign under `$WORK/kinetalis/`; no separate directory setting is needed. To process a particular older run, use the explicit-path batch command or pass its directory as the third argument of the Slurm script. Reconfigure Visual Studio and explicitly build **submit_postprocess**, not **submit_batch**. The target rebuilds the executable and submits a single-CPU, 8 GB Slurm job that runs only the custom postprocessor. The log job name is `kinetalis-postprocess`; the original simulation data are retained. The job walltime uses the same optional cache setting, defaulting to 2.5 hours for postprocessing.

The equivalent command on the cluster for running a new campaign, with no user preset, is:

~~~sh
cmake --preset tuhh-hpc-batch-release \
  -DKINETALIS_SLURM_CAMPAIGN=dealloying.pore-growth-pilot \
  -DKINETALIS_SLURM_WALLTIME=02:30:00
cmake --build build/tuhh-hpc-batch-release --target submit_batch
~~~

The `tuhh-hpc-benchmark-release` preset uses the same compiler and LTO as the HPC batch release, but targets the build host with `-march=native`. This allows fully optimized benchmarks on the compilation server. Build and execute on the same host, or on CPUs with compatible instruction sets; do not submit the native benchmark binary to arbitrary compute nodes.

~~~sh
cmake --preset tuhh-hpc-benchmark-release
cmake --build --preset build-tuhh-hpc-benchmark-release --parallel 8
~~~

Run the benchmark on the compilation server for stable local comparisons, or build and run on an allocated compute node for representative HPC measurements. No fast-math flags are enabled.

**Further documentation:** [batch features and data layout](../../source/batch/README.md) · [statistical semantics](../../source/batch/README.md#5-statistical-aggregation-of-replicates) · [output observers](../../source/kmc/observers/README.md) · [simulation and seeds](../../source/simulation/README.md).
