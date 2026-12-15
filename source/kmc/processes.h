#pragma once
#include "event.h"
#include "lattice/geometry.h"
#include "microstate/concepts.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <format>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace kmc
{
    template <class Process_, class Microstate_>
    concept IsProcess = requires(Process_ const& process, Microstate_& microstate, Microstate_ const& state,
        lattice::Index source, std::span<lattice::Neighborhood const> sites)
    {
        { std::string_view{ Process_::name } } -> std::same_as<std::string_view>;
        { Process_::slot_count } -> std::convertible_to<std::size_t>;
        { Process_::slot_layout } -> std::convertible_to<SlotLayout>;
        { process.is_candidate(state.site(source)) } -> std::convertible_to<bool>;
        { process.execute(sites, microstate) } -> std::same_as<void>;
        { process.settings() } -> std::convertible_to<std::string>;
    } and (Process_::slot_count > 0) and
        (Process_::slot_layout == SlotLayout::site or
            (Process_::slot_layout == SlotLayout::neighbor and
                requires(Microstate_ const& state, lattice::Index index) {
                    { state.site(index).max_neighbors() } -> std::convertible_to<std::size_t>;
                    { state.geometry().neighbors(index) } -> std::same_as<lattice::Neighborhood>;
                }));

    // Slots are source-local or ordered by the source's immutable neighbor stencil.
    template <class Process_>
    event::Location slot_location(lattice::Index source, SlotId slot,
        lattice::Neighborhood const& neighbors = {})
    {
        if constexpr (Process_::slot_layout == SlotLayout::neighbor)
        {
            assert(neighbors.index() == source and slot < neighbors.size());
            return event::Location{ source, neighbors[slot] };
        }
        else
            return event::Location{ source };
    }

    // The caller has already established the geometric and process slot bounds.
    bool is_slot_candidate(auto const& process, auto const& source, SlotId slot)
    {
        if constexpr (requires { process.has_slot(source, slot); })
            return process.has_slot(source, slot);
        else
            return true;
    }

    // Complete availability check for callers without a bounded slot range.
    bool has_slot(auto const& process, auto const& source, SlotId slot)
    {
        using Process = std::remove_cvref_t<decltype(process)>;
        if (slot >= Process::slot_count)
            return false;
        if constexpr (Process::slot_layout == SlotLayout::neighbor)
            if (slot >= source.max_neighbors())
                return false;
        return is_slot_candidate(process, source, slot);
    }

    // The source predicate has already been checked once per process and site.
    bool is_location_candidate(auto const& process, event::Location const& location,
        auto const& microstate)
    {
        if constexpr (requires { process.is_candidate(location, microstate); })
            return process.is_candidate(location, microstate);
        else
            return true;
    }

    template <class Process_, class Microstate_>
    concept HasRejection = requires(Process_ const& process, event::Location const& location,
        Microstate_ const& microstate) { process.is_rejected(location, microstate); };

    bool is_rejected(auto const& process, event::Location const& location,
        auto const& microstate)
    {
        if constexpr (HasRejection<decltype(process), decltype(microstate)>)
            return process.is_rejected(location, microstate);
        else
            return false;
    }

    // Radii are measured from the source of a stored event, including all
    // mutable state read by its candidate predicates or rate classification.
    // Rejection predicates are evaluated at selection, not cached.
    template <class Kinetics_, class Process_>
    constexpr std::size_t invalidation_hops()
    {
        if constexpr (requires { Kinetics_::template rate_invalidation_hops<Process_>; })
        {
            static_assert(requires { Process_::invalidation_hops; },
                "Process-specific kinetics require an explicit eligibility radius.");
            return std::max<std::size_t>(Process_::invalidation_hops,
                Kinetics_::template rate_invalidation_hops<Process_>);
        }
        else if constexpr (requires { Process_::invalidation_hops; })
            return std::max<std::size_t>(Process_::invalidation_hops, Kinetics_::invalidation_hops);
        else
            return Kinetics_::invalidation_hops;
    }

    // Optional endpoint-local contract for ordered nearest-neighbor slots:
    // outside the source radius, all remaining dependencies are within
    // invalidation_hops - 1 hops of the slot's target. Without this contract,
    // reconstruct the entire record.
    template <class Kinetics_, class Process_>
    constexpr bool partial_invalidation()
    {
        if constexpr (Process_::slot_layout != SlotLayout::neighbor)
            return false;
        else if constexpr (requires { Process_::source_invalidation_hops;
            Kinetics_::template rate_invalidation_hops<Process_>; })
        {
            constexpr auto rate_source = [] {
                if constexpr (requires { Kinetics_::template rate_source_invalidation_hops<Process_>; })
                    return Kinetics_::template rate_source_invalidation_hops<Process_>;
                else
                    return Kinetics_::template rate_invalidation_hops<Process_>;
            }();
            constexpr auto source{ std::max<std::size_t>(Process_::source_invalidation_hops, rate_source) };
            return Process_::slot_count <= 64 and source < invalidation_hops<Kinetics_, Process_>();
        }
        else
            return false;
    }

    template <class... Processes_>
    class Processes
    {
    public:
        static constexpr std::size_t process_count{ sizeof...(Processes_) };
        static constexpr std::size_t slot_count{ (Processes_::slot_count + ... + std::size_t{}) };
        static constexpr auto geometry_storage{(lattice::geometry::Storage::none | ... |
            lattice::geometry::storage_of<Processes_>)};

        template <class Microstate_>
        static constexpr bool compatible{ (IsProcess<Processes_, Microstate_> and ...) };

        template <class Microstate_>
        static constexpr bool supports_rejection{ (HasRejection<Processes_, Microstate_> or ...) };

        template <class Kinetics_>
        static constexpr std::size_t invalidation_hops{
            std::max({ std::size_t{}, kmc::invalidation_hops<Kinetics_, Processes_>()... })};

        template <class Kinetics_>
        static constexpr bool uniform_invalidation{
            ((kmc::invalidation_hops<Kinetics_, Processes_>() == invalidation_hops<Kinetics_>) and ...)};

        template <class Kinetics_>
        static constexpr bool partial_invalidation{
            (kmc::partial_invalidation<Kinetics_, Processes_>() or ...)};

        // Process IDs are one-based tuple indices, independent of the slot layout.
        static constexpr auto categories()
            requires requires { std::array{ Processes_::category... }; }
        {
            return std::array{ Processes_::category... };
        }

        template <class Process_>
        auto& get(this auto& self) noexcept
        {
            return std::get<Process_>(self.processes_);
        }

        bool is_candidate(auto const& site) const
        {
            return std::apply(
                [&](auto const&... processes) { return (processes.is_candidate(site) or ...); },
                processes_);
        }

        template <class Function_>
        void for_each(Function_&& function) const
        {
            [&]<std::size_t... indices>(std::index_sequence<indices...>) {
                (std::invoke(function, std::get<indices>(processes_), offsets_[indices],
                    static_cast<ProcessId>(indices + 1)), ...);
            }(std::index_sequence_for<Processes_...>{});
        }

        // Dispatch both processes and their stored records using the same layout.
        template <class Function_>
        static void visit_slot(SlotId slot, Function_&& function)
        {
            assert(slot < slot_count);
            [[maybe_unused]] const bool found = [&]<std::size_t... indices>(std::index_sequence<indices...>) {
                return ((slot >= offsets_[indices] and slot < offsets_[indices + 1] ?
                    (std::invoke(function, std::integral_constant<std::size_t, indices>{},
                        slot - offsets_[indices], static_cast<ProcessId>(indices + 1)), true) : false) or ...);
            }(std::index_sequence_for<Processes_...>{});
            assert(found);
        }

        template <class Function_>
        void visit(SlotId slot, Function_&& function) const
        {
            visit_slot(slot, [&](auto index, SlotId local, ProcessId id) {
                std::invoke(function, std::get<decltype(index)::value>(processes_), local, id);
            });
        }

        event::Record make_record(SlotId slot, lattice::Index source,
            auto const& microstate, RateClassKey class_key) const
        {
            std::optional<lattice::Neighborhood> neighbors;
            return make_record(slot, source, microstate, class_key, neighbors);
        }

        event::Record make_record(SlotId slot, lattice::Index source,
            auto const& microstate, RateClassKey class_key,
            std::optional<lattice::Neighborhood>& neighbors) const
        {
            neighbors.reset();
            std::optional<event::Record> record;
            const auto site{ microstate.site(source) };
            visit(slot, [&](auto const& process, SlotId local_slot, ProcessId id) {
                assert(kmc::has_slot(process, site, local_slot));
                using Process = std::remove_cvref_t<decltype(process)>;
                const auto location = [&] {
                    if constexpr (Process::slot_layout == SlotLayout::neighbor)
                    {
                        neighbors = microstate.geometry().neighbors(source);
                        return slot_location<Process>(source, local_slot, *neighbors);
                    }
                    else
                        return slot_location<Process>(source, local_slot);
                }();
                const bool rejected{ kmc::is_rejected(process, location, microstate) };
                record.emplace(location, id, rejected, class_key);
            });
            return std::move(*record);
        }

        // Processes may change primary state only at the resolved endpoints.
        void execute(SlotId slot, std::span<lattice::Neighborhood const> sites,
            auto& microstate) const
        {
            visit(slot, [&](auto const& process, SlotId, ProcessId) {
                process.execute(sites, microstate);
            });
        }

        std::string name(ProcessId id) const
        {
            std::string result;
            for_each([&](auto const& process, SlotId, ProcessId current) {
                if (id == current)
                    result = std::string_view{ std::remove_cvref_t<decltype(process)>::name };
            });
            return result;
        }

        std::string settings() const
        {
            std::string result;
            for_each([&](auto const& process, SlotId, ProcessId) {
                result += std::format("[{}]\n{}\n\n", std::remove_cvref_t<decltype(process)>::name, process.settings());
            });
            return result;
        }

    private:
        static constexpr auto offsets_ = [] {
            std::array<SlotId, sizeof...(Processes_) + 1> offsets{};
            std::size_t index{};
            ((offsets[index + 1] = offsets[index] + Processes_::slot_count, ++index), ...);
            return offsets;
        }();

        std::tuple<Processes_...> processes_{};
    };
}
