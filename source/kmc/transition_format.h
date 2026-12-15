#pragma once
#include "transition.h"

#include <format>
#include <string>
#include <type_traits>

namespace kmc::transition
{
    namespace detail
    {
        std::string occupation_name(auto occupation, auto const& state)
        {
            using Occupation = decltype(occupation);
            if (occupation == microstate::vacancy<Occupation>)
                return "*";
            if constexpr (requires { state.species_name(occupation); })
                return state.species_name(occupation);
            else if constexpr (std::formattable<Occupation, char>)
                return std::format("{}", occupation);
            else if constexpr (std::is_enum_v<Occupation>)
                return std::format("{}", static_cast<std::underlying_type_t<Occupation>>(occupation));
            else
                return "occupied";
        }

        inline void append(std::string& result, std::string const& transition)
        {
            if (not result.empty())
                result += '\n';
            result += transition;
        }

        inline std::string format_diffusion(std::string const& species)
        {
            return std::format("{} + * -> * + {}", species, species);
        }
    }

    // Only the lattice occupations are represented here. Gas-phase products,
    // kinetic identities and additional model parameters belong to the study.
    template <auto from, auto to>
    std::string format(Site<from, to> const&, auto const& state)
    {
        return std::format("{} -> {}", detail::occupation_name(from, state), detail::occupation_name(to, state));
    }

    template <class Source_, class Target_>
    std::string format(Pair<Source_, Target_> const&, auto const& state)
    {
        return std::format("{} + {} -> {} + {}",
            detail::occupation_name(Source_::from, state), detail::occupation_name(Target_::from, state),
            detail::occupation_name(Source_::to, state), detail::occupation_name(Target_::to, state));
    }

    template <class Occupation_, Occupation_... species>
    std::string format(detail::RemovalSet<Occupation_, species...> const&, auto const& state)
    {
        if constexpr (sizeof...(species) == 0)
            return "occupied -> *";
        else
        {
            std::string result;
            (detail::append(result, std::format("{} -> *", detail::occupation_name(species, state))), ...);
            return result;
        }
    }

    template <class Occupation_, auto... species>
    std::string format(detail::DiffusionSet<Occupation_, species...> const&, auto const& state)
    {
        if constexpr (sizeof...(species) == 0)
            return detail::format_diffusion("occupied");
        else
        {
            std::string result;
            (detail::append(result, detail::format_diffusion(detail::occupation_name(species, state))), ...);
            return result;
        }
    }

    template <class... Pairs_>
    std::string format(PairRemovalSet<Pairs_...> const&, auto const& state)
    {
        std::string result;
        (detail::append(result, std::format("{} + {} -> * + *",
            detail::occupation_name(Pairs_::source, state), detail::occupation_name(Pairs_::target, state))), ...);
        return result;
    }
}
