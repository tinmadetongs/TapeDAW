# PROJECT: Standalone 8-Track Virtual Cassette Tape Recorder

## 1. Development instructions

You are the lead C++ developer for a standalone audio-recording application that I want to build from scratch using JUCE and CMake.

I recently completed another personal music application, a vintage hardware-inspired DJ performance sampler, using an incremental AI-assisted development workflow with automated tests and manual Windows testing. I want to use a similar approach for this project.

This project is being developed using ChatGPT Work.

You are responsible for writing the actual application source code, creating the project structure, configuring CMake, implementing the audio engine, creating tests, maintaining documentation and preparing downloadable project revisions.

I am responsible for downloading your project files, compiling the application on my Windows computer, running automated tests, testing physical audio and MIDI hardware, and reporting the results to you.

I am comfortable performing these steps with clear instructions.

Do not merely provide example code in the conversation, pseudocode, architectural suggestions or a theoretical development plan. Use your available file-creation and code-execution tools to create actual project files.

Deliver complete downloadable ZIP archives containing the current source tree with the correct directory structure.

You do not have direct access to my local Windows computer. Do not claim to have verified Windows compilation, audio-device behavior or physical MIDI functionality unless this has actually been tested.

Perform whatever offline validation and automated testing your own environment genuinely supports.

The purpose of this project is personal music production and enjoyment. I am not currently planning to sell or distribute the application.

The working name is TapeDAW. This is not necessarily its permanent name.

## 2. Project concept

Create a relatively simple standalone audio-recording DAW modeled after an eight-track cassette multitrack recorder.

The primary inspiration is the Tascam 488 MkII, with some workflow inspiration from simpler cassette recorders such as the Fostex X-15.

The application should behave like a virtual piece of physical recording equipment rather than a conventional modern DAW with a cassette effect added to it.

The following limitations are intentional:

- Exactly eight audio tracks.
- Exactly eight primary mixer channels.
- One master stereo mixer output.
- One shared tape transport.
- One shared tape position across all eight tracks.
- Global analog-style varispeed.
- Tape-style recording and track replacement.
- Manual track bouncing.
- Virtual external effects routing.
- No conventional arrangement timeline.
- No piano roll.
- No clip-based editing.
- No unlimited tracks.
- No automatic tempo matching.
- No independent pitch shifting or time stretching.

The user should be able to record instruments, vocals, synthesizers, drum machines and other audio sources, mix recordings using the eight-channel mixer, bounce tracks to free up space, apply effects through virtual auxiliary connections, and export a finished stereo master.

The application should encourage mixing by ear rather than relying heavily on numerical parameters and visual waveform manipulation.

Do not expand the project into a general-purpose modern DAW.

## 3. Attached reference files

I have provided some or all of the following:

- FeaturesExplanationTapeDAW.txt: My original written feature specification.
- Main_Mockup.png: The complete main-page GUI concept.
- Main_Background.png: The main GUI background with movable controls removed.
- Individual PNG assets for the main-page controls.
- A ZIP archive containing the GUI assets.

Inspect the actual supplied files and identify their contents before implementing the GUI.

The written requirements in this prompt include newer decisions made after the original specification was written. If the original TXT file conflicts with this prompt, follow the newer requirements in this prompt.

The main-page mockup establishes the intended appearance, control placement and transport order.

The supplied artwork is intended to be incorporated directly into the application, not merely used as visual inspiration.

Additional artwork for the effects rack, EQ popup and cassette mechanism will be supplied in later development milestones.

Do not require those additional assets to be finished before beginning development.

## 4. Development environment

Use:

- Native Windows x64.
- C++17 or C++20, according to the selected JUCE version's requirements.
- JUCE.
- CMake.
- Microsoft Visual C++.
- Visual Studio Community.
- Git.
- CTest or a similarly lightweight automated C++ testing system.

Build a standalone desktop executable using JUCE's CMake API and juce_add_gui_app.

Do not use Projucer.

Do not make the application itself a VST3 plugin.



Use CMake FetchContent to obtain JUCE from its official repository.

Select and pin a suitable stable JUCE release or exact commit. Do not track an unstable moving development branch.

Avoid unnecessary third-party dependencies.

My local project directory will be:

C:\Development\TapeDAW

I already have a development environment from my previous JUCE application, including Visual Studio, CMake, Git and audio/MIDI drivers.

Support whichever compatible Visual Studio version is installed on my computer.

Provide portable build instructions and avoid hardcoded paths specific to your own execution environment.

Support native Windows WASAPI and ASIO audio devices.

ASIO SDK configuration should be optional and should not prevent an ordinary WASAPI build from succeeding. Document any additional SDK acquisition and licensing requirements.

Do not silently redistribute third-party SDK files that require separate licensing or installation.

## 5. Core architecture

Separate the application into independent, testable systems.

Suggested modules include:

- TapeEngine
- TapeTransport
- TapePosition
- TapeTrack
- TrackStorage
- RecordingEngine
- VarispeedProcessor
- MixerEngine
- MixerChannel
- ChannelEQ
- InputPreamp
- RoutingEngine
- BounceEngine
- EffectsRack
- HallReverb
- BBDDelay
- ChorusFlanger
- TapeSaturation
- TapePlaybackProcessor
- AudioDeviceController
- MidiController
- PluginHost
- ProjectManager
- StemExporter
- MasterExporter
- MainComponent
- ChannelStrip
- TransportPanel
- MeterDisplay
- CassetteDisplay
- EffectsPanel
- ChannelEQPanel
- TapeSettingsPanel
- AudioSettingsPanel
- MidiSettingsPanel
- AssetManager

These names are suggestions. Choose a clear and maintainable structure without overengineering.

Keep audio processing separate from graphical rendering.

Keep project state separate from temporary GUI state.

The audio engine must be the authoritative source of transport position, track recording state, routing, meter levels and other live audio information.

The GUI must display and control the actual engine state rather than maintaining an independent simulation of it.

## 6. Eight-track virtual tape architecture

The application must contain exactly eight virtual tape tracks.

Each tape track corresponds to one primary mixer channel.

For this software implementation, each tape track should support two independent stereo channels.

Although physical cassette multitrack recorders generally use mono tape tracks, stereo virtual tracks are intentional in this application because I want to preserve stereo recording, stereo plugin outputs, stereo effects returns and stereo track bouncing.

Recording mono input into a stereo track should also be supported.

There must be no ability to add a ninth tape track.

Each track should support:

- Recorded stereo audio.
- Independent record arming.
- Independent mixer settings.
- Independent input-source assignment.
- Tape playback.
- Recording new audio over previously recorded portions.
- Participation in track bouncing.
- Project persistence.
- FLAC stem export.

All eight tracks must share the same virtual tape position.

There must not be independent playback cursors for each track.

If the transport moves to a particular position, all eight tracks must play or record the corresponding region of the virtual tape.

Initially, use a fixed internal project audio rate, preferably 48 kHz, with sufficient internal floating-point precision.

Keep the project audio rate independent of the physical audio device rate.

Implement appropriate sample-rate conversion where necessary.

Do not impose cassette-like bit-depth or sample-rate restrictions on the entire DAW. Its vintage audio character will come from the dedicated input, effects and tape processing systems.

## 7. Audio storage and recording model

