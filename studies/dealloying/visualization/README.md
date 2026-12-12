# Dealloying visualization

The study-specific viewer alias connects the dealloying simulation to the generic viewer. Scientific panels are generated from the analysis observers' descriptions.

~~~cpp
#include "dealloying/visualization/viewer.h"

studies::dealloying::Viewer window;
window.create(setup, factory, { .transition_paths = true });
return window.run().exec();
~~~

Omit the options argument for scientific observables only. Pass `{}` to enable live atomic visualization with diffusion tracking, or set `transition_paths = true` to add the paused-state overlay. The `trajectory_limit` option configures the replay window; zero disables replay.

The overlay displays geometric GTC candidate positions and eligible destinations as non-selectable spheres. These are candidate paths, not independently validated physical transition states. The adapter uses the diffusion process configured in the actual simulation.

See [the viewer application](../../../apps/viewer/main.cpp) and [the viewer library](../../../source/viewer/README.md) for their interfaces.
