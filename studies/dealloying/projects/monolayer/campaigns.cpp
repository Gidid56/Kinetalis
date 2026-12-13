#include "pch.h"
#include "campaigns.h"
#include "dealloying/setups/setups.h"
#include "dealloying/analysis/descriptor_format.h"
#include "simulation/rng.h"
#include "simulation/limit.h"
#include "kmc/observers/settings.h"
#include "simulation/performance.h"
#include "microstate/recorder.h"
#include "kmc/observers/time.h"
#include "kmc/observers/rate_classes.h"
#include <stdexcept>

using namespace physics::unit::literals;
using microstate::format::XYZ;

namespace studies::dealloying::projects::monolayer
{
    namespace
    {
        Setup layer(physics::Fraction x0, ElectricPotential potential,
            Length side, bool gas, lattice::MillerIndices surface_orientation)
        {
            if (not std::isfinite(x0.value()) or x0 < 0 or x0 > 1)
                throw std::invalid_argument{"Monolayer Au fraction must be between 0 and 1."};

            Setup setup;
            using enum chemistry::Element;
            const auto composition = gas
                ? chemistry::Composition{ { Au, x0 } }
                : chemistry::Composition{ { Au, x0 }, { Ag, physics::complement(x0) } };
            auto initial{ setups::monolayer(composition, side, surface_orientation) };
            setup.geometry.emplace(*initial.geometry);
            setup.initialize = std::move(initial.initialize);
            setup.initializer_geometry_storage = initial.initializer_geometry_storage;
            setup.model.kinetics().set_electrochemical_parameters(kinetics::rate_laws::tst)
                .set_temperature(300_K).set_potential(potential).set_bond_energy(0.15_eV);
            const auto spacing{ setups::monolayer_spacing(surface_orientation) };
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
            Campaign campaign;
            campaign.name = std::move(name);
            campaign.seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d";
            campaign.replicate_count = 1;
            campaign.analysis_plan = [](std::filesystem::path const& path) {
                AnalysisPlan plan;
                plan.add<kmc::observers::Settings>(path);
                plan.add<kmc::observers::RateClasses>(path);
                plan.add<kmc::observers::Time>(path);
                plan.add<simulation::Performance>(path);
                plan.add<simulation::limit::Steps>().set_limit(1'000'000);
                plan.set_resolution({1000,1.5});
                plan.add<microstate::Recorder>(path).set_format(XYZ{}).set_resolution({10000,2.0});
                return plan;
            };

            return campaign;
        }
    }

    Setup alloy(physics::Fraction x0, ElectricPotential potential, Length side,
        lattice::MillerIndices surface_orientation)
    {
        return layer(x0,potential,side,false,surface_orientation);
    }

    Setup gas(physics::Fraction coverage, Length side,
        lattice::MillerIndices surface_orientation)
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
