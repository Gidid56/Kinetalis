#include "../../support/simulation_fixture.h"
#include "output/diagnostics.h"
#include "dealloying/analysis/regime.h"
#include "output/surface.h"
#include <chrono>
#include <filesystem>
#include <format>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    using namespace test::simulation_fixture;

    using Condition = studies::dealloying::analysis::Regime::Condition;
    static_assert(magic_enum::enum_contains(Condition::none));
    static_assert(enums::array<Condition, int>{}.size() == 6);

    ut::suite<"dealloying.regime"> tests = [] {
        "named zero regime condition remains indexable"_test = [] {
            enums::array<Condition, int> conditions{};
            conditions[Condition::none] = 1;
            ut::expect(conditions.at(Condition::none) == 1);
            ut::expect(std::format("{}", Condition::none) == "none");
        };

        "regime surface tracks events even without passivation detection"_test = [] {
            using Regime = studies::dealloying::analysis::Regime;
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };

            const auto root{ std::filesystem::temp_directory_path() /
                std::format("kinetalis-regime-surface-{}",
                    std::chrono::steady_clock::now().time_since_epoch().count()) };
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{ root };

            AnalysisPlan plan;
            auto& regime{ plan.add<Regime>(root / "regime") };
            auto& reference{ plan.add<output::Surface>(root / "reference") };
            plan.add<control::StepLimit>(40);

            ut::expect(not plan.requires_class_counts());
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(ut::eq(regime.surface().sites(), reference.sites()));
            ut::expect(ut::eq(regime.surface().bonds(), reference.bonds()));
            ut::expect(ut::eq(regime.surface().sites(), simulation.lattice().surface_atoms()));
            ut::expect(ut::eq(regime.surface().bonds(), simulation.lattice().broken_bonds()));
        };

        "regime arrest detection enables kinetic-class counts on demand"_test = [] {
            using Regime = studies::dealloying::analysis::Regime;

            AnalysisPlan plain;
            auto& plain_regime{ plain.add<Regime>() };
            ut::expect(not plain.requires_class_counts());
            plain_regime.set_marker_conditions(Regime::Condition::porous);
            ut::expect(not plain.requires_class_counts());

            AnalysisPlan marker_only;
            marker_only.add<Regime>().set_marker_conditions(Regime::Condition::arrested);
            ut::expect(marker_only.requires_class_counts());

            AnalysisPlan stopping;
            auto& regime{ stopping.add<Regime>() };
            regime.set_stop_conditions(Regime::Condition::arrested)
                .set_threshold(Regime::Condition::arrested, 0.0);
            stopping.add<control::StepLimit>(5);
            ut::expect(stopping.requires_class_counts());

            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            ut::expect(not simulation.class_counts_enabled());
            ut::expect(simulation.run(stopping) == simulation::Status::analysed);
            ut::expect(simulation.class_counts_enabled());
            expect_reference_state(simulation, setup.model.processes(), simulation.step());
        };
    };
}
