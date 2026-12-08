# Kinetic Monte Carlo — technical reference

For an introduction and practical examples, see the [module README](README.md).

The scheduler samples a continuous-time Markov jump process on a fixed lattice graph. The study supplies candidate events, rejection predicates and physical rates; the core does not calculate activation barriers.

## Rejection sampling

For candidate slots $i$ with rates $r_i$, the total selection intensity is $\Gamma=\sum_i r_i$. The waiting time is exponentially distributed,

$$\Delta t=-\frac{\ln(1-u)}{\Gamma},\qquad P(i)=\frac{r_i}{\Gamma}.$$

Independent uniform variates determine the waiting time and the selected slot. A postselection rejection is a null transition: physical time advances, but the configuration and accepted-step counter do not change. For a fixed state this thinning procedure gives each accepted transition its original rate. Candidate rates must therefore include rejected selections in the total; removing rejected events from the clock without changing the sampling distribution would be incorrect.

Rates are constant between events in the current scheduler. Changing potential or temperature continuously during a waiting interval would require a different treatment of the integrated hazard.

## Rate storage and updates

- [process.h](process.h): compile-time process collection and fixed source-site slot layout. A location contains one or two geometric site indices. One-based process IDs are assigned by tuple order. Processes may change primary state only at their declared locations.
- [kinetics.h](kinetics.h): cached class rates, keyed by a model-defined descriptor. Key zero is reserved for inactive slots. Keys must distinguish different processes as well as every environment with a different rate.
- [rate_tree.h](rate_tree.h): binary rate-sum tree over blocks of 16 consecutive sites. A draw descends the tree, then scans site rates and finally slot rates by subtraction. Storage does not require a separate tree leaf per event.
- [simulation_impl.hpp](simulation_impl.hpp): local reclassification after an accepted event. Affected source sites are collected within the kinetic model's invalidation radius (neighbor hops); changed block sums and their ancestors are recomputed. The radius must cover all sites whose eligibility or rate can change. Formerly eligible sources must also be updated so stale rates are removed.

Kinetic laws may provide `classify_source(process, site)` to explicitly identify a source-only descriptor. The scheduler still evaluates the eligibility of each location, but registers its class once per eligible process and source during each update. Laws whose descriptors depend on the destination or surrounding environment must not provide (or inherit) this optimization. Class populations are maintained only when requested by an observer. They count candidate slots, not distinct atoms or accepted transitions. Configure the model in `Setup::model` before constructing a simulation. The live model, configuration, RNG and rate tree are exposed for read-only inspection; changing them independently would invalidate cached rates or reproducibility. Scheduler eligibility and invalidation flags are stored independently of physical state. Controlled model reconfiguration is not supported.

## Observer contract

observe_selected sees the pre-event configuration and the advanced clock; observe_processed sees the accepted change after rate updates. An `AnalysisPlan<ModelT>` represents a single measurement session for a simulation of that model. Registration checks optional observer `ModelType` and `ConfigurationType` aliases at compile time. The existing heterogeneous observer storage and subscription-based dispatch are retained. Configuration-specific observers obtain read-only state through `configuration_of<C>()`. Observers measuring physical changes compare the event location before and after execution. Its first run initializes observers from the current simulation state; an external pause preserves their accumulators and schedules. Resumption requires the same simulation at the paused step and time. Reaching a stopping criterion or exhausting events finalizes the plan; use a fresh plan to continue the simulation. Configure the plan before its first run. Snapshots are scheduled by accepted steps relative to the session origin, but output retains absolute simulation steps and physical time. Stopping criteria refer to absolute simulation state. See [output](../output/README.md) for measurement semantics.

## Numerical event selection

Rate sums and residuals use binary64. The tree bounds residuals to positive child intervals, and both site and event-slot scans are bounded to their actual arrays. A rounded upper endpoint saturates to the rightmost positive interval; an empty selected interval is an error. This prevents out-of-range traversal without changing the physical rate law. Extreme rate ratios remain limited by binary64 sampling resolution.

Stopping criteria are defined in [`control.h`](control.h). `StepLimit` and `WallTimeLimit` subscribe only to stopping checks; the wall-time criterion uses computational runtime, not physical time. `RejectionLimit` additionally observes selections and stops after a specified number of consecutive rejections, resetting its count upon acceptance. Its count is local to the analysis session and survives a pause/resume.
