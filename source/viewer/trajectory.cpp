#include "pch.h"

#include "trajectory.h"

#include "bridge.h"
#include "kmc/event.h"
#include "lattice/site.h"
#include <thread>

using namespace viewer;

void Trajectory::observe_selected(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;

    records_.prepare_append();
    pending_ = detail::TrajectoryRecord::capture(record.sites(), crystal_,
        viewer_bridge_ and viewer_bridge_->moves_atom(record.process));
}

void Trajectory::observe_processed(kmc::event::Record const& record)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;

    pending_.finish(crystal_);
    records_.append(pending_);
    playback_step_ = records_.size();
}

void Trajectory::apply_step()
{
    auto const& entry{ records_[playback_step_] };
    entry.apply(*replay_);

    if (viewer_bridge_)
        viewer_bridge_->publish_sites(entry.sites(), entry.moves_atom(), *replay_);
}

void Trajectory::make_step(Direction direction)
{
    if (not finished(direction))
    {
        switch (direction)
        {
            case Direction::forwards:
                apply_step();
                ++playback_step_;
                break;
            case Direction::backwards:
                --playback_step_;
                apply_step();
                break;
        }
    }
}

bool Trajectory::finished(Direction direction) const
{
    switch (direction)
    {
        case Direction::forwards: return playback_step_ == records_.size();
        case Direction::backwards: return playback_step_ == 0;
        default: return false;
    }
}

void Trajectory::replay_all(std::stop_token token)
{
    if (not replay_)
        return;

    while (not token.stop_requested() and not finished(Direction::forwards))
    {
        make_step(Direction::forwards);
    }
    if (finished(Direction::forwards))
    {
        viewer_bridge_->display(crystal_);
        replay_.reset();
    }
}

void Trajectory::replay(std::stop_token token)
{
    assert(viewer_bridge_);
    if (not replay_)
    {
        replay_.emplace(crystal_);
        viewer_bridge_->display(*replay_);
    }

    using Clock = std::chrono::steady_clock;

    constexpr std::chrono::milliseconds tick{ 10 };

    auto previous{ Clock::now() };
    double pending_steps{};
    Direction previous_direction{ Direction::none };

    while (not token.stop_requested())
    {
        const auto start{ Clock::now() };
        const auto elapsed{ std::chrono::duration<double>(start - previous).count() };
        previous = start;

        const auto rate{ viewer_bridge_->replay_rate() };

        if (rate == 0)
        {
            pending_steps = 0;
            previous_direction = Direction::none;
            std::this_thread::sleep_until(start + tick);
            continue;
        }

        Direction direction{ rate > 0 ? Direction::forwards : Direction::backwards };

        if (direction != previous_direction)
        {
            pending_steps = 0;
            previous_direction = direction;
        }

        pending_steps += static_cast<double>(std::abs(rate)) * elapsed;
        const auto steps{ static_cast<std::size_t>(pending_steps) };
        pending_steps -= static_cast<double>(steps);

        for (std::size_t step{};
            step < steps and not token.stop_requested() and not finished(direction);
            ++step)
        {
            make_step(direction);
        }

        if (finished(direction))
            pending_steps = 0;

        std::this_thread::sleep_until(start + tick);
    }
}
