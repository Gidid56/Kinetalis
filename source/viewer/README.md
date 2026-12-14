# Viewer

An interactive scientific environment for physical microstates and simulation observables. The viewer uses Magnum/OpenGL, ImGui and ImPlot. Its core does not depend on KMC, chemical occupations or a particular physical clock.

## Three independent responsibilities

| Component | Responsibility |
| --- | --- |
| [Viewer and controller](viewer.h) | Window, input, camera, selection, worker execution and scene lifetime |
| [Physical visualization](physical.h) | Convert a microstate into graphical primitives, synchronize affected sites and supply inspection controls |
| [Scientific visualization](scientific/) | Consume value-owned observer snapshots, retain display histories and render configurable plots |

A typed [session](session.h) owns the simulation and its analysis plan. The viewer interacts with its narrow type-erased execution interface. Any compatible simulation can be run and plotted without a physical scene. Physical visualization can be disabled through adapter-specific options; the default simulation-visualization trait is empty. A physical adapter can be added without changing the viewer core.

## Usage

~~~cpp
#include "viewer/viewer.h"
#include "viewer/kmc/atomic.h"
#include "dealloying/setups/setups.h"
#include "dealloying/analysis/plans.h"

using namespace physics::unit::literals;
using namespace studies::dealloying;

auto setup = setups::internal_cavity(0.10, 0.85_V, 300_K);
viewer::Application window{setup, analysis::plans::statistics};
return window.run().exec();
~~~

The typed application constructs its simulation and analysis plan at initialization, using the default visualization adapter. Supply adapter options as the third constructor argument to customize visualization:

