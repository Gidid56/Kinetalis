# Film detachment and mitigation

**Investigate the origin of film–substrate decohesion and the role of composition gradients in maintaining interfacial cohesion.**

The project reconstructs publication-related configurations and simulation protocols. Recovered settings and reconstruction choices are distinguished below; figure-level reproduction has not yet been validated.

The project collects the simulation workflows for:

- Henkelmann et al., Self-Detachment and Subsurface Densification of Dealloyed Nanoporous Thin Films, Nano Letters 22, 6787–6793 (2022), [DOI](https://doi.org/10.1021/acs.nanolett.2c02666).
- Henkelmann et al., Mitigating the Film–Substrate Decohesion in Nanoporous Metals, APL Materials 13, 091116 (2025), [DOI](https://doi.org/10.1063/5.0287477).

## Supported pillar

supported_pillar() reconstructs the geometry of Fig. 5 in the 2022 paper: a pure Au pillar of radius 2 nm and height 40 nm oriented along [111], attached to an Au base layer. The cylindrical shaft terminates in a hemispherical cap as in the conceptual geometry of Fig. 4; the stated height is interpreted as the total protruding height including the cap.

The lateral cell size (16 nm square), substrate thickness (5 nm) and top vacuum (6 nm) are explicit reconstruction defaults, not published dimensions. The box is periodic laterally and rounded to crystallographic periods. The substrate is mobile, like the pillar. Pure Au excludes Ag dissolution without a separate model. The setup uses the existing linear bond-breaking model with the historical prefactors and 0.15 eV bond cost at 300 K. The potential parameter is immaterial for this pure-Au configuration. The isolated-atom diffusion exception is retained.

The goal is to recover early necking at the substrate and tip thickening, followed by later shaft breakup; the exact trajectory and pinch-off times are not reproduction targets. 

## Campaigns

| Factory | Scientific purpose |
| --- | --- |
| `uniform_film()` | Reference thin-film densification and detachment |
| `pillar()` | Surface-driven redistribution and necking of a supported Au pillar |
| `composition_profiles()` | Compare uniform and graded alloy films |
| `decay_length_scan()` | Investigate the characteristic length of noble-metal enrichment |

### Physical parameters and reconstruction details

- uniform_film(): 2022 uniform Ag75Au25 film, 40 x 40 x 60 nm nominal box, 5 nm substrate and vacuum, 100 replicates as published. Layer-resolved elemental occupancies and accepted dissolution currents, without atomistic snapshots for all replicates.
- pillar(): supported pure-Au pillar described above.
- composition_profiles(): 2025 uniform, stepped, linear and exponential films in a 60 x 60 x 90 nm box with 7.5 nm substrate and vacuum. The recovered stepped profile has five layers from 50 to 30 at.% Au; the linear and stepped transition spans the lower half of the alloy (reconstruction choice). Exponential profile x_Au(d) = 0.25 + 0.25 exp(-d/lambda), with lambda = 18.8 nm for the principal published profile.
- decay_length_scan(): uniform reference and 2.3, 4.7, 9.4, 18.8 nm decay lengths.

All alloy films use the published (111) orientation, 300 K, 1.1 V, historical Erlebacher prefactors, 0.15 eV bond cost and maximum dissolution coordination nine. The existing isolated-atom diffusion exception is retained.

Step-based sampling and averaging follow the recovered preliminary workbooks: minimum interval 1000 accepted steps, scale 1.5, with the current observer's minimum-spacing rule. The 10^10 film and 10^9 pillar step limits are preliminary reconstruction values, not published physical-time limits. The 2025 and pillar campaigns use one realization as an adaptable default, not an asserted historical count. Increase the limit if the reported coarsening stages are not reached; reduce dimensions/steps for smoke tests. Snapshot output can be large. The profile and decay-length scans overlap intentionally, allowing independent execution.

The density profile uses total sites per atomic plane (including vacancies). The minimum Au fraction inside the film is a density proxy for cohesion, not a connectivity calculation. Published ligament widths were measured manually; do not replace them silently with correlation lengths. The current-density plots require dividing the recorded dissolution current by the actual lateral cell area. Figure-specific plotting and reproduction validation remain future work.

Curvature gradients drive redistribution via the Gibbs–Thomson chemical potential; it is the flux divergence that determines erosion and accretion. A composition gradient can reduce localized depletion and provide a denser substrate-adjacent region. These mechanisms are interpretation targets, not imposed continuum evolution equations.

## Run a campaign

~~~cpp
#include "dealloying/projects/film_detachment/campaigns.h"

// Given a batch runner for the default dealloying model:
runner.run(studies::dealloying::projects::film_detachment::composition_profiles);
~~~

Use the [batch application](../../../../apps/batch/README.md). The published-scale campaigns can be expensive; reduce dimensions, replication and step limits for smoke tests.

**Explore:** [campaigns](campaigns.cpp) · [setup factories](setups.h) · [composition profiles](profiles.h) · [current measurement](../../analysis/README.md) · [layer-resolved composition](../../../../source/output/README.md).