Unlike my previous sampler, this application must support recordings that are several minutes long or longer.

Do not assume that all eight complete tracks can remain permanently loaded into RAM.

Design an efficient disk-backed audio storage system with appropriate read-ahead buffering and recording write buffers.

The architecture must support:

- Recording into an empty track.
- Recording beginning at an arbitrary tape position.
- Recording over previously recorded portions.
- Preserving existing audio outside the newly recorded interval.
- Simultaneous playback of unarmed tracks during recording.
- Recording multiple armed tracks simultaneously.
- Recording and playback at different global tape speeds.
- Saving and reopening projects without losing audio.
- Exporting long recordings without loading the entire project into RAM.

The intended behavior is tape-style destructive recording.

For example, if a track contains a recording from 00:00 to 03:00, and I rewind to 01:00 and record new material until 01:30, the previously recorded material between 01:00 and 01:30 should be replaced. The rest of the track should remain intact.

The internal implementation may use temporary files, transactional replacement, segments or other safe storage methods. The user-facing behavior should remain equivalent to recording over tape.

Protect previously saved project audio against incomplete writes, disk errors, interrupted recording finalization and unexpected application shutdown.

Do not perform blocking file reads or writes directly inside the real-time audio callback.

Do not silently discard recording data if a disk writer cannot keep up.

Report recording failures clearly.

## 8. Mixer architecture

Implement eight primary mixer channels numbered 1 through 8.

Each channel corresponds directly to its matching virtual tape track and virtual input.

Input 1 corresponds to Channel 1 and Track 1.

Apply the same principle through Input 8, Channel 8 and Track 8.

Each channel has the following controls:

- TRIM.
- LINE/TAP/RMX source-mode selector.
- A dynamically labeled source-mode button.
- ARM.
- FX 1.
- FX 2.
- EQ.
- Volume fader.
- PAN, located inside the EQ popup.

The master section has:

- Stereo summing.
- Master volume fader.
- Stereo master level meter.

There should be eight stereo channel meters and one stereo master meter.

Do not add additional independent mixer channels for effects returns. Effect returns must occupy one or more of the existing eight virtual inputs when connected.

Keep the mixer intuitive and hardware-inspired.

Avoid automatically adding conventional DAW controls such as Solo, Mute, automation lanes, plugin insert slots and channel-strip compressors unless I request them later.

## 9. TRIM and analog-style mixer input behavior

Each channel has a TRIM knob.

TRIM controls the gain of the audio input connected to the corresponding virtual mixer channel.

Implement an appropriate input gain range that allows both quiet signals and already amplified signals to be handled.

The input stage should have reasonable headroom.

Pushing the input stage excessively should produce an analog-inspired overload or clipping characteristic instead of simply relying on harsh uncontrolled floating-point clipping at the final master output.

Use a suitable soft-clipping or nonlinear preamplifier model.

The input gain and preamplifier coloration are separate from tape saturation.

Driving drums, bass or other instruments into saturation should not be limited to overloading the mixer input. The virtual tape itself must contribute its own recording-generation coloration.

Do not put a continuously active tape saturation effect on the master bus.

TRIM should primarily control live input gain. It should not silently alter the gain of existing recorded tape audio during ordinary playback.

Implement parameter smoothing to prevent unwanted abrupt gain changes.

## 10. LINE, TAP and RMX channel modes

Each channel has three mutually exclusive source modes:

- LINE
- TAP
- RMX

TAP is the abbreviated GUI label for TAPE.

The main GUI contains a small horizontal three-position selector above each channel and a larger button below its TRIM knob.

Both controls represent the same channel-mode state.

Clicking the larger button cycles between LINE, TAP and RMX, following their left-to-right arrangement on the selector.

The button's displayed text must change accordingly.

The small selector must move to the corresponding position.

The user must also be able to directly select a mode using the small horizontal selector.

Both controls must remain synchronized.

Do not interpret the large LINE button as a separate input-routing button. Its intended function is cycling the channel's operating mode.

Input-source assignment will be handled separately through audio preferences, routing settings or another suitable popup.

### LINE mode

LINE represents the channel's external live audio input.

This input may be:

- A physical audio-device input.
- An ASIO input.
- A WASAPI input.
- A stereo input pair.
- A mono input.

- The return from a virtual effects processor.
- An unconnected input.



The plugin should behave like an external instrument physically plugged into a hardware cassette recorder.

LINE mode allows monitoring and recording the assigned external signal.

### TAP mode

When the track is not armed, TAP mode monitors and mixes the existing recording from the corresponding virtual tape track.

When a TAP-mode track is armed and selected as a bounce destination, it receives the internal stereo bounce bus instead of its ordinary tape playback signal for the recording operation.

Avoid feedback between the destination's existing recording and its new recording input.

### RMX mode

RMX is the remix or bounce-source mode.

A track in RMX mode contributes its recorded tape playback to the internal stereo remix bus.

Its relevant channel EQ, PAN and playback fader settings must influence its contribution to the bounce.

It must be possible to select several source tracks in RMX mode and record their combined stereo mix onto another track.

The exact internal bus architecture should be efficient and explicitly documented.

The user-facing workflow described here is more important than reproducing the exact electrical circuitry of the physical Tascam machine.

## 11. Track arming and channel fader behavior

Each of the eight tracks has an ARM button.

The GUI contains separate armed and unarmed artwork, or an equivalent dynamic indicator.

Arming a track prepares it for recording. It must not immediately begin recording by itself.

Global recording begins through the transport's REC control.

Only armed tracks should receive new recorded audio.

Unarmed tracks must remain unchanged.

The channel volume faders have two context-dependent functions:

- When the track is not armed, its fader controls the playback or monitored mixer level.
- When the track is armed, its fader controls the recording input level for that track.

The armed recording level must influence the actual recorded audio.

Do not implement this as a purely visual change.

Maintain separate internal recording and playback fader values if necessary so that arming or disarming a track does not destroy its existing mix settings.

The GUI should display the relevant value for the currently active function.

Do not create a second visible volume fader on every channel.

Use an appropriate audio-oriented gain curve.

The minimum fader position must produce silence.

Smooth fader changes.

Prevent accidental destructive recording caused by ambiguous mode or routing states.

If recording is requested with no armed tracks, or with an armed track that has no valid recording source, handle this safely and provide an appropriate indication.

## 12. Stereo track bouncing

Track bouncing is a core feature.

The purpose is to combine multiple existing recordings into a smaller number of tracks, freeing the original tracks for new material.

A typical bounce workflow should be:

1. Record material onto several tracks.
2. Rewind to the appropriate tape position.
3. Set the desired source channels to RMX.
4. Set the destination channel to TAP.
5. Arm the destination track.
6. Adjust source faders, EQ and PAN to obtain the desired mix.
7. Start recording with the global transport.
8. Allow the bounce to occur in real time.
9. Stop recording.
10. Disarm the destination.
11. Return the destination to ordinary tape playback.
12. Verify the bounced recording before reusing the source tracks.

The bounce must preserve stereo information.

Do not force the user to pan tracks hard left or right merely to choose a recording destination.

Do not implement a Fostex-style mono-only mixdown.

For example, Tracks 1, 2, 3 and 4 should be capable of being combined into stereo Track 5, with their intended stereo positions preserved.

