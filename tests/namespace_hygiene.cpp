#include "physics/physics.h"
#include "lattice/types.h"
#include "utility/enums.h"

// These names belong to their respective namespaces. A consumer must remain
// free to declare unrelated names without conflicting with a library header.
// Using declarations in a header's global scope would conflict here.
struct Ratio {};
struct Volume {};
struct Duration {};
struct Number {};
struct SignedNumber {};
struct Factor {};
struct Area {};
struct ElectricPotential {};
struct Viewer {};
struct Lattice {};
struct UnitCell {};
struct Energy {};
struct Length {};
struct Fraction {};
inline constexpr int enum_name = 0;
inline constexpr int enum_values = 0;
inline constexpr int enum_flags_name = 0;
inline constexpr int enum_flags_test = 0;
inline constexpr int enum_integer = 0;

// Global using-directives must not leak the physics literal overloads.
constexpr int operator""_nm(unsigned long long value) { return static_cast<int>(value); }
constexpr int operator""_ratio(unsigned long long value) { return static_cast<int>(value); }
static_assert(1_nm == 1 && 1_ratio == 1);
