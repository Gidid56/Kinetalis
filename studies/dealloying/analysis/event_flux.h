#pragma once
#include <optional>
#include <string_view>
#include "kmc/event.h"
#include "kmc/observer.h"
#include <filesystem>
#include "dealloying/model.h"
#include "utility/enums.h"

namespace studies::dealloying::analysis { class EventFlux; }

class studies::dealloying::analysis::EventFlux : public kmc::Observer<SimulationType>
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

    explicit EventFlux(std::filesystem::path const& root = {}) : root_{ root } {}

    Subscription subscriptions() const override
    {
        return Subscription::snapshot | Subscription::selected;
    }

    void observe_selected(kmc::event::Record const&) override;

    void initialize(SimulationType const&) override;
    void snapshot(SimulationType const&) override;

    std::optional<double> relative_flux(Event event) const;

    auto& last_data() const { return data_; }

    void describe(simulation::Observables& out) const override
    {
        auto& plot = out.plot("Event fluxes", simulation::ObservableKind::history,
            "Rate", "Hz", {}, {}, true, true);
        for (auto event : magic_enum::enum_values<Event>())
            plot.curves.push_back({std::string{magic_enum::enum_name(event)}, {},
                {data_[event].value ? data_[event].value->value() : std::numeric_limits<double>::quiet_NaN()}});
    }


private:
    bool requires_class_counts() const override { return true; }

    std::string_view name() const override { return "event_flux"; }

    SimulationType const* simulation_{};
    physics::quantity::Time last_time_{};
    physics::quantity::TimeDifference residence_time_{};

    Data data_{};
    std::filesystem::path root_;
};
