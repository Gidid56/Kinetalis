#pragma once
#include "event.h"
#include "lattice/topology.h"
#include "microstate/occupation.h"

#include <concepts>
#include <cstddef>
#include <span>

namespace kmc::transition
{
    // Elementary occupation change at one site, independent of kinetic identity.
    template <auto from_, auto to_>
    requires std::same_as<decltype(from_), decltype(to_)>
    struct Site
    {
        using Occupation = decltype(from_);
        static constexpr auto from{ from_ }, to{ to_ };
        static constexpr auto slot_layout{ SlotLayout::site };
        static constexpr std::size_t slot_count{ 1 };
        static constexpr std::size_t invalidation_hops{ 0 };
        static constexpr bool is_exchange{ false };

        static constexpr int population_change(Occupation occupation)
        {
            return int(to == occupation) - int(from == occupation);
        }

        bool is_candidate(auto const& source) const
            requires std::same_as<decltype(source.occupation()), Occupation>
        {
            return source.occupation() == from;
        }

        void execute(std::span<lattice::Neighborhood const> sites, auto& state) const
            requires std::same_as<decltype(state.occupation(lattice::Index{})), Occupation>
        {
            state.set_occupation(sites[0], to);
        }
    };

    // Ordered endpoint transitions. The concrete process defines its slot count.
    template <class Source_, class Target_>
    requires std::same_as<typename Source_::Occupation, typename Target_::Occupation>
    struct Pair
    {
        using Occupation = typename Source_::Occupation;
        static constexpr auto slot_layout{ SlotLayout::neighbor };
        static constexpr std::size_t invalidation_hops{ 1 };
        static constexpr std::size_t source_invalidation_hops{ 0 };
        static constexpr bool symmetric{ Source_::from == Target_::from and Source_::to == Target_::to };
        static constexpr bool is_exchange{ Source_::from == Target_::to and Target_::from == Source_::to };

        static constexpr int population_change(Occupation occupation)
        {
            return Source_::population_change(occupation) + Target_::population_change(occupation);
        }

        bool is_candidate(auto const& source) const
            requires std::same_as<decltype(source.occupation()), Occupation>
        {
            return source.occupation() == Source_::from;
        }

        bool is_candidate(event::Location const& event, auto const& state) const
            requires std::same_as<decltype(state.occupation(lattice::Index{})), Occupation>
        {
            const auto target{ event.sites()[1] };
            // Only identical initial and final occupations are undirected.
            if constexpr (symmetric)
                if (event.source() >= target)
                    return false;
            return state.occupation(target) == Target_::from;
        }

        void execute(std::span<lattice::Neighborhood const> sites, auto& state) const
            requires std::same_as<decltype(state.occupation(lattice::Index{})), Occupation>
        {
            if constexpr (is_exchange)
                state.exchange(sites[0], sites[1]);
            else
            {
                state.set_occupation(sites[0], Source_::to);
                state.set_occupation(sites[1], Target_::to);
            }
        }
    };

    template <auto species>
    requires (species != microstate::vacancy<decltype(species)>)
    using Removal = Site<species, microstate::vacancy<decltype(species)>>;

    template <auto species>
    requires (species != microstate::vacancy<decltype(species)>)
    using Insertion = Site<microstate::vacancy<decltype(species)>, species>;

    template <auto species>
    using Diffusion = Pair<Removal<species>, Insertion<species>>;
}
