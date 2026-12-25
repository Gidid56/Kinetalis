#pragma once
#include "electrochemical_interface.h"
#include "coordination.h"

namespace study::dealloying::kinetics
{
    class LinearBondBreaking : public ElectrochemicalInterface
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

        struct Parameters { Energy bond_energy{}; };

        LinearBondBreaking();

        auto& set(this auto& self, Parameters parameters)
        {
            return self.set_bond_energy(parameters.bond_energy);
        }

        auto& set_bond_energy(this auto& self, Energy energy)
        {
            energy.validate();
            self.bond_parameters_.bond_energy = energy;
            return self;
        }

        auto bond_parameters() const { return bond_parameters_; }
        auto const& modulation() const noexcept { return modulation_; }
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;
        kmc::Rate rate(Descriptor const&) const;

    protected:
        Energy lattice_energy_barrier(Descriptor const&) const;

    private:
        Parameters bond_parameters_{};
        std::optional<coordination::Modulation> modulation_{};
    };
}
