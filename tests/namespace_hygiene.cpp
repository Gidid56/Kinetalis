#include "physics/physics.h"
#include "lattice/types.h"
#include "utility/enums.h"

// These names belong to their respective namespaces. A consumer must remain
// free to declare unrelated names without conflicting with a library header.
namespace
{
    struct Length {};
    struct Energy {};
    struct Fraction {};
    struct Lattice {};
    struct UnitCell {};
    static_assert(sizeof(Length) == 1 && sizeof(Energy) == 1 &&
        sizeof(Fraction) == 1 && sizeof(Lattice) == 1 && sizeof(UnitCell) == 1);
}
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
