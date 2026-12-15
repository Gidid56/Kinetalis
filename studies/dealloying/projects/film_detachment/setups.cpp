#include "pch.h"
#include "dealloying/kinetics/parameters.h"
#include "setups.h"
#include "dealloying/setups/setups.h"
#include "microstate/element/elements.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <format>
#include <stdexcept>

using namespace physics::unit::literals;

namespace study::dealloying::project::film_detachment
{
    Setup supported_pillar(
        lattice::Radius radius,
        Length height,
        Length side,
        Length substrate_thickness,
        Length vacuum_thickness)
    {
        radius.validate<physics::Domain::positive>();
        height.validate<physics::Domain::positive>();
        side.validate<physics::Domain::positive>();
        substrate_thickness.validate<physics::Domain::positive>();
        vacuum_thickness.validate<physics::Domain::positive>();

        if (height < radius or side <= 2 * radius)
            throw std::invalid_argument{ "Pillar requires height >= radius and lateral vacuum." };

        Setup setup;
        using enum chemistry::Element;
        setup.geometry.emplace(lattice::Specification{
            .unit_cell = setup::fcc_unit_cell(),
            .orientation = { 1, 1, 1 },
            .scale = lattice::Parameters{ side, side, substrate_thickness + height + vacuum_thickness },
            .periodic_boundaries = math::Axis::x | math::Axis::y
        });
        setup.initializer_geometry_storage = lattice::geometry::Storage::positions;
        setup.initialize = [=](lattice::SharedGeometry geometry, simulation::RNG&) {
            microstate::Elements<> crystal{ std::move(geometry) };
            crystal.set_label("substrate-supported Au pillar");
            crystal.fill(Au);

            // Height includes the hemispherical cap. Anchor the substrate
            // to the actual bottom of the rounded simulation cell.
            const physics::quantity::Position origin{};
            const auto base{ origin - crystal.geometry().shape().parameters().z() / 2u + substrate_thickness };
            const auto cap_center{ height - radius };
            const auto r2{ math::square(radius) };
            for (auto site : crystal.sites())
            {
                auto const& position{ site.position() };
                const auto z{ position.z() - base };
                if (z <= lattice::Displacement{})
                    continue;

                const auto x{ position.x() - origin };
                const auto y{ position.y() - origin };
                const auto dz{ std::max(lattice::Displacement{}, z - cap_center) };
                if (z > height or math::square(x) + math::square(y) + math::square(dz) > r2)
                    crystal.set_element(site.index(), none);
            }
            return crystal;
        };

        setup.model.kinetics()
            .set(kinetics::parameters::erlebacher)
            .set_bond_energy(0.15_eV)
            .set_temperature(300_K)
            .set_potential(1.1_V);
        setup.model.processes().get<process::Dissolution<chemistry::Element::Ag>>().max_coordination = 9;
        setup.name = std::format(
            "supported Au pillar; radius = {:nm}; height = {:nm}; side = {:nm}; "
            "substrate = {:nm}; top vacuum = {:nm}; T = 300 K",
            radius, height, side, substrate_thickness, vacuum_thickness);
        return setup;
    }
}
