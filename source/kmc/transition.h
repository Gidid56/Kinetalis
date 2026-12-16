#pragma once
#include "event.h"
#include "lattice/topology.h"
#include "microstate/occupation.h"

#include <array>
#include <concepts>
#include <cstddef>
#include <span>
#include <type_traits>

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
            if constexpr (from == microstate::vacancy<Occupation>)
                return source.is_vacant();
            else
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
            if constexpr (Source_::from == microstate::vacancy<Occupation>)
                return source.is_vacant();
            else
                return source.occupation() == Source_::from;
        }

        bool is_candidate(event::Location const& event, auto const& state) const
            requires std::same_as<decltype(state.site(lattice::Index{}).occupation()), Occupation>
        {
            const auto target{ event.sites()[1] };
            // Only identical initial and final occupations are undirected.
            if constexpr (symmetric)
                if (event.source() >= target)
                    return false;
            if constexpr (Target_::from == microstate::vacancy<Occupation>)
                return state.site(target).is_vacant();
            else
                return state.site(target).occupation() == Target_::from;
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

    namespace detail
    {
        template <auto first, auto... rest>
        consteval bool homogeneous_species()
        {
            return (std::same_as<decltype(first), decltype(rest)> and ...);
        }
    }

    // Validate the types directly, without instantiating an array deduction guide.
    template <auto... species>
    concept IsSpeciesSet = sizeof...(species) > 0 and (microstate::IsSpecies<species> and ...)
        and (detail::homogeneous_species<species...>());

    namespace detail
    {
        // An empty selection accepts any occupied species of the native type.
        template <class Occupation_, auto... species>
        struct SpeciesSet
        {
            using Occupation = Occupation_;

            static constexpr bool contains(Occupation occupation)
            {
                if constexpr (sizeof...(species) == 0)
                    return occupation != microstate::vacancy<Occupation>;
                else
                    return ((occupation == species) or ...);
            }

            bool is_candidate(auto const& source) const
                requires std::same_as<decltype(source.occupation()), Occupation>
            {
                if constexpr (sizeof...(species) == 0)
                    return source.is_occupied();
                else
                    return contains(source.occupation());
            }
        };

        // An unrestricted diffusion has no predetermined occupation type.
        template <>
        struct SpeciesSet<void>
        {
            static constexpr bool contains(auto occupation)
            {
                return occupation != microstate::vacancy<decltype(occupation)>;
            }

            bool is_candidate(auto const& source) const
                requires requires { { source.is_occupied() } -> std::convertible_to<bool>; }
            {
                return source.is_occupied();
            }
        };

        // A selected source determines which occupation is removed.
        template <class Occupation_, Occupation_... species>
        struct RemovalSet : SpeciesSet<Occupation_, species...>
        {
            using Occupation = Occupation_;
            static constexpr auto slot_layout{ SlotLayout::site };
            static constexpr std::size_t slot_count{ 1 };
            static constexpr std::size_t invalidation_hops{ 0 };
            static constexpr bool is_exchange{ false };

            // Unlike a fixed transition, the species change depends on the source.
            static constexpr int population_change(Occupation occupation, Occupation source)
            {
                return int(occupation == microstate::vacancy<Occupation>) - int(occupation == source);
            }

            void execute(std::span<lattice::Neighborhood const> sites, auto& state) const
                requires std::same_as<decltype(state.occupation(lattice::Index{})), Occupation>
            {
                state.set_occupation(sites[0], microstate::vacancy<Occupation>);
            }
        };

        // A selected source determines which occupation exchanges with vacancy.
        template <class Occupation_, auto... species>
        struct DiffusionSet : SpeciesSet<Occupation_, species...>
        {
            using SpeciesSet<Occupation_, species...>::is_candidate;
            static constexpr auto slot_layout{ SlotLayout::neighbor };
            static constexpr std::size_t invalidation_hops{ 1 };
            static constexpr std::size_t source_invalidation_hops{ 0 };
            static constexpr bool symmetric{ false };
            static constexpr bool is_exchange{ true };

            static constexpr int population_change(auto) { return 0; }

            bool is_candidate(event::Location const& event, auto const& state) const
                requires (std::same_as<Occupation_, void> or
                    std::same_as<decltype(state.site(lattice::Index{}).occupation()), Occupation_>)
                and requires { { state.site(lattice::Index{}).is_vacant() } -> std::convertible_to<bool>; }
            {
                return state.site(event.sites()[1]).is_vacant();
            }

            void execute(std::span<lattice::Neighborhood const> sites, auto& state) const
                requires (std::same_as<Occupation_, void> or
                    std::same_as<decltype(state.occupation(lattice::Index{})), Occupation_>)
                and requires { state.exchange(sites[0], sites[1]); }
            {
                state.exchange(sites[0], sites[1]);
            }
        };

        // Only this internal selection needs to distinguish the first species
        // to recover the occupation type and the fixed single-species transitions.
        template <auto... species>
        struct SpeciesTransitions;

        template <>
        struct SpeciesTransitions<>
        {
            using Diffusion = DiffusionSet<void>;
        };

        template <auto first, auto... rest>
        struct SpeciesTransitions<first, rest...>
        {
            using Occupation = decltype(first);
            using Remove = Site<first, microstate::vacancy<Occupation>>;
            using Insert = Site<microstate::vacancy<Occupation>, first>;
            using Removal = std::conditional_t<sizeof...(rest) == 0,
                Remove, RemovalSet<Occupation, first, rest...>>;
            using Diffusion = std::conditional_t<sizeof...(rest) == 0,
                Pair<Remove, Insert>, DiffusionSet<Occupation, first, rest...>>;
        };
    }

    template <auto... species>
    requires IsSpeciesSet<species...>
    using Removal = typename detail::SpeciesTransitions<species...>::Removal;

    template <auto species>
    requires microstate::IsSpecies<species>
    using Insertion = Site<microstate::vacancy<decltype(species)>, species>;

    // Endpoint order is significant for unlike species; identical pairs
    // retain the elementary Pair symmetry rule.
    template <auto source, auto target>
    using PairRemoval = Pair<Removal<source>, Removal<target>>;

    template <auto source, auto target>
    using PairInsertion = Pair<Insertion<source>, Insertion<target>>;

    template <auto source_, auto target_>
    requires IsSpeciesSet<source_, target_>
    struct SpeciesPair
    {
        using Occupation = decltype(source_);
        static constexpr auto source{ source_ }, target{ target_ };
    };

    template <class Pair_>
    concept IsSpeciesPair = requires {
        typename Pair_::Occupation;
        requires IsSpeciesSet<Pair_::source, Pair_::target>;
        requires std::same_as<typename Pair_::Occupation,
            std::remove_cv_t<decltype(Pair_::source)>>;
    };

    namespace detail
    {
        // Disallow repeated and reversed pairs: each physical removal has
        // exactly one orientation, except identical species use index order.
        template <class First_, class... Rest_>
        consteval bool is_pair_set()
        {
            if constexpr (not (std::same_as<typename First_::Occupation, typename Rest_::Occupation> and ...))
                return false;
            else
            {
                constexpr std::array sources{ First_::source, Rest_::source... };
                constexpr std::array targets{ First_::target, Rest_::target... };
                for (std::size_t i{}; i < sources.size(); ++i)
                    for (std::size_t j{}; j < i; ++j)
                        if ((sources[i] == sources[j] and targets[i] == targets[j]) or
                            (sources[i] == targets[j] and targets[i] == sources[j]))
                            return false;
                return true;
            }
        }
    }

    template <class... Pairs_>
    concept IsPairSet = sizeof...(Pairs_) > 0 and (IsSpeciesPair<Pairs_> and ...)
        and detail::is_pair_set<Pairs_...>();

    // One slot per neighbor for any of the listed occupation pairs.
    // Source eligibility is checked separately before location eligibility.
    template <class... Pairs_>
    requires IsPairSet<Pairs_...>
    struct PairRemovalSet;

    template <class First_, class... Rest_>
    struct PairRemovalSet<First_, Rest_...>
    {
        using Occupation = typename First_::Occupation;
        static constexpr auto slot_layout{ SlotLayout::neighbor };
        static constexpr std::size_t invalidation_hops{ 1 };
        static constexpr std::size_t source_invalidation_hops{ 0 };
        static constexpr bool is_exchange{ false };

        static constexpr bool common_target{ ((First_::target == Rest_::target) and ...) };
        static constexpr bool symmetric{ First_::source == First_::target and
            ((Rest_::source == Rest_::target) and ...) };

        static constexpr int population_change(Occupation occupation, Occupation source, Occupation target)
        {
            return 2 * int(occupation == microstate::vacancy<Occupation>)
                - int(occupation == source) - int(occupation == target);
        }

        bool is_candidate(auto const& source) const
            requires std::same_as<decltype(source.occupation()), Occupation>
        {
            const auto occupation{ source.occupation() };
            return occupation == First_::source or ((occupation == Rest_::source) or ...);
        }

        bool is_candidate(event::Location const& event, auto const& state) const
            requires std::same_as<decltype(state.site(lattice::Index{}).occupation()), Occupation>
        {
            const auto i{ event.source() }, j{ event.sites()[1] };
            const auto target{ state.site(j).occupation() };
            if constexpr (common_target)
            {
                if (target != First_::target)
                    return false;
                // With a common target, an eligible source determines the pair.
                // Only equal species require the canonical index order.
                if (i < j)
                    return true;
                return state.site(i).occupation() != target;
            }
            else
            {
                const auto source{ state.site(i).occupation() };
                const auto matches = [&]<class Pair_> {
                    return source == Pair_::source and target == Pair_::target
                        and (Pair_::source != Pair_::target or i < j);
                };
                return matches.template operator()<First_>() or
                    (matches.template operator()<Rest_>() or ...);
            }
        }

        void execute(std::span<lattice::Neighborhood const> sites, auto& state) const
            requires std::same_as<decltype(state.occupation(lattice::Index{})), Occupation>
        {
            state.set_occupation(sites[0], microstate::vacancy<Occupation>);
            state.set_occupation(sites[1], microstate::vacancy<Occupation>);
        }
    };

    // An empty selection permits any occupied species to exchange with vacancy.
    template <auto... species>
    requires (sizeof...(species) == 0 or IsSpeciesSet<species...>)
    using Diffusion = typename detail::SpeciesTransitions<species...>::Diffusion;

    template <class Occupation_>
    using AnyRemoval = detail::RemovalSet<Occupation_>;

}
