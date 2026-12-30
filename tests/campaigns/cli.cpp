#include "../../apps/launch.h"
#include "../../apps/batch/postprocess.h"
#include "utility/file.h"
#include <chrono>
#include "viewer/session.h"
#include <boost/ut.hpp>
#include <initializer_list>
#include "simulation/limits.h"
#include <tuple>
#include <vector>

namespace
{
    namespace ut = boost::ut;
    using namespace boost::ut::literals;
    using cli::App;

    auto parse_args(App app, std::initializer_list<char const*> args)
    {
        return cli::parse(app, args);
    }

    using Simulation = study::dealloying::Simulation;
    using Event = std::tuple<kmc::ProcessId, kmc::event::Outcome, kmc::RateClassKey,
        std::vector<lattice::Index>, kmc::Time>;

    struct Trace final : kmc::Observer<Simulation>
    {
        explicit Trace(std::vector<Event>& events) : events_{events} {}
        std::string_view name() const override { return "trace"; }
        bool observes_selected() const override { return true; }
        bool observes_snapshots() const override { return false; }
        void initialize(Simulation const& sim) override { sim_ = &sim; }
        void observe_selected(kmc::event::Record const& record) override
        {
            const auto sites = record.sites();
            events_.emplace_back(record.process, record.outcome, record.class_key,
                std::vector<lattice::Index>(sites.begin(), sites.end()), sim_->time());
        }
        std::vector<Event>& events_;
        Simulation const* sim_{};
    };

