# Geometry-dependent transition-state coordination (GTC)

**Local geometric estimation of diffusion barriers for FCC nearest-neighbor hops.**

GTC shares the power-law binding-energy functions with the fixed-saddle model without inheriting its rate-class catalogue or saddle assumption. It extends nonlinear binding energetics by estimating how nearby spectators stabilize a moving atom along a geometric path. Hops with identical initial coordination can therefore have different barriers.

## Physical idea

Spectators contribute continuous Gaussian coordination weights centered on the nearest-neighbor separation. The preferred path maximizes its minimum effective coordination, with the saddle energy constrained by the final-site energy. This can distinguish terrace, step-edge and interlayer environments on a fixed lattice.

**Explore:** [physical derivation](#effective-coordination-and-barrier).

## Canonical environment and caching

The union of endpoint nearest-neighbor shells has 18 spectator sites. A canonical bit mask makes the description independent of the order in which neighbors are stored.

~~~cpp
#include "dealloying/kinetics/gtc/path_cache.h"

using namespace study::dealloying::kinetics::gtc;

std::uint32_t mask = 0; // illustrative empty environment
auto final_neighbors = final_coordination(mask);
auto saddle = saddle_coordination(mask);
~~~

A shared lazy cache stores geometric saddle coordination for encountered patterns. Supported one- and two-segment arcs are considered; the direct-hop midpoint is the fallback. Rate classes additionally distinguish the moving element and initial coordination. The invalidation radius is two neighbor hops.

**Explore:** [environment](environment.h) · [geometry](geometry.h) · [path cache](path_cache.h) · [algorithm details](#geometry-and-caching).

## Select the model

~~~cpp
#include "dealloying/model.h"
#include "dealloying/kinetics/gtc/gtc.h"

using GtcModel = kmc::Model<
    study::dealloying::kinetics::gtc::GTC::Microstate,
    study::dealloying::kinetics::gtc::GTC,
    study::dealloying::Processes>;

simulation::Setup<GtcModel> setup;
~~~

Supply a compatible FCC geometry specification and physical initializer and configure physical parameters explicitly. Dissolution retains the power-law energetics; the diffusion saddle is geometry dependent.

## Scope

The model approximates diffusion barriers on a fixed lattice using restricted spectator shells, sampled paths and occupancy-based weights. Thesis comparisons motivate the approximation; a quantitative error bound requires validation of this implementation. The viewer depicts the admissible sampled paths used by the kinetic model, not independently validated physical trajectories.

## Physical motivation

Linear bond breaking assigns all hops from a given initial coordination the same saddle energy. The EMT tangent at kink coordination six suggests that this reference corresponds to a weakly coordinated atom ($n_{\rm TS}\approx2$), rather than a completely detached atom. This reference is plausible for an adatom hop across an FCC(100) terrace. GTC additionally resolves stabilization by nearby step atoms and differences between interlayer and terrace motion. Such kinetic preferences influence morphology selection even at fixed equilibrium energetics.

GTC retains a continuous, distance-weighted measure of local binding along geometrically admissible paths. The Gaussian weight describes local binding and is motivated by relaxed EMT binding-energy curves.

## Effective coordination and barrier

For a moving atom at position $\mathbf{x}$, each occupied spectator contributes a continuous weight centered at the nearest-neighbor separation $d_{\rm nn}$:

$$n_{\rm eff}(\mathbf{x})=\sum_j \exp\left[-\left(\frac{|\mathbf{x}-\mathbf{x}_j|-d_{\rm nn}}{d_{\rm nn}/6}\right)^2\right].$$

The binding energy is $-C n_{\rm eff}^{\,a}$, so the highest energy along a path corresponds to its minimum effective coordination. The selected path maximizes this bottleneck over admissible geometric paths. The final site's integer coordination supplies an upper bound on the saddle coordination (equivalently, the final-site energy is a lower bound on the maximum path energy):

$$n_{\rm TS}=\min\left(n_{\rm final},\max_p\min_{\mathbf{x}\in p}n_{\rm eff}(\mathbf{x})\right),\qquad B=\max(0,C[n_{\rm initial}^{a}-n_{\rm TS}^{a}]).$$

The direct-hop midpoint serves as the fallback when supported arcs are inadmissible. Final coordination is evaluated with the source site vacant.

## Geometry and caching

The 18 spectator positions comprise seven source-only, four common and seven target-only neighbors. `FccEnvironment` maps actual lattice directions into the canonical representation once per geometry.

The path cache precomputes one-segment arcs supported by two common neighbors and two-segment paths with a persistent common support and a three-sphere hollow junction. Required and blocking occupancy masks determine admissibility; sampled Gaussian weights determine the bottleneck (64 subdivisions per arc, including endpoints). The calculation considers only the 18 spectators and truncates their Gaussian contributions beyond $1.5d_{\rm nn}$, where the weight is $\exp(-9)$. These are separate approximations.

The lazy cache is mutex-protected and stores at most $2^{18}$ geometric saddle coordinations. The immutable path templates also retain their sampled positions for inspection.

`candidate_paths(mask)` in [path_cache.cpp](path_cache.cpp) exposes the same admissible sampled paths as the rate calculation, including the straight-hop fallback when no arc is admissible. `GTC::transition_paths` maps them to the actual hop's world coordinate frame. All admissible candidates are returned, not only the path with the best bottleneck.

## Interpretation and validation scope

The thesis illustrates the mechanism with FCC(100) terrace and step-edge hops (effective saddle coordinations about 2 and 3.1 respectively) and with an FCC(111) path through an intermediate hollow site. Nearby spectators can stabilize the saddle even when they are not at exact nearest-neighbor distance. Continuous distance weights capture this additional stabilization.

The thesis comparison with DFT barriers (Fig. 1.13) used $a=0.3$ for Au and Gaussian width $d_{\rm nn}/6$. The model uses the species-specific power-law exponent (0.25 for Au), and uses the restricted cached path construction described above. The thesis benchmark motivates the model; establishing a quantitative error bound for this path construction requires separate validation.

References: Stoltze (1994), [EMT surface energetics](https://doi.org/10.1088/0953-8984/6/45/004); Pötting, Schmickler and Jacob (2010), [Au(100) diffusion barriers](https://doi.org/10.1002/cphc.200900807); Ferrando and Tréglia (1996), [Au(111) interlayer diffusion](https://doi.org/10.1103/PhysRevLett.76.2109).
