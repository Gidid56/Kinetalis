# Studies

**Physical models and research workflows built on the Kinetalis framework.**

The studies layer specifies the physics and scientific questions that the general-purpose core deliberately leaves open. A study defines elementary processes, kinetic laws, initial configurations, analysis protocols and campaigns. The applications select these definitions and execute them using the shared simulation libraries.

The reference study is [electrochemical dealloying](dealloying/README.md).

## Building a new study

| Component | Responsibility |
| --- | --- |
| Processes | Define eligible atomic events, rejection conditions and occupancy changes. |
| Kinetics | Classify environments and evaluate physical event rates. |
| Configurations | Construct lattice geometry and specify seeded initial occupations. |
| Setups | Combine a model and lattice generator with physical parameters. |
| Analysis | Define scientific observables and stopping conditions. |
| Projects | Organize research-specific parameter scans, calibration and postprocessing. |

For a working example, see [the dealloying model](dealloying/model.h). The [KMC library](../source/kmc/README.md) documents the process and rate-law interfaces; the [batch](../source/batch/README.md) and [KMC observer](../source/kmc/observers/README.md) modules provide reusable research infrastructure.

A new study should keep generally useful numerical code in the core and system-specific physical assumptions in its own directory. The KMC scheduler targets one- and two-site events on a fixed lattice graph. The [magnetism study](magnetism/README.md) uses the independent [Metropolis algorithm](../source/metropolis/README.md) with spin microstates.
