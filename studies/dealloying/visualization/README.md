# Dealloying visualization

The study provides a typed alias for the generic atomic KMC viewer. There is no study-specific graphical adapter.

~~~cpp
#include "dealloying/visualization/viewer.h"

studies::dealloying::Viewer window;
window.create(setup, factory);
return window.run().exec();
~~~

Highlight an atom while paused to inspect eligible process locations. Ordinary diffusion shows the source and target; GTC diffusion also shows its admissible sampled paths (or its straight-hop midpoint fallback). The geometry is provided by the configured kinetics through the diffusion process. Scientific panels are generated from the analysis observers.

Set `.physical = false` for scientific observables only, or `.trajectory_limit = 0` to disable replay. See [the viewer library](../../../source/viewer/README.md) for its interfaces.
