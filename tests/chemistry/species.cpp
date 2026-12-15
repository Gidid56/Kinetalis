#include "chemistry/species.h"

#include <boost/ut.hpp>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using chemistry::Atom;
    using chemistry::Element;
    using chemistry::Species;
    namespace species = chemistry::species;

    ut::suite<"chemistry.species"> tests = [] {
        "atomic species have one site and no bonds"_test = [] {
            const Species chloride{ Atom{Element::Cl, -1} };
            ut::expect(chloride.formula() == "Cl");
            ut::expect(chloride.charge() == -1);
            ut::expect(chloride.sites().size() == std::size_t{1});
            ut::expect(chloride.bonds().empty());
            ut::expect(chloride.sites()[0].position == Species::Displacement{});
        };

        "library structures have expected formulas and connectivity"_test = [] {
            auto check = [](Species const& value, std::string_view formula,
                std::size_t atoms, std::size_t bonds) {
                ut::expect(value.formula() == formula);
                ut::expect(not value.name().empty());
                ut::expect(value.sites().size() == atoms);
                ut::expect(value.bonds().size() == bonds);
                ut::expect(value.charge() == 0);
                for (auto const& bond : value.bonds())
                {
                    ut::expect(bond.first < bond.second);
                    ut::expect(bond.second < value.sites().size());
                }
            };
            check(species::H(), "H", 1, 0);
            check(species::O(), "O", 1, 0);
            check(species::H2(), "H2", 2, 1);
            check(species::O2(), "O2", 2, 1);
            check(species::N2(), "N2", 2, 1);
            check(species::CO(), "CO", 2, 1);
            check(species::CO2(), "CO2", 3, 2);
            check(species::OH(), "HO", 2, 1);
            check(species::H2O(), "H2O", 3, 2);
            check(species::CH4(), "CH4", 5, 4);
            ut::expect(std::format("{}", species::CO()) == "CO");
        };

        "local coordinates reproduce representative molecular shapes"_test = [] {
            const auto co{ species::CO() };
            ut::expect(co.sites()[0].atom.element == Element::C);
            ut::expect(co.sites()[1].position.z() == 113_pm);

            const auto co2{ species::CO2() };
            ut::expect(co2.sites()[1].position.z() == -116_pm);
            ut::expect(co2.sites()[2].position.z() == 116_pm);

            const auto water{ species::H2O() };
            const auto& a{ water.sites()[1].position };
            const auto& b{ water.sites()[2].position };
            const auto cosine{ a.dot(b) / (a.norm() * b.norm()) };
            ut::expect(std::abs(cosine.value() - std::cos(104.5 * std::acos(-1.) / 180.)) < 0.002);

            const auto methane{ species::CH4() };
            const auto& c{ methane.sites()[1].position };
            for (std::size_t i{2}; i < methane.sites().size(); ++i)
            {
                const auto& d{ methane.sites()[i].position };
                ut::expect(std::abs((c.dot(d) / (c.norm() * d.norm())).value() + 1. / 3.) < 1e-12);
            }
        };

        "formula is independent of atom order and bonds are undirected"_test = [] {
            const Species value{ "example",
                {{ Atom{Element::O}, {} }, { Atom{Element::H}, {} }, { Atom{Element::C}, {} }},
                {{ 2, 0 }, { 2, 1 }} };
            ut::expect(value.formula() == "CHO");
            ut::expect(value.bonds()[0].first == std::size_t{0});
            ut::expect(value.bonds()[0].second == std::size_t{2});
        };

        "invalid species definitions are rejected"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] { Species value{"empty", {}}; }));
            ut::expect(ut::throws<std::invalid_argument>([] { Species value{Atom{Element::none}}; }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                Species value{ "", {{ Atom{Element::O}, {} }} };
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                Species value{ "nonfinite",
                    {{ Atom{Element::O}, { physics::quantity::Displacement{
                        std::numeric_limits<double>::infinity() }, 0_pm, 0_pm } }} };
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                Species value{ "self", {{ Atom{Element::O}, {} }}, {{ 0, 0 }} };
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                Species value{ "outside", {{ Atom{Element::O}, {} }}, {{ 0, 1 }} };
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                Species value{ "duplicate",
                    {{ Atom{Element::O}, {} }, { Atom{Element::H}, { 0_pm, 0_pm, 97_pm } }},
                    {{ 0, 1 }, { 1, 0 }} };
            }));
        };
    };
}
