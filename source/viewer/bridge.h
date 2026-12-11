#pragma once
#include <atomic>
#include <bit>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <vector>
#include "kmc/observer.h"
#include "sample.h"
#include "state.h"

class viewer::Bridge
{
public:
    using MicrostateType = Atomic;
    using Collect = std::function<void(gui::Status&, gui::Sample*)>;

    virtual ~Bridge() = default;
    explicit Bridge(Atomic const&, Collect collect = {}, std::vector<kmc::ProcessId> moving_processes = {});

    // Only inspect the displayed microstate while the worker is paused.
    void display(Atomic const& crystal) noexcept { displayed_ = &crystal; }
    Atomic const& displayed_microstate() const noexcept { return *displayed_; }
    void publish_event(kmc::event::Record const&, Atomic const&);
    bool moves_atom(kmc::ProcessId) const;
    void publish_sites(std::span<lattice::Index const>, bool moves_atom, Atomic const&);

    void observe_processed(kmc::event::Record const&);
    void take_snapshot(kmc::Simulation const&);
    void observe_completed(kmc::Simulation const&);

    int replay_rate() const { return replay_rate_.load(std::memory_order_relaxed); }

    SiteState state(lattice::Index) const noexcept;

    template <class Function>
    bool consume(Function&& function)
    {
        bool changed{};

        for (std::size_t word{}; word < dirty_word_count_; ++word)
        {
            if (dirty_[word].load(std::memory_order_acquire) == 0)
                continue;

            auto bits{ dirty_[word].exchange(0, std::memory_order_acquire) };

            while (bits != 0)
            {
                const auto bit{ static_cast<std::size_t>(std::countr_zero(bits)) };
                const auto index{ word * bits_per_word + bit };

                if (index < size_)
                    std::invoke(
                        function,
                        static_cast<lattice::Index>(index),
                        state(static_cast<lattice::Index>(index)));

                bits &= bits - 1;
                changed = true;
            }
        }

        return changed;
    }

    void set_highlighted(lattice::Index index, bool highlighted) noexcept;
    bool swap_highlight(lattice::Index first, lattice::Index second) noexcept;

    void toggle_highlighted(lattice::Index index) noexcept
    {
        set_highlighted(index, not is_highlighted(index));
    }
    void remove_highlight(lattice::Index index) noexcept { set_highlighted(index, false); }
    bool is_highlighted(lattice::Index index) const noexcept
    {
        return highlighted_[index].load(std::memory_order_acquire);
    }

    bool consume_gui(gui::Status& status, std::vector<gui::Sample>& samples);

    void request_task(Task task) noexcept { task_request_.store(task, std::memory_order_release); }

    std::optional<Task> consume_task_request() noexcept
    {
        const auto request{ task_request_.exchange(Task::none, std::memory_order_acq_rel) };
        if (request == Task::none)
            return std::nullopt;
        else
            return request;
    }

    void publish_task(Task task) noexcept { task_.store(task, std::memory_order_release); }

    Task task() const noexcept { return task_.load(std::memory_order_acquire); }

    void set_replay_rate(int rate) noexcept { replay_rate_.store(rate, std::memory_order_relaxed); }

private:
    void update_gui(kmc::Simulation const&, bool append_sample);
    void signal_update(lattice::Index index) noexcept;
    void publish(Atomic::Site const&) noexcept;

    static PackedState pack(SiteState) noexcept;
    static SiteState unpack(PackedState) noexcept;
    static SiteState capture(Atomic::Site const&) noexcept;
    static gui::Status capture(kmc::Simulation const&) noexcept;

    static constexpr std::size_t bits_per_word{ std::numeric_limits<std::uint64_t>::digits };

    Atomic const& crystal_;
    Atomic const* displayed_;
    Collect collect_;
    std::vector<kmc::ProcessId> moving_processes_;

    std::size_t size_{};
    std::size_t dirty_word_count_{};

    std::unique_ptr<std::atomic<PackedState>[]> states_;
    std::unique_ptr<std::atomic<std::uint64_t>[]> dirty_;

    std::unique_ptr<std::atomic_bool[]> highlighted_;

    mutable std::mutex gui_mutex_;
    gui::Status gui_status_{};
    std::vector<gui::Sample> pending_samples_;
    std::atomic<bool> gui_update_required_{};

    std::atomic<Task> task_{ Task::pause }, task_request_{ Task::none };
    std::atomic<int> replay_rate_{};
};

namespace viewer
{
    template <class SimulationT>
    class BridgeObserver final : public Bridge, public kmc::Observer<SimulationT>
    {
    public:
        using Bridge::Bridge;
        std::string_view name() const override { return "viewer_bridge"; }
        kmc::Subscription subscriptions() const override
        {
            return kmc::Subscription::processed | kmc::Subscription::snapshot;
        }
        void observe_processed(kmc::event::Record const& record) override
        {
            Bridge::observe_processed(record);
        }
        void take_snapshot(SimulationT const& sim) override { Bridge::take_snapshot(sim); }
        void observe_completed(SimulationT const& sim) override { Bridge::observe_completed(sim); }
    };
}
