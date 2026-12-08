#include "../support/simulation_fixture.h"
#include "output/diagnostics.h"
#include "kmc/control.h"
#include "output/composition.h"
#include "output/kinetic_activity.h"
#include "output/kinetic_statistics.h"
#include "output/site_population.h"
#include "output/event_flux.h"
#include "utility/csv.h"
#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <optional>
#include <ranges>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

// Test descriptors have their own CSV presentation contract; production
// descriptor formats are covered by the dealloying kinetic-model tests.
namespace output
{
    template <>
    struct DescriptorFormat<test::simulation_fixture::Descriptor>
    {
        using Descriptor = test::simulation_fixture::Descriptor;
        static constexpr std::string_view header() { return "key:event,key:element,key:coordination,key:details"; }
        static std::string label(Descriptor const& d)
        {
            return std::format("{}_{}_{}", magic_enum::enum_name(d.event), d.element, static_cast<unsigned>(d.coordination));
        }
        static std::string row(Descriptor const& d)
        {
            return std::format("{},{},{},", magic_enum::enum_name(d.event), d.element, static_cast<unsigned>(d.coordination));
        }
    };
}

namespace
{
    using namespace kmc;
    using namespace test::simulation_fixture;

    ut::suite<"output.observers"> tests = [] {
        "new analysis sessions initialize writers and schedule snapshots relative to their origin"_test = [] {
            struct Probe final : output::Writer
            {
                std::vector<Observer::Snapshot> snapshots;
                std::size_t starts{}, completions{};
                std::string_view name() const override { return "session-probe"; }
                void capture_init(Simulation const&) override { ++starts; }
                void capture_snapshot(Simulation const& simulation) override
                {
                    snapshots.push_back({ simulation.step(), simulation.time() });
                }
                void capture_final(Simulation const&) override { ++completions; }
            };

            TestSimulation simulation{ make_setup() };
            AnalysisPlan<TestModel> first;
            first.add<control::StepLimit>(5);
            ut::expect(simulation.run(first) == simulation::Status::analysed);
            const auto start_time{ simulation.time() };

            AnalysisPlan<TestModel> second;
            auto& probe{ second.add<Probe>().set_resolution({ 2, 2.0 }) };
            second.add<output::EventFlux>();
            second.add<control::StepLimit>(14);
            ut::expect(simulation.run(second) == simulation::Status::analysed);
            ut::expect(probe.starts == 1u and probe.completions == 1u);
            std::vector<Step> steps;
            for (auto const& snapshot : probe.snapshots)
                steps.push_back(snapshot.step);
            ut::expect(steps == std::vector<Step>{ 5, 7, 9, 13, 14 });
            if (not probe.snapshots.empty())
                ut::expect(probe.snapshots.front().time == start_time);
        };

        "terminal rejection does not duplicate a step snapshot"_test = [] {
            struct StopAfterRejection final : Observer
            {
                bool rejected{};
                std::string_view name() const override { return "stop-after-rejection"; }
                void observe_selected(event::Record const& record) override
                {
                    rejected = record.outcome == event::Outcome::rejected;
                }
                bool stop_requested(Simulation const& simulation) const override
                {
                    return rejected or simulation.step() >= 120;
                }
            };
            struct Probe final : output::Writer
            {
                std::vector<Observer::Snapshot> snapshots;
                std::optional<Observer::Snapshot> terminal;
                std::string_view name() const override { return "snapshot-probe"; }
                void capture_snapshot(Simulation const& simulation) override
                {
                    snapshots.push_back({ simulation.step(), simulation.time() });
                }
                void capture_final(Simulation const& simulation) override
                {
                    terminal = Observer::Snapshot{ simulation.step(), simulation.time() };
                }
            };

            TestSimulation simulation{ make_setup() };
            AnalysisPlan<TestModel> plan;
            auto& probe{ plan.add<Probe>().set_resolution({ 1, 1.0 }) };
            auto& stop{ plan.add<StopAfterRejection>() };
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(stop.rejected);
            ut::expect(probe.terminal.has_value() and not probe.snapshots.empty());
            if (not probe.terminal or probe.snapshots.empty())
                return;
            ut::expect(probe.snapshots.size() == simulation.step() + 1);
            ut::expect(probe.snapshots.back().step == simulation.step());
            ut::expect(probe.snapshots.back().time < simulation.time());
            ut::expect(probe.terminal->step == simulation.step());
            ut::expect(probe.terminal->time == simulation.time());
            for (std::size_t i{}; i < probe.snapshots.size(); ++i)
                ut::expect(probe.snapshots[i].step == i);
        };

        "kinetic activity includes the full static class range before any event"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<SiteRule>().enabled = false;
            setup.model.processes().get<ClusterRule>().enabled = false;
            TestSimulation simulation{ setup };

            auto const root{ std::filesystem::temp_directory_path() /
                std::format("kinetalis-static-activity-{}",
                    std::chrono::steady_clock::now().time_since_epoch().count()) };
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{ root };

            AnalysisPlan<TestModel> plan;
            plan.add<output::KineticActivity<TestModel>>(root);
            ut::expect(simulation.run(plan) == simulation::Status::exhausted);

            auto const activity{ utility::csv::Table{}.read(root / "kinetic_activity/activity") };
            auto const weighted{ utility::csv::Table{}.read(
                root / "kinetic_activity/time_weighted_activity") };
            auto const count{ simulation.model().kinetics().number_keys() };
            ut::expect(ut::eq(activity.front().size(), count + 1));
            ut::expect(ut::eq(weighted.front().size(), count + 1));
            for (std::size_t key{ 1 }; key < count; ++key)
            {
                auto const descriptor{ simulation.model().kinetics().descriptor(
                    static_cast<RateClassKey>(key)) };
                auto const label{ output::DescriptorFormat<Descriptor>::label(descriptor) };
                ut::expect(activity.front()[key + 1] == label);
                ut::expect(weighted.front()[key + 1] == label);
                ut::expect(not simulation.kinetics().kinetic_classes()[key].is_initialized());
            }
        };

