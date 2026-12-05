# Dealloying study

- `model.h` and `process.h`: model composition and elementary events.
- `kinetics/`: physical rate laws and kinetic classification.
- `configurations/`: initial lattice geometry and composition.
- `setups/`: reusable model and lattice setup factories accepting explicit model potentials and dimensions.
- `analysis/`: simulation observers, descriptor formatting and analysis plans.
- `campaigns/`: publication- or investigation-specific parameter sweeps, calibration and protocols.
- `postprocess/`: campaign-level data reduction.

The mechanism investigation lives in `campaigns/mechanism/`. Its critical-potential calibration and composition-dependent box-size presets are local to that investigation. The nanoparticle investigation lives in `campaigns/nanoparticle/` and begins with a spherical Ag-Au alloy particle size scan. Other investigations (historical thin-film work, rods and junctions, redeposition during dealloying, multicomponent alloys and GTC) can be added as separate campaign groups when their definitions are available.

Study namespaces follow the directory structure under `studies::dealloying`: `configurations`, `setups`, `kinetics` (including `kinetics::gtc`), `analysis` (including `analysis::plans`), `campaigns`, and `postprocess`. The root `model.h` defines the model aliases, `process.h` defines `process`, and descriptor-format specializations remain in `output`, the namespace of their primary template.

Non-template configuration and setup factories, analysis plans and campaign postprocessors are implemented in `.cpp` files. Their headers expose the public entry points, with default arguments on the declarations. `model.h` includes the selected kinetic model; alternative models must be included by their consumers. Investigation-specific constexpr calibration and sizing functions remain in headers.
