#pragma once
#include "magnetism/model.h"
#include "viewer/viewer.h"
#include "viewer/metropolis/spin.h"

namespace studies::magnetism
{
    template <class Model_>
    using Viewer = ::viewer::Application<Simulation<Model_>>;
}
