#pragma once
#include "model.h"
#include "simulation/types.h"

#include <array>
#include <cassert>
#include <bit>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <vector>

namespace kmc
{
    struct SlotSelection
    {
        SlotId slot{};
        RateClassKey key{};
    };

    template <class Key_, std::size_t slots>
    class IndependentSlots
    {
    public:
        static constexpr auto slot_count{ slots };
        static constexpr bool shares_class{ false };
        bool operator==(IndependentSlots const&) const noexcept = default;
        Key_ key(SlotId slot) const noexcept { return keys_[slot]; }
        void set(SlotId slot, Key_ key) noexcept { keys_[slot] = key; }
        void clear(SlotId slot) noexcept { keys_[slot] = {}; }

        // Report signed population changes, not physical slot changes.
        void population_changes(IndependentSlots const& next, auto&& change) const
        {
            for (SlotId slot{}; slot < slot_count; ++slot)
            {
                const auto old_key{ keys_[slot] }, new_key{ next.keys_[slot] };
                if (old_key == new_key)
                    continue;
                if (old_key != Key_{})
                    change(old_key, std::ptrdiff_t{ -1 });
                if (new_key != Key_{})
                    change(new_key, std::ptrdiff_t{ 1 });
            }
        }

        Rate rate(std::vector<KineticClass> const& classes) const
        {
            Rate total{};
            for (auto key : keys_)
                if (key != Key_{})
                    total += classes[key].rate;
            return total;
        }

        // Scan positive intervals in logical slot order, preserving subtraction
        // order and the last positive interval for rounding at the endpoint.
        bool select(Rate& residual, std::vector<KineticClass> const& classes,
            SlotId offset, SlotSelection& last) const
        {
            for (SlotId slot{}; slot < slot_count; ++slot)
            {
                const auto key{ keys_[slot] };
                if (key == Key_{})
                    continue;
                const auto rate{ classes[key].rate };
                if (rate <= Rate{})
                    continue;
                last = { offset + slot, key };
                if (residual < rate)
                    return true;
                residual = (residual - rate).template as<Rate>();
            }
            return false;
        }

    private:
        std::array<Key_, slot_count> keys_{};
    };

    // All eligible slots share one class. The mask identifies those slots.
    // Rebuild if the shared class may change; individual bits can be updated
    // when the source class is unchanged.
    template <class Key_, std::size_t slots>
    class SharedSlots
    {
    public:
        static constexpr auto slot_count{ slots };
        static constexpr bool shares_class{ true };
        bool operator==(SharedSlots const&) const noexcept = default;
        static constexpr auto bits{ static_cast<std::size_t>(std::numeric_limits<Key_>::digits) };
        static constexpr auto words{ (slot_count + bits - 1) / bits };

        Key_ key(SlotId slot) const noexcept
        {
            return (masks_[slot / bits] & bit(slot)) != 0 ? class_key_ : Key_{};
        }

        void set(SlotId slot, Key_ key) noexcept
        {
            if (key == Key_{})
                return;

            assert(class_key_ == Key_{} or class_key_ == key);
            class_key_ = key;
            masks_[slot / bits] |= bit(slot);
        }

        void clear(SlotId slot) noexcept
        {
            masks_[slot / bits] &= static_cast<Key_>(~bit(slot));
            for (auto mask : masks_)
                if (mask != Key_{})
                    return;
            class_key_ = {};
        }

        void population_changes(SharedSlots const& next, auto&& change) const
        {
            if (class_key_ == next.class_key_)
            {
                if (masks_ == next.masks_)
                    return;
                const auto delta{static_cast<std::ptrdiff_t>(next.population()) -
                    static_cast<std::ptrdiff_t>(population())};
                if (delta != 0)
                    change(class_key_, delta);
            }
            else
            {
                if (class_key_ != Key_{})
                    change(class_key_, -static_cast<std::ptrdiff_t>(population()));
                if (next.class_key_ != Key_{})
                    change(next.class_key_, static_cast<std::ptrdiff_t>(next.population()));
            }
        }

        Rate rate(std::vector<KineticClass> const& classes) const
        {
            if (class_key_ == Key_{})
                return {};
            return classes[class_key_].rate * population();
        }

        bool select(Rate& residual, std::vector<KineticClass> const& classes,
            SlotId offset, SlotSelection& last) const
        {
            if (class_key_ == Key_{})
                return false;
            const auto rate{ classes[class_key_].rate };
            if (rate <= Rate{})
                return false;

            // Visit only set bits, in the same order as the logical slot scan.
            for (auto mask : masks_)
            {
                while (mask != Key_{})
                {
                    last = { offset + static_cast<SlotId>(std::countr_zero(mask)), class_key_ };
                    if (residual < rate)
                        return true;
                    residual = (residual - rate).template as<Rate>();
                    mask &= static_cast<Key_>(mask - 1);
                }
                offset += bits;
            }
            return false;
        }

    private:
        Key_ class_key_{};
        std::array<Key_, words> masks_{};

        std::size_t population() const noexcept
        {
            std::size_t count{};
            for (auto mask : masks_)
                count += static_cast<std::size_t>(std::popcount(mask));
            return count;
        }

        static constexpr Key_ bit(SlotId slot) noexcept
        {
            return static_cast<Key_>(Key_{ 1 } << (slot % bits));
        }
    };

    template <class Model_, simulation::Policy policy_ = simulation::Policy::performance,
        class Processes_ = typename Model_::Processes>
    class SlotStorage;

    // One vector of typed site records per process, plus optional cached site rates.
    template <class Model_, simulation::Policy policy_, class... ProcessesPack_>
    class SlotStorage<Model_, policy_, Processes<ProcessesPack_...>>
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
        static constexpr bool caches_site_rates{ policy_ == simulation::Policy::performance };
        static constexpr std::size_t site_rate_cache_bytes_per_site{ caches_site_rates ? sizeof(Rate) : 0 };

        void resize(std::size_t site_count)
        {
            std::apply([&](auto&... storage) { (storage.sites.resize(site_count), ...); }, processes_);
            if constexpr (caches_site_rates)
                site_rates_.resize(site_count);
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
            cache_rate(index, rate);
            return rate;
        }

        void cache_rate(lattice::Index index, Rate rate)
        {
            if constexpr (caches_site_rates)
                site_rates_[index] = rate;
        }

        SlotSelection select(lattice::Index index, Rate residual,
            std::vector<KineticClass> const& classes) const
        {
            SlotSelection last{};
            SlotId offset{};
            auto scan = [&](auto const& record) {
                if (record.select(residual, classes, offset, last))
                    return true;
                offset += std::remove_cvref_t<decltype(record)>::slot_count;
                return false;
            };

            std::apply([&](auto const&... storage) {
                return (scan(storage.sites[index]) or ...);
            }, processes_);

            if (last.key == RateClassKey{})
                throw std::logic_error{"Selected site contains no positive event rates."};
            return last;
        }

        // Decode the global logical slot in process order, not physical offsets.
        RateClassKey key(lattice::Index index, SlotId slot) const noexcept
        {
            RateClassKey result{};
            Processes<ProcessesPack_...>::visit_slot(slot, [&](auto process, SlotId local, ProcessId) {
                result = std::get<decltype(process)::value>(processes_).sites[index].key(local);
            });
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
