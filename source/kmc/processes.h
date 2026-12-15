#pragma once
#include "event.h"
#include "transition_format.h"
#include "lattice/geometry.h"
#include "microstate/concepts.h"
#include <magic_enum/magic_enum.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <format>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace kmc
{
    template <class Process_>
    constexpr std::string_view process_name()
    {
        if constexpr (requires { std::string_view{ Process_::name }; })
            return std::string_view{ Process_::name };
        else if constexpr (requires { requires std::is_enum_v<decltype(Process_::category)>; })
        {
            const auto name{ magic_enum::enum_name(Process_::category) };
            if (not name.empty())
                return name;
        }
        return "process";
    }

    template <class Process_, class Microstate_>
    concept IsProcess = requires(Process_ const& process, Microstate_& microstate, Microstate_ const& state,
        lattice::Index source, std::span<lattice::Neighborhood const> sites)
    {
        { Process_::slot_count } -> std::convertible_to<std::size_t>;
        { Process_::slot_layout } -> std::convertible_to<SlotLayout>;
        { process.is_candidate(state.site(source)) } -> std::convertible_to<bool>;
        { process.execute(sites, microstate) } -> std::same_as<void>;
    } and (Process_::slot_count > 0) and
        (Process_::slot_layout == SlotLayout::site or
            (Process_::slot_layout == SlotLayout::neighbor and
                requires(Microstate_ const& state, lattice::Index index) {
                    { state.site(index).max_neighbors() } -> std::convertible_to<std::size_t>;
                    { state.geometry().neighbors(index) } -> std::same_as<lattice::Neighborhood>;
                }));

    // Slots are source-local or ordered by the source's immutable neighbor stencil.
    template <class Process_>
    requires (Process_::slot_layout == SlotLayout::site)
    event::Location slot_location(lattice::Index source, SlotId)
    {
        return event::Location{ source };
    }

    template <class Process_>
    event::Location slot_location(lattice::Neighborhood const& source, SlotId slot)
    {
        if constexpr (Process_::slot_layout == SlotLayout::neighbor)
        {
            assert(slot < source.size());
            return event::Location{ source.index(), source[slot] };
        }
        else
            return slot_location<Process_>(source.index(), slot);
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

    // The selected process has already been dispatched; retain its type for execution.
    template <class Process_>
    event::Record make_record(Process_ const& process, SlotId local_slot, ProcessId id,
        lattice::Neighborhood const& source, auto const& microstate, RateClassKey class_key)
    {
        assert(is_slot_candidate(process, microstate.site(source.index()), local_slot));
        const auto location{ slot_location<Process_>(source, local_slot) };
        return event::Record{ location, id, is_rejected(process, location, microstate), class_key };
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

        std::string name(ProcessId id) const
        {
            std::string result;
            for_each([&](auto const& process, SlotId, ProcessId current) {
                if (id == current)
                    result = process_name<std::remove_cvref_t<decltype(process)>>();
            });
            return result;
        }

        std::string settings(auto const& state) const
        {
            std::string result;
            for_each([&](auto const& process, SlotId, ProcessId) {
                result += std::format("[{}]\n", process_name<std::remove_cvref_t<decltype(process)>>());
                if constexpr (requires { transition::format(process, state); })
                    result += transition::format(process, state) + '\n';
                if constexpr (requires { { process.settings() } -> std::convertible_to<std::string>; })
                {
                    std::string parameters = process.settings();
                    if (not parameters.empty())
                        result += parameters + '\n';
                }
                result += '\n';
            });
            return result;
        }

        std::string settings() const { return settings(nullptr); }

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