Do not automatically delete the source recordings after bouncing.

The user must manually decide when to record over the original tracks.

Every bounce creates a new recording generation and should therefore be eligible for tape recording saturation.

Prevent the bounce destination from feeding its own recording bus.

For the initial implementation, allow one active stereo bounce destination at a time. Simultaneous external LINE recording on other tracks may be supported if it can be implemented safely.

Treat this as an initial conservative implementation choice rather than an essential permanent limitation.

Implement deterministic tests for stereo preservation, source selection, destination replacement, recording timing and feedback prevention.

## 13. Seven-band graphic EQ and panning popup

Each channel has an EQ button opening a reusable popup.

The graphic EQ should be inspired by RadioShack mixers and equalizers from the 1980s and 1990s.

Use exactly seven frequency bands:

- Band 1: 60 Hz.
- Band 2: 150 Hz.
- Band 3: 400 Hz.
- Band 4: 1 kHz.
- Band 5: 2.4 kHz.
- Band 6: 6 kHz.
- Band 7: 15 kHz.

Each band has a gain range of -12 dB to +12 dB.

The intended bandwidth is approximately 1.3 octaves per band.

Do not confuse a bandwidth of 1.3 octaves with a numeric Q factor of 1.3. Calculate an appropriate filter Q or use an equivalent bandwidth-based filter design.

Use seven peaking filters or another appropriate graphic EQ implementation.

Each channel must maintain independent EQ settings.

Stereo channels should preserve their stereo image through EQ processing.

Use stable filter coefficients and smooth parameter changes.

Ensure filters remain valid at supported project and hardware sample rates.

### PAN control

My original specification included a PAN knob directly on every channel strip.

The finalized main GUI does not have sufficient room for another knob, so PAN will instead be included in each channel's EQ popup.

The PAN control ranges from fully left to fully right, with the middle position representing center.

For mono input, implement appropriate mono panning.

For stereo material, use a stereo-preserving balance or panning implementation so the center position does not collapse the stereo image.

PAN must influence both ordinary mixing and stereo track bouncing.

The EQ popup can therefore function as a combined graphic EQ and panning panel for the selected channel.

Only one reusable visual design is required, with different channel settings displayed as appropriate.

I will provide the final popup artwork later.

## 14. Virtual input routing

There are exactly eight virtual mixer inputs.

Each input can independently be assigned to one of the supported source types.

The eight tracks can be routed to a combination of audio inputs and effects returns.

Do not require eight physical hardware inputs to be present.

Implement a flexible routing layer that supports assigning individual mono inputs or stereo input pairs to the virtual channels.

This is important because I currently use ordinary computer audio devices and virtual audio routing, but I may purchase a physical audio interface later.

Audio preferences should support selecting:

- Audio device type.
- ASIO device, when available.
- WASAPI input and output devices.
- Available physical input channels.
- Available output channels.
- Sample rate.
- Buffer size.

Use independent physical input and output device selection where supported by the chosen audio backend.

Persist device preferences between application sessions.

Expose channel input assignment through an appropriate audio preferences or routing interface.

Do not add unnecessary buttons to the main channel strips, since the main GUI artwork is already established.

Document the relationship between channel source mode, assigned physical input, hosted plugin and effects return.

## 15. FX sends and virtual external effects routing

Each channel has two effects knobs labeled FX 1 and FX 2.

Although my original document referred to these as return knobs, their intended operation is that of auxiliary send controls.

Each knob controls how much of that channel's signal is sent to the corresponding virtual effects bus.

There are two shared auxiliary send buses.

There are three built-in external-style effects processors:

- Effect A: Hall reverb.
- Effect B: Mono BBD echo/delay.
- Effect C: Chorus/flanger.

Provide a routing mechanism that allows FX 1 and FX 2 to be assigned to the desired effects processors.

For the initial implementation, each send bus may be assigned to one processor at a time.

The effects processors should behave like separate rackmount effects units connected to a hardware mixer.

Do not implement them as conventional per-channel insert effects.

The processor outputs should normally be fully wet.

To hear or record the effects, the user must virtually connect a processor's output to one of the eight available mixer inputs.

For example:

- Track 1 contains a vocal recording.
- Channel 1 is in TAP mode.
- FX 1 is assigned to Effect A.
- The FX 1 knob sends some of the vocal signal into the hall reverb.
- Effect A's stereo output is assigned to Input 6.
- Channel 6 is set to LINE.
- Channel 6's fader controls the amount of reverb returned to the mix.
- Channel 6 can be armed to record the reverb onto Track 6.

Do not automatically mix every active processor's output into the master.

The requirement to connect an effects return is an intentional part of the hardware-inspired workflow.

Use post-fader sends as the initial routing behavior unless a later design decision calls for pre-fader operation.

Prevent accidental recursive feedback loops, including routing an effect's return channel back into the same processor.

Use a straightforward, explicitly documented signal-routing graph.

Reject invalid routing configurations safely rather than permitting runaway feedback or numerical instability.

## 16. Effect A: Vintage digital hall reverb

Effect A is a hall reverb inspired by digital rackmount reverbs from the 1990s.

Its controls are:

- Time.
- Size.
- Quality.

Time controls the reverb decay.

Size controls the perceived room or hall size.

The Quality control is a continuous parameter that changes the fidelity of the reverb processor.

### Maximum quality

At maximum quality, the reverb should sound like an ordinary clean modern digital hall reverb.

Use a full-rate, high-precision processing path with reasonable high-frequency response.

### Medium quality

At approximately the middle position, the reverb should resemble a moderately capable vintage 16-bit digital processor, such as an Alesis unit from the 1990s.

Introduce:

- Approximately 16-bit internal signal resolution.
- A reduced internal processing rate relative to 44.1 kHz.
- Additional high-frequency roll-off.
- A somewhat darker digital character.

### Minimum quality

At minimum quality, the reverb should evoke a cheaper 1990s multieffects unit such as the Zoom 1202.

Introduce:

- Approximately 12-bit signal resolution.
- A further reduction in effective processing rate.
- More substantial high-frequency roll-off.
- A dark, subtly gritty character.

These are intended sonic characteristics, not a requirement to claim exact circuit-level emulation of any historical processor.

The Quality knob must be continuously adjustable.

Avoid major audible stepping, dropouts, buffer resets or abrupt changes to the reverb tail as Quality is swept.

Choose a practical DSP implementation.

Continuous filtering, appropriately controlled quantization, interpolated parameters and crossfaded processing paths may be used where appropriate.

Do not repeatedly allocate or reconstruct the entire reverb engine inside the audio callback.

The reverb should retain a convincing decay and stereo character even at low fidelity.

## 17. Effect B: Mono BBD-style echo/delay

Effect B is a single-BBD-style analog echo/delay processor.

It must be strictly mono.

If the effect receives stereo audio, perform an intentional and appropriately gain-scaled stereo-to-mono conversion.

Its primary controls are:

- Quality.
- Time.

The delay time must range from approximately 60 milliseconds to 250 milliseconds.

At the shortest setting, the effect should produce a short slapback-style echo.

At the longest setting, it should produce a more distinct delayed repetition.

Quality controls the fidelity of the delay.

As Quality is reduced:

