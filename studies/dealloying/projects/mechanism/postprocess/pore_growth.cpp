#include "pch.h"
#include "physics/constraints.h"
#include "pore_growth.h"
#include "dealloying/postprocess/outcomes.h"
#include "batch/statistics.h"
#include "utility/csv.h"
#include "utility/file.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <filesystem>
#include <format>
#include <map>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace studies::dealloying::projects::mechanism::postprocess
{
    namespace
    {
        using utility::csv::Table;
        using batch::statistics::Samples;

        // FCC coordination 0 through 12; retain all classes, even if absent.
        inline constexpr std::size_t coordination_count{ 13 };
        inline constexpr std::size_t active_ag9_index{ coordination_count };
        using Values = std::array<double, coordination_count + 1>;

        struct Point
        {
            std::uint64_t step{};
            double time{}, radius{};
            Values values{};
        };

        struct Bin
        {
            std::size_t samples{};
            Samples time;
            std::array<Samples, coordination_count + 1> values;
        };

        inline std::size_t column(Table::Row const& header, std::string_view name)
        {
            auto const it{ std::ranges::find(header, name) };
            if (it == header.end())
                throw std::runtime_error{ std::format("Missing CSV column '{}'.", name) };
            return static_cast<std::size_t>(it - header.begin());
        }

        template <class T>
        T number(std::string_view field)
        {
            auto const value{ utility::csv::parse<T>(field) };
            if (not value)
                throw std::runtime_error{ std::format("Invalid numeric CSV field '{}'.", field) };
            if constexpr (std::floating_point<T>)
                physics::validate_value<physics::Domain::unrestricted,
                    physics::NumericalRange::finite, std::runtime_error>(
                    *value, "Non-finite pore growth input.");
            return *value;
        }

        inline Table read_table(std::filesystem::path const& path)
        {
            utility::csv::Reader reader{ path };
            auto table{ reader.read() };
            if (table.empty() or not table.rows_match_header())
                reader.fail("Invalid pore growth input table");
            return table;
        }

        inline auto labels()
        {
            std::array<std::string, coordination_count + 1> result;
            for (std::size_t z{}; z < coordination_count; ++z)
                result[z] = std::format("Ag{}", z);
            result[active_ag9_index] = "Ag9_active";
            return result;
        }

        inline Values read_counts(std::filesystem::path const& path, bool active)
        {
            auto const table{ read_table(path) };
            auto const& header{ table.front() };
            auto const event{ column(header, "key:event") };
            auto const element{ column(header, "key:element") };
            auto const coordination{ column(header, "key:coordination") };
            auto const count{ column(header, "count") };
            Values result{};
            for (auto const& row : table | std::views::drop(1))
            {
                if (row[event] != "dissolution" or row[element] != "Ag")
                    continue;
                auto const z{ number<std::size_t>(row[coordination]) };
                if (z >= coordination_count)
                    throw std::runtime_error{ "Unexpected Ag dissolution coordination." };
                auto const n{ number<std::uint64_t>(row[count]) };
                if (not active)
                    result[z] += static_cast<double>(n);
                else if (z == 9)
                    result[active_ag9_index] += static_cast<double>(n);
            }
            return result;
        }

        inline std::vector<Point> read_profile(std::filesystem::path const& sample)
        {
            auto const table{ read_table(sample / "pore_extent.csv") };
            auto const& header{ table.front() };
            auto const step{ column(header, "key:step") };
            auto const time{ column(header, "time/s") };
            auto const valid{ column(header, "valid") };
            std::vector<std::size_t> radii;
            for (auto const& name : header)
                if (name.starts_with("r_111_") and name.ends_with("/nm"))
                    radii.push_back(column(header, name));
            if (radii.size() != 8)
                throw std::runtime_error{ "Expected eight directional pore extents." };

            std::vector<Point> points;
            points.reserve(table.size() - 1);
            auto const root{ sample / "kinetic_statistics" };
            for (std::size_t i{ 1 }; i < table.size(); ++i)
            {
                auto const& row{ table[i] };
                if (number<unsigned>(row[valid]) != 1)
                    break; // Geometry is invalid from the first boundary contact onward.
                Point point{
                    .step = number<std::uint64_t>(row[step]),
                    .time = number<double>(row[time]),
                };
                for (auto c : radii)
                    point.radius += number<double>(row[c]);
                point.radius /= static_cast<double>(radii.size());

                // Writers share the snapshot schedule, including final capture.
                // Both index and step are needed if the final step repeats.
                auto const filename{ std::format("{:06} step_{}.csv", i - 1, point.step) };
                point.values = read_counts(root / "accepted" / filename, false);
                point.values[active_ag9_index] =
                    read_counts(root / "active" / filename, true)[active_ag9_index];

                if (not points.empty())
                {
                    auto const& previous{ points.back() };
                    if (point.step < previous.step or point.time < previous.time)
                        throw std::runtime_error{ "Non-monotonic snapshot sequence." };
                    for (std::size_t z{}; z < coordination_count; ++z)
                        if (point.values[z] < previous.values[z])
                            throw std::runtime_error{ "Cumulative Ag count decreased." };
                }
                points.push_back(point);
            }
            return points;
        }

        // Interpolate the first recorded crossing of each radius threshold.
        // A retreat never contributes a second observation at an earlier radius.
        template <class Consumer>
        void first_passages(std::vector<Point> const& points, double spacing, Consumer&& consume)
        {
            if (points.empty())
                return;
            auto const& first{ points.front() };
            auto next{ static_cast<std::size_t>(std::ceil(std::max(0.0, first.radius) / spacing)) };
            auto radius = [&] { return static_cast<double>(next) * spacing; };
            if (radius() == first.radius)
            {
                consume(next, first.time, first.values);
                ++next;
            }

            for (std::size_t i{ 1 }; i < points.size(); ++i)
            {
                auto const& a{ points[i - 1] };
                auto const& b{ points[i] };
                if (b.radius <= a.radius)
                    continue;
                while (radius() <= b.radius)
                {
                    if (radius() < a.radius)
                        throw std::logic_error{ "First-passage radius was skipped." };
                    auto const fraction{ (radius() - a.radius) / (b.radius - a.radius) };
                    Values values{};
                    std::ranges::transform(a.values, b.values, values.begin(),
                        [fraction](double left, double right) {
                            return std::lerp(left, right, fraction);
                        });
                    consume(next, std::lerp(a.time, b.time, fraction), values);
                    ++next;
                }
            }
        }
    }

    // Raw snapshot counts and equal-replicate first-passage ensemble statistics.
    // No rate fit, smoothing, baseline subtraction, or time alignment is applied.
    void generate_pore_growth(std::filesystem::path const& campaign_path,
                                     double spacing)
    {
        physics::validate_value<physics::Domain::positive,
            physics::NumericalRange::finite, std::invalid_argument>(
            spacing, "Radius spacing must be finite and positive.");

        auto const output_path{ campaign_path / "pore_growth" };
        std::filesystem::create_directories(output_path);
        utility::file::write<utility::file::Type::txt>(output_path / "settings",
            std::format("radius_spacing/nm = {:.17g}\nradius = mean directional support along <111>\n"
                "time = absolute first-passage simulation time/s\n", spacing));

        auto const names{ labels() };
        Table::Row sample_header{ "key:setup", "key:sample", "step", "time/s", "r111/nm" };
        sample_header.insert(sample_header.end(), names.begin(), names.end());
        Table::Data samples{ std::move(sample_header) };

        Table::Row passage_header{ "key:setup", "key:sample", "key:r111/nm", "time/s" };
        passage_header.insert(passage_header.end(), names.begin(), names.end());
        Table::Data passages{ std::move(passage_header) };

        Table::Row ensemble_header{ "key:setup", "key:r111/nm", "samples",
            "time_mean/s", "time_median/s", "time_std_dev/s" };
        for (auto const& name : names)
            for (auto suffix : { "_mean", "_median", "_std_dev" })
                ensemble_header.push_back(name + suffix);
        Table::Data ensemble{ std::move(ensemble_header) };

        for (auto const& setup_path : utility::file::directories(campaign_path / "setups"))
        {
            auto const setup{ setup_path.filename().string() };
            auto const samples_path{ setup_path / "samples" };
            auto const replicates{ std::filesystem::is_directory(samples_path)
                ? utility::file::directories(samples_path)
                : std::vector<std::filesystem::path>{ setup_path } };

            std::map<std::size_t, Bin> bins;
            for (auto const& sample_path : replicates)
            {
                auto const sample{ sample_path == setup_path
                    ? std::string{ "0" } : sample_path.filename().string() };
                auto const points{ read_profile(sample_path) };

                for (auto const& point : points)
                {
                    Table::Row row{ setup, sample, std::format("{}", point.step),
                        std::format("{:.17g}", point.time), std::format("{:.17g}", point.radius) };
                    for (auto value : point.values)
                        row.push_back(std::format("{:.0f}", value));
                    samples.push_back(std::move(row));
                }

                first_passages(points, spacing, [&](std::size_t index, double time, Values const& values) {
                    auto& bin{ bins[index] };
                    ++bin.samples;
                    bin.time.add(time);
                    Table::Row row{ setup, sample, std::format("{:.12g}", index * spacing),
                        std::format("{:.17g}", time) };
                    for (std::size_t j{}; j < values.size(); ++j)
                    {
                        bin.values[j].add(values[j]);
                        row.push_back(std::format("{:.17g}", values[j]));
                    }
                    passages.push_back(std::move(row));
                });
            }

            for (auto const& [index, bin] : bins)
            {
                Table::Row row{ setup, std::format("{:.12g}", index * spacing),
                    std::format("{}", bin.samples),
                    std::format("{:.17g}", bin.time.mean()),
                    std::format("{:.17g}", bin.time.median()),
                    std::format("{:.17g}", bin.time.standard_deviation()) };
                for (auto const& values : bin.values)
                {
                    row.push_back(std::format("{:.17g}", values.mean()));
                    row.push_back(std::format("{:.17g}", values.median()));
                    row.push_back(std::format("{:.17g}", values.standard_deviation()));
                }
                ensemble.push_back(std::move(row));
            }
        }

        Table{ std::move(samples) }.write(output_path / "samples");
        Table{ std::move(passages) }.write(output_path / "first_passages");
        Table{ std::move(ensemble) }.write(output_path / "ensemble");
    }

    void process_pore_growth(std::filesystem::path const& path)
    {
        dealloying::postprocess::summarize_regimes(path);
        generate_pore_growth(path);
    }
}
