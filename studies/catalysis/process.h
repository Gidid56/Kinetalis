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
    inline constexpr SpeciesId co{ 1 }, oxygen{ 2 };

    namespace process
    {
        enum class Category { none, co_adsorption, oxygen_adsorption, oxidation, co_desorption,
            oxygen_desorption, co_diffusion, oxygen_diffusion, co2_adsorption };

        template <SpeciesId from, SpeciesId to>
        struct SiteTransition
        {
            static constexpr std::size_t slot_count{ 1 };
            static constexpr std::size_t invalidation_hops{ 0 };
            static constexpr bool is_exchange{ false };

            static constexpr int population_change(SpeciesId species)
            {
                return int(to == species) - int(from == species);
            }

            bool is_candidate(Microstate::Site const& source) const { return source.species() == from; }

            kmc::event::Location location(Microstate::Site const& source, kmc::SlotId, Microstate const&) const
            {
                return kmc::event::Location{ source.index() };
            }

            void execute(kmc::event::Location const& event, Microstate& state) const
            {
                state.set_species(event.source(), to);
            }
        };

        // One slot per nearest neighbor on the square adsorption lattice.
        struct NeighborProcess
        {
            static constexpr std::size_t slot_count{ 4 };
            static constexpr std::size_t invalidation_hops{ 1 };

            bool has_slot(Microstate::Site const& source, kmc::SlotId slot) const
            {
                return slot < source.max_neighbors();
            }

            kmc::event::Location neighbor_location(Microstate::Site const& source, lattice::Index target) const
            {
                return kmc::event::Location{ source.index(), target };
            }

            kmc::event::Location location(Microstate::Site const& source, kmc::SlotId slot, Microstate const& state) const
            {
                return neighbor_location(source, state.geometry().neighbors(source.index())[slot]);
            }
        };

        template <SpeciesId source_from, SpeciesId target_from, SpeciesId source_to, SpeciesId target_to>
        struct PairTransition : NeighborProcess
        {
            // The source predicate reads only the source occupation; the
            // remaining mutable eligibility dependency is the target itself.
            static constexpr std::size_t source_invalidation_hops{ 0 };
            static constexpr bool symmetric{ source_from == target_from and source_to == target_to };
            static constexpr bool is_exchange{ source_from == target_to and target_from == source_to };

            static constexpr int population_change(SpeciesId species)
            {
                return SiteTransition<source_from, source_to>::population_change(species) +
                    SiteTransition<target_from, target_to>::population_change(species);
            }

            bool is_candidate(Microstate::Site const& source) const { return source.species() == source_from; }

            bool is_candidate(kmc::event::Location const& event, Microstate const& state) const
            {
                const auto target{ event.sites()[1] };
                // Only identical initial AND final occupations describe an undirected pair.
                if constexpr (symmetric)
                    if (event.source() >= target)
                        return false;
                return state.species(target) == target_from;
            }

            void execute(kmc::event::Location const& event, Microstate& state) const
            {
                if constexpr (is_exchange)
                    state.exchange(event.source(), event.sites()[1]);
                else
                {
                    state.set_species(event.source(), source_to);
                    state.set_species(event.sites()[1], target_to);
                }
            }
        };

        struct COAdsorption : SiteTransition<vacant, co>
        {
            static constexpr std::string_view name{"CO adsorption"};
            static constexpr auto category{ Category::co_adsorption };
            std::string settings() const { return "CO + * -> CO*"; }
        };

        struct CODesorption : SiteTransition<co, vacant>
        {
            static constexpr std::string_view name{"CO desorption"};
            static constexpr auto category{ Category::co_desorption };
            std::string settings() const { return "CO* -> CO + *"; }
        };

        struct OxygenAdsorption : PairTransition<vacant, vacant, oxygen, oxygen>
        {
            static constexpr std::string_view name{"O2 adsorption"};
            static constexpr auto category{ Category::oxygen_adsorption };
            std::string settings() const { return "O2 + 2* -> 2O*"; }
        };

        struct OxygenDesorption : PairTransition<oxygen, oxygen, vacant, vacant>
        {
            static constexpr std::string_view name{"O2 desorption"};
            static constexpr auto category{ Category::oxygen_desorption };
            std::string settings() const { return "2O* -> O2 + 2*"; }
        };

        template <SpeciesId species>
        requires (species == co or species == oxygen)
        struct Diffusion : PairTransition<species, vacant, vacant, species>
        {
            static constexpr std::string_view name{species == co ? "CO diffusion" : "O diffusion"};
            static constexpr auto category{ species == co ? Category::co_diffusion : Category::oxygen_diffusion };
            std::string settings() const { return species == co ? "CO* + * -> * + CO*" : "O* + * -> * + O*"; }
        };

        struct Oxidation : PairTransition<co, oxygen, vacant, vacant>
        {
            static constexpr std::string_view name{"CO oxidation"};
            static constexpr std::string_view activity_name{"CO2 production"};
            static constexpr auto category{ Category::oxidation };
            std::string settings() const { return "CO* + O* -> CO2 + 2*"; }
        };

        struct CO2Adsorption : PairTransition<vacant, vacant, co, oxygen>
        {
            static constexpr std::string_view name{"CO2 dissociation"};
            static constexpr auto category{ Category::co2_adsorption };
            std::string settings() const { return "CO2 + 2* -> CO* + O*"; }
        };
    }
}
