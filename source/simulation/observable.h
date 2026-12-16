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

namespace simulation::observable
{
    // Value-owned scientific data, independent of any plotting or GUI library.
    // A history sample contains one value per curve; profiles and distributions
    // carry explicit coordinates and replace the previous curve.
    enum class Kind { history, profile, distribution };
    enum class Coordinate { steps, attempts, physical_time, sweeps, runtime };

    struct Curve
    {
        std::string label;
        std::vector<double> x, y;
    };

    struct Plot
    {
        std::string name;
        Kind kind{};
        std::string x_label, x_unit, y_label, y_unit;
        bool log_x{true}, log_y{};
        std::vector<Curve> curves;
        Coordinate default_coordinate{Coordinate::steps};
    };

    struct Coordinates
    {
        Step step{}, attempts{};
        double runtime_seconds{};
        std::optional<double> time_seconds, sweeps;

        static Coordinates capture(auto const& sim)
        {
            Coordinates result{sim.step(), sim.attempts(),
                sim.run_duration().value(), {}, {}};
            if constexpr (requires { sim.time().value(); })
                result.time_seconds = sim.time().value();
            if constexpr (requires { static_cast<double>(sim.sweeps()); })
                result.sweeps = static_cast<double>(sim.sweeps());
            return result;
        }
    };
}

namespace simulation
{
    struct Observables
    {
        std::vector<std::pair<std::string, std::string>> scalars;
        std::vector<observable::Plot> plots;

        void scalar(std::string_view label, std::string value)
        {
            scalars.emplace_back(label, std::move(value));
        }

    private:
        observable::Plot& plot(std::string_view name, observable::Kind kind,
            std::string_view y_label, std::string_view y_unit = {},
            std::string_view x_label = {}, std::string_view x_unit = {})
        {
            return plots.emplace_back(observable::Plot{
                std::string{name}, kind, std::string{x_label}, std::string{x_unit},
                std::string{y_label}, std::string{y_unit}, true, false, {}, observable::Coordinate::steps });
        }

    public:
        observable::Plot& history(std::string_view name, std::string_view y_label, std::string_view y_unit = {})
        {
            return plot(name, observable::Kind::history, y_label, y_unit);
        }

        observable::Plot& profile(std::string_view name, std::string_view y_label, std::string_view y_unit,
            std::string_view x_label, std::string_view x_unit = {})
        {
            return plot(name, observable::Kind::profile, y_label, y_unit, x_label, x_unit);
        }

        observable::Plot& distribution(std::string_view name, std::string_view y_label, std::string_view y_unit,
            std::string_view x_label, std::string_view x_unit = {})
        {
            return plot(name, observable::Kind::distribution, y_label, y_unit, x_label, x_unit);
        }

        void series(std::string_view name, std::string_view unit, double value,
            observable::Coordinate default_coordinate = observable::Coordinate::steps)
        {
            auto& p = history(name, name, unit);
            p.default_coordinate = default_coordinate;
            p.curves.push_back({std::string{name}, {}, {value}});
        }

        bool empty() const noexcept { return scalars.empty() and plots.empty(); }
    };
}
