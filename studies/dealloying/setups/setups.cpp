#include "pch.h"
#include "setups.h"
#include "dealloying/configurations/configurations.h"
#include <format>
#include <stdexcept>

namespace studies::dealloying::setups
{
    using namespace lattice;

    namespace
    {
        void apply_modulation(auto& model, kinetics::LinearBondBreaking::Modulation const& modulation)
        {
            if constexpr (requires { model.set_modulation(modulation); })
                model.set_modulation(modulation);
            else
                throw std::invalid_argument{ "Selected kinetic model does not support rate modulation." };
        }
    }

    Setup internal_cavity(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature,
        Length side,
        std::optional<kinetics::LinearBondBreaking::Modulation> modulation)
    {
        Setup setup;

        setup.make_configuration = [x0, side](simulation::RandomEngine& rng) {
            auto crystal{ configurations::internal_cavity(rng, x0, side) };
            crystal.mark_pristine();
            return crystal;
        };

        auto& kinetics{ setup.model.kinetics() };
        kinetics.set_potential(potential)
            .set_temperature(temperature)
            .set_electrochemical_parameters(kinetics::rate_laws::erlebacher);

        if (modulation)
            apply_modulation(kinetics, *modulation);
        setup.name = std::format("T = {:K};x_Au = {:.15g};E = {:V}", temperature, x0.value() * 100.0, potential);
        if (modulation)
            setup.name += std::format("{}_{}_{} = {}", magic_enum::enum_name(modulation->descriptor.event),
            modulation->descriptor.element, static_cast<unsigned>(modulation->descriptor.coordination),
            modulation->ratio);

        return setup;
    }

    Setup thin_film(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature,
        Length side,
        Length box_height,
        Length substrate_thickness,
        Indices surface_orientation)
    {
        Setup setup;
        setup.make_configuration = [=](simulation::RandomEngine& rng) {
            auto crystal{ configurations::thin_film(rng, x0, side, box_height, substrate_thickness, surface_orientation) };
            crystal.mark_pristine();
            return crystal;
        };

        setup.model.kinetics()
            .set_potential(potential)
            .set_temperature(temperature)
            .set_electrochemical_parameters(kinetics::rate_laws::tst);
        setup.name = std::format(
            "thin film; x_Au = {:.15g}; side = {:nm}; box height = {:nm}; "
            "Au substrate = {:nm}; orientation = ({},{},{}); T = {:K}; E = {:V}",
            x0.value() * 100.0, side, box_height, substrate_thickness,
            surface_orientation.x(), surface_orientation.y(), surface_orientation.z(),
            temperature, potential);
        return setup;
    }

    Setup nanoparticle(
        physics::Fraction x0,
        ElectricPotential potential,
        kmc::Temperature temperature,
        lattice::Radius radius,
        Length padding)
    {
        x0.validate();

        Setup setup;
        setup.make_configuration = [=](simulation::RandomEngine& rng) {
            using enum chemistry::Element;
            auto crystal{ configurations::nanoparticle(rng, 
                chemistry::Composition{ { Ag, physics::complement(x0) }, { Au, x0 } }, radius, padding) };
            crystal.mark_pristine();
            return crystal;
        };

        setup.model.kinetics()
            .set_potential(potential)
            .set_temperature(temperature)
            .set_electrochemical_parameters(kinetics::rate_laws::erlebacher);

        setup.name = std::format(
            "nanoparticle; r = {:nm}; x_Au = {:.15g}; T = {:K}; E = {:V}",
            radius, x0.value() * 100.0, temperature, potential);
        return setup;
    }
}
