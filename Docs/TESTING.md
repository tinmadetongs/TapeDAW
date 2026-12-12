# Testing

Run both build and test commands from the README. The test script rebuilds both test executables in the selected configuration before running CTest. Versioned executable names keep a new test manifest from running an older binary. The six state tests cover channel parameters, transport transitions, boundaries, the counter, double-STOP timing and bounce route validation. The twenty audio tests cover nonzero punch-ins and reopen, failed publication, simultaneous recording and playback, device-rate conversion, rolling beyond both ring capacities, the end-of-tape boundary, recording standby, input monitoring, per-track stereo and mono routing, stereo bounce isolation and replacement, preamp and EQ response, PAN and channel DSP routing, tape playback modulation, recording generations, synchronized overdubs at different tape speeds and speed ramps across callback boundaries. Headless builds can set `-DTAPEDAW_BUILD_APP=OFF`.

## Windows live checkpoint

1. Choose a working WASAPI input and stereo output in AUDIO PREF. Start with one mono input or a stereo interface pair at 48 kHz if available. Close the dialog.
2. On Track 1, choose LINE, arm, and press REC. Record a few seconds at a conservative level, check its meter, press STOP, then disarm, select TAP, rewind and PLAY. Confirm that mono is centered or that stereo remains separated. Move Track 1 and the master fader during playback.
3. For a punch-in, make a longer Track 1 recording with identifiable beginning, middle and end. Wind to a point in the middle, put Track 1 back in LINE, arm it and record a shorter, distinct signal. STOP, disarm, return it to TAP, and listen from the beginning. The beginning and end should remain, with only the recorded interval replaced.
4. Leave Track 1 in TAP. Arm LINE Tracks 2 and 3 at different record fader levels and record while Track 1 plays. STOP, put Tracks 2 and 3 in TAP and listen to their recordings individually. Check that Track 1 still contains its original take and that the new tracks have the expected relative levels.
5. Close and relaunch TapeDAW. Select TAP on an occupied track and press PLAY from zero. Confirm the committed audio reopens. If a 44.1 kHz device setting is available, try another short stereo take at that rate and check playback.
6. Check that REC reports invalid destinations when no track is armed, or when an armed track is in RMX or an armed TAP track has no RMX source. PAUSE while playing should hold and resume the counter. Test PAUSE → REC → PAUSE before punching in. Both lamps should light in standby, the counter should hold, and the armed channel should remain audible. Pause again mid-take and resume. Only material played while tape was moving should be on the take. Verify that STOP before releasing standby leaves the previous take untouched.
7. Resize the window and verify that the controls still align. Switch modes from both the channel button and the small selector. Verify that each ARM button recalls its two independent fader positions.

Use headphones or interface direct monitoring for the microphone test. Hardware tests have to run on Windows and are independent of the synthetic test suite.

## Varispeed and quick return

1. Start PLAY at center speed and turn VARISPEED toward either end. Listen for pitch and timing changing together. Double-click the knob to return to normal speed.
2. Record a reference track, then overdub on another track while the reference plays at an altered speed. Play both at center and at the opposite speed. Check that the two tracks remain aligned apart from your physical input/output latency.
3. Press STOP once and check that the counter stays where you stopped. From a nonzero position, press STOP twice in quick succession and check for an immediate `00:00:00`. Repeat during a short take and verify afterward that the take was committed.
4. Try changing the knob during record standby. The counter should hold and capture should start at the selected speed when you release PAUSE.

## ASIO checkpoint

Build with `-Asio`, select the installed driver in AUDIO PREF, and repeat the live monitor and standby punch-in checks. Check a few minutes at your usual device buffer size for dropouts. Check that the input and output routing in Voicemeeter avoids feeding the TapeDAW return to its own input.

## Independent input routing on Windows

