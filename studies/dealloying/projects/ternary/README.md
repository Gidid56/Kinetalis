# Ternary dealloying

**Planned extension to Ag–Cu–Au alloys.**

The intended starting point is a random ideal solid-solution particle with Ag and Cu dissolving and Au retained. This would provide a minimal multicomponent demonstration before introducing species-specific electrochemical energetics.

## Proposed baseline

| Parameter | Intended choice |
| --- | --- |
| Geometry | Simple spherical particle |
| Temperature | 300 K |
| Rate convention | TST |
| Bond-breaking cost | Common 0.15 eV |

## Implementation status

No campaign or core extension is implemented. The current binary active-element configuration is deliberately unchanged. Supporting this project requires reviewing the kinetic class layout, process eligibility for multiple dissolving elements and species-specific dissolution parameters.

The general [chemistry library](../../../../source/chemistry/README.md) already supports multicomponent site fractions, but this does not establish support for a new species throughout the dealloying model.

**Explore:** [kinetics](../../kinetics/README.md) · [model](../../model.h) · [lattice configuration](../../../../source/lattice/types.h).
