# Viewer application

The viewer executable is a small entry point that selects the physical setup and analysis plan before entering the interactive event loop.

The current [main.cpp](main.cpp) runs an Ag–Au internal-cavity simulation with 10 at.% Au, a model potential of 0.85 V and a temperature of 300 K. The remaining geometry parameters use the setup factory's defaults.

To visualize a static passivation illustration instead:

~~~cpp
auto crystal = studies::dealloying::schematics::passivation(2);
viewer::Viewer window;
window.load(crystal);
return window.exec();
~~~

The lattice must outlive the viewer. No dummy simulation is needed.

See the [viewer module](../../source/viewer/README.md) for interactive features and usage examples, the [technical reference](../../source/viewer/REFERENCE.md) for synchronization and replay constraints, and the [root README](../../README.md#interactive-viewer) for build instructions.