1. In AUDIO PREF, enable at least two physical input channels. Assign Track 1 to a mono input and Track 2 to a different mono input or stereo pair. If available, use nonadjacent inputs to verify that device channel numbers map correctly.
2. Arm both tracks in LINE and feed different signals. Check that each channel meter follows its assigned signal and that moving one record fader changes only that track's level. Record a short take, then disarm, switch both to TAP and check the recordings individually. Confirm mono plays on both sides and stereo preserves left and right.
3. Disable a channel needed by one armed track, or choose Disconnected for its left input. Close Audio Preferences and press REC. All armed destinations should remain untouched, and the message should identify the affected track.
4. Restore the route, close and reopen TapeDAW, and confirm the device configuration and assignments were restored.

## Stereo bouncing on Windows

1. Record distinct left and right material onto Track 1, and different audio onto Track 2. Put audio on Track 3 before and after the section you intend to replace.
2. Set Tracks 1 and 2 to RMX and leave them disarmed. Set Track 3 to TAP and arm it. Wind to the target section, adjust the source faders, press REC, and stop before the end of Track 3. The Track 3 meter should follow the bounced signal.
3. Disarm Track 3 and move Tracks 1 and 2 to LINE. Wind back and listen to Track 3. Check stereo separation, the source fader balance and the material before and after the bounce. Switch Tracks 1 and 2 to TAP and confirm their originals are intact.
4. Check that REC is rejected with both Tracks 3 and 4 armed in TAP, with an armed RMX source, or with no RMX source selected.
5. Repeat a short bounce with PAUSE latched before REC. Confirm the tape remains stationary until you release PAUSE. Optionally record a separate LINE input during the bounce and verify that its audio stays on its own track.

## TRIM, EQ, PAN and version on Windows

1. Launch the Debug executable and confirm **V1.0.0** below the TapeDAW logo.
2. Arm a LINE track and turn TRIM up from center with a quiet input. Confirm the track meter responds and listen for a rounded overload with a stronger input. Record a short take. In TAP, turning TRIM should leave its playback level alone.
3. Open EQ on two different tracks and confirm each recalls its own settings. Boost a band and move PAN on one source. Listen for no other channel changing, and double-click each slider to center it.
4. On a mono LINE route, check that PAN moves the signal from side to side. On a stereo TAP track, check that centered PAN preserves the two sides and that hard left or right removes the opposite side.
5. Bounce an RMX track with obvious source EQ and PAN onto an armed TAP track. Center the destination settings for verification, then listen to the bounce by itself.

## Tape emulation on Windows

1. Play a sustained chord in TAP. Open FX PANEL and bring up Wow Depth, then Flutter Depth. On two previously aligned tracks the pitch movement should stay synchronized. Neutral settings should return to clean playback.
2. Raise Hiss Lvl and Frq Roll-off. Listen for noise only through the active tape channels and for a darker tape signal. PAUSE or STOP should silence tape hiss. An armed LINE input should remain clear of the tape effects.
3. With playback controls at zero, record similar material twice on different sections using minimum and maximum Sat Drive. Play both in TAP with the same fader setting. Listen for rounded peaks in the second take. Turn Sat Drive down during playback and check that its recorded coloration remains.
4. Bounce an RMX source with obvious Roll-off and some Hiss. Set both depths, Hiss Lvl and Frq Roll-off to zero and audition the bounce alone. The destination should contain the source coloration, and the original source should still play clean at neutral settings.

## FX rack artwork on Windows

1. Click OPEN FX PANEL and compare the four units with the supplied mockup. Resize the main window and check that knob pivots and buttons remain aligned.
2. Drag the three Hall knobs and watch the LCD values. Toggle the two BYPASS buttons and Delay power. Leave via TAPE MAIN and reopen the rack to confirm their positions and states remain.
3. While playing a TAP source, open the rack, adjust a tape knob and return to the recorder. Confirm playback continued. Repeat during a disposable LINE take and confirm the counter and recorded audio continue through both page changes.

## Hall Reverb on Windows

1. Send a TAP track to Hall using FX 1. Choose a spare Hall return in the rack and set its strip to LINE. Toggle Hall bypass and check that the wet return follows it.
2. Play short percussive hits. Sweep Quality from minimum to maximum while the reverb rings. Compare the darker, grainier low end of the knob with the clean setting and check that Time and Size change the tail.
3. Press STOP while the hall rings and switch pages. Check that the tail continues. Turn up the FX 1 knob on the return track and verify that it does not feed the hall.
4. Arm the return track during a separate test take and confirm it records stereo wet audio. The return selector is locked during recording.

