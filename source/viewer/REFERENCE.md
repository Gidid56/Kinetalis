# Viewer — technical reference

For an introduction and practical examples, see the [Viewer README](README.md).

## Threading and synchronization

The viewer uses Magnum/OpenGL for rendering and ImGui/ImPlot for controls and plots. A worker thread executes the simulation or trajectory replay; the main thread renders.

Bridge publishes packed atomic site states and dirty-index bits. The renderer consumes changed indices rather than scanning the entire lattice for occupancy changes on every frame. Analysis snapshots are transferred separately through a synchronized GUI buffer. Code that requires live lattice occupancy rather than a bridge snapshot must respect the paused-state boundary.

## Trajectory recording and replay

Trajectory stores selected event records and the affected sites' before/after element identities and pristine flags. Accepted events restore the recorded site states through the lattice occupancy interface, which updates coordination; rejected selections do not change occupancy. Replay does not reverse the physical time, RNG, rate cache or measurement accumulators.

Before continuing KMC, the worker restores the latest recorded configuration. A completed analysis plan cannot be restarted: create a new session to continue a completed simulation. The full event history consumes memory proportional to the number of selections.

The viewer creates its analysis plan using an empty output destination and overrides its snapshot resolution with a minimum step interval of 100 and scale factor of 1.05. It appends its trajectory and bridge observers to that plan.

## Standalone loading and model-specific visualization

Standalone loading creates a bridge without a simulation or trajectory. The supplied lattice must outlive the viewer or the next load. Simulation controls are hidden in this mode. Scene objects and the analysis plan are reset after stopping the worker when changing configurations.

The viewer still contains study-specific analysis and GTC candidate holograms; those holograms illustrate geometric segment proposals, not validated transition states.
