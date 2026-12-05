#include "pch.h"
#include "outcomes.h"
#include "batch/campaign.h"

namespace studies::dealloying::postprocess
{
    void summarize_regimes(std::filesystem::path const& campaignPath)
    {
        batch::campaign::merge(campaignPath, "regimes");
        batch::campaign::summarize(campaignPath, "regimes");
    }

    void summarize_surface(std::filesystem::path const& campaignPath)
    {
        batch::campaign::merge(campaignPath, "surface");
        batch::campaign::summarize(campaignPath, "surface");
    }

    void summarize_surface_excess(std::filesystem::path const& campaignPath)
    {
        batch::campaign::merge(campaignPath, "surface_excess");
        batch::campaign::summarize(campaignPath, "surface_excess");
    }
}
