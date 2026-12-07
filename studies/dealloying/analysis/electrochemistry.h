#pragma once
#include <array>
#include <cstdint>
#include <string_view>
#include "dealloying/types.h"
#include "kmc/event.h"
#include "output/writer.h"
#include "utility/enums.h"

namespace studies::dealloying::analysis { class Electrochemistry; }

class studies::dealloying::analysis::Electrochemistry : public output::Writer
{
public:
    using ChargeTransfer = std::int64_t;

    // enable or disable event specific output here
    static constexpr std::array events{
        kmc::event::Type::dissolution,
        //kmc::event::Type::deposition,
    };

    struct Data
    {
        using ElectricCurrent = physics::quantity::ElectricCurrent;

        // Commulative charge transfers per event
        enums::array<kmc::event::Type, ChargeTransfer> charge_transfers{};
        // Mean currents since previous snapshot
        enums::array<kmc::event::Type, ElectricCurrent> currents{};

        auto net_charge_transfer() const { return utility::sum(charge_transfers); }
        auto net_current() const { return utility::sum(currents); }
    };

    static constexpr ChargeTransfer charge_transfer(kmc::event::Type event)
    {
        switch (event)
        {
            case kmc::event::Type::dissolution: return 1;
            case kmc::event::Type::deposition: return -1;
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
    enums::array<kmc::event::Type, ChargeTransfer> charge_transfers_{};
};
