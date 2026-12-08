#include "pch.h"

#include "trajectory.h"

#include "bridge.h"
#include "kmc/event.h"
#include "lattice/site.h"

using namespace viewer;

void Trajectory::observe_selected(kmc::event::Record const& record)
{
    std::array<chemistry::Element, 2> elements{};
    for (std::size_t i{}; i < record.sites().size(); ++i)
        elements[i] = record.sites()[i]->element();

    records_.push_back({ record, elements, elements });
    playback_step_ = records_.size();
}

void Trajectory::observe_processed(kmc::event::Record const& record)
{
    assert(not records_.empty());
    auto& after{ records_.back().after };
    for (std::size_t i{}; i < record.sites().size(); ++i)
        after[i] = record.sites()[i]->element();
}

void Trajectory::apply_step(Direction direction)
{
    auto& entry{ records_.at(playback_step_) };
    auto& record{ entry.record };

    if (viewer_bridge_)
        viewer_bridge_->observe_selected(record);

    if (record.outcome == kmc::event::Outcome::accepted)
    {
        // Restore the recorded before/after states without interpreting the event type.
        auto const& elements{ direction == Direction::forwards ? entry.after : entry.before };
        auto const sites{ record.sites() };
        for (std::size_t i{ sites.size() }; i-- > 0;)
            sites[i]->set_element(lattice_, elements[i]);

        if (viewer_bridge_)
            viewer_bridge_->observe_processed(record);
    }
}

void Trajectory::make_step(Direction direction)
{
    if (not finished(direction))
    {
        switch (direction)
        {
            case Direction::forwards:
                apply_step(Direction::forwards);
                ++playback_step_;
                break;
            case Direction::backwards:
                --playback_step_;
                apply_step(Direction::backwards);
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
    while (not token.stop_requested() and not finished(Direction::forwards))
    {
        make_step(Direction::forwards);
    }
}

void Trajectory::replay(std::stop_token token)
{
    assert(viewer_bridge_);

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
