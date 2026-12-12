# Dealloying visualization

The study-specific viewer component supplies only an optional transition-path overlay. Scientific panels are generated from the analysis observers' descriptions. The atomic KMC adapter can be configured to track highlights across diffusion events.

`visualization::transition_paths(diffusion)` constructs a paused-state overlay callback for highlighted sites. It displays geometric GTC candidate positions and eligible destinations as non-selectable spheres. These are candidate paths, not independently validated physical transition states.

See [the viewer application](../../../apps/viewer/main.cpp) for the binding and [the viewer library](../../../source/viewer/README.md) for its interfaces.
