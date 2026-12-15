#pragma once
#include "kmc/processes.h"
#include "kmc/transition.h"
#include "microstate/molecule/molecules.h"

#include <array>
#include <cstddef>

namespace study::catalysis
{
    using Microstate = microstate::Molecules;
    using SpeciesId = Microstate::SpeciesId;
    using microstate::molecule::vacant;
    inline constexpr SpeciesId co{ 1 }, oxygen{ 2 };

    namespace process
    {
        enum class Category
        {
            none, adsorption, desorption, dissociative_adsorption, associative_desorption, diffusion
        };

        namespace transition = kmc::transition;
        using transition::SpeciesPair;

        inline constexpr std::size_t square_neighbors{ 4 };

        template <class Transition_, std::size_t neighbors = square_neighbors>
        struct NeighborTransition : Transition_
        {
            static constexpr std::size_t slot_count{ neighbors };
        };

        template <SpeciesId species_>
        struct Adsorption : transition::Insertion<species_>
        {
            static constexpr auto category{ Category::adsorption };
            static constexpr std::array species{ species_ };
        };

        template <SpeciesId species_>
        struct Desorption : transition::Removal<species_>
        {
            static constexpr auto category{ Category::desorption };
            static constexpr std::array species{ species_ };
        };

        template <SpeciesId source, SpeciesId target>
        struct DissociativeAdsorption : NeighborTransition<transition::PairInsertion<source, target>>
        {
            static constexpr auto category{ Category::dissociative_adsorption };
            static constexpr std::array species{ source };
            static constexpr auto partner{ target };
        };

        template <SpeciesId source, SpeciesId target>
        struct AssociativeDesorption : NeighborTransition<transition::PairRemoval<source, target>>
        {
            static constexpr auto category{ Category::associative_desorption };
            static constexpr std::array species{ source };
            static constexpr auto partner{ target };
        };

        // Pack compatible pair removals into the same neighbor slots.
        template <class... Pairs_>
        struct AssociativeDesorptionSet : NeighborTransition<transition::PairRemovalSet<Pairs_...>>
        {
            static constexpr auto category{ Category::associative_desorption };
            static constexpr std::array species{ Pairs_::source... };
            static constexpr auto partner{ transition::PairRemovalSet<Pairs_...>::common_target
                ? std::array{ Pairs_::target... }.front() : vacant };
        };

        template <SpeciesId... species_>
        struct Diffusion : NeighborTransition<transition::Diffusion<species_...>>
        {
            static constexpr auto category{ Category::diffusion };
            static constexpr std::array<SpeciesId, sizeof...(species_)> species{ species_... };
        };
    }
}
