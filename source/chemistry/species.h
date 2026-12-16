#pragma once
#include "atom.h"
#include "math/vector.h"
#include "physics/quantities.h"
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace chemistry
{
    // A rigid atomic or molecular structure in its own Cartesian frame.
    // The origin is a reference point, not necessarily the center of mass.
    class Species
    {
    public:
        using Displacement = math::Vector<3, physics::quantity::Displacement>;

        struct Site
        {
            Atom atom;
            Displacement position{};
        };

        struct Bond
        {
            std::size_t first{}, second{};
        };

        explicit Species(Atom atom);
        Species(std::string name, std::vector<Site> sites, std::vector<Bond> bonds = {});

        std::string const& name() const noexcept { return name_; }
        std::span<Site const> sites() const noexcept { return sites_; }
        std::span<Bond const> bonds() const noexcept { return bonds_; }

        // Stoichiometric formula in Hill order, without a charge suffix.
        std::string formula() const;
        // Sum of the constituent integer charges in elementary-charge units.
        std::int64_t charge() const noexcept;

    private:
        std::string name_;
        std::vector<Site> sites_;
        std::vector<Bond> bonds_;
    };

    namespace species
    {
        Species H();
        Species O();
        Species H2();
        Species O2();
        Species N2();
        Species CO();
        Species CO2();
        Species OH();
        Species H2O();
        Species CH4();
    }
}

template <>
struct std::formatter<chemistry::Species> : std::formatter<std::string_view>
{
    auto format(chemistry::Species const& species, std::format_context& context) const
    {
        return std::formatter<std::string_view>::format(species.formula(), context);
    }
};