        "kinetic statistics request only the necessary observer services"_test = [] {
            using Statistics = output::KineticStatistics<TestModel>;
            using Outcome = event::Outcome;
            using Subscription = Observer::Subscription;

            AnalysisPlan<TestModel> accepted;
            auto const& a{ accepted.add<Statistics>().set_outcomes({ Outcome::accepted }) };
            ut::expect(not accepted.requires_class_counts());
            ut::expect(Observer::has_subscription(
                static_cast<Observer const&>(a).subscriptions(), Subscription::selected));

            AnalysisPlan<TestModel> active;
            auto const& b{ active.add<Statistics>().set_outcomes({ Outcome::active }) };
            ut::expect(active.requires_class_counts());
            ut::expect(not Observer::has_subscription(
                static_cast<Observer const&>(b).subscriptions(), Subscription::selected));

            AnalysisPlan<TestModel> all;
            auto const& c{ all.add<Statistics>() };
            ut::expect(all.requires_class_counts());
            ut::expect(Observer::has_subscription(
                static_cast<Observer const&>(c).subscriptions(), Subscription::selected));
        };

        "legacy output observers write consistent predefined CSV columns"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            const auto root{ std::filesystem::temp_directory_path() /
                std::format("kinetalis-csv-test-{}",
                    std::chrono::steady_clock::now().time_since_epoch().count()) };

            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{ root };

