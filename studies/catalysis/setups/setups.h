#pragma once
#include "catalysis/model.h"
#include "catalysis/adsorption.h"
#include "catalysis/lateral.h"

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
    template <class Kinetics_>
    inline simulation::Setup<kmc::Model<Microstate, Kinetics_, AdsorptionProcesses>> adsorption_setup(Kinetics_ kinetics,
        std::size_t cells = 32)
    {
        if (cells < 3) throw std::invalid_argument{"At least three cells per periodic direction are required."};
        using enum math::Axis;
        constexpr auto spacing{350_pm};
        constexpr auto height{1_nm};
        auto definitions = std::make_shared<Microstate::SpeciesTable const>(
            std::vector{chemistry::species::CO()});
        using Model = kmc::Model<Microstate, Kinetics_, AdsorptionProcesses>;
        simulation::Setup<Model> setup;
        setup.name = "CO adsorption on Pd(100)";
        setup.geometry.emplace(lattice::Specification{
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::tP>(
                math::Vector<2, lattice::Parameter>{spacing, height}),
            .scale = math::Vector<3>{static_cast<double>(cells), static_cast<double>(cells), 1.},
            .periodic_boundaries = x | y
        });
        setup.model = Model{std::move(kinetics)};
        setup.initialize = [definitions](lattice::SharedGeometry shared, simulation::RNG&) {
            Microstate state{std::move(shared), definitions};
            state.set_label("CO adsorption on Pd(100)");
            return state;
        };
        return setup;
    }

    inline AdsorptionSetup adsorption(AdsorptionKinetics kinetics = AdsorptionKinetics{}, std::size_t cells = 32)
    {
        return adsorption_setup(std::move(kinetics), cells);
    }

    inline LateralSetup lateral(LateralKinetics kinetics = LateralKinetics{}, std::size_t cells = 32)
    {
        auto setup{adsorption_setup(std::move(kinetics), cells)};
        setup.name = "CO adsorption with lateral interactions";
        return setup;
    }

    template <class Model_>
    inline simulation::Setup<Model_> oxidation_setup(Kinetics kinetics, lattice::Specification geometry)
    {
        namespace species = chemistry::species;
        auto definitions = std::make_shared<Microstate::SpeciesTable const>(
            std::vector{species::CO(), species::O()});
        simulation::Setup<Model_> setup;
        setup.name = "CO oxidation";
        setup.geometry.emplace(std::move(geometry));
        setup.model = Model_{std::move(kinetics)};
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

    inline Setup oxidation(Kinetics kinetics = Kinetics{}, lattice::Specification geometry = square())
    {
        return oxidation_setup<Model>(std::move(kinetics), std::move(geometry));
    }

    inline ReactiveSetup reactive(Kinetics kinetics = Kinetics{ReactionRates{
        .co_adsorption = 1_Hz, .oxygen_adsorption = 1_Hz, .oxidation = 10_Hz,
        .co_desorption = .1_Hz, .oxygen_desorption = .1_Hz,
        .co_diffusion = 5_Hz, .oxygen_diffusion = 2_Hz}},
        lattice::Specification geometry = square())
    {
        auto setup{oxidation_setup<ReactiveModel>(std::move(kinetics), std::move(geometry))};
        setup.name = "CO oxidation with diffusion and desorption";
        return setup;
    }
}
