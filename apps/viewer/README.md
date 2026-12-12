# Viewer application

The optional graphical application connects a configured physical simulation to the generic [viewer library](../../source/viewer/README.md). It currently demonstrates the Ag–Au dealloying model; observer data are presented without study-specific plotting code.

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

## Configure the scene

Edit [main.cpp](main.cpp) to select a setup and analysis plan. The dealloying viewer alias supplies the simulation type and study-specific physical adapter.

~~~cpp
#include "dealloying/visualization/viewer.h"
// Given a configured dealloying setup and analysis-plan factory:
studies::dealloying::Viewer window;
window.create(setup, factory, { .transition_paths = true });
return window.run().exec();
~~~

Omit the third argument for scientific observables only, or pass `{}` for live atomic visualization with diffusion tracking and no transition-path overlay.

A standalone atomic configuration can be shown with `window.load(crystal)`. Keep the configuration alive for the lifetime of the scene. The generic core can also display scientific observables without a physical visualization.

## Interaction

Use Run, Pause and Replay to control the session. Double-click a visible site to inspect it. While paused, this also toggles highlighting and atom tracking; right-click clears inspection and, when paused, highlights. Tracked atoms can follow declared diffusion processes. XYZ export is available while paused and respects the Bulk atoms option. Drag to rotate, Shift-drag to translate, scroll to zoom and use the camera buttons or X/Y/Z keys for axis alignment.

The Observables panel discovers data from the analysis plan. Expand individual plots as needed, switch horizontal coordinates and use log or linear axes. Plots use observer-defined units and time coordinates in seconds. Display history is bounded; use batch file output for complete scientific records. Replay retains a configurable window of recent accepted events (one billion by default, allocated on demand), not the complete history of an arbitrarily long simulation.
