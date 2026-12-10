#pragma once
#include <algorithm>
#include <array>
#include <functional>
#include <cstdint>
#include <string_view>
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "kmc/event.h"
#include "output/writer.h"
#include "utility/enums.h"

namespace studies::dealloying::analysis { class Electrochemistry; }

class studies::dealloying::analysis::Electrochemistry : public output::Writer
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

    using Writer::Writer;

    Subscription subscriptions() const override
    {
        return Writer::subscriptions() | Subscription::processed;
    }
    void observe_processed(kmc::event::Record const&) override;

    auto& last_data() const { return last_data_; }

private:
    std::string_view name() const override { return "electrochemistry"; }

    void capture_init(kmc::Simulation const&) override;
    void capture_snapshot(kmc::Simulation const&) override;

    void write_init(kmc::Simulation const&) override;
    void write_snapshot(kmc::Simulation const&) override;

    Electrochemistry::Data last_data_{};

    // Commulative charge transfer per event
    enums::array<Event, ChargeTransfer> charge_transfers_{};
};
