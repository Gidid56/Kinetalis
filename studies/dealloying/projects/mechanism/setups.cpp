#include "pch.h"
#include "setups.h"
#include "reference_critical_potential.h"
#include "dealloying/setups/setups.h"
#include "dealloying/configurations/configurations.h"

using namespace physics::unit::literals;

namespace studies::dealloying::projects::mechanism
{
    // Translate the investigation's calibrated overpotential and sizing
    // conventions into a reusable setup with an absolute model potential.
    Setup internal_cavity(
        BoxSizePreset box_size_preset,
        physics::Fraction x0,
        physics::quantity::Voltage overpotential,
        kmc::Temperature temperature,
        std::optional<kinetics::LinearBondBreaking::Modulation> modulation)
    {
        return dealloying::setups::internal_cavity(
            x0, reference_critical_potential(x0, temperature) + overpotential,
            temperature, box_size(x0, box_size_preset), modulation);
    }

    Setup spherical_geometry(lattice::Radius radius, bool inverted)
    {
        Setup setup;

        setup.make_lattice = [radius, inverted] {
            return configurations::nanoparticle(
                chemistry::Composition{ chemistry::Element::Au }, radius, 0.5_nm, inverted, true);
        };
        setup.name = std::format("nano{};r = {:nm}", inverted ? "void" : "particle", radius);

        return setup;
    }
}