## Analog Delay on Windows

1. Turn on Analog Delay and select Analog Delay for FX 2 and pick a spare LINE input as its return. Raise FX 2 on a TAP source and listen to the return with the source stopped after a transient.
2. Compare 60 ms and 250 ms. Move Time while an echo is sounding to hear pitch bend. Turn down Quality to hear the highs darken. Turn off power and verify the wet return fades.
3. Route Hall to a different input, play both returns together and verify that a return assigned to one effect cannot also be assigned to the other. Arm the Delay return and check that the printed left and right echo signals match with neutral channel processing.

## Chorus/Flanger on Windows

1. Choose Chorus / Flanger under FX 2 processor, select a spare LINE return and turn Chorus bypass off. Send a sustained source through FX 2.
2. Listen at Width zero and increase Depth to confirm there is movement in mono. Increase Width and listen for stereo separation with the return PAN centered.
3. Blend the wet return with the dry source. Move Delay toward 5 ms and increase Feedback to hear the flanger sweep. Check that Bypass fades the wet return.
4. Keep a Hall return on another track. Switch FX 2 to Analog Delay and back between takes, then arm the Chorus return and record it. Verify the existing Hall routing and the printed stereo chorus.

For the wet-level check, leave the Chorus return TRIM at its center detent and compare the return meter and audible blend with v0.11.0 at matching send and fader positions.

## Assignable FX routing on Windows

1. Assign FX 1 to Chorus and FX 2 to Hall. Connect each effect to a different spare LINE strip. Raise the sends one at a time and check that the assigned return meter responds.
2. Assign both sends to Delay and route Delay to a third LINE strip. The two sends should add on the Delay return. Set one send bus to Off and confirm it no longer feeds the effect.
3. Reassign a send away from Hall while its return is still ringing. Listen for the tail on the Hall return. Check that a LINE input already assigned to one processor is unavailable in the other return menus.
4. Arm and record one return. Verify the routing selectors remain locked during the take, and that neither send knob on an assigned return can feed the rack.

## MIDI and Launchpad X on Windows

1. Learn REC and STOP from hardware buttons and a track fader and pan from absolute CCs. Close the dialog, try the controls, reopen the app, and verify the mappings are retained. Verify identical messages on a different MIDI channel do not trigger them.
2. Follow [MIDI setup](MIDI.md) with PerformanceSampler 0.8.0. While the sampler plays, select **Capture MIDI** and test all six transport controls. Test the three source states, arm, mute, and fader steps on each track. Check the hardware LEDs after a mouse edit. Record a short pass while a strip is muted and verify the audio returns on TAP when unmuted.
3. While TapeDAW runs, select **Custom** and play a sampler bank. Check that the same pad positions do not change the other app. Try a sampler memory change with audio recorded and confirm that the right-edge shortcuts work.
4. Disconnect and reconnect the Launchpad. Verify selection returns to the sampler and both pages display current state when selected. Disconnect each virtual port in turn and check recovery after restarting the routing utility. Open a 1.0.0 project with instrument assignments and verify its recorded tracks still play.

## Cassette and project checks

1. Watch both reels through PLAY, REC, PAUSE, STOP, REW and FF. At a later tape position, verify that the supply pack shrinks and the take-up pack grows.
2. Save a project with a punch-in, different settings across tracks, a nonzero position and an FX return. Create a New Cassette, then open the saved manifest. Confirm audio, mix and position return while the transport stays stopped and the tracks reopen disarmed.
3. Compare aligned stems and the master FLAC from the same project. Use a stereo source with a quiet or silent recorded end, and check empty stems are zero-padded to the same length. Enable varispeed and FX to verify that only the master reflects playback processing.
4. Build Release with `-Asio`, choose your ASIO device in Audio Preferences, and check playback and a short recording through that backend.
