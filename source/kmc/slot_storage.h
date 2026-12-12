#pragma once
#include "model.h"

#include <array>
#include <cassert>
#include <bit>
#include <cstddef>
#include <limits>
#include <tuple>
#include <type_traits>
#include <vector>

namespace kmc
{
    template <class Key_, std::size_t slots>
    struct IndependentSlots
    {
        static constexpr auto slot_count{ slots };
        std::array<Key_, slot_count> keys{};

        Key_ key(SlotId slot) const noexcept { return keys[slot]; }
        void set(SlotId slot, Key_ key) noexcept { keys[slot] = key; }

        Rate rate(std::vector<KineticClass> const& classes) const
        {
            Rate total{};
            for (auto key : keys)
                if (key != Key_{})
                    total += classes[key].rate;
            return total;
        }
    };

    // All eligible slots share one class. The mask identifies those slots.
    // Build a fresh record when reclassifying a process.
    template <class Key_, std::size_t slots>
    struct SharedSlots
    {
        static constexpr auto slot_count{ slots };
        static constexpr auto bits{ static_cast<std::size_t>(std::numeric_limits<Key_>::digits) };
        static constexpr auto words{ (slot_count + bits - 1) / bits };

        Key_ class_key{};
        std::array<Key_, words> masks{};

        Key_ key(SlotId slot) const noexcept
        {
            return (masks[slot / bits] & bit(slot)) != 0 ? class_key : Key_{};
        }

        void set(SlotId slot, Key_ key) noexcept
        {
            if (key == Key_{})
                return;

            assert(class_key == Key_{} or class_key == key);
            class_key = key;
            masks[slot / bits] |= bit(slot);
        }

        Rate rate(std::vector<KineticClass> const& classes) const
        {
            if (class_key == Key_{})
                return {};

            std::size_t count{};
            for (auto mask : masks)
                count += static_cast<std::size_t>(std::popcount(mask));

            return classes[class_key].rate * count;
        }

    private:
        static constexpr Key_ bit(SlotId slot) noexcept
        {
            return static_cast<Key_>(Key_{ 1 } << (slot % bits));
        }
    };

    template <class Model_, class Processes_ = typename Model_::Processes>
    class SlotStorage;

    // One vector of typed site records per process, plus optional cached site rates.
    template <class Model_, class... ProcessesPack_>
    class SlotStorage<Model_, Processes<ProcessesPack_...>>
    {
        using Key = typename Model_::Kinetics::SlotKey;

        template <class Process_>
        using Independent = IndependentSlots<Key, Process_::slot_count>;

        template <class Process_>
        using Shared = SharedSlots<Key, Process_::slot_count>;

        template <class Process_>
        using Record = std::conditional_t<
            Model_::Kinetics::classification == Classification::source and
                (sizeof(Shared<Process_>) < sizeof(Independent<Process_>)),
            Shared<Process_>, Independent<Process_>>;

        template <class Process_>
        struct ProcessStorage
        {
            std::vector<Record<Process_>> sites;
        };

    public:
        static constexpr std::size_t bytes_per_site{ (sizeof(Record<ProcessesPack_>) + ... + std::size_t{}) };
        static constexpr bool caches_site_rates{ Model_::cache_site_rates };
        static constexpr std::size_t site_rate_cache_bytes_per_site{ caches_site_rates ? sizeof(Rate) : 0 };

        void resize(std::size_t site_count)
        {
            std::apply([&](auto&... storage) { (storage.sites.resize(site_count), ...); }, processes_);
            if constexpr (caches_site_rates)
                site_rates_.resize(site_count);
        }

        std::size_t dynamic_memory_bytes() const noexcept
        {
            return site_rates_.capacity() * sizeof(Rate) +
                std::apply([](auto const&... storage) {
                    return ((storage.sites.capacity() *
                        sizeof(typename std::remove_cvref_t<decltype(storage.sites)>::value_type)) +
                        ... + std::size_t{});
                }, processes_);
        }

        template <class Process_>
        auto& get(this auto& self, lattice::Index index) noexcept
        {
            return std::get<ProcessStorage<Process_>>(self.processes_).sites[index];
        }

        Rate rate(lattice::Index index, std::vector<KineticClass> const& classes) const
        {
            if constexpr (caches_site_rates)
                return site_rates_[index];
            else
                return calculate_rate(index, classes);
        }

        // Call after updating all process records at a site.
        Rate refresh_rate(lattice::Index index, std::vector<KineticClass> const& classes)
        {
            const auto rate{ calculate_rate(index, classes) };
            if constexpr (caches_site_rates)
                site_rates_[index] = rate;
            return rate;
        }

        // Decode the global logical slot in process order, not physical offsets.
        RateClassKey key(lattice::Index index, SlotId slot) const noexcept
        {
            RateClassKey result{};
            auto read = [&](auto const& storage) {
                using SiteRecord = typename std::remove_cvref_t<decltype(storage.sites)>::value_type;
                if (slot < SiteRecord::slot_count)
                {
                    result = storage.sites[index].key(slot);
                    return true;
                }
                slot -= SiteRecord::slot_count;
                return false;
            };
            [[maybe_unused]] const bool found{ std::apply(
                [&](auto const&... storage) { return (read(storage) or ...); }, processes_) };
            assert(found);
            return result;
        }

    private:
        Rate calculate_rate(lattice::Index index, std::vector<KineticClass> const& classes) const
        {
            Rate total{};
            std::apply([&](auto const&... storage) {
                ((total += storage.sites[index].rate(classes)), ...);
            }, processes_);
            return total;
        }

        std::tuple<ProcessStorage<ProcessesPack_>...> processes_;
        Rates site_rates_;
    };
}
