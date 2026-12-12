# Film detachment and mitigation

**Investigate the origin of film–substrate decohesion and the role of composition gradients in maintaining interfacial cohesion.**

The project provides publication-based simulation protocols for thin-film densification, supported-pillar morphology and composition-gradient engineering. The scientific basis is described in:

- Henkelmann et al., Self-Detachment and Subsurface Densification of Dealloyed Nanoporous Thin Films, Nano Letters 22, 6787–6793 (2022), [DOI](https://doi.org/10.1021/acs.nanolett.2c02666).
- Henkelmann et al., Mitigating the Film–Substrate Decohesion in Nanoporous Metals, APL Materials 13, 091116 (2025), [DOI](https://doi.org/10.1063/5.0287477).

## Campaigns

| Factory | Scientific purpose |
| --- | --- |
| `uniform_film()` | Reference thin-film densification and detachment |
| `pillar()` | Surface-driven redistribution and necking of a supported Au pillar |
| `composition_profiles()` | Compare uniform and graded alloy films |
| `decay_length_scan()` | Investigate the characteristic length of noble-metal enrichment |

### Supported pillar

`supported_pillar()` defines a pure Au pillar of radius 2 nm and total protruding height 40 nm, oriented along [111] and attached to a mobile Au base layer. A hemispherical cap terminates the cylindrical shaft. The geometry follows Figs. 4–5 of the 2022 publication, with a nominal 16 nm square lateral cell, 5 nm substrate thickness and 6 nm top vacuum. Lateral periodic dimensions are rounded to crystallographic periods.

The pure-Au microstate evolves through diffusion at 300 K using linear bond-breaking kinetics, Erlebacher prefactors and a 0.15 eV bond cost. The study examines early necking near the substrate, tip thickening and subsequent shaft breakup.

### Alloy films

- `uniform_film()`: Ag75Au25 film, nominal 40 × 40 × 60 nm box, 5 nm substrate and vacuum, and 100 independent replicates. Measurements include layer-resolved elemental occupancies and accepted dissolution currents.
- `composition_profiles()`: uniform, stepped, linear and exponential alloy profiles in a nominal 60 × 60 × 90 nm box with 7.5 nm substrate and vacuum. The stepped profile has five layers from 50 to 30 at.% Au. Linear and stepped transitions span the lower half of the alloy. The exponential profile follows $x_{\rm Au}(d)=0.25+0.25\exp(-d/\lambda)$, with $\lambda=18.8$ nm for the principal profile.
- `decay_length_scan()`: uniform reference and exponential profiles with decay lengths 2.3, 4.7, 9.4 and 18.8 nm.

All alloy films use the (111) orientation, 300 K, 1.1 V, Erlebacher prefactors, a 0.15 eV bond cost and a maximum dissolution coordination of nine. The diffusion rules include a dedicated treatment of isolated atoms.

### Sampling and measurements

Step-based sampling uses a minimum interval of 1,000 accepted steps and a scale factor of 1.5. Film and pillar campaigns use accepted-step limits of $10^{10}$ and $10^9$, respectively. The composition-profile, decay-length and pillar campaigns use one realization per setup; adjust replication and run length to the scientific objective. The profile and decay-length scans can be executed independently.

Layer-resolved Au fractions use all sites per atomic plane, including vacancies. The minimum Au fraction inside the film provides a density proxy for interfacial cohesion. Current density is obtained from the accepted dissolution current divided by the actual lateral cell area. The publications use manually measured ligament widths; correlation-length observables represent a distinct size measure.

Curvature gradients drive redistribution through the Gibbs–Thomson chemical potential; flux divergence determines erosion and accretion. Composition gradients can reduce localized depletion and provide a denser substrate-adjacent region. The atomistic simulation resolves the resulting morphology through its local event rules.

### Parameter provenance and validation

The uniform-film dimensions and replicate count, the supported pillar radius and height, the alloy-film kinetic parameters, and the principal exponential decay length follow the cited publications. The supported-pillar lateral dimensions, substrate and vacuum, the cap-height interpretation and the lower-half linear and stepped transition extents are explicit geometric modeling choices. The five-layer stepped profile and sampling settings follow preliminary study workbooks. The step limits and single-realization defaults define configurable demonstration protocols.

These workflows target the published morphological mechanisms and provide starting points for quantitative studies. Figure-level reproduction, including trajectory timing and pinch-off statistics, requires separate validation and figure-specific measurement protocols.

## Run a campaign

~~~cpp
#include "dealloying/projects/film_detachment/campaigns.h"

// Given a batch runner for the default dealloying model:
runner.run<studies::dealloying::Simulation>(studies::dealloying::projects::film_detachment::composition_profiles);
~~~

Use the [batch application](../../../../apps/batch/README.md). The published-scale campaigns can be expensive; reduce dimensions, replication and step limits for smoke tests.

**Explore:** [campaigns](campaigns.cpp) · [setup factories](setups.h) · [composition profiles](profiles.h) · [current measurement](../../analysis/README.md) · [layer-resolved composition](../../../../source/kmc/observers/README.md).
