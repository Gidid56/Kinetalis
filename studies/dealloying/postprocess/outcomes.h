#pragma once
#include "batch/campaign.h"
#include "dealloying/postprocess/amplitude_profiles.h"
#include "dealloying/postprocess/pore_growth.h"

namespace studies::dealloying::postprocess
{
    inline void find_regime_outcome(std::filesystem::path const& campaignPath)
    {
        batch::campaign::merge(campaignPath, "regimes");
        batch::campaign::summarize(campaignPath, "regimes");
    }

    inline void find_surface_outcome(std::filesystem::path const& campaignPath)
    {
        batch::campaign::merge(campaignPath, "surface");
        batch::campaign::summarize(campaignPath, "surface");
    }

    inline void find_surface_excess(std::filesystem::path const& campaignPath)
    {
        batch::campaign::merge(campaignPath, "surface_excess");
        batch::campaign::summarize(campaignPath, "surface_excess");
    }

    inline void find_pore_growth(std::filesystem::path const& path)
    {
        find_regime_outcome(path);
        generate_pore_growth(path);
    }

    inline void find_amplitude_profiles(std::filesystem::path const& campaignPath)
    {
        find_regime_outcome(campaignPath);
        generate_amplitude_profiles(campaignPath, 0.01);
    }
}
