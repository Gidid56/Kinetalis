#pragma once
#include "magnetism/model.h"
#include "magnetism/parameters.h"
#include "physics/literals.h"
#include "physics/format.h"
#include <format>
#include <optional>
#include <utility>

namespace study::magnetism::setup
{
    using namespace physics::unit::literals;

    // Periodic cubic FCC lattice, also usable with other initial states.
    inline lattice::Specification fcc(physics::quantity::Length side = 8_nm,
        physics::quantity::Length lattice_parameter = 400_pm)
    {
        using enum math::Axis;
        return {
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(lattice_parameter),
            .scale = lattice::Parameters::all(side),
            .periodic_boundaries = x | y | z
        };
    }

    template <class Model_>
    Setup<Model_> random(Model_ model, lattice::Specification geometry = fcc(),
        physics::quantity::MagneticMoment moment = physics::constant::bohr_magneton)
    {
        Setup<Model_> setup;
        setup.name = "random";
        setup.geometry.emplace(std::move(geometry));
        setup.initializer_geometry_storage = lattice::geometry::Storage::none;
        setup.model = std::move(model);
        setup.initialize = [moment](lattice::SharedGeometry shared, simulation::RNG& rng) {
            typename Model_::Microstate state{ std::move(shared) };
            state.set_magnetic_moment(moment);
            state.fill(rng);
            return state;
        };
        return setup;
    }

    template <class Model_>
    Setup<Model_> aligned(Model_ model, lattice::Specification geometry = fcc(),
        std::optional<typename Model_::Value> direction = {},
        physics::quantity::MagneticMoment moment = physics::constant::bohr_magneton)
    {
        Setup<Model_> setup;
        setup.name = "aligned";
        setup.geometry.emplace(std::move(geometry));
        setup.initializer_geometry_storage = lattice::geometry::Storage::none;
        setup.model = std::move(model);
        setup.initialize = [direction, moment](lattice::SharedGeometry shared, simulation::RNG&) {
            typename Model_::Microstate state{ std::move(shared) };
            state.set_magnetic_moment(moment);
            if (direction)
                state.fill(*direction);
            return state;
        };
        return setup;
    }

    // Random spins on a periodic FCC lattice with the illustrative parameters.
    inline auto ising(physics::quantity::Temperature temperature, physics::quantity::Length side)
    {
        model::Ising model{temperature, hamiltonian::Exchange{hamiltonian::ferromagnetic}};
        auto setup = random(std::move(model), fcc(side));
        setup.name = std::format("Ising; T = {:K}", temperature);
        return setup;
    }

    inline auto chiral(physics::quantity::Temperature temperature, MagneticField::Strength field,
        physics::quantity::Length side)
    {
        hamiltonian::Classical interactions{hamiltonian::chiral};
        interactions.set_magnetic_field(field);
        Model<microstate::spin::Heisenberg, hamiltonian::Classical> model{temperature, std::move(interactions)};
        auto setup = random(std::move(model), fcc(side));
        setup.name = std::format("Heisenberg; T = {:K}; B = {:T}", temperature, field);
        return setup;
    }
}
