#pragma once
#include "catalysis/model.h"
#include "catalysis/adsorption.h"
#include "catalysis/lateral.h"
#include "catalysis/benchmarks.h"
#include "viewer/viewer.h"
#include "viewer/kmc/molecular.h"

namespace studies::catalysis
{
    using ZGBViewer = ::viewer::Application<ZGBSimulation>;
    using RuO2Viewer = ::viewer::Application<RuO2Simulation>;
    using PdOViewer = ::viewer::Application<PdOSimulation>;
}