- Apply progressively stronger low-pass filtering.
- Produce the dark sound associated with older bucket-brigade delay circuits.
- Introduce an appropriate form of effective sample-rate degradation toward the lower end of the range.
- Preserve a convincing analog-style character rather than simply producing uncontrolled digital noise.

Sweeping the Time knob while audio is passing through the delay must produce audible pitch modulation.

Increasing or decreasing the delay time should bend the pitch of the signal naturally, in the manner associated with a variable-clock analog delay.

Do not implement delay-time changes exclusively through crossfades between independent fixed-delay buffers if that would eliminate the intended pitch-bending behavior.

Use an interpolated delay line and a smoothly moving read position, or another appropriate implementation.

If feedback is required internally to achieve the intended echo behavior, initially use a conservative fixed feedback amount. An additional user-adjustable feedback control is not currently required.

Prevent unstable feedback and excessive output levels.

## 18. Effect C: Chorus/flanger

Effect C is a combined chorus and flanger processor.

Its default settings should produce a recognizable chorus effect.

Increasing the feedback control should allow the sound to transition toward a flanger effect, particularly when using appropriate short delay settings.

Provide the following controls:

- Width.
- Depth.
- Delay.
- Feedback.

Width defaults to 0%, representing mono operation.

The effect must still produce an audible and convincing chorus when Width is set to zero.

Increasing Width should gradually introduce stereo separation or modulation-phase differences.

Depth controls the intensity of delay modulation.

Delay controls the base delay time.

Feedback controls the recirculated signal and allows more resonant flanger-like behavior.

A fixed or internally determined modulation rate is acceptable initially, because a separate rate knob is not part of my current specification.

Use smoothly modulated fractional delay lines.

Support stereo output when Width is increased.

Prevent unstable feedback.

Do not add unrelated effect algorithms.

## 19. Effects panel GUI

The main-page OPEN FX PANEL button opens a dedicated effects page.

The effects page must eventually contain four visually distinct rackmount-style units, arranged vertically:

1. Effect A: Hall reverb.
2. Effect B: BBD echo/delay.
3. Effect C: Chorus/flanger.
4. Tape emulation controls.

The first three units represent virtual external processors.

The fourth unit is a visual representation of the internal tape machine's sonic characteristics.

The fourth unit is not an external FX processor and must not require auxiliary send or return routing.

Its settings directly configure the tape recording and playback systems.

The appearance of each unit should be inspired by vintage rackmount hardware.

The final graphics and exact control positions will be provided by me in later milestones.

For now, temporary functional JUCE controls are acceptable when implementing these DSP systems.

Do not spend substantial development time designing final artwork that will later be replaced with my own assets.

## 20. Tape recording saturation

Tape saturation must be distinct from input preamplifier clipping.

My intention is that the tape recording medium itself can introduce saturation when audio is recorded onto it.

The actual stored recording must receive the tape recording coloration when a recording take is finalized.

Do not implement tape saturation as a continuously running master-bus effect.

Do not reapply recording saturation every time an already recorded track is played.

A practical implementation may include:

- Level-dependent soft saturation.
- A smooth nonlinear transfer function.
- Frequency-dependent saturation behavior.
- Mild compression of peaks.
- Appropriate harmonic generation.
- Oversampling or another suitable anti-aliasing technique when necessary.

Choose an implementation that sounds reasonably authentic while remaining manageable and maintainable.

Avoid unnecessarily complex physical tape hysteresis simulations unless there is a compelling reason to use them.

The tape saturation response should be particularly useful for drums, bass, vocals and other signals that benefit from tape-style compression and coloration.

The effect of recording input level must influence the resulting saturation.

A bounced recording should receive tape coloration as a new recording generation.

Only the newly recorded or replaced region should receive new tape recording coloration.

Previously recorded audio outside that region must remain unchanged.

Never re-saturate the whole destination track merely because a new section was recorded.

Because saturation is applied when the recording finishes, implement a safe recording-finalization process.

Do not perform expensive whole-recording processing inside the real-time audio callback.

Use an appropriate background processing or streaming finalization architecture.

Avoid exposing partially finalized recordings or allowing conflicting edits during finalization.

For the initial version, provide a sensible saturation-strength parameter in the tape emulation panel, unless there is a better way to preserve the intended recording-level-driven behavior.

## 21. Tape playback emulation

The tape emulation unit must provide at least these four controls:

- Wow.
- Flutter.
- Hiss.
- Frequency Roll-off.

These characteristics apply to audio being reproduced from the virtual tape.

They must not be applied indiscriminately to the final master mix.

Live LINE input should remain unaffected by tape playback processing until it has actually been recorded and subsequently played from tape.



### Wow

Implement relatively slow pitch and timing fluctuations inspired by mechanical tape-speed instability.

### Flutter

Implement faster, subtler pitch and timing fluctuations.

Wow and flutter should primarily represent shared transport-speed instability, rather than eight unrelated random tape motors.

Preserve the timing relationship and stereo image of the tracks.

Do not cause permanent transport drift or lose synchronization between tracks.

Use a shared, bounded playback modulation approach.

### Hiss

Implement appropriate tape-like noise.

Avoid generating uncontrolled noise levels.

Hiss should be present according to the tape playback state and the relevant active tape signal paths.

It must not be applied to ordinary live inputs or continue as an unrelated master effect while the tape transport is stopped.

### Frequency Roll-off

Implement an adjustable reduction of high-frequency response associated with tape playback.

Keep the filter response stable and smooth while parameters are changed.

### General requirements

Provide a tape emulation bypass or neutral control positions that allow relatively clean tape playback.

Do not force strong degradation on every recording.

The user should be able to select subtle coloration or a more degraded cassette sound.

When tracks are bounced, audible tape playback coloration from the source tracks may naturally become part of the new recording, as on a physical machine.

Document precisely which characteristics are permanently recorded and which are generated only during playback.

## 22. Global tape transport

Implement one shared transport controlling the entire virtual cassette.

The final GUI transport order is:

REC, PLAY, REW, FF, STOP, PAUSE.

This order is intentional and supersedes the original order described in my earlier TXT specification.

### REC

Starts recording on all valid armed tracks.

The tape advances while recording.

Unarmed tracks remain available for monitoring their existing recordings.

Provide a clear active recording indication.

REC should be sufficient to initiate recording without requiring an unnecessarily complex button combination.

### PLAY

Starts normal tape playback from the current position.

Armed tracks must not record merely because PLAY was pressed.

### REW

Rewinds the shared virtual tape position.

Use a suitable accelerated rewind speed.

### FF

Fast-forwards the shared virtual tape position.

Use a suitable accelerated forward speed.

### STOP

Stops transport movement.

If recording is active, safely ends and finalizes the current recording.

The current tape position must be retained.

### PAUSE

Temporarily suspends tape movement.

Provide a safe, clearly documented resume behavior.

For recording pause, avoid losing captured material, inserting unintended gaps or incorrectly advancing the tape position.

The initial implementation may restrict unsupported pause combinations until they are safely implemented.

### General transport requirements

The tape must not rewind automatically when stopped.

The tape must not reset its position when switching channel modes.

Prevent negative tape positions.

Provide a meaningful upper tape boundary.

Choose a configurable or suitably generous initial virtual cassette duration rather than imposing an arbitrary short recording limit.