            AnalysisPlan<TestModel> plan;
            plan.add<output::Composition>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            plan.add<output::Time>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            plan.add<output::KineticActivity<TestModel>>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            using Statistics = output::KineticStatistics<TestModel>;
            auto& statistics{ plan.add<Statistics>(root)
                .set_outcomes({ event::Outcome::active, event::Outcome::accepted })
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 }) };
            auto& site_population{ plan.add<output::SitePopulation>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 }) };
            plan.add<output::EventFlux>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            plan.add<CheckingObserver>(32, setup.model.processes());

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not statistics.counts().at(event::Outcome::accepted).empty())
                << "descriptor-based statistics record accepted kinetic events";
            ut::expect(not statistics.counts().at(event::Outcome::active).empty());
            ut::expect(statistics.counts().at(event::Outcome::rejected).empty());
            auto const statistics_root{ root / "kinetic_statistics" };
            ut::expect(std::filesystem::exists(statistics_root / "accepted" / "000000 step_0.csv"));
            ut::expect(std::filesystem::exists(statistics_root / "active" / "000000 step_0.csv"));
            ut::expect(not std::filesystem::exists(statistics_root / "rejected"));
            ut::expect(not std::filesystem::exists(statistics_root / "transitions"));

            std::map<output::SitePopulation::SiteKey, std::size_t> expected_sites;
            for (auto const& site : simulation.lattice().sites())
                if (site.is_occupied() and site.is_surface())
                    ++expected_sites[{ site.element(), site.coordination() }];
            for (auto const& [site, count] : expected_sites)
                ut::expect(ut::eq(site_population.counts().at(site), count))
                    << "physical site population matches complete lattice scan";
            for (auto const& [site, count] : site_population.counts())
                ut::expect(ut::eq(count, expected_sites[site]))
                    << "incremental site population contains no spurious sites";

            auto read_csv = [&](std::string const& filename, std::size_t expected_columns) {
                auto path{ root / filename };
                path += ".csv";
                std::ifstream stream{ path };
                ut::expect(stream.is_open()) << filename << " exists";
                std::vector<std::string> lines;
                for (std::string line; std::getline(stream, line);)
                {
                    ut::expect(ut::eq(static_cast<std::size_t>(
                        std::ranges::count(line, ',')) + 1, expected_columns))
                        << filename << " has a fixed number of CSV columns";
                    lines.push_back(std::move(line));
                }
                ut::expect(ut::that % lines.size() > 2) << filename << " has snapshot rows";
                return lines;
            };

            auto const site_columns{ lattice::active_elements.size() * lattice::max_coordination + 2 };
            for (auto const* file : {
                "site_population/site_count",
                "site_population/population",
                "site_population/time_weighted_site_count",
                "site_population/time_weighted_population"
            })
                read_csv(file, site_columns);

            auto const& classes{ simulation.kinetics().kinetic_classes() };
            auto lines{ read_csv("kinetic_activity/activity", classes.size() + 1) };
            read_csv("kinetic_activity/time_weighted_activity", classes.size() + 1);

            auto const activity_table{ utility::csv::Table{}.read(root / "kinetic_activity/activity") };
            auto const weighted_table{ utility::csv::Table{}.read(
                root / "kinetic_activity/time_weighted_activity") };
            ut::expect(activity_table.rows_match_header());
            ut::expect(weighted_table.rows_match_header());
            for (std::size_t key{ 1 }; key < classes.size(); ++key)
            {
                auto const label{ output::DescriptorFormat<Descriptor>::label(
                    simulation.model().kinetics().descriptor(static_cast<RateClassKey>(key))) };
                ut::expect(activity_table.front()[key + 1] == label)
                    << "class key has a stable label, including uninitialized classes " << key;
                ut::expect(weighted_table.front()[key + 1] == label)
                    << "weighted activity uses the same fixed class order";

                if (classes[key].is_initialized())
                    continue;

                for (std::size_t row{ 1 }; row < activity_table.size(); ++row)
                {
                    ut::expect(activity_table[row][key + 1] == "0")
                        << "unencountered classes have zero activity";
                    ut::expect(weighted_table[row][key + 1] == "0")
                        << "unencountered classes have zero weighted activity";
                }
            }

            // Three declared event types plus step and time, two fields per type.
            auto const flux_columns{ std::size_t{ 2 } +
                2 * (magic_enum::enum_values<event::Type>().size() - 1) };
            read_csv("event_flux", flux_columns);

            auto composition_path{ root / "composition.csv" };
            ut::expect(std::filesystem::exists(composition_path));
            auto const composition{ utility::csv::Table{}.read(composition_path) };
            ut::expect(composition.rows_match_header());
            ut::expect(ut::eq(composition.size(), std::size_t{ 34 }));
            utility::csv::Table::Row expected_composition_header{ "key:step", "time/s" };
            for (auto element : lattice::active_elements)
                expected_composition_header.push_back(std::format("{}_fraction", element));
            ut::expect(composition.front() == expected_composition_header)
                << "composition header uses the configured element order";

            auto const site_data{ utility::csv::Table{}.read(root / "site_population/site_count") };
            ut::expect(site_data.rows_match_header());
            utility::csv::Table::Row expected_site_header{ "key:step", "time/s" };
            for (auto element : lattice::active_elements)
                for (lattice::Coordination coordination{}; coordination < lattice::max_coordination;
                    ++coordination)
                    expected_site_header.push_back(std::format("{}_{}",
                        magic_enum::enum_name(element), static_cast<unsigned>(coordination)));
            ut::expect(site_data.front() == expected_site_header)
                << "surface populations retain every predefined element/coordination class";

            read_csv("time", 2);

            for (auto const& name : {
                "composition", "time",
                "kinetic_activity/activity", "kinetic_activity/time_weighted_activity",
                "site_population/site_count", "site_population/population",
                "site_population/time_weighted_site_count",
                "site_population/time_weighted_population", "event_flux"
            })
            {
                auto data{ root / name };
                data += ".data.csv";
                auto schema{ root / name };
                schema += ".schema.csv";
                ut::expect(not std::filesystem::exists(data))
                    << "finalized writer removed temporary data " << name;
                ut::expect(not std::filesystem::exists(schema))
                    << "finalized writer removed temporary schema " << name;
            }
        };
    };
}
