# Dealloying kinetics

The process rules in [process.h](../process.h) define which lattice events can be selected; kinetic models define their rates. The default model permits Ag dissolution and nearest-neighbor diffusion of occupied sites. Diffusion to a vacant target can be rejected after selection by the target coordination criterion (with an exception for isolated atoms). The model does not contain explicit electrolyte transport.

## Electrochemical rate law

For event type $i$, ElectrochemicalInterface evaluates

$$r_i=m_i\tau_i\nu_i\exp[-G_i^\ddagger/(k_BT)].$$

Here $m_i$ is optional rate modulation, $\tau_i$ the transmission coefficient and $\nu_i$ the attempt frequency. For diffusion and dissolution, $\tau_i=1$. For the deposition rate-law implementation it depends on concentration and molar volume; deposition is not enabled in the default process collection.

The lattice barrier $B$ is supplied by the kinetic model. For diffusion $G^\ddagger=B$; for dissolution $G^\ddagger=B-\alpha e(E-E_0)$. When enabled, clamping replaces negative activation energies with zero. The two presets are distinct conventions:

| Preset | Attempt frequency | Potential reference | Clamping |
| --- | --- | --- | --- |
| tst | $k_BT/h$ unless specified | 0.535737863990985 V | enabled |
| erlebacher | diffusion $10^{13}$ Hz; dissolution $10^4$ Hz | 0 V | disabled |

The historical preset reproduces the chosen exponential rate convention, including rates above its prefactor for negative activation energies. It does not specify a historical deposition law. Model potentials and critical-potential calibrations must be interpreted with the corresponding preset and barrier definition.

## Lattice barriers

LinearBondBreaking uses $B=n\epsilon$, with default bond cost $\epsilon=0.15$ eV and initial coordination $n$. It neglects transition-state bonding and differences in local chemical environment. Its descriptor contains event type, moving element and initial coordination. Modulation multiplies the rate for a matching descriptor.

CompositionDependent uses element-pair bond costs from linear EMT tangents at coordination six. The dissolution barrier additionally includes the energy cost of removing the lattice-bound zero-coordination reference; this offset cancels for diffusion. Mixed bonds use the mean of the pure-element costs plus a pair correction.

PowerLawBondEnergy uses a positive binding magnitude $b(n)=C n^a$. Dissolution removes the full initial binding; diffusion uses $\max(0,b(n)-b(2))$, i.e. a fixed transition-state coordination of two. Coefficients and exponents are species-dependent. [GTC](gtc/README.md) replaces that fixed diffusion saddle with a local geometric calculation.

The alternative composition-dependent and power-law constructors calibrate their default reference potential against the Ag9 dissolution rate of the linear model. Replacing their constants with a preset can overwrite this calibration. The current setup factories explicitly select a preset, so inspect their settings before comparing absolute potential scales.

The model alias in [model.h](../model.h) selects the kinetics at compile time. The [mechanism calibration](../projects/mechanism/README.md) is not automatically recalibrated for alternative models.