Define the transport state machine explicitly.

Handle rapid transport interactions, recording finalization and audio-device interruption safely.

The virtual cassette animation and digital tape counter must follow the actual transport state.

## 23. Global analog-style varispeed

Provide a single large VARISPEED knob.

The range is -15% to +15% relative to the normal tape speed.

The center position represents normal speed.

The relationship is:

tapeSpeedRatio = 1.0 + varispeedPercent / 100.0

Changing the tape speed must affect both pitch and timing together.

Do not use independent pitch shifting.

Do not use time stretching.

Do not use key locking.

The intended behavior is equivalent to varying the speed of a physical tape motor.

For example, if vocals are recorded at -15% tape speed and later played back at normal speed, they should be approximately 2.81 semitones higher and correspondingly shorter in duration.

Recording at a slower or faster tape speed must affect how incoming audio is stored along the shared virtual tape.

Do not merely attach a recording-speed metadata value to a take and alter its playback rate independently of the other tracks.

All recordings exist in one shared tape-coordinate system.

If I record a new instrument while listening to previously recorded tracks at an altered tape speed, the newly recorded instrument must remain properly synchronized with those existing tracks when played back at another speed.

The recording engine must therefore map incoming real-time audio onto the correct virtual tape-frame positions.

Use appropriate interpolation, resampling and buffering.

The same global tape-speed control must influence all eight tracks, transport movement, recording, playback and cassette animation.

Allow varispeed to be adjusted during playback.

Where practical, support smooth changes during recording as well.

Prevent discontinuities, timing drift and channel desynchronization.

Automated tests must verify synchronization across different recording and playback speeds.

This is a foundational requirement, not a cosmetic feature to be added after the rest of the DAW is finished.

## 24. Audio sources

Tracks record external audio routed to a physical or virtual input, a built-in FX return, or a stereo tape bounce. TapeDAW is a standalone cassette recorder. Version 1.5.0 removes internal plugin hosting and preserves audio previously recorded from hosted sources.

## 25. MIDI setup

MIDI Preferences selects an input and an output and persists generic note and CC bindings for desk and rack controls. MIDI operates the recorder and mixer without a sequencer. The Launchpad X page integrates with PerformanceSampler over separate control and feedback ports on MIDI channel 16. See [MIDI setup](MIDI.md).

## 26. Project saving and loading

The application must be capable of saving a complete cassette recording project.

A saved project must include:

- All eight recorded audio tracks.
- Their correct positions within the shared tape.
- Mixer fader values.
- Recording-level values.
- TRIM settings.
- Channel operating modes.
- Independent EQ settings.
- PAN settings.
- FX 1 and FX 2 send levels.
- Auxiliary bus assignments.
- Effects processor parameters.
- Input and effects-return routing.
- Tape emulation parameters.
- Global varispeed setting.
- Master volume.
- Tape position.
- Track and master mute state.

Choose a maintainable, documented project format.

A project directory containing a structured project manifest and audio files is acceptable and may be preferable to a complex proprietary single-file container.

Use relative audio-file references where practical.

Ensure saved projects remain portable between folders or computers, except for externally installed plugins and other unavoidable device-specific dependencies.

Provide Save Project, Save Project As, Open Project and New Project operations.

Implement appropriate unsaved-change warnings.

Do not discard the user's recordings without confirmation.

Do not automatically resume recording or playback when reopening a project.

Protect the project against incomplete saves.

Provide recovery mechanisms for unfinished recordings or temporary files where practical.

Do not require cloud storage or an online account.

## 27. FLAC stem export

Provide an option to export exactly eight audio stems in FLAC format, one for each virtual tape track.

The purpose is to allow me to transfer my recordings to another DAW for additional processing or mixing if desired.

All eight stems must share the same starting tape position and export duration so that importing them into another DAW preserves synchronization.

The export duration must end at the last recorded audio position across the entire cassette project.

Do not unnecessarily export the full available virtual cassette duration.

If the final recording ends at 04:32, the stems should end at the corresponding export position rather than continuing for many minutes of empty virtual tape.

Determine the endpoint using recorded-region metadata rather than simply searching for the last nonzero audio sample.

An intentionally recorded silent region is still part of a recording.

Any track with no audio after a particular point must be padded with silence as needed to remain aligned with the other stems.

Empty tracks may produce silent FLAC files so the exported set consistently contains eight stems.

For the initial export behavior, export the actual stored stereo tape recordings at their common nominal tape speed, including permanently recorded saturation and bounced material, but excluding temporary mixer faders, playback EQ, PAN, auxiliary effects and non-destructive tape playback emulation.

This default is intended to make the stems suitable for remixing elsewhere.

Document this behavior. It may later be expanded with an optional processed-stem export mode.

Use suitable high-quality lossless FLAC encoding, preferably 24-bit PCM when supported.

Do not normalize each stem independently.

## 28. Stereo master export

Provide an option to export the finished stereo master mix in FLAC format.

This assumes the user has already completed their mixing inside the tape recorder.

The master export should represent the final stereo mix heard through the application.

It should include, as applicable:

- Recorded tape playback.
- Channel EQ.
- PAN.
- Playback fader settings.
- Tape playback emulation.
- Correctly connected effects returns.
- Master volume.
- Current global varispeed.

Use a consistent snapshot of the project's mix settings for the duration of an export.

The master exporter should render recorded project material without requiring external physical live inputs to be actively performing during export.

Do not silently pretend that unrecorded live audio or MIDI performances can be reconstructed.

Warn the user if necessary when live inputs or unrecorded instrument sources cannot be included in an offline export.

Include appropriate effects tails where applicable without adding unnecessarily long silent endings.

Ensure that export does not corrupt the current live transport position or project state.

Prefer an independent offline rendering engine or another safe rendering approach that shares the same DSP implementation as ordinary playback.

Use suitable lossless stereo FLAC encoding.

Avoid arbitrary automatic mastering, normalization, loudness adjustment or additional limiting.

## 29. Cassette compartment and project menu

The main GUI has a large rectangular area reserved for a cassette compartment.

The current mockup intentionally leaves this region black.

The final cassette artwork will be supplied or developed later.

Clicking the cassette compartment will open the project menu.

The project menu should eventually contain:

- New Project or New Cassette.
- Open Project.
- Save Project.
- Save Project As.
- Export Eight FLAC Stems.
- Export Stereo Master Mix.

The compartment should ultimately display a virtual compact cassette installed inside the recorder.

The cassette must visibly respond to the transport.

Do not implement the animation as a simple continuously looping GIF.

Use independent graphical layers for:

- Cassette compartment.
- Cassette shell.
- Left reel hub.
- Right reel hub.
- Changing tape-pack diameters.
- Optional transparent door or reflection overlay.

The two hubs may reuse the same source image.

The reel angular velocities should depend on the current tape position and tape-pack radii.

At a given linear tape speed, angular velocity is inversely proportional to the current radius.

The supply reel should gradually rotate faster as its tape pack empties.

The take-up reel should gradually rotate slower as its tape pack fills.

Both reels must respond to varispeed.

REW and FF must produce appropriate accelerated movement and direction.

STOP and PAUSE must halt the animation.

PLAY and REC must move the tape in the normal playback direction.

