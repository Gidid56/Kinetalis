#pragma once
#include <span>
#include <string>
#include "electrochemical_interface.h"
#include "coordination.h"
namespace study::dealloying::kinetics
{
    class PowerLawBondEnergy : public ElectrochemicalInterface
    {
    public:
        using ElectrochemicalInterface::set;
        using Microstate = microstate::Elements<>;
        using Descriptor = coordination::Descriptor;
        using SlotKey = std::uint8_t;
        static constexpr auto classification{ kmc::Classification::source };
        static constexpr auto elements{ coordination::elements };
        static constexpr auto coordination_count{ coordination::coordination_count };

        auto& set(this auto& self, coordination::Modulation const& modulation)
        {
            self.modulation_ = modulation;
            return self;
        }

        Descriptor classify(Event event, Microstate::Site const& source) const
        {
            return coordination::classify(event, source);
        }

        Descriptor classify(auto const& process, Microstate::Site const& source) const
        {
            return coordination::classify(process.category, source);
        }

        kmc::RateClassKey key(Descriptor const& desc) const { return coordination::key(desc); }
        static kmc::RateClassKey static_key(Descriptor const& desc) { return coordination::key(desc); }
        static constexpr std::size_t number_keys() noexcept { return coordination::key_count; }
        Descriptor descriptor(kmc::RateClassKey key) const { return coordination::descriptor(key); }

        static constexpr double diffusion_transition_state_coordination{ 2.0 };

        PowerLawBondEnergy();
        Energy lattice_energy_barrier(Descriptor const&) const;
        kmc::Rate rate(Descriptor const&) const;
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;
    private:
        std::optional<coordination::Modulation> modulation_{};
    };

}

namespace study::dealloying::kinetics::power_law_binding
{
    // Positive binding energy C_M n^a; shared by both diffusion-saddle models.
    Energy energy(chemistry::Element, double coordination);
    Energy barrier(chemistry::Element, double initial, double saddle);
    std::string settings(std::span<const chemistry::Element>);
}
