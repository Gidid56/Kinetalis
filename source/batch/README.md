# Batch execution

A campaign combines setup definitions, a replicate count, an analysis-plan factory, a seed and optional postprocessing. Each sample gets its own simulation and plan. Parallelism is across independent samples, not across events in one simulation.

The runner derives sample seeds before launching workers; the sample order is replicate-major, with seed generation organized by setup. Thus worker scheduling does not determine seed assignment. Keep the recorded sample seed when reproducing an individual run; changing setup order can change derived seeds.

## Data and reduction

Each campaign gets a unique directory. setups.csv records setup descriptions, samples.csv records the seed of every sample, and observer settings/resolutions record the analysis protocol. Raw data lives under setups/<index>/samples/<replicate>/ (or directly under the setup for a single replicate). Failed samples prevent automatic postprocessing.

The aggregator joins tables by leading columns prefixed with key:, then calculates arithmetic mean, median and sample standard deviation (denominator $n-1$). The sample count describes the number of contributing observations, not necessarily the number of launched simulations.

Absent observations are not zeros. In sparse kinetic-statistics tables, an omitted class in an existing snapshot counts as zero, whereas an absent snapshot contributes no observation. Invalid pore extents are also excluded rather than interpreted as zero radius. Merging combines setup-level tables for comparison; it does not interpolate trajectories onto common physical times.

Study-specific reductions, such as first-passage pore growth, belong to the individual [projects](../../studies/dealloying/README.md). See [batch application](../../apps/batch/README.md) for execution.
