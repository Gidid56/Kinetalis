#pragma once
#include <optional>
#include <string_view>
#include "kmc/event.h"
#include "output/writer.h"
#include "dealloying/model.h"
#include "utility/enums.h"

namespace studies::dealloying::analysis { class EventFlux; }

class studies::dealloying::analysis::EventFlux : public output::Writer
{
public:
    using ModelType = Model;
    struct FluxData
    {
        physics::SignedNumber integral{}; // Integrated expected event count.
        std::optional<kmc::Rate> value;
        kmc::Rate maximum{};
    };

    using Data = enums::array<Event, FluxData>;

    using Writer::Writer;

    Subscription subscriptions() const override
    {
        return Writer::subscriptions() | Subscription::selected;
    }

    void observe_selected(kmc::event::Record const&) override;

    void capture_init(kmc::Simulation const&) override;
    void capture_snapshot(kmc::Simulation const&) override;

    void write_init(kmc::Simulation const&) override;
    void write_snapshot(kmc::Simulation const&) override;

    std::optional<double> relative_flux(Event event) const;

    auto& last_data() const { return data_; }

private:
    bool requires_class_counts() const override { return true; }

    std::string_view name() const override { return "event_flux"; }

    kmc::Simulation const* simulation_{};
    physics::quantity::Time last_time_{};
    physics::quantity::TimeDifference residence_time_{};

    Data data_{};
};
