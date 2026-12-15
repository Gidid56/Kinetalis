# Benchmark results

Frozen reference measurements for Kinetalis, recorded on 15 December 2026 on TUHH `hpc3`. Source reference: [4f6f921](https://github.com/Gidid56/Kinetalis/commit/4f6f9212d88a15201e05f7cda73400ee2cd029fc) (branch head when the measurements were supplied; the executable's Git revision and dirty status were unavailable). Minimal and analysis use the performance policy; memory uses the memory policy without scientific observers. These measurements were made with the runtime-policy implementation, before compile-time specialization was restored.

~~~text
Kinetalis benchmark | 3 runs | mean +/- sample SD
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 3.30 GHz startup mean | 3.71 GHz reported max
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 100000 KMC steps | 1000000 Metropolis attempts | timed last 80% | fixed seed 1..8

Study        Model                    Mode           Sites               ns/step Reject (%) RSS (B/site)
--------------------------------------------------------------------------------------------------------
dealloying   internal_cavity (KMC)    minimal        62500      1128.24 +/- 2.96      36.35        98.50
dealloying   internal_cavity (KMC)    analysis       62500      1355.77 +/- 1.57      36.35        98.57
dealloying   internal_cavity (KMC)    memory         62500      1282.05 +/- 2.02      36.35        90.51
dealloying   internal_cavity (KMC)    minimal       500000      1184.16 +/- 0.90      37.20        26.64
dealloying   internal_cavity (KMC)    analysis      500000      1411.62 +/- 3.79      37.20        26.76
dealloying   internal_cavity (KMC)    memory        500000      1347.96 +/- 1.49      37.20        18.64
dealloying   internal_cavity (KMC)    minimal      4000000      1246.98 +/- 3.24      37.48        17.56
dealloying   internal_cavity (KMC)    analysis     4000000      1481.93 +/- 3.92      37.48        17.69
dealloying   internal_cavity (KMC)    memory       4000000      1413.69 +/- 2.62      37.48         9.56
magnetism    heisenberg (Metropolis)  minimal       500000        81.57 +/- 0.24      60.30        76.48
magnetism    heisenberg (Metropolis)  analysis      500000        83.55 +/- 0.18      60.30        76.48
catalysis    zgb (KMC)                minimal        40000       725.89 +/- 1.98       0.00       956.11
catalysis    zgb (KMC)                analysis       40000       730.37 +/- 1.01       0.00       956.11
catalysis    zgb (KMC)                memory         40000      1012.28 +/- 1.05       0.00       956.11
catalysis    ruo2 (KMC)               minimal         2048       613.96 +/- 1.10       0.00     18674.00
catalysis    ruo2 (KMC)               analysis        2048       616.33 +/- 2.42       0.00     18674.00
catalysis    ruo2 (KMC)               memory          2048      1174.39 +/- 0.79       0.00     18674.00
catalysis    pdo (KMC)                minimal         2048      2264.20 +/- 2.62       0.00     18674.00
catalysis    pdo (KMC)                analysis        2048      2268.06 +/- 1.35       0.00     18674.00
catalysis    pdo (KMC)                memory          2048      3547.30 +/- 4.67       0.00     18674.00
~~~

For reproducibility and metric definitions, see the [benchmark guide](README.md). CPU affinity, effective clock frequency during execution and competing system load were not recorded. Standard deviations characterize variation within this session, not between sessions. RSS includes fixed process overhead and retained allocations from preceding cases.
