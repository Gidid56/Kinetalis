#pragma once
#include <optional>
#include <array>
#include <string_view>
#include "kmc/event.h"
#include "kmc/observer.h"
#include <filesystem>
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "fluxes.h"

class study::dealloying::analysis::EventFlux : public kmc::Observer<Simulation>
{
public:

    using Model = dealloying::Model;
    using FluxData = Flux;
    using Data = Fluxes::Data;

    explicit EventFlux(std::filesystem::path const& root = {}) : root_{ root } {}

    using kmc::Observer<Simulation>::set;
    auto& set(Event event) { fluxes_.set(event); return *this; }
    auto& set_root_path(std::filesystem::path const& root) { root_ = root; return *this; }

    bool requires_class_counts(kmc::ProcessId id) const override
    {
        return fluxes_.tracks(Model::Processes::categories()[id - 1]);
    }

    bool observes_processed() const override { return true; }

    void observe_processed(kmc::event::Record const&) override;

    template <Event selected>
    void update() { fluxes_.update<selected>(); }

    void initialize(Simulation const&) override;
    void snapshot(Simulation const&) override;

    std::optional<double> relative_flux(Event event) const;

    auto& last_data() const { return fluxes_.data(); }

    void describe(simulation::Observables& out) const override
    {
        auto& plot = out.history("Event fluxes", "Rate", "Hz");
        plot.log_x = true;
        plot.log_y = true;
        for (auto event : magic_enum::enum_values<Event>())
            if (fluxes_.tracks(event))
                plot.curves.push_back({std::string{ magic_enum::enum_name(event) }, {},
                { fluxes_[event].value ? fluxes_[event].value->value() : std::numeric_limits<double>::quiet_NaN() }});
    }


private:
    std::string_view name() const override { return "event_flux"; }
    std::string settings() const override
    {
        const auto event{ fluxes_.selected() };
        return std::format("event = {}\n", event == Event::none ? "all" : magic_enum::enum_name(event));
    }

    Fluxes fluxes_;
    std::filesystem::path root_;
};
