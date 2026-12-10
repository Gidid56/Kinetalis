# Schematics

**Directly populated atomic illustrations, independent of kinetic simulation.**

The passivation schematic constructs a static lattice illustrating selective dissolution and noble-metal enrichment. A fixed seed makes the illustrative configuration reproducible.

~~~cpp
#include "dealloying/schematics/schematics.h"
#include "viewer/viewer.h"

auto crystal = studies::dealloying::schematics::passivation(2);
viewer::Viewer window;
window.load(crystal);
return window.exec();
~~~

The first argument selects the number of dissolved layers; the factory also accepts the total layer count and noble factor. The external lattice must outlive the viewer. No simulation or analysis plan is required.

**Explore:** [schematic factory](schematics.h) · [implementation](schematics.cpp) · [static viewer mode](../../../source/viewer/README.md).
