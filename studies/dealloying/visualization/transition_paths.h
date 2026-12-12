#pragma once
#include "viewer/microstate/atomic.h"
#include "dealloying/process.h"

namespace studies::dealloying::visualization
{
    // A physical overlay only; scientific panels are supplied by observers.
    viewer::atomic::Overlay transition_paths(process::Diffusion diffusion = {});
}
