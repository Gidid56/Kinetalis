# Kinetalis

**Kinetalis** is an extensible C++ framework for lattice-based kinetic Monte Carlo (KMC) simulations. Originally developed for electrochemical dealloying, it separates the general simulation machinery from the physical models and experimental questions of individual studies.

The framework is organized into three layers:

- **[Core (`source/`)](source/):** lattice geometry, stochastic event selection, rate management, simulation control, physical quantities, numerical utilities, data collection, and batch execution.
- **[Studies (`studies/`)](studies/):** system-specific elementary processes, kinetic rate laws, initial configurations, analysis plans, and simulation campaigns. New models can be composed from these building blocks without changing the KMC scheduler, provided they fit its event and lattice abstractions.
- **[Applications (`apps/`)](apps/):** entry points for running parameter studies (`kinetalis_batch`), interactively visualizing simulations (`kinetalis_viewer`), and measuring computational performance (`kinetalis_benchmark`).

The [dealloying study](studies/dealloying/) is the primary scientific application and a reference implementation for extending the framework. The core is not tied to a particular alloy or kinetic rate law and can be adapted to other lattice-based atomistic systems. The current event representation is designed around atomic occupancy changes involving one or two sites; more general reaction mechanisms may require extensions to these abstractions.

Kinetalis is implemented in modern C++ using C++26 compiler mode. For architectural details and guidance on implementing new models, see the [framework overview](#framework-overview). Long-term development plans are tracked in [TODO.md](TODO.md), and supporting data and assets are organized under [`resources/`](resources/README.md).

## Requirements

- A **compiler and standard library supporting C++26 mode** (MSVC Build Tools 14.52+ in Visual Studio 2026, or GCC 14+), including support for `<format>`, `<print>`, and ranges. Kinetalis uses the common supported subset, not full C++26 conformance. MSVC builds enable the experimental `/Zc:cmath` option and `/std:c++latest`; GCC builds use `-std=c++26`. The MSVC option also changes the runtime math implementation, so numerical reproducibility across toolchains or older builds is not guaranteed.
- **CMake 3.25+**, **Ninja**, and **Git**.
- No separately installed C++ libraries for the core or batch application.

The optional viewer needs an OpenGL-capable system and the repository's graphical Git submodules. Unit tests use the header-only Boost.UT library, expected at `external/boost/ut.hpp`. Static analysis with `clang-tidy` is optional; the Windows analysis preset enables it.

## Get started

Clone the repository:

~~~sh
git clone https://github.com/Gidid56/Kinetalis.git
cd Kinetalis
~~~

### Windows — Visual Studio 2026

In **Visual Studio Installer**, select **Desktop development with C++**. Check that the individual components include **MSVC x64/x86 build tools**, a **Windows SDK**, and **C++ CMake tools for Windows**. Also select **C++ Clang tools for Windows** if you intend to use the static-analysis-enabled debug presets.

Open the repository using **File → Open → Folder**, select the **`windows-batch-release`** CMake preset, and build the **`kinetalis_batch`** target. No Visual Studio solution file is needed.

Alternatively, from an **MSVC Developer PowerShell**:

~~~powershell
cmake --preset windows-batch-release
cmake --build --preset build-windows-batch-release
.\build\windows-batch-release\Release\bin\kinetalis_batch.exe --help
~~~

### Linux — GCC 14+

With GCC 14, CMake, Ninja, and Git installed, use the Linux preset:

~~~sh
cmake --preset ubuntu-batch-release
cmake --build --preset build-ubuntu-batch-release --parallel
./build/ubuntu-batch-release/Release/bin/kinetalis_batch --help
~~~

The preset expects GCC 14 at `/usr/bin/gcc-14` and `/usr/bin/g++-14`. For other compiler locations, use the [custom CMake configuration](#custom-cmake-configuration).

## Run a study

A **campaign** specifies the starting configurations, the number of independent replicates, the measurements to record, and any conditions for stopping the simulations.

Choose a campaign in [`apps/batch/main.cpp`](apps/batch/main.cpp). For example, change the campaign passed to `runner.run(...)` to:

~~~cpp
auto const successful = runner.run(dealloying::projects::mechanism::critical_potential_vs_composition);
~~~

Rebuild and run `kinetalis_batch`. The campaign is selected **at compile time**, not through a command-line option. To find the available studies, see [`studies/dealloying/projects/mechanism/campaigns.h`](studies/dealloying/projects/mechanism/campaigns.h).

| Example campaign | Purpose |
| --- | --- |
| `subcritical_passivation()` | Explore pore growth and passivation below the transition |
| `critical_potential_vs_composition()` | Estimate the critical potential as a function of composition |
| `critical_potential_vs_temperature()` | Study the temperature dependence of the critical potential |
| `pore_morphology()` | Record pore evolution for morphological analysis |

Use `--concurrency N` to run up to `N` independent samples simultaneously (default: 16), `--results-dir PATH` to select the output location (relative paths are resolved under `HOME`), or `--help` to see the options. Some predefined studies contain many simulations and are not intended as quick smoke tests.

### Results and reproducibility

Each campaign run creates a new directory under `results/` by default. Key files include:

| File | Contents |
| --- | --- |
| `campaign.txt` | Campaign seed and sample counts |
| `provenance.txt` | Software revision and build metadata |
| `setups.csv` | Simulation setup descriptions |
| `samples.csv` | Setup/replicate assignments and individual seeds |
| `observer_resolution.csv` | Snapshot schedules configured in the analysis plan |
| `observer_settings.txt` | Observer settings, including stopping and detection criteria |
| `setups/` | Per-sample model, lattice, seed, and measurement files |

The batch runner derives random seeds hierarchically for setups and replicates, independently of worker scheduling. For scientific reproducibility, retain the simulation output, the recorded seeds, the campaign definition, and the exact source revision. Prefer clean, committed builds for publication runs.

Build provenance is embedded in the executable and saved at campaign level and by the configuration observer. Use `kinetalis_batch --version` to inspect it. The metadata includes the software version, Git revision and dirty status (refreshed during batch builds when Git is available), compiler, build configuration, and selected compiler flags. Non-batch builds and builds outside a Git checkout may report unknown Git metadata. A dirty flag does not preserve uncommitted changes, and the metadata is not a complete reconstruction of the toolchain.

Identical seeds alone do not guarantee bitwise-identical trajectories across software revisions, toolchains, build options, or physical models. Use the original tagged revision and a matching build environment when reproducing published simulations.

The analysis-plan factories for the dealloying study are defined in [`studies/dealloying/analysis/plans.h`](studies/dealloying/analysis/plans.h), with additional project-specific plans under [`studies/dealloying/projects/`](studies/dealloying/projects/).

The built-in composition and surface-population observers use predefined column orders. With statically keyed kinetics (the default `LinearBondBreaking` model), kinetic-activity CSVs include the full class range from the outset, including zero-valued classes. Dynamically keyed kinetic models may produce run-dependent class columns; verify schema compatibility before aggregating such outputs.

The optional critical-potential fitting script, [`tools/fit_critical_potential.py`](tools/fit_critical_potential.py), runs separately from the C++ application and requires Python with NumPy, pandas, and `firthmodels`. Supply your own `regimes.csv` in the working directory when running it; the script writes `critical_potential_fits.csv` there. Analysis CSV and Excel files under `tools/` are local inputs or outputs and are not tracked in Git.

## Optional components

### Unit tests

The `kinetalis_tests` target uses **Boost.UT**, a header-only testing framework distinct from Boost.Test. Its header belongs at `external/boost/ut.hpp` in the repository; there is no separate Boost installation or Visual Studio Boost.Test adapter to configure.

On Windows, the `windows-tests-debug` preset builds tests without clang-tidy:

~~~powershell
cmake --preset windows-tests-debug
cmake --build --preset build-windows-tests-debug
ctest --preset test-windows-tests-debug
~~~

The `kinetalis_tests` target **builds eleven test executables** without running them: ten individual modules (`batch`, `chemistry`, `dealloying`, `kmc`, `lattice`, `math`, `output`, `physics`, `simulation`, and `utility`) and `test_all.exe`. In Visual Studio, select `test_all.exe` as the **Startup Item** and run it to execute every suite. The test sources are compiled once and shared between the module executables and `test_all.exe`.

~~~powershell
cmake --build build/windows-tests-debug --target test_all
.\build\windows-tests-debug\Debug\bin\test_all.exe
~~~

`ctest --preset test-windows-tests-debug` also runs all tests, reporting results separately for each of the ten modules.

For optional checks, select `windows-tests-analysis` (clang-tidy enabled) or
`windows-tests-no-pch` (precompiled headers disabled). Both have matching
`build-windows-*` and `test-windows-*` presets. If CMake cannot find clang-tidy,
install **C++ Clang tools for Windows**, or pass
`-DKINETALIS_CLANG_TIDY="C:/path/to/clang-tidy.exe"`.

On Linux, the GCC 14 test presets are:

~~~sh
cmake --preset ubuntu-tests-debug
cmake --build --preset build-ubuntu-tests-debug --parallel
ctest --preset test-ubuntu-tests-debug
~~~

To run a single module, pass a CTest filter, such as
`ctest --test-dir build/windows-tests-debug -R kmc --output-on-failure`.

GitHub Actions validates Debug tests and Release Batch builds on GCC 14 and
MSVC. The Batch `--help` smoke test does not run a simulation campaign.
The Linux test job also compiles standalone public headers with precompiled headers disabled. Viewer and benchmark builds are not currently covered by CI.

### Performance benchmarks

The standalone [`kinetalis_benchmark`](apps/benchmark/) executable measures lattice construction, total simulation initialization, and KMC execution separately. It is independent of CTest. On Windows, select **Windows | Benchmark | Release** or run:

~~~powershell
cmake --preset windows-benchmark-release
cmake --build --preset build-windows-benchmark-release
.\build\windows-benchmark-release\Release\bin\kinetalis_benchmark.exe
~~~

The default Ag–Au workload uses a fixed seed, 100,000 accepted steps per measured run, and five runs per box size. Timing includes rejected event selections but is reported per *accepted* step. For reference measurements, hardware details, limitations, and guidance on reproducing results, see [apps/benchmark/README.md](apps/benchmark/README.md). Historical timings should not be treated as a performance guarantee for the current revision.

### Interactive viewer

The viewer uses **Corrade, Magnum, Magnum Integration, SDL2, Dear ImGui, and ImPlot**. These are tracked as Git submodules and built from source when the viewer is enabled.

~~~powershell
git submodule update --init --recursive
cmake --preset windows-viewer-release
cmake --build --preset build-windows-viewer-release
~~~

Start the Windows executable from its output directory so that the fonts and shaders are found:

~~~powershell
Push-Location .\build\windows-viewer-release\Release\bin
.\kinetalis_viewer.exe
Pop-Location
~~~

The simulation shown is configured in [`apps/viewer/main.cpp`](apps/viewer/main.cpp). Use the same study setup and analysis-plan factories as the batch application.

## Tools

The [`tools/`](tools/) directory contains optional development and postprocessing tools.
They are not required for ordinary Kinetalis builds or simulations.

| Tool | Purpose |
| --- | --- |
| [`fit_critical_potential.py`](tools/fit_critical_potential.py) | Fit the porous/arrested outcome transition using Firth logistic regression; reads a local `regimes.csv` and writes `critical_potential_fits.csv`. Requires NumPy, pandas, and `firthmodels`. |
| [`generate_physics_literals`](tools/literals_generator.cpp) | CMake target that regenerates `source/physics/literals.generated.h`; invoke only when the literal definitions change. |
| [`setup_dependencies.ps1`](tools/setup_dependencies.ps1) | Windows helper for fetching viewer dependencies. For the repository's pinned versions, prefer `git submodule update --init --recursive`. |
| [`render_results.ps1`](tools/render_results.ps1) | Render simulation XYZ trajectories with OVITO using [`render_script_ovito.py`](tools/render_script_ovito.py) and the [`rendering.ovito`](tools/rendering.ovito) session. Requires an OVITO installation with the configured renderer. |
| [`make_movies.ps1`](tools/make_movies.ps1) | Assemble numbered PNG frames into MP4 movies using FFmpeg. |
| [`git_version_release.ps1`](tools/git_version_release.ps1) | Create a versioned release from the CMake project version; use on a clean `main` branch. |

If PowerShell prevents an inspected, trusted script from running because of its
execution policy, the restriction can be relaxed **for the current session only**:

~~~powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass
~~~

This is not required for normal CMake builds and does not change the machine-wide
policy. Review scripts before executing them.

## Framework overview

Module READMEs describe implementation contracts and scientific assumptions: [KMC](source/kmc/README.md), [lattice](source/lattice/README.md), [chemistry](source/chemistry/README.md), [physics](source/physics/README.md), [math](source/math/README.md), [simulation](source/simulation/README.md), [output](source/output/README.md), [batch](source/batch/README.md), [viewer](source/viewer/README.md), and [utilities](source/utility/README.md). Study-specific explanations are in [kinetics](studies/dealloying/kinetics/README.md), [GTC](studies/dealloying/kinetics/gtc/README.md), and [analysis](studies/dealloying/analysis/README.md). See also [tests](tests/README.md) and [tools](tools/README.md).

Kinetalis separates **which events can occur and how fast** from **how events are sampled, executed, and measured**. The KMC core is generic; the dealloying study provides concrete processes, a kinetic model, and simulation setups.

| Component | Responsibility |
| --- | --- |
| [`lattice`](source/lattice/) | Crystal geometry, sites, neighbor lists, periodic boundaries, and initial configurations |
| [`kmc::Process`](source/kmc/process.h) and [`kmc::Processes<Ts...>`](source/kmc/process.h) | Define possible changes to the lattice and the geometric slots associated with them |
| [`kmc::Kinetics`](source/kmc/kinetics.h) and [study-specific kinetics](studies/dealloying/kinetics/) | Construct event descriptors, map them to class keys, and cache physical rates and event types |
| [`kmc::Model<KineticsT, ProcessesT>`](source/kmc/model.h) | Compose a concrete kinetic model and a statically typed collection of event processes |
| [`kmc::Setup<ModelT>`](source/kmc/setup.h) | Hold the lattice generator, model configuration, and optional random seed |
| [`kmc::RejectionTreeSimulation<ModelT>`](source/kmc/simulation.h) | Sample events, advance physical time, execute accepted events, and update cached rates |
| [`kmc::Simulation`](source/kmc/simulation.h), [`kmc::AnalysisPlan`](source/kmc/analysis_plan.h), [observers](source/output/), and [stopping criteria](source/kmc/control.h) | Provide a non-templated simulation interface, measurements, snapshots, and stopping conditions |
| [`batch::Campaign<ModelT>`](source/batch/campaign.h) and [`batch::Runner<ModelT>`](source/batch/runner.h) | Execute parameter studies and independent replicates, then aggregate results |

### Event lifecycle

An [`kmc::Process`](source/kmc/process.h) is a C++ concept, not a runtime base class. Each process declares an event type and a compile-time `slot_count` per source site. A slot can resolve to an [`event::Location`](source/kmc/event.h) containing the source site and, for example, a diffusion target; nonexistent locations and geometrically invalid candidates contribute no rate. The current `Location` representation accepts one or two `lattice::Site*` arguments directly.

A kinetic model constructs an event `Descriptor` from the event type and its local environment, then maps it to a `RateClassKey`. The physical rate law consumes the descriptor, not the key. The kinetics object owns its cached class rates and event types; the simulation owns event-slot keys and optional class-population counts. Key zero denotes an inactive slot. A hierarchical [rate-sum tree](source/kmc/rate_tree.h) stores the summed rates of source sites for efficient event selection. The simulation resolves the selected slot into a location, evaluates any postselection rejection, and advances physical time for **both accepted and rejected selections**. Only accepted selections modify the lattice, increment the accepted-step counter, and trigger local rate updates.

The KMC scheduler uses static dispatch for the concrete kinetic model and processes. Its non-templated `kmc::Simulation` interface allows observers and the viewer to operate without knowing the model type. Mathematical utilities, [dimension-aware physical quantities](source/physics/), and [chemical data](source/chemistry/) are shared across studies.

Physical quantity domain annotations (such as nonnegative or unit interval) are **not checked implicitly** during construction, conversion, assignment, or arithmetic. These operations are nonthrowing by default. At input and invariant boundaries, explicitly call `value.validate()`, `value.validate<physics::Domain::non_negative>()`, or `physics::ensure<physics::Domain::unit_interval>(value)` as appropriate; explicit validation throws `std::domain_error` for out-of-range values. Dimensional and reference constraints remain enforced at compile time.

### Extend the framework

Most studies can be implemented under `studies/` without modifying the KMC scheduler. The [dealloying study](studies/dealloying/) provides a complete reference. The elementary process definitions are grouped in [`process.h`](studies/dealloying/process.h), while kinetic models live under [`kinetics/`](studies/dealloying/kinetics/):

1. Define elementary processes implementing the [`kmc::Process` concept](source/kmc/process.h): `event`, `cluster_size`, `slot_count`, `is_candidate(Site const&)`, `execute(...)`, and `settings()`. Multi-site processes must provide `location(...)`; single-site processes get a default location. Optional `has_slot(...)`, `is_candidate(Location const&)`, and `is_rejected(...)` refine geometrical availability, candidate eligibility, and postselection rejection respectively.
2. Implement a kinetic model deriving from [`kmc::Kinetics`](source/kmc/kinetics.h). Define `Descriptor`, `classify(event, location, lattice) -> Descriptor`, `key(descriptor) -> RateClassKey`, `descriptor(key) -> Descriptor`, `rate(descriptor) -> Rate`, `number_keys()`, `refresh_rates()`, and `settings()` (optionally accepting the enabled event types). The base caches rates and event types; derived models supply the physical calculations. Ensure the static `invalidation_hops` constant covers every source-site rate affected by an accepted lattice change (measured in nearest-neighbor hops).
3. Combine the types into a `Model` and configure them in [setup factories](studies/dealloying/setups/setups.h). The current study uses these aliases in [`model.h`](studies/dealloying/model.h):

~~~cpp
using Processes = kmc::Processes<process::Dissolution, process::Diffusion>;
using Model = kmc::Model<kinetics::LinearBondBreaking, Processes>;
using Setup = kmc::Setup<Model>;
using Campaign = batch::Campaign<Model>;
~~~

4. Configure observers and stopping conditions in an [analysis plan](studies/dealloying/analysis/plans.h). Combine setups, replicates, and optional postprocessing in a [campaign](studies/dealloying/projects/mechanism/campaigns.h), and execute it with `batch::Runner<Model>` or construct `kmc::RejectionTreeSimulation<Model>` directly.

For a small end-to-end smoke test, include `dealloying/setups/setups.h`, `dealloying/analysis/plans.h` and `kmc/control.h`, then replace the call to `runner.run(...)` in [`apps/batch/main.cpp`](apps/batch/main.cpp) with a single-sample campaign capped at 100 accepted KMC events (or ending earlier if no selectable events remain):

~~~cpp
auto const successful = runner.run([] {
    using namespace physics::unit::literals;

    return dealloying::Campaign{
        .name = "quick-test",
        .seed = "00000001-00000002-00000003-00000004-00000005-00000006-00000007-00000008",
        .replicate_count = 1,
        .setups = { dealloying::setups::internal_cavity(0.10, 0.85_V, 300_K, 5_nm) },
        .analysis_plan = [](std::filesystem::path const& path) {
            auto plan = dealloying::analysis::plans::basic(path);
            plan.add<control::StepLimit>(100);
            return plan;
        },
    };
});
~~~

Rebuild the batch application using the commands in [Get started](#get-started), then run it. The results appear under `results/` unless a different output directory is specified.

## Advanced build configuration

### Custom CMake configuration

For toolchains without a supplied preset, configure only the components you need. For example:

~~~sh
cmake -S . -B build/custom -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DKINETALIS_BUILD_BATCH=ON \
  -DKINETALIS_BUILD_VIEWER=OFF \
  -DKINETALIS_BUILD_TESTS=OFF
cmake --build build/custom --target kinetalis_batch --parallel
~~~

Run CMake in a shell where the desired compiler is available. For GCC installations outside the default path, supply `-DCMAKE_C_COMPILER=...` and `-DCMAKE_CXX_COMPILER=...`.

The main options are:

| CMake option | Default | Description |
| --- | --- | --- |
| `KINETALIS_BUILD_BATCH` | `ON` | Build the batch application |
| `KINETALIS_BUILD_VIEWER` | `OFF` | Build the graphical viewer |
| `KINETALIS_BUILD_TESTS` | `ON` | Build the unit tests |
| `KINETALIS_BUILD_BENCHMARK` | `OFF` | Build the standalone performance benchmarks |
| `KINETALIS_ENABLE_PCH` | `ON` | Use precompiled headers |
| `KINETALIS_ENABLE_CLANG_TIDY` | `OFF` | Run static analysis during compilation |
| `KINETALIS_WARNINGS_AS_ERRORS` | `OFF` | Treat compiler warnings as errors |

### HPC and Slurm

The repository includes a [TUHH HPC CMake preset](CMakePresets.json) and an example [Slurm submission script](cmake/slurm_batch.sh):

~~~sh
cmake --preset tuhh-hpc-batch-release
cmake --build build/tuhh-hpc-batch-release --target kinetalis_batch --parallel 8
mkdir -p "$HOME/slurm"
sbatch cmake/slurm_batch.sh "$PWD/build/tuhh-hpc-batch-release/Release/bin/kinetalis_batch"
~~~

The preset and script contain site-specific compiler, module, and scheduler settings. Adapt them before use on another cluster, and ensure that the compiler's runtime `libstdc++` is available on compute nodes.

## Citation

Kinetalis is available under the MIT License. For scientific work based on the software, cite the repository and the relevant associated publication(s):

- **G. Henkelmann, D. Waldow, M. Liu, L. Lührs, Y. Li, and J. Weissmüller**, “Self-Detachment and Subsurface Densification of Dealloyed Nanoporous Thin Films,” *Nano Letters* **22**(16), 6787–6793 (2022). https://doi.org/10.1021/acs.nanolett.2c02666
- **G. Henkelmann, X. Wu, and J. Weissmüller**, “Mitigating the Film–Substrate Decohesion in Nanoporous Metals,” *APL Materials* **13**, 091116 (2025). https://doi.org/10.1063/5.0287477

GitHub citation metadata is provided in [`CITATION.cff`](CITATION.cff). The publication on pore growth, passivation, and bifurcation will be added after publication.

## License

Kinetalis is released under the [MIT License](LICENSE). Third-party components retain their respective licenses.

### Header independence

Public headers must be self-contained and must not export library names into the global namespace. Module-scoped aliases and literal imports are permitted; implementation files may import names locally. The precompiled header remains a compilation optimization, not a public-header dependency. With tests configured, run `cmake --build <build-directory> --target kinetalis_header_checks` to compile each public header independently without PCH or unity builds. The Linux CI test job disables PCH and builds this target; the normal PCH-enabled presets remain available. Viewer headers are checked when the optional viewer is enabled.
