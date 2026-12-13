#pragma once
#include "math/math.h"
#include "physics/physics.h"
#include "utility/enums.h"
#include "utility/shared_cache.h"

#include <concepts>
#include <type_traits>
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

    class UnitCell;

    struct Specification;
    class Geometry;
    using SharedGeometry = std::shared_ptr<Geometry const>;
    struct GeometryRequest;
    using GeometryCache = utility::SharedCache<Geometry, GeometryRequest>;
    enum class Representation { automatic, explicit_storage, implicit };
    enum class GeometryData : unsigned { none = 0, positions = 1, basis_indices = 2, all = 3 };

    constexpr GeometryData operator|(GeometryData a, GeometryData b) noexcept
    {
        return static_cast<GeometryData>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
    }

    constexpr bool requires_data(GeometryData data, GeometryData flag) noexcept
    {
        return (static_cast<unsigned>(data) & static_cast<unsigned>(flag)) != 0;
    }

    // A packed position address also encodes the original basis index.
    constexpr GeometryData available_data(GeometryData data) noexcept
    {
        return requires_data(data, GeometryData::positions) ? GeometryData::all : data;
    }

    // Unknown extension types are conservative for automatic retention.
    template <class T_>
    constexpr GeometryData geometry_data_of(GeometryData fallback = GeometryData::all)
    {
        if constexpr (requires { T_::geometry_data; })
        {
            static_assert(std::same_as<std::remove_cv_t<decltype(T_::geometry_data)>, GeometryData>);
            return T_::geometry_data;
        }
        else return fallback;
    }
    class NeighborRange;
    class Topology;
    class Site;
    class Cells;
}
