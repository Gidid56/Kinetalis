#include "microstate/spin/spins.h"
#include "microstate/recorder.h"
#include "simulation/setup.h"
#include <boost/ut.hpp>
#include <algorithm>
#include <cmath>
#include <concepts>
#include <limits>
#include <sstream>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace microstate;
    using namespace lattice;
    using Ising = Spins<spin::Ising>;
    using XY = Spins<spin::XY>;
    using Heisenberg = Spins<spin::Heisenberg>;

    Specification specification()
    {
        using enum math::Axis;
        return {
            .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
            .scale = Parameters::all(1600_pm),
            .periodic_boundaries = x | y | z
        };
    }

    static_assert(IsSpinMicrostate<Ising> and IsSpinMicrostate<XY> and IsSpinMicrostate<Heisenberg>);
    static_assert(not IsElementMicrostate<Ising>);
    static_assert(std::same_as<spin::Precise<spin::Ising>, physics::Factor>);
    static_assert(std::same_as<spin::Precise<spin::XY>, math::Vector<2, physics::Factor>>);
    static_assert(std::same_as<spin::Precise<spin::Heisenberg>, math::Vector<3, physics::Factor>>);
    static_assert(sizeof(spin::Ising) == 1);
    static_assert(sizeof(spin::XY) == 2 * sizeof(float));
    static_assert(sizeof(spin::Heisenberg) == 3 * sizeof(float));
    static_assert(IsFormatFor<format::XYZ, Ising> and IsFormatFor<format::XYZ, XY> and IsFormatFor<format::XYZ, Heisenberg>);

    template <class State_>
    void check_random()
    {
        State_ first{specification()};
        State_ second{first.shared_geometry()};
        simulation::Seed seed{1, 2, 3, 4, 5, 6, 7, 8};
        simulation::RNG rng{seed}, same{seed};
        first.fill(rng);
        second.fill(same);
        for (std::size_t i{}; i < first.size(); ++i)
        {
            auto const& value{first.spins()[i]};
            ut::expect(value == second.spins()[i]);
            if constexpr (std::same_as<typename State_::Value, spin::Ising>)
                ut::expect(value == -1 or value == 1);
            else
            {
                const auto precise{spin::precise(value)};
                ut::expect(std::abs(precise.norm_squared().value() - 1.) < 1.e-6);
            }
        }
    }

    template <class State_>
    void check_xyz(State_ const& state, math::Vector<3> const& expected)
    {
        std::istringstream input{format::XYZ{.precision = 9}.serialize(state)};
        std::size_t count{};
        input >> count;
        input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::string header;
        std::getline(input, header);
        ut::expect(count == state.size());
        ut::expect(header.find("Properties=species:S:1:pos:R:3:id:I:1:spin:R:3") != std::string::npos);
        ut::expect(header.find("pbc=\"T T T\"") != std::string::npos);
        for (std::size_t i{}; i < count; ++i)
        {
            std::string species;
            double x{}, y{}, z{};
            std::size_t id{};
            math::Vector<3> value;
            const bool read{static_cast<bool>(input >> species >> x >> y >> z >> id >> value.x() >> value.y() >> value.z())};
            ut::expect(read);
            if (not read) break;
            ut::expect(species == "X");
            ut::expect(id == i);
            ut::expect(value == expected);
        }
        std::string extra;
        ut::expect(not static_cast<bool>(input >> extra));
    }

    ut::suite<"microstate.spins"> tests = [] {
        "aligned spins share geometry and independent states"_test = [] {
            Ising first{specification()};
            Ising second{first.shared_geometry()};
            ut::expect(&first.geometry() == &second.geometry());
            ut::expect(first.size() == first.geometry().size());
            ut::expect(std::ranges::all_of(first.spins(), [](auto value) { return value == 1; }));
            first.fill(-1);
            ut::expect(std::ranges::all_of(first.spins(), [](auto value) { return value == -1; }));
            first.set_spin(0, 1);
            ut::expect(first.spin(0) == 1);
            ut::expect(std::ranges::all_of(first.spins().subspan(1), [](auto value) { return value == -1; }));
            ut::expect(std::ranges::all_of(second.spins(), [](auto value) { return value == 1; }));
            XY xy{first.shared_geometry()};
            Heisenberg heisenberg{first.shared_geometry()};
            ut::expect(std::ranges::all_of(xy.spins(), [](auto const& value) { return value == spin::XY::unit_x(); }));
            ut::expect(std::ranges::all_of(heisenberg.spins(), [](auto const& value) { return value == spin::Heisenberg::unit_z(); }));
        };

        "homogeneous magnetic moment belongs to each microstate"_test = [] {
            using Moment = physics::quantity::MagneticMoment;
            Ising first{specification()};
            const auto moment{2. * physics::constant::bohr_magneton};
            Ising second{first.shared_geometry()};
            second.set_magnetic_moment(moment);
            ut::expect(first.magnetic_moment() == physics::constant::bohr_magneton);
            ut::expect(second.magnetic_moment() == moment);
            first.set_magnetic_moment(Moment{});
            first.fill(-1);
            ut::expect(first.magnetic_moment() == Moment{});
            ut::expect(second.magnetic_moment() == moment);
            ut::expect(ut::throws<std::invalid_argument>([&] {
                second.set_magnetic_moment(-moment);
            }));
            ut::expect(ut::throws<std::invalid_argument>([&] {
                second.set_magnetic_moment(Moment{std::numeric_limits<double>::infinity()});
            }));
            ut::expect(ut::throws<std::invalid_argument>([&] {
                XY invalid{first.shared_geometry()};
                invalid.set_magnetic_moment(-moment);
            }));
            ut::expect(second.magnetic_moment() == moment);
        };

        "invalid spin values and geometry are rejected"_test = [] {
            Ising ising{specification()};
            XY xy{ising.shared_geometry()};
            Heisenberg heisenberg{ising.shared_geometry()};
            ut::expect(ut::throws<std::invalid_argument>([&] { ising.set_spin(0, 0); }));
            ut::expect(ut::throws<std::invalid_argument>([&] { xy.fill({0.f, 0.f}); }));
            ut::expect(ut::throws<std::invalid_argument>([&] { heisenberg.set_spin(0, {1.f, 1.f, 0.f}); }));
            ut::expect(ut::throws<std::invalid_argument>([&] {
                heisenberg.set_spin(0, {std::numeric_limits<float>::quiet_NaN(), 0.f, 0.f});
            }));
            ut::expect(ut::throws<std::invalid_argument>([] { Ising state{SharedGeometry{}}; }));
            ut::expect(ising.spin(0) == 1);
            ut::expect(xy.spin(0) == spin::XY::unit_x());
            ut::expect(heisenberg.spin(0) == spin::Heisenberg::unit_z());
        };

        "random initialization is reproducible and normalized"_test = [] {
            check_random<Ising>();
            check_random<XY>();
            check_random<Heisenberg>();
        };

        "all spin representations export three-dimensional vectors"_test = [] {
            Ising ising{specification()};
            ising.fill(-1);
            XY xy{ising.shared_geometry()};
            xy.fill({0.f, -1.f});
            Heisenberg heisenberg{ising.shared_geometry()};
            check_xyz(ising, {0., 0., -1.});
            check_xyz(xy, {0., -1., 0.});
            check_xyz(heisenberg, {0., 0., 1.});
        };
    };
}
