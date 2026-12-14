#pragma once
#include "atomic.h"
#include "atomic_record.h"
#include "viewer/trajectory/history.h"
#include "viewer/trajectory/replay.h"
#include <chrono>
#include <thread>
#include <cmath>
#include <algorithm>
#include <array>
#include <span>
#include <optional>

namespace viewer::atomic
{
    class Replay final : public viewer::Replay
    {
    public:
        Replay(Microstate const& live, View& view, std::size_t limit)
            : live_{live}, view_{view}, history_{limit}
        {
            Record::validate_size(live.size());
        }

        void before(std::span<lattice::Index const> sites, bool moves_atom)
        {
            history_.prepare_append();
            pending_ = Record::capture_unchecked(sites, live_, moves_atom);
        }

        void after()
        {
            pending_.finish(live_);
            history_.append(pending_);
            playback_step_.store(history_.end(), std::memory_order_relaxed);
            available_.store(true, std::memory_order_release);
        }

        bool available() const noexcept override { return available_.load(std::memory_order_acquire); }
        simulation::Step playback_step() const noexcept override { return playback_step_.load(std::memory_order_relaxed); }

        void restore_latest(std::stop_token token) override
        {
            if (not replay_) return;
            while (not token.stop_requested() and playback_step() < history_.end())
                advance(true);
            if (playback_step() == history_.end())
            {
                view_.display(live_);
                replay_.reset();
            }
        }

        void play(std::stop_token token, std::atomic<int> const& rate) override
        {
            if (not replay_)
            {
                replay_.emplace(live_);
                view_.display(*replay_);
            }

            using Clock = std::chrono::steady_clock;
            constexpr auto tick = std::chrono::milliseconds{10};
            auto previous = Clock::now();
            double pending_steps{};
            int direction{};
            while (not token.stop_requested())
            {
                const auto now = Clock::now();
                const auto elapsed = std::chrono::duration<double>(now - previous).count();
                previous = now;
                const auto speed = rate.load(std::memory_order_relaxed);
                const int next_direction = (speed > 0) - (speed < 0);
                if (next_direction != direction) pending_steps = 0;
                direction = next_direction;
                if (direction)
                {
                    pending_steps += std::abs(static_cast<double>(speed)) * elapsed;
                    auto steps = static_cast<std::size_t>(std::min(pending_steps, 1'000'000.0));
                    pending_steps -= static_cast<double>(steps);
                    while (steps-- and not token.stop_requested())
                    {
                        if ((direction > 0 and playback_step() == history_.end()) or
                            (direction < 0 and playback_step() == history_.first()))
                        {
                            pending_steps = 0;
                            break;
                        }
                        advance(direction > 0);
                    }
                }
                std::this_thread::sleep_until(now + tick);
            }
        }

    private:
        void advance(bool forward)
        {
            const auto step = static_cast<std::size_t>(playback_step());
            auto const& record = history_[forward ? step : step - 1];
            record.apply(*replay_);
            std::array<lattice::Index, 2> sites{};
            auto const stored{record.sites()};
            std::ranges::copy(stored, sites.begin());
            view_.publish_sites(std::span<lattice::Index const>{sites}.first(stored.size()),
                record.moves_atom(), *replay_);
            playback_step_.store(forward ? step + 1 : step - 1, std::memory_order_relaxed);
        }

        Microstate const& live_;
        View& view_;
        TrajectoryHistory<Record> history_;
        Record pending_{};
        std::optional<Microstate> replay_;
        std::atomic<simulation::Step> playback_step_{};
        std::atomic_bool available_{};
    };
}
