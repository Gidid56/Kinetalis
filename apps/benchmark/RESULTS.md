# Benchmark results

Frozen reference measurements for Kinetalis, recorded on 15 December 2026 on TUHH `hpc3`. These measurements precede the introduction of the runtime policy and correspond to the performance policy (site-rate cache enabled). No memory-policy reference measurements are available for the expanded suite yet. The executable's Git revision and dirty status were unavailable; the performance policy is configured to match the reported cache setting.

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 3.08 GHz startup mean | 3.71 GHz reported max
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 100000 KMC steps | 1000000 Metropolis attempts | timed last 80% | fixed seed 1..8

Study        Model                    Mode           Sites               ns/step Reject (%) RSS (B/site)
--------------------------------------------------------------------------------------------------------
dealloying   internal_cavity (KMC)    minimal        62500       918.59 +/- 1.46      36.35        99.35
dealloying   internal_cavity (KMC)    analysis       62500      1146.36 +/- 1.37      36.35        99.42
dealloying   internal_cavity (KMC)    minimal       500000       981.93 +/- 1.37      37.20        26.89
dealloying   internal_cavity (KMC)    analysis      500000      1211.43 +/- 2.27      37.20        26.89
dealloying   internal_cavity (KMC)    minimal      4000000      1052.52 +/- 1.23      37.48        17.72
dealloying   internal_cavity (KMC)    analysis     4000000      1291.22 +/- 1.77      37.48        17.72
magnetism    heisenberg (Metropolis)  minimal       500000        83.53 +/- 0.15      60.30       141.76
magnetism    heisenberg (Metropolis)  analysis      500000        85.60 +/- 0.09      60.30       141.76
catalysis    zgb (KMC)                minimal        40000       645.63 +/- 0.97       0.00      1772.03
catalysis    zgb (KMC)                analysis       40000       649.89 +/- 0.06       0.00      1772.03
catalysis    ruo2 (KMC)               minimal         2048       507.79 +/- 0.39       0.00     34610.00
catalysis    ruo2 (KMC)               analysis        2048       509.10 +/- 1.21       0.00     34610.00
catalysis    pdo (KMC)                minimal         2048      2079.24 +/- 1.00       0.00     34610.00
catalysis    pdo (KMC)                analysis        2048      2084.83 +/- 0.96       0.00     34610.00
~~~

For reproducibility and metric definitions, see the [benchmark guide](README.md). CPU affinity, effective clock frequency during execution and competing system load were not recorded. Standard deviations characterize variation within this session, not between sessions. RSS includes fixed process overhead and retained allocations from preceding cases.
