#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include "electrochemical_interface.h"
#include <array>
#include <optional>

namespace study::dealloying::kinetics
{
    // Shared source-coordination descriptor and modulation, independent of rate-class storage.
    class CoordinationDependent : public ElectrochemicalInterface
    {
    public:
        using ElectrochemicalInterface::set;

        using Microstate = microstate::Elements<>;
        static constexpr std::array elements{ chemistry::Element::Ag, chemistry::Element::Au };

        struct Descriptor
        {
            Event event{};
            chemistry::Element element{};
            Coordination coordination{};
            auto operator<=>(Descriptor const&) const = default;
        };

        struct Modulation { Descriptor descriptor; Ratio ratio{ 1.0 }; };
        auto& set(this auto& self, Modulation const& modulation)
        {
            self.modulation_ = modulation;
            return self;
        }

        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;

    protected:
        Ratio modulation_ratio(Descriptor const&) const;

    private:
        std::optional<Modulation> modulation_{};
    };
}
