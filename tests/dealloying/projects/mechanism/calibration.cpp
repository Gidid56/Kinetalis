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
            ut::expect(physics::abs((reference_critical_potential(0.1_fraction, 250_K) - 0.8667_V) / 1_V) < 1e-12);
            ut::expect(physics::abs((reference_critical_potential(0.1_fraction, 300_K) - 0.8492_V) / 1_V) < 1e-12);
            ut::expect(physics::abs((reference_critical_potential(0.1_fraction, 350_K) - 0.8336_V) / 1_V) < 1e-12);
            ut::expect(physics::abs((reference_critical_potential(0.1_fraction, 325_K) - 0.8414_V) / 1_V) < 1e-12);
        };

        "all calibrated compositions preserve the original potential table"_test = [] {
            using mechanism::reference_critical_potential;
            constexpr std::array compositions{0.02_fraction,0.04_fraction,0.07_fraction,0.10_fraction,0.15_fraction,
                0.20_fraction,0.25_fraction,0.30_fraction,0.35_fraction,0.40_fraction};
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
                    ut::expect(physics::abs((reference_critical_potential(compositions[i], temperatures[j])
                        - potentials[i][j]) / 1_V) < 1e-12);
        };

        "unsupported calibration inputs fail explicitly"_test = [] {
            using mechanism::reference_critical_potential;
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.11_fraction);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.105_fraction);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.1_fraction, 249_K);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.1_fraction, 351_K);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.1_fraction, physics::quantity::AbsoluteTemperature{
                    std::numeric_limits<double>::quiet_NaN() });
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.1_fraction, 300_K, 0_V);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.1_fraction, 300_K, -1_mV);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)reference_critical_potential(0.1_fraction, 300_K, physics::quantity::ElectricPotential{
                    std::numeric_limits<double>::infinity() });
            }));
        };

        "box sizing rejects zero Au concentration"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)mechanism::box_size(0_fraction, mechanism::BoxSizePreset::dealloying);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)mechanism::box_size(physics::Fraction{1.01}, mechanism::BoxSizePreset::dealloying);
            }));
            ut::expect(mechanism::box_size(0.05_fraction, mechanism::BoxSizePreset::bifurcation) ==
                2 * mechanism::box_size(0.10_fraction, mechanism::BoxSizePreset::bifurcation));
        };
    };
}
