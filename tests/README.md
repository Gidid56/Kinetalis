# Tests

**Compile-time contracts and runtime regression tests for the scientific libraries and physical models.**

Kinetalis uses the header-only Boost.UT framework (not Boost.Test). The suites mirror the source modules, while study-specific validation remains under [dealloying/](dealloying/).

## Run the tests

On Windows, select the **Windows | Tests | Debug** preset in Visual Studio, or run from an MSVC Developer PowerShell:

~~~powershell
cmake --preset windows-tests-debug
cmake --build --preset build-windows-tests-debug
ctest --preset test-windows-tests-debug
~~~

On Linux with GCC 14:

~~~sh
cmake --preset ubuntu-tests-debug
cmake --build --preset build-ubuntu-tests-debug --parallel
ctest --preset test-ubuntu-tests-debug
~~~

The `kinetalis_tests` target builds the ten individual module executables and the combined `test_all` executable; it does not execute them. CTest reports individual module results. To select a suite:

~~~sh
ctest --preset test-ubuntu-tests-debug -R '^kmc$'
~~~

In Visual Studio, run `test_all.exe` as the startup item to execute all suites.

## Coverage

| Suites | Main contracts |
| --- | --- |
| [math](math/), [physics](physics/), [chemistry](chemistry/) | Numerical algebra, physical quantity semantics, unit conversion, formatting, constants and chemical data. |
| [lattice](lattice/), [simulation](simulation/) | Crystallographic geometry, neighbor topology, occupancy updates and deterministic random sampling. |
| [kmc](kmc/), [output](output/) | Rate selection, event execution, observer lifecycle and scientific measurement invariants. |
| [batch](batch/), [utility](utility/) | Seed hierarchy, failure handling, aggregation and shared implementation helpers. |
| [dealloying](dealloying/) | Rate laws, geometry factories, regime and pore measurements, project calibration and postprocessing. |

## Add or maintain tests

Use `static_assert` for compile-time properties and `ut::expect` for runtime invariants. Register sources with the module's `kinetalis_add_test_suite` declaration in [CMakeLists.txt](CMakeLists.txt) or its subdirectory. Object libraries allow module executables and `test_all` to share compiled test code.

The [independent KMC fixture](support/simulation_fixture.h) tests the scheduler without relying on production dealloying kinetics. Construct nontrivial test data inside test bodies or their factories: with the current empty-main arrangement, Boost.UT suites may run during static destruction, after namespace-scope containers have been destroyed.

For standalone public-header checks, use a configured tests build:

~~~sh
cmake --build build/ubuntu-tests-debug --target kinetalis_header_checks
~~~

This target disables precompiled headers and unity builds and checks each included public header independently. Viewer headers are checked only when the viewer is enabled.

Keep deterministic regression tests independent of worker scheduling and performance timings. Unit tests do not establish comprehensive physical validation or publication reproducibility; use dedicated scientific studies and the [benchmark application](../apps/benchmark/README.md) for those separate objectives.

See the [root README](../README.md#unit-tests) for additional presets, static analysis and CI coverage.
