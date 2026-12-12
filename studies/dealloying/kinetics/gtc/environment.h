#pragma once
#include "microstate/element/elements.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace studies::dealloying::kinetics::gtc
{
    // Crystallographic bit indices are independent of neighbor storage order.
    class FccEnvironment
    {
    public:
        using Mask = std::uint32_t;
        static constexpr std::size_t site_count{18};
        static constexpr Mask full_mask{(Mask{1} << site_count) - 1};

        explicit FccEnvironment(lattice::SharedGeometry geometry);

        Mask classify(lattice::Index source, lattice::Index target,
            microstate::Elements<> const& crystal) const;
        // Convert canonical half-cell coordinates to the actual hop's world frame.
        lattice::Position world_position(lattice::Index source, lattice::Index target,
            std::array<double, 3> const& point) const;
        bool belongs_to(lattice::Geometry const& geometry) const noexcept
        {
            return geometry_.get() == &geometry;
        }

    private:
        static constexpr std::size_t directions{12};
        static constexpr std::uint8_t missing_slot{0xff};

        struct SiteReference
        {
            std::uint8_t endpoint{};  // 0 = source, 1 = target
            std::uint8_t direction{};
        };

        using Slots = std::array<std::uint8_t, directions>;
        using Mapping = std::array<SiteReference, site_count>;

        std::uint8_t direction_of(lattice::DisplacementVector const& displacement) const;

        lattice::SharedGeometry geometry_;
        double nearest_neighbor_distance_{};
        // Cartesian unit vectors of a consistent cubic frame for this lattice.
        std::array<std::array<double, 3>, 3> cubic_axes_{};
        // One 12-byte neighbor-list permutation per lattice site.
        std::vector<Slots> neighbor_slots_;
        // Map each canonical bit to an endpoint and a crystallographic direction.
        static const std::array<Mapping, directions> hop_mappings_;
    };
}
