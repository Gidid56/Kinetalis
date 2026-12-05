#include "pch.h"
#include "setups.h"
#include "reference_critical_potential.h"
#include "dealloying/setups/setups.h"

namespace studies::dealloying::campaigns::mechanism
{
    // Translate the investigation's calibrated overpotential and sizing
    // conventions into a reusable setup with an absolute model potential.
    Setup internal_cavity(
        BoxSizePreset box_size_preset,
        chemistry::Composition::Quantity x0,
        ElectricPotential overpotential,
        kmc::Temperature temperature,
        std::optional<kinetics::LinearBondBreaking::Modulation> modulation)
    {
        return dealloying::setups::internal_cavity(
            x0, reference_critical_potential(x0, temperature) + overpotential,
            temperature, box_size(x0, box_size_preset), modulation);
    }
}
