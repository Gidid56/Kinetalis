# Viewer

**Interactive visualization and exploration of lattice-based atomistic simulations.**

The viewer connects the simulation framework to a three-dimensional scientific visualization environment. It is designed for inspecting local atomic environments, observing structural evolution in real time and revisiting individual events that would be difficult to identify from ensemble statistics alone.

The same viewer can display static lattice configurations without running a simulation. Rendering uses Magnum/OpenGL, with ImGui controls and ImPlot for scientific plots.

## Getting started

Build the optional viewer target using the instructions in the [root README](../../README.md#interactive-viewer). The [viewer application](../../apps/viewer/) selects a physical setup and an analysis-plan factory before entering the graphical event loop.

~~~cpp
#include "viewer/viewer.h"
#include "dealloying/setups/setups.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/visualization/visualization.h"

using namespace physics::unit::literals;
using namespace studies::dealloying;

// Inside a function:
viewer::Viewer window;

auto setup = setups::internal_cavity(0.10, 0.85_V, 300_K);
window.create_simulation(setup, analysis::plans::basic,
    std::make_unique<visualization::Visualization>(
        setup.model.processes().get<process::Diffusion>()));

return window.run().exec();
~~~

The viewer constructs the same KMC simulation used for batch execution, attaches visualization and trajectory observers, and starts the simulation on a worker thread.

## Key features

### 1. Three-dimensional atomic visualization

The lattice is rendered as an interactive atomic configuration, with selectable representations of its physical state.

| View mode | Use |
| --- | --- |
| Elements | Distinguish species and chemical redistribution. |
| Coordination | Identify terraces, edges, defects and undercoordinated surface atoms. |
| Pristine | Distinguish sites that retain their initial, unmodified state. |
| ID | Visualize the site-index representation. |

Bulk sites can be hidden to expose interfaces and pore surfaces. The simulation frame and coordinate axes can be displayed independently. The camera supports interactive rotation, zoom and alignment with Cartesian axes.

~~~cpp
window.atoms().set(viewer::ViewMode::elements);
window.atoms().set_show_bulk(false);
window.align_camera_to(math::Vector<3>::unit_z());
~~~

Include [`viewer/scene/atoms.h`](scene/atoms.h) for direct access to the atomic rendering interface. These operations require a loaded lattice or configured simulation.

**Explore:** [atomic rendering](scene/atoms.h) · [view modes](state.h) · [viewer interface](viewer.h).

### 2. Inspect local atomic environments

Double-click a site to highlight it and inspect its chemical identity, coordination, physical position and lattice index.

This makes the viewer useful for connecting local kinetic rules to the actual atomic configurations that give rise to them. For example, a coordination-colored surface can reveal which sites satisfy a model's dissolution or diffusion predicates.

The dealloying-specific GTC visualization can additionally depict geometric candidate path segments. These are illustrations of proposals, not independently validated transition states.

**Explore:** [selection and controls](gui.cpp) · [scene rendering](scene/atoms.cpp) · [atomic configuration](../configuration/atomic/atomic.h).

### 3. Live simulation and bidirectional trajectory replay

The interface provides three modes:

| Mode | Behavior |
| --- | --- |
| Run | Execute new KMC events and display the evolving configuration. |
| Pause | Stop the worker and inspect the current configuration. |
| Replay | Move forwards or backwards through accepted events at a configurable playback rate. |

The trajectory observer records only accepted events in compact 12-byte records containing site indices, reversible changes in element identities and pristine flags, and whether atom highlights move. Records are allocated in fixed-size blocks to avoid copying the history as it grows. Replay applies these changes on an independent physical configuration sharing the immutable geometry, with coordination maintained by its occupation-update interface. It does not need to reverse the physical mechanism of each event.

When continuing an unfinished simulation, the worker returns playback to the latest recorded configuration and discards the replay copy before resuming KMC. The live simulation state is never modified by replay.

Replay is a visualization of recorded configurations, not a reversal of physical time, RNG state, analysis accumulators or the complete kinetic state. The playback rate refers to accepted events per computational second, not physical simulation time. Historical configurations must not be interpreted as corresponding historical values of the live analysis plots.

**Explore:** [trajectory recorder](trajectory.h) · [replay implementation](trajectory.cpp) · [worker control](viewer.cpp).

### 4. Live scientific measurements

The viewer can reuse the same analysis plans and observers as batch simulations. For example, select the dealloying statistics plan to make additional kinetic and structural measurements available:

~~~cpp
viewer::Viewer window;
window.create_simulation(setup, analysis::plans::statistics,
    std::make_unique<visualization::Visualization>(
        setup.model.processes().get<process::Diffusion>()));
return window.run().exec();
~~~

The core viewer displays simulation progress and runtime information. With the optional dealloying extension, the graphical interface can additionally display scientific measurements, depending on the configured observers:

- Accepted steps, rejection fraction, physical time, temperature and computational performance.
- Phase fractions and nearest-neighbor morphological length proxies.
- Event fluxes as functions of physical time.
- Kinetic class statistics resolved by event, element and coordination.
- Dealloying regime classifications where the corresponding analysis is configured.

The viewer passes an empty filesystem destination to the analysis-plan factory and sets the snapshot resolution to its interactive defaults. Compatible writers therefore capture measurements in memory without generating ordinary batch output files. The dealloying extension supports selected observers. Other atomic models can supply their own extension without modifying or linking the viewer library to a study.

**Explore:** [GUI data structures](sample.h) · [extension interface](extension.h) · [dealloying plots](../../studies/dealloying/visualization/visualization.cpp) · [output library](../output/README.md) · [measurement definitions](../output/README.md).

### 5. Display static structures without a simulation

The viewer can load any already constructed and populated lattice, making it useful for inspecting initial geometries, crystal orientations and scientific illustrations.

~~~cpp
#include "dealloying/schematics/schematics.h"

auto crystal = studies::dealloying::schematics::passivation(2);

viewer::Viewer window;
window.load(crystal);
window.align_camera_to(math::Vector<3>::unit_z());

return window.exec();
~~~

No KMC model or dummy simulation is needed. Simulation controls are hidden, while camera, visualization and site inspection remain available. The external lattice must outlive the viewer or remain valid until the next load.

The GUI also provides XYZ export through the currently implemented Windows save-file dialog.

**Explore:** [standalone loading](viewer.cpp) · [schematic examples](../../studies/dealloying/schematics/) · [lattice library](../lattice/README.md).

### 6. Responsive rendering and incremental synchronization

The simulation and rendering operate on separate threads. The worker executes KMC or replay, while the main thread handles rendering and user interaction.

The bridge publishes packed atomic site states and dirty-index bits for changed sites and their affected neighborhoods. The renderer consumes these changes rather than comparing every site's occupancy on every frame. Scientific snapshots are transferred through a separate synchronized GUI buffer.

This architecture keeps visualization separate from the physical model and avoids requiring a full lattice copy for every update. It is intended to support responsive exploration of large atomistic configurations; actual rendering and simulation performance depend on the system size, hardware and enabled analysis.

**Explore:** [bridge](bridge.h) · [synchronization](bridge.cpp) · [atomic scene](scene/atoms.cpp).

## Design principles and scope

- **Shared simulation machinery:** interactive and batch execution use the same physical models and KMC core.
- **Scientific inspection:** show local atomic state and measured observables, not just animation.
- **Nonintrusive visualization:** communicate changes through observers and synchronized snapshots.
- **Reversible configuration playback:** restore recorded physical site states without inventing inverse kinetic processes.
- **Independent geometry exploration:** display static lattices without requiring a kinetic model.

The reusable viewer supports `configuration::Atomic<>` and has no study dependencies. Applications may provide an optional, scene-owned `viewer::Extension` when creating a simulation or loading a static configuration. Scientific status rows, plots, moving-atom highlighting and candidate holograms are supplied by that extension. The optional `Kinetalis::dealloying_viewer` target provides the dealloying implementation, while `Kinetalis::viewer` links only core and graphics libraries. Generalizing rendering and trajectory replay to non-atomic configurations is outside the current scope. Full in-memory trajectory recording uses storage proportional to the number of accepted events, with no imposed memory cap; the viewer is primarily intended for exploratory simulations rather than very long production campaigns.

## Synchronization and replay contracts

Code that inspects live configuration state rather than bridge snapshots must respect the paused-state boundary. Replay does not reverse physical time, RNG, rate caches or measurement accumulators. The full history is stored in independently allocated blocks of 65,536 records. Resuming an unfinished session restores the latest displayed state and discards the replay copy; a completed analysis plan cannot be restarted.

The viewer overrides the snapshot resolution with a minimum step interval of 100 and scale factor of 1.05, appending its own trajectory and bridge observers. When replacing a scene, the worker is stopped before the old rendering objects and analysis plan are destroyed.

## Optional scientific extensions

`Viewer::create_simulation(setup, factory, extension)` and `Viewer::load(crystal, extension)` take an optional `std::unique_ptr<viewer::Extension>`. The viewer owns the extension for the loaded scene; replacing the scene stops the worker, destroys the rendering objects and analysis plan, then releases the extension.

- `collect()` executes on the simulation worker for each observer at GUI snapshot or completion. It may populate the value-owned `std::any` payloads in the status and sample. Do not retain observer or simulation references in payloads or mutate GUI state here.
- `synchronize()` executes on the rendering thread when a new synchronized batch is received; it consumes the copied payloads. `show_status()` appends rows to the existing status table, and `draw()` appends scientific panels to the main window.
- `moves_atom()` identifies process names whose two-site events transfer atom highlights. Names are resolved to process IDs at setup time.
- `append_holograms()` executes on the rendering thread only while paused, using the displayed configuration (live or replay). It may append non-pickable hologram points, not modify existing atomic points.

These holograms illustrate geometric segment proposals, not validated transition states.

## Further documentation

- [Viewer application](../../apps/viewer/README.md) — executable entry point and example configuration.
- [KMC](../kmc/README.md) — simulation and observer architecture.
- [Output](../output/README.md) — scientific measurements.
- [Batch](../batch/README.md) — production ensembles and automated output.
