#pragma once
#include "lattice/types.h"
#include "simulation/observer.h"
#include "physics/quantities.h"
#include "utility/file.h"
#include <filesystem>
#include <format>
#include <limits>
#include <optional>
#include <string_view>

namespace metropolis
{
    // Acceptance fractions over the most recent snapshot interval and the
    // entire analysis session. No event subscription is needed.
    template <class Simulation_>
    class Acceptance final : public simulation::Observer<Simulation_>
    {
    public:
        static constexpr auto geometry_data{lattice::GeometryData::none};
        explicit Acceptance(std::filesystem::path const& root = {}) : root_{root} {}

        std::optional<physics::Fraction> interval() const noexcept { return interval_; }
        std::optional<physics::Fraction> cumulative() const noexcept { return cumulative_; }

        void describe(simulation::Observables& out) const override
        {
            auto& plot = out.history("Acceptance", "Acceptance fraction");
            plot.default_coordinate = simulation::observable::Coordinate::sweeps;
            plot.curves.push_back({"Interval", {}, {value(interval_)}});
            plot.curves.push_back({"Cumulative", {}, {value(cumulative_)}});
        }

    private:
        std::string_view name() const override { return "acceptance"; }

        struct Counters
        {
            simulation::Step accepted{}, attempts{};

            static Counters capture(Simulation_ const& sim)
            {
                return {sim.step(), sim.attempts()};
            }

            std::optional<physics::Fraction> since(Counters const& previous) const
            {
                const auto count{attempts - previous.attempts};
                if (not count) return std::nullopt;
                return physics::Fraction{
                    static_cast<double>(accepted - previous.accepted) /
                    static_cast<double>(count)};
            }
        };

        static double value(std::optional<physics::Fraction> fraction)
        {
            return fraction ? fraction->value() : std::numeric_limits<double>::quiet_NaN();
        }

        void initialize(Simulation_ const& sim) override
        {
            start_ = previous_ = Counters::capture(sim);
            interval_.reset();
            cumulative_.reset();

            if (not root_.empty())
                utility::file::write<utility::file::Type::csv>(root_ / name(),
                    "key:attempt,sweeps,interval_acceptance,cumulative_acceptance\n");
        }

        void snapshot(Simulation_ const& sim) override
        {
            const auto current{Counters::capture(sim)};
            interval_ = current.since(previous_);
            cumulative_ = current.since(start_);
            previous_ = current;

            if (not root_.empty())
                utility::file::append<utility::file::Type::csv>(root_ / name(),
                    std::format("{},{},{},{}\n", sim.attempts(), sim.sweeps(),
                        value(interval_), value(cumulative_)));
        }

        Counters start_{}, previous_{};
        std::optional<physics::Fraction> interval_, cumulative_;
        std::filesystem::path root_;
    };
}
