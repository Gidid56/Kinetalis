#include "pch.h"
#include "campaigns.h"
#include "dealloying/configurations/configurations.h"
#include "dealloying/analysis/descriptor_format.h"
#include "simulation/random_engine.h"
#include "kmc/control.h"
#include "output/diagnostics.h"
#include "output/rate_classes.h"
#include <stdexcept>

using namespace physics::unit::literals;

namespace studies::dealloying::projects::monolayer
{
    namespace
    {
        Setup layer(physics::Fraction x0, ElectricPotential potential,
            Length side, bool gas, lattice::Indices surface_orientation)
        {
            if (not std::isfinite(x0.value()) or x0 < 0 or x0 > 1)
                throw std::invalid_argument{"Monolayer Au fraction must be between 0 and 1."};

            Setup setup;
            setup.make_configuration = [=](simulation::RandomEngine& rng) {
                using enum chemistry::Element;
                const auto composition = gas
                    ? chemistry::Composition{ { Au, x0 } }
                    : chemistry::Composition{ { Au, x0 }, { Ag, physics::complement(x0) } };
                auto crystal{ configurations::monolayer(rng, composition, side, surface_orientation) };
                crystal.mark_pristine();
                return crystal;
            };
            setup.model.kinetics().set_electrochemical_parameters(kinetics::rate_laws::tst)
                .set_temperature(300_K).set_potential(potential).set_bond_energy(0.15_eV);
            const auto spacing{ configurations::monolayer_spacing(surface_orientation) };
            auto& dissolution{ setup.model.processes().get<Dissolution>() };
            dissolution.max_coordination = 9;
            dissolution.spacing = spacing;
            setup.model.processes().get<Diffusion>().spacing = spacing;
            setup.name = std::format("{}; Au = {:.15g} at.%; side = {:nm}; E = {:V}; T = 300 K; orientation = ({},{},{})",
                gas ? "Au gas coverage" : "Ag-Au alloy",x0.value() * 100.0,side,potential,surface_orientation.x(),surface_orientation.y(),surface_orientation.z());
            return setup;
        }

        Campaign make_campaign(std::string name)
        {
            return Campaign{
                .name = std::move(name),
                .seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d",
                .replicate_count = 1,
                .analysis_plan = [](std::filesystem::path const& path) {
                    kmc::AnalysisPlan<Model> plan;
                    plan.add<output::Config<Model>>(path);
                    plan.add<output::RateClasses<Model>>(path);
                    plan.add<output::Time>(path);
                    plan.add<output::Performance>(path);
                    plan.add<control::StepLimit>(1'000'000);
                    plan.set_resolution({1000,1.5});
                    plan.add<output::Lattice<>>(path).set_resolution({10000,2.0});
                    return plan;
                },
            };
        }
    }

    Setup alloy(physics::Fraction x0, ElectricPotential potential, Length side,
        lattice::Indices surface_orientation)
    {
        return layer(x0,potential,side,false,surface_orientation);
    }

    Setup gas(physics::Fraction coverage, Length side,
        lattice::Indices surface_orientation)
    {
        return layer(coverage,0_V,side,true,surface_orientation);
    }

    Campaign dealloying()
    {
        auto campaign{ make_campaign("monolayer dealloying competition") };
        for (auto potential : {0.75_V,0.85_V,0.95_V,1.05_V})
            campaign.setups.push_back(alloy(0.25,potential));
        return campaign;
    }

    Campaign coarsening()
    {
        auto campaign{ make_campaign("Au monolayer lattice-gas phase separation") };
        campaign.setups.push_back(gas(0.25));
        return campaign;
    }
}
