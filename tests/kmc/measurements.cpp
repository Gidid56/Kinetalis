#include "../support/simulation_fixture.h"

#include "kmc/observers/time.h"
#include "simulation/limit.h"
#include "kmc/observers/composition.h"
#include "kmc/observers/kinetic_activity.h"
#include "kmc/observers/grouped_kinetic_activity.h"
#include "kmc/observers/kinetic_statistics.h"
#include "kmc/observers/site_population.h"
#include "kmc/observers/surface.h"
#include "utility/csv.h"
#include <chrono>
#include <cmath>
#include <stop_token>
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
namespace kmc::observers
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

    ut::suite<"kmc.measurements"> tests = [] {
        "activity integration separates attempt and residence-time weights"_test = [] {
            kmc::observers::Activity activity;
            activity.reset(kmc::Time{}, 3);
            activity.set(1, 1.0);
            activity.set(2, 3.0);
            activity.sample(kmc::Time{ 2.0 }, kmc::Rate{ 4.0 });
            activity.set(1, 3.0);
            activity.set(2, 1.0);
            activity.sample(kmc::Time{ 6.0 }, kmc::Rate{ 4.0 });

            kmc::observers::Activity::Data data;
            activity.snapshot(data);
            ut::expect(data.samples == 2u);
            ut::expect(data.residence_time.value() == 6.0);
            ut::expect(data.classes[1].activity_fraction == 1.0);
            ut::expect(data.classes[2].activity_fraction == 1.0);
            ut::expect(data.classes[1].activity_time.value() == 3.5);
            ut::expect(data.classes[2].activity_time.value() == 2.5);

            activity.sample(kmc::Time{ 8.0 }, kmc::Rate{ 4.0 });
            activity.snapshot(data);
            ut::expect(data.samples == 1u);
            ut::expect(data.residence_time.value() == 2.0);
            ut::expect(data.classes[1].activity_fraction == 0.75);
            ut::expect(data.classes[1].activity_time.value() == 1.5);
        };


        "runtime excludes observer initialization and finalization"_test = [] {
            struct Probe final : kmc::Observer<TestSimulation>
            {
                physics::quantity::Duration initial{}, terminal{};
                std::string_view name() const override { return "runtime-probe"; }
                void initialize(TestSimulation const& simulation) override
                {
                    initial = simulation.run_duration();
                }
                void finalize(TestSimulation const& simulation) override
                {
                    terminal = simulation.run_duration();
                }
            };

            TestSimulation simulation{ make_setup() };
            ut::expect(simulation.run_duration() == physics::quantity::Duration{});
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            auto& probe{ plan.add<Probe>() };
            plan.add<simulation::limit::Steps>().set_limit(20);
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(simulation.step() == simulation::Step{20});
            ut::expect(probe.initial == physics::quantity::Duration{});
            ut::expect(probe.terminal == simulation.run_duration());
        };

        "new analysis sessions initialize observers and schedule snapshots relative to their origin"_test = [] {
            struct Probe final : kmc::Observer<TestSimulation>
            {
                std::vector<kmc::Snapshot> snapshots;
                std::size_t starts{}, completions{};
                std::string_view name() const override { return "session-probe"; }
                void initialize(TestSimulation const&) override { ++starts; }
                void snapshot(TestSimulation const& simulation) override
                {
                    snapshots.push_back({ simulation.step(), simulation.time() });
                }
                void finalize(TestSimulation const&) override { ++completions; }
            };

            TestSimulation simulation{ make_setup() };
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> first;
            first.add<simulation::limit::Steps>().set_limit(5);
            first.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(simulation.run(first) == simulation::Status::analysed);
            ut::expect(not first.get<simulation::limit::Rejections>().stop_requested(simulation));
            const auto start_time{ simulation.time() };

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> second;
            auto& probe{ second.add<Probe>().set_resolution({ 2, 2.0 }) };

            second.add<simulation::limit::Steps>().set_limit(14);
            second.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(simulation.run(second) == simulation::Status::analysed);
            ut::expect(not second.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(probe.starts == 1u and probe.completions == 1u);
            std::vector<simulation::Step> steps;
            for (auto const& snapshot : probe.snapshots)
                steps.push_back(snapshot.step);
            ut::expect(steps == std::vector<simulation::Step>{ 5, 7, 9, 13, 14 });
            if (not probe.snapshots.empty())
                ut::expect(probe.snapshots.front().time == start_time);
        };

        "terminal rejection does not duplicate a step snapshot"_test = [] {
            struct StopAfterRejection final : kmc::Observer<TestSimulation>
            {
                bool rejected{};
                std::string_view name() const override { return "stop-after-rejection"; }
                bool observes_selected() const override { return true; }
                void observe_selected(event::Record const& record) override
                {
                    rejected = record.outcome == event::Outcome::rejected;
                }
                bool observes_stopping() const override { return true; }
                bool stop_requested(TestSimulation const& simulation) const override
                {
                    return rejected or simulation.step() >= 120;
                }
            };
            struct Probe final : kmc::Observer<TestSimulation>
            {
                std::vector<kmc::Snapshot> snapshots;
                std::optional<kmc::Snapshot> terminal;
                std::string_view name() const override { return "snapshot-probe"; }
                void snapshot(TestSimulation const& simulation) override
                {
                    snapshots.push_back({ simulation.step(), simulation.time() });
                }
                void finalize(TestSimulation const& simulation) override
                {
                    terminal = kmc::Snapshot{ simulation.step(), simulation.time() };
                }
            };

            TestSimulation simulation{ make_setup() };
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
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

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            plan.add<kmc::observers::KineticActivity>(root);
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
                auto const label{ kmc::observers::DescriptorFormat<Descriptor>::label(descriptor) };
                ut::expect(activity.front()[key + 1] == label);
                ut::expect(weighted.front()[key + 1] == label);
                ut::expect(not simulation.kinetics().kinetic_classes()[key].is_initialized());
            }
        };

        "kinetic statistics request only the necessary observer services"_test = [] {
            using Statistics = kmc::observers::KineticStatistics<TestSimulation>;
            using Outcome = event::Outcome;

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> accepted;
            auto const& a{ accepted.add<Statistics>().set_outcomes({ Outcome::accepted }) };
            ut::expect(not kmc::requires_class_counts(accepted));
            ut::expect(static_cast<kmc::Observer<TestSimulation> const&>(a).observes_selected());

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> active;
            auto const& b{ active.add<Statistics>().set_outcomes({ Outcome::active }) };
            ut::expect(kmc::requires_class_counts(active));
            ut::expect(not static_cast<kmc::Observer<TestSimulation> const&>(b).observes_selected());

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> all;
            auto const& c{ all.add<Statistics>() };
            ut::expect(kmc::requires_class_counts(all));
            ut::expect(static_cast<kmc::Observer<TestSimulation> const&>(c).observes_selected());
        };

        "occupation-based measurements agree with full scans after every event"_test = [] {
            struct Verify final : kmc::Observer<TestSimulation>
            {
                Verify(TestSimulation const& sim, kmc::observers::Surface<TestSimulation> const& surface,
                    kmc::observers::SitePopulation<TestSimulation> const& populations,
                    kmc::observers::Composition<TestSimulation> const& composition)
                    : sim_{ sim }, surface_{ surface }, populations_{ populations }, composition_{ composition } {}
                std::string_view name() const override { return "verify_local_measurements"; }
                bool observes_snapshots() const override { return false; }
                bool observes_processed() const override { return true; }
                void observe_processed(event::Record const&) override
                {
                    auto const& crystal{ sim_.microstate() };
                    ut::expect(ut::eq(surface_.sites(), crystal.surface_atoms()));
                    ut::expect(ut::eq(surface_.bonds(), crystal.broken_bonds()));

                    kmc::observers::SitePopulation<TestSimulation>::Counts expected;
                    for (auto site : crystal.sites())
                        if (site.is_occupied() and site.is_surface())
                            ++expected[{ site.element(), site.coordination() }];

                    for (auto const& [key, count] : expected)
                        ut::expect(ut::eq(populations_.counts().at(key), count));
                    for (auto const& [key, count] : populations_.counts())
                        ut::expect(ut::eq(count, expected[key]));
                    enums::array<chemistry::Element, std::size_t> species{};
                    for (auto site : crystal.sites())
                        ++species[site.element()];
                    for (auto element : magic_enum::enum_values<chemistry::Element>())
                        ut::expect(ut::eq(composition_.counts()[element], species[element]));
                    ++events;
                }
                TestSimulation const& sim_;
                kmc::observers::Surface<TestSimulation> const& surface_;
                kmc::observers::SitePopulation<TestSimulation> const& populations_;
                kmc::observers::Composition<TestSimulation> const& composition_;
                std::size_t events{};
            };

            for (bool diffusion : { false, true })
            {
                auto setup{ make_setup() };
                setup.model.processes().get<SiteRule>().enabled = not diffusion;
                setup.model.processes().get<ClusterRule>().enabled = diffusion;
                setup.model.processes().get<ClusterRule>().min_target_coordination = 0;

                // Guarantee eight eligible dissolution events independently of
                // the general integration fixture's initial occupation pattern.
                if (not diffusion)
                    setup.initializer_geometry_storage = lattice::geometry::Storage::positions;
                if (not diffusion)
                    setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                        Elements crystal{ std::move(geometry) };
                        crystal.fill(chemistry::Element::none);
                        const auto center{ crystal.center_site().index() };
                        crystal.set_element(center, chemistry::Element::Au);
                        for (auto neighbor : crystal.geometry().neighbors(center) | std::views::take(8))
                            crystal.set_element(neighbor, chemistry::Element::Ag);
                        return crystal;
                    };

                TestSimulation simulation{ setup };
                simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
                auto& surface{ plan.add<kmc::observers::Surface>() };
                auto& populations{ plan.add<kmc::observers::SitePopulation>() };
                auto& composition{ plan.add<kmc::observers::Composition>() };
                auto& verify{ plan.add<Verify>(simulation, surface, populations, composition) };
                plan.add<simulation::limit::Steps>().set_limit(8);
                plan.add<simulation::limit::Rejections>().set_limit(4096);

                ut::expect(simulation.run(plan) == simulation::Status::analysed);
                ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
                ut::expect(ut::eq(simulation.step(), simulation::Step{8}));
                ut::expect(ut::eq(verify.events, std::size_t{8}));
            }
        };

        "lazy surface populations and class activities match direct integration"_test = [] {
            // Force the runtime catalogue to grow rather than reserving the
            // full key range. The physical rates and descriptor mapping agree.
            struct GrowingKinetics : TestKinetics
            {
                std::size_t number_keys() const noexcept { return 1; }
            };

            auto check = []<class Kinetics_>() {
                using Model = kmc::Model<Elements, Kinetics_, TestProcesses>;
                using Sim = kmc::Simulation<Model>;
                using Population = kmc::observers::SitePopulation<Sim>;
                using Activity = kmc::observers::KineticActivity<Sim>;
                using Grouped = kmc::observers::GroupedKineticActivity<Sim>;

                struct Direct : kmc::Observer<Sim>
                {
                    Sim const* sim{};
                    kmc::Time previous{};
                    typename Population::Data population{}, last_population{};
                    typename Activity::Data activity{}, last_activity{};
                    std::string_view name() const override { return "direct_observer_integration"; }
                    bool observes_selected() const override { return true; }
                    bool requires_class_counts(kmc::ProcessId) const override { return true; }

                    void initialize(Sim const& simulation) override
                    {
                        sim = &simulation;
                        previous = sim->time();
                    }

                    void observe_selected(event::Record const&) override
                    {
                        const auto dt{sim->time() - previous};
                        previous = sim->time();
                        typename Population::Counts counts;
                        std::size_t total_sites{};
                        for (auto site : sim->microstate().sites())
                            if (site.is_occupied() and site.is_surface())
                            {
                                ++counts[{site.element(), site.coordination()}];
                                ++total_sites;
                            }
                        for (auto const& [key, count] : counts)
                        {
                            const auto fraction{static_cast<double>(count) / total_sites};
                            auto& value{population.sites[key]};
                            value.count += count;
                            value.population_fraction += fraction;
                            value.count_time += static_cast<double>(count) * dt;
                            value.population_time += fraction * dt;
                        }
                        population.residence_time += dt;
                        ++population.samples;

                        auto const& classes{sim->kinetics().kinetic_classes()};
                        auto const& class_counts{sim->class_counts()};
                        kmc::Rate total{};
                        for (std::size_t key{1}; key < classes.size(); ++key)
                            if (class_counts[key] != 0)
                                total += class_counts[key] * classes[key].rate;
                        if (total <= kmc::Rate{}) return;
                        activity.classes.resize(classes.size());
                        for (std::size_t key{1}; key < classes.size(); ++key)
                            if (class_counts[key] != 0 and classes[key].is_initialized())
                            {
                                const auto fraction{class_counts[key] * classes[key].rate / total};
                                activity.classes[key].activity_fraction += fraction.value();
                                activity.classes[key].activity_time += fraction * dt;
                            }
                        activity.residence_time += dt;
                        ++activity.samples;
                    }

                    void snapshot(Sim const& simulation) override
                    {
                        last_population = std::exchange(population, {});
                        last_activity = std::exchange(activity, {});
                        last_activity.classes.resize(simulation.kinetics().kinetic_classes().size());
                    }
                };

                auto setup{make_setup<Kinetics_>()};
                setup.model.processes().template get<ClusterRule>().min_target_coordination = 0;
                Sim sim{setup}, reference{setup};
                typename Sim::AnalysisPlan plan, minimal;
                auto& direct{plan.template add<Direct>().set_resolution({7, 1.0})};
                auto& populations{plan.template add<Population>().set_resolution({7, 1.0})};
                auto& activity{plan.template add<Activity>().set_resolution({7, 1.0})};
                auto& grouped{plan.template add<Grouped>().set_resolution({7, 1.0})};
                plan.template add<simulation::limit::Steps>().set_limit(40);
                plan.template add<simulation::limit::Rejections>().set_limit(4096);
                minimal.template add<simulation::limit::Steps>().set_limit(40);
                minimal.template add<simulation::limit::Rejections>().set_limit(4096);

                auto close = [](double actual, double expected) {
                    return std::abs(actual - expected) <=
                        1.e-9 * std::max(std::abs(actual), std::abs(expected));
                };
                std::stop_source stop;
                std::size_t snapshots{};
                plan.set_snapshot_consumer([&](auto const& observer, Sim const& simulation) {
                    if (&observer == &populations)
                    {
                        auto const& data{populations.last_data()};
                        auto const& expected{direct.last_population};
                        ut::expect(data.samples == expected.samples);
                        ut::expect(data.residence_time == expected.residence_time);
                        ut::expect(data.sites.size() == expected.sites.size());
                        for (auto const& [key, value] : expected.sites)
                        {
                            auto it{data.sites.find(key)};
                            ut::expect(it != data.sites.end());
                            if (it == data.sites.end()) continue;
                            auto const& actual{it->second};
                            ut::expect(close(actual.count, value.count));
                            ut::expect(close(actual.population_fraction, value.population_fraction));
                            ut::expect(close(actual.count_time.value(), value.count_time.value()));
                            ut::expect(close(actual.population_time.value(), value.population_time.value()));
                        }

                        typename Population::Counts current;
                        for (auto site : simulation.microstate().sites())
                            if (site.is_occupied() and site.is_surface())
                                ++current[{site.element(), site.coordination()}];
                        for (auto const& [key, count] : populations.counts())
                            ut::expect(count == current[key]);
                        for (auto const& [key, count] : current)
                            if (count != 0)
                                ut::expect(populations.counts().contains(key) and
                                    populations.counts().at(key) == count);
                    }
                    else if (&observer == &activity)
                    {
                        auto const& data{activity.last_data()};
                        auto const& expected{direct.last_activity};
                        ut::expect(data.samples == expected.samples);
                        ut::expect(data.residence_time == expected.residence_time);
                        ut::expect(data.classes.size() == expected.classes.size());
                        for (std::size_t key{}; key < std::min(data.classes.size(), expected.classes.size()); ++key)
                        {
                            ut::expect(close(data.classes[key].activity_fraction,
                                expected.classes[key].activity_fraction));
                            ut::expect(close(data.classes[key].activity_time.value(),
                                expected.classes[key].activity_time.value()));
                        }
                        ++snapshots;
                        if (simulation.step() == 14) stop.request_stop();
                    }
                    else if (&observer == &grouped)
                    {
                        auto const& data{grouped.last_data()};
                        auto const& expected{direct.last_activity};
                        ut::expect(data.samples == expected.samples);
                        ut::expect(data.residence_time == expected.residence_time);
                        std::map<typename Grouped::Group, typename Grouped::Accumulation> groups;
                        for (std::size_t key{1}; key < expected.classes.size(); ++key)
                        {
                            auto const& entry{expected.classes[key]};
                            if (entry.activity_fraction == 0.0 and entry.activity_time.value() == 0.0)
                                continue;
                            const auto descriptor{simulation.kinetics().descriptor(
                                static_cast<kmc::RateClassKey>(key))};
                            auto& value{groups[{descriptor.event, descriptor.element, descriptor.coordination}]};
                            value.activity_fraction += entry.activity_fraction;
                            value.activity_time += entry.activity_time.value();
                        }
                        ut::expect(data.groups.size() == groups.size());
                        for (auto const& [key, entry] : groups)
                        {
                            const auto it{data.groups.find(key)};
                            ut::expect(it != data.groups.end());
                            if (it == data.groups.end()) continue;
                            ut::expect(close(it->second.activity_fraction, entry.activity_fraction));
                            ut::expect(close(it->second.activity_time, entry.activity_time));
                        }
                    }
                });

                const auto initial_classes{sim.kinetics().kinetic_classes().size()};
                ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
                ut::expect(sim.run(plan) == simulation::Status::analysed);
                ut::expect(reference.run(minimal) == simulation::Status::analysed);
                ut::expect(sim.step() == 40u);
                ut::expect(sim.attempts() == reference.attempts());
                ut::expect(sim.time() == reference.time());
                ut::expect(sim.rng().state() == reference.rng().state());
                ut::expect(snapshots == 7u);
                if constexpr (std::same_as<Kinetics_, GrowingKinetics>)
                    ut::expect(sim.kinetics().kinetic_classes().size() >= initial_classes);
            };
            check.template operator()<TestKinetics>();
            check.template operator()<GrowingKinetics>();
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

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            plan.add<kmc::observers::Composition>(root)
                .set_elements({ chemistry::Element::Ag, chemistry::Element::Au })
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            plan.add<kmc::observers::Time>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            plan.add<kmc::observers::KineticActivity>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            using Statistics = kmc::observers::KineticStatistics<TestSimulation>;
            auto& statistics{ plan.add<Statistics>(root)
                .set_outcomes({ event::Outcome::active, event::Outcome::accepted })
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 }) };
            auto& site_population{ plan.add<kmc::observers::SitePopulation>(root)
                .set_elements({ chemistry::Element::Ag, chemistry::Element::Au })
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 }) };

            plan.add<CheckingObserver>(32, setup.model.processes());
            plan.add<simulation::limit::Rejections>().set_limit(4096);

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(not statistics.counts().at(event::Outcome::accepted).empty())
                << "descriptor-based statistics record accepted kinetic events";
            ut::expect(not statistics.counts().at(event::Outcome::active).empty());
            ut::expect(statistics.counts().at(event::Outcome::rejected).empty());
            auto const statistics_root{ root / "kinetic_statistics" };
            ut::expect(std::filesystem::exists(statistics_root / "accepted" / "000000 step_0.csv"));
            ut::expect(std::filesystem::exists(statistics_root / "active" / "000000 step_0.csv"));
            ut::expect(not std::filesystem::exists(statistics_root / "rejected"));
            ut::expect(not std::filesystem::exists(statistics_root / "transitions"));

            std::map<kmc::observers::SitePopulation<TestSimulation>::SiteKey, std::size_t> expected_sites;
            for (auto const& site : simulation.microstate().sites())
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

            auto const site_columns{ elements.size() * max_coordination + 2 };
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
                auto const label{ kmc::observers::DescriptorFormat<Descriptor>::label(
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


            auto composition_path{ root / "composition.csv" };
            ut::expect(std::filesystem::exists(composition_path));
            auto const composition{ utility::csv::Table{}.read(composition_path) };
            ut::expect(composition.rows_match_header());
            ut::expect(ut::eq(composition.size(), std::size_t{ 34 }));
            utility::csv::Table::Row expected_composition_header{ "key:step", "time/s" };
            for (auto element : elements)
                expected_composition_header.push_back(std::format("{}_fraction", element));
            ut::expect(composition.front() == expected_composition_header)
                << "composition header uses the configured element order";

            auto const site_data{ utility::csv::Table{}.read(root / "site_population/site_count") };
            ut::expect(site_data.rows_match_header());
            utility::csv::Table::Row expected_site_header{ "key:step", "time/s" };
            for (auto element : elements)
                for (Coordination coordination{}; coordination < max_coordination;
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
                    << "finalized observer removed temporary data " << name;
                ut::expect(not std::filesystem::exists(schema))
                    << "finalized writer removed temporary schema " << name;
            }
        };
    };
}
