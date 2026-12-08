#pragma once
#include "chemistry/chemistry.h"
#include "geometry_types.h"
#include "utility/storage.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <vector>

namespace simulation { class RandomEngine; }
namespace configuration::atomic { class UnitCell; }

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

    class Lattice;
    using AtomicUnitCell = configuration::atomic::UnitCell;

    using FillFunction = std::function<void(Lattice&, simulation::RandomEngine&)>;
    using Generator = std::function<Lattice()>;
}

// Automatically managed active_elements. Enabled by element_specific_neighbors
namespace lattice
{
    inline constexpr std::size_t number_active_elements{ element_specific_neighbors *
                                                       std::size(lattice::active_elements) };
    inline constexpr auto element_key{ &utility::array_key<active_elements> };
}
