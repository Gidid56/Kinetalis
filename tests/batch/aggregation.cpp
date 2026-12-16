#include "batch/campaign.h"
#include "utility/csv.h"
#include "utility/file.h"

#include <boost/ut.hpp>
#include <cmath>
#include <filesystem>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    struct TemporaryCampaign
    {
        std::filesystem::path path{
            utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_aggregation_test")
        };

        ~TemporaryCampaign()
        {
            std::error_code ec;
            std::filesystem::remove_all(path, ec);
        }
    };

    ut::suite<"batch.aggregation"> aggregation_tests = [] {
        "merge preserves dotted keys and summary counts"_test = [] {
            TemporaryCampaign campaign;
            using utility::file::write;
            using enum utility::file::Type;
            write<csv>(campaign.path / "dotted.name", "header\n");
            utility::file::append<csv>(campaign.path / "dotted.name.csv", "value\n");
            ut::expect(utility::csv::Reader(campaign.path / "dotted.name").read()[1][0] == "value");
            write<csv>(campaign.path / "setups", "setup,description\n0,first\n");
            write<csv>(campaign.path / "setups" / "0" / "test",
                "key:condition,samples\n0.5,2\n0.7,3\nsample,4\nsample.csv,5\n");

            batch::campaign::merge(campaign.path, "test");
            auto const root{ campaign.path / "test" };
            ut::expect(utility::file::recursive_files(root, csv).size() == 4u);
            for (auto const& [key, count] : std::initializer_list<std::pair<std::string, std::string>>{
                    {"0.5", "2"}, {"0.7", "3"}, {"sample", "4"}, {"sample.csv", "5"}})
            {
                auto const table{ utility::csv::Reader(root / (key + ".csv")).read() };
                ut::expect(table[1][2] == count);
            }
            ut::expect(utility::csv::Reader(root / "0.5").read()[1][2] == "2");
            batch::campaign::summarize(campaign.path, "test");
            auto const summary{ utility::csv::Reader(root).read() };
            ut::expect(summary.front() == utility::csv::Table::Row{
                "key:setup_index", "description", "0.5", "0.7", "sample", "sample.csv" });
            ut::expect(summary[1] == utility::csv::Table::Row{ "0", "first", "2", "3", "4", "5" });
        };

        "summary rejects malformed tables"_test = [] {
            TemporaryCampaign campaign;
            using utility::file::write;
            using enum utility::file::Type;
            write<csv>(campaign.path / "setups", "setup,description\n0,first\n");
            for (auto text : { "", "description,samples\nfirst,1\n", "key:setup_index\n0\n",
                    "key:setup_index,samples\n0\n", "key:setup_index,samples\na,1\n",
                    "key:setup_index,samples\n1,1\n", "key:setup_index,samples\n0,invalid\n",
                    "key:setup_index,samples\n0,1\n0,2\n" })
            {
                write<csv>(campaign.path / "test" / "bad", text);
                ut::expect(ut::throws<std::runtime_error>([&] {
                    batch::campaign::summarize(campaign.path, "test");
                }));
            }
        };

        "undefined measurements propagate without affecting other columns"_test = [] {
            TemporaryCampaign campaign;
            auto const setup{ campaign.path / "setups" / "0" };
            auto const samples{ setup / "samples" };
            using utility::file::write;
            using enum utility::file::Type;
            write<csv>(samples / "0" / "acceptance",
                "key:attempt,sweeps,acceptance\n0,0,nan\n10,1,0.2\n20,2,nan\n");
            write<csv>(samples / "1" / "acceptance",
                "key:attempt,sweeps,acceptance\n0,0,nan\n10,1,0.8\n20,2,0.5\n");

            batch::campaign::aggregate(campaign.path);

            auto const table{ utility::csv::Reader(setup / "acceptance").read() };
            ut::expect(table.size() == 4u);
            for (auto const& row : table | std::views::drop(1))
            {
                ut::expect(row[1] == "2");
                const auto attempt{ utility::csv::parse<int>(row[0]).value() };
                ut::expect(utility::csv::parse<double>(row[2]).value() == attempt / 10.0);
                if (attempt == 10)
                {
                    ut::expect(std::abs(utility::csv::parse<double>(row[5]).value() - 0.5) < 1e-12);
                    ut::expect(std::abs(utility::csv::parse<double>(row[6]).value() - 0.5) < 1e-12);
                }
                else
                    for (std::size_t column{5}; column < 8; ++column)
                        ut::expect(std::isnan(utility::csv::parse<double>(row[column]).value()));
            }
        };

        "sparse kinetic counts include zero but not missing snapshots"_test = [] {
            TemporaryCampaign campaign;
            auto const setup{ campaign.path / "setups" / "0" };
            auto const samples{ setup / "samples" };
            auto const relative{ std::filesystem::path{
                "kinetic_statistics/accepted/000001 step_100.csv"
            } };
            using utility::file::write;
            using enum utility::file::Type;
            write<csv>(samples / "0" / relative, "key:class,count\nAg9,12\n");
            write<csv>(samples / "1" / relative, "key:class,count\n");
            write<csv>(samples / "2" / relative, "key:class,count\nAg7,6\nAg9,3\n");
            std::filesystem::create_directories(samples / "3");

            // An ordinary dataset must retain its existing missing-key semantics.
            write<csv>(samples / "0" / "regimes", "key:condition,value\nbifurcated,1\n");
            write<csv>(samples / "1" / "regimes", "key:condition,value\n");

            batch::campaign::aggregate(campaign.path);

            auto const counts{ utility::csv::Reader(setup / relative).read() };
            ut::expect(counts.size() == 3u);
            for (auto const& row : counts | std::views::drop(1))
            {
                auto const ag9{ row[0] == "Ag9" };
                ut::expect(row[0] == "Ag9" or row[0] == "Ag7");
                ut::expect(row[1] == "3");
                ut::expect(utility::csv::parse<double>(row[2]).value() == (ag9 ? 5.0 : 2.0));
                ut::expect(utility::csv::parse<double>(row[3]).value() == (ag9 ? 3.0 : 0.0));
                auto const sd{ utility::csv::parse<double>(row[4]).value() };
                ut::expect(std::abs(sd - std::sqrt(ag9 ? 39.0 : 12.0)) < 1e-12);
            }

            auto const regimes{ utility::csv::Reader(setup / "regimes").read() };
            ut::expect(regimes.size() == 2u);
            ut::expect(regimes[1][1] == "1");
            ut::expect(regimes[1][2] == "1");
        };
    };
}
