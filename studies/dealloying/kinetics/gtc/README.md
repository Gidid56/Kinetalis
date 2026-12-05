# GTC: geometry-dependent transition-state coordination

The GTC model estimates diffusion barriers from the geometry of a directed FCC nearest-neighbor hop. Dissolution retains the power-law model. It is a local geometric approximation, not an atomistically relaxed minimum-energy-path calculation.

## Effective coordination and barrier

For a moving atom at position $\mathbf{x}$, each occupied spectator contributes a continuous weight centered at the nearest-neighbor separation $d_{\rm nn}$:

$$n_{\rm eff}(\mathbf{x})=\sum_j \exp\left[-\left(\frac{|\mathbf{x}-\mathbf{x}_j|-d_{\rm nn}}{d_{\rm nn}/6}\right)^2\right].$$

The binding energy is $-C n_{\rm eff}^{\,a}$, so the highest energy along a path corresponds to its minimum effective coordination. The selected path maximizes this bottleneck over admissible geometric paths. The final site's integer coordination also bounds the saddle from above:

$$n_{\rm TS}=\min\left(n_{\rm final},\max_p\min_{\mathbf{x}\in p}n_{\rm eff}(\mathbf{x})\right),\qquad B=\max(0,C[n_{\rm initial}^{a}-n_{\rm TS}^{a}]).$$

If no supported arc is admissible, the direct-hop midpoint replaces the path bottleneck. The final coordination excludes the now-vacant source.

## Geometry and caching

The union of endpoint nearest-neighbor shells, excluding the endpoints, contains 18 spectator positions: seven source-only, four common and seven target-only. A canonical crystallographic bit mask records their occupancy independently of neighbor-list ordering. FccEnvironment maps the actual lattice directions into this representation once per lattice.

The path cache precomputes one-segment arcs supported by two common neighbors and two-segment paths with a persistent common support and a three-sphere hollow junction. Required and blocking occupancy masks determine admissibility; sampled Gaussian weights determine the bottleneck (64 samples per arc). The calculation considers only the 18 spectators and truncates their Gaussian contributions beyond $1.5d_{\rm nn}$, where the weight is $\exp(-9)$. These are separate approximations.

A shared, mutex-protected lazy cache stores one saddle coordination per occupancy pattern (at most $2^{18}$). It caches geometry, not element-specific rates. The model's rate classes additionally distinguish the moving element and initial coordination. Because the target environment matters, the kinetic invalidation radius is two neighbor hops.

[geometry.cpp](geometry.cpp) also exposes candidate segment midpoints for the viewer. These visual proposals are not the complete cached paths or validated saddle positions.

The model assumes fixed FCC geometry and occupancy-based spectator weights; it does not resolve local relaxation, spectator chemistry or long-range contributions.
