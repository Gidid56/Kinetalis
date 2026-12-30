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
#include <iterator>
#include <numeric>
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
            Samples ag_total, yield;
            std::size_t yield_samples{};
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

        struct Crossing
        {
            std::size_t right{}; // Snapshot ending the crossing interval.
            double fraction{};  // Fraction of that interval elapsed at the crossing.
        };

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
                consume(next, first.time, first.values, Crossing{});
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
                    consume(next, std::lerp(a.time, b.time, fraction), values, Crossing{ i, fraction });
                    ++next;
                }
            }
        }

        // Compact reductions use one observation per replicate and physical coordinate.
        struct AmplitudeBin
        {
            std::size_t samples{};
            Samples amplitude;
        };
        struct RelaxationBin
        {
            std::size_t samples{};
            Samples amplitude, radius;
        };

        inline std::string terminal_outcome(std::filesystem::path const& sample)
        {
            auto const table{ optional_table(sample / "regimes.csv") };
            if (table.empty())
                return "unknown";
            auto const condition{ column(table.front(), "key:condition") };
            for (auto const& row : table | std::views::drop(1))
                if (row[condition] == "porous" or row[condition] == "arrested")
                    return row[condition];
            return "none";
        }

        inline std::string scalar(double value)
        {
            return std::isfinite(value) ? std::format("{:.17g}", value) : std::string{};
        }

        inline void append_stats(Table::Row& row, Samples const& values)
        {
            row.push_back(scalar(values.median()));
            row.push_back(scalar(values.standard_deviation()));
        }

        struct CoordinationBin
        {
            struct Species
            {
                std::size_t population_samples{}, population_fraction_samples{},
                    event_samples{}, event_fraction_samples{};
                std::array<Samples, surface_classes> population, population_fraction;
                std::array<Samples, coordination_count> events, event_fraction;
                Samples population_total, event_total;
            };
            std::array<Species, 2> species;
        };

        // The population record is a residence-time average for the interval
        // ending at a snapshot, not an instantaneous observation. Split that
        // interval at first passages, then average the resulting residence
        // integrals *within each replicate* before calculating ensemble statistics.
        // Partial intervals assume the recorded average and event rate apply
        // uniformly within the snapshot interval, as in first-passage interpolation.
        void add_coordination(CoordinationBin& bin, std::vector<Point> const& points,
            Crossing start, Crossing end)
        {
            std::array<std::array<double, surface_classes>, 2> populations{};
            std::array<std::array<double, coordination_count>, 2> events{};
            double duration{};
            bool complete_population{ true };
            for (std::size_t i{ std::max<std::size_t>(1, start.right) }; i <= end.right; ++i)
            {
                const auto fraction{ (i == end.right ? end.fraction : 1.0) -
                    (i == start.right ? start.fraction : 0.0) };
                if (fraction <= 0.0)
                    continue;
                auto const& left{ points[i - 1] };
                auto const& right{ points[i] };
                const auto dt{ fraction * (right.time - left.time) };
                duration += dt;
                if (dt > 0.0 and not right.populations)
                    complete_population = false;
                for (std::size_t species{}; species < 2; ++species)
                {
                    if (dt > 0.0 and right.populations)
                        for (std::size_t z{}; z < surface_classes; ++z)
                            populations[species][z] += dt * (*right.populations)[species * surface_classes + z];
                    auto const& a{ species == 0 ? left.accepted.ag : left.accepted.au };
                    auto const& b{ species == 0 ? right.accepted.ag : right.accepted.au };
                    for (std::size_t z{}; z < coordination_count; ++z)
                        events[species][z] += fraction * static_cast<double>(b[z] - a[z]);
                }
            }

            for (std::size_t j{}; j < 2; ++j)
            {
                auto& stats{ bin.species[j] };
                ++stats.event_samples;
                const auto n_events{ std::accumulate(events[j].begin(), events[j].end(), 0.0) };
                stats.event_total.add(n_events);
                if (n_events > 0.0)
                    ++stats.event_fraction_samples;
                for (std::size_t z{}; z < coordination_count; ++z)
                {
                    stats.events[z].add(events[j][z]);
                    if (n_events > 0.0)
                        stats.event_fraction[z].add(events[j][z] / n_events);
                }
                // Missing historical population data is not a zero observation.
                // Rounded zero-duration intervals have no known time weight.
                if (not complete_population or duration <= 0.0)
                    continue;
                ++stats.population_samples;
                const auto total{ std::accumulate(populations[j].begin(), populations[j].end(), 0.0) };
                stats.population_total.add(total / duration);
                if (total > 0.0)
                    ++stats.population_fraction_samples;
                for (std::size_t z{}; z < surface_classes; ++z)
                {
                    stats.population[z].add(populations[j][z] / duration);
                    if (total > 0.0)
                        stats.population_fraction[z].add(populations[j][z] / total);
                }
            }
        }

        Table::Row coordination_header()
        {
            Table::Row row{ "key:setup", "key:r111_lower/nm", "key:r111_upper/nm",
                "key:element", "population_samples", "population_fraction_samples",
                "event_samples", "event_fraction_samples", "population_total_median",
                "population_total_std_dev", "events_total_median", "events_total_std_dev" };
            for (std::size_t z{}; z < surface_classes; ++z)
                for (auto quantity : { "population", "population_fraction" })
                    for (auto statistic : { "median", "std_dev" })
                        row.push_back(std::format("z{}_{}_{}", z, quantity, statistic));
            for (std::size_t z{}; z < coordination_count; ++z)
                for (auto quantity : { "events", "event_fraction" })
                    for (auto statistic : { "median", "std_dev" })
                        row.push_back(std::format("z{}_{}_{}", z, quantity, statistic));
            return row;
        }

        void append_coordination(Table::Data& table, std::string const& setup,
            std::size_t index, double spacing, CoordinationBin const& bin)
        {
            for (std::size_t j{}; j < 2; ++j)
            {
                auto const& stats{ bin.species[j] };
                Table::Row row{ setup, scalar((index - 1) * spacing), scalar(index * spacing),
                    j == 0 ? "Ag" : "Au", std::format("{}", stats.population_samples),
                    std::format("{}", stats.population_fraction_samples), std::format("{}", stats.event_samples),
                    std::format("{}", stats.event_fraction_samples) };
                append_stats(row, stats.population_total);
                append_stats(row, stats.event_total);
                for (std::size_t z{}; z < surface_classes; ++z)
                {
                    append_stats(row, stats.population[z]);
                    append_stats(row, stats.population_fraction[z]);
                }
                for (std::size_t z{}; z < coordination_count; ++z)
                {
                    append_stats(row, stats.events[z]);
                    append_stats(row, stats.event_fraction[z]);
                }
                table.push_back(std::move(row));
            }
        }

        // First passage of volume-equivalent radius, not an average of unequal
        // KMC-step histories. A retreat never contributes an additional value.
        void add_amplitude(std::map<std::size_t, AmplitudeBin>& bins,
            std::vector<Point> const& points, double spacing)
        {
            if (points.empty() or not points.front().geometry)
                return;
            auto const& first{ *points.front().geometry };
            auto next{ static_cast<std::size_t>(std::ceil(first.rv / spacing)) };
            auto add = [&](double amplitude) {
                auto& bin{ bins[next++] };
                ++bin.samples;
                bin.amplitude.add(amplitude);
            };
            if (next * spacing == first.rv)
                add(first.excess);
            for (std::size_t i{ 1 }; i < points.size(); ++i)
            {
                auto const& a{ *points[i - 1].geometry };
                auto const& b{ *points[i].geometry };
                if (b.rv <= a.rv)
                    continue;
                while (next * spacing <= b.rv)
                {
                    auto const fraction{ (next * spacing - a.rv) / (b.rv - a.rv) };
                    add(std::lerp(a.excess, b.excess, fraction));
                }
            }
        }

        inline constexpr std::array<double, 8> amplitude_thresholds{
            0.15, 0.20, 0.25, 0.30, 1.0 / 3.0, 0.35, 0.40, 0.50
        };

        // Tiny per-replicate table retains maxima, outcomes, terminal references,
        // and first recorded amplitude crossings. These cannot be recovered from
        // the ensemble median. An absent crossing is empty, not zero.
        Table::Row summarize_replicate(std::string const& setup, std::string const& sample,
            std::string const& outcome, std::vector<Point> const& points)
        {
            Table::Row row{ setup, sample, outcome, std::format("{}", points.size()) };
            if (points.empty() or not points.front().geometry)
            {
                row.resize(row.size() + 6 + amplitude_thresholds.size());
                return row;
            }
            auto const& last{ points.back() };
            auto const peak{ std::ranges::max_element(points, {},
                [](Point const& p) { return p.geometry->excess; }) };
            Samples terminal;
            auto const tail{ std::min<std::size_t>(10, points.size()) };
            for (auto const& p : points | std::views::drop(points.size() - tail))
                terminal.add(p.geometry->excess);
            for (auto value : { peak->geometry->excess, peak->geometry->rv, peak->time,
                    last.geometry->rv, terminal.median(), last.time })
                row.push_back(scalar(value));
            for (auto threshold : amplitude_thresholds)
            {
                auto const hit{ std::ranges::find_if(points, [threshold](Point const& p) {
                    return p.geometry->excess >= threshold;
                }) };
                row.push_back(hit == points.end() ? std::string{} : scalar(hit->geometry->rv));
            }
            return row;
        }

        // Physical late time (no fitted time rescaling). Align arrested replicas
        // at their first passage of 95% of the terminal volume radius. The median
        // of the last ten recorded amplitudes is the terminal reference.
        void add_relaxation(std::map<double, RelaxationBin>& bins,
            std::vector<Point> const& points)
        {
            if (points.size() < 10 or not points.front().geometry)
                return;
            auto const radius{ points.back().geometry->rv };
            auto const start{ std::ranges::find_if(points, [radius](Point const& p) {
                return p.geometry->rv >= 0.95 * radius;
            }) };
            if (start == points.end() or start->time >= points.back().time)
                return;
            Samples terminal;
            for (auto const& p : points | std::views::drop(points.size() - 10))
                terminal.add(p.geometry->excess);
            auto const baseline{ terminal.median() };
            auto add = [&](double time, double amplitude, double r) {
                auto& bin{ bins[time] };
                ++bin.samples;
                bin.amplitude.add(amplitude - baseline);
                bin.radius.add(r / radius);
            };
            add(0.0, start->geometry->excess, start->geometry->rv);
            auto const duration{ points.back().time - start->time };
            auto right{ std::next(start) };
            // Ten common elapsed-time points per decade; no padding of short runs.
            for (int k{ 0 };; ++k)
            {
                auto const time{ std::pow(10.0, k / 10.0) };
                if (not std::isfinite(time) or time > duration)
                    break;
                // Work with differences so very large absolute times do not
                // round several elapsed-time requests onto the starting point.
                while (right != points.end() and right->time - start->time < time)
                    ++right;
                if (right == points.end())
                    break;
                auto const left{ std::prev(right) };
                auto const dt{ right->time - left->time };
                if (dt <= 0)
                    continue;
                auto const fraction{ (time - (left->time - start->time)) / dt };
                add(time, std::lerp(left->geometry->excess, right->geometry->excess, fraction),
                    std::lerp(left->geometry->rv, right->geometry->rv, fraction));
            }
        }
    }

    // Equal-replicate first-passage statistics; detailed exports remain optional.
    // Fit parameters are determined downstream from the retained source histories.
    void generate_pore_growth(std::filesystem::path const& campaign_path,
                                     double spacing, bool detailed)
    {
        physics::validate<physics::Domain::positive>(spacing);

        auto const output_path{ detailed ? campaign_path / "pore_growth" / "detailed" : campaign_path / "pore_growth" };
        std::filesystem::create_directories(output_path);
        utility::file::write<utility::file::Type::txt>(output_path / "settings",
            std::format("radius_spacing/nm = {:.17g}\nradius = mean directional support along <111>\n"
                "time = absolute simulation time/s\n"
                "population = physical-time average over previous-to-current snapshot interval; integrate over adjacent directional first passages before reducing replicates\n"
                "geometry = R^A = 3 * pore correlation length / 4; A = R^V / R^A - 1\n"
                "relaxation = arrested runs, first R^V >= 0.95 last valid R^V; subtract median A (last 10 valid snapshots)\n"
                "relaxation_grid = 0 s and 10 points per decade starting at 1 s; no extrapolation\n"
                "statistics = median and sample standard deviation; empty or nan indicates undefined quantities\n", spacing));

        auto const names{ labels() };
        Table::Row sample_header{ "key:setup", "key:sample", "step", "time/s", "r111/nm" };
        sample_header.insert(sample_header.end(), names.begin(), names.end());
        append_snapshot_header(sample_header);
        // The denser campaign can produce millions of rows. Stream raw snapshots
        // rather than holding the widened table in memory across all replicates.
        auto const temporary_samples{ output_path / "samples.csv.tmp" };
        std::ofstream samples;
        if (detailed)
        {
            samples.exceptions(std::ios::failbit | std::ios::badbit);
            samples.open(temporary_samples);
            write_row(samples, sample_header);
        }

        Table::Row passage_header{ "key:setup", "key:sample", "key:r111/nm", "time/s" };
        passage_header.insert(passage_header.end(), names.begin(), names.end());
        Table::Data passages{ std::move(passage_header) };

        Table::Row ensemble_header{ "key:setup", "key:r111/nm", "samples" };
        if (detailed)
            ensemble_header.push_back("time_mean/s");
        ensemble_header.insert(ensemble_header.end(), { "time_median/s", "time_std_dev/s" });
        for (auto const& name : names)
        {
            if (detailed)
                ensemble_header.push_back(name + "_mean");
            ensemble_header.push_back(name + "_median");
            ensemble_header.push_back(name + "_std_dev");
        }
        if (not detailed)
            ensemble_header.insert(ensemble_header.end(), { "Ag_total_median", "Ag_total_std_dev",
                "Y_samples", "Y_median", "Y_std_dev" });
        Table::Data ensemble{ std::move(ensemble_header) };
        Table::Data coordination{ coordination_header() };
        Table::Data amplitude{ { "key:setup", "key:rV/nm", "samples", "A_median", "A_std_dev" } };
        Table::Data relaxation{ { "key:setup", "key:elapsed_time/s", "samples",
            "a_median", "a_std_dev", "rV_over_last_median", "rV_over_last_std_dev" } };
        Table::Data summaries{ { "key:setup", "key:sample", "outcome", "snapshots",
            "A_max", "rV_peak/nm", "time_peak/s", "rV_last_valid/nm", "A_last10_median", "time_last_valid/s" } };
        for (auto threshold : amplitude_thresholds)
            summaries.front().push_back(std::format("rV_first_A_{:.6g}/nm", threshold));

        for (auto const& setup_path : utility::file::directories(campaign_path / "setups"))
        {
            auto const setup{ setup_path.filename().string() };
            auto const samples_path{ setup_path / "samples" };
            auto const replicates{ std::filesystem::is_directory(samples_path)
                ? utility::file::directories(samples_path)
                : std::vector<std::filesystem::path>{ setup_path } };

            std::map<std::size_t, Bin> bins;
            std::map<std::size_t, CoordinationBin> coordination_bins;
            std::map<std::size_t, AmplitudeBin> amplitude_bins;
            std::map<double, RelaxationBin> relaxation_bins;
            for (auto const& sample_path : replicates)
            {
                auto const sample{ sample_path == setup_path
                    ? std::string{ "0" } : sample_path.filename().string() };
                auto const points{ read_profile(sample_path) };

                if (detailed)
                {
                    for (auto const& point : points)
                    {
                        Table::Row row{ setup, sample, std::format("{}", point.step),
                            std::format("{:.17g}", point.time), std::format("{:.17g}", point.radius) };
                        for (auto value : point.values)
                            row.push_back(std::format("{:.0f}", value));
                        append_snapshot(row, point);
                        write_row(samples, row);
                    }
                }

                std::optional<Values> previous;
                std::optional<Crossing> previous_crossing;
                first_passages(points, spacing, [&](std::size_t index, double time, Values const& values, Crossing crossing) {
                    auto& bin{ bins[index] };
                    ++bin.samples;
                    bin.time.add(time);
                    if (not detailed)
                    {
                        auto const total{ std::accumulate(values.begin(), values.begin() + coordination_count, 0.0) };
                        bin.ag_total.add(total);
                        if (previous)
                        {
                            auto const delta9{ values[9] - (*previous)[9] };
                            if (delta9 > 0.0)
                            {
                                auto const delta{ total - std::accumulate(previous->begin(),
                                    previous->begin() + coordination_count, 0.0) };
                                bin.yield.add(delta / delta9);
                                ++bin.yield_samples;
                            }
                        }
                        previous = values;
                        if (previous_crossing)
                            add_coordination(coordination_bins[index], points, *previous_crossing, crossing);
                        previous_crossing = crossing;
                    }
                    Table::Row row{ setup, sample, std::format("{:.12g}", index * spacing),
                        std::format("{:.17g}", time) };
                    for (std::size_t j{}; j < values.size(); ++j)
                    {
                        bin.values[j].add(values[j]);
                        if (detailed)
                            row.push_back(std::format("{:.17g}", values[j]));
                    }
                    if (detailed)
                        passages.push_back(std::move(row));
                });

                if (not detailed)
                {
                    auto const outcome{ terminal_outcome(sample_path) };
                    summaries.push_back(summarize_replicate(setup, sample, outcome, points));
                    add_amplitude(amplitude_bins, points, spacing);
                    if (outcome == "arrested")
                        add_relaxation(relaxation_bins, points);
                }
            }

            for (auto const& [index, bin] : bins)
            {
                Table::Row row{ setup, std::format("{:.12g}", index * spacing),
                    std::format("{}", bin.samples) };
                auto append = [&](Samples const& values) {
                    if (detailed)
                    {
                        row.push_back(std::format("{:.17g}", values.mean()));
                        row.push_back(std::format("{:.17g}", values.median()));
                        row.push_back(std::format("{:.17g}", values.standard_deviation()));
                    }
                    else
                        append_stats(row, values);
                };
                append(bin.time);
                for (auto const& values : bin.values)
                    append(values);
                if (not detailed)
                {
                    append_stats(row, bin.ag_total);
                    row.push_back(std::format("{}", bin.yield_samples));
                    append_stats(row, bin.yield);
                }
                ensemble.push_back(std::move(row));
            }
            for (auto const& [index, bin] : coordination_bins)
                append_coordination(coordination, setup, index, spacing, bin);
            for (auto const& [index, bin] : amplitude_bins)
            {
                Table::Row row{ setup, scalar(index * spacing), std::format("{}", bin.samples) };
                append_stats(row, bin.amplitude);
                amplitude.push_back(std::move(row));
            }
            for (auto const& [time, bin] : relaxation_bins)
            {
                Table::Row row{ setup, scalar(time), std::format("{}", bin.samples) };
                append_stats(row, bin.amplitude);
                append_stats(row, bin.radius);
                relaxation.push_back(std::move(row));
            }
        }

        if (detailed)
        {
            samples.close();
            std::filesystem::rename(temporary_samples, output_path / "samples.csv");
            Table{ std::move(passages) }.write(output_path / "first_passages");
        }
        else
        {
            Table{ std::move(coordination) }.write(output_path / "population_ensemble");
            Table{ std::move(amplitude) }.write(output_path / "amplitude_ensemble");
            Table{ std::move(relaxation) }.write(output_path / "relaxation_ensemble");
            Table{ std::move(summaries) }.write(output_path / "replicates");
            // Preserve the small campaign metadata, not the observation histories.
            for (auto name : { "setups.csv", "samples.csv", "regimes.csv", "campaign.txt",
                    "provenance.txt", "observer_settings.txt", "observer_resolution.csv" })
            {
                auto const source{ campaign_path / name };
                auto const destination{ output_path / (std::string_view{ name } == "samples.csv"
                    ? "sample_metadata.csv" : name) };
                if (std::filesystem::is_regular_file(source))
                    std::filesystem::copy_file(source, destination,
                        std::filesystem::copy_options::overwrite_existing);
            }
        }
        Table{ std::move(ensemble) }.write(output_path / "ensemble");
    }

    void process_pore_growth(std::filesystem::path const& path)
    {
        dealloying::postprocess::summarize_regimes(path);
        generate_pore_growth(path, 0.1, false);
    }
}
