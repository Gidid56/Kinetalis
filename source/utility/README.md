# Utilities

Shared, nonphysical implementation helpers used throughout Kinetalis. The module keeps routine infrastructure separate from numerical algorithms and scientific models.

| Component | Purpose |
| --- | --- |
| [CSV](csv.h) | Table parsing, serialization, numeric field conversion and streaming tables with append-only column growth and configurable final padding. |
| [Files](file.h) | Directory creation, file operations, bounded open retries and write-error handling. |
| [Timers](timer.h) | Steady-clock timing and scoped guards that stop only the timing interval they own. |
| [Shared cache](shared_cache.h) | Thread-safe sharing of immutable objects by equality-comparable construction key, without extending object lifetime. |
| [Storage](storage.h) | Compile-time optional scalar and array storage; disabled fields discard writes and return defaults, not measurements. |
| [Sequences](sequence.h) | Linear and exponential sequences with checked increments and progression. |
| [Enums](enums.h), [ranges](ranges.h) and [formatting](format.h) | Reusable enum-indexed arrays, flag iteration, range operations and formatting helpers. |

~~~cpp
auto steps = sequence::exponential(100, 10000, 2.0);
auto temperatures = sequence::linear(300, 600, 50);
~~~

Include [`utility/sequence.h`](sequence.h) for these examples. CSV parsing is independent of statistical interpretation, and timers measure computational rather than simulated physical time.

See the [utility tests](../../tests/utility/) for usage and regression checks.
