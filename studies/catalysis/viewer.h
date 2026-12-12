#pragma once
#include "catalysis/model.h"
#include "catalysis/adsorption.h"
#include "viewer/viewer.h"
#include "viewer/kmc/molecular.h"

namespace studies::catalysis
{
    using Viewer = ::viewer::Application<Simulation>;
    using AdsorptionViewer = ::viewer::Application<AdsorptionSimulation>;
}
