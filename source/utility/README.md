# Utilities

This module contains shared implementation helpers rather than physical models. Notable contracts:

- csv::Writer streams wide tables whose column identities can grow only by appending columns. Finalization pads earlier rows according to the chosen missing-value policy. CSV table parsing is separate from statistical interpretation.
- File helpers create output directories, retry file opening with a bounded timeout and distinguish failed writes from successful ones.
- Timer uses a steady clock; Guard starts/stops timing only if it owns the run. These measurements are wall-clock durations, not simulated physical time.
- Storage and ArrayStorage provide compile-time optional fields. Disabled storage deliberately discards writes and returns default values; consumers must not interpret those defaults as measured data.

Sequence construction rejects invalid step sizes and nonprogressing sequences. Enum helpers adapt magic_enum for indexed arrays and flag iteration.
