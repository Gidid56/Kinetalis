#pragma once
#include "amplitude_profiles.h"

#include <optional>
#include <print>

namespace studies::dealloying::postprocess
{
    namespace passivation_detail
    {
        using amplitude_detail::Table;
        using amplitude_detail::column;
        using amplitude_detail::number;
        using amplitude_detail::outcome;
        using amplitude_detail::mean;
        using amplitude_detail::median;
        using amplitude_detail::stddev;

        struct Point
        {
            double time{};
            double radius{};
        };

        // Constant lattice volume cancels in R^V / R^V_max.
        inline std::vector<Point> read_profile(std::filesystem::path const& sample)
        {
            auto const csv = utility::csv::Reader(sample / "phases.csv").read();
            if (csv.size() < 2 or not csv.rows_match_header())
                throw std::runtime_error(std::format("Invalid phases.csv in '{}'", sample.string()));

            auto const time_column = column(csv.front(), "time/s");
            auto const pore_column = column(csv.front(), "pore_fraction");

            std::vector<Point> points;
            for (std::size_t i{ 1 }; i < csv.size(); ++i)
            {
                auto const time = number(csv[i], time_column);
                auto const fraction = number(csv[i], pore_column);
                if (time < 0 or fraction < 0 or fraction > 1 or
                    (not points.empty() and time < points.back().time))
                    throw std::runtime_error("Invalid pore-growth trajectory");

                Point point{ time, std::cbrt(fraction) };
                if (not points.empty() and time == points.back().time)
                    points.back() = point;
                else
                    points.push_back(point);
            }
            return points;
        }

        inline bool align(std::vector<Point>& points)
        {
            if (points.size() < 2)
                return false;

            auto const maximum = std::ranges::max_element(points, {}, &Point::radius)->radius;
            if (maximum <= 0)
                return false;
            for (auto& point : points)
                point.radius /= maximum;

            constexpr double reference{ 0.95 };
            auto const crossing = std::ranges::find_if(points, [](Point const& point) {
                return point.radius >= reference;
            });
            if (crossing == points.begin() or crossing == points.end())
                return false;

            auto const previous = std::prev(crossing);
            auto const fraction = (reference - previous->radius) /
                                  (crossing->radius - previous->radius);
            auto const t0 = std::lerp(previous->time, crossing->time, fraction);
            for (auto& point : points)
                point.time -= t0;

            return true;
        }

        inline std::optional<double> interpolate(std::vector<Point> const& points, double time)
        {
            if (points.empty() or time < points.front().time or time > points.back().time)
                return std::nullopt;

            auto const next = std::ranges::lower_bound(points, time, {}, &Point::time);
            if (next == points.end())
                return std::nullopt;
            if (next->time == time or next == points.begin())
                return next->radius;
            auto const previous = std::prev(next);
            return std::lerp(previous->radius, next->radius,
                (time - previous->time) / (next->time - previous->time));
        }
    }

    inline void generate_passivation_kinetics(std::filesystem::path const& campaign_path,
                                              std::size_t points_per_side = 200)
    {
        using namespace passivation_detail;
        if (points_per_side == 0)
            throw std::invalid_argument("Time-grid resolution must be positive");

        Table::Data samples{ { "key:setup", "sample", "adjusted_time/s", "R_V_normalized" } };
        Table::Data ensemble{ { "key:setup", "adjusted_time/s", "samples", "mean",
                                 "median", "std_dev" } };

        for (auto const& setup_path : utility::file::directories(campaign_path / "setups"))
        {
            auto const setup = setup_path.filename().string();
            auto replicates = std::filesystem::exists(setup_path / "samples")
                ? utility::file::directories(setup_path / "samples")
                : std::vector<std::filesystem::path>{ setup_path };

            std::vector<std::vector<Point>> profiles;
            double first_time{}, last_time{};
            for (auto const& sample_path : replicates)
            {
                auto const sample = sample_path == setup_path
                    ? std::string{ "0" } : sample_path.filename().string();
                auto const conditions = outcome(sample_path);
                if (not std::filesystem::exists(sample_path / "phases.csv") or
                    conditions.find("arrested") == std::string::npos or
                    conditions.find("porous") != std::string::npos)
                {
                    std::println("Skipping {} / {}: no confirmed compact dissolution arrest.",
                        setup, sample);
                    continue;
                }

                auto points = read_profile(sample_path);
                if (not align(points))
                {
                    std::println("Skipping {} / {}: no resolved 95% crossing.", setup, sample);
                    continue;
                }

                first_time = std::min(first_time, points.front().time);
                last_time = std::max(last_time, points.back().time);
                for (auto const& point : points)
                    samples.push_back({ setup, sample, std::format("{}", point.time),
                        std::format("{}", point.radius) });

                profiles.push_back(std::move(points));
            }

            if (profiles.empty())
                continue;

            // One common grid per setup, concentrated near the alignment point.
            // Each replicate contributes at most one interpolated value per time.
            auto append = [&](double time) {
                std::vector<double> values;
                for (auto const& profile : profiles)
                    if (auto const value = interpolate(profile, time))
                        values.push_back(*value);
                if (values.empty())
                    return;
                ensemble.push_back({ setup, std::format("{}", time),
                    std::format("{}", values.size()), std::format("{}", mean(values)),
                    std::format("{}", median(values)), std::format("{}", stddev(values)) });
            };

            if (first_time < 0)
                for (std::size_t i{ points_per_side }; i > 0; --i)
                {
                    auto const f = static_cast<double>(i) / points_per_side;
                    append(first_time * f * f);
                }
            append(0);
            if (last_time > 0)
                for (std::size_t i{ 1 }; i <= points_per_side; ++i)
                {
                    auto const f = static_cast<double>(i) / points_per_side;
                    append(last_time * f * f);
                }

            std::println("Setup {}: {} / {} aligned replicates.",
                setup, profiles.size(), replicates.size());
        }

        auto const output_path = campaign_path / "passivation_kinetics";
        Table{ std::move(samples) }.write(output_path / "samples");
        Table{ std::move(ensemble) }.write(output_path / "ensemble");
    }
}
