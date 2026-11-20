# Transformer Gate

A tempo-synced step gate ("transformer" effect) where every step also sets its own filter. Each of up to 16 steps is on or off, and has a filter mode (Full, Low, Band, High) and frequency. Built with JUCE 8.0.15 as AU and VST3 for Apple Silicon Macs (macOS 12+).

## Controls

| Control | What it does |
|---|---|
| Rate | Step length: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 |
| Steps | Pattern length (1 to 16) |
| Gate | How much of an "on" step is open (short = choppy, long = smooth) |
| Depth | How far "off" steps cut. 100% = silence, lower lets some sound through |
| Smooth | Fade time for gate and filter changes. Raise it if you hear clicks |
| Reso | Filter resonance. High values add an emphasized peak (output is compensated to stay within about +6 dB) |
| Mix | Dry/wet |
| Step button | Toggle the step on/off |
| Mode button | Click to cycle Full / Low / Band / High |
| Step knob | That step's filter frequency |
| Randomize | New random on/off, mode and frequency (80 Hz to 8 kHz) for all 16 steps. Step 1 always stays on. Leaves the global knobs alone. Undo in the DAW reverts it |

## Automation

All 55 parameters can be automated from Live or Logic: the 7 global controls (Rate, Steps, Gate, Depth, Smooth, Reso, Mix) plus On, Mode and Freq for each of the 16 steps. The Randomize button itself is not a parameter; it writes new values into the step parameters, so if you press it while recording automation the new pattern gets recorded.

The pattern follows the DAW's tempo and position while playing, and keeps running at the DAW tempo while stopped so you can audition it.

## Install on the music Mac

**Installer (recommended):** copy `Transformer-Gate-<version>-mac-arm64.pkg` over and double-click it. It asks for your Mac password and installs:
- `Transformer Gate.component` (Logic and Live) to `/Library/Audio/Plug-Ins/Components/`
- `Transformer Gate.vst3` (Live) to `/Library/Audio/Plug-Ins/VST3/`

Click Customize on the Installation Type step to install only one format. The installer removes older hand-copied versions from `~/Library/Audio/Plug-Ins` so the plugin does not show up twice.

The installer is not signed with an Apple Developer ID, so the first time macOS says it "cannot verify" it. Click Done, open System Settings > Privacy & Security, scroll down, and click **Open Anyway** next to the Transformer Gate message. Then open the installer again.

After installing: in Live, open Settings > Plug-Ins, turn on "Use Audio Units v2" and/or "Use VST3 Plug-In System Folders", then Rescan. Logic scans on its next launch (check Plug-in Manager if it shows as failed). Try it first in a throwaway project.

**Manual (zip):** copy the `.component` to `~/Library/Audio/Plug-Ins/Components/` and the `.vst3` to `~/Library/Audio/Plug-Ins/VST3/`, then clear the download flag:
```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Transformer Gate.component" ~/Library/Audio/Plug-Ins/VST3/"Transformer Gate.vst3"
```

**Uninstall:** delete the two bundles from `/Library/Audio/Plug-Ins/Components/` and `/Library/Audio/Plug-Ins/VST3/`.

## Build

JUCE 8.0.15 is a git submodule. After cloning, fetch it with `git submodule update --init`.

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/StressTest_artefacts/Release/StressTest     # offline stress test + CPU benchmark
installer/build_installer.sh                        # builds dist/Transformer-Gate-<version>-mac-arm64.pkg
```

Only the Xcode command line tools are needed (no full Xcode). Requires `cmake` and `ninja` (Homebrew).

## Test results (2026-11-18, M4)

- Randomize: 200 rolls, all values in range, step 1 always on

- Apple `auval`: AU VALIDATION SUCCEEDED
- StressTest: 4 sample rates × 6 block sizes (1 to 2048) × random/min/max/stopped-transport parameter sweeps, no invalid output; settings save/restore round trip OK
- CPU: about 0.08% of one core per stereo instance (48 kHz, 128-sample buffer)
