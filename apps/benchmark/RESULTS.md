# Benchmark results

Frozen reference measurements for Kinetalis, recorded on 15 December 2026 on TUHH `hpc3`. Source reference: [d78c31b](https://github.com/Gidid56/Kinetalis/commit/d78c31b480e6ff170c784469bf0cac04a1f2e04b) (branch head when the measurements were supplied; the executable's Git revision and dirty status were unavailable). Minimal and analysis use the compile-time performance policy; memory uses the compile-time memory policy without scientific observers. These measurements precede process isolation and do not include the new absolute RSS column.

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 2.92 GHz startup mean | 3.71 GHz reported max
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 100000 KMC steps | 1000000 Metropolis attempts | timed last 80% | fixed seed 1..8

Study        Model                    Mode           Sites               ns/step Reject (%) RSS (B/site)
--------------------------------------------------------------------------------------------------------
dealloying   internal_cavity (KMC)    minimal        62500       932.68 +/- 0.53      36.35       101.65
dealloying   internal_cavity (KMC)    analysis       62500      1160.99 +/- 1.20      36.35       101.78
dealloying   internal_cavity (KMC)    memory         62500      1198.09 +/- 0.30      36.35        93.72
dealloying   internal_cavity (KMC)    minimal       500000       992.68 +/- 0.41      37.20        26.95
dealloying   internal_cavity (KMC)    analysis      500000      1220.37 +/- 1.38      37.20        27.07
dealloying   internal_cavity (KMC)    memory        500000      1274.88 +/- 3.71      37.20        18.95
dealloying   internal_cavity (KMC)    minimal      4000000      1060.31 +/- 2.41      37.48        17.60
dealloying   internal_cavity (KMC)    analysis     4000000      1302.36 +/- 1.88      37.48        17.72
dealloying   internal_cavity (KMC)    memory       4000000      1339.99 +/- 0.34      37.48         9.60
magnetism    heisenberg (Metropolis)  minimal       500000        90.33 +/- 0.57      60.30        76.79
magnetism    heisenberg (Metropolis)  analysis      500000        91.71 +/- 0.10      60.30        76.79
catalysis    zgb (KMC)                minimal        40000       647.07 +/- 0.17       0.00       960.00
catalysis    zgb (KMC)                analysis        40000       651.63 +/- 0.54       0.00       960.00
catalysis    zgb (KMC)                memory         40000      1005.45 +/- 2.01       0.00       960.00
catalysis    ruo2 (KMC)               minimal         2048       512.36 +/- 0.22       0.00     18752.00
catalysis    ruo2 (KMC)               analysis        2048       514.37 +/- 0.18       0.00     18752.00
catalysis    ruo2 (KMC)               memory          2048      1281.50 +/- 0.40       0.00     18752.00
catalysis    pdo (KMC)                minimal         2048      2011.21 +/- 2.15       0.00     18752.00
catalysis    pdo (KMC)                analysis        2048      2018.21 +/- 2.77       0.00     18752.00
catalysis    pdo (KMC)                memory          2048      3546.03 +/- 4.28       0.00     18752.00
~~~

For reproducibility and metric definitions, see the [benchmark guide](README.md). CPU affinity, effective clock frequency during execution and competing system load were not recorded. Standard deviations characterize variation within this session, not between sessions. RSS includes fixed process overhead and retained allocations from preceding cases.
