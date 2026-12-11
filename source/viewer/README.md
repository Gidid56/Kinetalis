# Viewer

**Interactive visualization and exploration of lattice-based atomistic simulations.**

The viewer connects the simulation framework to a three-dimensional scientific visualization environment. It is designed for inspecting local atomic environments, observing structural evolution in real time and revisiting individual events that would be difficult to identify from ensemble statistics alone.

The viewer also supports standalone inspection of static atomic microstates. Rendering uses Magnum/OpenGL, with ImGui controls and ImPlot for scientific plots.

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

The lattice is rendered as an interactive atomic microstate, with selectable representations of its physical state.

| View mode | Use |
| --- | --- |
| Element | Distinguish species and chemical redistribution. |
| Coordination | Identify terraces, edges, defects and undercoordinated surface atoms. |
| Site index (Debug builds) | Visualize the site-index representation. |

Bulk sites can be hidden to expose interfaces and pore surfaces. The simulation frame and coordinate axes can be displayed independently. The camera supports interactive rotation, zoom and alignment with Cartesian axes.

~~~cpp
window.atoms().set(viewer::ViewMode::elements);
window.atoms().set_show_bulk(false);
window.align_camera_to(math::Vector<3>::unit_z());
~~~

Include [`viewer/scene/atoms.h`](scene/atoms.h) for direct access to the atomic rendering interface. These operations require a loaded lattice or configured simulation.

**Explore:** [atomic rendering](scene/atoms.h) · [view modes](state.h) · [viewer interface](viewer.h).

### 2. Inspect local atomic environments

Double-click a site to highlight it and inspect its chemical identity, coordination and physical position. Debug builds additionally display the site index and geometric neighbor count.

This makes the viewer useful for connecting local kinetic rules to the actual atomic configurations that give rise to them. For example, a coordination-colored surface can reveal which sites satisfy a model's dissolution or diffusion predicates.

The dealloying-specific GTC visualization can additionally depict geometric candidate path segments. These depict geometric candidate path proposals.

**Explore:** [selection and controls](gui.cpp) · [scene rendering](scene/atoms.cpp) · [atomic microstate](../microstate/atomic/atomic.h).

### 3. Live simulation and bidirectional trajectory replay

The interface provides three modes:

| Mode | Behavior |
| --- | --- |
| Run | Execute new KMC events and display the evolving microstate. |
| Pause | Stop the worker and inspect the current microstate. |
| Replay | Move forwards or backwards through accepted events at a configurable playback rate. |

The trajectory observer records only accepted events in compact 12-byte records containing site indices, reversible changes in element identities, and whether atom highlights move. Records are allocated in fixed-size blocks to avoid copying the history as it grows. Replay applies these changes on an independent physical microstate sharing the immutable geometry, with coordination maintained by its occupation-update interface. Replay restores recorded occupations directly.

When continuing an unfinished simulation, the worker returns playback to the latest recorded microstate and discards the replay copy before resuming KMC. Replay operates on the independent physical microstate.

Replay displays recorded configurations, at a playback rate measured in accepted events per computational second. Physical time, RNG state, kinetic caches and measurement accumulators continue to describe the live simulation, as do the analysis plots.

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

The GUI separates Simulation, Model, Geometry, Microstate, View and Observables. Simulation contains execution controls and progress; Model contains temperature; Geometry describes the immutable lattice; Microstate provides XYZ export; View contains rendering and camera controls. The left panel contains simulation controls and system information, followed by a compact Inspection table for selected-site properties when a site is selected. The left panel sizes its property column to the labels and its value column to typical formatted values. The wider right-hand Observables panel displays scientific measurements from the optional dealloying extension depending on the configured observers. Plots fit the available panel width:

- Phase fractions and nearest-neighbor correlation-length proxies.
- Event fluxes as functions of physical time.
- Kinetic counts for active candidates, accepted events and rejected selections, grouped by element and coordination.
- Dealloying regime classifications where the corresponding analysis is configured.

The viewer passes an empty filesystem destination to the analysis-plan factory and sets the snapshot resolution to its interactive defaults. Observers capture measurements in memory when no output destination is supplied. The dealloying extension supports selected observers. Other atomic models supply scientific panels through the same extension interface.

**Explore:** [GUI data structures](sample.h) · [extension interface](extension.h) · [dealloying plots](../../studies/dealloying/visualization/visualization.cpp) · [measurement definitions](../kmc/observers/README.md).

### 5. Display static structures

