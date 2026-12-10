# Dealloying visualization

Optional scientific extension of the reusable atomic viewer.

`Kinetalis::dealloying_viewer` links the dealloying study and the core viewer.
The extension transfers regime conditions, phase measurements, event fluxes and
kinetic statistics through the viewer's synchronized snapshot channel. It also
selects the diffusion process for highlight tracking and renders candidate GTC
path and final-site holograms for highlighted atoms when paused.

~~~cpp
#include "viewer/viewer.h"
#include "dealloying/visualization/visualization.h"

// Given a dealloying setup and analysis-plan factory:
window.create_simulation(setup, factory,
    std::make_unique<studies::dealloying::visualization::Visualization>(
        setup.model.processes().get<studies::dealloying::process::Diffusion>()));
~~~

Pass the configured diffusion rule so candidate geometry reflects the setup's
coordination constraints. Available plots depend on the analysis observers.
The extension provides visualization for standard dealloying kinetic descriptors.
The core viewer provides atomic visualization; independent models can supply their own scientific extension.

See [viewer extension contracts](../../../source/viewer/REFERENCE.md).
