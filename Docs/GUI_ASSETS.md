# GUI artwork

Coordinates refer to the 1440 × 900 native desk. `Main_Mockup.webp` and `Main_Background.webp` are the original opaque references. Both are retained with the original isolated artwork in Assets. Runtime images are embedded using JUCE BinaryData.

| Asset | Dimensions | Treatment |
| --- | --- | --- |
| Main_Background.webp | 1440 × 900 | Decoded to MainPanel.png. Replaced the baked master cap region with a matching section of the underlying straight groove and panel. The app covers the original version label and draws the current CMake project version under the logo. |
| Main_Mockup.webp | 1440 × 900 | Placement reference. |
| fader_cap.png | 61 × 98 | Opaque source. FaderCap.png masks the residual rectangular background around the cap, with some original edge shading retained. |
| knob_channel.png | 43 × 37 | RGBA. ChannelKnob.png fills the original pointer pixels so a live pointer can rotate while the elliptical body remains stationary. |
| knob_varispeed.png | 180 × 179 | RGBA. SpeedKnob.png uses the same pointer treatment. |
| source_switch_cap.png | 11 × 21 | RGBA. Used directly. |
| button_arm_off.png | 50 × 27 | Opaque RGB. Used directly. |
| button_arm_on.png | 50 × 27 | Opaque indexed PNG. Used directly. |

The main desk defines the individual strip coordinates. Source selectors are near y=124, trim y=235, mode y=282, arm y=333, sends y=390 and y=449, EQ y=493 and fader slots at y=535–861. Master starts at y=451. The counter occupies the bottom of the meter recess. The transport occupies y=821–870 in the source artwork. Existing key bodies and legends remain part of the background. TAP and RMX replace the baked LINE text inside the button face. The 8:5 desk scales as one component so the hit regions follow the artwork. Maximized windows may have margins when the desktop has a different aspect ratio.

The EQ button opens a temporary seven-band panel with PAN for the selected track. The main artwork keeps its original channel layout.

OPEN FX PANEL opens a second proportional 1440 × 900 page. The supplied `Assets/FX/FX_Background.png` is its full face and includes the TAPE MAIN artwork. `FX_Mockup.png` is the alignment reference. The isolated knob images are 55 × 49, 68 × 66 and 91 × 91. Chorus uses a scaled version of the large knob. The bypass images are 150 × 65 and the power images are 63 × 63. The LCD paints its values using the installed Consolas font on Windows. The channel EQ continues using its JUCE popup.

The FX rack footer uses two processor selectors and three independent return selectors. Both rows sit below the supplied rack face and scale with the rest of the panel.
