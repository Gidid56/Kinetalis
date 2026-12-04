# Dealloying study

- `model.h` and `process.h`: model composition and elementary events.
- `kinetics/`: physical rate laws and kinetic classification.
- `configurations/`: initial lattice geometry and composition.
- `setups/`: model and lattice configuration, box sizing and reference critical potentials.
- `analysis/`: simulation observers, descriptor formatting and analysis plans.
- `campaigns/`: parameter sweeps and experimental protocols.
- `postprocess/`: campaign-level data reduction.

The reference potential table is calibrated for bulk pores. Existing pore and thin-film rate-law presets, campaign seeds, parameter ranges and output conventions are retained during the organizational refactor.
