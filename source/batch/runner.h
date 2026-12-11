#pragma once
#include <cstddef>
#include <filesystem>
#include <utility>
#include "batch/campaign.h"
#include "batch/terminal.h"
#include "batch/types.h"
#include "simulation/types.h"
#include "lattice/geometry.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

template <class SimulationT>
class batch::Runner
{
public:
    explicit Runner(std::filesystem::path results_path, std::size_t concurrency_count, bool verbose = true)
        : results_path_{ std::move(results_path) },
          concurrency_count_{ concurrency_count },
          verbose_{ verbose }
    {
        if (concurrency_count == 0)
            throw std::invalid_argument{ "Batch concurrency must be positive." };
    }

    bool run(CampaignFactory<SimulationT>);

    std::size_t sample_count() const;
    std::size_t worker_count() const;

private:
    void initialize(CampaignFactory<SimulationT>);

    void generate_seeds();

    void write_init() const;
    void write_campaign() const;
    void write_setups() const;
    void write_samples() const;
    void write_final() const;

    std::string campaign_info() const;

    void run_samples();
    void run_worker();
    void run_sample(std::size_t);
    void record(sample::State);

    void postprocess() const;

    std::size_t sample_setup_index(std::size_t) const;
    std::size_t sample_replicate_index(std::size_t) const;
    std::string sample_name(std::size_t) const;

    std::filesystem::path sample_path(std::size_t) const;

    bool used_{}; // Runner is one-time use only

    Campaign<SimulationT> campaign_;
    lattice::GeometryCache geometry_cache_;

    std::unique_ptr<Terminal> terminal_{};

    std::filesystem::path results_path_, campaign_path_;

    std::size_t concurrency_count_;
    bool verbose_;

    std::string seed_generator_name_;
    std::vector<simulation::Seed> seeds_;

    sample::Counts counts_{};

    std::atomic<std::size_t> next_sample_{};
    std::mutex counts_mutex_;
};

#include "runner_impl.hpp"
