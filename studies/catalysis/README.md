# Catalysis

Three molecular lattice KMC examples correspond to the systems benchmarked in
[Hoffmann, Matera and Reuter, CPC 185 (2014), 2138–2150](https://arxiv.org/abs/1401.5278),
Sec. 4. All use the same molecular occupations (vacant, CO, O) and the generic
KMC engine. They differ in their geometry, elementary processes and kinetic
descriptors. The published runtime figures are historical references, not
measured Kinetalis performance.

| Example | Geometry | Kinetics | kmos time per million steps |
|---|---|---|---|
| ZGB | Square, one site/cell | Five finite-rate processes | 0.47 s |
| RuO2(110) | Rectangular, bridge/cus | Two site types, no lateral interactions | ~0.5 s |
| PdO(101) | Staggered, bridge/hollow | Two site types, pair interactions | ~12–14 s |

## Reaction definitions

Processes in [processes.h](processes.h) compose the generic single-site and
nearest-neighbor KMC transitions. Their physical categories are adsorption,
desorption, dissociative adsorption, associative desorption and diffusion.
For example, `process::DissociativeAdsorption<oxygen, oxygen>` occupies two
vacant sites with atomic oxygen, whereas
`process::AssociativeDesorption<co, oxygen>` removes adjacent CO and O to form CO2.
Identical endpoint transitions retain undirected pair symmetry; unlike species
and diffusion retain their directed site roles. Each model lists its available
processes in `kmc::Processes<...>`. The kinetic law evaluates the physical
rate for the selected process and the coverage observer obtains population
changes from its transition.

~~~cpp
using Processes = kmc::Processes<
    process::Adsorption<co>,
    process::DissociativeAdsorption<oxygen, oxygen>,
    process::AssociativeDesorption<co, oxygen>>;
using Model = kmc::Model<Molecules, Kinetics, Processes>;
~~~

Configurable rate-law aggregates are nested in their owning kinetics classes (`Kinetics::Parameters`, `AdsorptionKinetics::Parameters`, `LateralKinetics::Parameters`, and `OxideKinetics<pdo>::Parameters`). Named values in [`parameters.h`](parameters.h) hold reference and benchmark configurations; the aggregates themselves do not contain calibrated defaults. Default-constructed kinetics retain their reference configurations. The reactive preset extends oxidation; lateral parameters extend adsorption parameters. ZGB constructs its rates directly from `rate_law::zgb(y)`. Temperatures in parameter aggregates are initialization inputs; `kmc::Kinetics` owns the only runtime temperature.

## ZGB

The default setup is a 200 × 200 periodic square lattice with CO fraction
0.45 and an initially empty surface. The benchmark paper replaces
instantaneous oxidation with rate 10^15 and irreversible adsorption with
small reverse rates 10^-13, in arbitrary units. The implementation applies
these rates to explicit eligible events; one CO impingement per site occurs
with probability y, and oxygen impingement is distributed over the two
undirected nearest-neighbor pairs per site, giving an individual O2 pair
rate (1-y)/2. This normalization follows the original ZGB trial convention;
the paper writes the O2 adsorption constant as 1-y without specifying
the orientation multiplicity. Confirm the exact original benchmark
convention before making timing comparisons. No diffusion is present.

The simulation clock uses seconds as an arbitrary time-unit convention,
not a calibrated physical clock. Activity is therefore reported as
events per expected reactant impingement, including CO2 production,
rather than physical katal. An arbitrary 400 pm lattice spacing is used
for display. Neither the source benchmark input nor its specific y value
was recovered.

~~~cpp
ZGBSimulation sim{setup::zgb(.45, 200)};
auto plan = analysis::plan::zgb({});
plan.add<simulation::limit::Steps>().set_limit(1'000'000);
sim.run(plan);
~~~

## RuO2(110)

The rectangular cell has dimensions 6.43 × 3.12 angstrom in the surface
plane, with bridge and coordinatively unsaturated (cus) sites, two neighbors
of each type relative to each site (four total). The site-dependent
binding energies and diffusion/reaction barriers are from Table III of
[Reuter and Scheffler, PRB 73, 045433 (2006)](https://arxiv.org/abs/cond-mat/0510234).
CO and oxygen impingement areas follow the public
[kmos RuO2 example](https://github.com/mhoffman/kmos/blob/master/examples/render_co_oxidation_ruo2.py);
activated events use a unit TST prefactor ratio. The surface is represented
by the adsorption lattice, not the underlying oxide atoms.

The setup defaults to 450 K and 1 bar of each reactant, matching the
public example script, with an initially empty surface. The full process
catalog includes CO2 dissociation into vacant pairs, with independently
configurable reverse rates defaulting to zero (open product reservoir).
This follows the source script's omission of CO2 readsorption, and is
not a complete reproduction of the 2014 benchmark's input file.

~~~cpp
RuO2Simulation sim{setup::ruo2(
    RuO2Kinetics::Parameters{.temperature = 600_K, .co_pressure = 20_bar,
        .oxygen_pressure = 1_bar}, 32)};
auto plan = analysis::plan::ruo2({});
plan.add<simulation::limit::Steps>().set_limit(1'000'000);
sim.run(plan);
~~~

## PdO(101)

The two-site bridge/hollow lattice approximates the reduced oxide unit
cell described by [Rogal, Reuter and Scheffler, PRB 77, 155410 (2008)](https://arxiv.org/abs/0802.0553).
The staggered 6.24 × 3.12 angstrom cell reproduces the approximately
19.47 square angstrom area and topology of their Figs. 1–2 (two like-site
and four unlike-site neighbors). The exact relaxed coordinates are not
used. The four on-site binding energies, ten pair interaction coefficients,
diffusion barriers and oxidation barriers come from Tables I–III.
The pair energies follow Eq. (12)'s factor of two in the single-site
energy change; the shared bond in a two-site removal is counted only once.
Diffusion uses the tabulated minimum barrier plus any uphill energy
change. Bridge-bridge O2 adsorption includes the published 1.9 eV barrier.
Forward CO oxidation barriers are constant as in the original 2008 model;
the 2014 benchmark description refers more generally to interaction-dependent
reaction rates. Reverse CO2 dissociation is present in the catalog but
disabled by default, consistent with the negligible readsorption in the
2008 study. No explicit reconstruction of the oxide substrate is simulated.

Environment-dependent descriptors encode integer energy corrections in
0.01 eV units. A local change invalidates sources within two neighbor hops
because a two-site transition depends on both surrounding neighborhoods.
The default conditions are 600 K and 1 bar of each reactant, with an empty
initial surface. These conditions are a chosen reference case, not the
unspecified operating point used for Fig. 8 of the kmos publication.

~~~cpp
PdOSimulation sim{setup::pdo(rate_law::pdo, 32)};
auto plan = analysis::plan::pdo({});
plan.add<simulation::limit::Steps>().set_limit(1'000'000);
sim.run(plan);
~~~

## Oxide gas thermochemistry

Both oxide models evaluate impingement from pressure, molecular mass and
active area, with desorption related to adsorption by detailed balance.
The default standard chemical potentials are calculated using an ideal-gas
rigid-rotor harmonic-oscillator approximation (including vibrational
zero-point energy relative to electronic molecular energies). The
published kmos thermochemistry tables are not reproduced exactly;
supply the corresponding 1 bar chemical potentials through
the nested oxide `Parameters::reference` for quantitative comparison.
The desorption rate is evaluated at standard pressure to cancel the ideal-gas
pressure dependence. The user can also supply the four reverse CO2 rates
for nonzero product pressure. These choices mean the oxide implementations
are literature-based reconstructions, not yet validated identical benchmarks.

## Analysis and viewer

The shared coverage observer tracks accepted process counts and occupation
fractions, with geometric sampling intervals. Physical oxide activities
are reported as molar transformation rates (kat, automatic fixed prefix).
For ZGB they are normalized per impingement as described above.
Diffusion counts are recorded but not counted as chemical transformations.

Select `run_catalysis()` in `apps/viewer/main.cpp` to run the ZGB model.
Use the corresponding oxide setup, viewer alias and analysis plan to explore
RuO₂ or PdO. Static molecular illustrations are available through
[schematics](schematics/README.md).

For performance measurements, use the same lattice, operating conditions,
event catalog, initialization and accepted-step limit on the same hardware,
without viewer rendering or frequent file output. For engine-only timing,
use a plan containing only the stopping condition and performance observer.
The earlier independent adsorption, lateral adsorption and generic oxidation
models remain as regression references in the study's internal code; they
are no longer viewer examples.

### Rate-class representation

Reaction-only kinetics classify at the source, allowing the KMC engine to
compress equivalent directions into masks. Reactive and oxide models pack
CO and O diffusion into `process::Diffusion<co, oxygen>`. ZGB, reactive and
oxide models pack CO–O oxidation and O–O desorption into a single
`process::AssociativeDesorptionSet<process::SpeciesPair<co, oxygen>,
process::SpeciesPair<oxygen, oxygen>>`. Both removals share an oxygen target;
the source occupation selects the physical rate. O–O events retain index-order
deduplication and CO–O events retain CO-first orientation. Competing pair
insertions retain separate slots.

The CO/O kinetic descriptor contains the mechanism category and the first
occupied species; the oxide descriptors additionally include both site types
and an integer energy correction. The rate law encodes these fields directly
as compact rate-class keys. RuO2 uses 8-bit slot keys and PdO uses 16-bit slot
keys. Coverage uses the same physical descriptor and derives population
changes and active activity curves from the model's transitions. PdO uses the
maximum invalidation radius of the packed removals. PdO interaction energies
are looked up in an immutable six-by-six integer matrix indexed by species
and basis type. The 512-entry correction stride covers [-192, 319] hundredths
of an eV, including densely occupied O2 desorption environments. No separate
reaction catalogue, scheduler or persistent interaction-energy cache is needed.
