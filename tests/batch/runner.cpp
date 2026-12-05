#include "../support/simulation_fixture.h"
#include "output/diagnostics.h"
#include "batch/runner.h"
#include "utility/file.h"
#include <filesystem>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    using namespace test::simulation_fixture;

    ut::suite<"batch.runner"> tests = [] {
        "batch skips postprocessing when a sample fails"_test = [] {
            struct FailingObserver final : Observer
            {
                std::string_view name() const override { return "failing-observer"; }
                void observe_started(Simulation const&) override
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
                batch::Runner<TestModel> runner{ root, 1 };
                auto const success{ runner.run([&] {
                    batch::Campaign<TestModel> campaign;
                    campaign.name = fail ? "failure" : "success";
                    campaign.replicate_count = 1;
                    campaign.setups.push_back(make_setup());
                    campaign.analysis_plan = [fail](std::filesystem::path const& path) {
                        AnalysisPlan plan;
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
