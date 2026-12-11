#pragma once
#include <cstdint>

namespace studies::dealloying
{
    // Physical categories are independent of the KMC process IDs.
    enum class Event : std::uint8_t
    {
        none,
        diffusion,
        dissolution,
        deposition,
    };

    constexpr int solid_change(Event event) noexcept
    {
        switch (event)
        {
            case Event::dissolution: return -1;
            case Event::deposition: return 1;
            default: return 0;
        }
    }

    constexpr int neighbor_change(Event event, bool source) noexcept
    {
        switch (event)
        {
            case Event::dissolution: return source ? -1 : 0;
            case Event::deposition: return source ? 1 : 0;
            case Event::diffusion: return source ? -1 : 1;
            default: return 0;
        }
    }
}
