#pragma once
#include "batch/campaign.h"
#include "batch/terminal.h"
#include "batch/types.h"
#include "simulation/types.h"
#include "lattice/geometry.h"

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class batch::Runner
{
public:
    explicit Runner(std::filesystem::path results_path, std::size_t concurrency_count, bool verbose = true);

    // Only the campaign adapter depends on the concrete simulation.
    template <class Simulation_>
    bool run(CampaignFactory<Simulation_> factory)
    {
        return run_impl([&] {
            auto const campaign = factory();
            return execute(campaign.parameters, {
                .setup_count = campaign.setups.size(),
                .setup_name = [&](std::size_t index) -> std::string_view {
                    return campaign.setups[index].name;
                },
                .observer_settings = [&](auto const& path) {
                    auto plan = campaign.analysis_plan(path);
                    return std::pair{plan.output_resolution(), plan.settings()};
                },
                .run_sample = [&](std::size_t index, auto const& seed, auto const& path) {
                    auto setup = campaign.setups[index];
                    setup.seed = seed;
                    Simulation_ simulation{setup, &geometry_cache_};
                    auto plan = campaign.analysis_plan(path);
                    simulation.run(plan);
                }
            });
        });
    }

    std::size_t sample_count() const;
    std::size_t worker_count() const;

private:
    // Borrows the typed campaign for synchronous execution only.
    struct Execution
    {
        std::size_t setup_count;
        std::function<std::string_view(std::size_t)> setup_name;
        std::function<std::pair<std::string, std::string>(std::filesystem::path const&)> observer_settings;
        std::function<void(std::size_t, simulation::Seed const&, std::filesystem::path const&)> run_sample;
    };

    bool run_impl(std::function<bool()> const&);
    bool execute(CampaignParameters const&, Execution const&);
    void initialize(CampaignParameters const&, std::size_t setup_count);
    void generate_seeds(std::string const&);

    void write_init(Execution const&) const;
    void write_campaign(Execution const&) const;
    void write_setups(Execution const&) const;
    void write_samples() const;
    void write_final() const;

    std::string campaign_info() const;

    void run_samples(Execution const&);
    void run_worker(Execution const&);
    void record(sample::State);

    void postprocess(Postprocessor const&) const;

    std::size_t sample_setup_index(std::size_t) const;
    std::size_t sample_replicate_index(std::size_t) const;
    std::string sample_name(std::size_t) const;

    std::filesystem::path sample_path(std::size_t) const;

    bool used_{};
    std::size_t setup_count_{}, replicate_count_{1};
    lattice::GeometryCache geometry_cache_;
    std::unique_ptr<Terminal> terminal_;

    std::filesystem::path results_path_, campaign_path_;
    std::size_t concurrency_count_;
    bool verbose_;
    std::string rng_info_;
    std::vector<simulation::Seed> seeds_;
    sample::Counts counts_{};

    std::atomic<std::size_t> next_sample_{};
    std::mutex counts_mutex_;
};
