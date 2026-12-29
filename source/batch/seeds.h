#pragma once
#include "simulation/rng.h"
#include <cstddef>

namespace batch::campaign
{
    // Each setup consumes exactly one draw from the campaign stream.
    // Skipping setups never requires generating their replicates.
    inline simulation::RNG replicate_stream(simulation::RNG& campaign, std::size_t skip = 0)
    {
        for (std::size_t i{}; i < skip; ++i)
            (void)campaign.generate_seed();
        return simulation::RNG{campaign.generate_seed()};
    }

    inline simulation::Seed sample_seed(simulation::Seed const& root,
        std::size_t setup, std::size_t replicate)
    {
        simulation::RNG campaign{root};
        auto stream = replicate_stream(campaign, setup);
        for (std::size_t i{}; i < replicate; ++i)
            (void)stream.generate_seed();
        return stream.generate_seed();
    }
}
