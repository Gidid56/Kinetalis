# Simulation — technical reference

For an introduction and practical examples, see the [module README](README.md).

Base owns the lattice, RNG, accepted-step count, simulation status and wall-clock timers. Construction creates the lattice, applies its fill function using the simulation RNG, then marks every site pristine. Physical time belongs to the KMC scheduler, not the wall-clock timer.

RandomEngine implements xoshiro256+ 1.0. Its seed is eight 32-bit words, serialized as eight hexadecimal groups separated by hyphens; the all-zero state is invalid. A uniform binary64 fraction in [0, 1) is constructed from the upper 53 output bits. Bounded integers use rejection sampling of high bits, avoiding modulo bias.

A seed initializes an entire simulation, including random filling. Reproducing a trajectory also requires the same model, geometry, initialization and random-number consumption; identical seeds alone do not guarantee bitwise agreement across revisions or floating-point implementations. Batch seeds are assigned before worker execution (see [batch](../batch/README.md)).
