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
