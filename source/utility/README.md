# Utilities

Shared, nonphysical implementation helpers used throughout Kinetalis. Include the individual headers needed by each component.

| Component | Purpose |
| --- | --- |
| [CSV](csv.h) | Table parsing, serialization, numeric field conversion and streaming tables with append-only column growth and configurable final padding. |
| [Files](file.h) | Directory creation, file operations, bounded open retries and write/close-error handling. |
| [Timers](timer.h) | Steady-clock timing and scoped `TimerGuard` objects that stop only the timing interval they own. |
| [Shared cache](shared_cache.h) | Thread-safe sharing of immutable objects by equality-comparable construction key, without extending object lifetime. |
| [Sequences](sequence.h) | Checked linear parameter sequences with an inclusive final endpoint, including physical quantities. |
| [Enums](enums.h) | Enum-indexed arrays and flag iteration using magic_enum. |
| [Colors](color.h) | RGB byte arrays and named color constants. |
| [Build information](build_info.h) | Embedded build provenance. |

~~~cpp
#include "utility/sequence.h"

auto temperatures = sequence::linear(300, 600, 50);
~~~

Use standard-library algorithms for generic range operations; specify an
appropriate accumulator type when folding counts or physical quantities.
CSV parsing is independent of statistical interpretation, and timers measure
computational rather than simulated physical time.

See the [utility tests](../../tests/utility/) for usage and regression checks.
