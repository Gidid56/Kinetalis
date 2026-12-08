#include "pch.h"
#include "campaigns.h"
#include "dealloying/configurations/configurations.h"
#include "dealloying/analysis/plans.h"
#include "kmc/control.h"
#include "output/diagnostics.h"
#include "output/surface.h"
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
                .name = junction ? "nanorod junction size scan" : "nanorod size scan",
                .seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d",
                .replicate_count = 1,
                .analysis_plan = [](std::filesystem::path const& path) {
                    auto plan{ analysis::plans::basic(path) };
                    plan.add<output::Time>(path);
                    plan.add<output::Surface<>>(path);
                    plan.add<output::Lattice<>>(path).set_resolution({1000,2.0});
                    plan.add<control::WallTimeLimit>(1_min);
                    return plan;
                },
            };
            for (physics::Fraction x0 : {0.15,0.25,0.35})
                for (auto r : {8u,11u,18u,30u})
                {
                    Setup setup;
                    const lattice::Radius radius{r * diameter};
                    setup.make_configuration = [=](simulation::RandomEngine& rng) {
                        using enum chemistry::Element;
                        chemistry::Composition alloy{{Ag,physics::complement(x0)},
                            {Au,x0}};
                        auto crystal{ junction ? configurations::nanorod_junction(rng, alloy,radius) :
                            configurations::nanorod(rng, alloy,radius) };
                        crystal.mark_pristine();
                        return crystal;
                    };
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
