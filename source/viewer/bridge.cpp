#include "pch.h"

#include "core.h"

#include "bridge.h"

#include "kmc/analysis_plan.h"
#include "kmc/simulation.h"
#include "lattice/site.h"


using namespace viewer;

namespace
{
    constexpr PackedState mask8{ 0xFF };

    constexpr unsigned element_shift{ 0 }, coordination_shift{ 8 }, max_neighbors_shift{ 16 },
        flags_shift{ 24 };
}

static_assert(
    std::atomic<PackedState>::is_always_lock_free,
    "Viewer Bridge requires lock-free 64-bit atomics.");

Bridge::Bridge(Atomic const& crystal, Collect collect, std::vector<kmc::ProcessId> moving_processes)
    : crystal_{ crystal },
      displayed_{ &crystal },
      collect_{ std::move(collect) },
      moving_processes_{ std::move(moving_processes) },
      size_{ crystal.size() },
      dirty_word_count_{ (size_ + bits_per_word - 1) / bits_per_word },
      states_{ std::make_unique<std::atomic<PackedState>[]>(size_) },
      dirty_{ std::make_unique<std::atomic<std::uint64_t>[]>(dirty_word_count_) },
      highlighted_{ std::make_unique<std::atomic_bool[]>(size_) }
{
    for (auto&& [index, site] : crystal.sites() | std::views::enumerate)
        states_[index].store(pack(capture(site)), std::memory_order_relaxed);
}

SiteState Bridge::capture(Atomic::Site const& site) noexcept
{
    return { .element = site.element(),
        .coordination = site.coordination(),
        .max_neighbors = static_cast<Coordination>(site.max_neighbors()),
        .pristine = site.is_pristine() };
}

PackedState Bridge::pack(SiteState state) noexcept
{
    return (static_cast<PackedState>(static_cast<std::uint8_t>(state.element)) << element_shift) |
           (static_cast<PackedState>(state.coordination) << coordination_shift) |
           (static_cast<PackedState>(state.max_neighbors) << max_neighbors_shift) |
           (static_cast<PackedState>(state.pristine) << flags_shift);
}

SiteState Bridge::unpack(PackedState packed) noexcept
{
    return { .element = static_cast<chemistry::Element>((packed >> element_shift) & mask8),
        .coordination = static_cast<Coordination>((packed >> coordination_shift) & mask8),
        .max_neighbors = static_cast<Coordination>((packed >> max_neighbors_shift) & mask8),
        .pristine = static_cast<bool>((packed >> flags_shift) & mask8) };
}

void Bridge::signal_update(lattice::Index index) noexcept
{
    dirty_[index / bits_per_word].fetch_or(
        std::uint64_t{ 1 } << (index % bits_per_word),
        std::memory_order_release);
}

void Bridge::publish(Atomic::Site const& site) noexcept
{
    const auto index{ site.index() };

    assert(index < size_);

    states_[index].store(pack(capture(site)), std::memory_order_relaxed);

    signal_update(index);
}

void Bridge::observe_processed(kmc::event::Record const& record)
{
    publish_event(record, crystal_);
}

void Bridge::publish_event(kmc::event::Record const& record, Atomic const& crystal)
{
    if (record.outcome != kmc::event::Outcome::accepted)
        return;

    publish_sites(record.sites(), moves_atom(record.process), crystal);
}

bool Bridge::moves_atom(kmc::ProcessId process) const
{
    return std::ranges::contains(moving_processes_, process);
}

void Bridge::publish_sites(std::span<lattice::Index const> sites, bool moves_atom, Atomic const& crystal)
{
    if (sites.size() == 2 and moves_atom and sites[0] != sites[1])
        swap_highlight(sites[0], sites[1]);

    for (auto index : sites)
    {
        publish(crystal.site(index));
        for (auto neighbor : crystal.neighbors(index))
            publish(neighbor);
    }
}

SiteState Bridge::state(lattice::Index index) const noexcept
{
    assert(index < size_);

    auto state{ unpack(states_[index].load(std::memory_order_acquire)) };

    state.highlighted = is_highlighted(index);

    return state;
}

void Bridge::set_highlighted(lattice::Index index, bool highlighted) noexcept
{
    assert(index < size_);

    const auto previous{ highlighted_[index].exchange(highlighted, std::memory_order_acq_rel) };

    if (previous != highlighted)
        signal_update(index);
}

bool Bridge::swap_highlight(lattice::Index first, lattice::Index second) noexcept
{
    assert(first < size_);
    assert(second < size_);
    assert(first != second);

    const auto first_highlighted{ highlighted_[first].load(std::memory_order_acquire) };
    const auto second_highlighted{ highlighted_[second].load(std::memory_order_acquire) };

    if (first_highlighted == second_highlighted)
        return false;

    highlighted_[first].store(second_highlighted, std::memory_order_release);
    highlighted_[second].store(first_highlighted, std::memory_order_release);

    signal_update(first);
    signal_update(second);

    return true;
}

gui::Status Bridge::capture(kmc::Simulation const& simulation) noexcept
{
    return {
        .step = simulation.step(),
        .rejection_fraction = simulation.rejection_fraction(),
        .physical_time = simulation.time(),
        .run_duration = simulation.run_duration(),
        .temperature = simulation.temperature(),
    };
}

void Bridge::take_snapshot(kmc::Simulation const& simulation) { update_gui(simulation, true); }

void Bridge::observe_completed(kmc::Simulation const& simulation) { update_gui(simulation, false); }

void Bridge::update_gui(kmc::Simulation const& simulation, bool append_sample)
{
    auto status{ capture(simulation) };

    gui::Sample sample{ .snapshot = {
                            .step = simulation.step(),
                            .time = simulation.time(),
                        } };

    if (collect_)
        collect_(status, append_sample ? &sample : nullptr);
    {
        std::scoped_lock lock{ gui_mutex_ };

        gui_update_required_ = true;
        gui_status_ = std::move(status);

        if (append_sample and collect_)
            pending_samples_.emplace_back(std::move(sample));
    }
}

bool Bridge::consume_gui(gui::Status& status, std::vector<gui::Sample>& samples)
{
    if (not gui_update_required_)
        return false;

    std::scoped_lock lock{ gui_mutex_ };

    status = std::move(gui_status_);

    samples.clear();
    samples.swap(pending_samples_);

    gui_update_required_ = false;
    return true;
}
