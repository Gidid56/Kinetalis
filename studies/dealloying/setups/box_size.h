#pragma once
#include "chemistry/composition.h"
#include "physics/physics.h"

namespace studies::dealloying::setups
{
    enum class CampaignType
    {
        debugging,
        passivation,
        bifurcation,
        dealloying,
    };

    constexpr Length min_box_size(CampaignType campaign_type)
    {
        constexpr auto default_box_size = 40.7_nm;

        switch (campaign_type)
        {
            case CampaignType::debugging: return 0.25 * default_box_size;
            case CampaignType::passivation: return 0.75 * default_box_size;
            case CampaignType::bifurcation: return 1.0 * default_box_size;
            case CampaignType::dealloying: return 1.5 * default_box_size;
            default: return default_box_size;
        }
    }

    constexpr Length box_size(chemistry::Composition::Quantity x0, CampaignType campaign_type)
    {
        constexpr auto default_x0 = 10.0;

        return min_box_size(campaign_type) * (x0 < default_x0 ? default_x0 / x0 : 1.0);
    }
}
