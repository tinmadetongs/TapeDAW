# Project status

## 1.5.0

VST3 hosting was removed. MIDI Preferences provides saved input and output selection and note/CC mappings for the transport, mixer and effects. Track and master mutes are part of the named project mix. Cassette projects from earlier versions reopen with their recorded tracks.

The Launchpad X TapeDAW page uses PerformanceSampler 0.8.0 with separate control and LED ports. Linux Debug desktop and all 27 core tests in Debug and Release passed. Injected MIDI checks covered channel filtering, repeated button presses, CC fader control and Launchpad page isolation. Windows compilation, ASIO and physical MIDI/Launchpad X verification are pending for this revision.

## 1.0.0

| Area | Status |
| --- | --- |
| Cassette | Drawn compartment, shell and reels. Pack diameters and angles follow the shared tape frame. Click the cassette for the six project and export actions. |
| Projects | Portable cassette snapshots with mixer, tape, effects and optional local VST3 recall. Existing working audio stays compatible. |
| Exports | Eight aligned 24-bit stereo FLAC stems and 24-bit stereo master with varispeed and routed effects. |
| Development verification | Linux desktop build, reel movement and STOP, all six menu entries, named project save/reopen, 24-bit FLAC decode checks, and VST3 recall passed. All 27 core tests passed in Linux Debug and Release. |
| Known dependency issue | JUCE 8.0.12 can emit its existing Debug fallback-scanner leak diagnostic for VST3 bundles without module metadata. |
| Windows verification | The user confirmed the 1.0.0 Windows build and ASIO. |
