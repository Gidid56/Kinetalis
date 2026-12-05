# Viewer

The viewer uses Magnum/OpenGL for rendering and ImGui/ImPlot for controls and plots. A worker thread executes the simulation or trajectory replay; the main thread renders.

Bridge publishes packed atomic site states and dirty-index bits. The renderer consumes changed indices instead of scanning the entire lattice for changes on every frame. Analysis snapshots are transferred separately through a synchronized GUI buffer. Code that requires live lattice occupancy rather than a bridge snapshot must respect the paused-state boundary.

Trajectory stores selected event records and before/after element identities. Replay changes occupancy forwards or backwards; it is visualization of a recorded trajectory, not a reversal of physical time, RNG state or the full kinetic state. Before continuing KMC, the worker restores the latest recorded configuration. The full event history consumes memory proportional to the number of selections.

Standalone loading creates a bridge without a simulation or trajectory. The supplied lattice must outlive the viewer or the next load. Simulation controls are hidden in this mode. The viewer still contains study-specific analysis and GTC candidate holograms; those holograms illustrate geometric segment proposals, not validated transition states.

See [viewer application](../../apps/viewer/README.md) for usage.
