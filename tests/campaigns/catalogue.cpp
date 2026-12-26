#include "campaigns/catalogue.h"
#include "batch/runner.h"
#include "simulation/limits.h"
#include "utility/file.h"
#include <boost/ut.hpp>
#include <algorithm>
#include <filesystem>
#include <set>
#include <string_view>

namespace
{
    namespace ut = boost::ut;
    using namespace boost::ut::literals;
    namespace catalogue = study::catalogue;

    static_assert(catalogue::valid_id("my.scan-2_A"));
    static_assert(!catalogue::valid_id("") && !catalogue::valid_id("--list"));
    static_assert(!catalogue::valid_id("my scan") && !catalogue::valid_id("a;b"));

    ut::suite<"campaigns.catalogue"> tests = [] {
        "examples have distinct parameter sets and explicit demonstration limits"_test = [] {
            catalogue::for_each([](catalogue::Entry entry, auto factory) {
                if (entry.kind != catalogue::Kind::example) return;
                auto campaign = factory();
                ut::expect(campaign.setup_count() >= 2u && campaign.setup_count() <= 3u);
                ut::expect(campaign.replicate_count == 1u);
                std::set<std::string_view> names;
                for (auto const& setup : campaign.setups)
                    ut::expect(names.insert(setup.name).second);
                const auto attempts = entry.id.starts_with("magnetism.") ? 100'000'000 :
                    entry.id == "catalysis.adsorption" ? 20'000'000 : 10'000'000;
                ut::expect(campaign.analysis_plan({}).settings().contains(std::format("limit = {}", attempts)));
            });
        };

        "discover unique runnable campaigns without allocating research lattices"_test = [] {
            std::set<std::string_view> ids;
            catalogue::for_each([&](catalogue::Entry entry, auto factory) {
                ut::expect(!entry.id.empty() && !entry.description.empty());
                ut::expect(ids.insert(entry.id).second);
                auto campaign = factory();
                ut::expect(!campaign.name.empty() && campaign.sample_count() > 0);
                for (auto const& setup : campaign.setups)
                    ut::expect(!setup.name.empty() && setup.geometry && setup.initialize);
                auto plan = campaign.analysis_plan({});
                ut::expect(std::ranges::any_of(plan, [](auto const& observer) {
                    return observer->observes_stopping();
                }));
            });
            ut::expect(ids.contains("dealloying.critical-potential"));
            ut::expect(ids.contains("dealloying.monolayer"));
        };

        "unknown and partial identifiers never launch a campaign"_test = [] {
            bool invoked{};
            for (auto id : {"", "catalysis", "dealloying.cavit", "magnetism.unknown"})
                ut::expect(!catalogue::visit(id, [&](auto, auto&&) { invoked = true; }));
            ut::expect(!invoked);
        };

        "select and run examples with a shortened attempt budget"_test = [] {
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup()
                {
                    std::error_code ec;
                    std::filesystem::remove_all(path, ec);
                }
            } root{utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_catalogue")};

            for (auto id : {"dealloying.cavity", "dealloying.nanoparticle", "catalysis.adsorption",
                            "catalysis.zgb", "magnetism.ising", "magnetism.chiral"})
            {
                int calls{};
                bool found = catalogue::visit(id, [&](catalogue::Entry entry, auto campaign) {
                    ++calls;
                    ut::expect(entry.id == id && entry.kind == catalogue::Kind::example);
                    campaign.analysis_plan = [make = campaign.analysis_plan](auto const& path) {
                        auto plan = make(path);
                        plan.template get<simulation::limit::Attempts>().set_limit(50);
                        return plan;
                    };
                    campaign.replicate_count = 2;
                    batch::Runner runner{root.path, 1, false};
                    ut::expect(runner.run(campaign)) << id;
                    ut::expect(runner.sample_count() == 2 * campaign.setup_count());
                });
                ut::expect(found && calls == 1);
            }
        };
    };
}
