# Signal flow

- LINE monitoring and recording start with the assigned input at the device rate. The input goes through TRIM, the soft-clipping preamp, seven-band EQ and PAN. The record fader sets the monitored and recorded levels. Capture resamples onto the shared tape grid and queues frames for the disk worker.
- TAP and RMX audio pass through shared wow and flutter, per-track high-frequency roll-off and stereo hiss, then stereo EQ and balance on the 48 kHz tape grid. Playback interpolates those frames for the device at the selected varispeed. Channel playback faders set their contributions to the stereo master.
- A bounce sums the same processed RMX frames after the source faders and records the result through the armed TAP fader. Source playback coloration can become part of the bounce. The TAP destination's EQ and PAN operate on subsequent playback of the bounce.
- LINE recording and tape playback are separate signal passes. EQ and PAN printed during LINE recording can therefore accumulate with the channel's settings on playback.
- PAN uses equal-power positioning for live mono routes, normalized to keep the center at unity per side. Stereo routes and stored stereo tracks use balance. Both sides pass at unity at center.
- On capture, the worker applies the saturation setting selected when REC was pressed to the staged LINE and bounce frames, once. Publication atomically replaces only the recorded region. Playback and live monitoring have no recording saturation stage.
- The master fader acts on the stereo sum. The device boundary limits delivered samples to the normalized range. Capture stays within the existing tape-file sample bounds, which allow headroom above device output range.
- Channel and master peak meters follow the captured or mixed signal. Auxiliary sends are planned for later milestones.

- FX 1 and FX 2 tap each audible channel after its fader. Each bus feeds its selected processor, and buses targeting the same effect sum. Each processor has an independent wet LINE return for monitoring and recording. Assigned return strips are excluded from both sends.

