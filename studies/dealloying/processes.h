#pragma once
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include "types.h"
#include "kmc/types.h"
#include "kmc/event.h"
#include "kmc/transition.h"
#include "microstate/element/elements.h"
#include "event.h"

#include <format>

namespace study::dealloying::process
{
    template <chemistry::Element first, chemistry::Element... rest>
    requires kmc::transition::IsSpeciesSet<first, rest...>
    struct Dissolution : kmc::transition::Removal<first, rest...>
    {
        using Transition = kmc::transition::Removal<first, rest...>;
        static constexpr auto category = Event::dissolution;
        static constexpr std::string_view name{ "dissolution" };
        static constexpr std::size_t invalidation_hops{ 1 };

        Coordination max_coordination{ 11 };

        bool is_candidate(auto const& source) const
        {
            const auto element{ source.element() };
            return (element == first or ((element == rest) or ...))
                and source.coordination() <= max_coordination;
        }

        void execute(std::span<lattice::Neighborhood const> sites,
            microstate::IsElementMicrostate auto& crystal) const
        {
            crystal.set_occupation(sites[0], chemistry::Element::none);
        }

        std::string settings() const
        {
            std::string elements{ std::format("{}", first) };
            ((elements += std::format(", {}", rest)), ...);
            return std::format(
                "{} = {}\n"
                "max_coordination = {}",
                sizeof...(rest) == 0 ? "element" : "elements",
                elements,
                max_coordination);
        }
    };

    namespace detail
    {
        template <chemistry::Element... species>
        struct DiffusionTransition;

        template <chemistry::Element first, chemistry::Element... rest>
        struct DiffusionTransition<first, rest...>
        {
            using Type = kmc::transition::Diffusion<first, rest...>;
        };

        template <>
        struct DiffusionTransition<>
        {
            using Type = kmc::transition::AnyDiffusion<chemistry::Element>;
        };
    }

    // An empty species selection permits diffusion of every occupied element.
    template <chemistry::Element... species>
    requires (microstate::IsSpecies<species> and ...)
    struct Diffusion : detail::DiffusionTransition<species...>::Type
    {
        using Transition = typename detail::DiffusionTransition<species...>::Type;
        static constexpr auto category = Event::diffusion;
        static constexpr std::string_view name{ "diffusion" };
        static constexpr std::size_t slot_count{ 12 };
        // Coordination eligibility reads one shell around the source.
        static constexpr std::size_t source_invalidation_hops{ 1 };

        static constexpr bool allow_isolated_atom_diffusion{ true };
        Coordination max_source_coordination{ 9 }, min_target_coordination{ 2 };

        bool is_candidate(auto const& source) const
        {
            if constexpr (sizeof...(species) == 0)
                return source.is_occupied() and source.coordination() <= max_source_coordination;
            else
                return ((source.element() == species) or ...)
                    and source.coordination() <= max_source_coordination;
        }

        bool is_candidate(kmc::event::Location const& location,
            microstate::IsElementMicrostate auto const& crystal) const
        {
            return crystal.site(location.sites()[1]).is_vacant();
        }

        // A selected candidate can still be rejected by additional constraints.
        bool is_rejected(kmc::event::Location const& location,
            microstate::IsElementMicrostate auto const& crystal) const
        {
            if constexpr (allow_isolated_atom_diffusion)
                if (crystal.coordination(location.source()) == 0)
                    return false;
            return crystal.coordination(location.sites()[1]) <= min_target_coordination;
        }

        // Optional physical paths are supplied by the configured kinetics, if available.
        auto transition_paths(kmc::event::Location const& location,
            microstate::IsElementMicrostate auto const& crystal, auto const& kinetics) const
            requires requires { kinetics.transition_paths(location, crystal); }
        {
            return kinetics.transition_paths(location, crystal);
        }

        void execute(std::span<lattice::Neighborhood const> sites,
            microstate::IsElementMicrostate auto& crystal) const
        {
            crystal.exchange(sites[0], sites[1]);
        }

        std::string settings() const
        {
            std::string elements;
            if constexpr (sizeof...(species) == 0)
                elements = "any nonvacant element";
            else
                ((elements += (elements.empty() ? "" : ", ") + std::format("{}", species)), ...);
            return std::format(
                "elements = {}\n"
                "allow_isolated_atom_diffusion = {}\n"
                "max_source_coordination = {}\n"
                "min_target_coordination = {}",
                elements,
                allow_isolated_atom_diffusion,
                max_source_coordination,
                min_target_coordination);
        }
    };
}
