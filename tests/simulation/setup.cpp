#include "simulation/setup.h"
#include "simulation/microstate_access.h"

#include <boost/ut.hpp>
#include <stdexcept>
#include <typeinfo>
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
        using MicrostateType = State;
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
        setup.initialize = [](lattice::SharedGeometry geometry, simulation::RandomEngine& rng) {
            return State{ std::move(geometry), rng.integer(99u) };
        };
        return setup;
    }

    class TestSimulation final : public simulation::Base,
        public simulation::MicrostateAccess<State>
    {
    public:
        explicit TestSimulation(simulation::Setup<Model> const& setup,
            lattice::GeometryCache* cache = nullptr)
            : Base{ setup.seed }, state_{ setup.create_microstate(rng_, cache) } {}

        State const& microstate() const noexcept override { return state_; }

    private:
        State state_;
    };

    ut::suite<"simulation.setup"> tests = [] {
        "seeded initialization and geometry sharing do not require KMC"_test = [] {
            auto setup{ make_setup() };
            lattice::GeometryCache cache;
            TestSimulation first{ setup, &cache }, second{ setup, &cache };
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
            simulation::RandomEngine rng{ simulation::Seed{ 1, 2, 3, 4, 5, 6, 7, 8 } };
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

        "initializer must preserve the supplied geometry"_test = [] {
            auto setup{ make_setup() };
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RandomEngine&) {
                return State{ std::make_shared<lattice::Geometry const>(geometry->specification()) };
            };
            simulation::RandomEngine rng{ setup.seed };
            ut::expect(ut::throws<std::logic_error>([&] {
                (void)setup.create_microstate(rng);
            }));
        };

        "typed microstate access works through the general simulation base"_test = [] {
            TestSimulation sim{ make_setup() };
            simulation::Base const& base{ sim };
            ut::expect(&simulation::microstate_of<State>(base) == &sim.microstate());
            ut::expect(base.step() == simulation::Step{});
            ut::expect(ut::throws<std::bad_cast>([&] {
                (void)simulation::microstate_of<int>(base);
            }));
        };
    };
}