    ut::suite<"campaigns.cli"> cli_tests = [] {
        "CLI and viewer show each nonempty campaign group once"_test = [] {
            namespace catalogue = study::catalogue;
            std::vector<std::string_view> headings;
            std::vector<std::string_view> ids;
            cli::grouped_campaigns([&](char const* title) { headings.emplace_back(title); },
                [&](catalogue::Entry entry) {
                    ut::expect(!headings.empty() && headings.back() == cli::labels(entry.kind).heading);
                    ids.push_back(entry.id);
                });
            std::vector<std::string_view> expected;
            bool custom{};
            catalogue::for_each([&](catalogue::Entry entry, auto) {
                expected.push_back(entry.id);
                custom |= entry.kind == catalogue::Kind::custom;
            });
            ut::expect(ids == expected);
            std::vector<std::string_view> groups{"Examples"};
            if (custom) groups.push_back("Custom campaigns");
            groups.push_back("Research campaigns");
            ut::expect(headings == groups);
        };

        "empty batch command shows help and viewer defaults to the cavity"_test = [] {
            ut::expect(parse_args(App::batch, {}).action == cli::Action::help);
            auto options = parse_args(App::viewer, {});
            ut::expect(options.id == "dealloying.cavity" && options.setup == 0);
        };

        "parse shared commands and app-specific options"_test = [] {
            for (auto app : {App::batch, App::viewer})
            {
                ut::expect(parse_args(app, {"--list"}).action == cli::Action::list);
                ut::expect(parse_args(app, {"--version"}).action == cli::Action::version);
                ut::expect(parse_args(app, {"-h"}).action == cli::Action::help);
                auto info = parse_args(app, {"--info", "magnetism.ising"});
                ut::expect(info.action == cli::Action::info && info.id == "magnetism.ising");
            }
            auto batch = parse_args(App::batch, {"--concurrency", "3", "catalysis.zgb"});
            ut::expect(batch.concurrency == 3 && batch.id == "catalysis.zgb");
            auto reprocess = parse_args(App::batch, {"dealloying.pore-growth-pilot", "--postprocess", "saved results"});
            ut::expect(reprocess.action == cli::Action::postprocess);
            ut::expect(reprocess.id == "dealloying.pore-growth-pilot");
            ut::expect(reprocess.postprocess_path == std::filesystem::path{"saved results"});
            ut::expect(parse_args(App::viewer, {"magnetism.ising", "--setup", "0"}).setup == 0);
        };

        "postprocess accepts a campaign ID with no explicit path"_test = [] {
            constexpr auto id = "dealloying.pore-growth";
            auto automatic = parse_args(App::batch, {id, "--postprocess"});
            ut::expect(automatic.action == cli::Action::postprocess && automatic.id == id);
            ut::expect(automatic.postprocess_path.empty() && automatic.results == std::filesystem::path{"results"});
            auto leading = parse_args(App::batch, {"--postprocess", id});
            ut::expect(leading.action == cli::Action::postprocess && leading.id == id);
            ut::expect(leading.postprocess_path.empty());
            auto root = std::filesystem::temp_directory_path().string();
            automatic = parse_args(App::batch, {id, "--postprocess", "--results-dir", root.c_str()});
            ut::expect(automatic.results == std::filesystem::path{root} && automatic.postprocess_path.empty());
            auto explicit_path = parse_args(App::batch, {"--postprocess", "saved results", id});
            ut::expect(explicit_path.id == id && explicit_path.postprocess_path == std::filesystem::path{"saved results"});
        };

        "postprocess resolves the latest completed matching campaign"_test = [] {
            namespace fs = std::filesystem;
            auto const root = utility::file::create_unique_directory(
                fs::temp_directory_path(), "kinetalis_postprocess_test");
            struct Cleanup
            {
                fs::path path;
                ~Cleanup()
                {
                    std::error_code ec;
                    fs::remove_all(path, ec);
                }
            } cleanup{root};
            auto const now = fs::file_time_type::clock::now();
            auto run = [&](std::string_view name, std::string_view status, auto age) {
                auto path = root / name;
                fs::create_directories(path / "setups");
                std::ofstream{path / "campaign.txt"} << status;
                fs::last_write_time(path / "campaign.txt", now - age);
                return path;
            };
            using namespace std::chrono_literals;
            constexpr std::string_view complete{"completed_samples = 20\nfailed_samples = 0\n"};
            auto base = run("pore growth (scan)", complete, 10h);
            auto second = run("pore growth (scan) (2)", complete, 1h);
            auto tenth = run("pore growth (scan) (10)", complete, 1h);
            run("pore growth (scan) (11)", "completed_samples = 19\nfailed_samples = 1\n", 0h);
            run("pore growth (scan) (12)", "campaign in progress\n", 0h);
            run("pore growth (pilot)", complete, 0h);
            run("pore growth (scan) (13) copy", complete, 0h);
            run("pore growth (scan) (01)", complete, 0h);

            cli::Options options;
            options.results = root;
            ut::expect(cli::resolve_postprocess_path(options, "pore growth (scan)") == tenth);
            // The first free number can be reused: completion time takes precedence.
            fs::last_write_time(second / "campaign.txt", now);
            ut::expect(cli::resolve_postprocess_path(options, "pore growth (scan)") == second);
            ut::expect(ut::throws<std::invalid_argument>([&] {
                cli::resolve_postprocess_path(options, "missing");
            }));
            options.postprocess_path = base;
            ut::expect(cli::resolve_postprocess_path(options, "pore growth (scan)") == base);
        };

        "invalid commands cannot start a simulation"_test = [] {
            auto invalid = [](App app, std::initializer_list<char const*> args) {
                ut::expect(ut::throws<std::invalid_argument>([&] { cli::parse(app, args); }));
            };
            invalid(App::batch, {"--info"});
            invalid(App::batch, {"--postprocess"});
            invalid(App::batch, {"dealloying.pore-growth-pilot", "--postprocess", "--concurrency", "2"});
            invalid(App::batch, {"dealloying.pore-growth-pilot", "--postprocess", "saved", "--concurrency", "2"});
            invalid(App::batch, {"dealloying.pore-growth-pilot", "--postprocess", "saved", "--results-dir", "unused"});
            invalid(App::viewer, {"dealloying.pore-growth-pilot", "--postprocess", "saved"});
            invalid(App::batch, {"--list", "catalysis.zgb"});
            invalid(App::batch, {"--results-dir", "--list"});
            invalid(App::batch, {"--concurrency", "0", "catalysis.zgb"});
            invalid(App::batch, {"--setup", "1", "catalysis.zgb"});
            invalid(App::viewer, {"--concurrency", "2", "catalysis.zgb"});
            invalid(App::viewer, {"--setup", "-1", "catalysis.zgb"});
            invalid(App::viewer, {"--setup", "1a", "catalysis.zgb"});
            invalid(App::viewer, {"--setup", "0", "--setup", "1", "catalysis.zgb"});
            invalid(App::viewer, {"--info", "catalysis.zgb", "--setup", "0"});
            invalid(App::viewer, {"--list", "--help"});
            invalid(App::viewer, {"catalysis.zgb", "dealloying.cavity"});

            invalid(App::batch, {"--replicate", "0", "catalysis.zgb"});
            invalid(App::viewer, {"--replicate", "-1", "dealloying.cavity"});
            invalid(App::viewer, {"--replicate", "1", "--replicate", "0", "dealloying.film"});
            invalid(App::viewer, {"--seed", "random", "--list"});

            bool invoked{};
            auto unexpected = [&](auto const&, auto const&) { invoked = true; return EXIT_SUCCESS; };
            char const* unknown[]{"unknown"};
            char const* outside[]{"magnetism.ising", "--setup", "2"};
            ut::expect(cli::launch(App::batch, unknown, unexpected) == EXIT_FAILURE);
            ut::expect(cli::launch(App::viewer, outside, unexpected) == EXIT_FAILURE);
            char const* invalid_rep[]{"dealloying.cavity", "--replicate", "1"};
            char const* bad_seed[]{"dealloying.cavity", "--seed", "bad"};
            ut::expect(cli::launch(App::viewer, invalid_rep, unexpected) == EXIT_FAILURE);
            ut::expect(cli::launch(App::batch, bad_seed, unexpected) == EXIT_FAILURE);
            ut::expect(!invoked);
        };

        "viewer accepts a nonzero replicate and a campaign seed override"_test = [] {
            char const* args[]{"dealloying.validation", "--setup", "1", "--replicate", "2", "--seed",
                "00000001-00000002-00000003-00000004-00000005-00000006-00000007-00000008"};
            auto result = cli::launch(App::viewer, args, [&](auto const& options, auto const& campaign) {
                ut::expect(options.setup == 1u && options.replicate == 2u);
                simulation::RNG root{std::string_view{args[6]}};
                (void)root.generate_seed();
                simulation::RNG replicates{root.generate_seed()};
                (void)replicates.generate_seed();
                (void)replicates.generate_seed();
                ut::expect(campaign.setups.at(1).seed == replicates.generate_seed());
                return 42;
            });
            ut::expect(result == 42);
        };

        "batch and viewer select identical events with and without positions"_test = [] {
            auto campaign = study::examples::cavity();
            auto options = parse_args(App::viewer, {"dealloying.cavity", "--setup", "1"});
            cli::prepare_sample(App::viewer, options, campaign);
            std::vector<Event> batch_events, viewer_events;
            auto trace_plan = [](std::vector<Event>& events) {
                return [&events](std::filesystem::path const&) {
                    study::dealloying::AnalysisPlan plan;
                    plan.add<Trace>(events);
                    plan.add<simulation::limit::Attempts>().set_limit(500);
                    return plan;
                };
            };
            campaign.analysis_plan = trace_plan(batch_events);
            auto geometry = campaign.create_geometry(1, lattice::geometry::Storage::none);
            ut::expect(!geometry->has_positions());
            simulation::RNG root{study::examples::cavity().seed};
            (void)root.generate_seed();
            simulation::RNG stream{root.generate_seed()};
            campaign.run_sample(1, stream.generate_seed(), {}, std::move(geometry));

            viewer::Session<Simulation> session{campaign.setups.at(1), trace_plan(viewer_events)};
            session.run({});
            ut::expect(batch_events.size() == 500u);
            ut::expect(batch_events == viewer_events);
        };

        "viewer selection reaches the typed session without a window"_test = [] {
            char const* args[]{"--setup", "1", "magnetism.ising"};
            auto result = cli::launch(App::viewer, args,
                []<class Simulation>(cli::Options const& options, batch::Campaign<Simulation> const& campaign) {
                    auto const& setup = campaign.setups.at(options.setup);
                    ut::expect(setup.name.find("1500") != std::string::npos);
                    viewer::Session<Simulation> session{setup, campaign.analysis_plan};
                    ut::expect(session.algorithm_name() == "Metropolis");
                    return 42;
                });
            ut::expect(result == 42);
        };
    };
}
