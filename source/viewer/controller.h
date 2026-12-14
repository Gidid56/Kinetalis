#pragma once
#include "types.h"
#include "session.h"
#include "trajectory/replay.h"
#include <atomic>
#include <thread>
#include <mutex>
#include <string>
#include <exception>
#include <utility>

namespace viewer
{
    class Controller
    {
    public:
        ~Controller() { stop(); }

        void bind(SessionInterface* session, Replay* replay = nullptr)
        {
            stop();
            session_ = session;
            replay_ = replay;
            request_ = Task::none;
            rate_.store(0, std::memory_order_relaxed);
            std::scoped_lock lock{ error_mutex_ };
            error_.clear();
        }

        Task task() const noexcept { return task_.load(std::memory_order_acquire); }
        bool can_replay() const noexcept { return replay_ and replay_->available(); }
        int replay_rate() const noexcept { return rate_.load(std::memory_order_relaxed); }
        void set_replay_rate(int rate) noexcept { rate_.store(rate, std::memory_order_relaxed); }
        void request(Task task) noexcept { request_ = task; }
        void consume_request()
        {
            auto const requested = std::exchange(request_, Task::none);
            if (requested != Task::none)
                set_task(requested);
        }

        void set_task(Task requested)
        {
            if (requested == Task::pause) { stop(); return; }
            if (not session_ or requested == Task::none)
                return;
            if (requested == task() and worker_.joinable())
                return;
            stop();
            if (requested == Task::run and session_->completed())
                return;
            if (requested == Task::replay and not can_replay())
                return;
            task_.store(requested, std::memory_order_release);
            worker_ = std::jthread{[this, requested](std::stop_token token) {
                try
                {
                    if (requested == Task::run)
                    {
                        if (replay_)
                            replay_->restore_latest(token);
                        if (not token.stop_requested())
                            session_->run(token);
                    }
                    else replay_->play(token, rate_);
                }
                catch (std::exception const& exception)
                {
                    std::scoped_lock lock{ error_mutex_ };
                    error_ = exception.what();
                }
                catch (...)
                {
                    std::scoped_lock lock{ error_mutex_ };
                    error_ = "Unknown worker failure.";
                }
                task_.store(Task::pause, std::memory_order_release);
            }};
        }

        void stop()
        {
            if (worker_.joinable())
            {
                worker_.request_stop();
                worker_.join();
            }
            task_.store(Task::pause, std::memory_order_release);
        }

        std::string error() const
        {
            std::scoped_lock lock{ error_mutex_ };
            return error_;
        }

        simulation::Step playback_step() const noexcept
        {
            return replay_ ? replay_->playback_step() : 0;
        }

    private:
        SessionInterface* session_{};
        Replay* replay_{};
        std::jthread worker_;
        std::atomic<Task> task_{ Task::pause };
        Task request_{Task::none}; // Rendering thread only.
        std::atomic<int> rate_{};
        mutable std::mutex error_mutex_;
        std::string error_;
    };
}
