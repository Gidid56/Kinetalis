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
        return run_impl([this, &factory] {
            auto campaign = std::make_shared<Campaign<Simulation_>>(factory());

            Execution execution;
            execution.name = std::move(campaign->name);
            execution.seed = std::move(campaign->seed);
            execution.replicate_count = campaign->replicate_count;
            execution.setup_names.reserve(campaign->setups.size());
            for (auto const& setup : campaign->setups)
                execution.setup_names.push_back(setup.name);
            execution.postprocessor = std::move(campaign->postprocessor);

            execution.observer_settings = [campaign](std::filesystem::path const& path) {
                auto plan = campaign->analysis_plan(path);
                return std::pair{plan.output_resolution(), plan.settings()};
            };

            execution.run_sample = [this, campaign](std::size_t setup_index,
                simulation::Seed const& seed, std::filesystem::path const& path) {
                auto setup = campaign->setups[setup_index];
                setup.seed = seed;
                Simulation_ simulation{setup, &geometry_cache_};
                auto plan = campaign->analysis_plan(path);
                simulation.run(plan);
            };
            return execution;
        });
    }

    std::size_t sample_count() const;
    std::size_t worker_count() const;

private:
    // Run-local, owning callbacks. No typed campaign or simulation survives run().
    struct Execution
    {
        std::string name, seed;
        std::size_t replicate_count{1};
        std::vector<std::string> setup_names;
        Postprocessor postprocessor;
        std::function<std::pair<std::string, std::string>(std::filesystem::path const&)> observer_settings;
        std::function<void(std::size_t, simulation::Seed const&, std::filesystem::path const&)> run_sample;
    };

    bool run_impl(std::function<Execution()> const&);
    void initialize(Execution const&);
    void generate_seeds(std::string const&);

    void write_init(Execution const&) const;
    void write_campaign(Execution const&) const;
    void write_setups(std::vector<std::string> const&) const;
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
