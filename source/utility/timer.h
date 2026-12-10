#pragma once
#include <chrono>

namespace utility
{
    class Timer
    {
    public:
        using Clock = std::chrono::steady_clock;

        explicit Timer(bool start = false)
        {
            if (start)
                this->start();
        }

        bool is_running() const noexcept { return running_; }

        void start() noexcept
        {
            if (running_)
                return;

            start_ = Clock::now();
            running_ = true;
        }

        void stop() noexcept
        {
            if (not running_)
                return;

            duration_ += Clock::now() - start_;
            running_ = false;
        }

        Clock::duration duration() const noexcept
        {
            if (running_)
                return duration_ + Clock::now() - start_;
            return duration_;
        }

    private:
        bool running_{ false };
        Clock::time_point start_{};
        Clock::duration duration_{};
    };

    class TimerGuard
    {
    public:
        explicit TimerGuard(Timer& timer) : timer_{ timer }, owns_run_{ not timer.is_running() }
        {
            if (owns_run_)
                timer_.start();
        }

        TimerGuard(TimerGuard const&) = delete;
        TimerGuard& operator=(TimerGuard const&) = delete;
        TimerGuard(TimerGuard&&) = delete;
        TimerGuard& operator=(TimerGuard&&) = delete;

        ~TimerGuard()
        {
            if (owns_run_)
                timer_.stop();
        }

    private:
        Timer& timer_;
        bool owns_run_;
    };
}
