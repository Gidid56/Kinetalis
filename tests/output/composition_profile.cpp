#include "../support/simulation_fixture.h"
#include "output/composition_profile.h"
#include "kmc/control.h"
#include <boost/ut.hpp>
#include <cmath>
#include <stdexcept>
#include "physics/physics.h"

using namespace physics::unit::literals;

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace test::simulation_fixture;

    void check_profile(output::CompositionProfile<> const& profile,
        kmc::Simulation const& simulation, math::Axis axis)
    {
        using Element = chemistry::Element;
        static_assert(std::same_as<decltype(output::CompositionProfile<>::Layer::position), physics::quantity::Position>);
        std::size_t total{};
        for (auto const& layer : profile.layers())
        {
            std::size_t sites{}, ag{}, au{}, vacancies{};
            for (auto const& site : kmc::configuration_of<Atomic>(simulation).sites())
                if (physics::abs(site.position()[axis] - layer.position) <=
                    lattice::epsilon::distance)
                {
                    ++sites;
                    if (site.element() == Element::Ag) ++ag;
                    if (site.element() == Element::Au) ++au;
                    if (site.is_vacant()) ++vacancies;
                }
            ut::expect(ut::eq(layer.site_count, sites));
            ut::expect(ut::eq(layer.count(Element::Ag), ag));
            ut::expect(ut::eq(layer.count(Element::Au), au));
            ut::expect(ut::eq(layer.count(Element::none), vacancies));
            total += sites;
        }
        ut::expect(ut::eq(total, kmc::configuration_of<Atomic>(simulation).sites().size()));
    }

    ut::suite<"output.composition_profile"> profile_tests = [] {
        "incremental Cartesian profiles agree with full lattice scans"_test = [] {
            TestSimulation simulation{ make_setup() };
            kmc::AnalysisPlan<TestModel> plan;
            auto& x{ plan.add<output::CompositionProfile<>>(std::filesystem::path{}, math::Axis::x) };
            auto& y{ plan.add<output::CompositionProfile<>>(std::filesystem::path{}, math::Axis::y) };
            auto& z{ plan.add<output::CompositionProfile<>>() };
            plan.add<control::StepLimit>(100);
            plan.add<control::RejectionLimit>(4096);
            simulation.run(plan);
            ut::expect(not plan.get<control::RejectionLimit>().stop_requested(simulation));
            ut::expect(simulation.step() > 0u);
            ut::expect(x.uses_direct_indexing() and y.uses_direct_indexing() and z.uses_direct_indexing());
            check_profile(x, simulation, math::Axis::x);
            check_profile(y, simulation, math::Axis::y);
            check_profile(z, simulation, math::Axis::z);
        };

        "irregular plane spacing uses nearest-plane indexing"_test = [] {
            auto setup{ make_setup() };
            // Use a genuine irregular basis instead of mutating immutable positions.
            auto const& specification{ setup.initialization->geometry };
            auto unit_cell{ specification.unit_cell };
            unit_cell.begin()[1].coordinate.z() += 0.075;
            setup.initialization.emplace(configuration::Initialization<Atomic>{
                {
                    .unit_cell = std::move(unit_cell),
                    .orientation = specification.orientation,
                    .scale = specification.scale,
                    .periodic_boundaries = math::Axis::none,
                    .neighbor_cutoff = 320_pm
                },
                std::move(setup.initialization->initialize)
            });
            // This test concerns layer indexing, not the kinetic rejection rule.
            setup.model.processes().get<ClusterRule>().min_target_coordination = 0;

            TestSimulation simulation{ setup };
            kmc::AnalysisPlan<TestModel> plan;
            auto& profile{ plan.add<output::CompositionProfile<>>() };
            plan.add<control::StepLimit>(100);
            plan.add<control::RejectionLimit>(4096);
            simulation.run(plan);
            ut::expect(not plan.get<control::RejectionLimit>().stop_requested(simulation));
            ut::expect(simulation.step() == kmc::Step{ 100 });
            ut::expect(not profile.uses_direct_indexing());
            check_profile(profile, simulation, math::Axis::z);
        };

        "non-Cartesian profile directions are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                output::CompositionProfile<> profile{ {}, math::Axis::x | math::Axis::y };
            }));
        };
    };
}