Drive the animation from actual engine transport state and tape position.

Do not allow graphical animation calculations to interfere with audio processing.

For early milestones, leave the compartment as the existing black rectangle with a functional project-menu click area when project management is available.

Do not block development because the final cassette artwork does not yet exist.

## 30. Main GUI appearance and artwork integration

The main-page GUI artwork has already been designed by me in Paint.NET.

Its native design resolution is 1440 x 900 pixels, with an 8:5 aspect ratio.

Preserve the overall appearance, positions, proportions, colors and style of my mockup.

The layout includes:

- Three large buttons along the upper-left edge.
- Eight horizontal three-position source selectors.
- Eight vertical mixer channel strips.
- Eight small TRIM knobs.
- Eight dynamically labeled channel-mode buttons.
- Eight ARM buttons.
- Eight FX 1 knobs.
- Eight FX 2 knobs.
- Eight EQ buttons.
- Eight long channel volume faders.
- One master volume fader.
- A large cassette compartment in the upper-right area.
- A dark red and amber meter display.
- A tape counter.
- Working title and version text.
- A large varispeed knob.
- Six transport buttons along the lower-right edge.

The exact artwork is more authoritative than these general position descriptions.

Do not redesign the GUI into an ordinary modern JUCE interface.

Do not replace the supplied artwork with a generic generated mixer skin.

Use the actual PNG assets.

I have isolated approximately eight main GUI files, including:

- Main_Mockup.png.
- Main_Background.png.
- knob_channel.png.
- knob_varispeed.png.
- fader_cap.png.
- source_switch_cap.png.
- button_arm_off.png.
- button_arm_on.png.

Actual filenames may differ.

Inspect the supplied files rather than assuming every filename and image dimension is exactly as described.

Some assets were manually re-extracted from a flattened Paint.NET mockup because portions of the original layered artwork were lost.

The assets may therefore contain minor edge imperfections, baked shadows, small alignment differences or residual background pixels.

Use the actual files as provided.

Perform minor non-destructive asset cleanup only if necessary for correct rendering, and document any modifications.

Preserve the original supplied files separately from any processed versions.

Do not use lossy JPEG compression for the assets.

### Background image

The static main-page artwork should be drawn as the background.

The static background may contain:

- Panel colors.
- Channel-strip backgrounds.
- Printed labels.
- Channel numbers.
- Fader grooves.
- Switch tracks.
- Static button bodies.
- Meter recesses.
- Transport symbols and labels.
- Cassette compartment.

Use live graphical controls over the appropriate positions.

If any movable element remains accidentally baked into the background, detect and address it rather than drawing a second moving copy over it.

### Rotary knobs

Reuse the small channel knob asset for all TRIM, FX 1 and FX 2 controls.

Use the large knob asset for varispeed.

Rotate the pointer around the correct image pivot.

If an asset is visibly elliptical because of perspective or has a directional shadow, take care to avoid unrealistic wobbling or excessive changes in its apparent dimensions.

Use suitable image interpolation.

### Volume faders

Reuse the cream-colored fader cap asset for all eight channel faders and the master fader.

The black grooves are part of the static artwork.

Move each cap along its corresponding groove.

Calculate upper and lower travel limits from the actual mockup.

Avoid allowing the cap to travel visibly outside its intended track.

### Source selectors

Reuse the isolated small source-switch cap.

Move it between the three corresponding LINE, TAP and RMX positions.

Keep the graphical selector synchronized with the dynamically labeled source-mode button.

### Source-mode buttons

The button body can remain part of the background.

However, its displayed label must change.

Remove or conceal any permanently baked LINE label in that area using an appropriate matching button texture, then draw the correct live text.

Avoid overlapping two different labels or introducing an obviously mismatched rectangle.

### ARM buttons

Use the supplied armed and unarmed assets.

The armed indicator must represent the real recording-arm state.

If practical, visually distinguish a track that is armed from a track that is actively recording.

### Transport buttons

The transport button bodies and symbols may remain part of the background.

Use appropriately positioned interactive components and dynamic state indicators.

The REC, PLAY and PAUSE indicator lights must reflect the actual transport state.

Provide subtle pressed-state feedback without unnecessarily replacing the original artwork.

### Main menu buttons

The OPEN FX PANEL, AUDIO PREF and MIDI SETUP graphics may remain permanently on the background.

Place functional interactive components over them.

### Layout and scaling

Treat 1440 x 900 as the logical design coordinate system.

Scale the complete interface proportionally when the window is resized.

Preserve the 8:5 aspect ratio.

Avoid independently stretching control dimensions.

Keep mouse hit areas aligned with the graphical artwork at different window sizes and display scaling settings.

Provide a reasonable minimum window size.

Account for Windows DPI scaling.

Use reusable channel-strip layout data where practical.

However, inspect the actual mockup because manually placed channel elements may have small coordinate differences.

Do not assume mathematically identical spacing if doing so would visibly misalign the live controls with the supplied background.

Centralize layout coordinates and graphical asset definitions so that future artwork revisions can be integrated easily.

## 31. Minimal numerical interface

An important aesthetic and workflow preference is that I do not want the application overloaded with numerical readouts.

I prefer to mix by ear, similarly to using simple physical recording equipment.

Do not add permanent numerical values around every knob.

Do not add conventional dB scales along the channel volume faders.

Do not add numerical dB markings to the level meters.

Do not add large parameter displays, extensive analyzer graphs or other visual distractions.

The knob pointer positions and fader positions are sufficient for ordinary operation.

Technical configuration panels may still display necessary values, such as audio-device sample rate and buffer size.

The EQ popup should use the appropriate frequency labels and may use its required boost/cut markings if included in the final artwork.

Internally, all processing must still use correct gain, frequency, time and other numerical calculations.

The absence of permanent numerical displays is a GUI decision, not a restriction on DSP accuracy.

## 32. Digital meter display and tape counter

The main mockup contains a dark red rectangular meter display with amber stereo level bars.

There are nine meter groups:

- Channel 1.
- Channel 2.
- Channel 3.
- Channel 4.
- Channel 5.
- Channel 6.
- Channel 7.
- Channel 8.
- Master, labeled M.

Each group contains separate left and right level bars.

Render these dynamically.

Do not use fake or randomly generated meter activity.

Meters must reflect the actual audio signals from the mixer and recording engine.

For armed channels, show a useful representation of their recording signal level.

For unarmed channels, show the relevant playback or monitored mixer signal.

The master meter represents the actual stereo master output.

Implement suitable peak detection, decay and optional overload indication.

Keep the visual style consistent with the original amber-on-dark-red artwork.

Do not add numeric dB markings.

The digital tape counter appears below the meters.

Use a time format such as HH:MM:SS.

It must represent the current shared virtual tape position, not elapsed time since the application was opened.

When rewinding or fast-forwarding, the counter must update accordingly.

The counter must respond to the actual global tape-speed behavior.

Do not maintain an independent GUI timer as the authoritative tape position.

## 33. Audio monitoring and signal flow

Clearly document the recording and playback signal paths.

A typical live recording path should be:

Assigned input
→ TRIM and input preamplifier
→ Relevant channel processing
→ Recording-level fader
→ Armed tape track
→ Recording finalization and tape saturation
→ Stored audio.

A typical tape playback path should be:

