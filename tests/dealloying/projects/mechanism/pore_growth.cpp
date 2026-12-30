#include "dealloying/projects/mechanism/postprocess/pore_growth.h"
#include "utility/csv.h"
#include "utility/file.h"

#include <algorithm>
#include <array>
#include <format>
#include <ranges>
#include <stdexcept>
#include <string_view>
#include <initializer_list>
#include <utility>

#include <boost/ut.hpp>
#include <cmath>
#include <filesystem>
#include <numbers>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace study::dealloying::project::mechanism::postprocess;
    using utility::csv::Table;

    // Read the public CSV output independently of the postprocessor's helpers.
    std::size_t column(Table::Row const& header, std::string_view name)
    {
        auto const it{ std::ranges::find(header, name) };
        if (it == header.end())
            throw std::runtime_error{ std::format("Missing output column '{}'.", name) };
        return static_cast<std::size_t>(it - header.begin());
    }

    template <class T_>
    T_ number(std::string_view field)
    {
        auto const value{ utility::csv::parse<T_>(field) };
        if (not value)
            throw std::runtime_error{ std::format("Invalid output field '{}'.", field) };
        return *value;
    }

    struct TemporaryCampaign
    {
        std::filesystem::path path{ utility::file::create_unique_directory(
            std::filesystem::temp_directory_path(), "kinetalis_pore_growth_test") };

        ~TemporaryCampaign()
        {
            std::error_code ec;
            std::filesystem::remove_all(path, ec);
        }
    };

    struct Snapshot
    {
        unsigned step;
        double time, radius;
        unsigned accepted, active;
    };

    void write_profile(std::filesystem::path const& path,
        std::initializer_list<Snapshot> snapshots)
    {
        using utility::file::write;
        using enum utility::file::Type;
        Table::Data extent{ { "key:step", "time/s", "valid",
            "r_111_ppp/nm", "r_111_ppm/nm", "r_111_pmp/nm", "r_111_pmm/nm",
            "r_111_mpp/nm", "r_111_mpm/nm", "r_111_mmp/nm", "r_111_mmm/nm" } };
        std::size_t index{};
        for (auto const& snapshot : snapshots)
        {
            Table::Row row{ std::format("{}", snapshot.step),
                std::format("{}", snapshot.time), "1" };
            row.insert(row.end(), 8, std::format("{}", snapshot.radius));
            extent.push_back(std::move(row));
            auto const filename{ std::format("{:06} step_{}.csv", index++, snapshot.step) };
            for (auto const& [outcome, count] : {
                std::pair{ "accepted", snapshot.accepted },
                std::pair{ "active", snapshot.active } })
            {
                std::string text{ "key:event,key:element,key:coordination,key:details,count\n" };
                if (count)
                {
                    text += std::format("dissolution,Ag,9,,{}\n", count);
                    text += std::format("diffusion,Au,6,,{}\n", 2 * count);
                    // Multiple descriptors in the same coordination class must be summed.
                    text += std::format("diffusion,Au,6,other,{}\n", count);
                }
                write<csv>(path / "kinetic_statistics" / outcome / filename, text);
            }
        }
        // Invalid geometry must truncate the profile without requesting count files.
        Table::Row invalid{ "999", "999", "0" };
        invalid.resize(11);
        extent.push_back(std::move(invalid));
        Table{ std::move(extent) }.write(path / "pore_extent");
    }

    void write_synchronized_histories(std::filesystem::path const& path, bool mismatched = false)
    {
        using utility::file::write;
        using enum utility::file::Type;
        // FCC lattice volume = 1000 * 0.2^3 / sqrt(2) nm^3.
        write<txt>(path / "geometry", "Site count = 1000\nNearest neighbor distance = 0.2 nm\n");
        write<csv>(path / "phases",
            "key:step,time/s,pore_fraction,pore_correlation_length/nm\n"
            "0,0,0.001,0.1\n"
            "10,4,0.011,0.4\n"
            "10,6,0.011,0.4\n"
            "20,6,0.021,0.5\n"
            "30,6,0.025,0.55\n"
            "40,8,0.031,0.6\n"
            "999,999,0.9,1\n");
        Table::Data populations{ { "key:step", "time/s" } };
        for (auto element : { "Ag", "Au" })
            for (unsigned z{}; z < 12; ++z)
                populations.front().push_back(std::format("{}_{}", element, z));
        auto add_population = [&](unsigned step, double time, double ag9, double au6) {
            Table::Row row{ std::format("{}", step), std::format("{}", time) };
            row.resize(26, "0");
            row[2 + 9] = std::format("{}", ag9);
            row[2 + 12 + 6] = std::format("{}", au6);
            populations.push_back(std::move(row));
        };
        add_population(10, mismatched ? 3.0 : 4.0, 5.5, 3.0);
        add_population(10, 6.0, 7.0, 4.5);
        // Positive residence can round to the same exported time (step 20).
        add_population(20, 6.0, 8.0, 5.0);
        // Step 30 has no population record; the next positive-time row must still match.
        add_population(40, 8.0, 9.0, 6.0);
        Table{ std::move(populations) }.write(path / "site_population" / "time_weighted_site_count");
    }

    ut::suite<"dealloying.pore_growth"> pore_growth_tests = [] {
        "first passages interpolate time and counts once per replicate and do not extrapolate"_test = [] {
            TemporaryCampaign campaign;
            auto const samples{ campaign.path / "setups" / "0" / "samples" };
            write_profile(samples / "0", {
                { 0, 0, 0, 0, 0 },
                { 10, 4, 1, 10, 4 },
                { 20, 8, 0.5, 20, 6 },
                { 30, 14, 2, 32, 12 } });
            write_profile(samples / "1", {
                { 0, 0, 0, 0, 0 },
                { 10, 6, 1, 14, 8 } });

            generate_pore_growth(campaign.path, 0.5, true);
            auto const root{ campaign.path / "pore_growth" / "detailed" };
            auto const raw{ utility::csv::Reader(root / "samples").read() };
            auto const passages{ utility::csv::Reader(root / "first_passages").read() };
            auto const ensemble{ utility::csv::Reader(root / "ensemble").read() };
            ut::expect(raw.rows_match_header() and passages.rows_match_header() and ensemble.rows_match_header());
            ut::expect(raw.size() == 7u);
            auto const& h{ raw.front() };
            ut::expect(raw[2][column(h, "rV/nm")].empty());
            ut::expect(raw[2][column(h, "Ag9_time_weighted_sites")].empty());
            ut::expect(number<unsigned>(raw[2][column(h, "Au6_accepted")]) == 30u);
            ut::expect(number<unsigned>(raw[2][column(h, "Au6_active")]) == 12u);
            ut::expect(number<unsigned>(raw[2][column(h, "Au5_accepted")]) == 0u);
            ut::expect(passages.size() == 9u);
            ut::expect(ensemble.size() == 6u);

            auto const& p{ passages.front() };
            std::size_t matched{};
            for (auto const& row : passages | std::views::drop(1))
            {
                auto const r{ number<double>(row[column(p, "key:r111/nm")]) };
                auto const time{ number<double>(row[column(p, "time/s")]) };
                auto const n9{ number<double>(row[column(p, "Ag9")]) };
                auto const m9{ number<double>(row[column(p, "Ag9_active")]) };
                if (row[1] == "0" and r == 0.5)
                {
                    ++matched;
                    ut::expect(time == 2.0 and n9 == 5.0 and m9 == 2.0);
                }
                if (row[1] == "0" and r == 1.5)
                {
                    ++matched;
                    ut::expect(time == 12.0 and n9 == 28.0 and m9 == 10.0);
                }
                if (row[1] == "1")
                    ut::expect(r <= 1.0);
            }
            ut::expect(matched == 2u);
            auto const& e{ ensemble.front() };
            for (auto const& row : ensemble | std::views::drop(1))
            {
                auto const r{ number<double>(row[column(e, "key:r111/nm")]) };
                auto const n{ number<unsigned>(row[column(e, "samples")]) };
                ut::expect(n == (r <= 1.0 ? 2u : 1u));
                if (r == 1.0)
                {
                    ut::expect(number<double>(row[column(e, "time_mean/s")]) == 5.0);
                    ut::expect(number<double>(row[column(e, "time_median/s")]) == 5.0);
                    ut::expect(std::abs(number<double>(row[column(e, "time_std_dev/s")])
                        - std::sqrt(2.0)) < 1e-12);
                    ut::expect(number<double>(row[column(e, "Ag9_mean")]) == 12.0);
                    ut::expect(number<double>(row[column(e, "Ag9_active_mean")]) == 6.0);
                }
            }
            ut::expect(std::filesystem::exists(root / "settings.txt"));
        };
        "compact campaign output keeps equal-weight statistics and leaves native histories intact"_test = [] {
            TemporaryCampaign campaign;
            auto const samples{ campaign.path / "setups" / "0" / "samples" };
            for (auto sample : { "0", "1", "2" })
            {
                auto const path{ samples / sample };
                write_profile(path, {
                    { 0, 0, 0.1, 0, 0 }, { 10, 2, 0.2, 1, 1 },
                    { 20, 4, 0.3, 2, 2 }, { 30, 6, 0.4, 3, 3 },
                    { 40, 8, 0.5, 4, 4 }, { 50, 10, 0.6, 5, 5 },
                    { 60, 12, 0.7, 6, 6 }, { 70, 14, 0.8, 7, 7 },
                    { 80, 16, 0.9, 8, 8 }, { 90, 18, 1.0, 9, 9 },
                    { 100, 20, 1.1, 10, 10 }, { 110, 22, 1.2, 11, 11 } });
                using utility::file::write;
                using enum utility::file::Type;
                write<txt>(path / "geometry", "Site count = 1000\nNearest neighbor distance = 0.2 nm\n");
                auto const extent{ utility::csv::Reader(path / "pore_extent").read() };
                Table::Data phases{ { "key:step", "time/s", "pore_fraction", "pore_correlation_length/nm" } };
                for (std::size_t i{ 1 }; i < extent.size(); ++i)
                {
                    auto const f{ 0.04 * i / 12.0 };
                    auto const v{ f * 1000 * 0.2 * 0.2 * 0.2 / std::sqrt(2.0) };
                    auto const rv{ std::cbrt(3.0 * v / (4.0 * std::numbers::pi)) };
                    auto const length{ rv / (1.25 * 0.75) };
                    phases.push_back({ extent[i][0], extent[i][1],
                        std::format("{:.17g}", f), std::format("{:.17g}", length) });
                }
                Table{ std::move(phases) }.write(path / "phases");
                write<csv>(path / "regimes", std::format("key:condition,step,time/s\n{},110,22\n",
                    std::string_view{ sample } == "2" ? "porous" : "arrested"));
            }
            generate_pore_growth(campaign.path, 0.05);
            auto const root{ campaign.path / "pore_growth" };
            auto const growth{ utility::csv::Reader(root / "ensemble").read() };
            auto const amplitude{ utility::csv::Reader(root / "amplitude_ensemble").read() };
            auto const relaxation{ utility::csv::Reader(root / "relaxation_ensemble").read() };
            auto const summaries{ utility::csv::Reader(root / "replicates").read() };
            ut::expect(growth.rows_match_header() and amplitude.rows_match_header()
                and relaxation.rows_match_header() and summaries.rows_match_header());
            ut::expect(growth.size() > 2u and amplitude.size() > 2u and relaxation.size() > 2u);
            ut::expect(summaries.size() == 4u);
            ut::expect(std::ranges::find(growth.front(), "Ag9_mean") == growth.front().end());
            for (auto const& row : growth | std::views::drop(2))
            {
                ut::expect(number<unsigned>(row[column(growth.front(), "samples")]) == 3u);
                ut::expect(number<double>(row[column(growth.front(), "Y_median")]) == 1.0);
            }
            for (auto const& row : amplitude | std::views::drop(1))
            {
                ut::expect(number<unsigned>(row[2]) == 3u);
                ut::expect(std::abs(number<double>(row[3]) - 0.25) < 1e-12);
                ut::expect(std::abs(number<double>(row[4])) < 1e-12);
            }
            ut::expect(number<double>(relaxation[1][1]) == 0.0);
            for (auto const& row : relaxation | std::views::drop(1))
            {
                ut::expect(number<unsigned>(row[2]) == 2u);
                ut::expect(std::abs(number<double>(row[3])) < 1e-12);
            }
            ut::expect(summaries[3][column(summaries.front(), "outcome")] == "porous");
            ut::expect(not summaries[1][column(summaries.front(), "rV_first_A_0.2/nm")].empty());
            ut::expect(summaries[1][column(summaries.front(), "rV_first_A_0.4/nm")].empty());
            ut::expect(not std::filesystem::exists(root / "samples.csv"));
            ut::expect(not std::filesystem::exists(root / "first_passages.csv"));
            ut::expect(not std::filesystem::exists(root / "compact"));
            // An explicit detailed export is isolated and must not replace the ensemble.
            generate_pore_growth(campaign.path, 0.05, true);
            ut::expect(std::filesystem::exists(root / "detailed" / "samples.csv"));
            ut::expect(std::filesystem::exists(root / "detailed" / "first_passages.csv"));
            auto const retained{ utility::csv::Reader(root / "ensemble").read() };
            ut::expect(retained.front() == growth.front());
            ut::expect(retained.size() == growth.size());
            ut::expect(std::filesystem::exists(samples / "0" / "pore_extent.csv"));
            ut::expect(std::filesystem::exists(samples / "0" / "phases.csv"));
        };
        "compact coordination statistics use residence weights and equal replicate weights"_test = [] {
            TemporaryCampaign campaign;
            auto const root{ campaign.path / "setups" / "0" / "samples" };
            write_profile(root / "0", {
                { 0, 0, 0, 0, 0 }, { 10, 2, 0.5, 2, 1 },
                { 20, 4, 0.25, 4, 1 }, { 30, 8, 1, 10, 2 } });
            write_profile(root / "1", {
                { 0, 0, 0, 0, 0 }, { 10, 6, 0.5, 10, 1 },
                { 20, 14, 2.5, 50, 2 } });
            // Historical trajectory: no population observer, but accepted events exist.
            write_profile(root / "2", {
                { 0, 0, 0, 0, 0 }, { 10, 4, 1, 5, 1 } });

            auto write_populations = [&](std::string const& sample,
                std::initializer_list<std::array<unsigned, 4>> records, unsigned ag8) {
                Table::Data table{ { "key:step", "time/s" } };
                for (auto element : { "Ag", "Au" })
                    for (unsigned z{}; z < 12; ++z)
                        table.front().push_back(std::format("{}_{}", element, z));
                for (auto const& record : records)
                {
                    auto const [step, time, ag9, au6]{ record };
                    Table::Row row{ std::format("{}", step), std::format("{}", time) };
                    row.resize(26, "0");
                    row[2 + 8] = std::format("{}", ag8);
                    row[2 + 9] = std::format("{}", ag9);
                    row[2 + 12 + 6] = std::format("{}", au6);
                    table.push_back(std::move(row));
                }
                Table{ std::move(table) }.write(root / sample / "site_population" / "time_weighted_site_count");
            };
            write_populations("0", { {10, 2, 2, 4}, {20, 4, 6, 4}, {30, 8, 6, 4} }, 5);
            write_populations("1", { {10, 6, 10, 8}, {20, 14, 14, 8} }, 1);

            generate_pore_growth(campaign.path, 1.0, false);
            auto const table{ utility::csv::Reader(campaign.path / "pore_growth" / "population_ensemble").read() };
            ut::expect(table.rows_match_header() and table.size() == 5u);
            auto const& h{ table.front() };
            auto field = [&](std::size_t row, std::string_view name) {
                return table[row][column(h, name)];
            };
            auto value = [&](std::size_t row, std::string_view name) {
                return number<double>(field(row, name));
            };
            // 0..1 nm: 5 and 11 Ag9 sites, not a time-pooled histogram.
            // Sample 0 includes the retreat; sample 1 splits the long interval.
            ut::expect(field(1, "key:element") == "Ag");
            ut::expect(value(1, "key:r111_lower/nm") == 0.0);
            ut::expect(value(1, "key:r111_upper/nm") == 1.0);
            ut::expect(value(1, "population_samples") == 2.0);
            ut::expect(value(1, "population_fraction_samples") == 2.0);
            ut::expect(value(1, "z9_population_median") == 8.0);
            ut::expect(std::abs(value(1, "z9_population_std_dev") - std::sqrt(18.0)) < 1e-12);
            ut::expect(std::abs(value(1, "z9_population_fraction_median") -
                (0.5 + 11.0 / 12.0) / 2.0) < 1e-12);
            ut::expect(value(1, "event_samples") == 3.0);
            ut::expect(value(1, "z9_events_median") == 10.0);
            ut::expect(value(1, "z9_event_fraction_median") == 1.0);
            ut::expect(field(2, "key:element") == "Au");
            ut::expect(value(2, "z6_population_median") == 6.0);
            ut::expect(value(2, "z6_events_median") == 30.0);
            // 1..2 nm: only one replicate reaches this bin; never extrapolate.
            ut::expect(value(3, "population_samples") == 1.0);
            ut::expect(value(3, "z9_population_median") == 14.0);
            ut::expect(field(3, "z9_population_std_dev").empty());
            ut::expect(value(3, "event_samples") == 1.0);
            ut::expect(value(3, "z9_events_median") == 20.0);
        };
        "synchronized snapshots retain geometry and interval populations without interpolation"_test = [] {
            TemporaryCampaign campaign;
            auto const path{ campaign.path / "setups" / "0" / "samples" / "0" };
            write_profile(path, {
                { 0, 0, 0, 0, 0 },
                { 10, 4, 1, 10, 4 },
                { 10, 6, 1, 10, 5 },
                { 20, 6, 2, 20, 6 },
                { 30, 6, 2.2, 24, 7 },
                { 40, 8, 2.5, 30, 8 } });
            auto extent{ utility::csv::Reader(path / "pore_extent").read() };
            extent.mutable_data()[2][column(extent.front(), "r_111_ppp/nm")] = "1.25";
            extent.mutable_data()[2][column(extent.front(), "r_111_mmm/nm")] = "0.75";
            extent.write(path / "pore_extent");
            write_synchronized_histories(path);
            generate_pore_growth(campaign.path, 0.5, true);
            auto const root{ campaign.path / "pore_growth" / "detailed" };
            auto const raw{ utility::csv::Reader(root / "samples").read() };
            auto const& h{ raw.front() };
            auto value = [&](std::size_t i, std::string_view name) {
                return number<double>(raw[i][column(h, name)]);
            };
            ut::expect(raw.rows_match_header() and raw.size() == 7u);
            auto const volume{ 11 * 0.2 * 0.2 * 0.2 / std::sqrt(2.0) };
            auto const rv{ std::cbrt(3.0 * volume / (4.0 * std::numbers::pi)) };
            ut::expect(std::abs(value(2, "pore_volume/nm^3") - volume) < 1e-12);
            ut::expect(std::abs(value(2, "rV/nm") - rv) < 1e-12);
            ut::expect(std::abs(value(2, "rA/nm") - 0.3) < 1e-12);
            ut::expect(std::abs(value(2, "A") - (rv / 0.3 - 1.0)) < 1e-12);
            ut::expect(std::abs(value(2, "pore_area/nm^2") - 3.0 * volume / 0.3) < 1e-12);
            ut::expect(value(2, "r_111_ppp/nm") == 1.25);
            ut::expect(value(2, "r_111_mmm/nm") == 0.75);
            ut::expect(value(2, "r111/nm") == 1.0);
            ut::expect(raw[1][column(h, "surface_time_weighted_sites")].empty());
            ut::expect(value(2, "Ag9_time_weighted_sites") == 5.5);
            ut::expect(value(2, "Au6_time_weighted_sites") == 3.0);
            ut::expect(value(2, "surface_time_weighted_sites") == 8.5);
            // Same accepted step, different physical time: distinct snapshots.
            ut::expect(value(3, "surface_time_weighted_sites") == 11.5);
            // A present population row must be retained, even for equal exported time.
            ut::expect(value(4, "surface_time_weighted_sites") == 13.0);
            // An omitted zero-residence interval is blank, not zero or carried forward.
            ut::expect(raw[5][column(h, "surface_time_weighted_sites")].empty());
            ut::expect(value(6, "surface_time_weighted_sites") == 15.0);
            auto const passages{ utility::csv::Reader(root / "first_passages").read() };
            ut::expect(std::ranges::find(passages.front(), "Ag9_time_weighted_sites") == passages.front().end());
            write_synchronized_histories(path, true);
            ut::expect(ut::throws<std::runtime_error>([&] {
                generate_pore_growth(campaign.path, 0.5, true);
            }));
        };
    };
}
