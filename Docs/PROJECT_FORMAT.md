# Working cassette format

The original working cassette lives at `%LOCALAPPDATA%\TapeDAW\WorkingCassette` on Windows. New and opened projects use private working copies under `%LOCALAPPDATA%\TapeDAW\Cassettes`. The last active working audio reopens on startup. Save a named project to recall its mixer, mute state and position.

A completed take is a `take-N` folder, with a decimal generation number. Its `take.txt` begins with `TapeDAW-48k-f32-v1`, followed by start frame, frame count and track bitmask separated by spaces. Bit zero represents Track 1. Each selected track has a `track-N.f32` file containing interleaved stereo IEEE 754 float32 samples in little-endian order at 48 kHz and no per-file header. The app applies committed takes in generation order. Gaps play silence.

A recording writes to `pending`. The writer drains the capture buffer, closes the track files, checks their lengths and writes the header before publishing the directory under its committed generation number. An aborted or failed take remains unpublished. If the app is interrupted during a take, committed audio is used on restart and the next recording archives the pending folder as `interrupted-N`. Unpublished takes can be retained for manual inspection. The app does not yet recover them automatically. The filesystem publish protects prior takes against interrupted application writes. The current format offers no power-loss durability guarantee.

Older generations are retained, including overwritten audio. Storage grows with each take and there is no compaction in this revision. A ten-minute stereo take on one track uses about 230 MB.

## Named projects

A `.tapedaw` directory contains `Project.xml` and a sibling `Audio` directory with committed takes. The manifest records transport position, mixer and tape parameters, FX routing, device-specific input assignments and mixer mute state. Tracks reopen disarmed and transport stopped. Physical input assignments restore when the saved device identity matches. When it differs, assign new inputs in Audio Preferences. Legacy instrument assignments are skipped. Affected LINE tracks open in TAP and previously recorded audio is preserved. Saving in 1.5.0 writes only the current format fields.

Save stages the complete snapshot in a sibling directory before publishing. Updating an existing project uses a temporary backup rename, then swaps in the completed snapshot. If publication fails, TapeDAW attempts to restore the old project. A leftover `.tapedaw-backup-…` directory may contain the previous save after interruption. Working audio is never taken from a partially written save.
