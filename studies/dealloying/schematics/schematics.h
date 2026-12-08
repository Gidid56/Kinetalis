#pragma once
#include "dealloying/types.h"
#include "configuration/atomic/atomic.h"

namespace studies::dealloying::schematics
{
    // Returns an already populated illustration, not a simulation initial condition.
    configuration::Atomic<> passivation(
        int dissolved_layers,
        int total_layers = 8,
        int noble_factor = 4);
}
