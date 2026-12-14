#pragma once
#include "catalysis/model.h"
#include "catalysis/adsorption.h"
#include "catalysis/lateral.h"
#include "catalysis/benchmarks.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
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
            .scale = lattice::Parameters{ side, side, spacing },
            .periodic_boundaries = x | y
        };
    }

    namespace detail
    {
        template <class Model_, class Validate_>
        simulation::Setup<Model_> make_setup(std::string name, lattice::Specification geometry,
            typename Model_::Kinetics kinetics, std::vector<chemistry::Species> species,
            Validate_ validate_geometry, lattice::geometry::Storage initializer_data = lattice::geometry::Storage::none)
        {
            auto definitions{ std::make_shared<Microstate::SpeciesTable const>(std::move(species)) };
            auto initialize = [definitions, label = name, validate_geometry = std::move(validate_geometry)](
                lattice::SharedGeometry shared, simulation::RNG&) {
                validate_geometry(*shared);
                Microstate state{ std::move(shared), definitions };
                state.set_label(label);
                return state;
            };
            return {
                .name = std::move(name),
                .geometry = std::move(geometry),
                .initialize = std::move(initialize),
                .model = Model_{ std::move(kinetics) },
                .initializer_geometry_storage = initializer_data
            };
        }
    }

    // Match the kmos tutorial's 3.5 x 3.5 x 10 angstrom unit cell.
    template <class Kinetics_>
    inline simulation::Setup<kmc::Model<Microstate, Kinetics_, AdsorptionProcesses>> adsorption_setup(Kinetics_ kinetics,
        std::size_t cells = 32)
    {
        if (cells < 3) throw std::invalid_argument{"At least three cells per periodic direction are required."};
        using enum math::Axis;
        constexpr auto spacing{ 350_pm };
        constexpr auto height{ 1_nm };
        using Model = kmc::Model<Microstate, Kinetics_, AdsorptionProcesses>;
        return detail::make_setup<Model>("CO adsorption on Pd(100)", {
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::tP>(
                math::Vector<2, lattice::Parameter>{ spacing, height }),
            .scale = math::Vector<3>{ static_cast<double>(cells), static_cast<double>(cells), 1. },
            .periodic_boundaries = x | y
        }, std::move(kinetics), { chemistry::species::CO() },
            [](lattice::Geometry const&) {});
    }

    inline AdsorptionSetup adsorption(AdsorptionKinetics kinetics = AdsorptionKinetics{}, std::size_t cells = 32)
    {
        return adsorption_setup(std::move(kinetics), cells);
    }

    inline LateralSetup lateral(LateralKinetics kinetics = LateralKinetics{}, std::size_t cells = 32)
    {
        auto setup{ adsorption_setup(std::move(kinetics), cells) };
        setup.name = "CO adsorption with lateral interactions";
        return setup;
    }

    template <class Model_>
    inline simulation::Setup<Model_> oxidation_setup(typename Model_::Kinetics kinetics, lattice::Specification geometry)
    {
        namespace species = chemistry::species;
        return detail::make_setup<Model_>("CO oxidation", std::move(geometry),
            std::move(kinetics), { species::CO(), species::O() },
            [](lattice::Geometry const& geometry) {
                for (auto site : geometry.sites())
                    if (geometry.neighbor_count(site.index()) > process::NeighborProcess::slot_count)
                        throw std::invalid_argument{"Catalysis requires at most four neighbors per site."};
            });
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
        auto setup{ oxidation_setup<ReactiveModel>(std::move(kinetics), std::move(geometry)) };
        setup.name = "CO oxidation with diffusion and desorption";
        return setup;
    }
    inline simulation::Setup<ZGBModel> zgb(physics::Fraction y = .45, std::size_t cells = 200)
    {
        if (cells < 3) throw std::invalid_argument{"ZGB requires at least three cells per direction."};
        auto setup{ oxidation_setup<ZGBModel>(ZGBKinetics{ y }, square(cells * 400_pm, 400_pm)) };
        setup.name = "ZGB benchmark";
        return setup;
    }

    template <bool pdo>
    inline auto oxide(OxideConditions conditions, std::size_t cells)
    {
        if (cells < 3) throw std::invalid_argument{"Oxide requires at least three cells per direction."};
        using Model = std::conditional_t<pdo, PdOModel, RuO2Model>;
        using enum math::Axis;
        using namespace lattice;
        auto cell{UnitCell::conventional<Bravais::oP>(
            Parameters{ pdo ? 624_pm : 643_pm, 312_pm, 2_nm })};
        cell.insert(Coordinate{ .5, pdo ? .5 : 0., 0. });
        return detail::make_setup<Model>(
            pdo ? "CO oxidation on PdO(101)" : "CO oxidation on RuO2(110)", {
                .unit_cell = std::move(cell),
                .scale = math::Vector<3>{ static_cast<double>(cells), static_cast<double>(cells), 1. },
                .periodic_boundaries = x | y,
                .neighbor_cutoff = pdo ? 360_pm : 330_pm
            }, OxideKinetics<pdo>{ conditions }, { chemistry::species::CO(), chemistry::species::O() },
            [](Geometry const& geometry) {
                for (auto site : geometry.sites())
                {
                    const auto index{ site.index() };
                    const auto type{ geometry.basis_index(index) };
                    std::size_t same{}, other{};
                    for (auto neighbor : geometry.neighbors(index))
                        (geometry.basis_index(neighbor) == type ? same : other)++;
                    if (type > 1 or same != 2 or other != (pdo ? 4u : 2u))
                        throw std::logic_error{"Unexpected oxide adsorption topology."};
                }
            }, lattice::geometry::Storage::basis_indices);
    }

    inline auto ruo2(OxideConditions conditions = OxideConditions{ .temperature = 450_K },
        std::size_t cells = 32)
    {
        return oxide<false>(conditions, cells);
    }

    inline auto pdo(OxideConditions conditions = {}, std::size_t cells = 32)
    {
        return oxide<true>(conditions, cells);
    }
}
