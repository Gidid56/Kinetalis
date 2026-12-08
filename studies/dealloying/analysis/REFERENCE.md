# Dealloying analysis — technical reference

For an introduction and usage examples, see the [README](README.md).

These observers convert lattice measurements into study-specific quantities. They do not modify rates or impose a physical evolution law. The individual projects select thresholds and sampling schedules.

## Regime detection

Regime uses the total vacancy volume $V_p$ to form the volume-equivalent spherical radius $R_V=(3V_p/4\pi)^{1/3}$. Bifurcation is detected from $R_V/\ell_p$ exceeding a configured threshold, where $\ell_p$ is the [nearest-neighbor correlation-length proxy](../../../source/output/REFERENCE.md). This is an operational shape criterion, not explicit counting of connected branches.

Passivation is evaluated from the inventory ratio

$$f_{\rm pas}=\frac{x_0}{1-x_0}\frac{N_p}{N_s},$$

where $x_0$ is the noble fraction of the master alloy, $N_p$ the number of vacant sites and $N_s$ the number of surface sites. In a binary alloy initially without appreciable porosity, selective dissolution of the less noble species releases a noble inventory proportional to $x_0 N_p/(1-x_0)$. The ratio compares that inventory with the number of sites available for a passivating layer. It is not a direct measurement of surface coverage.

Porous is detected from the remaining pristine fraction; arrested is detected from the dissolution flux relative to its historical maximum. Arrest is an operational rate threshold, not a proof of zero future activity. These criteria presume internal dealloying of a binary alloy; external vacuum or unrelated cavities would contaminate the inventory and volume.

## Directional pore extent

PoreExtent measures eight support distances along the positive and negative {111} normals relative to the original vacancy. It requires an aligned, rectangular, fully periodic FCC box with one initial vacancy. The maximum projection is taken over all vacancies; it is not a radial fit or a connected-component analysis. Data become invalid once any vacancy enters the boundary margin of one neighbor distance, avoiding interpretation of wrapped positions as a continuous pore.

Electrochemistry instead measures actual charge transfers from accepted events and reports interval currents from charge increments divided by elapsed physical time.

See the [mechanism project](../projects/mechanism/README.md) for the specific regime thresholds and first-passage reductions.
