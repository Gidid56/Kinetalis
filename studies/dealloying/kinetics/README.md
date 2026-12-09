# Dealloying kinetics

**Interchangeable atomistic rate laws for selective dissolution and surface transport.**

The kinetic models share an electrochemical transition-state framework but differ in how they describe the local atomic environment and activation barriers. This allows controlled comparisons of physical approximations without replacing the KMC scheduler or elementary process rules.

## 1. Electrochemical rate conventions

The shared interface evaluates an effective activated rate

$$r_i=m_i\tau_i\nu_i\exp[-G_i^\ddagger/(k_BT)].$$

Dissolution lowers the lattice barrier by $\alpha e(E-E_0)$; diffusion is potential independent in the implemented laws.

~~~cpp
#include "dealloying/kinetics/linear_bond_breaking.h"

using namespace studies::dealloying::kinetics;
using namespace physics::unit::literals;

LinearBondBreaking law;
law.set_temperature(300_K)
    .set_potential(0.85_V)
    .set_bond_energy(0.15_eV)
    .set_electrochemical_parameters(rate_laws::erlebacher);
~~~

| Preset | Prefactors | Reference | Clamping |
| --- | --- | --- | --- |
| `tst` | $k_BT/h$ unless overridden | 0.53574 V | Enabled |
| `erlebacher` | Diffusion $10^{13}$ Hz; dissolution $10^4$ Hz | 0 V | Disabled |

These conventions can match relative rates at a reference temperature under specific assumptions, but are not generally equivalent. Model potentials require their associated convention and energetic calibration.

