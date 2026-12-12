# Changelog

## 1.5.0

- Replaced VST3 hosting with MIDI Preferences, saved input and output selection, and generic MIDI Learn for the desk and FX rack.
- Added track and master mutes, a Launchpad X control surface with PerformanceSampler 0.8.0, and state feedback for both GUI and MIDI changes.
- Kept older cassette audio compatible and migrated legacy instrument tracks to TAP when opening projects.

## 1.0.0

- Added a drawn cassette and independently animated reels following the tape frame and transport.
- Added cassette project creation, save, open and Save As, including mixer and optional VST3 recall.
- Added aligned eight-stem FLAC and offline stereo master FLAC exports.

## 0.13.0

- Added VST3 instrument hosting for the eight LINE inputs with bundle selection, a modeless keyboard, instrument editors and recording to tape.
- Added the GNU AGPLv3 license for TapeDAW.

## 0.12.0

- Made FX 1 and FX 2 independently assignable to Hall, Delay, Chorus/Flanger or Off.
- Added a distinct, recordable LINE return for each effect. Sends can sum into a common effect and routed tails continue after reassignment.

## 0.11.1

- Raised the Chorus/Flanger wet output by about 5 dB after the feedback loop.

## 0.11.0

- Added stereo Chorus/Flanger with Width, Depth, Delay, Feedback and Bypass.
- Added an FX 2 processor selector for Delay or Chorus with one recordable LINE return.
- Added offline checks for mono modulation, stereo spread, bounded feedback and stereo return capture.

## 0.10.1

- Softened Hall and Analog Delay at low Quality settings. Hall retains finer resolution in quiet tails, and both units smooth the lower-rate sample steps.
- Added coverage for quiet Hall tails at minimum Quality.

## 0.10.0

- Added mono BBD-style delay with 60–250 ms time, continuous pitch bends, Quality, and power.
- Connected post-fader FX 2 to the delay and added a recordable LINE return alongside Hall.
- Added offline checks for echo timing, pitch sweeps, darkening, mono conversion and capture.

## 0.9.0

- Added stereo Hall Reverb with adjustable decay, size and smoothly variable digital fidelity.
- Routed post-fader FX 1 to Hall with an explicit, recordable stereo LINE return and return-to-send feedback prevention.
- Added offline coverage for stereo tails, Quality sweeps, explicit routing and tape capture.

## 0.8.0

- Integrated the supplied proportional FX rack and TAPE MAIN navigation.
- Added interactive Hall, Delay and Chorus parameters, bypass and power controls, and a live Hall LCD.
- Connected the nine Tape Maintenance knobs, exposing the existing rate and tone values with centered v0.7.0 defaults.

## 0.7.0

- Added nondestructive tape wow, flutter, stereo hiss and high-frequency roll-off to TAP and RMX.
- Added worker-side recording saturation for new LINE takes and stereo bounces.
- Added a temporary Tape Emulation popup under FX PANEL, with neutral defaults.

## 0.6.0

- Added smoothed LINE trim with soft overload, seven-band stereo EQ and per-track PAN.
- Connected the EQ popup to LINE recording, TAP/RMX playback and stereo bounce source processing.
- Replaced the baked GUI version label with text driven by the CMake project version.

## 0.5.0

- Added a stereo remix bus from RMX source tracks to one armed TAP destination.
- Added simultaneous LINE recording during a bounce, with separate input validation.
- Added routing and audio tests for invalid destinations, stereo preservation, faders, standby, varispeed alignment and overwriting only the destination interval.

## 0.4.0

- Added independent device input assignments for all eight LINE tracks, including mono duplication, stereo channel selection and disconnected routes.
- Added a Track Inputs tab to Audio Preferences and saved device settings and track assignments between launches.
- Reject REC if an armed track has an unavailable source. Abort an active take safely if a required input disappears.
- Added a synthetic multitrack routing test for stereo and mono capture, resampling, meters and monitoring.

## 0.3.0 test runner fix

- Rebuild the requested Debug or Release test executables before running CTest.
- Use versioned test executable names and report unknown suite names explicitly.

## 0.3.0

- Added quick return to zero with two consecutive STOP presses.
- Added global varispeed for playback and recording, including smooth changes during a take.
- Added tests for return-to-zero timing, stereo overdub alignment and speed sweeps.

## 0.2.1

- Added PAUSE + REC standby and pause/resume within a take.
- Added armed LINE input monitoring and meters in idle, standby, and active transport.
- Added an opt-in Windows ASIO build alongside WASAPI.

## 0.2.0

- Added WASAPI device selection and disk-backed stereo recording and playback.
- Added staged takes, punch-in replacement, and automatic reopen of the working cassette.
- Connected REC, channel and master meters, and the tape counter to audio processing.
- Added synthetic tests for recording, playback, persistence, resampling and interrupted writes.

## 0.1.0

- Added the CMake standalone project with JUCE 8.0.12 and a separate core test target.
- Added the eight-track session, shared transport, tape counter and varispeed state.
- Integrated the original desk artwork, interactive controls and proportional layout.
- Added Windows build, test and clean scripts and documented the first manual checkpoint.
