# Nanorods and junctions

**Compare morphology evolution in straight ligaments and geometrically distinct junctions.**

The project uses periodic cylindrical Ag–Au configurations to explore how geometry and curvature affect dissolution and atomic redistribution. A junction is represented as the union of two equal perpendicular rods.

## Campaigns

| Factory | Geometry |
| --- | --- |
| `size_scan()` | Straight rod spanning the periodic cube |
| `junction_scan()` | Union of two perpendicular periodic rods |

Both use the same parameter scan as the nanoparticle exploration:

| Parameter | Setting |
| --- | --- |
| Radii | 8, 11, 18, 30 Au display diameters |
| Au fraction | 15, 25, 35 at.% |
| Temperature and model potential | 300 K, 0.98 V |
| Kinetics | LinearBondBreaking, historical Erlebacher preset |
| Padding | 1 nm nominal |
| Replicates and stopping | One per setup, one-minute computational limit |

The rounded cube dimension defines the axial period. Time, composition, surface statistics and XYZ snapshots are recorded.

## Use

~~~cpp
#include "dealloying/projects/nanorod/campaigns.h"

// Given a batch runner for the default dealloying model:
runner.run(studies::dealloying::projects::nanorod::junction_scan);
~~~

The parameters are exploratory reconstruction defaults, not recovered historical settings. A wall-clock cap does not fix physical simulation time; use appropriate scientific stopping conditions before quantitative comparisons.

**Explore:** [campaigns](campaigns.cpp) · [geometry factories](../../configurations/README.md) · [batch application](../../../../apps/batch/README.md).
