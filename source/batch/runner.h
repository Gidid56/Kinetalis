#pragma once
#include "batch/campaign.h"
#include "batch/terminal.h"
#include "batch/types.h"
#include "simulation/types.h"
#include "lattice/geometry.h"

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

    template <class Simulation_>
    bool run(CampaignFactory<Simulation_> factory)
    {
        return run_impl([&] { return execute(factory()); });
    }

    std::size_t sample_count() const;
    std::size_t worker_count() const;

private:
    bool run_impl(std::function<bool()> const&);
    bool execute(campaign::Base const&);
    void initialize(campaign::Base const&);
    void generate_seeds(std::string const&);

    void write_init(campaign::Base const&);
    void write_campaign(campaign::Base const&);
    void write_setups(campaign::Base const&) const;
    void write_samples() const;
    void write_final() const;

    std::string campaign_info() const;

    void run_samples(campaign::Base const&);
    void run_worker(campaign::Base const&);
    void record(sample::State);

    void postprocess(Postprocessor const&) const;

    std::size_t sample_setup_index(std::size_t) const;
    std::size_t sample_replicate_index(std::size_t) const;
    std::string sample_name(std::size_t) const;

    std::filesystem::path sample_path(std::size_t) const;

    bool used_{};
    std::size_t setup_count_{}, replicate_count_{1};
    std::unique_ptr<Terminal> terminal_;

    std::filesystem::path results_path_, campaign_path_;
    std::size_t concurrency_count_;
    bool verbose_;
    std::string rng_info_;
    std::vector<simulation::Seed> seeds_;
    sample::Counts counts_{};

    std::size_t next_sample_{};
    lattice::geometry::Storage observer_storage_{lattice::geometry::Storage::none};
    lattice::SharedGeometry dispatch_geometry_;
    std::mutex dispatch_mutex_, counts_mutex_;
};
