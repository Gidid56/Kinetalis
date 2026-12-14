#pragma once
#include "simulation/observable.h"
#include <mutex>
#include <deque>
#include <vector>
#include <string>
#include <optional>
#include <utility>
#include <cstddef>
#include <stdexcept>

namespace viewer
{
    struct Progress
    {
        simulation::observable::Coordinates coordinates;
        std::optional<double> rejection_fraction;
        std::vector<std::pair<std::string, std::string>> properties;
    };

    struct ScientificSample
    {
        std::size_t source{};
        std::string observer;
        simulation::observable::Coordinates coordinates;
        simulation::Observables data;
    };

    // Value-owned snapshots. No rendering-thread reads of live observers.
    class SampleBuffer
    {
    public:
        explicit SampleBuffer(std::size_t capacity = 8192)
            : capacity_{ capacity }
        {
            if (capacity == 0) throw std::invalid_argument{"Sample buffer capacity must be positive."};
        }

        void publish(ScientificSample sample)
        {
            std::scoped_lock lock{ mutex_ };
            if (pending_.size() == capacity_)
            {
                pending_.pop_front();
                ++dropped_;
            }
            pending_.push_back(std::move(sample));
        }

        void publish(Progress progress)
        {
            std::scoped_lock lock{ mutex_ };
            progress_ = std::move(progress);
        }

        struct Batch
        {
            std::optional<Progress> progress;
            std::deque<ScientificSample> samples;
            std::size_t dropped{};
        };

        Batch consume()
        {
            std::scoped_lock lock{ mutex_ };
            Batch result;
            result.progress = std::exchange(progress_, std::nullopt);
            result.samples.swap(pending_);
            result.dropped = std::exchange(dropped_, 0);
            return result;
        }

    private:
        std::mutex mutex_;
        std::size_t capacity_, dropped_{};
        std::optional<Progress> progress_;
        std::deque<ScientificSample> pending_;
    };
}
