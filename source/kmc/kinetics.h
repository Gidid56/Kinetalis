#pragma once
#include "types.h"
#include "event.h"

#include <cmath>
#include <cassert>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace kmc
{
    // The information needed to classify an eligible event.
    enum class Classification { source, location };

    // Rates and process identities are cached by kinetics; populations are not.
    struct KineticClass
    {
        Rate rate{};
        ProcessId process{};

        bool is_initialized() const noexcept { return process != ProcessId{}; }
        bool operator==(KineticClass const&) const = default;
    };

    // Concrete models define descriptors, key mappings and physical rate laws.
    class Kinetics
    {
    public:
        // Storage width of per-site event slots; public class keys remain full-width.
        using SlotKey = RateClassKey;
        static constexpr auto classification{ Classification::location };

        static constexpr Temperature standard_temperature{ 25_degC };

        auto& set_temperature(this auto& self, Temperature temperature)
        {
            temperature.validate<physics::Domain::positive>();
            self.temperature_ = temperature;
            return self;
        }

        auto temperature() const { return temperature_; }
        static constexpr std::size_t invalidation_hops{ 1 };

        // Models with derived rate parameters may override this before class refresh.
        void refresh_rates() noexcept { }

        auto const& kinetic_classes() const noexcept { return kinetic_classes_; }
        void resize_classes(std::size_t count) { kinetic_classes_.resize(count); }

        template <class Calculate_>
        RateClassKey register_class(RateClassKey key, ProcessId process, Calculate_&& calculate)
        {
            if (process == ProcessId{})
                throw std::logic_error{ "Process ID zero is reserved." };
            if (key == RateClassKey{})
                throw std::logic_error{ "Active event maps to reserved key zero." };
            if (key >= kinetic_classes_.size())
                kinetic_classes_.resize(static_cast<std::size_t>(key) + 1);

            auto& entry{ kinetic_classes_[key] };
            if (not entry.is_initialized())
            {
                entry.rate = checked_rate(calculate());
                entry.process = process;
            }
            else if (entry.process != process)
                throw std::logic_error{ "Kinetic class key belongs to another process." };
            return key;
        }

        template <class Calculate_>
        void refresh_classes(Calculate_&& calculate)
        {
            for (std::size_t key{ 1 }; key < kinetic_classes_.size(); ++key)
                if (kinetic_classes_[key].is_initialized())
                    kinetic_classes_[key].rate = checked_rate(calculate(static_cast<RateClassKey>(key)));
        }

    protected:
        Temperature temperature_{ standard_temperature };

    private:
        template <class, simulation::Policy> friend class Simulation;

        // A fixed catalogue has already been sized and its key width checked.
        // Rates remain lazily initialized and are validated on first use.
        template <class Calculate_>
        RateClassKey register_fixed_class(RateClassKey key, ProcessId process, Calculate_&& calculate)
        {
            assert(key != RateClassKey{} and key < kinetic_classes_.size());
            assert(process != ProcessId{});
            auto& entry{ kinetic_classes_[key] };
            if (not entry.is_initialized())
            {
                entry.rate = checked_rate(calculate());
                entry.process = process;
            }
            else
                assert(entry.process == process);
            return key;
        }

        static Rate checked_rate(Rate rate)
        {
            rate.validate();

            return rate;
        }

        std::vector<KineticClass> kinetic_classes_{ KineticClass{} };
    };
}
