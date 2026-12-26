# Studies

**Physical models and research workflows built on the Kinetalis framework.**

The studies layer specifies the physics and scientific questions that the general-purpose core deliberately leaves open. A study defines a physical model, initial configurations, analysis protocols and campaigns. The applications select these definitions and execute them using shared lattice, simulation and analysis libraries.

| Study | Microstate | Algorithm | Physical models |
| --- | --- | --- | --- |
| [Dealloying](dealloying/README.md) | Elements | Kinetic Monte Carlo | Selective dissolution, surface diffusion and nanoporous morphology evolution |
| [Catalysis](catalysis/README.md) | Molecules and atomic species | Kinetic Monte Carlo | Adsorption, surface reactions and desorption; ZGB, RuO₂(110) and PdO(101) |
| [Magnetism](magnetism/README.md) | Spins | Metropolis Monte Carlo | Ising, XY and Heisenberg models, exchange, anisotropy, DMI and magnetic fields |

Dealloying is the original research application; catalysis and magnetism provide additional physical models and reference workloads for the general framework. See each study's documentation for its assumptions and validation scope.

## Discover campaigns

The [campaign catalogue](campaigns/README.md) provides six small examples and a selection of research campaigns through one C++ interface. List experiments without building lattices, then select a typed campaign by ID.

## Building a new study

| Component | Responsibility |
| --- | --- |
| Processes and kinetics | Define eligible events and evaluate their rates for KMC. |
| Hamiltonian and proposals | Define the energy and candidate moves for Metropolis sampling. |
| Setups | Combine a physical model, lattice specification and seeded initializer. |
| Analysis | Compose scientific observables and stopping conditions. |
| Projects | Organize research-specific parameter scans, calibration and postprocessing. |

For concrete implementations, see the [dealloying model](dealloying/model.h), [catalysis models](catalysis/README.md) and [magnetism model](magnetism/model.h). The [KMC](../source/kmc/README.md) and [Metropolis](../source/metropolis/README.md) libraries document their respective model interfaces; [simulation](../source/simulation/README.md) and [batch](../source/batch/README.md) provide reusable research infrastructure.

Keep generally useful numerical code in the core and system-specific physical assumptions in the study. KMC supports one- and two-site events on a fixed lattice graph, while Metropolis supports symmetric proposals evaluated through local energy differences.


### Model settings

The viewer uses an optional `model.settings() const` description for setup inspection. Return formatted lines of the form `Name = value`, including units where appropriate. KMC models forward their kinetics description through this interface, preserving the settings used for batch provenance. Magnetic models include temperature and can append a Hamiltonian's settings. Model authors can extend their descriptions without changing the viewer.
