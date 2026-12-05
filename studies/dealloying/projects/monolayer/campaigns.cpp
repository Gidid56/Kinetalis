#include "pch.h"
#include "campaigns.h"
#include "dealloying/configurations/configurations.h"
#include "dealloying/analysis/descriptor_format.h"
#include "simulation/random_engine.h"
#include "output/diagnostics.h"
#include "output/rate_classes.h"
#include <stdexcept>

namespace studies::dealloying::projects::monolayer
{
    namespace
    {
        Setup layer(chemistry::Composition::Quantity x0, ElectricPotential potential,
            Length side, bool gas, lattice::Indices surface_orientation)
        {
            if (x0 > 100)
                throw std::invalid_argument{"Monolayer Au fraction must be between 0 and 100."};

            Setup setup;
            setup.make_lattice = [=] {
                using enum chemistry::Element;
                return configurations::monolayer(
                    chemistry::Composition{ { Au, x0 }, { gas ? none : Ag, 100 - x0 } }, side, surface_orientation);
            };
            setup.model.kinetics().set_constants(kinetics::rate_laws::tst)
                .set_temperature(300_K).set_potential(potential).set_bond_energy(0.15_eV);
            const auto lower_bound{ configurations::monolayer_lower_bound(surface_orientation) };
            auto& dissolution{ setup.model.processes().get<Dissolution>() };
            dissolution.max_coordination = 9;
            dissolution.lower_bound = lower_bound;
            setup.model.processes().get<Diffusion>().lower_bound = lower_bound;
            setup.name = std::format("{}; Au = {} at.%; side = {:nm}; E = {:V}; T = 300 K; orientation = ({},{},{})",
                gas ? "Au gas coverage" : "Ag-Au alloy",x0,side,potential,surface_orientation.x(),surface_orientation.y(),surface_orientation.z());
            return setup;
        }

        Campaign make_campaign(std::string name)
        {
            return Campaign{
                .name = std::move(name),
                .seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d",
                .replicate_count = 1,
                .analysis_plan = [](std::filesystem::path const& path) {
                    kmc::AnalysisPlan plan;
                    plan.add<output::Config>(path);
                    plan.add<output::RateClasses<Model>>(path);
                    plan.add<output::Time>(path);
                    plan.add<output::Performance>(path);
                    plan.add<control::StepLimit>(1'000'000);
                    plan.set_resolution({1000,1.5});
                    plan.add<output::Lattice>(path).set_save_bulk(true).set_resolution({10000,2.0});
                    return plan;
                },
            };
        }
    }

    Setup alloy(chemistry::Composition::Quantity x0, ElectricPotential potential, Length side,
        lattice::Indices surface_orientation)
    {
        return layer(x0,potential,side,false,surface_orientation);
    }

    Setup gas(chemistry::Composition::Quantity coverage, Length side,
        lattice::Indices surface_orientation)
    {
        return layer(coverage,0_V,side,true,surface_orientation);
    }

    Campaign dealloying()
    {
        auto campaign{ make_campaign("monolayer dealloying competition") };
        for (auto potential : {0.75_V,0.85_V,0.95_V,1.05_V})
            campaign.setups.push_back(alloy(25,potential));
        return campaign;
    }

    Campaign coarsening()
    {
        auto campaign{ make_campaign("Au monolayer lattice-gas phase separation") };
        campaign.setups.push_back(gas(25));
        return campaign;
    }
}
