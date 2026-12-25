#pragma once
#include "make_campaign.h"

namespace study
{
    // Add one block per campaign, then rebuild the batch or viewer application.
    // Keep setup construction inside the lambda so listing stays inexpensive.
    constexpr void custom_campaigns([[maybe_unused]] auto add)
    {
        using namespace physics::unit::literals;

        /*
        add("my.ising", "Ising spins at two temperatures", [] {
            auto campaign = make_campaign("Temperature scan", {
                magnetism::setup::ising(300_K, 4_nm),
                magnetism::setup::ising(900_K, 4_nm)
            });
            campaign.replicate_count = 3;
            return campaign;
        });
        */
    }
}
