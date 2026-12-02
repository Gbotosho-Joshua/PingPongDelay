# Ping-Pong Delay

A stereo ping-pong delay plugin (VST3, plus Audio Unit on macOS, plus a standalone app) built with JUCE 8.

Echoes alternate between the left and right channels. The echo time is a note length locked to the tempo:
**1/2, 1/4, 1/8, 1/16, 1/32 or 1/64**, each straight, dotted or triplet.

![Plugin window](docs/screenshot.png)

## Controls

| Control | What it does |
| --- | --- |
| **Note rail** (1/2 to 1/64) | The gap between echoes, as a note length. |
| **Feel** | Straight, Dotted (1.5x longer) or Triplet (2/3 as long). |
| **Tempo** | Follows your DAW automatically. Click the pill at the top right to switch to the manual tempo box (40 to 240 BPM). Standalone always uses the box. |
| **Feedback** | How many times the echo repeats, 0 to 95%. It cannot run away. |
| **Mix** | Dry to wet balance (equal-power). |
| **Ping-pong** | 0% puts the echoes in the middle, 100% bounces them fully left and right. |
| **Low-cut / High-cut** | Filters inside the feedback loop, so every repeat gets thinner and darker. |
| **Level** | Output volume, -24 to +6 dB. |

Knobs: drag up or down, mouse wheel, arrow keys (2% steps), Page Up/Down, Home/End, double-click or Enter to reset.
Hover any control and the bar at the bottom explains it in plain language. The window can be resized; its shape stays fixed.

The big display launches a glowing ball for every note you play. It bounces left, right, left at the real delay time and fades at the rate of the Feedback knob.

## Get the plugin without installing anything (recommended on Windows)

1. Put this folder in a GitHub repository and push it.
2. Open the **Actions** tab, run **Build plugin** (it also runs on every push).
3. When it finishes, download **PingPongDelay-Windows** (or **-macOS**, **-Linux**) from the run page.

## Build it yourself

You need CMake 3.22 or newer, a C++17 compiler, and Git (CMake downloads JUCE 8.0.6 on first configure).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target PingPongDelay_VST3
```

If you already have JUCE: add `-DJUCE_PATH=/path/to/JUCE`.

The result is `build/PingPongDelay_artefacts/Release/VST3/Ping-Pong Delay.vst3`.

### Windows
Install Visual Studio 2022 (the "Desktop development with C++" workload). Run the commands above from a Developer PowerShell.
Copy the `.vst3` folder to `C:\Program Files\Common Files\VST3\` and rescan plugins in your DAW.
The runtime is linked statically, so no Visual C++ redistributable is needed.

### macOS
Install Xcode command line tools (`xcode-select --install`) and CMake. Build the targets `PingPongDelay_VST3` and `PingPongDelay_AU`.
Copy the VST3 to `~/Library/Audio/Plug-Ins/VST3/` and the AU to `~/Library/Audio/Plug-Ins/Components/`.
The build is universal (Apple silicon and Intel) and unsigned. If macOS blocks it, run
`xattr -dr com.apple.quarantine "<path to the plugin>"`. Selling or distributing it needs an Apple Developer ID signature and notarization.

### Linux
```bash
sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev \
  libxext-dev libxrender-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev
```
Copy the `.vst3` folder to `~/.vst3/`.

## Tests

```bash
g++ -std=c++17 -O2 -I Source tests/engine_test.cpp -o engine_test && ./engine_test
```

Checks the delay formula, echo timing and left/right order at 44.1, 48 and 96 kHz, ping-pong width, dry/wet and gain, stability at maximum feedback, tempo jumps, block-size independence and the note detector.

The built plugin was also run through [pluginval](https://github.com/Tracktion/pluginval) at strictness level 10 (all tests passed). To repeat it:

```bash
pluginval --strictness-level 10 "build/PingPongDelay_artefacts/Release/VST3/Ping-Pong Delay.vst3"
```

To render the window to an image without a DAW: configure with `-DPPD_BUILD_TOOLS=ON`, build `PingPongSnapshot`, then
`PingPongSnapshot out.png 450 1000 division=4 feel=2 feedback=0.8` (needs a display, or `xvfb-run` on Linux).

## Code map

| File | Purpose |
| --- | --- |
| `Source/PingPongEngine.h` | All DSP, no JUCE dependency: delay lines with cubic interpolation, smoothing, feedback filters, soft clipper, note detector. |
| `Source/PluginProcessor.*` | Parameters, host tempo, bus layouts (mono or stereo in, stereo out), state save and restore. |
| `Source/PluginEditor.*` | The window layout. |
| `Source/StageComponent.*` | The bouncing-echo display. |
| `Source/Widgets.h` | Note rail, feel selector, tempo box, host pill, knobs, meters. |
| `Source/PremiumLookAndFeel.h` | Knob drawing. |
| `Source/UiCommon.h` | Colours, fonts, shared helpers. |

To add a note length, extend `kDivisionFraction` and the division names; the rail adapts to the count.

## Licences

- JUCE is dual licensed (AGPLv3 or a commercial licence from Raw Material Software). A plugin you sell or distribute closed-source needs the commercial licence.
- The Manrope typeface in `Assets/Fonts` is under the SIL Open Font License 1.1 (see `Assets/Fonts/OFL-Manrope.txt`).
- VST is a trademark of Steinberg Media Technologies GmbH.
