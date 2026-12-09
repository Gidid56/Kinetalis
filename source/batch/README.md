# Batch

**Reproducible parameter studies, parallel simulation ensembles and statistical postprocessing.**

The batch library turns a configured simulation into a scientific campaign: a collection of physical setups, independent replicates, measurement protocols and optional analysis steps. It automates the execution and organization of large numerical studies without coupling the physical model to a particular worker, output directory or postprocessing workflow.

## Getting started

The [dealloying study](../../studies/dealloying/) supplies ready-to-run campaigns. A batch runner executes a campaign factory with a configurable number of concurrent simulations.

~~~cpp
#include "batch/runner.h"
#include "dealloying/projects/mechanism/campaigns.h"

namespace dealloying = studies::dealloying;

// Inside a function:
batch::Runner<dealloying::Model> runner{ "results", 8 };

bool successful = runner.run(
    dealloying::projects::mechanism::critical_potential_vs_composition);
~~~

Predefined research campaigns may contain many long-running simulations. The [batch application](../../apps/batch/README.md) provides a command-line entry point and instructions for execution on workstations and HPC systems.

## Key features

### 1. Declarative simulation campaigns

A campaign combines physical setups with a common analysis-plan factory, replicate count and optional seed. This keeps the scientific design separate from execution mechanics.

~~~cpp
#include "dealloying/setups/setups.h"
#include "dealloying/analysis/plans.h"
#include "kmc/control.h"

using namespace physics::unit::literals;

auto make_campaign = [] {
    return dealloying::Campaign{
        .name = "composition-scan",
        .replicate_count = 4,
        .setups = {
            dealloying::setups::internal_cavity(0.10, 0.85_V, 300_K, 5_nm),
            dealloying::setups::internal_cavity(0.20, 0.85_V, 300_K, 5_nm),
        },
        .analysis_plan = [](std::filesystem::path const& path) {
            auto plan = dealloying::analysis::plans::basic(path);
            plan.add<control::StepLimit>(1000);
            return plan;
        },
    };
};

batch::Runner<dealloying::Model> runner{ "results", 4 };
bool successful = runner.run(make_campaign);
~~~

This example creates eight samples: two setups with four independent replicates each. Every sample owns a fresh simulation and analysis plan. The same mechanism supports sweeps of temperature, potential, geometry or any other model parameters.

**Explore:** [campaign definition](campaign.h) · [setup interface](../kmc/setup.h) · [example projects](../../studies/dealloying/projects/).

### 2. Parallel execution across independent samples

The runner distributes independent simulations across a configurable pool of worker threads. A single simulation follows its own sequential KMC trajectory.

~~~cpp
batch::Runner<dealloying::Model> runner{ "results", 16 };
bool successful = runner.run(make_campaign);
~~~

Workers dispatch samples in setup order: all replicates of a setup are assigned before any replicate of the next setup. There is no completion barrier, so active samples can overlap across setups. The number of workers is bounded by both the requested concurrency and the total sample count. Progress reporting tracks running, completed and failed samples. Pass `false` as the third constructor argument (`Runner{ path, concurrency, false }`) to disable the runner's terminal output, including progress and error messages, without changing execution, return status, or recorded results.

The runner owns a geometry cache. Concurrent samples with exactly equal geometry specifications share one immutable geometry, even across setups, while physical state and rates remain independent. Geometry is released when its last owner is destroyed; later requests may reconstruct it. Arrange setups with similar geometries consecutively to reduce simultaneous geometry allocation. Choose concurrency according to available CPU cores and memory per simulation. The runner is single-use; create a new runner for each campaign. Failed samples are reported and prevent automatic postprocessing.

**Explore:** [runner API](runner.h) · [worker implementation](runner_impl.hpp) · [terminal reporting](terminal.h).

### 3. Reproducible ensembles and seed management

Random seeds are derived hierarchically before any workers are launched.

~~~text
Campaign seed
├── Setup seed 0
│   ├── Replicate seed 0
│   └── Replicate seed 1
└── Setup seed 1
    ├── Replicate seed 0
    └── Replicate seed 1
~~~

Each child seed is generated from its parent engine, rather than reusing a parent state. Worker scheduling therefore does not determine the seed assigned to a sample. Setup-major dispatch retains the existing replicate-major sample identity, seed indexing and metadata row order.

To fix a campaign's starting seed, set its serialized seed:

~~~cpp
auto campaign = make_campaign();

campaign.seed =
    "00000001-00000002-00000003-00000004-"
    "00000005-00000006-00000007-00000008";
~~~

If no seed is specified, the runner initializes the campaign engine from the random device and records the resulting seed. The runner supplies the derived sample seed to each copied setup.

