# TapeDAW 1.5.0 on Debian 13

This build targets Debian 13 (trixie) on x86-64. It provides ALSA and optional JACK audio through JUCE. JACK also works as the interface to a PipeWire session that provides JACK compatibility.

## Install and launch

In the directory containing the downloaded package, run:

```sh
sudo apt install ./tapedaw_1.5.0-1_amd64.deb
tapedaw
```

The desktop launcher is **TapeDAW**. Open **AUDIO PREF → Device**, select **ALSA**, and choose your audio device. Enable the inputs you want to record and the stereo output pair. In **Track Inputs**, select the left and right inputs for each strip. For a mono source select **Mono (duplicate left)** on the right. Set a strip to **LINE**, arm it, and confirm its meter moves before pressing **REC**.

## Route several sources with PipeWire

On a Debian desktop already using PipeWire and WirePlumber:

```sh
sudo apt install pipewire-jack qpwgraph
pw-jack tapedaw
```

In **AUDIO PREF → Device**, choose **JACK**. Pick a source node and an output node. Enable the required input channels and the first two outputs. Open **qpwgraph** to view and patch the TapeDAW node. Connect capture or application outputs into the TapeDAW inputs and its two outputs to playback. Check track assignments and the individual meters again after changing the graph. Keep TapeDAW's output disconnected from any node feeding its own inputs.

The JUCE backend creates input ports based on the selected input node's channel count. For example, a two-channel node exposes two TapeDAW input ports. For several independent stereo sources, select a multichannel interface or aggregate them into a multichannel virtual capture node first. Eight independent stereo pairs require sixteen input ports. Make graph changes while the tape is stopped.

## Build from source

From the root of the matching Linux source archive, install the build tools and development headers:

```sh
sudo apt install build-essential cmake git pkg-config \
  libasound2-dev libjack-jackd2-dev libfreetype-dev libfontconfig-dev \
  libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev \
  libxcomposite-dev libxrender-dev libgl1-mesa-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DTAPEDAW_ENABLE_JACK=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/TapeDAW_artefacts/Release/TapeDAW
```

CMake fetches the pinned JUCE revision on first configuration. For an ALSA-only build, omit the JACK option and development package. The Linux source archive includes the JACK build option, which is separate from the Windows release's ASIO option.
To generate the Debian package after a Release build, run `./package-debian.sh "$PWD/build" "$PWD"` on Debian 13 amd64.

## Verification

The Debian 13 Release build and automated core tests are verified. Live audio devices, PipeWire patching, and physical MIDI controllers need a check on the target desktop. The Windows loopMIDI instructions describe a separate setup.

[Debian PipeWire JACK package](https://packages.debian.org/trixie/pipewire-jack) · [Debian qpwgraph package](https://packages.debian.org/trixie/qpwgraph)
