# Benchmark results

Frozen reference measurements for Kinetalis, recorded on 15 December 2026 on TUHH `hpc3`. Source reference: [0765f97](https://github.com/Gidid56/Kinetalis/commit/0765f97e64b51cb276fb76d0cf7d52778debb650) (branch head when the measurements were supplied; the executable's Git revision and dirty status were unavailable).

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 3.35 GHz startup mean | 3.71 GHz reported max
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 100000 KMC steps | 1000000 Metropolis attempts | timed last 80% | fixed seed 1..8

Study        Model                    Mode           Sites               ns/step Reject (%) RSS (B/site)
--------------------------------------------------------------------------------------------------------
dealloying   internal_cavity (KMC)    minimal        62500      1213.18 +/- 1.63      36.35        91.29
dealloying   internal_cavity (KMC)    analysis       62500      1436.72 +/- 2.92      36.35        91.42
dealloying   internal_cavity (KMC)    minimal       500000      1288.51 +/- 0.59      37.20        18.89
dealloying   internal_cavity (KMC)    analysis      500000      1509.46 +/- 0.80      37.20        18.89
dealloying   internal_cavity (KMC)    minimal      4000000      1354.71 +/- 1.07      37.48         9.56
dealloying   internal_cavity (KMC)    analysis     4000000      1583.80 +/- 0.24      37.48         9.69
magnetism    heisenberg (Metropolis)  minimal       500000        82.61 +/- 0.34      60.30        30.76
magnetism    heisenberg (Metropolis)  analysis      500000        84.11 +/- 0.60      60.30        30.76
catalysis    zgb (KMC)                minimal        40000       646.77 +/- 3.67       0.00       384.51
catalysis    zgb (KMC)                analysis       40000       649.81 +/- 3.40       0.00       384.51
catalysis    ruo2 (KMC)               minimal         2048       501.59 +/- 2.06       0.00      7510.00
catalysis    ruo2 (KMC)               analysis        2048       500.34 +/- 0.81       0.00      7510.00
catalysis    pdo (KMC)                minimal         2048      2095.91 +/- 0.85       0.00      7510.00
catalysis    pdo (KMC)                analysis        2048      2102.13 +/- 1.33       0.00      7510.00
~~~

For reproducibility and metric definitions, see the [benchmark guide](README.md). CPU affinity, effective clock frequency during execution and competing system load were not recorded. Standard deviations characterize variation within this session, not between sessions. RSS includes fixed process overhead and retained allocations from preceding cases.