~~~cpp
viewer::Application<Simulation> window{setup, analysis::plans::statistics,
    { .trajectory_limit = 500'000 }};
~~~

The atomic adapter automatically enumerates eligible process locations at highlighted sites while paused. It shows their endpoints and renders optional physical transition paths supplied by the process. A process can expose `transition_paths(location, state)` or `transition_paths(location, state, kinetics)` returning a range of paths, each an ordered sequence of world positions. For a new simulation algorithm, implement `SimulationVisualization<Simulation_>` with an `Options` type and a `connect(simulation, plan, options)` function. A study can select a different adapter explicitly via `Application<Simulation_, Adapter_>`, or use the default adapter with `Application<Simulation_>`. A typed application takes `(setup, factory, options = {})` in its constructor. For a plan factory function or a typed `simulation::PlanFactory`, the simulation type can be deduced from the returned analysis plan. Explicit template arguments remain available for custom adapters and other callables; the atomic adapter enables physical visualization by default. Set `.physical = false` for scientific observables only. See [the dealloying viewer](../../studies/dealloying/README.md#interactive-visualization) for a study-specific alias.

For a static atomic microstate, include `viewer/microstate/atomic.h` and `viewer/viewer.h`, then use `window.load(crystal)`. Only lvalue microstates can be loaded; the external static microstate must outlive its scene. New physical scenes are initially viewed along the z axis.

## Physical visualization

The atomic view supplies a color dropdown for elements and coordination, an element legend in element-color mode (including elements encountered during the session), bulk visibility, debug-only adjustable sphere diameter and slab slicing, site inspection, selection/highlighting, XYZ export and automatic process overlays. Read-only site inspection is available during execution. While paused, selection also toggles atom tracking and XYZ export is available. Distinct two-site events are interpreted as atomic moves for tracking and replay. This convention is appropriate for the current atomic models; multi-site reactions will require more specific transport semantics. Geometry and the camera remain independent of chemical state.

The sphere renderer accepts only graphical position, radius, color and object ID. Local updates are uploaded as a dirty range rather than unconditionally replacing the entire GPU buffer. Picking uses a separate unsigned 32-bit integer framebuffer and shader; zero denotes no selectable object. Mesh draw-count and hardware memory limits still apply. Generic line and wire-arrow rendering remains available for overlays. The coordinate axes reuse the solid arrow renderer, with X/Y/Z in red/green/blue, anchored at the origin and with a common length of 25% of the longest box extent. They are not pickable. The [orientation glyph renderer](rendering/arrows.h) draws selectable solid arrows or sphere impostors for spin configurations. Both modes share a static 12-byte position and a dynamic four-byte packed orientation per site. A single eight-sided cylinder-and-cone mesh (48 triangles) is instanced for arrows; the GPU decodes and rotates each orientation, colors it and derives the picking ID from the instance/site index.

The [state buffer](synchronization/state_buffer.h) coalesces updates per site. It publishes the latest compact state through lock-free atomics and dirty bits (16-bit packed atomic states and molecular species IDs, 32-bit spin states). The atomic adapter skips unchanged packed physical states while explicitly marking highlight changes. Immutable maximum coordination is read from geometry on the rendering thread. The spin adapter uses three signed 10-bit components, with two spare bits, and renormalizes the decoded direction. Packing changes graphical data only, never the physical microstate. Accepted spin moves publish only the affected site; neighboring sites do not need updates. The renderer uploads a contiguous dirty range of packed orientations, not lattice positions. Dispersed changes can span the whole orientation buffer. The rendering thread never reads a live mutable microstate. Paused physical inspection and overlays may access the displayed state after the worker has stopped.

## Spin visualization

Include `viewer/microstate/spin.h` for static spin states and use `window.load(state)` with an external lvalue state that outlives its view. Include `viewer/metropolis/spin.h` for live single-site spin proposals in Metropolis. The same adapter supports Ising, XY and Heisenberg models; the latter two retain their exact stored orientation in the physical state.

The view supports solid arrows, orientation-colored spheres, debug-only adjustable glyph size with fixed arrow proportions, projection (inline X/Y/Z selection), azimuth and Cartesian RGB coloring, and axis-aligned slab slicing. The slice toggle and axis share a row. All lattice-based views hide slicing when the smallest Cartesian extent of the lattice sites is less than half the nearest-neighbor distance. This uses the immutable lattice positions, not the box dimensions or current occupations. Element and spin views share slab controls and debug-only size sliders; release builds use the default dimensions. Sphere diameter defaults to nearest-neighbor spacing (independent of chemical species), arrow length to 85% of that spacing. Spin arrow and sphere sizes are stored independently. Size and slice center/width sliders snap within 1% of their range to defaults (center 0.5, width 0.1). Right-click a slider to reset or Ctrl-click to enter a precise value. These controls are shader uniforms; changing them does not upload site data. Slicing clips glyphs whose centers lie outside the slab in both rendering and picking, reducing rasterization but not the number of submitted instances. Atomic process-path lines are hidden while slicing; annotation spheres retain their own radii and are filtered by position. Double-click a glyph to inspect it; right-click clears selection. Running inspection uses the quantized display state, paused inspection uses the original spin. XYZ export is available while paused.

The shared application `kinetalis_viewer` selects a study in `apps/viewer/main.cpp`. The magnetism entry point uses the standard scientific plots for magnetization, energy and acceptance. The physical scene can be disabled with `.physical = false`. Spin replay is not implemented.

## Molecular visualization

Include `viewer/microstate/molecular.h` to load a standalone `microstate::Molecules` state using `window.load(state)`. The external lvalue state must outlive the view. The application entry point `run_molecules()` loads the [catalysis species schematic](../../studies/catalysis/schematics/README.md) directly, without a simulation setup or analysis plan. The default entry point `run_zgb()` opens the ZGB benchmark model; select `run_ruo2()`, `run_pdo()`, `run_magnetism()` or `run_dealloying()` in `apps/viewer/main.cpp` for other live simulations.

Three display modes are available:

- **Ball and stick:** reduced atomic spheres and solid cylinders connecting bonded atoms.
- **Space filling (default):** full atomic display radii, without bonds.
- **Species:** one colored sphere per occupied site, with a species legend.

Both atom-based display modes include an element legend for all elements in the species table, ordered by atomic number. Vacant adsorption sites are not rendered. All constituent atoms and bonds of a molecule share the same picking ID. Double-click inspects the adsorption site, including species, formula, atom count, bond count and charge. Selection remains at the same site as reactions change its occupation. Right-click clears selection. Debug-only size and shared slab controls select complete molecules by their lattice anchors. XYZ export is available while paused.

The initial implementation allocates fixed sphere slots per site, equal to the maximum species atom count (at least one). Unused slots have zero radius. The generic cylinder renderer instances a capped twelve-sided mesh between bond endpoints, with fixed bond-radius proportions and lighting. Its instance buffer is rebuilt after occupation or display changes in ball-and-stick mode; sphere updates remain local to changed sites. Both rendering and picking use the same cylinder geometry.

Include `viewer/kmc/molecular.h` for live KMC with `microstate::Molecules`. Its event observer publishes updated species IDs at accepted event locations. The rendering thread owns the displayed occupations. Two-site reactions are not interpreted as particle transport. Molecular replay and reaction-specific overlays are not implemented.

## Scientific visualization

Observers implement the graphics-independent [observable contract](../simulation/observable.h) as needed. The analysis plan calls the viewer's snapshot consumer immediately after each observer computes its own snapshot; configured sampling intervals are preserved.

- Named status values and scalar history curves.
- Multi-series history plots with accepted steps by default, or attempts, physical time, sweeps (when provided) or computational runtime on the horizontal axis. Observers may specify a different default using `observable::Plot::default_coordinate`. Explicit profile and distribution coordinates are unchanged.
- Profiles and distributions with independent coordinates.
- Individually collapsible plots, initially closed, with logarithmic X and linear Y axes by default, configurable log/linear scales and observer-defined units. Nonpositive coordinates are omitted on logarithmic axes. Time coordinates are shown in seconds.

Performance is reported per sampling step: ns/attempt for Metropolis and ns/step for KMC.

Scientific samples are copied through a synchronized queue. The render thread owns all plot histories. The default pending queue retains 8,192 samples, and each history curve retains up to 20,000 display samples using decimation. The interface reports discarded queue samples and decimated display points; this does not change measurement algorithms or any configured file output. For complete research data, use a batch run with persistent output rather than display history.

## Execution and replay

The controller owns the worker and stops/joins it before a scene is replaced. It handles run, pause, resume and replay, and reports worker exceptions in the GUI. A completed session cannot restart. The replay controller restores the latest recorded configuration before resuming an unfinished live run.

[Trajectory storage](trajectory/history.h) is independent of the record representation. Only the atomic adapter currently supports replay. It stores compact 12-byte reversible occupation records containing two 32-bit site indices and four bytes of change data. The immutable lattice size is validated against the record index range when replay is enabled; endpoint checks in the trusted recording path are assertions. The append cursor advances directly through uninitialized blocks of trivial records, allocated before the event executes. Replay widens indices when publishing changes. The default window retains the latest one billion accepted events; records are allocated on demand, and the full window requires 12 GB (about 11.2 GiB). Set a different limit or zero to disable recording. Old blocks are released as their records leave the retained window. Replay uses an independent physical microstate sharing immutable geometry and does not restore or change the live simulation clock, RNG, rate caches or scientific accumulators.

## Verification

Graphics-independent tests cover packed orientation precision, state coalescing, observer sampling, generic session execution, bounded scientific display histories and reversible trajectory records. Build and exercise the optional graphics application on a supported OpenGL system to verify shader compilation, picking, rendering, controls, replay, export and presentation.

## Code organization

- `session.h`, `controller.h`, `viewer.h`: independent execution and window interfaces.
- `rendering/`: graphical sphere, line and arrow primitives.
- `microstate/`: physical state visualization and reversible atomic records.
- `kmc/`: event-to-physical-view bindings.
- `synchronization/`: coalesced physical state and scientific sample transfer.
- `scientific/`: histories and generic plotting.
- `scene/`: camera, geometric boundary and axes.
