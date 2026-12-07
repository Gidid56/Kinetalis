#pragma once
#include "box_size.h"
#include "dealloying/model.h"
#include <optional>

namespace studies::dealloying::projects::mechanism
{
    Setup internal_cavity(
        BoxSizePreset box_size_preset,
        physics::Fraction x0 = 0.10_fraction,
        physics::quantity::Voltage overpotential = 0_V,
        kmc::Temperature temperature = 300_K,
        std::optional<kinetics::LinearBondBreaking::Modulation> modulation = {});

    Setup spherical_geometry(physics::quantity::Radius radius, bool inverted);
}