**Explore:** [interface and presets](electrochemical_interface.h) · [rate-law derivation](#transition-state-rate-framework) · [preset comparison](#historical-and-tst-presets).

## 2. A hierarchy of physical approximations

| Model | Barrier description | Environment |
| --- | --- | --- |
| [LinearBondBreaking](linear_bond_breaking.h) | Common cost per broken bond | Event, species, initial coordination |
| [CompositionDependent](composition_dependent.h) | Element-pair bond costs and dissolution offset | Neighbor composition |
| [PowerLawBondEnergy](power_law_bond_energy.h) | Nonlinear species-specific binding energy | Initial coordination and fixed effective saddle |
| [GTC](gtc/README.md) | Geometry-dependent diffusion saddle | Canonical FCC spectator occupancy |

The default ideal-alloy baseline uses $B=nb$ with $b=0.15$ eV. Evaluate individual rate classes directly:

~~~cpp
LinearBondBreaking::Descriptor descriptor{
    studies::dealloying::Event::dissolution,
    chemistry::Element::Ag,
    9
};

auto rate = law.rate(descriptor);
~~~

The alternative models introduce chemistry-dependent or nonlinear energetics motivated by effective-medium theory and geometric diffusion saddles. They are reduced physical models, not independently calculated electronic structures.

**Explore:** [physical derivations and parameters](#coordination-dependent-lattice-energies).

## 3. Targeted kinetic perturbations

~~~cpp
law.set_modulation({descriptor, 2.0});
~~~

This multiplies the selected linear-model rate class by two, providing a controlled way to investigate sensitivity to individual atomic processes.

**Explore:** [modulation interface](linear_bond_breaking.h) · [rate sensitivity campaign](../projects/mechanism/campaigns.cpp).

## 4. Exchange kinetic models

~~~cpp
#include "dealloying/model.h"
#include "dealloying/kinetics/power_law_bond_energy.h"

using AlternativeModel = kmc::Model<
    studies::dealloying::kinetics::PowerLawBondEnergy::ConfigurationType,
    studies::dealloying::kinetics::PowerLawBondEnergy,
    studies::dealloying::Processes>;
~~~

Construct a matching setup with a geometry specification, physical initializer and model parameters. The default setup factories use LinearBondBreaking; existing calibrations and observer compatibility must be reviewed when switching models.

## Design and scope

Separate event eligibility from physical rates; use simple baselines before introducing more detailed approximations; make energetic references and unresolved effects explicit. The interface includes a deposition rate branch, but the default processes do not enable deposition. Electrolyte transport, lattice relaxation, equilibrium and field-assisted diffusion are not resolved.

## Transition-state rate framework

Transition-state theory (TST) assigns a rate to crossing the dividing surface between initial and final basins. Its ideal prefactor $k_BT/h$ is a statistical flux scale, not the frequency of a particular vibrational mode. Replacing the full activation free energy by an effective energetic barrier absorbs unresolved entropy, solvent and recrossing effects into the parameters.

In the rate expression above, $m_i$ is optional rate modulation, $\nu_i$ is the specified prefactor (or $k_BT/h$), and $\tau_i=1$ for diffusion and dissolution. The quantity named activation Gibbs energy in code is an effective barrier, not an independently computed free energy.

For a lattice barrier $B$ supplied by the kinetic model,

$$G_{\rm dif}^\ddagger=B,\qquad G_{\rm dis}^\ddagger=B-\alpha e(E-E_0).$$

For monovalent dissolution the ionic product shifts by $-e(E-E_0)$ relative to the metal; the saddle shifts by only $-\alpha e(E-E_0)$. Thus $\alpha$ is the dimensionless potential derivative of the barrier, not necessarily a literal fractional ionic charge. The expression is the local linear-barrier approximation underlying Butler–Volmer kinetics. The default $\alpha=1$ is a modeling choice.

The kinetic reference $E_0$ is distinct from the equilibrium potential $E_{\rm eq}$ (current balance), the potential of zero charge $E_{\rm PZC}$ (zero excess surface charge), and the critical potential $E_{\rm crit}$ (morphology-selection threshold). The dissolution-only model cannot establish an electrochemical equilibrium potential on its own.

## Historical and TST presets

The TST reference in code is 0.535737863990985 V. At fixed temperature and for a single dissolving species, an energy offset or a constant prefactor ratio can be absorbed into the potential reference. For equal lattice barriers and unclamped rates, matching the historical dissolution/diffusion rate ratio to the TST convention requires

$$E_0=\frac{k_BT}{\alpha e}\ln\frac{\nu_{\rm dif}^{\rm hist}}{\nu_{\rm dis}^{\rm hist}}.$$

At 300 K and $\alpha=1$ this gives 0.53574 V. This matches relative rates, not their absolute values: the common TST prefactor at 300 K is about $6.25\times10^{12}$ Hz rather than $10^{13}$ Hz. At other temperatures the fixed offset and fixed historical prefactors no longer give the same relative rates. Clamping also breaks equivalence when activation energies are negative; it sets the barrier to zero, whereas the historical convention permits rates exceeding the prefactor.

## Coordination-dependent lattice energies

For an ideal FCC lattice, adatoms on (111) and (100) terraces have three and four nearest neighbors, respectively; kinks typically have six, terrace atoms eight or nine, and bulk atoms twelve. Coordination is a useful reduced measure of binding but does not uniquely identify a local geometry.

### LinearBondBreaking

The default uses a common positive bond-breaking cost $b=0.15$ eV for Ag and Au, giving $B=nb$ for both diffusion and dissolution. This is an ideal-alloy approximation. Its descriptor contains event type, moving element and initial coordination; modulation multiplies the rate of a matching descriptor.

The underlying linear energy can be interpreted as $\varepsilon_{\rm lat}(n)=\varepsilon_0-nb$. For diffusion, assigning the saddle energy $\varepsilon_0$ makes the offset cancel. For dissolution, a lattice-free saddle at zero energy instead costs $nb-\varepsilon_0$ before the electrochemical term. LinearBondBreaking uses a shifted reference without an explicit offset: its dissolution calibration absorbs any such contribution.

### CompositionDependent

Element-specific bond costs are motivated by tangents to effective-medium-theory (EMT) binding energies at kink coordination $n=6$, near the middle of the relevant surface-coordination range. Kinks also mediate attachment and detachment at steps. Unlike true pair bonds, these tangent slopes approximate many-body metallic cohesion over a restricted coordination interval.

| Element | Positive bond cost (eV) | Signed tangent intercept (eV) |
| --- | ---: | ---: |
| Ag | 0.120 | -1.74 |
| Cu | 0.150 | -1.92 |
| Au | 0.150 | -2.31 |

The code uses positive bond-breaking costs, so favorable mixing increases the cost. For a random binary FCC alloy, with mixing enthalpy per atom $\Delta h_{\rm mix}$,

$$b_{MN}=\frac{b_{MM}+b_{NN}}2-\frac{\Delta h_{\rm mix}}{12x_Mx_N}.$$

At equiatomic composition the corrections to the positive cost are +0.016 eV (Ag–Au), +0.030 eV (Cu–Au), and -0.027 eV (Cu–Ag). These phenomenological corrections compress alloy thermodynamics into nearest-neighbor pairs, not independently measured bond energies.

The diffusion lattice barrier is $\sum_N n_N b_{MN}$; dissolution additionally costs $-\varepsilon_0^M$. The composition-dependent descriptor counts neighbors by element, using the stored counts when enabled or scanning the source's neighbor list otherwise.

### PowerLawBondEnergy

EMT binding energies are nonlinear in coordination. A power law $\varepsilon_{\rm lat}^M(n)=-C_M n^{a_M}$ better captures this behavior. The species exponents fitted to kink and bulk energies are 0.32 (Ag), 0.27 (Cu) and 0.25 (Au).

The EMT tangent's intercept lies near a weakly coordinated state ($n\approx2$), not the isolated atom. This motivates a fixed effective saddle coordination of two in the power-law model:

$$B_{\rm dif}=\max(0,C_M[n^{a_M}-2^{a_M}]),\qquad B_{\rm dis}=C_M n^{a_M}.$$

[GTC](gtc/README.md) replaces this universal diffusion saddle with a path-dependent coordination.

The composition-dependent and power-law constructors shift their default reference potential to preserve the all-Ag, ninefold-coordinated dissolution barrier of LinearBondBreaking at the same applied potential (for the default TST constants). Replacing their constants with a preset overwrites that calibration. The model alias in [model.h](../model.h) selects the kinetic model at compile time; alternative models also require checking the setup and the [mechanism calibration](../projects/mechanism/README.md).

## Electrochemical extensions and scope

The rate-law implementation includes the reverse deposition branch,

$$G_{\rm dep}^\ddagger=E_{\rm solv}+(1-\alpha)e(E-E_0),\qquad \tau_{\rm dep}=c_M V_m^M,$$

where $E_{\rm solv}$ is a positive effective solvation-energy parameter. The dimensionless concentration factor is the availability of an ion in a lattice-site-equivalent volume in the dilute-reservoir approximation (the implementation enforces a unit interval). Despite its code name, this is not a dynamical TST recrossing coefficient. Deposition is not enabled in the default process collection, and the historical preset specifies no deposition prefactor.

The thesis also discusses a phenomenological field-assisted diffusion correction $-\beta e|E-E_{\rm PZC}|$. It would account for charging-dependent stabilization of the saddle without ion transfer. This is not implemented here; diffusion rates are potential independent. Neither the proposed symmetric field term nor a particular value of $\beta$ is a universal electrochemical law.

## References

- Eyring, *The Activated Complex in Chemical Reactions* (1935), [DOI](https://doi.org/10.1063/1.1749604).
- Andersen, Panosetti and Reuter, *A Practical Guide to Surface Kinetic Monte Carlo Simulations* (2019), [DOI](https://doi.org/10.3389/fchem.2019.00202).
- Stoltze, *Simulation of surface defects* (1994), [DOI](https://doi.org/10.1088/0953-8984/6/45/004): EMT coordination energies underlying the tangent and power-law approximations.
- Ozoliņš, Wolverton and Zunger (1998), [DOI](https://doi.org/10.1103/PhysRevB.57.6427): alloy mixing enthalpies.
- Erlebacher, *An Atomistic Description of Dealloying* (2004), [DOI](https://doi.org/10.1149/1.1784820): historical dealloying rate convention.
- Kang et al., *Understanding ion-transfer reactions in silver electrodissolution and electrodeposition from first-principles calculations and experiments* (2024), [DOI](https://doi.org/10.1039/D3SC05791G).
