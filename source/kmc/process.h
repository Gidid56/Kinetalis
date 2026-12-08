#pragma once
#include "event.h"
#include "configuration/concepts.h"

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
    template <class T, class C>
    concept Process = requires(T const& process, C& configuration, C const& state,
        lattice::Index source, event::Location const& location)
    {
        { T::cluster_size } -> std::convertible_to<std::size_t>;
        { T::slot_count } -> std::convertible_to<std::size_t>;
        { process.is_candidate(state.site(source)) } -> std::convertible_to<bool>;
        { process.execute(location, configuration) } -> std::same_as<void>;
        { process.settings() } -> std::convertible_to<std::string>;
    } and (T::slot_count > 0) and
        (T::cluster_size > 0 and T::cluster_size <= event::Location::capacity) and
        (T::cluster_size == 1 or requires(T const& process, C const& configuration,
            lattice::Index source, SlotId slot)
        {
            { process.location(configuration.site(source), slot, configuration) } -> std::same_as<event::Location>;
        });

    bool has_slot(auto const& process, auto const& source, SlotId slot)
    {
        if constexpr (requires { process.has_slot(source, slot); })
            return process.has_slot(source, slot);
        else
            return true;
    }

    event::Location make_location_from_site(auto const& process, auto const& source, lattice::Index index, SlotId slot,
        auto const& configuration)
    {
        if constexpr (requires { process.location(source, slot, configuration); })
            return process.location(source, slot, configuration);
        else
            return event::Location{ index };
    }

    event::Location make_location(auto const& process, lattice::Index source, SlotId slot,
        auto const& configuration)
    {
        return make_location_from_site(process, configuration.site(source), source, slot, configuration);
    }

    // The source predicate has already been checked once per process and site.
    bool is_location_candidate(auto const& process, event::Location const& location,
        auto const& configuration)
    {
        if constexpr (requires { process.is_candidate(location, configuration); })
            return process.is_candidate(location, configuration);
        else
            return true;
    }

    bool is_rejected(auto const& process, event::Location const& location,
        auto const& configuration)
    {
        if constexpr (requires { process.is_rejected(location, configuration); })
            return process.is_rejected(location, configuration);
        else
            return false;
    }

    template <class... Ts>
    class Processes
    {
    public:
        static constexpr std::size_t slot_count{ (Ts::slot_count + ... + std::size_t{}) };

        template <class C>
        static constexpr bool compatible{ (Process<Ts, C> and ...) };

        // Process IDs are one-based tuple indices, independent of the slot layout.
        static constexpr auto categories()
            requires requires { std::array{ Ts::category... }; }
        {
            return std::array{ Ts::category... };
        }

        template <class T>
        auto& get(this auto& self) noexcept
        {
            return std::get<T>(self.processes_);
        }

        bool is_candidate(auto const& site) const
        {
            return std::apply(
                [&](auto const&... processes) { return (processes.is_candidate(site) or ...); },
                processes_);
        }

        template <class Function>
        void for_each(Function&& function) const
        {
            std::size_t offset{};
            ProcessId id{};
            std::apply(
                [&](auto const&... processes) {
                    ((std::invoke(function, processes, std::exchange(offset,
                        offset + std::remove_cvref_t<decltype(processes)>::slot_count), ++id)), ...);
                },
                processes_);
        }

        template <class Function>
        void visit(SlotId slot, Function&& function) const
        {
            std::size_t offset{};
            ProcessId id{};
            const bool found{ std::apply(
                [&](auto const&... processes) {
                    return (([&] {
                        constexpr auto count{ std::remove_cvref_t<decltype(processes)>::slot_count };
                        const auto first{ std::exchange(offset, offset + count) };
                        ++id;
                        if (slot < first or slot - first >= count)
                            return false;

                        std::invoke(function, processes, slot - first, id);
                        return true;
                    }()) or ...);
                },
                processes_) };

            if (not found)
                throw std::out_of_range{ "Event slot outside process layout." };
        }

        event::Record make_record(SlotId slot, lattice::Index source,
            auto const& configuration, RateClassKey class_key) const
        {
            std::optional<event::Record> record;
            visit(slot, [&](auto const& process, SlotId local_slot, ProcessId id) {
                assert(kmc::has_slot(process, configuration.site(source), local_slot));
                auto location{ kmc::make_location(process, source, local_slot, configuration) };
                assert(location.size() == std::remove_cvref_t<decltype(process)>::cluster_size);
                const bool rejected{ kmc::is_rejected(process, location, configuration) };
                record.emplace(std::move(location), id, rejected, class_key);
            });
            return std::move(*record);
        }

        // Processes may change primary state only at sites in the location.
        void execute(SlotId slot, event::Location const& location, auto& configuration) const
        {
            visit(slot, [&](auto const& process, SlotId, ProcessId) {
                assert(location.size() == std::remove_cvref_t<decltype(process)>::cluster_size);
                process.execute(location, configuration);
            });
        }

        std::string name(ProcessId id) const
        {
            std::string result;
            for_each([&](auto const& process, SlotId, ProcessId current) {
                if (id == current)
                    result = process_name(process, id);
            });
            return result;
        }

        std::string settings() const
        {
            std::string result;
            for_each([&](auto const& process, SlotId, ProcessId id) {
                result += std::format("[{}]\n{}\n\n", process_name(process, id), process.settings());
            });
            return result;
        }

    private:
        static std::string process_name(auto const& process, ProcessId id)
        {
            using P = std::remove_cvref_t<decltype(process)>;
            if constexpr (requires { std::string_view{ P::name }; })
                return std::string{ P::name };
            else
                return std::format("process_{}", id);
        }

        std::tuple<Ts...> processes_{};
    };
}
