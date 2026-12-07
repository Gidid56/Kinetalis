#include "chemistry/composition.h"

#include <boost/ut.hpp>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace chemistry;
    using enum Element;

    static_assert(std::is_same_v<decltype(Composition{}.fraction(Au)), physics::Fraction>);
    static_assert(std::is_const_v<std::remove_reference_t<decltype((Composition{}.begin()->second))>>);

    ut::suite<"chemistry.composition"> composition_tests = [] {
        "vacuum and pure species"_test = [] {
            const Composition vacuum;
            const Composition gold{ Au };
            ut::expect(vacuum.empty());
            ut::expect(vacuum.size() == 0u);
            ut::expect(vacuum.solid_fraction().value() == 0.0);
            ut::expect(vacuum.vacancy_fraction().value() == 1.0);
            ut::expect(vacuum.fraction(Au).value() == 0.0);
            ut::expect(Composition{none}.empty());
            ut::expect(gold.fraction(Au).value() == 1.0);
            ut::expect(gold.fraction(none).value() == 0.0);
        };

        "site fractions are not normalized"_test = [] {
            const Composition alloy{ { Ag, physics::Fraction{ 0.5 } }, { Au, physics::Fraction{ 0.25 } } };
            ut::expect(alloy.fraction(Ag).value() == 0.5);
            ut::expect(alloy.fraction(Au).value() == 0.25);
            ut::expect(alloy.fraction(Cu).value() == 0.0);
            ut::expect(alloy.solid_fraction().value() == 0.75);
            ut::expect(alloy.vacancy_fraction().value() == 0.25);
            ut::expect(alloy.fraction(none).value() == 0.25);
        };

        "zero fractions are omitted and duplicates accumulate"_test = [] {
            const Composition alloy{ { Ag, physics::Fraction{ 0.25 } }, { Au, physics::Fraction{ 0.0 } }, { Ag, physics::Fraction{ 0.5 } } };
            ut::expect(alloy.size() == 1u);
            ut::expect(alloy.fraction(Ag).value() == 0.75);
        };

        "invalid fractions and old percentage values are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] { (void)Composition{{Ag,physics::Fraction{ 75 }},{Au,physics::Fraction{ 25 }}}; }));
            ut::expect(ut::throws<std::invalid_argument>([] { (void)Composition{{Ag,physics::Fraction{ 0.8 }},{Au,physics::Fraction{ 0.3 }}}; }));
            ut::expect(ut::throws<std::invalid_argument>([] { (void)Composition{{Ag,physics::Fraction{ -0.1 }}}; }));
            ut::expect(ut::throws<std::invalid_argument>([] { (void)Composition{{none,physics::Fraction{ 0.25 }}}; }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)Composition{{Ag, physics::Fraction{ std::numeric_limits<double>::infinity() }}};
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)Composition{{Ag, physics::Fraction{ std::numeric_limits<double>::quiet_NaN() }}};
            }));
        };

        "rounding overshoot is corrected but partial occupancy is retained"_test = [] {
            const Composition alloy{ { Ag, physics::Fraction{ 0.5 } }, { Au, physics::Fraction{ std::nextafter(std::nextafter(0.5, 1.0), 1.0) } } };
            ut::expect(alloy.solid_fraction().value() <= 1.0);
            ut::expect(alloy.vacancy_fraction().value() >= 0.0);
            ut::expect(std::abs(alloy.solid_fraction().value() - 1.0) < 1e-15);
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)Composition{{Ag,physics::Fraction{ 0.5 }},{Au,physics::Fraction{ 0.500001 }}};
            }));
        };

        "interpolation retains vacancies and distinct species"_test = [] {
            const Composition a{ { Ag, physics::Fraction{ 0.5 } }, { Au, physics::Fraction{ 0.25 } } };
            const Composition b{ { Cu, physics::Fraction{ 1.0 } } };
            const auto midpoint{ Composition::interpolate(a, b, physics::Fraction{ 0.5 }) };
            ut::expect(midpoint.fraction(Ag).value() == 0.25);
            ut::expect(midpoint.fraction(Au).value() == 0.125);
            ut::expect(midpoint.fraction(Cu).value() == 0.5);
            ut::expect(midpoint.vacancy_fraction().value() == 0.125);
            const auto porous{ Composition::interpolate({}, b, physics::Fraction{ 0.25 }) };
            ut::expect(porous.fraction(Cu).value() == 0.25);
            ut::expect(porous.vacancy_fraction().value() == 0.75);
        };
    };
}
