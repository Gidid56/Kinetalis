# Building Kinetalis

This guide complements the [quick start](README.md#get-started) with compiler, configuration and deployment details.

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

## Optional targets

For build and usage instructions, see the [viewer application](apps/viewer/README.md), [benchmark application](apps/benchmark/README.md) and [test suite](tests/README.md).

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
sbatch cmake/slurm_batch.sh "$PWD/build/tuhh-hpc-batch-release/Release/bin/kinetalis_batch" dealloying.cavity
~~~

The preset and script contain site-specific compiler, module, and scheduler settings. Adapt them before use on another cluster, and ensure that the compiler's runtime `libstdc++` is available on compute nodes.

## Development checks

The `windows-tests-analysis` preset enables clang-tidy; `windows-tests-no-pch` disables precompiled headers. Both have matching build and test presets. If needed, install C++ Clang tools for Windows or set `KINETALIS_CLANG_TIDY` to the executable's full path.

Public headers must be self-contained and must not export library names into the global namespace. With tests configured, run:

~~~sh
cmake --build build/ubuntu-tests-debug --target kinetalis_header_checks
~~~

The target compiles public headers independently, without PCH or unity builds. Viewer headers are included when the optional viewer is enabled.

GitHub Actions validates Debug tests and Release batch builds on GCC 14 and MSVC. The Linux test job also builds standalone public-header checks with PCH disabled. The batch smoke test runs `--help`, not a scientific campaign. A separate Windows Release workflow compiles the viewer. Benchmark builds and interactive graphical tests are not covered by CI.

## C++ naming conventions

Use PascalCase for classes, structs, enums and project-defined type aliases. Prefer descriptive aliases without a redundant `Type` suffix, such as `Simulation`, `Model`, `Microstate` and `Setup`. Retain qualifiers when they distinguish different concepts. Concepts use the `Is` prefix.

Type and template-template parameters use PascalCase with a trailing underscore, e.g. `template <class Simulation_>`. Expose a public alias where useful, e.g. `using Simulation = Simulation_;`. Non-type template parameters, functions, variables and namespaces use snake_case; private and protected data members have a trailing underscore. Established mathematical notation and required standard-library or external interface names are exceptions.

Prefer concise operation names when the receiver supplies the context, e.g. `setup.prepare_geometry(plan)`. Avoid abbreviations that obscure physical or architectural meaning.

Keep namespace-scope forward declarations in the owning module's `types.h` where available. Include the defining header when a complete type is required. Keep implementation-local declarations, nested declarations and friend declarations with their definitions.

## Reproducible builds

Retain the exact source revision, compiler and runtime libraries, compiler flags, model configuration and recorded seeds for scientific runs. Build provenance is embedded in the executable; `kinetalis_batch --version` displays it. Batch builds refresh Git revision and dirty-status metadata when Git is available. Non-batch builds or source archives may report unknown metadata.

A dirty flag is not a record of uncommitted changes. Identical seeds do not guarantee bitwise reproduction across software revisions, toolchains, build options or physical models.

See the [batch library](source/batch/README.md) for campaign-level metadata and the [simulation library](source/simulation/README.md) for random-number conventions.
