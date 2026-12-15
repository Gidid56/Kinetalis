#pragma once
#include "kmc/processes.h"
#include "kmc/transition.h"
#include "microstate/molecule/molecules.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <tuple>

namespace study::catalysis
{
    using Microstate = microstate::Molecules;
    using SpeciesId = Microstate::SpeciesId;
    using microstate::molecule::vacant;
    inline constexpr SpeciesId co{ 1 }, oxygen{ 2 };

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

        template <SpeciesId species>
        struct Insertion : transition::Insertion<species>
        {
            static constexpr auto category{ Category::adsorption };
        };

        template <SpeciesId species>
        struct Removal : transition::Removal<species>
        {
            static constexpr auto category{ Category::desorption };
        };

        template <SpeciesId source, SpeciesId target>
        struct PairInsertion : NeighborTransition<transition::PairInsertion<source, target>>
        {
            static constexpr auto category{ Category::adsorption };
        };

        template <SpeciesId source, SpeciesId target>
        struct PairRemoval : NeighborTransition<transition::PairRemoval<source, target>>
        {
            static constexpr auto category{ Category::desorption };
        };

        template <class... Pairs_>
        struct PairRemovalSet : NeighborTransition<transition::PairRemovalSet<Pairs_...>>
        {
            using Channels = std::tuple<PairRemoval<Pairs_::source, Pairs_::target>...>;
            static constexpr auto category{ Category::desorption };
        };

        template <SpeciesId... species>
        struct Diffusion : NeighborTransition<transition::Diffusion<species...>>
        {
            using Channels = std::tuple<Diffusion<species>...>;
            static constexpr auto category{ Category::diffusion };
        };
    }

    // A chemical channel is identified by its category and occupied species.
    // The second species is vacant for single-site reactions and diffusion.
    struct Channel
    {
        process::Category category{};
        SpeciesId species{}, partner{};
        constexpr bool operator==(Channel const&) const = default;
    };

    using ChannelId = std::uint8_t;
    inline constexpr ChannelId no_channel{};

    namespace detail
    {
        // Deduce the fixed channel directly from the elementary transition.
        template <auto from, auto to>
        consteval Channel channel_definition(process::Category category, kmc::transition::Site<from, to> const*)
        {
            return {category, from == vacant ? to : from};
        }

        template <class Source_, class Target_>
        consteval Channel channel_definition(process::Category category, kmc::transition::Pair<Source_, Target_> const*)
        {
            if (category == process::Category::adsorption)
                return {category, Source_::to, Target_::to};
            if (category == process::Category::desorption)
                return {category, Source_::from, Target_::from};
            return {category, Source_::from};
        }

        template <class Process_>
        consteval Channel channel_definition()
        {
            if constexpr (requires { channel_definition(Process_::category, static_cast<Process_ const*>(nullptr)); })
                return channel_definition(Process_::category, static_cast<Process_ const*>(nullptr));
            else
                return {}; // Packed processes contain several fixed channels.
        }
    }

    // The catalogue is derived from the fixed transition types. Its order
    // preserves the numerical rate-class and activity identifiers.
    inline constexpr std::array channel_catalogue{
        Channel{},
        detail::channel_definition<process::Insertion<co>>(),
        detail::channel_definition<process::PairInsertion<oxygen, oxygen>>(),
        detail::channel_definition<process::PairRemoval<co, oxygen>>(),
        detail::channel_definition<process::Removal<co>>(),
        detail::channel_definition<process::PairRemoval<oxygen, oxygen>>(),
        detail::channel_definition<process::Diffusion<co>>(),
        detail::channel_definition<process::Diffusion<oxygen>>(),
        detail::channel_definition<process::PairInsertion<co, oxygen>>() };
    inline constexpr auto channel_count{ channel_catalogue.size() };
    static_assert(channel_count - 1 <= std::numeric_limits<ChannelId>::max());
    static_assert([] {
        for (std::size_t i{1}; i < channel_count; ++i)
        {
            if (channel_catalogue[i].category == process::Category::none)
                return false;
            for (std::size_t j{1}; j < i; ++j)
                if (channel_catalogue[i] == channel_catalogue[j])
                    return false;
        }
        return true;
    }());

    constexpr ChannelId channel_id(process::Category category, SpeciesId species, SpeciesId partner = vacant) noexcept
    {
        const Channel channel{category, species, partner};
        for (std::size_t i{1}; i < channel_count; ++i)
            if (channel_catalogue[i] == channel)
                return static_cast<ChannelId>(i);
        return no_channel;
    }

    template <class Process_>
    consteval ChannelId channel_id()
    {
        constexpr auto channel{ detail::channel_definition<Process_>() };
        if constexpr (channel.category != process::Category::none)
        {
            constexpr auto id{ channel_id(channel.category, channel.species, channel.partner) };
            static_assert(id != no_channel, "The fixed transition is missing from the kinetic channel catalogue.");
            return id;
        }
        else
        {
            // Validate packed channels here, not in each process declaration.
            []<class... Channels_>(std::tuple<Channels_...> const*) {
                static_assert(sizeof...(Channels_) > 0,
                    "A packed kinetic process needs at least one explicitly defined channel.");
                constexpr std::array<ChannelId, sizeof...(Channels_)> ids{ channel_id<Channels_>()... };
                static_assert([](auto const& values) {
                    for (std::size_t i{}; i < values.size(); ++i)
                    {
                        if (values[i] == no_channel)
                            return false;
                        for (std::size_t j{}; j < i; ++j)
                            if (values[i] != values[j] and
                                channel_catalogue[values[i]].species == channel_catalogue[values[j]].species)
                                return false;
                    }
                    return true;
                }(ids), "Packed channels must be fixed and uniquely identified by their source species.");
            }(static_cast<typename Process_::Channels const*>(nullptr));
            return no_channel;
        }
    }

    namespace detail
    {
        // Availability has already been checked. The source uniquely selects
        // a channel for packed diffusion and common-target pair removal.
        template <class First_, class... Rest_>
        constexpr ChannelId select_channel(SpeciesId occupation, std::tuple<First_, Rest_...> const*) noexcept
        {
            if constexpr (sizeof...(Rest_) == 0)
                return channel_id<First_>();
            else
            {
                if (occupation == channel_definition<First_>().species)
                    return channel_id<First_>();
                return select_channel(occupation, static_cast<std::tuple<Rest_...> const*>(nullptr));
            }
        }
    }

    template <class Process_>
    constexpr ChannelId channel_id(SpeciesId occupation) noexcept
    {
        if constexpr (channel_id<Process_>() != no_channel)
            return channel_id<Process_>();
        else
            return detail::select_channel(occupation, static_cast<typename Process_::Channels const*>(nullptr));
    }
}
