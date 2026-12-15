#pragma once
#include <cstddef>
#include <span>
#include <string>
#include "dealloying/kinetics/electrochemical_interface.h"
#include "dealloying/kinetics/coordination.h"
#include "environment.h"
#include <cstdint>
#include <memory>
#include <map>
#include <optional>
#include <vector>

namespace study::dealloying::kinetics::gtc
{
    // Power-law binding energies with a geometry-dependent diffusion saddle.
    // FCC paths and Gaussian weights are precomputed and cached by the canonical
    // 18-site occupancy mask. No-path fallback uses the direct-hop midpoint.
    class GTC : public ElectrochemicalInterface
    {
    public:
        using ElectrochemicalInterface::set;
        using Microstate = microstate::Elements<>;
        static constexpr auto elements{ coordination::elements };

        auto& set(this auto& self, coordination::Modulation const& modulation)
        {
            self.modulation_ = modulation;
            return self;
        }

        GTC();
        using SlotKey = kmc::RateClassKey;
        static constexpr auto geometry_storage{lattice::geometry::Storage::positions};
        static constexpr auto classification{ kmc::Classification::location };
        static constexpr std::size_t invalidation_hops{2};

        struct Descriptor
        {
            Event event{};
            chemistry::Element element{};
            Coordination coordination{};
            // Present only after a saddle has been explicitly characterized.
            std::optional<double> transition_state_coordination{};
            // Canonical 18-bit FCC spectator occupation; zero for dissolution.
            std::uint32_t environment{};
            auto operator<=>(Descriptor const&) const = default;
        };

        std::vector<std::vector<lattice::Position>> transition_paths(
            kmc::event::Location const&, Microstate const&) const;

        Descriptor classify(Event, kmc::event::Location const&, Microstate const&) const;
        Descriptor classify(auto const& process, kmc::event::Location const& location,
            Microstate const& crystal) const
        {
            return classify(process.category, location, crystal);
        }
        kmc::RateClassKey key(Descriptor const&);
        std::size_t number_keys() const noexcept { return descriptors_.size(); }
        Descriptor const& descriptor(kmc::RateClassKey key) const { return descriptors_.at(key); }
        kmc::Rate rate(Descriptor const&) const;
        std::string settings(std::span<const Event> events = magic_enum::enum_values<Event>()) const;

    private:
        std::optional<coordination::Modulation> modulation_{};
        std::map<Descriptor, kmc::RateClassKey> keys_;
        std::vector<Descriptor> descriptors_{Descriptor{}};
        mutable std::shared_ptr<FccEnvironment const> environment_;
    };
}
