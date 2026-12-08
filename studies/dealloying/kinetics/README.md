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

**Explore:** [interface and presets](electrochemical_interface.h) · [rate-law derivation](REFERENCE.md#transition-state-rate-framework) · [preset comparison](REFERENCE.md#historical-and-tst-presets).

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
    kmc::event::Type::dissolution,
    chemistry::Element::Ag,
    9
};

auto rate = law.rate(descriptor);
~~~

The alternative models introduce chemistry-dependent or nonlinear energetics motivated by effective-medium theory and geometric diffusion saddles. They are reduced physical models, not independently calculated electronic structures.

**Explore:** [physical derivations and parameters](REFERENCE.md#coordination-dependent-lattice-energies).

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
    studies::dealloying::kinetics::PowerLawBondEnergy,
    studies::dealloying::Processes>;
~~~

Construct a matching setup with a lattice generator and model parameters. The default setup factories use LinearBondBreaking; existing calibrations and observer compatibility must be reviewed when switching models.

## Design and scope

Separate event eligibility from physical rates; use simple baselines before introducing more detailed approximations; make energetic references and unresolved effects explicit. The interface includes a deposition rate branch, but the default processes do not enable deposition. Electrolyte transport, lattice relaxation, equilibrium and field-assisted diffusion are not resolved.

See the [technical reference](REFERENCE.md) for equations, physical motivation, parameter tables and literature references.