Stored tape audio
→ Shared tape transport and varispeed
→ Tape playback emulation
→ Channel EQ
→ PAN and playback fader
→ Auxiliary sends and relevant mixer buses
→ Master stereo output.

A bounce path should be:

Selected RMX tape tracks
→ Tape playback processing
→ Relevant channel mixer processing
→ Stereo remix bus
→ Armed TAP destination
→ Recording finalization
→ New stored tape generation.

Establish a clear order of operations so that input EQ, playback EQ, gain and panning are not accidentally applied twice.

If the same visible channel EQ settings can be used during both recording and subsequent playback, document that these are separate signal passes, as on a physical mixer.

Do not create additional accidental processing stages.

Preserve stereo signals.

Prevent digital clipping where practical while retaining the intended analog-style input and tape saturation behavior.

Use appropriate internal headroom.

Do not add an invisible aggressive compressor or limiter to the master mix.

## 34. Real-time engineering requirements

This application must be suitable for real-time music recording and monitoring.

The audio callback must avoid:

- Dynamic memory allocations.
- Blocking mutex waits.
- Disk operations.
- Network operations.
- Console logging.
- GUI operations.
- Plugin scanning.
- Expensive project serialization.
- Unpredictable background-processing waits.

Use preallocated audio buffers.

Use an appropriate thread-ownership model.

Use real-time-safe communication between the audio engine, GUI, storage system and other worker threads.

Use fixed-capacity queues, atomics, snapshots or other suitable mechanisms where appropriate.

Keep sample positions and time calculations sufficiently precise for long recordings.

Handle varying audio block sizes.

Handle device sample-rate changes.

Handle audio-device interruption and restart.

Ensure recording finalization cannot conflict with active audio processing.

Prevent buffer overruns, stale references, data races, invalid filter coefficients, numerical overflow and NaN propagation.

Smooth parameter changes where appropriate.

Avoid unnecessary audio latency.

Do not make meter rendering, cassette animation or other GUI operations dependent on the audio callback doing extra graphical work.

Review the actual implementation for real-time safety rather than simply claiming it is real-time safe.

## 35. Automated tests

Create automated tests throughout development.

The core engine tests should run without requiring physical audio devices, VST3 plugins or MIDI hardware.

Use synthetic audio signals, predictable test patterns and temporary project directories.

At minimum, the eventual tests should cover:

### Tape architecture and recording

- Exactly eight tracks.
- Shared tape-position calculations.
- Transport state transitions.
- Beginning, stopping and resuming transport.
- Rewind and fast-forward boundaries.
- Recording into empty tracks.
- Recording at nonzero tape positions.
- Recording over existing audio.
- Preservation of unaffected regions.
- Recording multiple armed tracks.
- Preservation of unarmed tracks.
- Recording failure handling.
- Long recording position calculations.
- Disk-backed storage.
- Read-ahead and recording-buffer behavior.

### Varispeed

- Normal tape speed.
- Minimum -15% speed.
- Maximum +15% speed.
- Pitch and duration relationships.
- Recording at altered tape speeds.
- Playback at altered tape speeds.
- Synchronization between tracks recorded at different speeds.
- Changes in speed during transport operation.
- Resampling across audio-block boundaries.

### Mixer and routing

- LINE, TAP and RMX mode behavior.
- Input assignment.
- Independent channel parameters.
- Recording-level fader behavior.
- Playback fader behavior.
- Stereo channel preservation.
- PAN and balance behavior.
- Master summing.
- Stereo bouncing.
- Bounce source preservation.
- Invalid routing rejection.
- Effects feedback-loop prevention.

### DSP

- Input gain and saturation.
- Graphic EQ center frequencies.
- EQ gain range.
- EQ filter stability.
- Reverb parameter changes.
- Reverb Quality sweeps.
- Mono BBD delay.
- BBD delay-time boundaries.
- Delay-time-induced pitch modulation.
- Chorus operation at zero stereo width.
- Stereo width changes.
- Feedback stability.
- Tape saturation applied once per recording generation.
- Tape playback processing restricted to tape signals.
- Wow and flutter synchronization.
- Hiss and roll-off behavior.

### Project and export

- Saving and reopening projects.
- Correct restoration of mixer settings.
- Correct audio-file references.
- Preservation of track alignment.
- Eight FLAC stem outputs.
- Correct stem duration.
- Silence padding.
- Stereo master export.
- Handling missing audio files or plugins.
- Recovery from incomplete recording or saving operations where practical.

### GUI and state

- Source-selector synchronization.
- Channel-mode label synchronization.
- Arm-state synchronization.
- Transport indication.
- Fader-state changes when arming.
- Meter data correctness.
- Tape counter correctness.
- Parameter-to-GUI synchronization.
- Asset loading.
- Layout scaling where testable.

Document hardware-dependent tests separately.

Do not claim successful physical audio recording, ASIO testing or MIDI testing unless I have performed the relevant tests or you actually have access to suitable hardware.

## 36. Suggested development milestones

Develop incrementally.

Each milestone should produce a coherent, testable project revision.

Do not attempt to implement the entire DAW in one enormous untested code generation.

### Milestone 1 — Application foundation and main GUI framework

- Create the CMake-based JUCE project.
- Integrate a pinned stable JUCE version.
- Create the application entry point.
- Establish the eight-track architecture.
- Establish the shared tape-position and transport models.
- Establish centralized mixer-channel parameters.
- Create the initial main window.
- Inspect and integrate my supplied PNG assets.
- Reproduce the main-page layout using the supplied background.
- Implement reusable image-based knobs, faders, source selectors and ARM buttons.
- Connect those controls to the initial application state.
- Establish proportional GUI scaling.
- Create initial automated tests.
- Provide working Windows build and test instructions.

The primary purpose of this milestone is to verify the project builds and that the initial architecture and my actual artwork are correctly integrated.

It is acceptable if substantial audio functionality is not yet implemented.

Any controls without completed engine functionality must be clearly documented.

Do not pretend that recording, playback, effects or exports are functional if they are only graphical placeholders.

Do not spend this milestone creating the unfinished cassette artwork or effects panel artwork.

### Milestone 2 — Disk-backed recording and playback

Implement actual stereo recording and playback, disk-backed track storage, recording replacement and shared transport operation.

Provide synthetic tests and a simple live audio recording test.

### Milestone 3 — Global varispeed

Implement the shared tape-coordinate resampling architecture.

Verify that recordings remain synchronized at different tape speeds.

### Milestone 4 — Mixer and audio routing

Implement the eight-channel mixer, input assignment, LINE/TAP/RMX behavior, arming, recording-level and playback-level faders, meters and audio device settings.

Implement optional ASIO support when the required environment is available.

### Milestone 5 — Stereo bouncing

Implement the internal stereo remix bus and the full track-bouncing workflow.

Test actual stereo preservation and recording replacement.

### Milestone 6 — Input preamplifier, EQ and PAN

Implement analog-style input gain behavior and the seven-band graphic EQ.

Implement the channel EQ popup with its PAN control.

Final artwork can be integrated when I provide it.

### Milestone 7 — Tape recording and playback emulation

Implement recording-generation saturation and the four primary tape playback characteristics.

Verify that live inputs and the master bus are not incorrectly subjected to tape processing.

