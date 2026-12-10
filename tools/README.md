# Tools

**Optional development, scientific postprocessing and visualization helpers.**

These optional tools support development, scientific postprocessing and release management.

| Tool | Purpose |
| --- | --- |
| [fit_critical_potential.py](fit_critical_potential.py) | Estimate the porous/arrested transition using Firth logistic regression. |
| [literals_generator.cpp](literals_generator.cpp) | Regenerate physics unit literals from the C++ unit catalogue. |
| [render_results.ps1](render_results.ps1), [render_script_ovito.py](render_script_ovito.py) | Render XYZ snapshot sequences using the saved [OVITO state](rendering.ovito). |
| [make_movies.ps1](make_movies.ps1) | Assemble numbered PNG sequences into MP4 movies with FFmpeg. |
| [setup_dependencies.ps1](setup_dependencies.ps1) | Alternative viewer dependency setup; prefer pinned Git submodules for reproducible builds. |
| [git_version_release.ps1](git_version_release.ps1) | Create and push a version tag based on the CMake project version; optionally publish a GitHub release. |

## Scientific analysis

Install NumPy, pandas and firthmodels in a suitable Python environment. Run the fitting script from a directory containing the mechanism project's `regimes.csv`:

~~~sh
python /path/to/Kinetalis/tools/fit_critical_potential.py
~~~

The script writes `critical_potential_fits.csv`. It fits classified porous and arrested replicate counts separately by composition, temperature and rate modulation (when present):

$$\operatorname{logit} P_{\rm porous}=\beta_0+\beta_1\,1000(E-E_{\rm ref}),\qquad E_{\rm crit}=E_{\rm ref}-\frac{\beta_0}{1000\beta_1}.$$

Potentials are in volts; the regression predictor is in millivolts. The reported width is $1/(1000\beta_1)$ V (inverse slope). The regression uses groups containing both outcome classes and classified runs. The fitted transition is conditional on the classification and observation protocol.

See the [mechanism project](../studies/dealloying/projects/mechanism/README.md) for the physical context.

## Regenerate physics literals

From the repository root, with a configured tests build:

~~~sh
cmake --build build/windows-tests-debug --target generate_physics_literals
~~~

The CMake target sets the required working directory and updates [literals.generated.h](../source/physics/literals.generated.h). Regenerate this header through the CMake target.

## Render and animate results

On Windows, from the repository root, with compatible OVITO Pro and FFmpeg installations:

~~~powershell
.\tools\render_results.ps1 -Threads 8
.\tools\make_movies.ps1 -FrameRate 24
~~~

The scripts search the repository's `results/` directory, render each XYZ sequence into a sibling `rendered/` directory and assemble contiguous numbered PNG frames into `movies/`. Existing output is skipped unless overwrite is explicitly requested (`-Overwrite` for rendering, `-Force` for movies). Use the scripts' `-Ovitos` and `-Ffmpeg` parameters to specify interpreter paths. The Python renderer's `--help` describes standalone input/output arguments.

## Release maintenance

After release validation, on a clean, synchronized `main` branch:

~~~powershell
.\tools\git_version_release.ps1
~~~

This pushes main and an annotated version tag. The optional `-PublishRelease` switch also publishes a GitHub release using an authenticated GitHub CLI. Verify the version and intended commit before executing the release command, which publishes directly to the repository.

See the [root README](../README.md) for ordinary build and usage instructions.
