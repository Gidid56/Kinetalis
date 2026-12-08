#include "viewer/trajectory_record.h"

#include <array>
#include <boost/ut.hpp>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace lattice;
    using namespace viewer::detail;
    using enum chemistry::Element;

    viewer::Atomic make_crystal()
    {
        Geometry geometry{ UnitCell::conventional<Bravais::cF>(400_pm) };
        geometry.scale_shape(Parameters::all(1600_pm));
        using enum math::Axis;
        geometry.set_periodic_boundaries(x | y | z);
        geometry.construct_sites();
        geometry.construct_neighbor_list();
        viewer::Atomic crystal{ std::move(geometry) };
        crystal.fill(Au);
        crystal.mark_pristine();
        return crystal;
    }

    void expect_same_state(viewer::Atomic const& actual, viewer::Atomic const& expected)
    {
        ut::expect(actual.size() == expected.size());
        for (auto site : actual.sites())
        {
            auto const reference{ expected.site(site.index()) };
            ut::expect(site.element() == reference.element());
            ut::expect(site.is_pristine() == reference.is_pristine());
            ut::expect(site.coordination() == reference.coordination());
        }
    }

    ut::suite<"viewer.trajectory"> trajectory_tests = [] {
        "one-site and two-site changes replay exactly in both directions"_test = [] {
            auto live{ make_crystal() };
            auto const destination{ (*live.neighbors(live.site(0)).begin()).index() };
            auto const initial{ live };
            std::array<Index, 1> const single{ destination };
            auto dissolution{ TrajectoryRecord::capture(single, live, false) };
            live.set_element(destination, none);
            dissolution.finish(live);
            auto const dissolved{ live };

            std::array<Index, 2> const pair{ 0, destination };
            auto diffusion{ TrajectoryRecord::capture(pair, live, true) };
            live.exchange(0, destination);
            diffusion.finish(live);
            auto const diffused{ live };

            // State-only changes must be reversible as well.
            std::array<Index, 1> const source{ 0 };
            auto pristine{ TrajectoryRecord::capture(source, live, false) };
            live.set_pristine(0, true);
            pristine.finish(live);
            auto const final{ live };

            ut::expect(not dissolution.moves_atom());
            ut::expect(diffusion.moves_atom());
            ut::expect(diffusion.sites()[0] == 0u);
            ut::expect(diffusion.sites()[1] == destination);

            auto replay{ final };
            pristine.apply(replay);
            expect_same_state(replay, diffused);
            diffusion.apply(replay);
            expect_same_state(replay, dissolved);
            dissolution.apply(replay);
            expect_same_state(replay, initial);

            dissolution.apply(replay);
            expect_same_state(replay, dissolved);
            diffusion.apply(replay);
            expect_same_state(replay, diffused);
            pristine.apply(replay);
            expect_same_state(replay, final);
            expect_same_state(live, final);
        };

        "compact history keeps records across block boundaries"_test = [] {
            auto crystal{ make_crystal() };
            std::array<Index, 1> const first{ 0 }, second{ 1 };
            auto a{ TrajectoryRecord::capture(first, crystal, false) };
            crystal.set_element(0, Ag);
            a.finish(crystal);
            auto b{ TrajectoryRecord::capture(second, crystal, false) };
            crystal.set_element(1, none);
            b.finish(crystal);

            TrajectoryHistory history;
            constexpr auto boundary{ TrajectoryHistory::block_size };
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
            ut::expect(crystal.is_pristine(1));
            history[boundary - 1].apply(crystal);
            ut::expect(crystal.element(0) == Au);
            ut::expect(crystal.is_pristine(0));
        };
    };
}
