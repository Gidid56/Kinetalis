#include "pch.h"
#include "campaigns.h"
#include "cluster_distribution.h"
#include "dealloying/configurations/configurations.h"
#include "dealloying/analysis/descriptor_format.h"
#include "simulation/random_engine.h"
#include "output/diagnostics.h"
#include "output/rate_classes.h"
#include <limits>
#include <stdexcept>

namespace studies::dealloying::projects::monolayer
{
    namespace
    {
        Setup layer(chemistry::Composition::Quantity x0, ElectricPotential potential,
            Length side, bool gas)
        {
            if (x0 > 100)
                throw std::invalid_argument{"Monolayer Au fraction must be between 0 and 100."};

            Setup setup;
            setup.make_lattice = [=] {
                using enum chemistry::Element;
                auto lattice{ configurations::monolayer(100,Pt,Au,side) };
                auto fill{ lattice.fill_function() };
                lattice.set_fill_function([=](Lattice& lattice,simulation::RandomEngine& rng) {
                    fill(lattice,rng);
                    // The recovered sheet is nominally one atomic layer wide.
                    // Select its lowest plane explicitly if it contains more than one.
                    double plane{ std::numeric_limits<double>::infinity() };
                    for (auto const& site : lattice.sites())
                        if (site.element() == Au)
                            plane = std::min(plane,site.position().z().value());
                    if (not std::isfinite(plane))
                        throw std::logic_error{"No adsorbate plane in monolayer geometry."};

                    chemistry::Composition composition{{Au,x0},{gas ? none : Ag,100-x0}};
                    for (auto& site : lattice.sites())
                        if (site.element() == Au)
                            site.set_element(lattice,
                                std::abs(site.position().z().value()-plane) <= lattice::epsilon::length.value()
                                    ? rng.element(composition) : none);
                    lattice.set_label(gas ? "Au lattice gas on Pt" : "Ag-Au monolayer on Pt");
                });
                return lattice;
            };
            setup.model.kinetics().set_constants(kinetics::rate_laws::tst)
                .set_temperature(300_K).set_potential(potential).set_bond_energy(0.15_eV);
            setup.model.processes().get<process::Dissolution>().max_coordination = 9;
            setup.name = std::format("{}; Au = {} at.%; side = {:nm}; E = {:V}; T = 300 K",
                gas ? "Au gas coverage" : "Ag-Au alloy",x0,side,potential);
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
                    plan.add<ClusterDistribution>(path);
                    plan.add<control::StepLimit>(1'000'000);
                    plan.set_resolution({1000,1.5});
                    plan.add<output::Lattice>(path).set_resolution({10000,2.0});
                    return plan;
                },
            };
        }
    }

    Setup alloy(chemistry::Composition::Quantity x0, ElectricPotential potential, Length side)
    {
        return layer(x0,potential,side,false);
    }

    Setup gas(chemistry::Composition::Quantity coverage, Length side)
    {
        return layer(coverage,0_V,side,true);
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