Changing setup order can change derived seeds; retain the recorded sample seed for reproducing an individual trajectory. Identical seeds do not guarantee bitwise reproducibility across different physical models, software revisions or build environments.

**Explore:** [seed derivation](runner_impl.hpp) · [random engine](../simulation/README.md).

### 4. Automatically organized results and provenance

Each campaign receives a unique output directory. Raw sample results remain separate from setup-level aggregated data.

~~~text
results/
└── composition-scan/
    ├── campaign.txt
    ├── provenance.txt
    ├── setups.csv
    ├── samples.csv
    ├── observer_resolution.csv
    ├── observer_settings.txt
    └── setups/
        ├── 0/
        │   └── samples/
        │       ├── 0/
        │       └── 1/
        └── 1/
            └── samples/
                ├── 0/
                └── 1/
~~~

This is a simplified example with two replicates per setup. For a single replicate, output is stored directly under its setup directory.

| Metadata | Purpose |
| --- | --- |
| `campaign.txt` | Campaign seed, sample counts and completion summary |
| `provenance.txt` | Embedded software revision and build metadata (Git metadata refreshed in batch-enabled builds) |
| `setups.csv` | Mapping from setup indices to descriptions |
| `samples.csv` | Mapping from samples to setups, replicates and seeds |
| Observer metadata | Measurement schedules and analysis settings |

The [configuration observer](../output/diagnostics.h) can additionally record individual model, lattice, process, seed and provenance files. Use clean committed builds and retain the full campaign definition for scientific reproducibility.

**Explore:** [output organization](runner_impl.hpp) · [build provenance](../../cmake/KinetalisBuildInfo.cmake) · [output library](../output/README.md).

### 5. Statistical aggregation of replicates

The aggregation layer combines matching CSV observations within a setup using leading columns prefixed with `key:`. It calculates arithmetic mean, median, sample standard deviation (denominator $n-1$) and the number of contributing observations, which can differ from the number of launched simulations.

For example, if two replicates contain:

| Accepted step | Radius A (nm) | Radius B (nm) |
| --- | ---: | ---: |
| 100 | 2 | 4 |
| 200 | 4 | 6 |

The corresponding mean and median radii are 3 nm and 5 nm, respectively, with a sample standard deviation of approximately 1.414 nm at each step.

A missing observation is not generally equivalent to zero. In sparse kinetic-statistics datasets, an omitted class in an observed snapshot counts as zero. Missing snapshots and invalid pore extents must not be interpreted as zero measurements. Aggregation aligns matching keys, not arbitrary physical times.

Campaigns with multiple replicates are aggregated automatically after successful execution. Existing results can also be processed separately:

~~~cpp
batch::campaign::aggregate("results/composition-scan");
~~~

**Explore:** [aggregation implementation](statistics/aggregate.cpp) · [statistics utilities](statistics.h).

### 6. Comparing setups and custom postprocessing

The library also provides setup-level merging and summarization functions. These operate on saved campaign data and are available independently of event execution.

~~~cpp
batch::campaign::merge("results/composition-scan", "composition");
~~~

The dataset must exist for each setup with a consistent header and exactly one leading key column. Merging creates one table per key (for example, accepted step), with rows identifying the contributing setups. It does not interpolate trajectories onto common physical times. The separate `summarize()` helper collects sample counts from merged condition tables, for example after merging a study-specific `regimes` dataset; it is not a general numerical reduction of a trajectory.

Campaigns can also define their own postprocessor:

~~~cpp
auto campaign = make_campaign();
campaign.postprocessor = [](std::filesystem::path const& path) {
    batch::campaign::merge(path, "composition");
};
~~~

The factory must return the configured campaign to the runner. Custom postprocessing runs after automatic replicate aggregation, if applicable. Project-specific analysis, such as first-passage pore growth, belongs in the study rather than the generic batch layer.

**Explore:** [campaign functions](campaign.h) · [merging and summarization](statistics/merge.cpp) · [mechanism projects](../../studies/dealloying/projects/mechanism/).

## Design principles

- **Declarative science:** define physical setups, replicate counts and analysis protocols separately from execution.
- **Independent simulations:** parallelize samples rather than the event sequence within a trajectory.
- **Deterministic seed assignment:** derive seeds before worker execution and retain them with the results.
- **Traceable data:** preserve raw samples, configuration metadata and software provenance.
- **Meaningful statistics:** distinguish absent measurements from zeros and report contributing sample counts.
- **Reusable postprocessing:** separate generic statistical reductions from project-specific scientific interpretation.

## Further documentation

- [Batch application](../../apps/batch/README.md) — command-line execution and deployment.
- [Batch tests](../../tests/batch/) — seed, failure-handling and aggregation tests.
- [KMC](../kmc/README.md), [simulation](../simulation/README.md) and [output](../output/README.md).
