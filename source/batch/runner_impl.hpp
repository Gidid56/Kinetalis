#pragma once
#include <atomic>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "simulation/analysis_plan.h"
#include "simulation/random_engine.h"
#include "utility/csv.h"
#include "utility/file.h"
#include "utility/build_info.h"

#include <algorithm>
#include <exception>
#include <format>
#include <print>
#include <thread>

namespace batch
{
    using namespace utility;
    using enum file::Type;

    template <class SimulationT>
    bool Runner<SimulationT>::run(CampaignFactory<SimulationT> campaign)
    {
        if (std::exchange(used_, true))
            throw std::logic_error{ "Runner can only be used once." };

        try
        {
            initialize(std::move(campaign));

            write_init();
            run_samples();
            write_final();

            if (counts_[sample::State::failed] != 0)
            {
                if (verbose_)
                    std::print(stderr, "Postprocessing skipped: campaign contains failed samples.\n");
                return false;
            }

            postprocess();

            return true;
        }
        catch (std::exception const& exception)
        {
            if (verbose_)
                std::print(stderr, "\n[{:%T}] Error: {}\n", WallClock::now(), exception.what());
            return false;
        }
    }

    template <class SimulationT>
    void Runner<SimulationT>::initialize(CampaignFactory<SimulationT> campaign)
    {
        campaign_ = campaign();

        if (campaign_.name.empty())
            campaign_.name = "campaign";

        campaign_path_ = file::create_unique_directory(results_path_, campaign_.name);

        generate_seeds();

        if (verbose_)
            terminal_ = std::make_unique<Terminal>(campaign_.sample_count(), worker_count());
    }

    template <class SimulationT>
    void Runner<SimulationT>::generate_seeds()
    {
        simulation::RandomEngine campaign_engine{ campaign_.seed };

        seed_generator_name_ = std::format("{}", campaign_engine);
        seeds_.resize(campaign_.sample_count());

        auto const setup_count{ campaign_.setups.size() };

        for (std::size_t setup_index{}; setup_index < setup_count; ++setup_index)
        {
            simulation::RandomEngine replicate_engine{ campaign_engine.generate_seed() };

            for (std::size_t replicate_index{}; replicate_index < campaign_.replicate_count;
                ++replicate_index)
            {
                auto const sample_index{ replicate_index * setup_count + setup_index };

                seeds_[sample_index] = replicate_engine.generate_seed();
            }
        }
    }

    template <class SimulationT>
    std::string Runner<SimulationT>::campaign_info() const
    {
        return std::format(
            "Campaign Seed {}\n"
            "{} setups × {} replicates = {} total samples.\n",
            seed_generator_name_,
            campaign_.setups.size(),
            campaign_.replicate_count,
            campaign_.sample_count());
    }

    template <class SimulationT>
    void Runner<SimulationT>::write_init() const
    {
        if (verbose_)
            std::print(
                "\n[{:%T}] Starting campaign '{}'.\n{}\n",
                WallClock::now(),
                campaign_path_.filename().string(),
                campaign_info());

        write_campaign();
        write_setups();
        write_samples();
    }

    template <class SimulationT>
    void Runner<SimulationT>::write_campaign() const
    {
        file::write<txt>(campaign_path_ / "campaign", campaign_info());
        file::write<txt>(campaign_path_ / "provenance", kinetalis::build_info());
        auto analysis_plan{ std::invoke(campaign_.analysis_plan, campaign_path_) };
        file::write<file::Type::csv>(
            campaign_path_ / "observer_resolution",
            analysis_plan.output_resolution());
        file::write<txt>(campaign_path_ / "observer_settings", analysis_plan.settings());
    }

    template <class SimulationT>
    void Runner<SimulationT>::write_setups() const
    {
        std::string text{ "setup,description\n" };

        for (std::size_t setup_index{}; auto const& setup : campaign_.setups)
            std::format_to(
                std::back_inserter(text),
                "{},{}\n",
                setup_index++,
                csv::Table::encode_field(setup.name));

        file::write<file::Type::csv>(campaign_path_ / "setups", text);
    }

    template <class SimulationT>
    void Runner<SimulationT>::write_samples() const
    {
        std::string text{ "sample,setup,replicate,seed\n" };

        for (std::size_t sample_index{}; sample_index < seeds_.size(); ++sample_index)
            std::format_to(
                std::back_inserter(text),
                "{},{},{},{}\n",
                sample_name(sample_index),
                sample_setup_index(sample_index),
                sample_replicate_index(sample_index),
                simulation::RandomEngine::seed_to_string(seeds_[sample_index]));

        file::write<file::Type::csv>(campaign_path_ / "samples", text);
    }

