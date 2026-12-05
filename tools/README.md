# Development and analysis tools

## Critical-potential fitting

fit_critical_potential.py reads regimes.csv from the working directory, expands porous and arrested replicate counts into binary outcomes, and excludes unclassified runs. It fits Firth logistic regression separately by composition and temperature (and rate modulation, if present):

$$\operatorname{logit} P_{\rm porous}=\beta_0+\beta_1\,1000(E-E_{\rm ref}),\quad E_{\rm crit}=E_{\rm ref}-\frac{\beta_0}{1000\beta_1}.$$

Potentials are in volts and the regression predictor is in millivolts. The reported width is $1/(1000\beta_1)$ V, the inverse logit slope rather than a confidence interval. Groups with only one outcome class are skipped. This estimates a 50% classified-outcome transition, conditional on the analysis thresholds and observation protocol; unclassified runs are not evidence for arrest.

Requires NumPy, pandas and firthmodels. Output: critical_potential_fits.csv.

## Literal generation

The CMake target generate_physics_literals regenerates source/physics/literals.generated.h from the unit definitions. With a configured tests build:

~~~text
cmake --build build/windows-tests-debug --target generate_physics_literals
~~~

The target supplies the required working directory (source/). Do not hand-edit the generated header.

## Other tools

render_script_ovito.py renders XYZ snapshots using a saved OVITO session. Use --help for its required state, input and output paths. render_results.ps1 and make_movies.ps1 support rendering and movie assembly with OVITO and FFmpeg. setup_dependencies.ps1 is a viewer dependency helper; prefer the pinned Git submodules. git_version_release.ps1 is for releases from a clean main branch.
