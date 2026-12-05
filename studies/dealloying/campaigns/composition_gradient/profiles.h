#pragma once
#include "lattice/types.h"

namespace studies::dealloying::campaigns::composition_gradient
{
    // The archived continuous profiles interpolate from 50 at.% Au
    // at the lower bound towards x0 at the upper bound.
    lattice::FillFunction linear(chemistry::Composition::Quantity x0,
        lattice::Displacement bottom, lattice::Displacement top);
    lattice::FillFunction exponential(chemistry::Composition::Quantity x0,
        lattice::Displacement bottom, lattice::Displacement top);

    // Five equally thick sheets, 30, 35, 40, 45, 50 at.% Au from top to bottom.
    lattice::FillFunction stepped(lattice::Displacement bottom, lattice::Displacement top);
}
