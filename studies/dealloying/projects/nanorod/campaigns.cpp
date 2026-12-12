#include "pch.h"
#include "campaigns.h"
#include "dealloying/setups/setups.h"
#include "dealloying/analysis/plans.h"
#include "simulation/limit.h"
#include "microstate/atomic/recorder.h"
#include "kmc/observers/time.h"
#include "kmc/observers/surface.h"
#include <array>

using namespace physics::unit::literals;

namespace studies::dealloying::projects::nanorod
{
    namespace
    {
        Campaign scan(bool junction)
        {
            const auto diameter{ 2u * chemistry::Atom{chemistry::Element::Au}.display_radius() };
            Campaign campaign{
                .parameters = {
                    .name = junction ? "nanorod junction size scan" : "nanorod size scan",
                    .seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d",
                    .replicate_count = 1,
                },
                .analysis_plan = [](std::filesystem::path const& path) {
                    auto plan{ analysis::plans::basic(path) };
                    plan.add<kmc::observers::Time>(path);
                    plan.add<kmc::observers::Surface>(path);
                    plan.add<microstate::atomic::Recorder>(path).set_resolution({1000,2.0});
                    plan.add<simulation::limit::Runtime>().set_limit(1_min);
                    return plan;
                },
            };
            for (physics::Fraction x0 : {0.15,0.25,0.35})
                for (auto r : {8u,11u,18u,30u})
                {
                    const lattice::Radius radius{r * diameter};
                    using enum chemistry::Element;
                    chemistry::Composition alloy{{Ag,physics::complement(x0)},
                        {Au,x0}};
                    auto setup{ junction ? setups::nanorod_junction(alloy,radius) :
                        setups::nanorod(alloy,radius) };
                    setup.model.kinetics().set_electrochemical_parameters(kinetics::rate_laws::erlebacher)
                        .set_potential(0.98_V).set_temperature(300_K);
                    setup.name = std::format("r = {:nm}; x_Au = {:.15g}; T = 300 K; E = 0.98 V",radius,x0.value() * 100.0);
                    campaign.setups.push_back(std::move(setup));
                }
            return campaign;
        }
    }

    Campaign size_scan() { return scan(false); }
    Campaign junction_scan() { return scan(true); }
}
