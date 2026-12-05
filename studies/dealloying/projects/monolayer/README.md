# Monolayer dealloying and lattice-gas coarsening

The two campaigns compare the development of lateral structure in one FCC(111) monolayer on Au:

- dealloying(): Ag75Au25 monolayer, with model potentials 0.75, 0.85, 0.95 and 1.05 V.
- coarsening(): randomly occupied Au monolayer at 25% coverage. Diffusion alone drives phase separation and coarsening.

Both use the TST preset, 0.15 eV bond cost, 300 K, lateral periodic boundaries and a nominal 30 nm side length. One replicate and one million accepted steps are adjustable demonstration defaults, not recovered historical settings.

The Au substrate is immobile. Project-local source and target predicates restrict both dissolution and diffusion to the same crystallographic plane; the substrate contributes ordinary nearest-neighbor coordination to the mobile atoms. No Pt surrogate or extra kinetic species is required. The geometry uses one interplanar interval of width d111 = a/sqrt(3) to select the mobile plane; lower planes are filled with Au, upper planes are vacant. The master-alloy metadata describes the support; the setup name records the adsorbate composition.

Only standard diagnostic and configuration output is enabled for now. The historical analysis used broken in-plane bonds to estimate the effective circumference-to-area ratio of Au domains. This can be recovered from snapshots later: count boundary bonds from Au to non-Au sites in the mobile plane only, and normalize by the Au site count (with the corresponding lattice-geometric conversion if a dimensional perimeter/area is required). The ratio is a characteristic size proxy, not a complete size distribution. Neither cluster counting nor a new observer is needed at present.

The lattice-gas run illustrates phase separation; a thermodynamic spinodal assignment has not been validated. Select the campaign factory in apps/batch/main.cpp.
