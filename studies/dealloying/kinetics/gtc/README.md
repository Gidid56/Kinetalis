# Geometry-dependent transition-state coordination (GTC)

**Local geometric estimation of diffusion barriers for FCC nearest-neighbor hops.**

GTC extends nonlinear binding energetics by estimating how nearby spectators stabilize a moving atom along a geometric path. Hops with identical initial coordination can therefore have different barriers.

## Physical idea

Spectators contribute continuous Gaussian coordination weights centered on the nearest-neighbor separation. The preferred path maximizes its minimum effective coordination, with the saddle energy constrained by the final-site energy. This can distinguish terrace, step-edge and interlayer environments without relaxing the lattice.

**Explore:** [physical derivation](REFERENCE.md#effective-coordination-and-barrier).

## Canonical environment and caching

The union of endpoint nearest-neighbor shells has 18 spectator sites. A canonical bit mask makes the description independent of the order in which neighbors are stored.

~~~cpp
#include "dealloying/kinetics/gtc/path_cache.h"

using namespace studies::dealloying::kinetics::gtc;

std::uint32_t mask = 0; // illustrative empty environment
auto final_neighbors = final_coordination(mask);
auto saddle = saddle_coordination(mask);
~~~

A shared lazy cache stores geometric saddle coordination for encountered patterns. Supported one- and two-segment arcs are considered; the direct-hop midpoint is the fallback. Rate classes additionally distinguish the moving element and initial coordination. The invalidation radius is two neighbor hops.

**Explore:** [environment](environment.h) · [geometry](geometry.h) · [path cache](path_cache.h) · [algorithm details](REFERENCE.md#geometry-and-caching).

## Select the model

~~~cpp
#include "dealloying/model.h"
#include "dealloying/kinetics/gtc/gtc.h"

using GtcModel = kmc::Model<
    studies::dealloying::kinetics::gtc::GTC,
    studies::dealloying::Processes>;

kmc::Setup<GtcModel> setup;
~~~

Supply a compatible FCC lattice generator and configure physical parameters explicitly. Dissolution retains the power-law energetics; the diffusion saddle is geometry dependent.

## Scope

The model is a local geometric approximation, not a relaxed minimum-energy-path calculation. It uses restricted spectator shells, sampled paths and occupancy-based weights, without spectator chemistry or relaxation. Thesis comparisons motivate the model but do not establish an error bound for this implementation. Viewer holograms represent candidate segment proposals, not validated transition states.

See the [technical reference](REFERENCE.md) for equations, approximations, calibration differences and literature references.
