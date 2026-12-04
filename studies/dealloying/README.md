# Dealloying study

- `model.h` and `process.h`: model composition and elementary events.
- `kinetics/`: physical rate laws and kinetic classification.
- `configurations/`: initial lattice geometry and composition.
- `setups/`: model and lattice configuration, box sizing and reference critical potentials.
- `analysis/`: simulation observers, descriptor formatting and analysis plans.
- `campaigns/`: parameter sweeps and experimental protocols.
- `postprocess/`: campaign-level data reduction.

The reference potential table is calibrated for bulk pores. Existing pore and thin-film rate-law presets, campaign seeds, parameter ranges and output conventions are retained during the organizational refactor.

Study namespaces follow the directory structure under `studies::dealloying`: `configurations`, `setups`, `kinetics` (including `kinetics::gtc`), `analysis` (including `analysis::plans`), `campaigns`, and `postprocess`. The root `model.h` defines the model aliases, `process.h` defines `process`, and descriptor-format specializations remain in `output`, the namespace of their primary template.
