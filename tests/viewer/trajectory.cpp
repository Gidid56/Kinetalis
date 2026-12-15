#include "viewer/microstate/atomic_record.h"

#include <array>
#include <limits>
#include <type_traits>
#include <boost/ut.hpp>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace lattice;
    using namespace viewer::atomic;
    using enum chemistry::Element;

    static_assert(sizeof(Record) == 12);
    static_assert(std::same_as<Record::Index, std::uint32_t>);

    Microstate make_crystal()
    {
        using enum math::Axis;
        Microstate crystal{ Specification{
            .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
            .scale = Parameters::all(1600_pm),
            .periodic_boundaries = x | y | z
        } };
        crystal.fill(Au);
        return crystal;
    }

    void expect_same_state(Microstate const& actual, Microstate const& expected)
    {
        ut::expect(actual.size() == expected.size());
        for (auto site : actual.sites())
        {
            auto const reference{ expected.site(site.index()) };
            ut::expect(site.element() == reference.element());
            ut::expect(site.coordination() == reference.coordination());
        }
    }

    ut::suite<"viewer.trajectory"> trajectory_tests = [] {
        "trajectory history rejects zero capacity"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] { viewer::TrajectoryHistory<unsigned> history{0}; }));
        };

        "trajectory capture rejects indices exceeding 32 bits"_test = [] {
            if constexpr (std::numeric_limits<Index>::digits > 32)
            {
                auto crystal{make_crystal()};
                std::array<Index, 1> const sites{
                    static_cast<Index>(std::uint64_t{1} << 32)};
                ut::expect(ut::throws<std::out_of_range>([&] {
                    (void)Record::capture(sites, crystal, false);
                }));
            }
        };

        "trajectory capacity is validated once against lattice size"_test = [] {
            Record::validate_size(0);
            Record::validate_size(1);
            if constexpr (std::numeric_limits<std::size_t>::digits > 32)
            {
                const auto capacity{static_cast<std::size_t>(std::uint64_t{1} << 32)};
                Record::validate_size(capacity);
                ut::expect(ut::throws<std::out_of_range>([&] {
                    Record::validate_size(capacity + 1);
                }));
            }
        };

        "one-site and two-site changes replay exactly in both directions"_test = [] {
            auto live{ make_crystal() };
            auto const destination{ (*live.neighbors(live.site(0)).begin()).index() };
            auto const initial{ live };
            std::array<Index, 1> const single{ destination };
            auto dissolution{ Record::capture(single, live, false) };
            live.set_element(destination, none);
            dissolution.finish(live);
            auto const dissolved{ live };

            std::array<Index, 2> const pair{ 0, destination };
            auto diffusion{ Record::capture(pair, live, true) };
            live.exchange(0, destination);
            diffusion.finish(live);
            auto const diffused{ live };

            // A change of species without changing occupancy is reversible too.
            std::array<Index, 1> const source{ destination };
            auto substitution{ Record::capture(source, live, false) };
            live.set_element(destination, Ag);
            substitution.finish(live);
            auto const final{ live };

            ut::expect(not dissolution.moves_atom());
            ut::expect(diffusion.moves_atom());
            ut::expect(diffusion.sites()[0] == 0u);
            ut::expect(diffusion.sites()[1] == destination);

            auto replay{ final };
            substitution.apply(replay);
            expect_same_state(replay, diffused);
            diffusion.apply(replay);
            expect_same_state(replay, dissolved);
            dissolution.apply(replay);
            expect_same_state(replay, initial);

            dissolution.apply(replay);
            expect_same_state(replay, dissolved);
            diffusion.apply(replay);
            expect_same_state(replay, diffused);
            substitution.apply(replay);
            expect_same_state(replay, final);
            expect_same_state(live, final);
        };

        "rolling history retains an exact bounded window across blocks"_test = [] {
            viewer::TrajectoryHistory<unsigned> history{3};
            const auto end = history.block_size + 4;
            for (std::size_t i{}; i < end; ++i)
            {
                history.prepare_append();
                history.append(static_cast<unsigned>(i));
            }
            ut::expect(history.size() == std::size_t{3});
            ut::expect(history.first() == end - 3);
            ut::expect(history.end() == end);
            ut::expect(history[history.first()] == static_cast<unsigned>(end - 3));
            ut::expect(history[end - 1] == static_cast<unsigned>(end - 1));
        };

        "compact history keeps records across block boundaries"_test = [] {
            auto crystal{ make_crystal() };
            std::array<Index, 1> const first{ 0 }, second{ 1 };
            auto a{ Record::capture(first, crystal, false) };
            crystal.set_element(0, Ag);
            a.finish(crystal);
            auto b{ Record::capture(second, crystal, false) };
            crystal.set_element(1, none);
            b.finish(crystal);

            viewer::TrajectoryHistory<Record> history;
            constexpr auto boundary{ viewer::TrajectoryHistory<Record>::block_size };
            for (std::size_t i{}; i <= boundary; ++i)
            {
                history.prepare_append();
                history.prepare_append(); // preparation alone does not commit an event
                ut::expect(history.size() == i);
                history.append(i == boundary ? b : a);
            }
            ut::expect(history.size() == boundary + 1);
            ut::expect(history[0].sites()[0] == 0u);
            ut::expect(history[boundary - 1].sites()[0] == 0u);
            ut::expect(history[boundary].sites()[0] == 1u);
            history[boundary].apply(crystal);
            ut::expect(crystal.element(1) == Au);
            history[boundary - 1].apply(crystal);
            ut::expect(crystal.element(0) == Au);
        };
    };
}
