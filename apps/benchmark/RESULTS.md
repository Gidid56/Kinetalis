# Benchmark results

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

For reproducibility and metric definitions, see the [benchmark guide](README.md). CPU affinity, effective clock frequency during execution and competing system load were not recorded. Standard deviations characterize variation within this session, not between sessions. RSS includes fixed process overhead and any retained allocations not released by allocator trimming.
