# Benchmark results

## Final reference for v0.8.0

Single-threaded reference measurements supplied on 16 December 2026 from TUHH `hpc3`, before the version bump to 0.8.0. The executable reported version 0.7.1; its exact Git revision and dirty status are unknown. The reported source and build metadata are preserved as supplied. This is the reference for future performance comparisons, not a measurement verified against the tagged release commit.

Minimal and analysis use the compile-time performance policy; memory uses the compile-time memory policy without scientific observers. RSS is sampled after `malloc_trim(0)`, outside the timed interval. See the [benchmark guide](README.md) for workload and measurement definitions.

~~~text
Executed: 2026-12-16T06:50:50Z
Source: Kinetalis 0.7.1 | unknown | modified=unknown
Build: GNU 14.2.0 | Release | C++26 | -O3 -DNDEBUG -march=native | LTO=on
Host: hpc3 | 377.10 GiB RAM
CPU: AMD EPYC 9124 16-Core Processor | 3.21 GHz startup mean | 3.71 GHz reported max
Cache totals: L1 2.00 MiB | L2 32.00 MiB | L3 128.00 MiB
Sampling: 100000 KMC steps | 1000000 Metropolis attempts | timed last 80% | fixed seed 1..8

Study        Model                    Mode           Sites               ns/step Reject (%) RSS (B/site)
--------------------------------------------------------------------------------------------------------
dealloying   internal_cavity (KMC)    minimal        62500       860.14 +/- 2.45      36.35       100.99
dealloying   internal_cavity (KMC)    analysis       62500      1103.62 +/- 3.25      36.35       101.06
dealloying   internal_cavity (KMC)    memory         62500      1100.72 +/- 0.07      36.35        92.93
dealloying   internal_cavity (KMC)    minimal       500000       922.42 +/- 1.53      37.20        26.91
dealloying   internal_cavity (KMC)    analysis      500000      1164.76 +/- 0.59      37.20        27.03
dealloying   internal_cavity (KMC)    memory        500000      1180.03 +/- 0.29      37.20        18.90
dealloying   internal_cavity (KMC)    minimal      4000000       988.84 +/- 3.01      37.48        17.59
dealloying   internal_cavity (KMC)    analysis      4000000      1240.29 +/- 1.13      37.48        17.72
dealloying   internal_cavity (KMC)    memory        4000000      1248.91 +/- 1.10      37.48         9.59
magnetism    heisenberg (Metropolis)  minimal       500000        83.93 +/- 0.25      60.30        23.66
magnetism    heisenberg (Metropolis)  analysis      500000        85.58 +/- 0.25      60.30        23.66
catalysis    zgb (KMC)                minimal        40000       587.09 +/- 0.30       0.00       151.55
catalysis    zgb (KMC)                analysis       40000       587.57 +/- 0.48       0.00       151.55
catalysis    zgb (KMC)                memory         40000       858.48 +/- 0.36       0.00       143.46
catalysis    ruo2 (KMC)               minimal         2048       440.14 +/- 0.39       0.00       2640.00
catalysis    ruo2 (KMC)               analysis        2048       444.80 +/- 0.41       0.00       2638.00
catalysis    ruo2 (KMC)               memory          2048       894.91 +/- 1.05       0.00       2628.00
catalysis    pdo (KMC)                minimal         2048      1825.65 +/- 1.40       0.00       2862.00
catalysis    pdo (KMC)                analysis        2048      1832.85 +/- 0.39       0.00       2862.00
catalysis    pdo (KMC)                memory          2048      2678.27 +/- 6.41       0.00       2854.00
~~~
