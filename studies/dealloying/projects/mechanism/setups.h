#pragma once
#include "box_size.h"
#include "dealloying/model.h"
#include <optional>

namespace study::dealloying::project::mechanism
{
    Setup internal_cavity(
        BoxSizePreset box_size_preset,
        physics::Fraction x0 = 0.10,
        physics::quantity::Voltage overpotential = 0_V,
        kmc::Temperature temperature = 300_K,
        std::optional<kinetics::CoordinationDependent::Modulation> modulation = {});

    Setup spherical_geometry(lattice::Radius radius, bool inverted);
}
