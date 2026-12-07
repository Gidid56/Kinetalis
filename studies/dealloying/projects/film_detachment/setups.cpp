#include "pch.h"
#include "setups.h"
#include "lattice/lattice.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <format>
#include <stdexcept>

namespace studies::dealloying::projects::film_detachment
{
    Setup supported_pillar(
        physics::quantity::Radius radius,
        Length height,
        Length side,
        Length substrate_thickness,
        Length vacuum_thickness)
    {
        for (double dimension : { radius.value(), height.value(), side.value(),
                substrate_thickness.value(), vacuum_thickness.value() })
            physics::validate_value<physics::Domain::positive,
                physics::NumericalRange::finite, std::invalid_argument>(
                dimension, "Pillar dimensions must be finite and positive.");

        if (height < radius or side <= 2 * radius)
            throw std::invalid_argument{ "Pillar requires height >= radius and lateral vacuum." };

        Setup setup;
        setup.make_lattice = [=] {
            using enum chemistry::Element;
            Lattice lattice{
                UnitCell::conventional<lattice::Bravais::cF>(chemistry::Atom{ Au }),
                lattice::Indices{ 1, 1, 1 }
            };
            lattice.scale_shape(lattice::Parameters{
                side.to<lattice::Distance>(), side.to<lattice::Distance>(),
                (substrate_thickness + height + vacuum_thickness).to<lattice::Distance>() });
            lattice.set_periodic_boundaries(math::Axis::x | math::Axis::y);
            lattice.construct_sites();
            lattice.construct_neighbor_list();

            lattice.set_fill_function([=](Lattice& lattice, simulation::RandomEngine&) {
                lattice.set_label("substrate-supported Au pillar");
                lattice.fill(Au);

                // Height includes the hemispherical cap. Anchor the substrate
                // to the actual bottom of the rounded simulation cell.
                const double base{ -lattice.shape().parameters().z().value() / 2 +
                    substrate_thickness.value() };
                const double cap_center{ height.value() - radius.value() };
                const double r2{ radius.value() * radius.value() };
                for (auto& site : lattice.sites())
                {
                    auto const& position{ site.position() };
                    const double z{ position.z().value() - base };
                    if (z <= 0)
                        continue;

                    const double x{ position.x().value() };
                    const double y{ position.y().value() };
                    const double dz{ std::max(0.0, z - cap_center) };
                    if (z > height.value() or x*x + y*y + dz*dz > r2)
                        site.set_element(lattice, none);
                }
            });
            return lattice;
        };

        setup.model.kinetics()
            .set_constants(kinetics::rate_laws::erlebacher)
            .set_bond_energy(0.15_eV)
            .set_temperature(300_K)
            .set_potential(1.1_V);
        setup.model.processes().get<process::Dissolution>().max_coordination = 9;
        setup.name = std::format(
            "supported Au pillar; radius = {:nm}; height = {:nm}; side = {:nm}; "
            "substrate = {:nm}; top vacuum = {:nm}; T = 300 K",
            radius, height, side, substrate_thickness, vacuum_thickness);
        return setup;
    }
}
