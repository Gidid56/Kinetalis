#include "../../support/simulation_fixture.h"
#include "output/diagnostics.h"
#include "dealloying/analysis/pore_extent.h"
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    using namespace test::simulation_fixture;

    ut::suite<"dealloying.pore_extent"> tests = [] {
        "pore extent measures directional support and permanently invalidates at a periodic face"_test = [] {
            using studies::dealloying::analysis::PoreExtent;
            auto setup{ make_setup() };
            auto const generator{ setup.make_lattice };
            setup.make_lattice = [generator] {
                auto lattice{ generator() };
                lattice.set_fill_function([](lattice::Lattice& lattice, simulation::RandomEngine&) {
                    lattice.center_site().set_element(lattice, Element::none);
                });
                return lattice;
            };

            TestSimulation simulation{ setup };
            // Test-only mutation: no KMC run is performed on this modified lattice.
            auto& lattice{ const_cast<lattice::Lattice&>(simulation.lattice()) };
            auto& seed{ lattice.center_site() };
            auto const origin{ seed.position() };
            PoreExtent extent;
            // Invoke the writer capture interface without stepping the simulation.
            // The manually modified lattice is never used for KMC event selection.
            output::Writer& writer{ extent };
            writer.capture_init(simulation);
            writer.capture_snapshot(simulation);
            ut::expect(extent.last_data().valid);
            for (auto const& radius : extent.last_data().radii)
                ut::expect(radius.value() == 0.0);

            auto const half_cell{ (200_pm).value() };
            auto const neighbor{ std::ranges::find_if(lattice.sites(), [&](auto const& site) {
                auto const delta{ site.position() - origin };
                return std::abs(delta[0].value() - half_cell) < half_cell * 1e-8 and
                       std::abs(delta[1].value() - half_cell) < half_cell * 1e-8 and
                       std::abs(delta[2].value()) < half_cell * 1e-8;
            }) };
            ut::expect(neighbor != lattice.sites().end());
            if (neighbor == lattice.sites().end())
                return;
            neighbor->set_element(lattice, Element::none);
            writer.capture_snapshot(simulation);
            ut::expect(extent.last_data().valid);
            for (std::size_t i{}; i < PoreExtent::directions.size(); ++i)
            {
                auto const& direction{ PoreExtent::directions[i] };
                auto const expected{ direction[0] == 1 and direction[1] == 1
                    ? 2 * half_cell / std::sqrt(3.0) : 0.0 };
                ut::expect(std::abs(extent.last_data().radii[i].value() - expected)
                    < half_cell * 1e-8);
            }

            auto const edge{ std::ranges::max_element(lattice.sites(), {}, [](auto const& site) {
                return site.position()[0].value();
            }) };
            edge->set_element(lattice, Element::none);
            writer.capture_snapshot(simulation);
            ut::expect(not extent.last_data().valid);
            edge->set_element(lattice, Element::Au);
            writer.capture_snapshot(simulation);
            ut::expect(not extent.last_data().valid);

            // Multiple vacancies, no vacancy, and nonperiodic boxes are unsupported.
            ut::expect(ut::throws<std::invalid_argument>([&] { writer.capture_init(simulation); }));
            neighbor->set_element(lattice, Element::Au);
            seed.set_element(lattice, Element::Au);
            ut::expect(ut::throws<std::invalid_argument>([&] { writer.capture_init(simulation); }));
            seed.set_element(lattice, Element::none);
            lattice.set_periodic_boundaries(math::Axis::none);
            ut::expect(ut::throws<std::invalid_argument>([&] { writer.capture_init(simulation); }));
        };
    };
}
