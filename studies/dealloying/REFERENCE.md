# Dealloying study — technical reference

For an introduction and usage examples, see the [README](README.md).

- `model.h` and `process.h`: model composition and elementary events.
- `kinetics/`: physical rate laws and kinetic classification.
- `configurations/`: initial lattice geometry and composition.
- `setups/`: reusable model and lattice setup factories accepting explicit model potentials and dimensions.
- `schematics/`: directly populated illustrations, independent of simulation setup and kinetics.
- `analysis/`: reusable simulation observers, descriptor formatting and general analysis plans (`basic`, `statistics`).
- `projects/`: independent research projects, including their campaigns, calibration, configurations, analysis protocols and postprocessing.
- `postprocess/`: reusable campaign-level data reduction. Investigation-specific analysis plans and postprocessing live in the relevant campaign group.

The mechanism investigation lives in `projects/mechanism/`. Its critical-potential calibration, composition-dependent box-size presets, regime-based analysis plans and pore-growth/amplitude postprocessing are local to that investigation. The nanoparticle investigation lives in `projects/nanoparticle/` and begins with a spherical Ag-Au alloy particle size scan. The [film-detachment project](projects/film_detachment/README.md) combines the two thin-film publications and their composition profiles. [Nanorod](projects/nanorod/README.md) compares straight rods and junctions; [monolayer](projects/monolayer/README.md) compares dealloying and Au lattice-gas coarsening; [ternary](projects/ternary/README.md) reserves a future ideal Ag–Cu–Au example. Implemented projects provide concrete batch campaign factories in their own campaigns.h/.cpp.

Study namespaces follow the directory structure under `studies::dealloying`: `configurations`, `setups`, `kinetics` (including `kinetics::gtc`), `analysis` (including `analysis::plans`), `projects`, `schematics`, and `postprocess`. The root `model.h` defines the model aliases, `process.h` defines `process`, and descriptor-format specializations remain in `output`, the namespace of their primary template.

Non-template configuration and setup factories, analysis plans and campaign postprocessors are implemented in `.cpp` files. Their headers expose the public entry points, with default arguments on the declarations. `model.h` includes the selected kinetic model; alternative models must be included by their consumers. Investigation-specific constexpr calibration and sizing functions remain in headers.

`analysis::Regime` is reusable for internal-cavity studies, not a geometry-independent classifier: its passivation inventory and bifurcation metrics assume an internal pore in a binary alloy. `analysis::PoreExtent` measures directional support for a single-vacancy seed in an aligned, fully periodic FCC box and stops reporting valid geometry at boundary contact. Neither observer is part of the nanoparticle's basic analysis plan.

The spherical configuration `configurations::nanoparticle(composition, radius, padding, inverted, randomize_center)` uses fully periodic boundaries for both particles and cavities. Radius and padding must be strictly positive. The mechanism geometry scan retains its pure-Au composition, 0.5 nm padding and randomized sphere centers, with radii from 0.5 nm up to (but not including) 30 nm; the nanoparticle simulation uses a fixed center and 1 nm padding. Composition is limited to the lattice's configured active elements.

For a static passivation illustration, include `dealloying/schematics/schematics.h` and use `schematics::passivation(2)` to obtain an already populated lattice. The schematic retains its original fixed seed and requires no simulation. Use `viewer.load(lattice); viewer.exec();` to display it directly. Keep the externally owned lattice alive until the Viewer is destroyed or another lattice is loaded. Simulation controls are hidden in standalone mode.

Recovered geometries: `configurations::nanorod` and `nanorod_junction` construct fully periodic cylindrical alloys in a cube; the junction is the union of two equal perpendicular rods. The axial period is the rounded cube dimension, not a recovered historical setting. `configurations::monolayer` constructs a single configurable FCC adsorbate plane on Au with minimal supporting and vacuum planes (default (111)). The monolayer project restricts both dissolution and diffusion to that plane; do not pass the geometry to the unrestricted binary model.
