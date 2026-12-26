# Viewer application

The optional graphical application connects a configured physical simulation to the generic [viewer library](../../source/viewer/README.md). It defaults to Ag–Au dealloying and also supports classical magnetism and catalysis; observer data are presented without study-specific plotting code.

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

## Choose a campaign and setup

Launch `kinetalis_viewer` without arguments to inspect setup 0 of `dealloying.cavity` paused. Press **Run** or open **Campaign** to explore the [catalogue](../../studies/campaigns/README.md).

1. Choose a study and a campaign using the two adjacent dropdowns. Campaigns are grouped by the prefix of their catalogue ID (e.g. `dealloying.cavity`); IDs without a prefix appear under **(other)**. Hover over a campaign in the dropdown for its description.
2. Use the arrows or dropdowns to select a setup and, when available, a replicate. Browsing leaves the current simulation running if it was already running. **Cancel** restores the loaded selection.
3. Click **Load paused** to replace the current simulation. Inspect the initial state, then press **Run**.

**Restart** repeats the loaded sample with the same seed. **New seed** draws a fresh campaign seed. Both open paused. Loading or restarting discards the old simulation, plots and replay history before building the new sample. Save any XYZ export first.

**Copy command** copies the loaded campaign, setup, replicate and resolved campaign seed as a launch command. It reproduces the initial state, so progress and camera settings are excluded.

### Inspect setup parameters

Expand **Campaign → Setup parameters** to inspect the loaded sample. When you change the selection, the table becomes **Preview parameters** and follows the selection without starting a simulation. The simulation status continues to show the loaded sample's temperature and, for dealloying, applied potential in volts. Use **Cancel** to return to its setup details.

The table shows the requested dimensions or cell counts, crystal orientation and neighbor cutoff. **Geometry** shows the actual lattice after construction. Additional rows depend on the model. The viewer reads settings from the model, including the same kinetic settings used for batch provenance. This also exposes additional rate-law and Hamiltonian details supplied by a custom model.

| Model | Parameters |
| --- | --- |
| Ag–Au dealloying | Applied and reference potentials, temperature, charge transfer coefficient, bond energy, dissolution and diffusion prefactors, activation energy clamping, and any modulated kinetic class and rate multiplier |
| CO adsorption | Temperature, CO pressure, adsorption free energy, site area and rates |
| ZGB | CO impingement fraction and rates and the arbitrary time unit |
| Ising and chiral magnets | Temperature, exchange and, where applicable, field strength, anisotropy and DMI |

These values are read-only. Setup names can supply additional preparation details such as nominal alloy composition or particle radius.

### Launch from the command line

~~~sh
kinetalis_viewer --list
kinetalis_viewer --info magnetism.ising
kinetalis_viewer magnetism.ising --setup 1
kinetalis_viewer catalysis.zgb
~~~

Naming a campaign starts it immediately. Setup and replicate indices start at zero and default to zero. Setup numbers match the rows in `--info`. The viewer prints both the campaign seed and the derived sample seed.

### Reproduce a batch sample

Run `kinetalis_viewer --info dealloying.passivation` to see the setup and replicate counts. For example, to select the third replicate of the second setup, run

~~~sh
kinetalis_viewer dealloying.passivation --setup 1 --replicate 2
~~~

For runs with a custom or random seed, append `--seed` followed by the **campaign** seed from `campaign.txt`. Verify the printed sample seed against the corresponding row in `samples.csv`. Use `--seed random` for a fresh realization.

This starts the simulation from its initial state. It requires the same campaign definition, setup order, build and numerical environment for exact agreement. Wall-clock stopping limits can terminate at different events. Older topology-only internal cavity runs used site zero and require the original revision for reproduction.

Use `--help`, `--version`, `--list` or `--info ID` without opening a graphics window. Large research setups may need more memory than a batch worker because the viewer also retains positions and display state.

## Configure a custom scene in C++

The dealloying viewer alias supplies the simulation type and generic atomic KMC adapter.

~~~cpp
#include "dealloying/viewer.h"
// Given a configured dealloying setup and analysis-plan factory:
study::dealloying::Viewer window{setup, factory};
return window.run().exec();
~~~

For magnetic simulations, use the same entry point with study-provided setup and analysis factories:

~~~cpp
#include "magnetism/viewer.h"
#include "magnetism/parameters.h"
#include "magnetism/setups/setups.h"
#include "magnetism/analysis/plans.h"

using namespace physics::unit::literals;
using namespace study::magnetism;
using SpinModel = model::Heisenberg;
SpinModel model{300_K};
model.hamiltonian().set(hamiltonian::ferromagnetic);
auto setup = setup::random(model);
Viewer window{setup, analysis::plan::statistics<SpinModel>};
return window.run().exec();
~~~

Live atomic visualization, tracking and eligible process overlays are automatic. Set `.physical = false` for scientific observables only, or `.trajectory_limit = 0` to disable replay.

A standalone atomic configuration can be shown with a generic `viewer::Viewer window;` followed by `window.load(crystal)`. Keep the configuration alive for the lifetime of the scene. The generic core can also display scientific observables without a physical visualization.

## Interaction

Use Run, Pause and Replay to control the session. Double-click a visible site to inspect it. While paused, this also toggles highlighting and atom tracking; right-click clears inspection and, when paused, highlights. Tracked atoms follow distinct two-site events. XYZ export is available while paused and respects the Bulk atoms option. Drag to rotate, Shift-drag to translate, scroll to zoom and use the camera buttons or X/Y/Z keys for axis alignment.

The Observables panel discovers data from the analysis plan. Expand individual plots as needed, switch horizontal coordinates and use log or linear axes. Plots use observer-defined units and time coordinates in seconds. Display history is bounded; use batch file output for complete scientific records. Replay retains a configurable window of recent accepted events (one billion by default, allocated on demand), not the complete history of an arbitrarily long simulation.
