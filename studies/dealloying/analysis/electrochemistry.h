#pragma once
#include <algorithm>
#include <array>
#include <functional>
#include <cstdint>
#include <string_view>
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "kmc/event.h"
#include "kmc/observer.h"
#include <filesystem>
#include <optional>
#include "utility/enums.h"

namespace studies::dealloying::analysis { class Electrochemistry; }

class studies::dealloying::analysis::Electrochemistry : public kmc::Observer<SimulationType>
{
public:

    using ModelType = Model;

    using ChargeTransfer = std::int64_t;

    // enable or disable event specific output here
    static constexpr std::array events{
        Event::dissolution,
        //Event::deposition,
    };

    struct Data
    {
        using ElectricCurrent = physics::quantity::ElectricCurrent;

        // Commulative charge transfers per event
        enums::array<Event, ChargeTransfer> charge_transfers{};
        // Mean currents since previous snapshot
        enums::array<Event, ElectricCurrent> currents{};

        auto net_charge_transfer() const
        {
            return std::ranges::fold_left(charge_transfers, ChargeTransfer{}, std::plus{});
        }

        auto net_current() const
        {
            return std::ranges::fold_left(currents, ElectricCurrent{}, std::plus{});
        }
    };

    static constexpr ChargeTransfer charge_transfer(Event event)
    {
        switch (event)
        {
            case Event::dissolution: return 1;
            case Event::deposition: return -1;
            default: return {};
        }
    }

    explicit Electrochemistry(std::filesystem::path const& root = {}) : root_{ root } {}

    Subscription subscriptions() const override
    {
        return Subscription::snapshot | Subscription::processed;
    }
    void observe_processed(kmc::event::Record const&) override;

    auto& last_data() const { return last_data_; }

    void describe(simulation::Observables& out) const override
    {
        out.series("Net charge transfer", "e", static_cast<double>(last_data_.net_charge_transfer()));
        out.series("Net current", "A", last_data_.net_current().value());
    }


private:
    std::string_view name() const override { return "electrochemistry"; }

    void initialize(SimulationType const&) override;
    void snapshot(SimulationType const&) override;

    Electrochemistry::Data last_data_{};

    // Commulative charge transfer per event
    enums::array<Event, ChargeTransfer> charge_transfers_{};
    std::optional<kmc::Time> last_time_;
    std::filesystem::path root_;
};
