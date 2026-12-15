#pragma once
#include "kmc/processes.h"
#include "kmc/transition.h"
#include "microstate/molecule/molecules.h"

#include <string>
#include <string_view>

namespace study::catalysis
{
    using Microstate = microstate::Molecules;
    using SpeciesId = Microstate::SpeciesId;
    using microstate::molecule::vacant;
    inline constexpr SpeciesId co{ 1 }, oxygen{ 2 };

    // Species-specific kinetic identities, independent of stored process IDs.
    enum class Reaction { none, co_adsorption, oxygen_adsorption, oxidation, co_desorption,
        oxygen_desorption, co_diffusion, oxygen_diffusion, co2_adsorption };

    namespace process
    {
        enum class Category { none, adsorption, desorption, oxidation, diffusion };

        namespace transition = kmc::transition;

        // One slot per nearest neighbor on the square adsorption lattice.
        struct NeighborProcess
        {
            static constexpr std::size_t slot_count{ 4 };
        };

        template <class Source_, class Target_>
        struct PairTransition : transition::Pair<Source_, Target_>
        {
            static constexpr std::size_t slot_count{ NeighborProcess::slot_count };
        };

        struct COAdsorption : transition::Insertion<co>
        {
            static constexpr std::string_view name{"CO adsorption"};
            static constexpr auto category{ Category::adsorption };
            static constexpr auto reaction{ Reaction::co_adsorption };
            std::string settings() const { return "CO + * -> CO*"; }
        };

        struct CODesorption : transition::Removal<co>
        {
            static constexpr std::string_view name{"CO desorption"};
            static constexpr auto category{ Category::desorption };
            static constexpr auto reaction{ Reaction::co_desorption };
            std::string settings() const { return "CO* -> CO + *"; }
        };

        struct OxygenAdsorption : PairTransition<transition::Insertion<oxygen>, transition::Insertion<oxygen>>
        {
            static constexpr std::string_view name{"O2 adsorption"};
            static constexpr auto category{ Category::adsorption };
            static constexpr auto reaction{ Reaction::oxygen_adsorption };
            std::string settings() const { return "O2 + 2* -> 2O*"; }
        };

        struct OxygenDesorption : PairTransition<transition::Removal<oxygen>, transition::Removal<oxygen>>
        {
            static constexpr std::string_view name{"O2 desorption"};
            static constexpr auto category{ Category::desorption };
            static constexpr auto reaction{ Reaction::oxygen_desorption };
            std::string settings() const { return "2O* -> O2 + 2*"; }
        };

        template <SpeciesId species>
        concept IsDiffusingSpecies = species == co or species == oxygen;

        template <SpeciesId first, SpeciesId... rest>
        requires IsDiffusingSpecies<first> and (IsDiffusingSpecies<rest> and ...)
        struct Diffusion : transition::Diffusion<first, rest...>
        {
            static constexpr std::size_t slot_count{ NeighborProcess::slot_count };
            static constexpr std::string_view name{ "diffusion" };
            static constexpr auto category{ Category::diffusion };
            static constexpr auto reaction{ sizeof...(rest) == 0
                ? (first == co ? Reaction::co_diffusion : Reaction::oxygen_diffusion)
                : Reaction::none };

            std::string settings() const
            {
                std::string result{ first == co ? "CO* + * -> * + CO*" : "O* + * -> * + O*" };
                ((result += rest == co ? "\nCO* + * -> * + CO*" : "\nO* + * -> * + O*"), ...);
                return result;
            }
        };

        struct Oxidation : PairTransition<transition::Removal<co>, transition::Removal<oxygen>>
        {
            static constexpr std::string_view name{"CO oxidation"};
            static constexpr std::string_view activity_name{"CO2 production"};
            static constexpr auto category{ Category::oxidation };
            static constexpr auto reaction{ Reaction::oxidation };
            std::string settings() const { return "CO* + O* -> CO2 + 2*"; }
        };

        struct CO2Adsorption : PairTransition<transition::Insertion<co>, transition::Insertion<oxygen>>
        {
            static constexpr std::string_view name{"CO2 dissociation"};
            static constexpr auto category{ Category::adsorption };
            static constexpr auto reaction{ Reaction::co2_adsorption };
            std::string settings() const { return "CO2 + 2* -> CO* + O*"; }
        };
    }

    // Fixed reactions need no occupation lookup. Packed diffusion is resolved
    // by the occupied source, which the candidate predicate already validated.
    template <class Process_>
    constexpr Reaction reaction_for(SpeciesId occupation) noexcept
    {
        if constexpr (Process_::reaction != Reaction::none)
            return Process_::reaction;
        else
            return occupation == co ? Reaction::co_diffusion : Reaction::oxygen_diffusion;
    }
}
