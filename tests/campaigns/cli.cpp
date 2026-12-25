#include "../../apps/launch.h"
#include "viewer/session.h"
#include <boost/ut.hpp>
#include <initializer_list>
#include <stop_token>

namespace
{
    namespace ut = boost::ut;
    using namespace boost::ut::literals;
    using cli::App;

    auto parse_args(App app, std::initializer_list<char const*> args)
    {
        return cli::parse(app, args);
    }

    ut::suite<"campaigns.cli"> cli_tests = [] {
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
            ut::expect(parse_args(App::viewer, {"magnetism.ising", "--setup", "0"}).setup == 0);
        };

        "invalid commands cannot start a simulation"_test = [] {
            auto invalid = [](App app, std::initializer_list<char const*> args) {
                ut::expect(ut::throws<std::invalid_argument>([&] { cli::parse(app, args); }));
            };
            invalid(App::batch, {"--info"});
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

            bool invoked{};
            auto unexpected = [&](auto const&, auto const&) { invoked = true; return EXIT_SUCCESS; };
            char const* unknown[]{"unknown"};
            char const* outside[]{"magnetism.ising", "--setup", "2"};
            ut::expect(cli::launch(App::batch, unknown, unexpected) == EXIT_FAILURE);
            ut::expect(cli::launch(App::viewer, outside, unexpected) == EXIT_FAILURE);
            ut::expect(!invoked);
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
