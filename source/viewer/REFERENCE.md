# Viewer — technical reference

For an introduction and practical examples, see the [Viewer README](README.md).

## Threading and synchronization

The viewer uses Magnum/OpenGL for rendering and ImGui/ImPlot for controls and plots. A worker thread executes the simulation or trajectory replay; the main thread renders.

Bridge publishes packed atomic site states and dirty-index bits. The renderer consumes changed indices rather than scanning the entire lattice for occupancy changes on every frame. Analysis snapshots are transferred separately through a synchronized GUI buffer. Code that requires live lattice occupancy rather than a bridge snapshot must respect the paused-state boundary.

## Trajectory recording and replay

Trajectory stores only accepted events. Each 12-byte record contains up to two site indices, two packed XOR changes in element identity and pristine state, the site count and the atom-highlight transfer flag. The same XOR change restores the previous or next state through the lattice occupancy interface, which updates coordination. Rejected selections do not allocate trajectory records. Replay does not reverse the physical time, RNG, rate cache or measurement accumulators.

Before continuing KMC, the worker restores the latest recorded configuration. A completed analysis plan cannot be restarted: create a new session to continue a completed simulation. The full accepted-event history is retained in independently allocated blocks of 65,536 records. There is no memory cap; storage grows with the number of accepted events, but no contiguous reallocation of the full history is required.

The viewer creates its analysis plan using an empty output destination and overrides its snapshot resolution with a minimum step interval of 100 and scale factor of 1.05. It appends its trajectory and bridge observers to that plan.

## Standalone loading and model-specific visualization

Standalone loading creates a bridge without a simulation or trajectory. The supplied lattice must outlive the viewer or the next load. Simulation controls are hidden in this mode. Scene objects and the analysis plan are reset after stopping the worker when changing configurations.

## Optional scientific extensions

`Viewer::create_simulation(setup, factory, extension)` and `Viewer::load(crystal, extension)` take an optional `std::unique_ptr<viewer::Extension>`. The viewer owns the extension for the loaded scene; replacing the scene stops the worker, destroys the rendering objects and analysis plan, then releases the extension.

- `collect()` executes on the simulation worker for each observer at GUI snapshot or completion. It may populate the value-owned `std::any` payloads in the status and sample. Do not retain observer or simulation references in payloads or mutate GUI state here.
- `synchronize()` executes on the rendering thread when a new synchronized batch is received; it consumes the copied payloads. `show_status()` appends rows to the existing status table, and `draw()` appends scientific panels to the main window.
- `moves_atom()` identifies process names whose two-site events transfer atom highlights. Names are resolved to process IDs at setup time.
- `append_holograms()` executes on the rendering thread only while paused, using the displayed configuration (live or replay). It may append non-pickable hologram points, not modify existing atomic points.

The generic atomic viewer has no dependence on studies. Dealloying-specific panels and candidate holograms live in the optional study target `Kinetalis::dealloying_viewer`. These holograms illustrate geometric segment proposals, not validated transition states.
