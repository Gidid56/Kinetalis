# Dealloying study

- `model.h` and `process.h`: model composition and elementary events.
- `kinetics/`: physical rate laws and kinetic classification.
- `configurations/`: initial lattice geometry and composition.
- `setups/`: reusable model and lattice setup factories accepting explicit model potentials and dimensions.
- `schematics/`: directly populated illustrations, independent of simulation setup and kinetics.
- `analysis/`: reusable simulation observers, descriptor formatting and general analysis plans (`basic`, `statistics`).
- `projects/`: independent research projects, including their campaigns, calibration, configurations, analysis protocols and postprocessing.
- `postprocess/`: reusable campaign-level data reduction. Investigation-specific analysis plans and postprocessing live in the relevant campaign group.

The mechanism investigation lives in `projects/mechanism/`. Its critical-potential calibration, composition-dependent box-size presets, regime-based analysis plans and pore-growth/amplitude postprocessing are local to that investigation. The nanoparticle investigation lives in `projects/nanoparticle/` and begins with a spherical Ag-Au alloy particle size scan. The composition-gradient, nanorod and monolayer projects recover independent historical investigations. The [thin-film project](projects/thin_film/README.md) begins the reconstruction of the 2022 and 2025 publications with the substrate-supported Au pillar. Additional projects (redeposition during dealloying, multicomponent alloys and GTC) can be added when their definitions are available. Each project may define concrete batch campaigns in its own `campaigns.h/.cpp`.

Study namespaces follow the directory structure under `studies::dealloying`: `configurations`, `setups`, `kinetics` (including `kinetics::gtc`), `analysis` (including `analysis::plans`), `projects`, `schematics`, and `postprocess`. The root `model.h` defines the model aliases, `process.h` defines `process`, and descriptor-format specializations remain in `output`, the namespace of their primary template.

Non-template configuration and setup factories, analysis plans and campaign postprocessors are implemented in `.cpp` files. Their headers expose the public entry points, with default arguments on the declarations. `model.h` includes the selected kinetic model; alternative models must be included by their consumers. Investigation-specific constexpr calibration and sizing functions remain in headers.

`analysis::Regime` is reusable for internal-cavity studies, not a geometry-independent classifier: its passivation inventory and bifurcation metrics assume an internal pore in a binary alloy. `analysis::PoreExtent` measures directional support for a single-vacancy seed in an aligned, fully periodic FCC box and stops reporting valid geometry at boundary contact. Neither observer is part of the nanoparticle's basic analysis plan.

The spherical configuration `configurations::nanoparticle(composition, radius, padding, inverted, randomize_center)` uses fully periodic boundaries for both particles and cavities. Radius and padding must be strictly positive. The mechanism geometry scan retains its pure-Au composition, 0.5 nm padding and randomized sphere centers, with radii from 0.5 nm up to (but not including) 30 nm; the nanoparticle simulation uses a fixed center and 1 nm padding. Composition is limited to the lattice's configured active elements.

For a static passivation illustration, include `dealloying/schematics/schematics.h` and use `schematics::passivation(2)` to obtain an already populated lattice. The schematic retains its original fixed seed and requires no simulation. Use `viewer.load(lattice); viewer.exec();` to display it directly. Keep the externally owned lattice alive until the Viewer is destroyed or another lattice is loaded. Simulation controls are hidden in standalone mode.

Recovered geometries: `configurations::nanorod` and `nanorod_junction` construct fully periodic cylindrical alloys in a cube; the junction is the union of two equal perpendicular rods. The axial period is the rounded cube dimension, not a recovered historical setting. `configurations::monolayer` recovers the FCC(111) Pt/Au adsorbate geometry (200 nm nominal lateral side, 1.2 nm nominal height), with explicit coverage. It is a geometry-only factory: Pt is not an active kinetic element in the current build and there is no immobile-substrate process yet. Do not pass it to the current dealloying simulation. The independent composition-gradient investigation has its archived profile builders in `projects/composition_gradient/` and uses the optional thin-film composition callback. No historical simulation campaigns have been reconstructed from incomplete parameters.
