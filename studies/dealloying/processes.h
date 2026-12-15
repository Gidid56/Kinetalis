#pragma once
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include "types.h"
#include "kmc/types.h"
#include "kmc/event.h"
#include "microstate/element/elements.h"
#include "event.h"

#include <format>

namespace study::dealloying::process
{
    struct Dissolution
    {
        static constexpr auto category = Event::dissolution;
        static constexpr std::string_view name{ "dissolution" };
        static constexpr auto slot_layout{ kmc::SlotLayout::site };
        static constexpr std::size_t slot_count{ 1 };
        static constexpr std::size_t invalidation_hops{ 1 };

        chemistry::Element element{ chemistry::Element::Ag };
        Coordination max_coordination{ 11 };

        bool is_candidate(auto const& source) const
        {
            return source.element() == element and source.coordination() <= max_coordination;
        }

        void execute(std::span<lattice::Neighborhood const> sites,
            microstate::IsElementMicrostate auto& crystal) const
        {
            crystal.set_occupation(sites[0], chemistry::Element::none);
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

    struct Diffusion
    {
        static constexpr auto category = Event::diffusion;
        static constexpr std::string_view name{ "diffusion" };
        static constexpr auto slot_layout{ kmc::SlotLayout::neighbor };
        static constexpr std::size_t slot_count{ 12 };
        static constexpr std::size_t invalidation_hops{ 1 };

        static constexpr bool allow_isolated_atom_diffusion{ true };
        Coordination max_source_coordination{ 9 }, min_target_coordination{ 2 };

        bool is_candidate(auto const& source) const
        {
            return source.is_occupied() and source.coordination() <= max_source_coordination;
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
