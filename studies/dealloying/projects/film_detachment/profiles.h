#pragma once
#include "dealloying/configurations/configurations.h"

namespace studies::dealloying::projects::film_detachment
{
    // The archived continuous profiles interpolate from 50 at.% Au
    // at the lower bound towards x0 at the upper bound.
    configurations::FillFunction linear(physics::Fraction x0,
        lattice::Displacement bottom, lattice::Displacement top);
    configurations::FillFunction exponential(physics::Fraction x0,
        lattice::Displacement bottom, lattice::Displacement top);

    // Five equally thick sheets, 30, 35, 40, 45, 50 at.% Au from top to bottom.
    configurations::FillFunction stepped(lattice::Displacement bottom, lattice::Displacement top);
}