The viewer can load any already constructed and populated lattice, making it useful for inspecting initial geometries, crystal orientations and scientific illustrations.

~~~cpp
#include "dealloying/schematics/schematics.h"

auto crystal = studies::dealloying::schematics::passivation(2);

viewer::Viewer window;
window.load(crystal);
window.align_camera_to(math::Vector<3>::unit_z());

return window.exec();
~~~

Standalone mode provides camera, visualization and site inspection controls. The external lattice must outlive the viewer or remain valid until the next load.

The Microstate section provides XYZ export through the Windows save-file dialog. Export is available while paused and respects the bulk-atom visibility setting.

**Explore:** [standalone loading](viewer.cpp) · [schematic examples](../../studies/dealloying/schematics/) · [lattice library](../lattice/README.md).

### 6. Responsive rendering and incremental synchronization

The simulation and rendering operate on separate threads. The worker executes KMC or replay, while the main thread handles rendering and user interaction.

The bridge publishes packed atomic site states and dirty-index bits for changed sites and their affected neighborhoods. The renderer updates affected sites from these changes. Scientific snapshots are transferred through a separate synchronized GUI buffer.

Incremental rendering and synchronized scientific snapshots support interactive exploration of large atomic configurations. Performance depends on system size, hardware and the selected measurements.

**Explore:** [bridge](bridge.h) · [synchronization](bridge.cpp) · [atomic scene](scene/atoms.cpp).

## Design principles and scope

- **Shared simulation machinery:** interactive and batch execution use the same physical models and KMC core.
- **Scientific inspection:** display local atomic state and measured observables.
- **Nonintrusive visualization:** communicate changes through observers and synchronized snapshots.
- **Reversible microstate playback:** restore recorded physical site states directly.
- **Independent geometry exploration:** inspect standalone atomic microstates.

The reusable viewer supports `microstate::Atomic<>` through a study-independent interface. Applications may provide an optional, scene-owned `viewer::Extension` when creating a simulation or loading a static microstate. Scientific status rows, plots, moving-atom highlighting and candidate holograms are supplied by that extension. The optional `Kinetalis::dealloying_viewer` target provides the dealloying implementation, while `Kinetalis::viewer` links only core and graphics libraries. The rendering and trajectory interfaces target atomic microstates. Trajectory recording retains the full accepted-event history in memory, with storage proportional to the event count. Use the batch application for long production campaigns.

## Synchronization and replay contracts

Inspect live microstate only while the worker is paused; use synchronized bridge snapshots during execution. Replay uses recorded occupations; physical time, RNG, rate caches and measurement accumulators describe the live simulation. The full history is stored in independently allocated blocks of 65,536 records. Resuming an unfinished session restores the latest displayed state and discards the replay copy; continuing after plan completion requires a fresh analysis plan.

The viewer overrides the snapshot resolution with a minimum step interval of 100 and scale factor of 1.05, appending its own trajectory and bridge observers. When replacing a scene, the worker is stopped before the old rendering objects and analysis plan are destroyed.

## Optional scientific extensions

`Viewer::create_simulation(setup, factory, extension)` and `Viewer::load(crystal, extension)` take an optional `std::unique_ptr<viewer::Extension>`. The viewer owns the extension for the loaded scene; replacing the scene stops the worker, destroys the rendering objects and analysis plan, then releases the extension.

- A model-specific extension may implement `bind(AnalysisPlan&)` to return a collection function. Binding resolves typed observer references once before execution. The function runs on the worker at GUI snapshots and completion, populating value-owned status and sample payloads. GUI mutation belongs to the rendering thread.
- `synchronize()` executes on the rendering thread when a new synchronized batch is received; it consumes the copied payloads. `show_status()` appends rows to the observable status table, and `draw()` appends scientific panels within Observables.
- `moves_atom()` identifies process names whose two-site events transfer atom highlights. Names are resolved to process IDs at setup time.
- `append_holograms()` executes on the rendering thread only while paused, using the displayed microstate (live or replay). It appends non-pickable hologram points independently of the atomic point collection.

These holograms visualize geometric segment proposals. Determining physical transition states requires independent energetic validation.

## Further documentation

- [Viewer application](../../apps/viewer/README.md) — executable entry point and example microstate.
- [KMC](../kmc/README.md) — simulation and observer architecture.
- [KMC observers](../kmc/observers/README.md) — scientific measurements.
- [Batch](../batch/README.md) — production ensembles and automated output.
