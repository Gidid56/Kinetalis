#pragma once
#include "dealloying/setups/setups.h"

namespace study::dealloying::project::film_detachment
{
    // The archived continuous profiles interpolate from 50 at.% Au
    // at the lower bound towards x0 at the upper bound.
    setup::FillFunction linear(physics::Fraction x0,
        lattice::Displacement bottom, lattice::Displacement top);
    setup::FillFunction exponential(physics::Fraction x0,
        lattice::Displacement bottom, lattice::Displacement top);

    // Five equally thick sheets, 30, 35, 40, 45, 50 at.% Au from top to bottom.
    setup::FillFunction stepped(lattice::Displacement bottom, lattice::Displacement top);
}
