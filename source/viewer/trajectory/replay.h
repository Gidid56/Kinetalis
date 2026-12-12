#pragma once
#include <stop_token>
#include <atomic>
#include "simulation/types.h"

namespace viewer
{
    class Replay
    {
    public:
        virtual ~Replay() = default;
        virtual void restore_latest(std::stop_token) = 0;
        virtual void play(std::stop_token, std::atomic<int> const& rate) = 0;
        virtual simulation::Step playback_step() const noexcept = 0;
        virtual bool available() const noexcept = 0;
    };
}
