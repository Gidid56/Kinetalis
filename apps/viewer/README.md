# Viewer application

The optional graphical application connects a configured physical simulation to the generic [viewer library](../../source/viewer/README.md). It defaults to classical Heisenberg magnetism and also supports Ag–Au dealloying; observer data are presented without study-specific plotting code.

## Build and run

~~~powershell
git submodule update --init --recursive
cmake --preset windows-viewer-release
cmake --build --preset build-windows-viewer-release
Push-Location .\build\windows-viewer-release\Release\bin
.\kinetalis_viewer.exe
Pop-Location
~~~

Run from the output directory so the shaders and font can be found.

The default scene is a chiral Heisenberg spin simulation, viewed along the z axis. Select a different spin model in `run_magnetism()` or call `run_dealloying()` from `main()` instead.

## Configure the scene

Edit [main.cpp](main.cpp) to select a setup and analysis plan. The dealloying viewer alias supplies the simulation type and generic atomic KMC adapter.

~~~cpp
#include "dealloying/viewer.h"
// Given a configured dealloying setup and analysis-plan factory:
study::dealloying::Viewer window{setup, factory};
return window.run().exec();
~~~

For magnetic simulations, use the same entry point with study-provided setup and analysis factories:

~~~cpp
#include "magnetism/viewer.h"
#include "magnetism/energy_parameter.h"
#include "magnetism/setups/setups.h"
#include "magnetism/analysis/plans.h"

using namespace physics::unit::literals;
using namespace study::magnetism;
using SpinModel = model::Heisenberg;
SpinModel model{300_K};
model.hamiltonian().set(energy_parameter::exchange::ferromagnetic);
auto setup = setup::random(model);
Viewer window{setup, analysis::plan::statistics<SpinModel>};
return window.run().exec();
~~~

Live atomic visualization, tracking and eligible process overlays are automatic. Set `.physical = false` for scientific observables only, or `.trajectory_limit = 0` to disable replay.

A standalone atomic configuration can be shown with a generic `viewer::Viewer window;` followed by `window.load(crystal)`. Keep the configuration alive for the lifetime of the scene. The generic core can also display scientific observables without a physical visualization.

## Interaction

Use Run, Pause and Replay to control the session. Double-click a visible site to inspect it. While paused, this also toggles highlighting and atom tracking; right-click clears inspection and, when paused, highlights. Tracked atoms follow distinct two-site events. XYZ export is available while paused and respects the Bulk atoms option. Drag to rotate, Shift-drag to translate, scroll to zoom and use the camera buttons or X/Y/Z keys for axis alignment.

The Observables panel discovers data from the analysis plan. Expand individual plots as needed, switch horizontal coordinates and use log or linear axes. Plots use observer-defined units and time coordinates in seconds. Display history is bounded; use batch file output for complete scientific records. Replay retains a configurable window of recent accepted events (one billion by default, allocated on demand), not the complete history of an arbitrarily long simulation.
