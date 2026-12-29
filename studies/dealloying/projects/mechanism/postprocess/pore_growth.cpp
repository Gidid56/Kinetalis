#include "pch.h"
#include "physics/constraints.h"
#include "pore_growth.h"
#include "pore_geometry.h"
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
#include <fstream>
#include <optional>
#include <map>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace study::dealloying::project::mechanism::postprocess
{
    namespace
    {
        using utility::csv::Table;
        using batch::statistics::Samples;

        // FCC coordination 0 through 12; retain all classes, even if absent.
        inline constexpr std::size_t coordination_count{ 13 };
        inline constexpr std::size_t active_ag9_index{ coordination_count };
        using Values = std::array<double, coordination_count + 1>;

        // Canonical order, independent of the source CSV column order.
        inline constexpr std::array<std::string_view, 8> directional_labels{
            "r_111_ppp/nm", "r_111_ppm/nm", "r_111_pmp/nm", "r_111_pmm/nm",
            "r_111_mpp/nm", "r_111_mpm/nm", "r_111_mmp/nm", "r_111_mmm/nm"
        };
        inline constexpr std::size_t surface_classes{ coordination_count - 1 };

        struct Counts
        {
            std::array<std::uint64_t, coordination_count> ag{}, au{};
        };

        struct Point
        {
            std::uint64_t step{};
            double time{}, radius{};
            Values values{}; // Original first-passage observables.
            std::array<double, directional_labels.size()> radii{};
            Counts accepted{}, active{};
            std::optional<detail::PoreGeometry> geometry;
            // Time-weighted surface-site counts over the interval ending here.
            std::optional<std::array<double, 2 * surface_classes>> populations;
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

        template <class T_>
        T_ number(std::string_view field)
        {
            auto const value{ utility::csv::parse<T_>(field) };
            if (not value)
                throw std::runtime_error{ std::format("Invalid numeric CSV field '{}'.", field) };
            if constexpr (std::floating_point<T_>)
                physics::validate(*value);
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

        inline Counts read_counts(std::filesystem::path const& path)
        {
            auto const table{ read_table(path) };
            auto const& header{ table.front() };
            auto const event{ column(header, "key:event") };
            auto const element{ column(header, "key:element") };
            auto const coordination{ column(header, "key:coordination") };
            auto const count{ column(header, "count") };
            Counts result{};
            for (auto const& row : table | std::views::drop(1))
            {
                const bool ag{ row[event] == "dissolution" and row[element] == "Ag" };
                const bool au{ row[event] == "diffusion" and row[element] == "Au" };
                if (not ag and not au)
                    continue;
                auto const z{ number<std::size_t>(row[coordination]) };
                if (z >= coordination_count)
                    throw std::runtime_error{ "Unexpected kinetic coordination." };
                (ag ? result.ag : result.au)[z] += number<std::uint64_t>(row[count]);
            }
            return result;
        }

        inline Table optional_table(std::filesystem::path const& path)
        {
            // Historical pore-growth campaigns did not record these histories.
            return std::filesystem::exists(path) ? read_table(path) : Table{};
        }

        inline void check_coordinate(Table::Row const& row, std::size_t step, std::size_t time,
            Point const& point, std::string_view history)
        {
            if (number<std::uint64_t>(row[step]) != point.step or
                number<double>(row[time]) != point.time)
                throw std::runtime_error{ std::format("Unsynchronized {} snapshot at step {} and time {}.",
                    history, point.step, point.time) };
        }

        inline std::vector<Point> read_profile(std::filesystem::path const& sample)
        {
            auto const table{ read_table(sample / "pore_extent.csv") };
            auto const& header{ table.front() };
            auto const step{ column(header, "key:step") };
            auto const time{ column(header, "time/s") };
            auto const valid{ column(header, "valid") };
            std::array<std::size_t, directional_labels.size()> radii{};
            std::ranges::transform(directional_labels, radii.begin(),
                [&](auto name) { return column(header, name); });

            auto const phases{ optional_table(sample / "phases.csv") };
            auto const populations{ optional_table(sample / "site_population" / "time_weighted_site_count.csv") };
            detail::LatticeMetadata lattice{};
            std::size_t phase_step{}, phase_time{}, fraction{}, length{};
            if (not phases.empty())
            {
                if (phases.size() != table.size())
                    throw std::runtime_error{ "Pore extent and phase histories differ in length." };
                auto const& h{ phases.front() };
                phase_step = column(h, "key:step");
                phase_time = column(h, "time/s");
                fraction = column(h, "pore_fraction");
                length = column(h, "pore_correlation_length/nm");
                lattice = detail::lattice_metadata(sample);
            }
            std::size_t population_step{}, population_time{}, population_row{ 1 };
            std::array<std::size_t, 2 * surface_classes> population_columns{};
            if (not populations.empty())
            {
                auto const& h{ populations.front() };
                population_step = column(h, "key:step");
                population_time = column(h, "time/s");
                for (std::size_t z{}; z < surface_classes; ++z)
                {
                    population_columns[z] = column(h, std::format("Ag_{}", z));
                    population_columns[surface_classes + z] = column(h, std::format("Au_{}", z));
                }
            }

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
                for (std::size_t j{}; j < radii.size(); ++j)
                {
                    point.radii[j] = number<double>(row[radii[j]]);
                    point.radius += point.radii[j];
                }
                point.radius /= static_cast<double>(radii.size());

                // Writers share the snapshot schedule, including final capture.
                // Both index and step are needed if the final step repeats.
                auto const filename{ std::format("{:06} step_{}.csv", i - 1, point.step) };
                point.accepted = read_counts(root / "accepted" / filename);
                point.active = read_counts(root / "active" / filename);
                for (std::size_t z{}; z < coordination_count; ++z)
                    point.values[z] = static_cast<double>(point.accepted.ag[z]);
                point.values[active_ag9_index] = static_cast<double>(point.active.ag[9]);

                if (not points.empty())
                {
                    auto const& previous{ points.back() };
                    if (point.step < previous.step or point.time < previous.time)
                        throw std::runtime_error{ "Non-monotonic snapshot sequence." };
                    for (std::size_t z{}; z < coordination_count; ++z)
                        if (point.accepted.ag[z] < previous.accepted.ag[z] or
                            point.accepted.au[z] < previous.accepted.au[z])
                            throw std::runtime_error{ "Cumulative kinetic count decreased." };
                }

                if (not phases.empty())
                {
                    auto const& phase{ phases[i] };
                    check_coordinate(phase, phase_step, phase_time, point, "phase");
                    const auto f{ number<double>(phase[fraction]) };
                    const auto l{ number<double>(phase[length]) };
                    if (f <= 0 or f > 1 or l <= 0)
                        throw std::runtime_error{ "Invalid pore fraction or correlation length." };
                    point.geometry = detail::pore_geometry(lattice, f, l);
                }

                // A population row is authoritative evidence of a positive residence
                // interval. Older CSVs round absolute times to 15 significant digits,
                // so distinct steps can share a serialized time even if residence > 0.
                // Match first, and only allow omitted rows at the initial or unchanged time.
                if (not populations.empty())
                {
                    bool matched{};
                    if (population_row < populations.size())
                    {
                        auto const& population{ populations[population_row] };
                        const auto p_step{ number<std::uint64_t>(population[population_step]) };
                        const auto p_time{ number<double>(population[population_time]) };
                        if (p_step == point.step and p_time == point.time)
                        {
                            if (points.empty())
                                throw std::runtime_error{ "Unexpected population interval at initial snapshot." };
                            auto& counts{ point.populations.emplace() };
                            for (std::size_t j{}; j < counts.size(); ++j)
                                counts[j] = number<double>(population[population_columns[j]]);
                            ++population_row;
                            matched = true;
                        }
                        else if (p_step < point.step or (p_step == point.step and p_time < point.time))
                            throw std::runtime_error{ std::format(
                                "Unmatched site population record in '{}': step {}, time {}; current snapshot step {}, time {}.",
                                sample.string(), p_step, p_time, point.step, point.time) };
                    }
                    if (not matched and not points.empty() and point.time > points.back().time)
                        throw std::runtime_error{ std::format(
                            "Missing or unsynchronized site population interval in '{}' at step {} and time {}.",
                            sample.string(), point.step, point.time) };
                }
                points.push_back(point);
            }
            // If no boundary contact truncated the profile, all population rows must match.
            if (points.size() == table.size() - 1 and not populations.empty() and
                population_row != populations.size())
                throw std::runtime_error{ "Unmatched time-weighted population snapshots." };
            return points;
        }

        inline void append_snapshot_header(Table::Row& header)
        {
            for (auto name : directional_labels)
                header.emplace_back(name);
            for (auto name : { "pore_fraction", "pore_correlation_length/nm", "pore_volume/nm^3",
                "rV/nm", "rA/nm", "A", "pore_area/nm^2", "dnn/nm" })
                header.emplace_back(name);
            for (std::size_t z{}; z < coordination_count; ++z)
                header.push_back(std::format("Au{}_accepted", z));
            for (std::size_t z{}; z < coordination_count; ++z)
                if (z != 9)
                    header.push_back(std::format("Ag{}_active", z));
            for (std::size_t z{}; z < coordination_count; ++z)
                header.push_back(std::format("Au{}_active", z));
            for (auto element : { "Ag", "Au" })
                for (std::size_t z{}; z < surface_classes; ++z)
                    header.push_back(std::format("{}{}_time_weighted_sites", element, z));
            header.emplace_back("surface_time_weighted_sites");
        }

        inline void append_snapshot(Table::Row& row, Point const& point)
        {
            auto append = [&](double value) { row.push_back(std::format("{:.17g}", value)); };
            for (auto radius : point.radii)
                append(radius);
            if (point.geometry)
            {
                auto const& g{ *point.geometry };
                for (auto value : { g.fraction, g.correlation_length, g.volume, g.rv,
                    g.ra, g.excess, g.area, g.dnn })
                    append(value);
            }
            else
                row.resize(row.size() + 8); // Unmeasured, not zero.

            for (auto value : point.accepted.au)
                row.push_back(std::format("{}", value));
            for (std::size_t z{}; z < coordination_count; ++z)
                if (z != 9)
                    row.push_back(std::format("{}", point.active.ag[z]));
            for (auto value : point.active.au)
                row.push_back(std::format("{}", value));

            if (point.populations)
            {
                double total{};
                for (auto value : *point.populations)
                {
                    append(value);
                    total += value;
                }
                append(total);
            }
            else
                row.resize(row.size() + 2 * surface_classes + 1);
        }

        inline void write_row(std::ostream& output, Table::Row const& row)
        {
            bool first{ true };
            for (auto const& value : row)
            {
                if (not std::exchange(first, false))
                    output << ',';
                output << Table::encode_field(value);
            }
            output << '\n';
        }

        // Interpolate the first recorded crossing of each radius threshold.
        // A retreat never contributes a second observation at an earlier radius.
        template <class Consumer_>
        void first_passages(std::vector<Point> const& points, double spacing, Consumer_&& consume)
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
        physics::validate<physics::Domain::positive>(spacing);

        auto const output_path{ campaign_path / "pore_growth" };
        std::filesystem::create_directories(output_path);
        utility::file::write<utility::file::Type::txt>(output_path / "settings",
            std::format("radius_spacing/nm = {:.17g}\nradius = mean directional support along <111>\n"
                "time = absolute simulation time/s\n"
                "population = physical-time average over previous-to-current snapshot interval\n"
                "geometry = R^A = 3 * pore correlation length / 4; A = R^V / R^A - 1\n", spacing));

        auto const names{ labels() };
        Table::Row sample_header{ "key:setup", "key:sample", "step", "time/s", "r111/nm" };
        sample_header.insert(sample_header.end(), names.begin(), names.end());
        append_snapshot_header(sample_header);
        // The denser campaign can produce millions of rows. Stream raw snapshots
        // rather than holding the widened table in memory across all replicates.
        auto const temporary_samples{ output_path / "samples.csv.tmp" };
        std::ofstream samples{ temporary_samples };
        samples.exceptions(std::ios::failbit | std::ios::badbit);
        write_row(samples, sample_header);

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
                    append_snapshot(row, point);
                    write_row(samples, row);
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

        samples.close();
        std::filesystem::rename(temporary_samples, output_path / "samples.csv");
        Table{ std::move(passages) }.write(output_path / "first_passages");
        Table{ std::move(ensemble) }.write(output_path / "ensemble");
    }

    void process_pore_growth(std::filesystem::path const& path)
    {
        dealloying::postprocess::summarize_regimes(path);
        generate_pore_growth(path);
    }
}
