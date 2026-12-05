#pragma once
#include "lattice/lattice.h"

namespace studies::dealloying::schematics
{
    // Returns an already populated illustration, not a simulation initial condition.
    lattice::Lattice passivation(
        int dissolved_layers,
        int total_layers = 8,
        int noble_factor = 4);
}
