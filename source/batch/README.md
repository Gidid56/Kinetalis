# Batch

**Reproducible parameter studies, parallel simulation ensembles and statistical postprocessing.**

The batch library turns a configured simulation into a scientific campaign: a collection of physical setups, independent replicates, measurement protocols and optional analysis steps. It coordinates worker execution, output organization and postprocessing independently of the physical model.

## Getting started

The [campaign catalogue](../../studies/campaigns/README.md) provides examples for all three studies. Link `Kinetalis::campaigns` to select a campaign by ID. The runner accepts the resulting campaign directly.

~~~cpp
#include "batch/runner.h"
#include "campaigns/catalogue.h"

// Inside a function:
batch::Runner runner{"results", 2};
bool successful{};
const bool found = study::catalogue::visit("dealloying.cavity", [&](auto, auto campaign) {
    campaign.replicate_count = 2;
    successful = runner.run(campaign);
});
~~~

Check both `found` and `successful`. For a known factory, the existing `runner.run<Simulation>(factory)` overload remains available.

Predefined research campaigns may contain many long-running simulations. The [batch application](../../apps/batch/README.md) provides a command-line entry point and instructions for execution on workstations and HPC systems.

## Key features

### 1. Declarative simulation campaigns

A campaign combines physical setups with a common analysis-plan factory, replicate count and optional seed. This keeps the scientific design separate from execution mechanics.

~~~cpp
#include "dealloying/setups/setups.h"
#include "dealloying/analysis/plans.h"
#include "simulation/limits.h"

using namespace physics::unit::literals;

auto make_campaign = [] {
    dealloying::Campaign campaign;
    campaign.name = "composition-scan";
    campaign.replicate_count = 4;
    campaign.setups = {
        dealloying::setup::internal_cavity(0.10, 0.85_V, 300_K, 5_nm),
        dealloying::setup::internal_cavity(0.20, 0.85_V, 300_K, 5_nm),
    };
    campaign.analysis_plan = [](std::filesystem::path const& path) {
        auto plan = dealloying::analysis::plan::basic(path);
        plan.add<simulation::limit::Steps>().set_limit(1000);
        return plan;
    };

    return campaign;
};

batch::Runner runner{ "results", 4 };
bool successful = runner.run<dealloying::Simulation>(make_campaign);
~~~

This example creates eight samples: two setups with four independent replicates each. Every sample owns a fresh simulation and analysis plan. The same mechanism supports sweeps of temperature, potential, geometry or any other model parameters.

**Explore:** [campaign definition](campaign.h) · [setup interface](../simulation/setup.h) · [example projects](../../studies/dealloying/projects/).

### 2. Parallel execution across independent samples

The runner distributes independent simulations across a configurable pool of worker threads. A single simulation follows its own sequential KMC trajectory.

~~~cpp
batch::Runner runner{ "results", 16 };
bool successful = runner.run<dealloying::Simulation>(make_campaign);
~~~

Workers dispatch samples in setup order: all replicates of a setup are assigned before any replicate of the next setup. Workers can execute samples from successive setups concurrently. The number of workers is bounded by both the requested concurrency and the total sample count. Progress reporting tracks running, completed and failed samples. Pass `false` as the third constructor argument (`Runner{ path, concurrency, false }`) to disable the runner's terminal output, including progress and error messages; execution, return status and recorded results are independent of terminal reporting.

`campaign::Base` defines the simulation-independent campaign data and execution interface. `Campaign<Simulation_>` implements that interface with typed setups and an analysis-plan factory, constructing each simulation and its analysis plan. The non-templated runner owns scheduling and output infrastructure; it borrows the campaign through its base interface until all workers have joined. The runner constructs one immutable geometry per setup when its first replicate is dispatched. Replicates share that geometry while physical state and rates remain independent. The runner releases its reference after dispatching the last replicate; the geometry is destroyed when its last simulation owner is destroyed. Distinct setups construct independent geometries, even for identical specifications. The campaign-level analysis plan determines geometry data requirements; each sample plan must be compatible with the shared geometry. Choose concurrency according to available CPU cores and memory per simulation. The runner is single-use; create a new runner for each campaign. Failed samples are reported and prevent automatic postprocessing.

**Explore:** [runner API](runner.h) · [worker implementation](runner.cpp) · [terminal reporting](terminal.h).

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

Each parent RNG generates its child seeds deterministically. Sample identities, seed indices and metadata rows follow replicate-major order; worker dispatch follows setup-major order.

