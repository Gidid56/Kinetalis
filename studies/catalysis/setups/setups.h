#pragma once
#include "catalysis/model.h"

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace studies::catalysis::setups
{
    using namespace physics::unit::literals;

    inline lattice::Specification square(physics::quantity::Length side = 12_nm,
        physics::quantity::Length spacing = 400_pm)
    {
        using enum math::Axis;
        return {
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cP>(spacing),
            .scale = lattice::Parameters{side, side, spacing},
            .periodic_boundaries = x | y
        };
    }

    inline Setup oxidation(Kinetics kinetics = Kinetics{}, lattice::Specification geometry = square())
    {
        namespace species = chemistry::species;
        auto definitions = std::make_shared<Microstate::SpeciesTable const>(
            std::vector{species::CO(), species::O()});
        Setup setup;
        setup.name = "CO oxidation";
        setup.geometry.emplace(std::move(geometry));
        setup.model = Model{std::move(kinetics)};
        setup.initialize = [definitions](lattice::SharedGeometry shared, simulation::RNG&) {
            for (auto site : shared->sites())
                if (shared->neighbor_count(site.index()) > process::NeighborProcess::slot_count)
                    throw std::invalid_argument{"Catalysis requires at most four neighbors per site."};
            Microstate state{std::move(shared), definitions};
            state.set_label("CO oxidation");
            return state;
        };
        return setup;
    }

    // A static gallery uses the same typed simulation/viewer contract, with
    // all rates disabled. CO and O retain the reaction model's IDs.
    inline Setup demonstration()
    {
        namespace species = chemistry::species;
        auto definitions = std::make_shared<Microstate::SpeciesTable const>(
            std::vector{species::CO(), species::O(), species::H(), species::H2(), species::O2(),
                species::N2(), species::CO2(), species::OH(), species::H2O(), species::CH4()});
        Setup setup;
        setup.name = "Molecular species demonstration";
        setup.geometry.emplace(square(3600_pm, 600_pm));
        setup.model = Model{Kinetics{0_Hz, 0_Hz, 0_Hz}};
        setup.initialize = [definitions](lattice::SharedGeometry shared, simulation::RNG&) {
            Microstate state{std::move(shared), definitions};
            state.set_label("Molecular species demonstration");
            std::size_t index{};
            for (auto site : state.sites())
                state.set_species(site.index(), static_cast<SpeciesId>(index++ % (definitions->size() + 1)));
            return state;
        };
        return setup;
    }
}
