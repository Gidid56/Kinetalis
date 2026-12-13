#include "simulation/setup.h"
#include "simulation/analysis_plan.h"
#include "simulation/base.h"

#include <boost/ut.hpp>
#include <stdexcept>
#include <utility>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    // A minimal physical state and model with no KMC dependency.
    struct State
    {
        lattice::SharedGeometry shared;
        unsigned sample{};

        lattice::Geometry const& geometry() const noexcept { return *shared; }
    };

    struct Model
    {
        using Microstate = State;
        static constexpr auto geometry_storage{lattice::geometry::Storage::none};
    };

    simulation::Setup<Model> make_setup()
    {
        simulation::Setup<Model> setup;
        setup.seed = simulation::Seed{ 1, 2, 3, 4, 5, 6, 7, 8 };
        setup.geometry.emplace(lattice::Specification{
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
            .scale = lattice::Parameters::all(1600_pm),
            .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
        });
        setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG& rng) {
            return State{ std::move(geometry), rng.integer(99u) };
        };
        return setup;
    }

    class TestSimulation final : public simulation::Base
    {
    public:
        explicit TestSimulation(simulation::Setup<Model> const& setup,
            lattice::SharedGeometry geometry = {})
            : Base{setup.seed}, state_{setup.create_microstate(rng_, std::move(geometry))} {}

        State const& microstate() const noexcept { return state_; }

    private:
        State state_;
    };

    struct UnknownObserver : simulation::Observer<TestSimulation>
    {
        std::string_view name() const override { return "unknown"; }
    };

    struct PositionObserver : UnknownObserver
    {
        static constexpr auto geometry_storage{lattice::geometry::Storage::positions};
    };

    ut::suite<"simulation.setup"> tests = [] {
        "only declared observer data is validated on an existing geometry"_test = [] {
            using lattice::geometry::Storage;
            auto setup{make_setup()};
            setup.geometry->representation = lattice::Representation::explicit_;
            setup.initializer_geometry_storage = Storage::none;
            setup.prepare_geometry(Storage::none);
            TestSimulation sim{setup};
            ut::expect(sim.microstate().geometry().storage() == Storage::none);

            simulation::AnalysisPlan<TestSimulation> plan;
            plan.add<UnknownObserver>();
            ut::expect(plan.geometry_storage() == Storage::none);
            plan.validate_session(sim);

            plan.add<PositionObserver>();
            ut::expect(ut::throws<std::logic_error>([&] { plan.validate_session(sim); }));

            setup.prepare_geometry(plan);
            TestSimulation full{setup};
            plan.validate_session(full);
        };


        "seeded initialization and geometry sharing do not require KMC"_test = [] {
            auto setup{ make_setup() };
            auto geometry{setup.create_geometry()};
            TestSimulation first{setup, geometry}, second{setup, geometry};
            geometry.reset();
            auto const& a{ first.microstate() };
            auto const& b{ second.microstate() };
            ut::expect(a.shared == b.shared);
            ut::expect(ut::eq(a.sample, b.sample));
            ut::expect(first.rng().state() == second.rng().state());

            TestSimulation independent{ setup };
            ut::expect(independent.microstate().shared != a.shared);
            ut::expect(ut::eq(independent.microstate().sample, a.sample));
        };

        "setup requires geometry and an initializer"_test = [] {
            simulation::RNG rng{ simulation::Seed{ 1, 2, 3, 4, 5, 6, 7, 8 } };
            auto setup{ make_setup() };
            setup.geometry.reset();
            ut::expect(ut::throws<std::logic_error>([&] {
                (void)setup.create_microstate(rng);
            }));

            auto missing_initializer{ make_setup() };
            missing_initializer.initialize = {};
            ut::expect(ut::throws<std::logic_error>([&] {
                (void)missing_initializer.create_microstate(rng);
            }));
        };

        "shared geometry must match specification and required data"_test = [] {
            auto setup{make_setup()};
            setup.geometry->representation = lattice::Representation::explicit_;
            setup.initializer_geometry_storage = lattice::geometry::Storage::positions;
            auto geometry{setup.create_geometry()};
            simulation::RNG rng{setup.seed};
            auto changed{setup};
            changed.geometry->scale = lattice::Parameters::all(2000_pm);
            ut::expect(ut::throws<std::invalid_argument>([&] {
                (void)changed.create_microstate(rng, geometry);
            }));
            auto compact{std::make_shared<lattice::Geometry const>(*setup.geometry, lattice::geometry::Storage::none)};
            ut::expect(ut::throws<std::invalid_argument>([&] {
                (void)setup.create_microstate(rng, compact);
            }));
        };

        "initializer must preserve the supplied geometry"_test = [] {
            auto setup{ make_setup() };
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                return State{ std::make_shared<lattice::Geometry const>(geometry->specification()) };
            };
            simulation::RNG rng{ setup.seed };
            ut::expect(ut::throws<std::logic_error>([&] {
                (void)setup.create_microstate(rng);
            }));
        };

        "concrete simulation exposes its physical state directly"_test = [] {
            TestSimulation sim{ make_setup() };
            ut::expect(sim.step() == simulation::Step{});
            ut::expect(sim.microstate().shared != nullptr);
        };
    };
}
