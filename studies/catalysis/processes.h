#pragma once
#include "kmc/processes.h"
#include "kmc/transition.h"
#include "microstate/molecule/molecules.h"

#include <string>
#include <string_view>
#include <tuple>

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
        enum class Category { none, adsorption, desorption, diffusion };

        namespace transition = kmc::transition;

        // One slot per nearest neighbor on the square adsorption lattice.
        struct NeighborProcess
        {
            static constexpr std::size_t slot_count{ 4 };
        };

        template <class Transition_>
        struct NeighborTransition : Transition_
        {
            static constexpr std::size_t slot_count{ NeighborProcess::slot_count };
        };

        // These constraints describe the available reaction catalogue, not
        // restrictions of the generic occupation transitions in KMC.
        template <SpeciesId species>
        concept HasSiteReaction = species == co;

        template <SpeciesId source, SpeciesId target>
        concept HasPairReaction = (source == co or source == oxygen) and target == oxygen;

        template <SpeciesId species>
        requires HasSiteReaction<species>
        struct Insertion : transition::Insertion<species>
        {
            static constexpr std::string_view name{ "CO adsorption" };
            static constexpr auto category{ Category::adsorption };
            static constexpr auto reaction{ Reaction::co_adsorption };
            std::string settings() const { return "CO + * -> CO*"; }
        };

        template <SpeciesId species>
        requires HasSiteReaction<species>
        struct Removal : transition::Removal<species>
        {
            static constexpr std::string_view name{ "CO desorption" };
            static constexpr auto category{ Category::desorption };
            static constexpr auto reaction{ Reaction::co_desorption };
            std::string settings() const { return "CO* -> CO + *"; }
        };

        template <SpeciesId source, SpeciesId target>
        requires HasPairReaction<source, target>
        struct PairInsertion : NeighborTransition<transition::PairInsertion<source, target>>
        {
            static constexpr bool oxygen_pair{ source == oxygen };
            static constexpr std::string_view name{ oxygen_pair ? "O2 adsorption" : "CO2 dissociation" };
            static constexpr auto category{ Category::adsorption };
            static constexpr auto reaction{ oxygen_pair ? Reaction::oxygen_adsorption : Reaction::co2_adsorption };
            std::string settings() const
            {
                return oxygen_pair ? "O2 + 2* -> 2O*" : "CO2 + 2* -> CO* + O*";
            }
        };

        template <SpeciesId source, SpeciesId target>
        requires HasPairReaction<source, target>
        struct PairRemoval : NeighborTransition<transition::PairRemoval<source, target>>
        {
            static constexpr bool oxygen_pair{ source == oxygen };
            static constexpr std::string_view name{ oxygen_pair ? "O2 desorption" : "CO oxidation" };
            static constexpr std::string_view activity_name{ oxygen_pair ? "O2 desorption" : "CO2 production" };
            static constexpr auto category{ Category::desorption };
            static constexpr auto reaction{ oxygen_pair ? Reaction::oxygen_desorption : Reaction::oxidation };
            std::string settings() const
            {
                return oxygen_pair ? "2O* -> O2 + 2*" : "CO* + O* -> CO2 + 2*";
            }
        };

        template <class Pair_>
        concept HasRemovalPair = transition::IsSpeciesPair<Pair_> and
            std::same_as<typename Pair_::Occupation, SpeciesId> and
            HasPairReaction<Pair_::source, Pair_::target>;

        template <class First_, class... Rest_>
        requires HasRemovalPair<First_> and (HasRemovalPair<Rest_> and ...)
            and transition::IsPairSet<First_, Rest_...>
        struct PairRemovalSet : NeighborTransition<transition::PairRemovalSet<First_, Rest_...>>
        {
            using Channels = std::tuple<PairRemoval<First_::source, First_::target>,
                PairRemoval<Rest_::source, Rest_::target>...>;
            static constexpr std::string_view name{ "pair removal" };
            static constexpr auto category{ Category::desorption };
            static constexpr auto reaction{ Reaction::none };

            std::string settings() const
            {
                std::string result{ PairRemoval<First_::source, First_::target>{}.settings() };
                ((result += "\n" + PairRemoval<Rest_::source, Rest_::target>{}.settings()), ...);
                return result;
            }
        };

        template <SpeciesId species>
        concept IsDiffusingSpecies = species == co or species == oxygen;

        template <SpeciesId first, SpeciesId... rest>
        requires IsDiffusingSpecies<first> and (IsDiffusingSpecies<rest> and ...)
        struct Diffusion : NeighborTransition<transition::Diffusion<first, rest...>>
        {
            using Channels = std::tuple<Diffusion<first>, Diffusion<rest>...>;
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
    }

    // Fixed reactions need no occupation lookup. The occupied source uniquely
    // identifies the reaction for packed diffusion and the common-target pair removal.
    template <class Process_>
    constexpr Reaction reaction_for(SpeciesId occupation) noexcept
    {
        if constexpr (Process_::reaction != Reaction::none)
            return Process_::reaction;
        else if constexpr (Process_::category == process::Category::diffusion)
            return occupation == co ? Reaction::co_diffusion : Reaction::oxygen_diffusion;
        else
        {
            static_assert(Process_::category == process::Category::desorption);
            return occupation == co ? Reaction::oxidation : Reaction::oxygen_desorption;
        }
    }
}
