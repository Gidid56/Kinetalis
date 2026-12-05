#include "pch.h"
#include "campaigns.h"
#include "dealloying/configurations/configurations.h"
#include "dealloying/analysis/descriptor_format.h"
#include "output/composition.h"
#include "output/diagnostics.h"
#include "output/rate_classes.h"
#include "output/surface.h"

namespace studies::dealloying::projects::ternary
{
    Setup nanoparticle(chemistry::Composition composition, ElectricPotential potential,
        physics::quantity::Radius radius)
    {
        Setup setup;
        setup.make_lattice = [=] {
            return configurations::nanoparticle(composition,radius);
        };
        setup.model.kinetics().set_constants(kinetics::rate_laws::tst)
            .set_temperature(300_K).set_potential(potential).set_bond_energy(0.15_eV);
        setup.name = std::format("ternary particle; composition = {}; r = {:nm}; E = {:V}; T = 300 K",
            composition,radius,potential);
        return setup;
    }

    Campaign dealloying()
    {
        using enum chemistry::Element;
        Campaign campaign{
            .name = "ideal ternary dealloying",
            .seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d",
            .replicate_count = 1,
            .analysis_plan = [](std::filesystem::path const& path) {
                kmc::AnalysisPlan plan;
                plan.add<output::Config>(path);
                plan.add<output::RateClasses<Model>>(path);
                plan.add<output::Composition>(path);
                plan.add<output::Time>(path);
                plan.add<output::Surface>(path);
                plan.add<output::Performance>(path);
                plan.add<output::Lattice>(path).set_resolution({1000,1.5});
                plan.add<control::DurationLimit>(1_min);
                return plan;
            },
        };
        campaign.setups.push_back(nanoparticle(chemistry::Composition{{Ag,37},{Cu,38},{Au,25}},0.98_V));
        return campaign;
    }
}
