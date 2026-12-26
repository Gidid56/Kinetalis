#include "../../apps/viewer/browser.h"
#include "viewer/controller.h"
#include <boost/ut.hpp>
#include <latch>
#include <memory>
#include <set>

namespace
{
    namespace ut = boost::ut;
    using namespace boost::ut::literals;
    using campaign_browser::Browser;

    std::string value(campaign_browser::Parameters const& rows, std::string_view name)
    {
        for (auto const& [key, text] : rows)
            if (key == name) return text;
        return {};
    }

    Browser initial()
    {
        auto campaign = study::examples::cavity();
        cli::Options options;
        options.id = "dealloying.cavity";
        options.setup = 1;
        return Browser{options, campaign};
    }

    ut::suite<"campaigns.browser"> browser_tests = [] {
        "study groups contain every catalogue ID exactly once"_test = [] {
            using namespace campaign_browser;
            static_assert(campaign_name("dealloying.cavity").study == "dealloying");
            static_assert(campaign_name("dealloying.cavity").campaign == "cavity");
            static_assert(campaign_name("my.extra.scan").study == "my");
            static_assert(campaign_name("my.extra.scan").campaign == "extra.scan");
            static_assert(campaign_name("standalone").study.empty());
            static_assert(campaign_name("standalone").campaign == "standalone");

            std::set<std::string_view> ids, names;
            for (auto const& study : studies())
            {
                ut::expect(names.insert(study.name).second && !study.campaigns.empty());
                for (auto entry : study.campaigns)
                {
                    ut::expect(campaign_name(entry.id).study == study.name);
                    ut::expect(ids.insert(entry.id).second);
                }
            }
            study::catalogue::for_each([&](auto entry, auto) {
                ut::expect(ids.erase(entry.id) == 1u);
            });
            ut::expect(ids.empty());
            ut::expect(names.contains("dealloying") && names.contains("catalysis") && names.contains("magnetism"));
        };

        "preview values follow setup selection while simulation status uses the loaded model"_test = [] {
            using namespace physics::unit::literals;
            auto browser = initial();
            auto campaign = study::examples::cavity();
            auto& setup = campaign.setups.at(1);
            setup.name = "Unrelated label";
            setup.model.kinetics().set_potential(0.84915_V);
            viewer::Session<study::dealloying::Simulation> session{setup, campaign.analysis_plan};
            browser.selection.setup = 0;
            auto const& rows = browser.preview().setups.at(browser.selection.setup).parameters;
            ut::expect(value(rows, "Applied potential") == "0.82 V");
            ut::expect(value(rows, "Bond energy") == "150 meV");
            ut::expect(value(rows, "Temperature") == "300 K");
            ut::expect(value(rows, "dissolution prefactor") == std::format("{:Hz;.3g}", 1e4_Hz));
            ut::expect(value(campaign_browser::setup_parameters(setup), "Applied potential") == "0.84915 V");
            auto snapshot = session.samples().consume();
            ut::expect(snapshot.progress && value(snapshot.progress->properties, "Applied potential") == "0.84915 V");
            browser.cancel();
            ut::expect(value(browser.preview().setups.at(browser.selection.setup).parameters, "Applied potential") == "0.88 V");
        };

        "cancel restores the original campaign metadata without rebuilding it"_test = [] {
            using namespace physics::unit::literals;
            auto campaign = study::examples::cavity();
            campaign.setups.at(1).model.kinetics().set_potential(0.84915_V);
            cli::Options options;
            options.id = "dealloying.cavity";
            options.setup = 1;
            Browser browser{options, campaign};
            browser.browse("magnetism.ising");
            browser.cancel();
            ut::expect(browser.selection.setup == 1u);
            ut::expect(value(browser.preview().setups.at(1).parameters, "Applied potential") == "0.84915 V");
        };

        "formatted settings preserve values and unstructured lines"_test = [] {
            auto rows = campaign_browser::settings_rows("Potential = 0.85 V\nOther = a = b\nNote\n");
            ut::expect(value(rows, "Applied potential") == "0.85 V");
            ut::expect(value(rows, "Other") == "a = b");
            ut::expect(value(rows, "Settings") == "Note");
        };

        "model parameters change with the campaign"_test = [] {
            using namespace physics::unit::literals;
            auto browser = initial();
            browser.browse("magnetism.chiral");
            ut::expect(value(browser.preview().setups.at(0).parameters, "Magnetic field") == "1 T");
            ut::expect(value(browser.preview().setups.at(0).parameters, "DMI") == "2 meV");
            browser.browse("catalysis.adsorption");
            ut::expect(value(browser.preview().setups.at(0).parameters, "CO pressure") == std::format("{}", 1_bar));
            browser.browse("catalysis.zgb");
            ut::expect(value(browser.preview().setups.at(1).parameters, "CO impingement fraction") == "0.55");
            ut::expect(value(browser.preview().setups.at(1).parameters, "Applied potential").empty());
            browser.browse("dealloying.rate-sensitivity");
            ut::expect(value(browser.preview().setups.at(0).parameters, "Modulation ratio") == "0.5");
        };

        "previewing research setups leaves the current sample unchanged"_test = [] {
            auto browser = initial();
            auto original = browser.selection;
            study::catalogue::for_each([&](auto entry, auto) {
                browser.browse(entry.id);
                ut::expect(browser.preview().entry.id == entry.id);
                ut::expect(browser.preview().setups.size() > 0u);
                ut::expect(browser.preview().replicates > 0u);
                ut::expect(browser.active() == original);
            });
            browser.cancel();
            ut::expect(!browser.changed() && browser.selection == original);
        };

        "restart preserves the selected replicate until a new seed is requested"_test = [] {
            auto browser = initial();
            browser.browse("dealloying.passivation");
            browser.selection.setup = 1;
            browser.selection.replicate = 2;
            simulation::Seed sample{};
            auto inspect = [&](cli::Options const& options, auto const& campaign) {
                sample = campaign.setups.at(options.setup).seed.value();
            };
            browser.load(false, inspect);
            auto first = sample;
            auto command = browser.active()->command();
            ut::expect(command.starts_with("kinetalis_viewer dealloying.passivation --setup 1 --replicate 2 --seed "));
            browser.load(false, inspect);
            ut::expect(first == sample);
            browser.load(true, inspect);
            ut::expect(first != sample && command != browser.active()->command());
            auto randomized = sample;
            browser.browse("magnetism.ising");
            browser.cancel();
            browser.load(false, inspect);
            ut::expect(randomized == sample);
        };

        "failed replacement can be retried with another model"_test = [] {
            auto browser = initial();
            auto fail = [](auto const&, auto const&) { throw std::runtime_error{"load failed"}; };
            ut::expect(ut::throws<std::runtime_error>([&] { browser.load(false, fail); }));
            ut::expect(!browser.active() && browser.changed());
            browser.browse("catalysis.zgb");
            browser.load(false, [](auto const&, auto const&) {});
            ut::expect(!browser.changed() && browser.active()->id == "catalysis.zgb");
        };

        "rebind stops a running worker and clears queued requests before session replacement"_test = [] {
            struct Running : viewer::SessionInterface
            {
                std::latch entered{1};
                bool stopped{};
                void run(std::stop_token token) override
                {
                    entered.count_down();
                    while (!token.stop_requested()) std::this_thread::yield();
                    stopped = true;
                }
                bool completed() const noexcept override { return false; }
            } running;

            auto browser = initial();
            std::unique_ptr<viewer::SessionInterface> current;
            viewer::Controller controller;
            controller.bind(&running);
            controller.set(viewer::Task::run);
            running.entered.wait();
            controller.request(viewer::Task::run);
            for (auto id : {"magnetism.ising", "catalysis.adsorption", "dealloying.cavity"})
            {
                browser.browse(id);
                browser.load(false, [&]<class Simulation>(auto const& options,
                        batch::Campaign<Simulation> const& campaign) {
                    controller.bind(nullptr);
                    ut::expect(running.stopped);
                    current = std::make_unique<viewer::Session<Simulation>>(
                        campaign.setups.at(options.setup), campaign.analysis_plan);
                    controller.bind(current.get());
                });
                controller.consume_request();
                ut::expect(controller.task() == viewer::Task::pause);
                ut::expect(current->algorithm_name() == browser.preview().algorithm);
                controller.set(viewer::Task::run);
            }
            controller.bind(nullptr);
        };
    };
}
