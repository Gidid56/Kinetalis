#pragma once
#include "batch/campaign.h"
#include "dealloying/postprocess/amplitude_profiles.h"
#include "dealloying/postprocess/pore_growth.h"

namespace studies::dealloying::postprocess
{
    inline void summarize_regimes(std::filesystem::path const& campaignPath)
    {
        batch::campaign::merge(campaignPath, "regimes");
        batch::campaign::summarize(campaignPath, "regimes");
    }

    inline void summarize_surface(std::filesystem::path const& campaignPath)
    {
        batch::campaign::merge(campaignPath, "surface");
        batch::campaign::summarize(campaignPath, "surface");
    }

    inline void summarize_surface_excess(std::filesystem::path const& campaignPath)
    {
        batch::campaign::merge(campaignPath, "surface_excess");
        batch::campaign::summarize(campaignPath, "surface_excess");
    }

    inline void process_pore_growth(std::filesystem::path const& path)
    {
        summarize_regimes(path);
        generate_pore_growth(path);
    }

    inline void process_amplitude_profiles(std::filesystem::path const& campaignPath)
    {
        summarize_regimes(campaignPath);
        generate_amplitude_profiles(campaignPath, 0.01);
    }
}
