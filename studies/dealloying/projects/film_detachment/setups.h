#pragma once
#include "dealloying/model.h"

namespace studies::dealloying::projects::film_detachment
{
    Setup supported_pillar(
        physics::quantity::Radius radius = 2_nm,
        Length height = 40_nm,
        Length side = 16_nm,
        physics::quantity::Thickness substrate_thickness = 5_nm,
        physics::quantity::Thickness vacuum_thickness = 6_nm);
}
