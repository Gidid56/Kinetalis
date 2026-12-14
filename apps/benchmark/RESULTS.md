# Benchmark reference measurements

## Refactor and consolidation baseline — 2026-12-15

Reference suite measured on TUHH using the **TUHH HPC | Benchmark | Release** preset. Source reference: [7226c4e](https://github.com/Gidid56/Kinetalis/commit/7226c4e085e185c504e2a155a727a4c08e142e5b) (branch head when these results were supplied; the exact revision of the measured executable was not independently verified).

- GCC 14.2.0 preset, `-O3 -DNDEBUG -march=native`, interprocedural optimization enabled.
- Three measured runs per profile, 1,000 sampling-step warm-up per profile, fixed seed 1..8, alternating execution order.
- 100,000 accepted KMC steps or 1,000,000 Metropolis attempts per measured run.
- Dealloying: 25³, 50³ and 100³ conventional FCC cells, 10 at.% Au, 0.86 V, 300 K.
- Remote Visual Studio execution; debugger use should be matched for comparisons. Exact node, CPU model, CPU frequency, affinity and competing system load were not recorded. Subsequent benchmark versions report host hardware directly.

User-supplied output, preserved without rounding or recalculation:

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Model           Algo            Sites Mode                    ns/step Reject (%) RSS (B/site)
---------------------------------------------------------------------------------------------
dealloying      KMC             62500 minimal        1225.20 +/- 0.57      36.35        89.65
dealloying      KMC             62500 analysis       1460.96 +/- 2.44      36.35        89.65
dealloying      KMC            500000 minimal        1306.33 +/- 7.32      37.20        18.37
dealloying      KMC            500000 analysis       1531.58 +/- 2.49      37.20        18.49
dealloying      KMC           4000000 minimal        1358.55 +/- 0.68      37.48         9.53
dealloying      KMC           4000000 analysis       1592.78 +/- 1.21      37.48         9.65
heisenberg      Metropolis     500000 minimal          84.51 +/- 1.64      60.30        23.72
heisenberg      Metropolis     500000 analysis         84.78 +/- 0.12      60.30        23.72
zgb             KMC             40000 minimal         649.82 +/- 0.54       0.00       296.45
zgb             KMC             40000 analysis        651.93 +/- 0.23       0.00       296.45
ruo2            KMC              2048 minimal         513.35 +/- 0.57       0.00      5790.00
ruo2            KMC              2048 analysis        517.14 +/- 0.71       0.00      5790.00
pdo             KMC              2048 minimal        2183.00 +/- 1.37       0.00      5790.00
pdo             KMC              2048 analysis       2189.12 +/- 0.69       0.00      5790.00
~~~

Use this suite as the fixed reference for the subsequent refactor and consolidation.
Compare each model, lattice size and profile separately. Report changes in mean sampling-step time relative to this baseline, and check rejection fractions and the paired trajectory-consistency checks. The reported standard deviations describe run-to-run variation, not confidence intervals. RSS per site includes fixed process overhead and retained allocations from earlier cases; the largest dealloying lattice is the most informative case for per-site memory comparisons. These measurements are diagnostic references, not CI acceptance thresholds.

## Historical Windows measurements

Historical results supplied from a local **Windows | Benchmark | Release** run. The exact source revision was not recorded; these are reference measurements, not verified timings of the current code:

| Box side | Lattice sites | Lattice construction (s) | Total simulation initialization (s) | KMC execution (s) | KMC time/accepted step (ns) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 5 nm | 8,788 | 0.0066 ± 0.0003 | 0.0069 ± 0.0002 | 0.0874 ± 0.0006 | **874.4 ± 6.3** |
| 10 nm | 62,500 | 0.0435 ± 0.0008 | 0.0458 ± 0.0009 | 0.0878 ± 0.0008 | **878.1 ± 7.8** |
| 20 nm | 500,000 | 0.3356 ± 0.0013 | 0.3553 ± 0.0020 | 0.0900 ± 0.0006 | **900.2 ± 5.8** |

## Hardware

| Property | Reported value |
| --- | --- |
| Processor | 13th Gen Intel Core i7-13700KF |
| Base clock | 3.40 GHz |
| Cores / logical processors | 16 / 24 (one socket) |
| Cache | L1: 1.4 MB; L2: 24.0 MB; L3: 30.0 MB |
| Observed CPU speed | 5.31 GHz (Task Manager snapshot, not a fixed benchmark clock) |
| CPU utilization at snapshot | 5% |
| Virtualization | Enabled |

The processor's reported speed and utilization are snapshots rather than
controlled benchmark conditions. The exact MSVC compiler version, Windows
version, CPU affinity, and effective core frequency during the timed runs
were not recorded. The measurements are single-simulation,
single-thread execution, not a multi-core scaling benchmark.

## Interpretation and reproducibility

The measured cost rises from 874.4 to 900.2 ns per accepted step as the site
count increases from 8,788 to 500,000. This describes the **specific fixed-step
dealloying workload**, not an isolated complexity measurement of the event
selector: different lattice sizes may have different proportions of diffusion,
dissolution, and rejected events.

For meaningful comparisons between commits or implementations, use the same
hardware, compiler settings, fixed seed, and physical workload, and minimize
competing system activity. These are diagnostic measurements, not CI pass/fail
thresholds. See the [main README](../../README.md) for project context.

See the [benchmark application guide](README.md) for the reproducible workload and measurement definitions.
