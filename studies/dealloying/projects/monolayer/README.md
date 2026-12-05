# Monolayer dealloying and lattice-gas coarsening

Two campaigns compare the evolution of Au island-size distributions on a fixed FCC(111) Pt substrate:

- dealloying(): initially occupied Ag75Au25 adsorbate plane; 0.75, 0.85, 0.95 and 1.05 V span an exploratory competition range between selective dissolution and diffusion.
- coarsening(): initially random Au occupancy of 25% of the same plane, with vacancies elsewhere. Au diffusion alone drives aggregation and coarsening; the noble inventory is comparable to that remaining after complete Ag removal.

Both use the thesis TST preset, 0.15 eV bond cost, 300 K, a nominal lateral dimension of 30 nm and lateral periodic boundaries. They use one replicate, one million accepted steps, and geometric snapshot spacing. These are adjustable starting parameters rather than recovered historical values. The gas campaign is intended to illustrate spinodal-like phase separation and subsequent coarsening; the initial state is not guaranteed to lie within a thermodynamic spinodal, and nucleation versus spinodal decomposition is not established by the setup alone.

A project-local diffusion rule permits only Ag/Au atoms and in-plane hops. Pt remains immobile and supplies coordination to the adsorbates, without becoming an active kinetic species. The recovered substrate geometry is reused, with a single occupied adsorbate plane selected explicitly. Element-specific neighbor storage must remain disabled because Pt is not in the active set. The ordinary dealloying model is not suitable for this substrate geometry. The configuration's master alloy describes the Pt support; the setup name records adsorbate composition and coverage.

ClusterDistribution scans the Au nearest-neighbor connected components at each snapshot (including periodic connections); Ag and Pt are not part of a cluster. exact.csv records cluster multiplicities at each integer size. Missing sizes mean zero, not missing snapshots; use raw per-sample exact histograms if increasing the replicate count. binned.csv additionally records all power-of-two size bins, including zero counts, and the Au inventory in each bin; it can be ensemble-averaged by step and bin with the existing aggregator. Component size is the number of Au atoms, not a fitted radius. Compare distributions using measured physical times or comparable coarsening stages, not identical step counts alone.

The batch application accepts this project's model through the campaign factory; select dealloying() or coarsening() in apps/batch/main.cpp and include campaigns.h.
