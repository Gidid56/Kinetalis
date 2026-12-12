#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <utility>
#include <optional>
#include <format>
#include <limits>
#include "types.h"
#include "physics/literals.h"

namespace simulation
{
    // Value-owned scientific data, independent of any plotting or GUI library.
    // A history sample contains one value per curve; profiles and distributions
    // carry explicit coordinates and replace the previous curve.
    enum class ObservableKind { history, profile, distribution };
    enum class SampleCoordinate { steps, attempts, physical_time, sweeps, runtime };

    struct ObservableCurve
    {
        std::string label;
        std::vector<double> x, y;
    };

    struct ObservablePlot
    {
        std::string name;
        ObservableKind kind{};
        std::string x_label, x_unit, y_label, y_unit;
        bool log_x{}, log_y{};
        std::vector<ObservableCurve> curves;
        SampleCoordinate default_coordinate{SampleCoordinate::steps};
    };

    struct Observables
    {
        std::vector<std::pair<std::string, std::string>> scalars;
        std::vector<ObservablePlot> plots;

        void scalar(std::string_view label, std::string value)
        {
            scalars.emplace_back(label, std::move(value));
        }

    private:
        ObservablePlot& plot(std::string_view name, ObservableKind kind,
            std::string_view y_label, std::string_view y_unit = {},
            std::string_view x_label = {}, std::string_view x_unit = {})
        {
            return plots.emplace_back(ObservablePlot{
                std::string{name}, kind, std::string{x_label}, std::string{x_unit},
                std::string{y_label}, std::string{y_unit}, false, false, {}, SampleCoordinate::steps });
        }

    public:
        ObservablePlot& history(std::string_view name, std::string_view y_label, std::string_view y_unit = {})
        {
            return plot(name, ObservableKind::history, y_label, y_unit);
        }

        ObservablePlot& profile(std::string_view name, std::string_view y_label, std::string_view y_unit,
            std::string_view x_label, std::string_view x_unit = {})
        {
            return plot(name, ObservableKind::profile, y_label, y_unit, x_label, x_unit);
        }

        ObservablePlot& distribution(std::string_view name, std::string_view y_label, std::string_view y_unit,
            std::string_view x_label, std::string_view x_unit = {})
        {
            return plot(name, ObservableKind::distribution, y_label, y_unit, x_label, x_unit);
        }

        void series(std::string_view name, std::string_view unit, double value,
            SampleCoordinate default_coordinate = SampleCoordinate::steps)
        {
            auto& p = history(name, name, unit);
            p.default_coordinate = default_coordinate;
            p.curves.push_back({std::string{name}, {}, {value}});
        }

        bool empty() const noexcept { return scalars.empty() and plots.empty(); }
    };

    struct SampleCoordinates
    {
        Step step{}, attempts{};
        double runtime_seconds{};
        std::optional<double> time_seconds, sweeps;

        static SampleCoordinates capture(auto const& sim)
        {
            SampleCoordinates result{sim.step(), sim.attempts(),
                sim.run_duration().value(), {}, {}};
            if constexpr (requires { sim.time().value(); })
                result.time_seconds = sim.time().value();
            if constexpr (requires { static_cast<double>(sim.sweeps()); })
                result.sweeps = static_cast<double>(sim.sweeps());
            return result;
        }
    };
}
