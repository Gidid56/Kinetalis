#pragma once
#include <cstddef>
#include <span>
#include <string>
#include "electrochemical_interface.h"
#include <array>
#include <optional>

namespace studies::dealloying::kinetics
{
    class LinearBondBreaking : public ElectrochemicalInterface
    {
    public:
        using ConfigurationType = configuration::Atomic<>;
        static constexpr std::array elements{ chemistry::Element::Ag, chemistry::Element::Au };
        static constexpr std::size_t coordination_count{ 12 };

        struct Descriptor
        {
            Event event{};
            chemistry::Element element{};
            Coordination coordination{};
            auto operator<=>(Descriptor const&) const = default;
        };

        struct Modulation { Descriptor descriptor; Ratio ratio{ 1.0 }; };
        struct BondParameters { Energy bond_energy{ 0.15_eV }; };

        auto& set_bond_energy(this auto& self, Energy bond_energy)
        {
            bond_energy.validate();
            self.bond_parameters_.bond_energy = bond_energy;
            return self;
        }

        auto& set_modulation(this auto& self, Modulation const& modulation)
        {
            self.modulation_ = modulation;
            return self;
        }

        auto bond_parameters() const { return bond_parameters_; }

        Descriptor classify(Event, kmc::event::Location const&, ConfigurationType const&) const;
        Descriptor classify(auto const& process, kmc::event::Location const& location,
            ConfigurationType const& crystal) const
        {
            return classify(process.category, location, crystal);
        }
        kmc::RateClassKey key(Descriptor const& desc) const { return static_key(desc); }
        std::size_t number_keys() const noexcept;
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;
        kmc::Rate rate(Descriptor const&) const;
        static kmc::RateClassKey static_key(Descriptor const&);
        Descriptor descriptor(kmc::RateClassKey key) const;

    protected:
        Energy lattice_energy_barrier(Descriptor const&) const;
        Ratio modulation_ratio(Descriptor const&) const;

    private:
        static constexpr std::size_t key_count{
            1 + 3 * coordination_count * elements.size()
        };
        std::optional<Modulation> modulation_{};
        BondParameters bond_parameters_{};
    };
}
