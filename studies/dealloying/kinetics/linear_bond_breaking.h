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

namespace study::dealloying::kinetics
{
    class LinearBondBreaking : public ElectrochemicalInterface
    {
    public:
        using ElectrochemicalInterface::set;

        using Microstate = microstate::Elements<>;
        using SlotKey = std::uint8_t;
        static constexpr auto classification{ kmc::Classification::source };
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

        auto& set(this auto& self, Modulation const& modulation)
        {
            self.modulation_ = modulation;
            return self;
        }

        auto bond_parameters() const { return bond_parameters_; }

        Descriptor classify(Event type, Microstate::Site const& source) const
        {
            return { type, source.element(), source.coordination() };
        }

        Descriptor classify(auto const& process, Microstate::Site const& source) const
        {
            return classify(process.category, source);
        }
        kmc::RateClassKey key(Descriptor const& desc) const { return static_key(desc); }
        static constexpr std::size_t number_keys() noexcept { return key_count; }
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
        Parameters bond_parameters_{};
    };

    namespace rate_law
    {
        inline constexpr LinearBondBreaking::Parameters ideal_alloy{ .bond_energy = 0.15_eV };
    }
}
