#pragma once
#include "kmc/process.h"
#include "microstate/molecule/molecules.h"

#include <string>
#include <string_view>

namespace studies::catalysis
{
    using Microstate = microstate::Molecules;
    using SpeciesId = Microstate::SpeciesId;
    using microstate::molecule::vacant;
    inline constexpr SpeciesId co{1}, oxygen{2};

    namespace process
    {
        enum class Category { none, co_adsorption, oxygen_adsorption, oxidation, co_desorption };

        struct COAdsorption
        {
            static constexpr std::string_view name{"CO adsorption"};
            static constexpr auto category{Category::co_adsorption};
            static constexpr std::size_t slot_count{1};

            bool is_candidate(Microstate::Site const& source) const { return source.is_vacant(); }
            kmc::event::Location location(Microstate::Site const& source, kmc::SlotId, Microstate const&) const
            {
                return kmc::event::Location{source.index()};
            }
            void execute(kmc::event::Location const& event, Microstate& state) const
            {
                state.set_species(event.source(), co);
            }
            std::string settings() const { return "CO + * -> CO*"; }
        };

        struct CODesorption
        {
            static constexpr std::string_view name{"CO desorption"};
            static constexpr auto category{Category::co_desorption};
            static constexpr std::size_t slot_count{1};

            bool is_candidate(Microstate::Site const& source) const { return source.species() == co; }
            kmc::event::Location location(Microstate::Site const& source, kmc::SlotId, Microstate const&) const
            {
                return kmc::event::Location{source.index()};
            }
            void execute(kmc::event::Location const& event, Microstate& state) const
            {
                state.set_species(event.source(), vacant);
            }
            std::string settings() const { return "CO* -> CO + *"; }
        };

        // One slot per nearest neighbor on the square adsorption lattice.
        struct NeighborProcess
        {
            static constexpr std::size_t slot_count{4};

            bool has_slot(Microstate::Site const& source, kmc::SlotId slot) const
            {
                return slot < source.max_neighbors();
            }

            kmc::event::Location location(Microstate::Site const& source, kmc::SlotId slot, Microstate const& state) const
            {
                return kmc::event::Location{source.index(), state.geometry().neighbors(source.index())[slot]};
            }
        };

        struct OxygenAdsorption : NeighborProcess
        {
            static constexpr std::string_view name{"O2 adsorption"};
            static constexpr auto category{Category::oxygen_adsorption};

            bool is_candidate(Microstate::Site const& source) const { return source.is_vacant(); }
            bool is_candidate(kmc::event::Location const& event, Microstate const& state) const
            {
                const auto target{event.sites()[1]};
                // Count each undirected vacant pair exactly once.
                return event.source() < target and state.species(target) == vacant;
            }
            void execute(kmc::event::Location const& event, Microstate& state) const
            {
                for (auto index : event.sites()) state.set_species(index, oxygen);
            }
            std::string settings() const { return "O2 + 2* -> 2O*"; }
        };

        struct Oxidation : NeighborProcess
        {
            static constexpr std::string_view name{"CO oxidation"};
            static constexpr auto category{Category::oxidation};

            bool is_candidate(Microstate::Site const& source) const { return source.species() == co; }
            bool is_candidate(kmc::event::Location const& event, Microstate const& state) const
            {
                return state.species(event.sites()[1]) == oxygen;
            }
            void execute(kmc::event::Location const& event, Microstate& state) const
            {
                for (auto index : event.sites()) state.set_species(index, vacant);
            }
            std::string settings() const { return "CO* + O* -> CO2 + 2*"; }
        };
    }
}
