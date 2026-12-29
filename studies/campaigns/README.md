# Campaign catalogue

Run `kinetalis_batch --list` or `kinetalis_viewer --list` to discover campaigns. Both accept `--info ID`. Batch runs all samples and the viewer opens one zero-based setup, for example `kinetalis_viewer catalysis.zgb --setup 1`.

Link `Kinetalis::campaigns` and include `campaigns/catalogue.h` for C++ access. Discovery requires no viewer dependencies, lattice allocation or global registration.

## Write your first campaign

Link `Kinetalis::campaigns`. Choose the physical setups in the order they should appear in the viewer. The setup type determines the algorithm and the measurements.

```cpp
#include "campaigns/make_campaign.h"
#include "batch/runner.h"

int main()
{
    using namespace physics::unit::literals;
    using study::magnetism::setup::ising;

    auto campaign = study::make_campaign("Temperature scan", {
        ising(300_K, 4_nm),
        ising(900_K, 4_nm)
    });
    campaign.replicate_count = 3;

    batch::Runner runner{"results", 1};
    return runner.run(campaign) ? 0 : 1;
}
```

This runs six samples. Each stops after at most 100,000 attempts, including rejections. Pass a positive third argument to change that limit. The default campaign seed is random. To repeat a run, assign the saved campaign seed to `campaign.seed` and keep the setup order unchanged.

The same call works for other models. For example, inside the function above you can write

```cpp
auto pores = study::make_campaign("Cavity", {
    study::dealloying::setup::internal_cavity(0.10, 0.88_V, 300_K, 10_nm)
}, 50'000);

auto oxidation = study::make_campaign("CO oxidation", {
    study::catalysis::setup::zgb(0.45, 64),
    study::catalysis::setup::zgb(0.55, 64)
});
```

Each campaign needs at least one setup. All setups must share a model type. For generated scans, pass a vector of setups in place of the braced list. See [the six built-in examples](examples.cpp).

| Study | Default measurements include |
| --- | --- |
| Dealloying | Rates, time and surface statistics |
| Catalysis | Time and coverage |
| Magnetism | Energy, acceptance and magnetization |

For custom observers or stopping criteria, use `batch::make_campaign(name, plan_factory)` and append setups to `campaign.setups`. The factory receives an output path and returns a fresh plan for each sample. Support an empty path for in-memory observation.

## Discover and select

```cpp
#include "campaigns/catalogue.h"
#include "batch/runner.h"
#include <print>

int main()
{
    namespace catalogue = study::catalogue;

    catalogue::for_each([](catalogue::Entry entry, auto) {
        if (entry.kind == catalogue::Kind::example)
            std::println("{}  {}", entry.id, entry.description);
    });

    bool success{};
    const bool found = catalogue::visit("catalysis.zgb", [&](auto, auto campaign) {
        for (auto const& setup : campaign.setups)
            std::println("{}", setup.name);

        batch::Runner runner{"results", 1};
        success = runner.run(campaign);
    });
    return found && success ? 0 : 1;
}
```

Enumeration passes a metadata entry and an uncalled factory. Selection invokes only the matching factory and gives the callback a fresh, typed campaign. An unknown ID returns false without invoking the callback. A true return indicates a match. Check execution success separately. Factory and callback exceptions propagate.

A viewer adapter can select one element of `campaign.setups` and pass it with `campaign.analysis_plan` to the corresponding viewer. The simulation type is available as `decltype(campaign)::Simulation` for a campaign passed by value. The viewer assigns the derived sample seed for the selected setup and replicate. Both executables accept `--seed random` or an explicit campaign seed. The examples use fixed defaults, so repeated runs reproduce the same realizations.

## Examples

Each example uses one replicate per setup and a study-specific attempt limit (including rejections). KMC may exhaust its candidates earlier. These illustrative scans are intended for interactive exploration; they do not establish equilibrium or a transition threshold.

| ID | Initial conditions (in setup order) | Maximum attempts per setup |
| --- | --- | ---: |
| `dealloying.cavity` | 10 at.% Au, 300 K, 20 nm box, 0.88 and 0.82 V | 10,000,000 |
| `dealloying.nanoparticle` | 25 at.% Au, 300 K, 0.98 V, radii 4 and 8 nm | 10,000,000 |
| `catalysis.adsorption` | CO adsorption on Pd(100), 96 × 96 cells, 600 K, 1 bar, free energies 0, −50, +50 meV | 20,000,000 |
| `catalysis.zgb` | 128 × 128 cells, CO impingement fractions 0.45, 0.55, 0.30 | 10,000,000 |
| `magnetism.ising` | Random FCC spins, 10 nm box, 10 meV exchange, 300 and 1500 K | 100,000,000 |
| `magnetism.chiral` | Random FCC Heisenberg spins, 12 nm box, chiral Hamiltonian, 20 K, 1, 0 and 10 T | 100,000,000 |

Research entries use existing project factories with their original sizes, stopping conditions and postprocessing. Inspect setup and replicate counts before running. In particular, `dealloying.validation` currently uses a 203.5 nm box.

## Register an experiment

Open [custom.h](custom.h) and remove the `/*` and `*/` around the example in `custom_campaigns`. This is the only file you need to edit. Copy the block for each additional campaign.

```cpp
add("my.ising", "Ising spins at two temperatures", [] {
    auto campaign = make_campaign("Temperature scan", {
        magnetism::setup::ising(300_K, 4_nm),
        magnetism::setup::ising(900_K, 4_nm)
    });
    campaign.replicate_count = 3;
    return campaign;
});
```

The first argument is the stable ID used on the command line. The second is the description shown in both applications. Keep the setup code inside `[] { ... }` so listing campaigns only reads their names and descriptions. If you already have a zero-argument factory, you can pass its name as the third argument.

Use a unique ID with ASCII letters, digits, dots, underscores or hyphens. A leading hyphen is reserved for command-line options. The compiler checks IDs against all built-in and custom entries and rejects empty descriptions.

Rebuild each application you use with its [usual build preset](../../BUILDING.md). From the corresponding output directory, inspect the sample count and select a run.

```sh
kinetalis_batch --info my.ising
kinetalis_viewer my.ising --setup 1 --replicate 1
```

You can also launch the viewer without arguments and select **my** and **ising** in the study and campaign dropdowns. The prefix of the ID determines the study grouping; use a prefix such as `magnetism.` to place a custom campaign alongside the built-in campaigns. To run all six samples, use `kinetalis_batch my.ising`.

The catalogue deliberately omits postprocessing-only definitions, incomplete plans and the single-replicate pore morphology workflow whose current summary requires aggregated data.
