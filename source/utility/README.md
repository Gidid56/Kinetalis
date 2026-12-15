# Utilities

Shared, nonphysical implementation helpers used throughout Kinetalis. Include the individual headers needed by each component.

| Component | Purpose |
| --- | --- |
| [CSV](csv.h) | Table parsing, serialization, numeric field conversion and streaming tables with append-only column growth and configurable final padding. |
| [Files](file.h) | Directory creation, file operations, bounded open retries and write/close-error handling. |
| [Process information](process.h) | Resident memory and cache capacities as integer byte counts (`utility::Byte`), CPU frequencies as physical quantities, host hardware (Windows and Linux), and embedded build provenance. |
| [Timers](timer.h) | Steady-clock timing and scoped `TimerGuard` objects that stop only the timing interval they own. |
| [Sequences](sequence.h) | Checked linear parameter sequences with an inclusive final endpoint, including physical quantities. |
| [Compact indices](compact_indices.h) | Fixed-width unsigned index vectors selecting 8, 16, 32 or 64 bits from the maximum index. |
| [Enums](enums.h) | Enum-indexed arrays and flag iteration using magic_enum. |
| [Colors](colors.h) | RGB byte arrays and named color constants. |

~~~cpp
#include "utility/sequence.h"

auto temperatures = sequence::linear(300, 600, 50);
~~~

Use standard-library algorithms for generic range operations; specify an
appropriate accumulator type when folding counts or physical quantities.
CSV parsing provides reusable tabular data access; timers measure computational runtime.

See the [utility tests](../../tests/utility/) for usage and regression checks.
