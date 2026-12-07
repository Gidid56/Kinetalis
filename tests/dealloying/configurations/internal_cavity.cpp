#include "dealloying/configurations/configurations.h"
#include <boost/ut.hpp>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    ut::suite<"dealloying.internal_cavity"> cavity_tests = [] {
        "invalid internal-cavity concentration and dimensions are rejected"_test = [] {
            using studies::dealloying::configurations::internal_cavity;
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)internal_cavity(Fraction{1.01}, 4_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)internal_cavity(Fraction{10.0}, 4_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)internal_cavity(0.25_fraction, 0_nm);
            }));
        };
    };
}
