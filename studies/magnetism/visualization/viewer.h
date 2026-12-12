#pragma once
#include "magnetism/model.h"
#include "viewer/viewer.h"
#include "viewer/metropolis/spin.h"

namespace studies::magnetism
{
    template <microstate::spin::IsValue Value_, class Hamiltonian_ = hamiltonian::Exchange>
    using Viewer = ::viewer::Application<::metropolis::Simulation<Model<Value_, Hamiltonian_>>>;
}
