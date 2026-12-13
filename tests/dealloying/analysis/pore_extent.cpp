#include "../../support/simulation_fixture.h"
#include "dealloying/model.h"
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
            using Model = studies::dealloying::Model;
            simulation::Setup<Model> setup;
            setup.geometry.emplace(*make_setup().geometry);
            setup.initializer_geometry_storage = lattice::geometry::Storage::positions;
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                Elements crystal{ std::move(geometry) };
                crystal.fill(Element::Au);
                crystal.set_element(crystal.center_site().index(), Element::none);
                return crystal;
            };
            kmc::Simulation<Model> simulation{ setup };
            // Test-only mutation; the modified state is never stepped.
            auto& lattice{ const_cast<Elements&>(simulation.microstate()) };
            auto seed{ lattice.center_site() };
            auto const origin{ seed.position() };
            PoreExtent extent;
            // Invoke the observer hooks without stepping the simulation.
            // The manually modified lattice is never used for KMC event selection.
            kmc::Observer<studies::dealloying::Simulation>& observer{ extent };
            observer.initialize(simulation);
            observer.snapshot(simulation);
            ut::expect(extent.last_data().valid);
            for (auto const& radius : extent.last_data().radii)
                ut::expect(radius.value() == 0.0);

            auto const half_cell{ (200_pm).value() };
            auto sites{ lattice.sites() };
            auto const neighbor{ std::ranges::find_if(sites, [&](auto const& site) {
                auto const delta{ site.position() - origin };
                return std::abs(delta[0].value() - half_cell) < half_cell * 1e-8 and
                       std::abs(delta[1].value() - half_cell) < half_cell * 1e-8 and
                       std::abs(delta[2].value()) < half_cell * 1e-8;
            }) };
            ut::expect(neighbor != sites.end());
            if (neighbor == sites.end())
                return;
            lattice.set_element((*neighbor).index(), Element::none);
            observer.snapshot(simulation);
            ut::expect(extent.last_data().valid);
            for (std::size_t i{}; i < PoreExtent::directions.size(); ++i)
            {
                auto const& direction{ PoreExtent::directions[i] };
                auto const expected{ direction[0] == 1 and direction[1] == 1
                    ? 2 * half_cell / std::sqrt(3.0) : 0.0 };
                ut::expect(std::abs(extent.last_data().radii[i].value() - expected)
                    < half_cell * 1e-8);
            }

            auto const edge{ std::ranges::max_element(sites, {}, [](auto const& site) {
                return site.position()[0].value();
            }) };
            lattice.set_element((*edge).index(), Element::none);
            observer.snapshot(simulation);
            ut::expect(not extent.last_data().valid);
            lattice.set_element((*edge).index(), Element::Au);
            observer.snapshot(simulation);
            ut::expect(not extent.last_data().valid);

            // Multiple vacancies, no vacancy, and nonperiodic boxes are unsupported.
            ut::expect(ut::throws<std::invalid_argument>([&] { observer.initialize(simulation); }));
            lattice.set_element((*neighbor).index(), Element::Au);
            lattice.set_element(seed.index(), Element::Au);
            ut::expect(ut::throws<std::invalid_argument>([&] { observer.initialize(simulation); }));
            lattice.set_element(seed.index(), Element::none);
            setup.geometry->periodic_boundaries = math::Axis::none;
            kmc::Simulation<Model> nonperiodic{ setup };
            ut::expect(ut::throws<std::invalid_argument>([&] { observer.initialize(nonperiodic); }));
        };
    };
}
