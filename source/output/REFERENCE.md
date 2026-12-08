# Output — technical reference

For an introduction and practical examples, see the [module README](README.md).

Observers separate numerical measurements from event execution. A Writer may be used without a filesystem destination: it still captures its internal data but skips file output. Snapshots are keyed by accepted step, not by physical time; rejected events can advance time without creating a new snapshot at that step. Finalization runs separately.

## Kinetic observables

For class $j$ with candidate-slot population $N_j$ and rate $r_j$, its selection intensity is $\Gamma_j=N_j r_j$.

- KineticStatistics records current active populations and cumulative accepted/rejected selections by descriptor.
- EventFlux calculates the residence-time average $\sum_k\Gamma_j^{(k)}\Delta t_k/\sum_k\Delta t_k$ (summed by event type). This is an expected candidate-selection intensity, not a measured accepted-event count divided by time. Relative flux is normalized by its historical maximum snapshot average.
- GroupedKineticActivity reports both the selection-weighted mean of $\Gamma_g/\Gamma$ and its residence-time-weighted mean, grouping by event, element and initial coordination without changing the underlying kinetic classes. It integrates piecewise-constant group intensities lazily using accumulated factors $1/\Gamma$ and $\Delta t/\Gamma$.

These quantities differ when the total rate fluctuates or rejection fractions are substantial.

## Geometrical observables

Phases counts lattice sites and directed same-phase nearest-neighbor pairs. With $N_p$ sites in phase $p$, $C_p$ directed same-phase pairs, nominal coordination $z$ and neighbor cutoff $d$, its reported length is

$$c_p=\frac{C_p}{zN_p},\qquad \ell_p=\frac{d}{1-c_p}.$$

This is a nearest-neighbor interfacial-density proxy, not a decay length obtained by fitting a spatial correlation function. It is zero for an absent phase and can diverge for a fully correlated phase. Comparisons presume compatible lattice topology and cutoff. The current phase definitions (pore, solid, pristine, silver) are study-specific; pristine means occupied and unmodified since initialization.

Surface tracks surface sites and broken bonds incrementally. Neither count alone is a continuum surface area. See [dealloying analysis](../../studies/dealloying/analysis/README.md) for derived morphology criteria.

## Composition profiles

CompositionProfile groups actual site coordinates along a chosen Cartesian axis into monolayers within the lattice length tolerance. Layer positions and the indexing origin are zero-reference Cartesian positions. Regularly spaced planes permit direct indexing from position using a dimensioned reciprocal spacing; irregular planes use nearest-plane lookup. Only the final nondimensional index is extracted as a scalar. No per-site layer IDs or reverse lists are stored. Only accepted occupancy changes update the layer counters; the observer compares affected sites before and after execution. Each fraction is normalized by all sites in the layer, including vacancies, unlike the global Composition observer. Output keys are step and layer, allowing step-aligned replicate averaging of both fractions and physical time. Radial shells are not part of this observer. The geometry must remain fixed during observation.

Generic stopping criteria live in [`kmc/control.h`](../kmc/control.h), independently of diagnostic output writers.
