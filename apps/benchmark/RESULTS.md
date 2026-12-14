# Benchmark reference measurements

## Hardware-identified refactor and consolidation reference — 2026-12-15

Measured on TUHH `hpc3` with the native Release benchmark preset. This hardware-identified run is the reference presented in the repository README. The original pre-refactor baseline is retained below for longitudinal comparisons.

Source reference: [d4ed704](https://github.com/Gidid56/Kinetalis/commit/d4ed704129ff93784db4a84e6ee5bc076b3d895a) (branch head when these results were supplied; the remote executable reports its Git revision and dirty status as unknown).

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 2 sockets | 32 cores | 64 logical CPUs
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 1000 warm-up | 100000 KMC steps | 1000000 Metropolis attempts | fixed seed 1..8
Model           Algo            Sites Mode                    ns/step Reject (%) RSS (B/site)
---------------------------------------------------------------------------------------------
dealloying      KMC             62500 minimal        1210.55 +/- 0.43      36.35        89.65
dealloying      KMC             62500 analysis       1450.93 +/- 6.25      36.35        89.78
dealloying      KMC            500000 minimal        1293.71 +/- 0.39      37.20        18.44
dealloying      KMC            500000 analysis       1528.04 +/- 2.04      37.20        18.57
dealloying      KMC           4000000 minimal        1360.44 +/- 0.67      37.48         9.79
dealloying      KMC           4000000 analysis       1596.12 +/- 1.34      37.48         9.79
heisenberg      Metropolis     500000 minimal          83.05 +/- 0.13      60.30        78.29
heisenberg      Metropolis     500000 analysis         85.14 +/- 0.18      60.30        78.29
zgb             KMC             40000 minimal         643.15 +/- 2.02       0.00       978.64
zgb             KMC             40000 analysis        649.26 +/- 5.14       0.00       978.64
ruo2            KMC              2048 minimal         526.35 +/- 0.42       0.00       2954.00
ruo2            KMC              2048 analysis        529.39 +/- 2.26       0.00       2954.00
pdo             KMC              2048 minimal        2067.09 +/- 0.55       0.00       2954.00
pdo             KMC              2048 analysis       2080.11 +/- 5.12       0.00       2954.00
~~~

Cache capacities are host-wide totals. CPU affinity, clock frequency and competing system load were not recorded. Rejection fractions agree with the original baseline to the displayed precision. RSS differs substantially between sessions for the smaller models, consistent with process-wide allocation retention; this metric cannot establish model-specific memory regressions in a sequential multi-model suite. Timing variation across sessions also exceeds the within-session standard deviations in several cases.

## Earlier hardware-identified run — 2026-12-15

The preceding measurement on the same reported host and processor is preserved for assessing between-session variability. Exact executable revision was not independently verified.

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Host: hpc3 | CPU: AMD EPYC 9124 16-Core Processor | 64 logical CPUs | 377.10 GiB RAM
Model           Algo            Sites Mode                    ns/step Reject (%) RSS (B/site)
---------------------------------------------------------------------------------------------
dealloying      KMC             62500 minimal        1216.32 +/- 0.46      36.35        89.39
dealloying      KMC             62500 analysis       1462.00 +/- 5.22      36.35        89.39
dealloying      KMC            500000 minimal        1291.36 +/- 0.59      37.20        18.33
dealloying      KMC            500000 analysis       1539.58 +/- 0.50      37.20        18.46
dealloying      KMC           4000000 minimal        1354.86 +/- 1.27      37.48         9.52
dealloying      KMC           4000000 analysis       1597.92 +/- 0.86      37.48         9.65
heisenberg      Metropolis     500000 minimal          81.45 +/- 0.10      60.30        23.69
heisenberg      Metropolis     500000 analysis         83.55 +/- 0.12      60.30        23.69
zgb             KMC             40000 minimal         657.25 +/- 0.14       0.00       296.14
zgb             KMC             40000 analysis        660.96 +/- 0.20       0.00       296.14
ruo2            KMC              2048 minimal         523.20 +/- 0.93       0.00      5788.00
ruo2            KMC              2048 analysis        525.76 +/- 0.29       0.00      5788.00
pdo             KMC              2048 minimal        2048.93 +/- 1.19       0.00      5788.00
pdo             KMC              2048 analysis       2068.88 +/- 12.41       0.00      5788.00
~~~

## Original refactor and consolidation baseline — 2026-12-15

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

Retain this original suite as the fixed historical reference for the subsequent refactor and consolidation.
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