To fix a campaign's starting seed, set its serialized seed:

~~~cpp
auto campaign = make_campaign();

campaign.seed =
    "00000001-00000002-00000003-00000004-"
    "00000005-00000006-00000007-00000008";
~~~

If no seed is specified, the runner initializes the campaign RNG from the random device and records the resulting seed. The runner supplies the derived sample seed to each copied setup.

Changing setup order can change derived seeds; retain the recorded sample seed for reproducing an individual trajectory. Bitwise reproduction requires matching seeds, physical models, software revisions and build environments.

The viewer uses `batch::campaign::sample_seed(root, setup, replicate)` to derive a single seed without generating earlier setups' replicates. The root is the parsed campaign seed. Both indices start at zero.

**Explore:** [seed derivation](seeds.h) · [RNG](../simulation/README.md).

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
| `campaign.txt` | Campaign RNG and seed, sample counts and completion summary |
| `provenance.txt` | Embedded software revision and build metadata (Git metadata refreshed in batch-enabled builds) |
| `setups.csv` | Mapping from setup indices to descriptions |
| `samples.csv` | Mapping from samples to setups, replicates and seeds |
| Observer metadata | Measurement schedules and analysis settings |

The [KMC settings observer](../kmc/observers/settings.h) can additionally record individual model, lattice, process, RNG (`rng.txt`), simulation policy (`simulation.txt`) and provenance files. Use clean committed builds and retain the full campaign definition for scientific reproducibility.

**Explore:** [output organization](runner.cpp) · [build provenance](../../cmake/KinetalisBuildInfo.cmake).

### 5. Statistical aggregation of replicates

The aggregation layer combines matching CSV observations within a setup using leading columns prefixed with `key:`. It calculates arithmetic mean, median, sample standard deviation (denominator $n-1$) and the number of contributing observations, which can differ from the number of launched simulations.

For example, if two replicates contain:

| Accepted step | Radius A (nm) | Radius B (nm) |
| --- | ---: | ---: |
| 100 | 2 | 4 |
| 200 | 4 | 6 |

The corresponding mean and median radii are 3 nm and 5 nm, respectively, with a sample standard deviation of approximately 1.414 nm at each step.

In sparse kinetic-statistics datasets, an omitted class in an observed snapshot counts as zero. Missing snapshots and invalid pore extents represent unavailable measurements. Aggregation aligns observations by matching keys. If a value column contains a nonfinite observation (for example, the acceptance fraction before the first attempted move), its mean, median and standard deviation are undefined and reported as `nan`. Other columns remain independent; the sample count still describes the number of contributing rows.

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

The dataset must exist for each setup with a consistent header and exactly one leading key column. Merging creates one table per key (for example, accepted step), with rows identifying the contributing setups. Physical-time alignment requires an explicit interpolation or measurement protocol. The separate `summarize()` helper collects sample counts from merged condition tables, for example after merging a study-specific `regimes` dataset; its purpose is condition-count summarization.

Campaigns can also define their own postprocessor:

~~~cpp
auto campaign = make_campaign();
campaign.postprocessor = [](std::filesystem::path const& path) {
    batch::campaign::merge(path, "composition");
};
~~~

The factory must return the configured campaign to the runner. Custom postprocessing runs after automatic replicate aggregation, if applicable. Project-specific analysis, such as first-passage pore growth, is defined in the study.

**Explore:** [campaign functions](campaign.h) · [merging and summarization](statistics/merge.cpp) · [mechanism projects](../../studies/dealloying/projects/mechanism/).

## Design principles

- **Declarative science:** define physical setups, replicate counts and analysis protocols separately from execution.
- **Independent simulations:** execute independent samples concurrently.
- **Deterministic seed assignment:** derive seeds before worker execution and retain them with the results.
- **Traceable data:** preserve raw samples, microstate metadata and software provenance.
- **Meaningful statistics:** distinguish absent measurements from zeros and report contributing sample counts.
- **Reusable postprocessing:** separate generic statistical reductions from project-specific scientific interpretation.

## Further documentation

- [Batch application](../../apps/batch/README.md) — command-line execution and deployment.
- [Batch tests](../../tests/batch/) — seed, failure-handling and aggregation tests.
- [KMC](../kmc/README.md), [simulation](../simulation/README.md) and [KMC observers](../kmc/observers/README.md).
