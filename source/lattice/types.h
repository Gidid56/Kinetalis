#pragma once
#include "math/math.h"
#include "physics/physics.h"
#include "utility/enums.h"
#include "utility/ranges.h"
#include "utility/shared_cache.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace lattice
{
    using Index = std::uint32_t;
    using Indices = math::Vector<3, int>;

    using Neighbors = std::vector<Index>;

    using namespace physics::unit::literals;
    using physics::Factor;
    using physics::Ratio;
    using physics::quantity::Length;
    using Distance = Length;
    using Radius = Length;
    using physics::quantity::Displacement;
    using physics::quantity::Area;
    using physics::quantity::Volume;

    using Coordinate = math::Vector<3>;
    using CoordinateBasis = math::Matrix<3>;

    using Angle = physics::quantity::PlaneAngle;
    using Angles = math::Vector<3, Angle>;

    using Parameter = Distance;
    using Parameters = math::Vector<3, Parameter>;

    using DisplacementVector = math::Vector<3, Displacement>;
    using BasisVector = DisplacementVector;
    using Basis = math::Matrix<3, 3, Displacement>;

    using Position = math::Vector<3, physics::quantity::Position>;
    using Positions = std::vector<Position>;

    using ReciprocalVector = math::Vector<3, physics::Quantity<physics::dimension::Wavenumber>>;
    using ReciprocalBasis = math::Matrix<3, 3, physics::Quantity<physics::dimension::Wavenumber>>;

    using SurfaceVector = math::Vector<3, physics::Quantity<physics::dimension::Area>>;
    using SurfaceBasis = math::Matrix<3, 3, physics::Quantity<physics::dimension::Area>>;

    namespace shape
    {
        class Shape;
        class Parallelepiped;
        class Ellipsoid;
        class Cylindroid;
        class EllipticCone;
    }
    using shape::Shape;

    struct BasisSite;
    template <class SiteT> class BasicUnitCell;
    using UnitCell = BasicUnitCell<BasisSite>;

    struct Specification;
    class Geometry;
    using SharedGeometry = std::shared_ptr<Geometry const>;
    using GeometryCache = utility::SharedCache<Geometry, Specification>;
    class Topology;
    class Site;
    using Sites = std::vector<Site>;
    class Cells;
}

// Avoids issues with floating point arithmetics errors,
// shouldn't need adjustment
namespace lattice::epsilon
{
    using namespace physics::unit::literals;
    inline constexpr physics::quantity::Length distance{ 10_fm };
    inline constexpr double coordinate{ 1e-6 };
}
