#pragma once
#include "dealloying/types.h"
#include "microstate/element/elements.h"

namespace study::dealloying::schematic
{
    // Returns an already populated illustration, not a simulation initial condition.
    microstate::Elements<> passivation(
        int dissolved_layers,
        int total_layers = 8,
        int noble_factor = 4);
}
