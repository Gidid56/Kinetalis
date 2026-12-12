#include "batch/runner.h"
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

#include "simulation/rng.h"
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

    Runner::Runner(std::filesystem::path results_path, std::size_t concurrency_count, bool verbose)
        : results_path_{std::move(results_path)},
          concurrency_count_{concurrency_count},
          verbose_{verbose}
    {
        if (concurrency_count == 0)
            throw std::invalid_argument{"Batch concurrency must be positive."};
    }

    bool Runner::run_impl(std::function<bool()> const& operation)
    {
        if (std::exchange(used_, true))
            throw std::logic_error{ "Runner can only be used once." };

        try
        {
            return operation();
        }
        catch (std::exception const& exception)
        {
            if (verbose_)
                std::print(stderr, "\n[{:%T}] Error: {}\n", WallClock::now(), exception.what());
            return false;
        }
    }

    bool Runner::execute(CampaignParameters const& parameters, Execution const& execution)
    {
        initialize(parameters, execution.setup_count);

        write_init(execution);
        run_samples(execution);
        write_final();

        if (counts_[sample::State::failed] != 0)
        {
            if (verbose_)
                std::print(stderr, "Postprocessing skipped: campaign contains failed samples.\n");
            return false;
        }

        postprocess(parameters.postprocessor);

        return true;
    }

    void Runner::initialize(CampaignParameters const& parameters, std::size_t setup_count)
    {
        setup_count_ = setup_count;
        replicate_count_ = parameters.replicate_count;
        campaign_path_ = file::create_unique_directory(results_path_,
            parameters.name.empty() ? "campaign" : parameters.name);

        generate_seeds(parameters.seed);

        if (verbose_)
            terminal_ = std::make_unique<Terminal>(sample_count(), worker_count());
    }

    void Runner::generate_seeds(std::string const& seed)
    {
        simulation::RNG campaign_rng{ seed };

        rng_info_ = std::format("{}", campaign_rng);
        seeds_.resize(sample_count());

        auto const setup_count{ setup_count_ };

        for (std::size_t setup_index{}; setup_index < setup_count; ++setup_index)
        {
            simulation::RNG replicate_rng{ campaign_rng.generate_seed() };

            for (std::size_t replicate_index{}; replicate_index < replicate_count_;
                ++replicate_index)
            {
                auto const sample_index{ replicate_index * setup_count + setup_index };

                seeds_[sample_index] = replicate_rng.generate_seed();
            }
        }
    }

    std::string Runner::campaign_info() const
    {
        return std::format(
            "Campaign {}\n"
            "{} setups × {} replicates = {} total samples.\n",
            rng_info_,
            setup_count_,
            replicate_count_,
            sample_count());
    }

    void Runner::write_init(Execution const& execution) const
    {
        if (verbose_)
            std::print(
                "\n[{:%T}] Starting campaign '{}'.\n{}\n",
                WallClock::now(),
                campaign_path_.filename().string(),
                campaign_info());

        write_campaign(execution);
        write_setups(execution);
        write_samples();
    }

    void Runner::write_campaign(Execution const& execution) const
    {
        file::write<txt>(campaign_path_ / "campaign", campaign_info());
        file::write<txt>(campaign_path_ / "provenance", kinetalis::build_info());
        auto const [resolution, settings] = execution.observer_settings(campaign_path_);
        file::write<file::Type::csv>(campaign_path_ / "observer_resolution", resolution);
        file::write<txt>(campaign_path_ / "observer_settings", settings);
    }

    void Runner::write_setups(Execution const& execution) const
    {
        std::string text{ "setup,description\n" };

        for (std::size_t index{}; index < execution.setup_count; ++index)
            std::format_to(
                std::back_inserter(text),
                "{},{}\n",
                index,
                csv::Table::encode_field(execution.setup_name(index)));

        file::write<file::Type::csv>(campaign_path_ / "setups", text);
    }

    void Runner::write_samples() const
    {
        std::string text{ "sample,setup,replicate,seed\n" };

        for (std::size_t sample_index{}; sample_index < seeds_.size(); ++sample_index)
            std::format_to(
                std::back_inserter(text),
                "{},{},{},{}\n",
                sample_name(sample_index),
                sample_setup_index(sample_index),
                sample_replicate_index(sample_index),
                simulation::RNG::seed_to_string(seeds_[sample_index]));

        file::write<file::Type::csv>(campaign_path_ / "samples", text);
    }

    void Runner::write_final() const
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

    std::size_t Runner::sample_count() const
    {
        return setup_count_ * replicate_count_;
    }

    std::size_t Runner::worker_count() const
    {
        return std::min(concurrency_count_, sample_count());
    }

    void Runner::run_samples(Execution const& execution)
    {
        std::vector<std::jthread> workers;
        workers.reserve(worker_count());

        for (std::size_t worker{}; worker < worker_count(); ++worker)
            workers.emplace_back([this, &execution] { run_worker(execution); });
    }

    void Runner::run_worker(Execution const& execution)
    {
        while (true)
        {
            auto const dispatch_index{ next_sample_.fetch_add(1, std::memory_order_relaxed) };

            if (dispatch_index >= sample_count())
                return;

            // Dispatch setup-major while preserving the existing sample IDs and seeds.
            auto const setup_index{ dispatch_index / replicate_count_ };
            auto const replicate_index{ dispatch_index % replicate_count_ };
            auto const sample_index{ replicate_index * setup_count_ + setup_index };

            try
            {
                if (terminal_)
                    terminal_->report(sample_index, sample::State::running, sample_name(sample_index));
                auto const path = sample_path(sample_index);
                std::filesystem::create_directories(path);
                execution.run_sample(setup_index, seeds_[sample_index], path);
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

    void Runner::record(sample::State state)
    {
        std::scoped_lock lock{ counts_mutex_ };
        ++counts_.at(state);
    }

    void Runner::postprocess(Postprocessor const& postprocessor) const
    {
        if (verbose_)
            std::print("\n[{:%T}] Starting postprocessor.\n", WallClock::now());

        if (replicate_count_ > 1)
            campaign::aggregate(campaign_path_);

        if (not postprocessor)
            return;

        postprocessor(campaign_path_);
        if (verbose_)
            std::print("[{:%T}] Postprocessing completed successfully.\n", WallClock::now());
    }

    std::size_t Runner::sample_setup_index(std::size_t sample_index) const
    {
        return sample_index % setup_count_;
    }

    std::size_t Runner::sample_replicate_index(std::size_t sample_index) const
    {
        return sample_index / setup_count_;
    }

    static std::size_t index_width(std::size_t count) { return std::to_string(count - 1).size(); }

    std::string Runner::sample_name(std::size_t sample_index) const
    {
        return std::format(
            "{:0{}}/{:0{}}",
            sample_setup_index(sample_index),
            index_width(setup_count_),
            sample_replicate_index(sample_index),
            index_width(replicate_count_));
    }

    std::filesystem::path Runner::sample_path(std::size_t sample_index) const
    {
        auto const setup_index{ sample_setup_index(sample_index) };
        auto const setup_count{ setup_count_ };
        auto const setup_path{ std::format("{:0{}}", setup_index, index_width(setup_count)) };
        auto path{ campaign_path_ / "setups" / setup_path };

        if (replicate_count_ > 1)
            path /= std::format(
                "samples/{:0{}}",
                sample_replicate_index(sample_index),
                index_width(replicate_count_));

        return path;
    }
}
