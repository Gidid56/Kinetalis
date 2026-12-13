#include "batch/runner.h"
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

    bool Runner::execute(campaign::Base const& campaign)
    {
        initialize(campaign);

        write_init(campaign);
        run_samples(campaign);
        write_final();

        if (counts_[sample::State::failed] != 0)
        {
            if (verbose_)
                std::print(stderr, "Postprocessing skipped: campaign contains failed samples.\n");
            return false;
        }

        postprocess(campaign.postprocessor);

        return true;
    }

    void Runner::initialize(campaign::Base const& campaign)
    {
        setup_count_ = campaign.setup_count();
        replicate_count_ = campaign.replicate_count;
        campaign_path_ = file::create_unique_directory(results_path_,
            campaign.name.empty() ? "campaign" : campaign.name);

        generate_seeds(campaign.seed);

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

    void Runner::write_init(campaign::Base const& campaign)
    {
        if (verbose_)
            std::print(
                "\n[{:%T}] Starting campaign '{}'.\n{}\n",
                WallClock::now(),
                campaign_path_.filename().string(),
                campaign_info());

        write_campaign(campaign);
        write_setups(campaign);
        write_samples();
    }

    void Runner::write_campaign(campaign::Base const& campaign)
    {
        file::write<txt>(campaign_path_ / "campaign", campaign_info());
        file::write<txt>(campaign_path_ / "provenance", kinetalis::build_info());
        auto const [resolution, settings, data] = campaign.observer_settings(campaign_path_);
        observer_storage_ = data;
        file::write<file::Type::csv>(campaign_path_ / "observer_resolution", resolution);
        file::write<txt>(campaign_path_ / "observer_settings", settings);
    }

    void Runner::write_setups(campaign::Base const& campaign) const
    {
        std::string text{ "setup,description\n" };

        for (std::size_t index{}; index < campaign.setup_count(); ++index)
            std::format_to(
                std::back_inserter(text),
                "{},{}\n",
                index,
                csv::Table::encode_field(campaign.setup_name(index)));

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

    void Runner::run_samples(campaign::Base const& campaign)
    {
        std::vector<std::jthread> workers;
        workers.reserve(worker_count());

        for (std::size_t worker{}; worker < worker_count(); ++worker)
            workers.emplace_back([this, &campaign] { run_worker(campaign); });
    }

    void Runner::run_worker(campaign::Base const& campaign)
    {
        while (true)
        {
            std::size_t setup_index{}, sample_index{};
            lattice::SharedGeometry geometry;
            try
            {
                {
                    std::scoped_lock lock{dispatch_mutex_};
                    if (next_sample_ >= sample_count()) return;

                    // Dispatch setup-major while preserving sample IDs and seeds.
                    const auto dispatch_index{next_sample_++};
                    setup_index = dispatch_index / replicate_count_;
                    const auto replicate_index{dispatch_index % replicate_count_};
                    sample_index = replicate_index * setup_count_ + setup_index;

                    if (terminal_)
                        terminal_->report(sample_index, sample::State::running, sample_name(sample_index));
                    if (replicate_index == 0) dispatch_geometry_.reset();
                    if (not dispatch_geometry_)
                        dispatch_geometry_ = campaign.create_geometry(setup_index, observer_storage_);

                    // Only the not-yet-dispatched replicates need the runner's
                    // reference. Active simulations retain their own ownership.
                    geometry = replicate_index + 1 == replicate_count_ ?
                        std::move(dispatch_geometry_) : dispatch_geometry_;
                }
                auto const path = sample_path(sample_index);
                std::filesystem::create_directories(path);
                campaign.run_sample(setup_index, seeds_[sample_index], path, std::move(geometry));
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
