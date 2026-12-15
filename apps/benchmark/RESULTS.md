# Benchmark results

## Baseline 1 — Before neighborhood interface refactoring

Frozen reference measurements for Kinetalis, recorded on 15 December 2026 on TUHH `hpc3`. Source reference: [636c3df](https://github.com/Gidid56/Kinetalis/commit/636c3dfad8a381ff883fcbeda5412adcc81135ce) (branch head when the measurements were supplied; the executable's Git revision and dirty status were unavailable). Minimal and analysis use the compile-time performance policy; memory uses the compile-time memory policy without scientific observers. RSS is sampled after `malloc_trim(0)`, outside the timed interval.

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 3.13 GHz startup mean | 3.71 GHz reported max
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 100000 KMC steps | 1000000 Metropolis attempts | timed last 80% | fixed seed 1..8

Study        Model                    Mode           Sites               ns/step Reject (%) RSS (B/site)
--------------------------------------------------------------------------------------------------------
dealloying   internal_cavity (KMC)    minimal        62500       933.38 +/- 1.41      36.35       101.65
dealloying   internal_cavity (KMC)    analysis       62500      1166.65 +/- 6.25      36.35       101.78
dealloying   internal_cavity (KMC)    memory         62500      1203.51 +/- 0.58      36.35        93.65
dealloying   internal_cavity (KMC)    minimal       500000     1013.81 +/- 33.65      37.20        26.95
dealloying   internal_cavity (KMC)    analysis      500000     1247.38 +/- 24.76      37.20        27.07
dealloying   internal_cavity (KMC)    memory        500000     1301.39 +/- 31.06      37.20        18.94
dealloying   internal_cavity (KMC)    minimal      4000000      1065.56 +/- 5.08      37.48        17.60
dealloying   internal_cavity (KMC)    analysis     4000000      1310.21 +/- 4.27      37.48        17.72
dealloying   internal_cavity (KMC)    memory       4000000      1346.07 +/- 0.26      37.48         9.60
magnetism    heisenberg (Metropolis)  minimal       500000        90.55 +/- 0.28      60.30        23.70
magnetism    heisenberg (Metropolis)  analysis      500000        92.88 +/- 0.75      60.30        23.70
catalysis    zgb (KMC)                minimal        40000       645.62 +/- 0.21       0.00       154.01
catalysis    zgb (KMC)                analysis       40000       650.94 +/- 0.62       0.00       154.01
catalysis    zgb (KMC)                memory         40000      1015.43 +/- 2.54       0.00       146.02
catalysis    ruo2 (KMC)               minimal         2048       513.43 +/- 0.30       0.00      2652.00
catalysis    ruo2 (KMC)               analysis        2048       515.28 +/- 0.21       0.00      2652.00
catalysis    ruo2 (KMC)               memory          2048      1269.21 +/- 0.43       0.00      2644.00
catalysis    pdo (KMC)                minimal         2048      2007.12 +/- 1.57       0.00      2894.00
catalysis    pdo (KMC)                analysis        2048      2014.66 +/- 3.74       0.00      2894.00
catalysis    pdo (KMC)                memory          2048      3548.72 +/- 8.63       0.00      2886.00
~~~

## Baseline 2 — After neighborhood interface refactoring

Frozen measurements supplied on 15 December 2026 after unifying process slots and accepted-event neighborhood execution, removing redundant slot bounds checks, and resolving the source neighborhood directly at selection. Source reference: [87f40af](https://github.com/Gidid56/Kinetalis/commit/87f40af5e4b30094c8b1a5552c9fa5d42f3dc099) (branch head when the measurements were supplied; the executable's revision, execution timestamp and environment header were not supplied for this run). The table is preserved as supplied without substituting measurements from other runs.

~~~text
Study        Model                    Mode           Sites               ns/step Reject (%) RSS (B/site)
--------------------------------------------------------------------------------------------------------
dealloying   internal_cavity (KMC)    minimal        62500       930.18 +/- 0.25      36.35       100.60
dealloying   internal_cavity (KMC)    analysis       62500      1157.82 +/- 1.42      36.35       100.73
dealloying   internal_cavity (KMC)    memory         62500      1219.06 +/- 0.18      36.35        92.60
dealloying   internal_cavity (KMC)    minimal       500000       995.44 +/- 0.42      37.20        26.82
dealloying   internal_cavity (KMC)    analysis      500000      1225.48 +/- 1.53      37.20        26.94
dealloying   internal_cavity (KMC)    memory        500000      1298.68 +/- 0.98      37.20        18.81
dealloying   internal_cavity (KMC)    minimal      4000000     1098.11 +/- 75.35      37.48        17.59
dealloying   internal_cavity (KMC)    analysis     4000000      1289.60 +/- 1.52      37.48        17.71
dealloying   internal_cavity (KMC)    memory       4000000      1357.05 +/- 0.69      37.48         9.58
magnetism    heisenberg (Metropolis)  minimal       500000        84.72 +/- 0.37      60.30        23.58
magnetism    heisenberg (Metropolis)  analysis      500000        86.79 +/- 0.33      60.30        23.58
catalysis    zgb (KMC)                minimal        40000       637.84 +/- 0.43       0.00       152.99
catalysis    zgb (KMC)                analysis       40000       639.58 +/- 0.69       0.00       152.99
catalysis    zgb (KMC)                memory         40000      1014.69 +/- 6.56       0.00       145.00
catalysis    ruo2 (KMC)               minimal         2048       507.64 +/- 4.63       0.00       2632.00
catalysis    ruo2 (KMC)               analysis        2048       510.47 +/- 2.79       0.00       2632.00
catalysis    ruo2 (KMC)               memory          2048      1268.37 +/- 1.37       0.00       2624.00
catalysis    pdo (KMC)                minimal         2048      2023.80 +/- 3.39       0.00       2874.00
catalysis    pdo (KMC)                analysis        2048      2028.28 +/- 3.38       0.00       2874.00
catalysis    pdo (KMC)                memory          2048      3556.29 +/- 6.02       0.00       2866.00
~~~

The 4,000,000-site minimal dealloying measurement has a sample standard deviation of 75.35 ns/step (6.86% of the mean), considerably higher than the other rows. Retain the reported measurement, but use caution when assessing small performance changes against this row.

## Baseline 3 — Single dispatch and consistent neighborhood references

Frozen reference measurements recorded on 15 December 2026 after consolidating selected-event process dispatch, passing neighborhoods by reference during rate reconstruction, and removing redundant site identity from slot location construction. Source reference: [11b8ad2](https://github.com/Gidid56/Kinetalis/commit/11b8ad22b9a20a07682929ed39e3010d969aded6) (branch head when the measurements were supplied; the executable's Git revision and dirty status were unavailable).

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Executed: 2026-12-15T17:05:06Z
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 3.19 GHz startup mean | 3.71 GHz reported max
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 100000 KMC steps | 1000000 Metropolis attempts | timed last 80% | fixed seed 1..8

Study        Model                    Mode           Sites               ns/step Reject (%) RSS (B/site)
--------------------------------------------------------------------------------------------------------
dealloying   internal_cavity (KMC)    minimal        62500       877.21 +/- 0.79      36.35       100.66
dealloying   internal_cavity (KMC)    analysis       62500      1105.43 +/- 0.68      36.35       100.79
dealloying   internal_cavity (KMC)    memory         62500      1135.95 +/- 0.81      36.35        92.67
dealloying   internal_cavity (KMC)    minimal       500000       936.27 +/- 2.13      37.20        26.83
dealloying   internal_cavity (KMC)    analysis      500000      1174.14 +/- 2.25      37.20        26.94
dealloying   internal_cavity (KMC)    memory        500000      1219.91 +/- 2.69      37.20        18.82
dealloying   internal_cavity (KMC)    minimal      4000000       999.67 +/- 4.45      37.48        17.58
dealloying   internal_cavity (KMC)    analysis     4000000      1249.97 +/- 3.62      37.48        17.71
dealloying   internal_cavity (KMC)    memory       4000000      1278.55 +/- 0.87      37.48         9.58
magnetism    heisenberg (Metropolis)  minimal       500000        83.75 +/- 0.27      60.30        23.58
magnetism    heisenberg (Metropolis)  analysis      500000        86.37 +/- 0.20      60.30        23.58
catalysis    zgb (KMC)                minimal        40000       594.44 +/- 0.64       0.00       152.37
catalysis    zgb (KMC)                analysis       40000       596.61 +/- 0.50       0.00       152.37
catalysis    zgb (KMC)                memory         40000       931.35 +/- 0.72       0.00       144.38
catalysis    ruo2 (KMC)               minimal         2048       457.93 +/- 0.82       0.00       2624.00
catalysis    ruo2 (KMC)               analysis        2048       459.95 +/- 0.35       0.00       2624.00
catalysis    ruo2 (KMC)               memory          2048     1211.99 +/- 10.28       0.00       2616.00
catalysis    pdo (KMC)                minimal         2048      1921.04 +/- 1.44       0.00       2866.00
catalysis    pdo (KMC)                analysis        2048      1925.32 +/- 0.75       0.00       2866.00
catalysis    pdo (KMC)                memory          2048      3489.24 +/- 0.69       0.00       2858.00
~~~

## Baseline 4 — After hot-path optimization

Frozen reference measurements recorded on 15 December 2026 after retaining fused independent-slot rate accumulation, removing duplicate rate validation, reusing expanded neighborhoods during affected-site traversal, and detecting slot-record changes directly under the memory policy. The empty-record shortcut, compile-time endpoint array construction and explicit byte-width compact-index fast path were discarded. Source reference: [a66a3d3](https://github.com/Gidid56/Kinetalis/commit/a66a3d3dcc18901c94a99785763494b73e23374d) (branch head when the measurements were supplied; the executable's Git revision and dirty status were unavailable). This confirmation run after the compact-index revert is the reference for subsequent code cleanup.

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Executed: 2026-12-15T17:58:50Z
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 3.12 GHz startup mean | 3.71 GHz reported max
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 100000 KMC steps | 1000000 Metropolis attempts | timed last 80% | fixed seed 1..8

Study        Model                    Mode           Sites               ns/step Reject (%) RSS (B/site)
--------------------------------------------------------------------------------------------------------
dealloying   internal_cavity (KMC)    minimal        62500       863.33 +/- 0.46      36.35       101.32
dealloying   internal_cavity (KMC)    analysis       62500      1092.74 +/- 2.55      36.35       101.38
dealloying   internal_cavity (KMC)    memory         62500      1104.13 +/- 0.46      36.35        93.26
dealloying   internal_cavity (KMC)    minimal       500000       926.24 +/- 1.60      37.20        26.90
dealloying   internal_cavity (KMC)    analysis      500000      1154.74 +/- 1.93      37.20        27.02
dealloying   internal_cavity (KMC)    memory        500000      1178.43 +/- 0.37      37.20        18.89
dealloying   internal_cavity (KMC)    minimal      4000000       988.85 +/- 0.93      37.48        17.59
dealloying   internal_cavity (KMC)    analysis     4000000      1231.23 +/- 1.32      37.48        17.72
dealloying   internal_cavity (KMC)    memory       4000000      1246.23 +/- 0.84      37.48         9.59
magnetism    heisenberg (Metropolis)  minimal       500000        82.50 +/- 0.24      60.30        23.65
magnetism    heisenberg (Metropolis)  analysis      500000        85.08 +/- 0.71      60.30        23.65
catalysis    zgb (KMC)                minimal        40000       616.65 +/- 3.30       0.00       153.29
catalysis    zgb (KMC)                analysis       40000       617.51 +/- 3.05       0.00       153.29
catalysis    zgb (KMC)                memory         40000       874.25 +/- 0.20       0.00       145.31
catalysis    ruo2 (KMC)               minimal         2048       451.70 +/- 0.29       0.00       2636.00
catalysis    ruo2 (KMC)               analysis        2048       453.32 +/- 1.19       0.00       2636.00
catalysis    ruo2 (KMC)               memory          2048      1088.31 +/- 1.23       0.00       2628.00
catalysis    pdo (KMC)                minimal         2048      1840.13 +/- 1.11       0.00       2878.00
catalysis    pdo (KMC)                analysis        2048      1842.33 +/- 4.38       0.00       2878.00
catalysis    pdo (KMC)                memory          2048      2909.65 +/- 14.90       0.00       2870.00
~~~

For reproducibility and metric definitions, see the [benchmark guide](README.md). CPU affinity, effective clock frequency during execution and competing system load were not recorded. Standard deviations characterize variation within this session, not between sessions. RSS includes fixed process overhead and any retained allocations not released by allocator trimming.
