#include "dealloying/projects/mechanism/reference_critical_potential.h"
#include "dealloying/projects/mechanism/box_size.h"
#include <boost/ut.hpp>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace mechanism = studies::dealloying::projects::mechanism;

    ut::suite<"dealloying.mechanism.calibration"> calibration_tests = [] {
        "calibrated reference potentials retain their values and interpolation"_test = [] {
            using mechanism::reference_critical_potential;
            ut::expect(std::abs((reference_critical_potential(10, 250_K) - 0.8667_V) / 1_V) < 1e-12);
            ut::expect(std::abs((reference_critical_potential(10, 300_K) - 0.8492_V) / 1_V) < 1e-12);
            ut::expect(std::abs((reference_critical_potential(10, 350_K) - 0.8336_V) / 1_V) < 1e-12);
            ut::expect(std::abs((reference_critical_potential(10, 325_K) - 0.8414_V) / 1_V) < 1e-12);
        };

        "unsupported calibration inputs fail explicitly"_test = [] {
            using mechanism::reference_critical_potential;
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(11);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(10.5);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(10, 249_K);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(10, 351_K);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(10, physics::quantity::AbsoluteTemperature{
                    std::numeric_limits<double>::quiet_NaN() });
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(10, 300_K, 0_V);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(10, 300_K, -1_mV);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(10, 300_K, physics::quantity::ElectricPotential{
                    std::numeric_limits<double>::infinity() });
            }));
        };

        "box sizing rejects zero Au concentration"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)mechanism::box_size(0, mechanism::BoxSizePreset::dealloying);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)mechanism::box_size(101, mechanism::BoxSizePreset::dealloying);
            }));
            ut::expect(mechanism::box_size(5, mechanism::BoxSizePreset::bifurcation) ==
                2 * mechanism::box_size(10, mechanism::BoxSizePreset::bifurcation));
        };
    };
}
