# Benchmark results

Reference measurements for Kinetalis refactoring and consolidation, recorded on 15 December 2026 on TUHH `hpc3`. Source reference: [a932eb6](https://github.com/Gidid56/Kinetalis/commit/a932eb6e4536cda8f45fd876a0ff0b4d329833e9) (branch head when the measurements were supplied; the executable's Git revision and dirty status were unavailable).

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 3.13 GHz startup mean | 3.71 GHz reported max
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 1000 warm-up | 100000 KMC steps | 1000000 Metropolis attempts | fixed seed 1..8

Model           Algo            Sites Mode                    ns/step Reject (%) RSS (B/site)
---------------------------------------------------------------------------------------------
dealloying      KMC             62500 minimal        1208.60 +/- 0.06      36.35        91.23
dealloying      KMC             62500 analysis       1431.85 +/- 0.39      36.35        91.36
dealloying      KMC            500000 minimal        1293.85 +/- 1.42      37.20        18.64
dealloying      KMC            500000 analysis       1515.00 +/- 0.62      37.20        18.77
dealloying      KMC           4000000 minimal        1361.51 +/- 0.82      37.48         9.56
dealloying      KMC           4000000 analysis       1595.54 +/- 1.03      37.48         9.69
heisenberg      Metropolis     500000 minimal          82.92 +/- 0.19      60.30        23.42
heisenberg      Metropolis     500000 analysis         85.01 +/- 0.05      60.30        23.42
zgb             KMC             40000 minimal         644.85 +/- 0.89       0.00       292.86
zgb             KMC             40000 analysis        648.08 +/- 1.01       0.00       292.86
ruo2            KMC              2048 minimal         512.05 +/- 0.06       0.00      5720.00
ruo2            KMC              2048 analysis        514.72 +/- 0.26       0.00      5720.00
pdo             KMC              2048 minimal        2065.74 +/- 7.46       0.00      5722.00
pdo             KMC              2048 analysis       2074.09 +/- 1.98       0.00      5722.00
~~~

These reference measurements used the original timing protocol (a separate 1,000-step warm-up, followed by timing the entire run). The current benchmark times the final 80% of each run instead; direct timing comparisons therefore require a new reference run. For reproducibility and metric definitions, see the [benchmark guide](README.md). CPU affinity, effective clock frequency during execution and competing system load were not recorded. Standard deviations characterize variation within this session, not between sessions. RSS includes fixed process overhead and retained allocations from preceding cases.
