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
            ut::expect(physics::abs((reference_critical_potential(0.1, 250_K, 0.1_mV) - 0.8667_V) / 1_V) < 1e-12);
            ut::expect(physics::abs((reference_critical_potential(0.1, 300_K, 0.1_mV) - 0.8492_V) / 1_V) < 1e-12);
            ut::expect(physics::abs((reference_critical_potential(0.1, 350_K, 0.1_mV) - 0.8336_V) / 1_V) < 1e-12);
            ut::expect(physics::abs((reference_critical_potential(0.1, 325_K, 0.1_mV) - 0.8414_V) / 1_V) < 1e-12);
        };

        "default reference potentials are rounded to the 2 mV grid"_test = [] {
            using mechanism::reference_critical_potential;
            ut::expect(physics::abs((reference_critical_potential(0.1, 250_K) - 0.866_V) / 1_V) < 1e-12);
            ut::expect(physics::abs((reference_critical_potential(0.1, 300_K) - 0.850_V) / 1_V) < 1e-12);
            ut::expect(physics::abs((reference_critical_potential(0.1, 350_K) - 0.834_V) / 1_V) < 1e-12);
            ut::expect(physics::abs((reference_critical_potential(0.1, 325_K) - 0.842_V) / 1_V) < 1e-12);
        };

        "all calibrated compositions preserve the original potential table"_test = [] {
            using mechanism::reference_critical_potential;
            constexpr std::array<physics::Fraction, 10> compositions{0.02,0.04,0.07,0.10,0.15,
                0.20,0.25,0.30,0.35,0.40};
            constexpr std::array temperatures{250_K,300_K,350_K};
            constexpr std::array potentials{
                std::array{0.7500_V,0.7300_V,0.7000_V},
                std::array{0.7950_V,0.7794_V,0.7500_V},
                std::array{0.8450_V,0.8219_V,0.8050_V},
                std::array{0.8667_V,0.8492_V,0.8336_V},
                std::array{0.8950_V,0.8807_V,0.8700_V},
                std::array{0.9150_V,0.9027_V,0.8950_V},
                std::array{0.9350_V,0.9217_V,0.9150_V},
                std::array{0.9500_V,0.9354_V,0.9350_V},
                std::array{0.9750_V,0.9554_V,0.9600_V},
                std::array{0.9950_V,0.9745_V,0.9850_V},
            };
            for (std::size_t i{}; i < compositions.size(); ++i)
                for (std::size_t j{}; j < temperatures.size(); ++j)
                    ut::expect(physics::abs((reference_critical_potential(compositions[i], temperatures[j], 0.1_mV)
                        - potentials[i][j]) / 1_V) < 1e-12);
        };

        "unsupported calibration inputs fail explicitly"_test = [] {
            using mechanism::reference_critical_potential;
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.11);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.105);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.1, 249_K);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.1, 351_K);
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)reference_critical_potential(0.1, physics::quantity::AbsoluteTemperature{
                    std::numeric_limits<double>::quiet_NaN() });
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)reference_critical_potential(0.1, 300_K, 0_V);
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)reference_critical_potential(0.1, 300_K, -1_mV);
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)reference_critical_potential(0.1, 300_K, physics::quantity::Voltage{
                    std::numeric_limits<double>::infinity() });
            }));
        };

        "box sizing rejects zero Au concentration"_test = [] {
            ut::expect(ut::throws<std::domain_error>([] {
                (void)mechanism::box_size(0, mechanism::BoxSizePreset::dealloying);
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)mechanism::box_size(physics::Fraction{1.01}, mechanism::BoxSizePreset::dealloying);
            }));
            ut::expect(mechanism::box_size(0.05, mechanism::BoxSizePreset::bifurcation) ==
                2 * mechanism::box_size(0.10, mechanism::BoxSizePreset::bifurcation));
        };
    };
}