    template <class SimulationT>
    void Runner<SimulationT>::write_final() const
    {
        file::append<txt>(
            campaign_path_ / "campaign",
            std::format("completed_samples = {}\nfailed_samples = {}\n",
                counts_[sample::State::completed], counts_[sample::State::failed]));

        if (verbose_)
            std::print(
                "\n[{:%T}] Campaign completed with {} successful and {} failed samples.\n",
                WallClock::now(),
                counts_[sample::State::completed],
                counts_[sample::State::failed]);
    }

    template <class SimulationT>
    std::size_t Runner<SimulationT>::sample_count() const
    {
        return campaign_.sample_count();
    }

    template <class SimulationT>
    std::size_t Runner<SimulationT>::worker_count() const
    {
        return std::min(concurrency_count_, sample_count());
    }

    template <class SimulationT>
    void Runner<SimulationT>::run_samples()
    {
        std::vector<std::jthread> workers;
        workers.reserve(worker_count());

        for (std::size_t worker{}; worker < worker_count(); ++worker)
            workers.emplace_back([this] { run_worker(); });
    }

    template <class SimulationT>
    void Runner<SimulationT>::run_worker()
    {
        while (true)
        {
            auto const dispatch_index{ next_sample_.fetch_add(1, std::memory_order_relaxed) };

            if (dispatch_index >= campaign_.sample_count())
                return;

            // Dispatch setup-major while preserving the existing sample IDs and seeds.
            auto const setup_index{ dispatch_index / campaign_.replicate_count };
            auto const replicate_index{ dispatch_index % campaign_.replicate_count };
            auto const sample_index{ replicate_index * campaign_.setups.size() + setup_index };

            try
            {
                if (terminal_)
                    terminal_->report(sample_index, sample::State::running, sample_name(sample_index));
                run_sample(sample_index);
                if (terminal_)
                    terminal_->report(sample_index, sample::State::completed);
                record(sample::State::completed);
            }
            catch (std::exception const& exception)
            {
                if (terminal_)
                    terminal_->report(sample_index, sample::State::failed, exception.what());
                record(sample::State::failed);
            }
        }
    }

    template <class SimulationT>
    void Runner<SimulationT>::run_sample(std::size_t sample_index)
    {
        auto setup{ campaign_.setups[sample_setup_index(sample_index)] };
        setup.seed = seeds_[sample_index];

        auto const path{ sample_path(sample_index) };
        std::filesystem::create_directories(path);

        SimulationT simulation{ setup, &geometry_cache_ };
        auto analysis_plan{ std::invoke(campaign_.analysis_plan, path) };

        simulation.run(analysis_plan);
    }

    template <class SimulationT>
    void Runner<SimulationT>::record(sample::State state)
    {
        std::scoped_lock lock{ counts_mutex_ };
        ++counts_.at(state);
    }

    template <class SimulationT>
    void Runner<SimulationT>::postprocess() const
    {
        if (verbose_)
            std::print("\n[{:%T}] Starting postprocessor.\n", WallClock::now());

        if (campaign_.replicate_count > 1)
            campaign::aggregate(campaign_path_);

        if (not campaign_.postprocessor)
            return;

        std::invoke(campaign_.postprocessor, campaign_path_);
        if (verbose_)
            std::print("[{:%T}] Postprocessing completed successfully.\n", WallClock::now());
    }

    template <class SimulationT>
    std::size_t Runner<SimulationT>::sample_setup_index(std::size_t sample_index) const
    {
        return sample_index % campaign_.setups.size();
    }

    template <class SimulationT>
    std::size_t Runner<SimulationT>::sample_replicate_index(std::size_t sample_index) const
    {
        return sample_index / campaign_.setups.size();
    }

    inline std::size_t index_width(std::size_t count) { return std::to_string(count - 1).size(); };

    template <class SimulationT>
    std::string Runner<SimulationT>::sample_name(std::size_t sample_index) const
    {
        return std::format(
            "{:0{}}/{:0{}}",
            sample_setup_index(sample_index),
            index_width(campaign_.setups.size()),
            sample_replicate_index(sample_index),
            index_width(campaign_.replicate_count));
    }

    template <class SimulationT>
    std::filesystem::path Runner<SimulationT>::sample_path(std::size_t sample_index) const
    {
        auto const setup_index{ sample_setup_index(sample_index) };
        auto const setup_count{ campaign_.setups.size() };
        auto const setup_path{ std::format("{:0{}}", setup_index, index_width(setup_count)) };
        auto path{ campaign_path_ / "setups" / setup_path };

        if (campaign_.replicate_count > 1)
            path /= std::format(
                "samples/{:0{}}",
                sample_replicate_index(sample_index),
                index_width(campaign_.replicate_count));

        return path;
    }
}
