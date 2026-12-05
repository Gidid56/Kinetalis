# Thin-film decohesion and mitigation

The project will collect the simulation workflows for:

- Henkelmann et al., Self-Detachment and Subsurface Densification of Dealloyed Nanoporous Thin Films, Nano Letters 22, 6787–6793 (2022), [DOI](https://doi.org/10.1021/acs.nanolett.2c02666).
- Henkelmann et al., Mitigating the Film–Substrate Decohesion in Nanoporous Metals, APL Materials 13, 091116 (2025), [DOI](https://doi.org/10.1063/5.0287477).

## Supported pillar

supported_pillar() reconstructs the geometry of Fig. 5 in the 2022 paper: a pure Au pillar of radius 2 nm and height 40 nm oriented along [111], attached to an Au base layer. The cylindrical shaft terminates in a hemispherical cap as in the conceptual geometry of Fig. 4; the stated height is interpreted as the total protruding height including the cap.

The lateral cell size (16 nm square), substrate thickness (5 nm) and top vacuum (6 nm) are explicit reconstruction defaults, not published dimensions. The box is periodic laterally and rounded to crystallographic periods. The substrate is mobile, like the pillar. Pure Au excludes Ag dissolution without a separate model. The setup uses the existing linear bond-breaking model with the historical prefactors and 0.15 eV bond cost at 300 K. The potential parameter is immaterial for this pure-Au configuration. The isolated-atom diffusion exception is retained.

The goal is to recover early necking at the substrate and tip thickening, followed by later shaft breakup; the exact trajectory and pinch-off times are not reproduction targets. Campaigns and depth-profile analysis are not yet implemented. The archived composition-gradient builders remain in the sibling composition_gradient project until the combined campaigns are integrated.
