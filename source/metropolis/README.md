# Metropolis Monte Carlo

`metropolis::Simulation<Model>` samples a fixed-temperature equilibrium distribution using symmetric proposals and the Metropolis acceptance rule. It reuses the common setup, seeded RNG, analysis plan and stopping criteria. The model provides a microstate type, proposal type, temperature, nonmutating proposal generation and local energy difference, and execution of an accepted proposal. No physical time is assigned to attempts.

For finite nonnegative temperature, nonpositive energy differences are accepted. At zero temperature positive differences are rejected; otherwise uphill moves are accepted with probability exp(-ΔE/kBT), evaluated by the physics library with cached typed inverse thermal energy. For positive thermal energies with an unrepresentable reciprocal, evaluation falls back to division. Nonfinite energy differences are rejected with an exception. Acceptance consumes a random number only for uphill proposals at nonzero thermal energy. The proposal's energy difference must refer to the actual state that will be stored if accepted.

`step()` counts accepted moves, `attempts()` counts all proposals, and `sampling_step()` equals attempts. `sweeps()` is attempts divided by the number of lattice sites. Empty lattices are exhausted without recording an attempt. Use `simulation::limit::Attempts` for a fixed sampling length. Rejections contribute repeated configurations to the Markov chain; sampling only accepted moves does not in general produce the desired equilibrium distribution. Use a separate equilibration plan and regularly spaced production measurements; initial and terminal snapshots are also emitted by the common analysis lifecycle.

Incremental observers derive from `metropolis::Observer<Simulation>` and implement `observe_accepted(state, proposal, delta)`. The engine binds subscribers once per run and calls them only for accepted moves, immediately before execution, while the old state is still available. The supplied delta is the accepted energy difference. Ordinary snapshot scheduling remains attempt-based, including rejected moves.

The [energy observer](energy.h) is available for any model providing `energy(state)` in addition to the local energy difference. It evaluates the full energy once per analysis session and adds the energy difference of each accepted move. It exposes `total()` and `mean()` (energy per lattice site), writes `energy.csv` in eV, and publishes the energy per site against sweeps. Rejected moves leave the energy unchanged. No full evaluation occurs at ordinary snapshots.

The [acceptance observer](acceptance.h) reports the fraction of accepted proposals since the previous snapshot and since the start of the current analysis session. It uses only the existing counters and does not subscribe to individual moves. Both fractions are undefined before the first attempt (empty optional in the API, `nan` in output). Pause/resume preserves the session baseline; a new analysis plan establishes a new baseline. The observer writes `acceptance.csv` and publishes both fractions against sweeps.

The initial interface assumes symmetric proposals. Asymmetric proposal distributions need a Hastings correction and are not supported.

See [the magnetism study](../../studies/magnetism/README.md) for an example.
