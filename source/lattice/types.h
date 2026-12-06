#pragma once
#include "chemistry/chemistry.h"
#include "math/math.h"
#include "physics/physics.h"
#include "utility/enums.h"
#include "utility/storage.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <vector>

namespace simulation { class RandomEngine; }

namespace lattice
{
    // Add new elements here if desired
    inline constexpr std::array active_elements{
        chemistry::Element::Ag,
        chemistry::Element::Au,
        //chemistry::Element::Cu,
    };

    inline constexpr bool element_specific_neighbors{ false };
}

namespace lattice
{
    class Site;
    using Sites = std::vector<Site>;

    using Coord = math::Vector<4, std::int16_t>;

    using Coordination = std::uint8_t;
    // Implemented for static performance optimizations,
    // adjust for crystal system
    inline constexpr Coordination max_coordination{ 12 };

    using ElementNeighbors =
        utility::ArrayStorage<Coordination, std::size(active_elements), element_specific_neighbors>;

    using Index = std::uint32_t;
    using Indices = math::Vector<3, int>;

    using Neighbors = std::vector<Index>;
    
    using physics::quantity::Distance;
    using physics::quantity::Displacement;
    using physics::quantity::Diameter;
    using physics::quantity::Area;
    using physics::quantity::Volume;

    using Coordinate = math::Vector<3, physics::SignedNumber>;
    using CoordinateDifference = math::Vector<3, physics::Difference>;
    using CoordinateFactor = math::Vector<3, physics::Factor>;
    using CoordinateBasis = math::Matrix<3, 3, physics::Factor>;

    using Angle = physics::quantity::PlaneAngle;
    using Angles = math::Vector<3, Angle>;

    using Parameter = Distance;
    using Parameters = math::Vector<3, Parameter>;

    using DisplacementVector = math::Vector<3, Displacement>;
    using BasisVector = DisplacementVector;
    using Basis = math::Matrix<3, 3, Displacement>;

    using Position = math::Vector<3, physics::quantity::Position>;
    using Positions = std::vector<Position>;

    using ReciprocalVector = math::Vector<3, physics::Quantity<physics::dimension::Wavenumber, physics::Reference::difference>>;
    using ReciprocalBasis = math::Matrix<3, 3, physics::Quantity<physics::dimension::Wavenumber, physics::Reference::difference>>;

    using SurfaceVector = math::Vector<3, physics::Quantity<physics::dimension::Area, physics::Reference::difference>>;
    using SurfaceBasis = math::Matrix<3, 3, physics::Quantity<physics::dimension::Area, physics::Reference::difference>>;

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

    class Cells;
    class Lattice;

    using FillFunction = std::function<void(Lattice&, simulation::RandomEngine&)>;
    using Generator = std::function<Lattice()>;
}
using lattice::Lattice;
using lattice::UnitCell;

// Avoids issues with floating point arithmetics errors,
// shouldn't need adjustment
namespace lattice::epsilon
{
    using namespace physics::unit::literals;
    inline constexpr physics::quantity::Distance length{ (10_fm).to<physics::quantity::Distance>() };
    inline constexpr Difference coordinate{ 1e-6 };
}

// Automatically managed activeElements. Enabled by element_specific_neighbors
namespace lattice
{
    inline constexpr std::size_t numberActiveElements{ element_specific_neighbors *
                                                       std::size(lattice::active_elements) };
    inline constexpr auto elementKey{ &utility::array_key<active_elements> };
}
