# Tests

Tests use Boost.UT, not Boost.Test. Named suites mirror the source modules; study-specific tests remain under dealloying/. The CMake helper kinetalis_add_test_suite compiles each suite into an object library shared by its module executable and test_all. The kinetalis_tests target builds all suites but does not execute them. See the [root README](../README.md#unit-tests) for presets and commands.

Use static_assert for compile-time contracts and ut::expect for runtime invariants. The core KMC tests use a small independent kinetic model in support/simulation_fixture.h, rather than relying on the production dealloying model to test the scheduler. Production rate laws, descriptors and study observables have separate tests.

Boost.UT suites can run during static destruction in the current empty-main arrangement. Construct nontrivial test data within the test body or a factory called from it; avoid referencing namespace-scope containers whose lifetimes may already have ended.

Math tests cover scalar helpers, vector and matrix geometry/arithmetic, formatting and interoperability with standard numeric types and physics quantities. See [math conventions](../source/math/README.md) for the contracts those tests enforce.

Keep deterministic tests independent of worker ordering and benchmark timings. Statistical physical validation and performance benchmarking are distinct from unit tests.
