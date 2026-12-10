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
    template <class Key, std::size_t N>
    struct IndependentSlots
    {
        static constexpr auto slot_count{ N };
        std::array<Key, N> keys{};

        Key key(SlotId slot) const noexcept { return keys[slot]; }
        void set(SlotId slot, Key key) noexcept { keys[slot] = key; }

        Rate rate(std::vector<KineticClass> const& classes) const
        {
            Rate total{};
            for (auto key : keys)
                if (key != Key{})
                    total += classes[key].rate;
            return total;
        }
    };

    // All eligible slots share one class. The mask identifies those slots.
    // Build a fresh record when reclassifying a process.
    template <class Key, std::size_t N>
    struct SharedSlots
    {
        static constexpr auto slot_count{ N };
        static constexpr auto bits{ static_cast<std::size_t>(std::numeric_limits<Key>::digits) };
        static constexpr auto words{ (N + bits - 1) / bits };

        Key class_key{};
        std::array<Key, words> masks{};

        Key key(SlotId slot) const noexcept
        {
            return (masks[slot / bits] & bit(slot)) != 0 ? class_key : Key{};
        }

        void set(SlotId slot, Key key) noexcept
        {
            if (key == Key{})
                return;

            assert(class_key == Key{} or class_key == key);
            class_key = key;
            masks[slot / bits] |= bit(slot);
        }

        Rate rate(std::vector<KineticClass> const& classes) const
        {
            if (class_key == Key{})
                return {};

            std::size_t count{};
            for (auto mask : masks)
                count += static_cast<std::size_t>(std::popcount(mask));

            return classes[class_key].rate * count;
        }

    private:
        static constexpr Key bit(SlotId slot) noexcept
        {
            return static_cast<Key>(Key{ 1 } << (slot % bits));
        }
    };

    template <class ModelT, class ProcessesT = typename ModelT::ProcessesType>
    class SlotStorage;

    // One vector of typed site records per process, plus optional cached site rates.
    template <class ModelT, class... Ps>
    class SlotStorage<ModelT, Processes<Ps...>>
    {
        using Key = typename ModelT::KineticsType::SlotKey;

        template <class P>
        using Independent = IndependentSlots<Key, P::slot_count>;

        template <class P>
        using Shared = SharedSlots<Key, P::slot_count>;

        template <class P>
        using Record = std::conditional_t<
            ModelT::KineticsType::classification == Classification::source and
                (sizeof(Shared<P>) < sizeof(Independent<P>)),
            Shared<P>, Independent<P>>;

        template <class P>
        struct ProcessStorage
        {
            std::vector<Record<P>> sites;
        };

    public:
        static constexpr std::size_t bytes_per_site{ (sizeof(Record<Ps>) + ... + std::size_t{}) };
        static constexpr bool caches_site_rates{ ModelT::cache_site_rates };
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

        template <class P>
        auto& get(this auto& self, lattice::Index index) noexcept
        {
            return std::get<ProcessStorage<P>>(self.processes_).sites[index];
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

        std::tuple<ProcessStorage<Ps>...> processes_;
        Rates site_rates_;
    };
}
