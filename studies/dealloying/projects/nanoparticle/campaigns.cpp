#include "pch.h"
#include "campaigns.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "simulation/limits.h"

#include "kmc/observers/time.h"
#include "kmc/observers/surface.h"

#include <array>

using namespace physics::unit::literals;

namespace study::dealloying::project::nanoparticle
{
    Campaign size_scan()
    {
        // McCue et al., PRL 108, 225503 (2012): nominal radii in atom diameters.
        const auto atom_diameter{ 2u * chemistry::Atom{ chemistry::Element::Au }.display_radius() };
        constexpr std::array radii{ 8u, 11u, 18u, 30u };
        constexpr std::array<physics::Fraction, 3> compositions{ 0.15, 0.25, 0.35 };

        Campaign campaign;
        campaign.name = "nanoparticle size scan";
        campaign.seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d";
        campaign.replicate_count = 1;
        campaign.analysis_plan = [](std::filesystem::path const& path) {
            auto plan = analysis::plan::basic(path);
            plan.add<kmc::observer::Time>(path);
            plan.add<kmc::observer::Surface>(path);
            plan.add<simulation::limit::Runtime>().set_limit(1_min);
            return plan;
        };

        for (auto x0 : compositions)
            for (auto radius : radii)
                campaign.setups.emplace_back(
                    setup::nanoparticle(x0, 0.98_V, 300_K, radius * atom_diameter));

        return campaign;
    }
}