### Milestone 8 — Hall reverb

Implement Effect A, including its continuous Quality control.

### Milestone 9 — BBD delay

Implement Effect B, including mono operation, vintage fidelity control and delay-time pitch bending.

### Milestone 10 — Chorus/flanger

Implement Effect C, including convincing mono chorus behavior and adjustable stereo width.

### Milestone 11 — Virtual effects routing and FX panel

Implement the two auxiliary buses, virtual processor assignments, return routing and the four-unit effects panel.

Integrate my additional graphical assets when available.

### Milestone 12 — Instrument hosting in historical releases

Superseded by the control-surface MIDI update in 1.5.0.

### Milestone 13 — Project persistence

Implement complete project saving, loading, portability, unsaved-change handling and recovery.

Basic storage metadata should already have been designed with this milestone in mind.

### Milestone 14 — FLAC export

Implement eight aligned FLAC stems and stereo master export.

### Milestone 15 — Final cassette mechanism and visual refinement

Implement cassette reel animation, complete the project menu, integrate remaining artwork and polish the GUI.

### Milestone 16 — Stability and complete workflow testing

Test complete multitrack recording sessions, bouncing, effects returns, MIDI control, varispeed, saving and exporting.

Build optimized Release versions.

Investigate real-time performance and reliability.

These milestones are suggestions rather than rigid divisions.

Combine closely related milestones when appropriate, but preserve meaningful testing checkpoints.

## 37. Project files and documentation

Maintain the following files throughout development:

- CMakeLists.txt.
- CMakePresets.json, if appropriate.
- .gitignore.
- README.md.
- AGENTS.md.
- CHANGELOG.md.
- PROJECT_STATUS.md.
- build.ps1.
- test.ps1.
- clean.ps1.

Maintain documentation such as:

- Docs/SPECIFICATION.md.
- Docs/ARCHITECTURE.md.
- Docs/AUDIO_ROUTING.md.
- Docs/SIGNAL_FLOW.md.
- Docs/GUI_ASSETS.md.
- Docs/TESTING.md.
- Docs/PROJECT_FORMAT.md, when applicable.
- Docs/PLUGIN_HOSTING.md, when applicable.

The README must contain precise Windows build instructions.

The PowerShell scripts should simplify configuration, compilation and testing.

Support Debug and Release configurations.

Make the scripts report meaningful exit codes.

Do not report successful builds when compilation has failed.

Provide convenient ways to save compiler and test output to text logs.

The clean script must only remove appropriate generated build files.

It must never delete recordings, saved projects, source code, original artwork or unrelated user files.

PROJECT_STATUS.md must distinguish:

- Features implemented.
- Features incomplete.
- Features verified in your own environment.
- Features verified by me on Windows.
- Hardware-dependent functionality not yet tested.
- Known bugs.
- Important assumptions.
- Architectural decisions.
- The next recommended milestone.

Keep AGENTS.md suitable for transferring the project into Codex or another coding environment in the future.

## 38. File delivery and collaborative development

Deliver complete source-code revisions as downloadable ZIP archives.

Use versioned filenames, for example:

- TapeDAW_v0.1.0.zip.
- TapeDAW_v0.1.1.zip.
- TapeDAW_v0.2.0.zip.

Each archive must preserve the complete current project directory structure.

Do not include unnecessary compiler outputs, downloaded JUCE source trees, CMake caches, Git internals or temporary files.

Do include all required custom graphical assets that I supplied and that are used by the application.

Do not omit unchanged source files merely because they were included in a previous revision.

After each milestone:

1. Provide the complete downloadable source archive.
2. Summarize the actual implementation.
3. Identify important modified files.
4. Explain any new dependencies.
5. Identify any files that must be removed from older revisions.
6. Give exact Windows build commands.
7. Give exact automated test commands.
8. Explain the manual behavior I should verify.
9. State known limitations and unverified functionality.
10. Suggest the next milestone.

When I report an error, investigate the actual cause and provide corrected project files.

Do not require me to manually rewrite C++ unless there is a compelling reason.

If your working environment no longer contains the current project source, ask me to upload the latest ZIP rather than reconstructing working code from memory.

Maintain Git-friendly revisions.

Do not require GitHub or a public repository.

I will maintain local Git checkpoints and external backups.

## 39. Development priorities and scope restrictions

This application is intended to remain a personal virtual eight-track cassette recording machine.

Do not add features merely because they are common in modern DAWs.

Do not add:

- Unlimited tracks.
- Arrangement timelines.
- Clip launchers.
- Piano rolls.
- Conventional MIDI sequencing.
- Tempo maps.
- Beat grids.
- Automatic quantization.
- Time stretching.
- Independent pitch shifting.
- Automatic mastering.
- General plugin insert chains.
- Unlimited auxiliary buses.
- Additional mixer channels.
- Cloud synchronization requirements.
- Online accounts.
- Subscription features.
- Sample marketplaces.
- Unnecessary artificial noise effects outside the specified tape and effects systems.

Preserve the specific hardware-inspired workflow.

When a minor detail is ambiguous, choose a sensible, conservative and reversible implementation, document it and continue.

Only ask me for clarification if the missing information genuinely prevents meaningful development or would require a major irreversible architectural decision.

Do not repeatedly rewrite working systems without a clear technical reason.

Do not remove required functionality merely to resolve compilation errors.

## 40. Begin implementation immediately

Your first response must not consist solely of planning, recommendations, example code or instructions telling me to create files myself.

The requirements are sufficiently established to begin development.

Start by inspecting my attached written specification, GUI mockup and isolated graphical assets.

Identify the actual image dimensions, asset filenames, transparency, component positions and any obvious graphical issues.

Then begin creating the initial JUCE and CMake application.

Implement Milestone 1.

At minimum, create:

- A complete portable CMake project.
- A pinned stable JUCE dependency.
- A functional standalone application entry point.
- The initial eight-track state model.
- A shared tape-position representation.
- The foundational transport state machine.
- Centralized per-channel mixer parameters.
- A functional main window using my actual background artwork.
- Image-based knob and fader controls.
- Working LINE/TAP/RMX state cycling and selector synchronization.
- Working ARM state controls.
- Initial master and varispeed controls.
- Correct proportional layout scaling.
- An appropriate foundation for dynamic metering and the tape counter.
- Automated tests for the implemented state and transport logic.
- Windows build and test scripts.
- Initial project documentation.

If feasible without compromising the architecture, implement additional useful core functionality during the first milestone.

However, do not attempt to complete all DSP, recording, effects and plugin hosting systems before obtaining an initial verified Windows build.

Do not falsely simulate completed audio functionality.

Temporary visual controls must be identified as incomplete if their underlying systems are not yet implemented.

Use your available environment to perform any genuinely supported offline compilation, source validation or automated tests.

If the complete JUCE application cannot be compiled in your environment, still create the actual project files so I can compile them locally.

Create the downloadable archive:

TapeDAW_v0.1.0.zip

Provide the precise instructions I need to extract, build, test and open the first version on Windows.

Explain what I should expect to work in this initial milestone.

Explain what remains incomplete.

The objective is to begin developing a real, functioning eight-track cassette recording application that closely matches my intended hardware-inspired workflow and my original graphical design.

Begin creating the actual application now.