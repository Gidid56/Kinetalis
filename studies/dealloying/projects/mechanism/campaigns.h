#pragma once
#include "dealloying/model.h"

namespace studies::dealloying::projects::mechanism
{
    Campaign regime_postprocessing();
    Campaign pore_morphology();
    Campaign pore_growth();
    Campaign subcritical_amplitude_profiles();
    Campaign subcritical_passivation();
    Campaign critical_potential_validation();
    Campaign critical_potential_vs_composition();
    Campaign critical_potential_vs_temperature();
    Campaign surface_excess_scan();
    Campaign spherical_geometry_scan();
    Campaign rate_sensitivity();
    Campaign bifurcation_radius();
}
