#include "campaigns/make_campaign.h"
#include <boost/ut.hpp>

namespace
{
    namespace ut = boost::ut;
    using namespace boost::ut::literals;
    using namespace physics::unit::literals;
    namespace spins = study::magnetism::setup;

    template <class Model>
    concept HasSettings = requires (Model const& model) { model.settings(); };

    using BareModel = kmc::Model<study::dealloying::Model::Microstate,
        kmc::Kinetics, study::dealloying::Processes>;
    static_assert(!HasSettings<BareModel>);

    ut::suite<"campaigns.construction"> construction = [] {
        "model settings select configured categories when available"_test = [] {
            study::dealloying::Model const alloy;
            ut::expect(alloy.settings() == alloy.kinetics().settings(study::dealloying::Processes::categories()));
            ut::expect(!alloy.settings().contains("deposition prefactor"));

            study::catalysis::ZGBModel const zgb;
            ut::expect(zgb.settings() == zgb.kinetics().settings());
        };

        "a setup list selects the algorithm and bounds each run independently"_test = [] {
            auto campaign = study::make_campaign("Temperature scan", {
                spins::ising(300_K, 4_nm),
                spins::ising(900_K, 4_nm)
            }, 37);
            static_assert(std::same_as<decltype(campaign),
                study::magnetism::Campaign<study::magnetism::model::Ising>>);
            ut::expect(campaign.sample_count() == 2u);
            ut::expect(campaign.setups.front().model.temperature() == 300_K);
            ut::expect(campaign.setups.back().model.temperature() == 900_K);
            ut::expect(campaign.setups.front().model.hamiltonian().coupling() == 10_meV);
            auto changed = campaign.analysis_plan({});
            changed.get<simulation::limit::Attempts>().set_limit(1);
            auto plan = campaign.analysis_plan({});
            decltype(campaign)::Simulation simulation{campaign.setups.front()};
            simulation.run(plan);
            ut::expect(simulation.attempts() == 37u);
        };

        "a generated scan retains order and field values"_test = [] {
            std::vector setups{spins::chiral(20_K, 1_T, 4_nm)};
            setups.push_back(spins::chiral(20_K, 2_T, 4_nm));
            auto campaign = study::make_campaign("Field scan", std::move(setups));
            ut::expect(campaign.setup_name(0) != campaign.setup_name(1));
            auto const& interactions = campaign.setups.back().model.hamiltonian();
            ut::expect(interactions.magnetic_field().strength() == 2_T);
            ut::expect(interactions.parameters().dmi == 2_meV);
            ut::expect(campaign.analysis_plan({}).settings().contains("limit = 100000"));
        };

        "empty scans and zero attempt limits fail during construction"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                study::make_campaign("Empty", std::vector<study::dealloying::Setup>{});
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                study::make_campaign("Zero", {study::catalysis::setup::zgb()}, 0);
            }));
        };
    };
}
