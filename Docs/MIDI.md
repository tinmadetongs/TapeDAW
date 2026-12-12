# MIDI control

## Any MIDI controller

1. On the main desk, open **MIDI PREFERENCES** and select the controller under **Input**. Choose **Output off** if you only need generic MIDI Learn.
2. Pick a TapeDAW target from the list. Click **Learn**, then press a button or move a control on the controller. Continuous targets learn absolute CC messages. Switches and actions learn notes or CCs. A CC switch triggers when it crosses from below 64 to 64 or higher. Set hardware buttons to momentary operation so every press can trigger an action.
3. Close MIDI Preferences and try the control. To replace a mapping, learn a new message for the target. To remove it, choose **Clear**. A message can control one target and is identified by its type, channel and number.

Available targets include the transport, return to zero, track arm and mute, direct and cycling source modes, trim, pan, every EQ band, active/record/playback fader levels, both send levels, the master, varispeed, FX processor and return selectors, rack knobs and switches, and the cassette and FX views. MIDI uses the same recording locks as the mouse. Discrete FX routing selectors divide a CC's travel into the available choices. Device setup and file chooser decisions remain in the GUI. Devices and bindings are stored locally and apply across projects.

MIDI input is for control-surface commands. To record a synth or sampler, route its audio to a LINE input. The output port carries Launchpad bridge LED feedback when that option is enabled.

## Launchpad X with PerformanceSampler 0.8.0

Start loopMIDI and create two ports named **TapeDAW Controls** and **TapeDAW LEDs**. Keep loopMIDI and both apps running. In PerformanceSampler, select the physical Launchpad X MIDI input and output (its MIDI interface on Windows, usually the second interface) and enable **Launchpad X**. Then use these settings:

| Port | PerformanceSampler | TapeDAW MIDI Preferences |
| --- | --- | --- |
| Physical Launchpad X MIDI | MIDI in and MIDI out | |
| TapeDAW Controls | TapeDAW controls out | Input |
| TapeDAW LEDs | TapeDAW LEDs in | Output |

Enable **Launchpad bridge (channel 16)** in TapeDAW. Keep the two virtual ports separate and avoid routing the LED output back into the controls input. PerformanceSampler already handles the forwarding. A separate fan-out app is unnecessary. The sampler consumes the physical Launchpad's channel 1 internally and forwards only TapeDAW-page presses on channel 16. Only PerformanceSampler writes to the physical Launchpad, using the active page's state. If you also want another controller available while bridged, merge its input into **TapeDAW Controls** upstream and give it a channel other than 16.

**Custom** selects PerformanceSampler. **Capture MIDI** selects TapeDAW. Sampler memory confirmation and cancellation moved to the first and second right-edge buttons respectively. Playback and recording in either app continue across page switches.

### TapeDAW page layout

Each grid column corresponds to one track. The right edge is listed from top to bottom, alongside the grid. The first six top buttons, left to right, are **REC**, **PLAY**, **REW**, **FF**, **STOP**, and **PAUSE**. The active transport lamps are brighter. A rejected transport command briefly lights its button amber and shows the reason on the desk. Press STOP twice to return to zero or use the dedicated right-edge button.

| Grid row from top | Across all eight tracks | Right edge |
| --- | --- | --- |
| 1 | Mute | Return to zero |
| 2 | Arm | Master mute |
| 3 | Source mode cycle | Reset varispeed |
| 4 | Fader 100% | Master 100% |
| 5 | Fader 75% | Master 75% |
| 6 | Fader 50% | Master 50% |
| 7 | Fader 25% | Master 25% |
| 8 | Fader 0% | Master 0% |

Mute and arm light red when active. Source pads use green for **LINE**, blue for **TAP**, and purple for **RMX**. On an armed track the fader controls record level and lights amber. Otherwise it controls playback level and lights blue. Master fader pads light green. The pad increments are fader travel, so they are not equal loudness steps. A track mute silences its monitor/master contribution and FX sends while retaining its fader level, recording path and direct RMX bounce contribution. Master mute silences the stereo mix, including stereo master export. Eight-stem export writes the recorded tracks.

[Novation Launchpad X Programmer's Reference Guide](https://userguides.novationmusic.com/hc/en-gb/articles/24001493769746-About-the-Launchpad-X-programmer-s-reference-guide)
