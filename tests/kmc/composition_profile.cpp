#include "../support/simulation_fixture.h"
#include "kmc/observers/composition_profile.h"
#include "simulation/limits.h"
#include "utility/csv.h"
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

    void check_profile(kmc::observer::CompositionProfile<TestSimulation> const& profile,
        TestSimulation const& simulation, math::Axis axis)
    {
        using Element = chemistry::Element;
        static_assert(std::same_as<decltype(kmc::observer::CompositionProfile<TestSimulation>::Layer::position), physics::quantity::Position>);
        std::size_t total{};
        for (auto const& layer : profile.layers())
        {
            std::size_t sites{}, ag{}, au{}, vacancies{};
            for (auto const& site : simulation.microstate().sites())
                if (physics::abs(site.position()[axis] - layer.position) <=
                    1_fm)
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
        ut::expect(ut::eq(total, simulation.microstate().sites().size()));
    }

    ut::suite<"kmc.composition_profile"> profile_tests = [] {
        "incremental Cartesian profiles agree with full lattice scans"_test = [] {
            auto setup{make_setup()};
            struct TemporaryOutput
            {
                std::filesystem::path path{ utility::file::create_unique_directory(
                    std::filesystem::temp_directory_path(), "kinetalis_profile_test") };
                ~TemporaryOutput()
                {
                    std::error_code error;
                    std::filesystem::remove_all(path, error);
                }
            } output;
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            auto& x{ plan.add<kmc::observer::CompositionProfile>(output.path / "x").set_axis(math::Axis::x).set_elements({ chemistry::Element::Ag, chemistry::Element::Au }) };
            auto& y{ plan.add<kmc::observer::CompositionProfile>(output.path / "y").set_axis(math::Axis::y) };
            auto& z{ plan.add<kmc::observer::CompositionProfile>(output.path / "z") };
            plan.add<simulation::limit::Steps>().set_limit(100);
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            setup.prepare_geometry(plan);
            TestSimulation simulation{setup};
            simulation.run(plan);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(simulation.step() > 0u);
            ut::expect(x.uses_direct_indexing() and y.uses_direct_indexing() and z.uses_direct_indexing());
            check_profile(x, simulation, math::Axis::x);
            check_profile(y, simulation, math::Axis::y);
            check_profile(z, simulation, math::Axis::z);
            for (auto axis : {"x", "y", "z"})
            {
                auto const table{ utility::csv::Reader(output.path / axis / "composition_profile").read() };
                ut::expect(table.front()[2] == std::format("{}/nm", axis));
            }
        };

        "irregular plane spacing uses nearest-plane indexing"_test = [] {
            auto setup{ make_setup() };
            // Use a genuine irregular basis instead of mutating immutable positions.
            auto const specification{ *setup.geometry };
            auto unit_cell{ specification.unit_cell };
            unit_cell.begin()[1].z() += 0.075;
            setup.geometry.emplace(lattice::Specification{
                .unit_cell = std::move(unit_cell),
                .orientation = specification.orientation,
                .scale = specification.scale,
                .periodic_boundaries = math::Axis::none,
                .neighbor_cutoff = 320_pm
            });
            // This test concerns layer indexing, not the kinetic rejection rule.
            setup.model.processes().get<ClusterRule>().min_target_coordination = 0;

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            auto& profile{ plan.add<kmc::observer::CompositionProfile>() };
            plan.add<simulation::limit::Steps>().set_limit(100);
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            setup.prepare_geometry(plan);
            TestSimulation simulation{setup};
            simulation.run(plan);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(simulation.step() == simulation::Step{ 100 });
            ut::expect(not profile.uses_direct_indexing());
            check_profile(profile, simulation, math::Axis::z);
        };

        "non-Cartesian profile directions are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                kmc::observer::CompositionProfile<TestSimulation> profile;
                profile.set_axis(math::Axis::x | math::Axis::y);
            }));
        };
    };
}
