#include "pch.h"
#include "campaigns.h"
#include "setups.h"
#include "profiles.h"
#include "dealloying/configurations/configurations.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/analysis/electrochemistry.h"
#include "output/composition_profile.h"
#include "kmc/control.h"
#include "output/diagnostics.h"
#include <cmath>

using namespace physics::unit::literals;

namespace studies::dealloying::projects::film_detachment
{
    namespace
    {
        enum class Profile { uniform, stepped, linear, exponential };

        Setup film(Length side, Length height, Length base, Profile profile, Length decay = 18.8_nm)
        {
            Setup setup;
            setup.make_configuration = [=](simulation::RandomEngine& rng) {
                // Bounds use the rounded cell dimensions, not nominal dimensions.
                auto crystal{ configurations::thin_film(rng, 0.25, side, height, base, {1,1,1},
                    [=](configurations::Atomic& lattice, simulation::RandomEngine& rng) {
                        const auto half_height{ lattice.geometry().shape().parameters().z() / 2u };
                        const auto substrate{ base };
                        const auto bottom{ substrate - half_height };
                        const auto top{ half_height - substrate };
                        const auto midpoint{ bottom + (top - bottom) / 2u };
                        switch (profile)
                        {
                            case Profile::uniform: break;
                            case Profile::stepped: stepped(bottom, midpoint)(lattice, rng); break;
                            case Profile::linear: linear(0.25, bottom, midpoint)(lattice, rng); break;
                            case Profile::exponential:
                                lattice.gradient_fill(rng,
                                    chemistry::Composition{{chemistry::Element::Ag,0.50},{chemistry::Element::Au,0.50}},
                                    bottom,
                                    chemistry::Composition{{chemistry::Element::Ag,0.75},{chemistry::Element::Au,0.25}},
                                    top, [=](double x) {
                                        return 1 - std::exp(-x * (top - bottom).value() / decay.value());
                                    });
                                break;
                        }
                    }) };
                crystal.mark_pristine();
                return crystal;
            };
            setup.model.kinetics().set_electrochemical_parameters(kinetics::rate_laws::erlebacher)
                .set_temperature(300_K).set_potential(1.1_V).set_bond_energy(0.15_eV);
            setup.model.processes().get<process::Dissolution>().max_coordination = 9;
            setup.name = std::format("film; side = {:nm}; height = {:nm}; substrate = {:nm}; profile = {}",
                side, height, base, magic_enum::enum_name(profile));
            if (profile == Profile::exponential)
                setup.name += std::format("; decay = {:nm}", decay);
            return setup;
        }

        Campaign make_campaign(std::string name, std::size_t replicates, kmc::Step steps, bool snapshots)
        {
            return Campaign{
                .name = std::move(name),
                .seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d",
                .replicate_count = replicates,
                .analysis_plan = [=](std::filesystem::path const& path) {
                    auto plan{ analysis::plans::basic(path) };
                    plan.add<output::CompositionProfile<>>(path, math::Axis::z, std::vector{chemistry::Element::Ag, chemistry::Element::Au});
                    plan.add<analysis::Electrochemistry>(path);
                    plan.add<control::StepLimit>(steps);
                    plan.set_resolution({1000,1.5});
                    if (snapshots)
                        plan.add<output::Lattice<>>(path).set_save_bulk(true).set_resolution({1000,1.5});
                    return plan;
                },
            };
        }
    }

    Campaign uniform_film()
    {
        auto campaign{ make_campaign("2022 uniform film", 100, 10'000'000'000ULL, false) };
        campaign.setups.push_back(film(40_nm,60_nm,5_nm,Profile::uniform));
        return campaign;
    }

    Campaign pillar()
    {
        auto campaign{ make_campaign("2022 supported pillar", 1, 1'000'000'000ULL, true) };
        campaign.setups.push_back(supported_pillar());
        return campaign;
    }

    Campaign composition_profiles()
    {
        auto campaign{ make_campaign("2025 film profiles", 1, 10'000'000'000ULL, true) };
        for (auto profile : {Profile::uniform,Profile::stepped,Profile::linear,Profile::exponential})
            campaign.setups.push_back(film(60_nm,90_nm,7.5_nm,profile));
        return campaign;
    }

    Campaign decay_length_scan()
    {
        auto campaign{ make_campaign("2025 exponential decay lengths", 1, 10'000'000'000ULL, true) };
        campaign.setups.push_back(film(60_nm,90_nm,7.5_nm,Profile::uniform));
        for (auto decay : {2.3_nm,4.7_nm,9.4_nm,18.8_nm})
            campaign.setups.push_back(film(60_nm,90_nm,7.5_nm,Profile::exponential,decay));
        return campaign;
    }
}
