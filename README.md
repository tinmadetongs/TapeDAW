# TapeDAW 1.5.0

TapeDAW is a Windows x64 virtual eight-track cassette recorder. Record in stereo, overdub in real time, bounce tracks, and mix through a cassette-style desk with varispeed, tape coloration, and a three-unit effects rack.

[Download the Windows x64 release](https://github.com/tinmadetongs/tapedaw/releases)

## What changed in 1.5.0

- **MIDI Preferences** adds device selection and saved MIDI Learn for transport, mixer, EQ, varispeed, and FX rack controls.
- Track and master **MUTE** buttons control the audible mix while preserving fader settings and recorded audio.
- VST3 hosting was removed. Route audio from an external instrument or app to a LINE input.

## Launch on Windows

1. Extract the entire ZIP to a folder and run TapeDAW.exe.
2. Open AUDIO PREF > Device. Choose Windows Audio (WASAPI) for standard Windows audio, or ASIO if the build offers it and you have a compatible driver installed. Select the playback device and enable the inputs you want to record.
3. In Track Inputs, choose the source for each track you plan to use. For mono, select the source under Left input and set Right input to Mono (duplicate left). For stereo, select the actual left and right channels of your source. Channel names vary by device or driver.
4. Close Audio Preferences before recording. If the app reports a missing MSVC runtime, install Microsoft's x64 Visual C++ Redistributable from https://aka.ms/vc14/vc_redist.x64.exe.

## Record your first song

1. Start a cassette. With the transport stopped, click the cassette in the upper right and choose New Cassette. Choose Save Project As to give the song a name.
2. Record a foundation. Set Track 1 to LINE, press ARM, and play your source to check the meter. Adjust TRIM, the armed track fader, and the master to a comfortable level. Press REC to roll, perform the part, then press STOP. Disarm Track 1 and switch it to TAP.
3. Overdub a second part. Double-press STOP to return to 00:00:00. Leave Track 1 in TAP so you can hear it. Set Track 2 to LINE, arm it, and press REC. Perform along with Track 1, then STOP, disarm Track 2, and switch it to TAP. Repeat for other parts.
4. Mix. Rewind and press PLAY. Balance the track and master faders. Use each track's EQ popup for seven-band EQ and PAN. To add reverb, open FX PANEL, assign FX 1 to Hall Reverb, select a spare LINE track as its return, and turn off Hall BYPASS. Raise FX 1 on a source track and use the return fader to blend in the wet sound.
5. Save and export. Press STOP, click the cassette, and choose Save Project. Choose Export Stereo Master Mix for a 24-bit FLAC of the tape mix, or Export Eight FLAC Stems for eight aligned stereo tracks at nominal tape speed. Print any live audio to tape before exporting the master.


Projects are .tapedaw folders. Keep Project.xml and the Audio folder together when moving or backing up a project.

## Build and run on Windows x64

1. Extract the ZIP so that `C:\Development\TapeDAW\CMakeLists.txt` exists. If you are updating from an older release ZIP, extract into a fresh folder so you build the 1.5.0 source tree.
2. Use Visual Studio Community with **Desktop development with C++**, MSVC x64 and a Windows SDK. Put CMake 3.22 or newer and Git on PATH. Use a CMake version that supports your installed Visual Studio generator.
3. Open Developer PowerShell for Visual Studio and run the following. The first configuration fetches JUCE 8.0.12 from its official Git repository at the pinned commit.

```powershell
Set-Location C:\Development\TapeDAW
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Configuration Debug -LogPath build-debug.log
powershell -NoProfile -ExecutionPolicy Bypass -File .\test.ps1 -Configuration Debug -LogPath test-debug.log
& '.\build\TapeDAW_artefacts\Debug\TapeDAW.exe'
```

Pass `-Generator 'Visual Studio 17 2022'` to the build script on the first configuration if you need to select VS 2022 explicitly. For Release, use `-Configuration Release` with both scripts and run the executable under `build\TapeDAW_artefacts\Release`. The clean script invokes the generated clean target and leaves the working cassette outside the build folder.

## Record and play

1. Open **AUDIO PREF → Device**, select a WASAPI input and stereo output, and enable the physical inputs you want to use. In **Track Inputs**, choose each track’s left and right inputs. For mono choose a left input and **Mono (duplicate left)** on the right. Close the preferences window.
2. Leave Track 1 in **LINE**, arm it, and press **REC**. Play or speak into the selected input. The red REC lamp, Track 1 meter and tape counter should respond.
3. Press **STOP**, disarm Track 1, switch it to **TAP**, and rewind. Press **PLAY** to hear the take.

Armed LINE tracks monitor their selected input through their record faders and the master, including while stopped, paused or recording. Each LINE track uses its own assignment. The initial Auto assignment uses the first two enabled inputs, or duplicates the first if only one is enabled. The device and input assignments reopen with TapeDAW. TAP and RMX play their tape tracks through the same master.

For a standby punch-in, position the tape, arm the destination in LINE, press **PAUSE**, then **REC**. Both lights come on, monitoring stays live, and tape stays at the selected position. Press **PAUSE** again to start capturing on the next device block. You can pause an active take and resume it at the same tape position. Press STOP to finish or cancel standby. During recording and standby the ARM and source settings are locked.

## Transport and varispeed

Press STOP once to hold the position and finish an active take. Press STOP twice within about half a second to jump straight to `00:00:00`. The REW and FF buttons still wind at their usual rate.

VARISPEED adjusts tape speed from −15% to +15%. Double-click the knob for normal speed. Turning it during playback or recording glides to the new speed. Pitch and duration change together, and all tracks stay on one tape position. For example, record at −15%, then return to normal speed and play the take back for a shorter, higher-pitched result. Armed LINE monitoring continues at the device rate.

## Shape a channel

**TRIM** works on LINE input. Its center is unity, with a range of −18 dB to +24 dB. Strong signals round off as the preamp overloads.

Click a channel’s **EQ** button to open its seven-band EQ and PAN controls. Double-click a band or PAN to return it to center. LINE monitoring and recording use the channel EQ and PAN. TAP and RMX apply them during playback, so an EQ setting printed to tape can be heard a second time if it stays active on playback. The TAP destination of a bounce records the RMX mix through its record fader.

## Bounce tracks in stereo

1. Set the recordings you want to combine to **RMX** and leave those tracks disarmed. Set the destination to **TAP** and arm it.
2. Wind to the start of the section. Set the balance between tracks with the RMX source faders. Set the overall bounce level with the destination's armed fader.
3. Press **REC** and let the section run. Press **STOP** at the end. An armed LINE track can record a separate input during the same pass.
4. Disarm the TAP destination. Switch the source tracks to LINE and leave them disarmed to hear the bounced track by itself. Wind back and press **PLAY**.

The bounce replaces the destination only where tape ran during REC. RMX tracks also feed the master so you can hear the sources while bouncing. The master fader controls what you hear, and the armed TAP fader controls what gets recorded. The source EQ and PAN settings also affect the bounce.

## FX Rack

**OPEN FX PANEL** opens the full-size rack. **TAPE MAIN** returns to the recorder. The transport and audio engine continue running between pages. Drag a knob vertically and double-click it to recall its initial setting.

### Send and return setup

1. At the bottom of the rack, assign **FX 1 processor** and **FX 2 processor** to Hall Reverb, Analog Delay, Chorus / Flanger, or Off. They start on Hall and Delay respectively. Both sends can feed the same processor, in which case their signals add.
2. Assign each effect you want to hear to a separate **LINE** input using its return selector. The effect takes the place of that track’s physical input until disconnected. Switch the effect on or out of bypass.
3. Raise the matching send knob on the source strip and bring up the return fader. Leave the return disarmed to listen or arm it to print the wet signal.

Existing tails ring out on their own returns if you reassign a send. Assigned return strips are excluded from both sends to prevent feedback loops. Processor and return assignments lock during recording.

### Rack processors

- **Hall Reverb** is stereo. Time controls decay, Size changes echo spacing, and Quality changes digital fidelity.
- **Analog Delay** averages the send to mono and duplicates the wet signal onto the stereo return. Time sweeps from 60 to 250 ms and bends the pitch of live echoes. Lower Quality gives darker repeats.
- **Chorus / Flanger** starts in mono. Raise Depth for movement and Width for stereo spread. For flanging, shorten Delay toward 5 ms, raise Feedback, and blend the wet return with the dry source.

### Tape Maintenance

- **Wow** and **Flutter** each have Rate and Depth. Depth starts at zero. Rate starts at the v0.7.0 speed. Playback motion is shared across the tracks and leaves capture timing intact.
- **Sat Drive** and **Sat Tone** set saturation strength and its frequency weighting for the next LINE take or bounce. The current take keeps the settings it had when you pressed REC.
- **Hiss Lvl**, **Hiss Tone** and **Frq Roll-off** shape TAP and RMX playback. LINE monitoring stays clear of tape effects. Playback coloration can be printed into a bounce.

For clean playback, turn both Depth controls, Hiss Lvl and Frq Roll-off to zero. The tape settings are held for the current session.

## MIDI control

Open **MIDI PREFERENCES**, select an input, then choose a control and click **Learn**. Use absolute CCs for faders and knobs, or notes and momentary CCs for buttons and switches. Bindings are remembered across sessions. With PerformanceSampler 0.8.0 and two virtual MIDI ports, a Launchpad X can switch between the sampler and TapeDAW with **Custom** and **Capture MIDI**.

### Share a Launchpad X with PerformanceSampler

Use **PerformanceSampler 0.8.0** to switch between its sampler page (**Custom**) and TapeDAW (**Capture MIDI**). PerformanceSampler opens the physical Launchpad MIDI input and output. Create two loopMIDI ports and select these endpoints.

| Virtual port | PerformanceSampler | TapeDAW MIDI Preferences |
| --- | --- | --- |
| TapeDAW Controls | TapeDAW controls out | Input |
| TapeDAW LEDs | TapeDAW LEDs in | Output |

Enable **Launchpad X** in PerformanceSampler and **Launchpad bridge (channel 16)** in TapeDAW. The TapeDAW page exposes all six transport controls, eight mutes, eight arms, and the **LINE → TAP → RMX** source cycle. The lower grid controls track faders, and the right edge handles master level, master mute, return to zero, and varispeed reset. LEDs follow the active page. Sampler memory confirm and cancel are now the top two right-edge buttons.

See the [MIDI setup guide](Docs/MIDI.md) for port assignments, the full Launchpad layout and LED meanings.

## Optional ASIO build

In Developer PowerShell, use the same build folder and run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Configuration Release -Asio -LogPath build-asio.log
powershell -NoProfile -ExecutionPolicy Bypass -File .\test.ps1 -Configuration Release -LogPath test-asio.log
& '.\build\TapeDAW_artefacts\Release\TapeDAW.exe'
```

Open **AUDIO PREF**, choose **ASIO** as the device type, and select your installed driver. You can use Voicemeeter's installed ASIO driver and choose the channel pair that matches your routing. Keep the TapeDAW return off the Voicemeeter bus feeding TapeDAW so the live monitor doesn't feed itself. Confirm clean audio at the driver buffer size you intend to use. A build with `-Asio` uses JUCE 8.0.12's bundled ASIO headers and retains WASAPI. Review the bundled ASIO license if you distribute the resulting executable. Installing an ASIO device driver is separate from compiling the app. A later build without `-Asio` disables the backend.

Tape storage still runs at 48 kHz and reopens existing working cassettes. Tape and device-rate conversion use linear interpolation. 

## Cassette and projects

Click the cassette in the upper-right compartment while stopped. The reels follow the shared transport, including winding and varispeed.

| Menu item | Operation |
| --- | --- |
| New Cassette | Start with an empty working cassette. The old working audio remains on disk. |
| Open Project | Select `Project.xml` inside a saved `.tapedaw` folder. |
| Save Project | Update the open project, or name it on the first save. |
| Save Project As | Create a separate `.tapedaw` folder, including its audio. |
| Export Eight FLAC Stems | Write eight aligned, stereo, 24-bit FLAC files at nominal tape speed into a new folder. |
| Export Stereo Master Mix | Render the TAP/RMX mix, mixer, tape playback processing, routed effects, master level and varispeed to stereo 24-bit FLAC. |

The master export uses recorded material. Record live inputs to tape first if you want them in the mix. Stems end at the last recorded frame, including intentional silence. Integer FLAC clips samples outside full scale. Export runs independently of the live tape position. The master retains audible effects tails up to six seconds.

The original Windows working cassette at `%LOCALAPPDATA%\TapeDAW\WorkingCassette` is compatible. New and opened cassettes get separate working folders under `%LOCALAPPDATA%\TapeDAW\Cassettes`. Keep `Project.xml` and the `Audio` folder together when moving or sharing a project. Projects from older releases retain recorded audio. TapeDAW skips legacy instrument assignments and sets affected LINE tracks to TAP on open. See [project format](Docs/PROJECT_FORMAT.md) and [verification steps](Docs/TESTING.md).

## License and credits

TapeDAW source and artwork are available under the GNU Affero General Public License, version 3. See [LICENSE](LICENSE). JUCE and other third-party components remain subject to their own license terms.

Jack Minor designed and tested TapeDAW and created most of its GUI artwork. OpenAI Codex implemented the code and assisted with parts of the interface.
[README.md](https://github.com/user-attachments/files/36257116/README.md)
