#pragma once
#include "catalysis/model.h"
#include "catalysis/adsorption.h"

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

    // Match the kmos tutorial's 3.5 x 3.5 x 10 angstrom unit cell.
    inline AdsorptionSetup adsorption(AdsorptionKinetics kinetics = AdsorptionKinetics{},
        std::size_t cells = 32)
    {
        if (cells < 3) throw std::invalid_argument{"At least three cells per periodic direction are required."};
        using enum math::Axis;
        constexpr auto spacing{350_pm};
        constexpr auto height{1_nm};
        auto definitions = std::make_shared<Microstate::SpeciesTable const>(
            std::vector{chemistry::species::CO()});
        AdsorptionSetup setup;
        setup.name = "CO adsorption on Pd(100)";
        setup.geometry.emplace(lattice::Specification{
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::tP>(
                math::Vector<2, lattice::Parameter>{spacing, height}),
            .scale = math::Vector<3>{static_cast<double>(cells), static_cast<double>(cells), 1.},
            .periodic_boundaries = x | y
        });
        setup.model = AdsorptionModel{std::move(kinetics)};
        setup.initialize = [definitions](lattice::SharedGeometry shared, simulation::RNG&) {
            Microstate state{std::move(shared), definitions};
            state.set_label("CO adsorption on Pd(100)");
            return state;
        };
        return setup;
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

}
