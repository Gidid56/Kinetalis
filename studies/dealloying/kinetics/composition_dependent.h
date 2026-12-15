#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "electrochemical_interface.h"
#include <map>

namespace study::dealloying::kinetics
{
    class CompositionDependent : public ElectrochemicalInterface
    {
    public:
        using Environment = microstate::element::ElementCoordination<chemistry::Element::Ag, chemistry::Element::Au>;
        using Microstate = microstate::Elements<Environment>;
        static constexpr auto elements{ Environment::species };

        struct Descriptor
        {
            Event event{};
            chemistry::Element element{};
            Coordination coordination{};
            std::array<Coordination, elements.size()> element_neighbors{};
            auto operator<=>(Descriptor const&) const = default;
        };

        CompositionDependent();
        Descriptor classify(Event, kmc::event::Location const&, Microstate const&) const;
        Descriptor classify(auto const& process, kmc::event::Location const& location,
            Microstate const& crystal) const
        {
            return classify(process.category, location, crystal);
        }
        kmc::RateClassKey key(Descriptor const&);
        std::size_t number_keys() const noexcept { return descriptors_.size(); }
        Descriptor const& descriptor(kmc::RateClassKey key) const { return descriptors_.at(key); }
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;
        kmc::Rate rate(Descriptor const&) const;

    private:
        Energy lattice_energy_barrier(Descriptor const&) const;
        std::map<Descriptor, kmc::RateClassKey> keys_;
        std::vector<Descriptor> descriptors_{ Descriptor{} };
    };

    namespace rate_law
    {
        ElectrochemicalInterface::Parameters composition_dependent_tst();
    }

    constexpr std::uint16_t bond_pair(chemistry::Element first, chemistry::Element second)
    {
        static_assert(std::is_same_v<std::underlying_type_t<chemistry::Element>, std::uint8_t>);
        if (first > second) std::swap(first, second);
        return (static_cast<std::uint16_t>(std::to_underlying(first)) << 8) |
               static_cast<std::uint16_t>(std::to_underlying(second));
    }
}
