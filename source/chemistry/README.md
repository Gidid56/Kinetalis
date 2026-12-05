# Chemistry

Element identifies an atomic species; Element::none represents an unoccupied lattice site. Atom provides tabulated atomic radii, including metallic and ionic radii where available. A display radius is a visualization choice, not necessarily a measured metallic radius.

Composition stores finite non-negative double weights. The probability of drawing species $i$ is $q_i/\sum_j q_j$. Weights may denote exact counts or relative proportions; they need not sum to 100 or be reduced to lowest terms. For example, Composition{{Ag, 75}, {Au, 25}} and Composition{{Ag, 3}, {Au, 1}} specify the same sampling probabilities. If vacancies are included, fractions refer to all sites rather than occupied sites alone.

A nonzero total weight is required when computing fractions or sampling. Fractional weights are accepted directly (e.g. 0.725 and 0.275). Exact inventories are handled by [lattice filling](../lattice/README.md), which validates integer weights and samples integer counts.

The availability of atomic data does not imply support for that species in a kinetic model. Species-specific energetic parameters belong to the study.
