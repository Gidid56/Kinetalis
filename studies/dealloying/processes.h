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
    struct Dissolution : kmc::transition::AnyRemoval<chemistry::Element>
    {
        static constexpr auto category = Event::dissolution;
        static constexpr std::string_view name{ "dissolution" };
        static constexpr std::size_t invalidation_hops{ 1 };

        chemistry::Element element{ chemistry::Element::Ag };
        Coordination max_coordination{ 11 };

        bool is_candidate(auto const& source) const
        {
            return source.element() == element and source.coordination() <= max_coordination;
        }

        std::string settings() const
        {
            return std::format(
                "element = {}\n"
                "max_coordination = {}",
                element,
                max_coordination);
        }
    };

    struct Diffusion : kmc::transition::AnyDiffusion<chemistry::Element>
    {
        using Transition = kmc::transition::AnyDiffusion<chemistry::Element>;
        using Transition::is_candidate;
        static constexpr auto category = Event::diffusion;
        static constexpr std::string_view name{ "diffusion" };
        static constexpr std::size_t slot_count{ 12 };
        // Coordination eligibility reads one shell around the source.
        static constexpr std::size_t source_invalidation_hops{ 1 };

        static constexpr bool allow_isolated_atom_diffusion{ true };
        Coordination max_source_coordination{ 9 }, min_target_coordination{ 2 };

        bool is_candidate(auto const& source) const
        {
            return Transition::is_candidate(source) and source.coordination() <= max_source_coordination;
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

        std::string settings() const
        {
            return std::format(
                "allow_isolated_atom_diffusion = {}\n"
                "max_source_coordination = {}\n"
                "min_target_coordination = {}",
                allow_isolated_atom_diffusion,
                max_source_coordination,
                min_target_coordination);
        }
    };
}
