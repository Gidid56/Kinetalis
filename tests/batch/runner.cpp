#include "../support/simulation_fixture.h"
#include "kmc/observers/settings.h"
#include "kmc/observers/time.h"
#include "batch/runner.h"
#include "batch/seeds.h"
#include "utility/file.h"
#include "utility/process.h"
#include "utility/csv.h"
#include <array>
#include <set>
#include <mutex>
#include <memory>
#include <filesystem>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    using namespace test::simulation_fixture;

    // These tests exercise dispatch, seeds and output, not physical kinetics.
    auto make_batch_setup()
    {
        auto setup{ make_setup() };
        setup.geometry->scale = lattice::Parameters::all(800_pm);
        setup.model.processes().get<SiteRule>().enabled = false;
        setup.model.processes().get<ClusterRule>().enabled = false;
        return setup;
    }

    ut::suite<"batch.runner"> tests = [] {
        "hierarchical seeds are fresh at every level"_test = [] {
            auto const root{ utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_batch_seed_test") };
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup()
                {
                    std::error_code ec;
                    std::filesystem::remove_all(path, ec);
                }
            } cleanup{ root };
            constexpr std::string_view seed{
                "00000001-00000002-00000003-00000004-00000005-00000006-00000007-00000008"
            };
            batch::Runner runner{ root, 1, false };
            const auto success{ runner.run<TestSimulation>([&] {
                batch::Campaign<TestSimulation> campaign;
                campaign.name = "seeds";
                campaign.seed = std::string{seed};
                campaign.replicate_count = 4;
                for (int i{}; i < 3; ++i)
                {
                    auto setup = make_batch_setup();
                    setup.name = "setup, " + std::to_string(i);
                    campaign.setups.push_back(std::move(setup));
                }
                batch::campaign::Base const& base{ campaign };
                ut::expect(base.setup_count() == 3u);
                ut::expect(base.sample_count() == 12u);
                ut::expect(base.setup_name(0) == "setup, 0");
                campaign.analysis_plan = [](std::filesystem::path const& path) {
                    simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
                    plan.add<kmc::observer::Settings>(path);
                    plan.add<kmc::observer::Time>(path);
                    plan.add<StopWithoutStepping>(false);
                    return plan;
                };
                return campaign;
            }) };
            ut::expect(success);
            ut::expect(runner.sample_count() == 12u);
            ut::expect(runner.worker_count() == 1u);
            ut::expect(std::filesystem::exists(root / "seeds" / "provenance.txt"));
            ut::expect(utility::process::build_info().find("version = ") != std::string_view::npos);
            const auto sample{ root / "seeds" / "setups" / "0" / "samples" / "0" };
            ut::expect(std::filesystem::exists(sample / "provenance.txt"));
            ut::expect(std::filesystem::exists(sample / "simulation.txt"));
            ut::expect(std::filesystem::exists(sample / "geometry.txt"));
            ut::expect(std::filesystem::exists(sample / "microstate.txt"));
            ut::expect(not std::filesystem::exists(sample / "lattice.txt"));
            const auto descriptions{ utility::csv::Table{}.read(root / "seeds" / "setups") };
            ut::expect(descriptions.size() == 4u);
            if (descriptions.size() == 4u)
            {
                ut::expect(descriptions.front() == utility::csv::Table::Row{ "setup", "description" });
                for (std::size_t i{}; i < 3; ++i)
                    ut::expect(descriptions[i + 1] == utility::csv::Table::Row{
                        std::to_string(i), "setup, " + std::to_string(i) });
            }
            const auto table{ utility::csv::Table{}.read(root / "seeds" / "samples") };
            ut::expect(table.size() == 13u);
            if (table.size() != 13u)
                return;

            simulation::RNG campaign_rng{seed};
            std::set<std::string> seen{std::string{seed}};
            for (std::size_t setup{}; setup < 3; ++setup)
            {
                simulation::RNG replicate_rng{campaign_rng.generate_seed()};
                ut::expect(seen.insert(simulation::RNG::seed_to_string(
                    replicate_rng.seed())).second);
                for (std::size_t replicate{}; replicate < 4; ++replicate)
                {
                    const auto expected{simulation::RNG::seed_to_string(
                        replicate_rng.generate_seed())};
                    const auto& actual{table[1 + replicate*3 + setup][3]};
                    ut::expect(actual == expected);
                    const auto selected = batch::campaign::sample_seed(campaign_rng.seed(), setup, replicate);
                    ut::expect(actual == simulation::RNG::seed_to_string(selected));
                    ut::expect(seen.insert(std::string{actual}).second);
                }
            }
        };

        "batch dispatches samples in setup-major order"_test = [] {
            auto const root{ utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_batch_dispatch_test") };
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code ec; std::filesystem::remove_all(path, ec); }
            } cleanup{ root };
            std::vector<int> order;
            batch::Runner runner{ root, 1, false };
            const auto success{ runner.run<TestSimulation>([&] {
                batch::Campaign<TestSimulation> campaign;
                campaign.name = "dispatch";
                campaign.replicate_count = 3;
                for (int i{}; i < 2; ++i)
                {
                    auto setup{ make_batch_setup() };
                    auto initialize{ setup.initialize };
                    setup.initialize =
                        [&, i, initialize](lattice::SharedGeometry geometry, simulation::RNG& rng) {
                            order.push_back(i);
                            return initialize(std::move(geometry), rng);
                        };
                    campaign.setups.push_back(std::move(setup));
                }
                campaign.analysis_plan = [](std::filesystem::path const& path) {
                    simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
                    plan.add<kmc::observer::Time>(path);
                    plan.add<StopWithoutStepping>(false);
                    return plan;
                };
                return campaign;
            }) };
            ut::expect(success);
            ut::expect(order == std::vector<int>{0,0,0,1,1,1});
        };

        "replicates share geometry per setup and release it after execution"_test = [] {
            auto const root{utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_batch_sharing_test")};
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code ec; std::filesystem::remove_all(path, ec); }
            } cleanup{root};

            std::mutex mutex;
            std::array<std::weak_ptr<lattice::Geometry const>, 2> seen;
            std::array<unsigned, 2> counts{};
            bool same_per_setup{true}, distinct_setups{true};
            batch::Runner runner{root, 3, false};
            const auto success{runner.run<TestSimulation>([&] {
                batch::Campaign<TestSimulation> campaign;
                campaign.name = "sharing";
                campaign.replicate_count = 4;
                for (std::size_t i{}; i < seen.size(); ++i)
                {
                    auto setup{make_batch_setup()};
                    auto initialize{setup.initialize};
                    setup.initialize = [&, i, initialize](lattice::SharedGeometry geometry, simulation::RNG& rng) {
                        {
                            std::scoped_lock lock{mutex};
                            std::weak_ptr<lattice::Geometry const> current{geometry};
                            auto same_owner = [](auto const& a, auto const& b) {
                                return not a.owner_before(b) and not b.owner_before(a);
                            };
                            if (counts[i]++ == 0) seen[i] = current;
                            else same_per_setup &= same_owner(seen[i], current);
                            if (counts[1-i] != 0)
                                distinct_setups &= not same_owner(seen[1-i], current);
                        }
                        return initialize(std::move(geometry), rng);
                    };
                    campaign.setups.push_back(std::move(setup));
                }
                campaign.analysis_plan = [](std::filesystem::path const&) {
                    simulation::AnalysisPlan<TestSimulation> plan;
                    plan.add<StopWithoutStepping>(false);
                    return plan;
                };
                return campaign;
            })};
            ut::expect(success);
            ut::expect(same_per_setup and distinct_setups);
            ut::expect(counts[0] == 4u and counts[1] == 4u);
            ut::expect(seen[0].expired() and seen[1].expired());
        };

        "a failed campaign factory consumes the single-use runner"_test = [] {
            batch::Runner runner{std::filesystem::temp_directory_path(), 2, false};
            ut::expect(runner.sample_count() == 0u);
            ut::expect(runner.worker_count() == 0u);
            unsigned calls{};
            auto factory = [&]() -> batch::Campaign<TestSimulation> {
                ++calls;
                throw std::runtime_error{"deliberate campaign failure"};
            };
            ut::expect(not runner.run<TestSimulation>(factory));
            ut::expect(ut::throws<std::logic_error>([&] { runner.run<TestSimulation>(factory); }));
            ut::expect(calls == 1u);
        };

        "batch skips postprocessing when a sample fails"_test = [] {
            struct FailingObserver final : kmc::Observer<TestSimulation>
            {
                std::string_view name() const override { return "failing-observer"; }
                void initialize(TestSimulation const&) override
                {
                    throw std::runtime_error{ "deliberate sample failure" };
                }
            };
            auto const root{ utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_batch_failure_test") };
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup()
                {
                    std::error_code ec;
                    std::filesystem::remove_all(path, ec);
                }
            } cleanup{ root };

            for (bool fail : { true, false })
            {
                bool postprocessed{};
                batch::Runner runner{ root, 1, false };
                auto const success{ runner.run<TestSimulation>([&] {
                    batch::Campaign<TestSimulation> campaign;
                    campaign.name = fail ? "failure" : "success";
                    campaign.replicate_count = 1;
                    campaign.setups.push_back(make_batch_setup());
                    campaign.analysis_plan = [fail](std::filesystem::path const& path) {
                        simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
                        if (fail and path.filename() == "0")
                        {
                            utility::file::write<utility::file::Type::txt>(path / "partial", "partial data");
                            plan.add<FailingObserver>();
                        }
                        else
                            plan.add<StopWithoutStepping>(false);
                        return plan;
                    };
                    campaign.postprocessor = [&](std::filesystem::path const&) { postprocessed = true; };
                    return campaign;
                }) };
                ut::expect(success == not fail);
                ut::expect(postprocessed == not fail);
                if (fail)
                    ut::expect(std::filesystem::exists(root / "failure" / "setups" / "0" / "partial.txt"));
            }
        };
    };
}
