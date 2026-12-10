#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include "electrochemical_interface.h"
#include <array>
#include <algorithm>
#include <stdexcept>
#include <optional>

namespace studies::dealloying::kinetics
{
    class LinearBondBreaking : public ElectrochemicalInterface
    {
    public:
        using MicrostateType = microstate::Atomic<>;
        using SlotKey = std::uint8_t;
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

        // This law depends only on process category and source occupation.
        // Destination-dependent derived laws must hide this optimization.
        Descriptor classify_source(auto const& process, MicrostateType::Site const& source) const
        {
            return { process.category, source.element(), source.coordination() };
        }

        Descriptor classify(Event type, kmc::event::Location const& location, MicrostateType const& crystal) const
        {
            auto const source{ crystal.site(location.source()) };
            return { type, source.element(), source.coordination() };
        }
        Descriptor classify(auto const& process, kmc::event::Location const& location,
            MicrostateType const& crystal) const
        {
            return classify(process.category, location, crystal);
        }
        kmc::RateClassKey key(Descriptor const& desc) const { return static_key(desc); }
        std::size_t number_keys() const noexcept;
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;
        kmc::Rate rate(Descriptor const&) const;
        static kmc::RateClassKey static_key(Descriptor const& desc)
        {
            constexpr auto element_count{ std::size(LinearBondBreaking::elements) };
            constexpr auto coordinations{ coordination_count };

            std::size_t event_index{};
            switch (desc.event)
            {
                case Event::diffusion: event_index = 0; break;
                case Event::dissolution: event_index = 1; break;
                case Event::deposition: event_index = 2; break;
                default: throw std::logic_error{ "Invalid kinetic event type." };
            }

            auto const element{ std::ranges::find(LinearBondBreaking::elements, desc.element) };
            if (element == LinearBondBreaking::elements.end() or desc.coordination >= coordinations)
                throw std::out_of_range{ "Descriptor lies outside static kinetic classes." };

            return static_cast<kmc::RateClassKey>(
                1 + (event_index * element_count + (element - LinearBondBreaking::elements.begin())) *
                    coordinations + desc.coordination);
        }
        Descriptor descriptor(kmc::RateClassKey key) const;

    protected:
        Energy lattice_energy_barrier(Descriptor const&) const;
        Ratio modulation_ratio(Descriptor const&) const;

    private:
        static constexpr std::size_t key_count{
            1 + 3 * coordination_count * elements.size()
        };
        static_assert(key_count - 1 <= std::numeric_limits<SlotKey>::max());
        std::optional<Modulation> modulation_{};
        BondParameters bond_parameters_{};
    };
}
