#pragma once
#include <optional>
#include <array>
#include <string_view>
#include "kmc/event.h"
#include "kmc/observer.h"
#include <filesystem>
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "utility/enums.h"

class studies::dealloying::analysis::EventFlux : public kmc::Observer<Simulation>
{
public:

    using Model = dealloying::Model;
    struct FluxData
    {
        physics::SignedNumber integral{}; // Integrated expected event count.
        std::optional<kmc::Rate> value;
        kmc::Rate maximum{};
    };

    using Data = enums::array<Event, FluxData>;

    explicit EventFlux(std::filesystem::path const& root = {}) : root_{ root } {}

    bool observes_processed() const override { return true; }

    void observe_processed(kmc::event::Record const&) override;

    void initialize(Simulation const&) override;
    void snapshot(Simulation const&) override;

    std::optional<double> relative_flux(Event event) const;

    auto& last_data() const { return data_; }

    void describe(simulation::Observables& out) const override
    {
        auto& plot = out.history("Event fluxes", "Rate", "Hz");
        plot.log_x = true;
        plot.log_y = true;
        for (auto event : magic_enum::enum_values<Event>())
            plot.curves.push_back({std::string{ magic_enum::enum_name(event) }, {},
                { data_[event].value ? data_[event].value->value() : std::numeric_limits<double>::quiet_NaN() }});
    }


private:
    bool requires_class_counts(kmc::ProcessId) const override { return true; }

    std::string_view name() const override { return "event_flux"; }

    Simulation const* simulation_{};
    struct Population
    {
        std::size_t count{};
        kmc::Time last_change{};
    };

    // The dealloying catalogue has a fixed key range and immutable rates.
    std::array<Population, Model::Kinetics::number_keys()> populations_{};
    void integrate(kmc::RateClassKey key, kmc::Time time);

    kmc::Time interval_start_{};
    Data data_{};
    std::filesystem::path root_;
};
