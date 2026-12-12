# Schematics

Directly populated molecular microstates, independent of simulation.

~~~cpp
#include "catalysis/schematics/schematics.h"
#include "viewer/microstate/molecular.h"
#include "viewer/viewer.h"

auto state = studies::catalysis::schematics::species();
viewer::Viewer window;
window.load(state);
return window.exec();
~~~

The species schematic includes all ten predefined species on a single lattice plane. The state must outlive the viewer. No simulation setup, kinetics or analysis plan is required. XYZ export retains physical atomic positions.
