# Viewer application

**Interactively explore atomic configurations, kinetic mechanisms and structural evolution.**

The viewer executable connects a chosen study setup and analysis plan to the graphical [viewer library](../../source/viewer/README.md). It is intended for interactive scientific exploration before or alongside production batch campaigns.

## Build and launch

Initialize the graphical Git submodules, then build the optional viewer target. On Windows, select **Windows | Viewer | Release** in Visual Studio, or use an MSVC Developer PowerShell:

~~~powershell
git submodule update --init --recursive
cmake --preset windows-viewer-release
cmake --build --preset build-windows-viewer-release

Push-Location .\build\windows-viewer-release\Release\bin
.\kinetalis_viewer.exe
Pop-Location
~~~

Run from the executable's output directory so the copied shader and font resources are found. The viewer requires an OpenGL-capable system. See the [root README](../../README.md#interactive-viewer) for dependencies.

## Choose the simulation

The current [main.cpp](main.cpp) runs an internal-cavity Ag–Au dealloying simulation with 10 at.% Au, a model potential of 0.85 V, a temperature of 300 K and a nominal box side of 30 nm.

Change the setup and analysis-plan factory to explore other geometries or measurements:

~~~cpp
using namespace physics::unit::literals;
using namespace studies::dealloying;

viewer::Viewer window;

auto setup = setups::nanoparticle(
    0.25, 0.98_V, 300_K, 8_nm, 1_nm);

window.create_simulation(setup, analysis::plans::statistics,
    std::make_unique<visualization::Visualization>(
        setup.model.processes().get<process::Diffusion>()));

return window.run().exec();
~~~

The example uses a nominal particle radius of 8 nm and 1 nm padding. The available setup and analysis factories are defined in [setups.h](../../studies/dealloying/setups/setups.h) and [plans.h](../../studies/dealloying/analysis/plans.h). Rebuild after changing the entry point.

Use the same setup definitions in the batch application when exploring a configuration intended for statistical analysis.

## Interactive controls

| Control | Purpose |
| --- | --- |
| Run / Pause | Execute new events or stop the simulation for inspection. |
| Replay | Revisit accepted events, forwards or backwards, at a configurable rate. |
| Elements / Coordination / ID / Pristine | Change the atomic representation. |
| Bulk / Axes / Frame | Toggle bulk sites and geometric context. |
| Double-click | Select a site and inspect its local atomic state. |
| X, Y, Z / Home | Align the camera to an axis or reset it. |

The statistics analysis plan adds structural and kinetic observations to the basic plan. The optional dealloying extension shows supported in-memory measurements alongside the atomic configuration. Include `dealloying/visualization/visualization.h` to use it. Historical replay does not rewind physical time, RNG state or the analysis plots.

See the [viewer feature overview](../../source/viewer/README.md) for details and [synchronization and replay contracts](../../source/viewer/README.md#synchronization-and-replay-contracts) for synchronization and trajectory semantics.

## Display a static lattice

A simulation is not required for geometry inspection. For example, use a preconstructed passivation schematic:

~~~cpp
#include "dealloying/schematics/schematics.h"

// Inside run_viewer():
auto crystal = studies::dealloying::schematics::passivation(2);

viewer::Viewer window;
window.load(crystal);

return window.exec();
~~~

The external lattice must outlive the viewer. In standalone mode, the camera and site-inspection controls remain available without a KMC model or trajectory.

## Scope

The executable currently selects configurations in C++, not through a runtime campaign menu. The executable supplies dealloying-specific analysis panels through the optional study extension; the viewer library itself is study-independent. Full trajectory recording grows with the number of accepted events (12 bytes per event, plus small block overhead). For long simulations and raw scientific datasets, use [kinetalis_batch](../batch/README.md).
