# GTC: geometry-dependent transition-state coordination — technical reference

For an introduction and usage examples, see the [README](README.md).

The GTC model estimates diffusion barriers from the geometry of a directed FCC nearest-neighbor hop. Dissolution retains the power-law model. It is a local geometric approximation, not an atomistically relaxed minimum-energy-path calculation.

## Physical motivation

Linear bond breaking assigns all hops from a given initial coordination the same saddle energy. The EMT tangent at kink coordination six suggests that this reference corresponds to a weakly coordinated atom ($n_{\rm TS}\approx2$), rather than a completely detached atom. This is plausible for an adatom hop across an FCC(100) terrace, but suppresses the additional stabilization provided by nearby step atoms. It also cannot distinguish interlayer motion from motion along a terrace. Such kinetic preferences matter during morphology selection even when the same equilibrium energetics are used.

GTC retains a continuous, distance-weighted measure of local binding along geometrically admissible paths. The Gaussian weight is a descriptor motivated by relaxed EMT binding-energy curves, not a pair potential or a calculation of elastic relaxation.

## Effective coordination and barrier

For a moving atom at position $\mathbf{x}$, each occupied spectator contributes a continuous weight centered at the nearest-neighbor separation $d_{\rm nn}$:

$$n_{\rm eff}(\mathbf{x})=\sum_j \exp\left[-\left(\frac{|\mathbf{x}-\mathbf{x}_j|-d_{\rm nn}}{d_{\rm nn}/6}\right)^2\right].$$

The binding energy is $-C n_{\rm eff}^{\,a}$, so the highest energy along a path corresponds to its minimum effective coordination. The selected path maximizes this bottleneck over admissible geometric paths. The final site's integer coordination supplies an upper bound on the saddle coordination (equivalently, the final-site energy is a lower bound on the maximum path energy):

$$n_{\rm TS}=\min\left(n_{\rm final},\max_p\min_{\mathbf{x}\in p}n_{\rm eff}(\mathbf{x})\right),\qquad B=\max(0,C[n_{\rm initial}^{a}-n_{\rm TS}^{a}]).$$

If no supported arc is admissible, the direct-hop midpoint replaces the path bottleneck. The final coordination excludes the now-vacant source.

## Geometry and caching

The union of endpoint nearest-neighbor shells, excluding the endpoints, contains 18 spectator positions: seven source-only, four common and seven target-only. A canonical crystallographic bit mask records their occupancy independently of neighbor-list ordering. FccEnvironment maps the actual lattice directions into this representation once per lattice.

The path cache precomputes one-segment arcs supported by two common neighbors and two-segment paths with a persistent common support and a three-sphere hollow junction. Required and blocking occupancy masks determine admissibility; sampled Gaussian weights determine the bottleneck (64 subdivisions per arc, including endpoints). The calculation considers only the 18 spectators and truncates their Gaussian contributions beyond $1.5d_{\rm nn}$, where the weight is $\exp(-9)$. These are separate approximations.

A shared, mutex-protected lazy cache stores one saddle coordination per occupancy pattern (at most $2^{18}$). It caches geometry, not element-specific rates. The model's rate classes additionally distinguish the moving element and initial coordination. Because the target environment matters, the kinetic invalidation radius is two neighbor hops.

[geometry.cpp](geometry.cpp) also exposes candidate segment midpoints for the viewer. These visual proposals are not the complete cached paths or validated saddle positions.

The model assumes fixed FCC geometry and occupancy-based spectator weights; it does not resolve local relaxation, spectator chemistry or long-range contributions.

## Interpretation and validation scope

The thesis illustrates the mechanism with FCC(100) terrace and step-edge hops (effective saddle coordinations about 2 and 3.1 respectively) and with an FCC(111) path through an intermediate hollow site. Nearby spectators can stabilize the saddle even when they are not at exact nearest-neighbor distance. This is why integer midpoint coordination alone is insufficient.

The thesis comparison with DFT barriers (Fig. 1.13) used $a=0.3$ for Au and Gaussian width $d_{\rm nn}/6$. The current implementation inherits the species-specific power-law exponent (0.25 for Au), and uses the restricted cached path construction described above. The thesis benchmark is motivation for the geometric model, not a validated error bound for this implementation.

References: Stoltze (1994), [EMT surface energetics](https://doi.org/10.1088/0953-8984/6/45/004); Pötting, Schmickler and Jacob (2010), [Au(100) diffusion barriers](https://doi.org/10.1002/cphc.200900807); Ferrando and Tréglia (1996), [Au(111) interlayer diffusion](https://doi.org/10.1103/PhysRevLett.76.2109).
