# Viewer application

main.cpp selects a setup and analysis plan before entering the viewer event loop. The current example uses an Ag–Au nanoparticle with 25 at.% Au, radius 30 Au display diameters, 1 nm nominal padding, 300 K and a model potential of 0.98 V.

For a static passivation illustration, include dealloying/schematics/schematics.h and construct an already populated lattice:

~~~cpp
auto lattice{ studies::dealloying::schematics::passivation(2) };
Viewer viewer;
viewer.load(lattice);
return viewer.exec();
~~~

The lattice must outlive the viewer. Do not create a dummy simulation to display static geometry. The [viewer module](../../source/viewer/README.md) describes synchronization and replay limitations; the [root README](../../README.md#interactive-viewer) covers build requirements.
