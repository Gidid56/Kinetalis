# Mechanism of structure formation during electrochemical dealloying

This investigation covers critical potential, subcritical passivation, pore growth, amplitude profiles, bifurcation, morphology, rate sensitivity and spherical geometry.

- `campaigns.h/.cpp`: campaign declarations and definitions, including their parameter scans and seeds.
- `reference_critical_potential.h`: calibrated bulk-cavity reference potentials, interpolation and rounding for this investigation.
- `box_size.h`: investigation-specific box-size presets and composition scaling.
- `setups.h/.cpp`: converts the investigation's overpotentials and sizing presets into explicit inputs for the reusable dealloying setup factory.
- `plans.h/.cpp`: mechanism-specific observer combinations, sampling resolutions, regime thresholds and stopping criteria; reuse the general `analysis::plans::basic` plan.
- `postprocess/`: pore-growth first-passage statistics and amplitude profiles, including their campaign callbacks. The amplitude analysis uses the inventory-based passivation-radius model.

The calibration belongs to the current bulk-cavity rate-law convention; it is not a universal critical potential or a validated thin-film reference. Historical investigations should record their own model, calibration and original revision. The spherical geometry scan covers positive radii from 0.5 nm to 29.5 nm in increments of 0.5 nm for both particles and cavities. The previous zero-radius cases are excluded.
