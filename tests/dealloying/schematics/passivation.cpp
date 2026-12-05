#include "dealloying/schematics/schematics.h"
#include <boost/ut.hpp>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    ut::suite<"dealloying.schematics"> schematic_tests = [] {
        "passivation returns a populated reproducible illustration"_test = [] {
            auto first{ studies::dealloying::schematics::passivation(2) };
            auto second{ studies::dealloying::schematics::passivation(2) };
            ut::expect(first.number_atoms() > 0u);
            ut::expect(first.number_atoms() < first.sites().size());
            ut::expect(first.sites().size() == second.sites().size());
            if (first.sites().size() != second.sites().size())
                return;
            for (std::size_t i{}; i < first.sites().size(); ++i)
                ut::expect(first.sites()[i].element() == second.sites()[i].element());
        };

        "invalid schematic layer counts are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)studies::dealloying::schematics::passivation(-1);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)studies::dealloying::schematics::passivation(5);
            }));
        };
    };
}
