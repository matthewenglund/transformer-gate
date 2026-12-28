# Transformer Gate

A tempo-synced step gate ("transformer" effect) where every step also sets its own filter. Each of up to 16 steps is on or off, and has a filter mode (Full, Low, Band, High) and frequency. Built with JUCE 8.0.15 as AU and VST3 for Apple Silicon Macs (macOS 12+).

## Controls

| Control | What it does |
|---|---|
| Rate | Step length: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 |
| Steps | Pattern length (1 to 16) |
| Swing | Delays every second step. 50% = straight, about 66% = triplet shuffle, 75% = heaviest |
| Gate | How much of an "on" step is open (short = choppy, long = smooth) |
| Depth | How far "off" steps cut. 100% = silence, lower lets some sound through |
| Shift | Moves every step's filter frequency up or down together, -3 to +3 octaves. Keeps the pattern's shape, so it is good for automated sweeps. Double-click to reset to 0. No effect on Full steps |
| Smooth | Fade time for gate and filter changes. Raise it if you hear clicks |
| Reso | Filter resonance. High values add an emphasized peak (output is compensated to stay within about +6 dB) |
| Mix | Dry/wet |
| Step button | Toggle the step on/off |
| Mode button | Click to cycle Full / Low / Band / High |
| Frequency lane | Bar graph of every step's filter frequency (20 Hz to 20 kHz, colored by filter type). Click or drag across it to draw frequencies, Shift-drag to fine-tune one step, double-click a step to reset it to 1 kHz. A stroke is one undo in the DAW. With Shift active, a thin line on each bar marks the frequency you hear |
| Value boxes | Under each step: click to type a frequency (`250`, `1.2k`) |
| Set All On Steps | Full / Low / Band / High: sets the filter type of every step that is on. Off steps keep theirs |
| Randomize | All: new on/off, type and frequency for every step. On/Off, Type, Freq: randomize only that part. Frequencies land between 80 Hz and 8 kHz; step 1 always stays on. DAW undo reverts any of these |

**Sliders:** drag from anywhere on a slider (it moves with the mouse, it doesn't jump to the click). Shift-drag for fine moves, double-click to reset to default, click the value to type one (`50%`, `1.2k`, `3 ms`), scroll wheel to nudge.

## Automation

All 57 parameters can be automated from Live or Logic: the 9 global controls (Rate, Steps, Swing, Gate, Depth, Smooth, Freq Shift, Reso, Mix) plus On, Mode and Freq for each of the 16 steps. The Set All and Randomize buttons are not parameters themselves; they write new values into the step parameters, so if you press one while recording automation the new pattern gets recorded. Projects saved with 0.1.x open with Swing at 50% (straight) and Shift at 0.

The pattern follows the DAW's tempo and beat position while playing (not timecode): steps are counted from the start of the song, so it stays locked through tempo changes, loops and jumps, and with 8 or 16 steps in 4/4 step 1 always lands on a downbeat. Odd lengths drift across bar lines like a polyrhythm, the same way on every playback. While stopped it keeps running at the DAW tempo so you can audition it.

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

## Test results (2026-11-21, M4, v0.3.0)

- Frequency lane: one fast stroke across the lane fills all 16 steps as a rising ramp, with exactly one undo gesture per touched step; Shift-drag moves only the clicked step at a fifth of the speed
- Typed values: `1.2k`, `250 Hz`, `50%` and `25` (on a % control) parse correctly

- Randomize: each scope (On/Off, Type, Freq) changes only its own part; full rolls stay in range with step 1 on (100 rounds)
- Set All On Steps: only steps that are on change (100 rounds)
- Freq Shift: octave math and the 20 Hz / upper-limit clamps checked
- Swing: step boundaries checked at 50% and 75%, and steps never run backwards at 50/60/66.7/75%

- Apple `auval`: AU VALIDATION SUCCEEDED
- StressTest: 4 sample rates × 6 block sizes (1 to 2048) × random/min/max/stopped-transport parameter sweeps, no invalid output; settings save/restore round trip OK
- CPU: about 0.08% of one core per stereo instance (48 kHz, 128-sample buffer)

## License

Copyright (C) 2026 Matt Englund. Licensed under the GNU Affero General Public License v3.0 (see `LICENSE`). Built with [JUCE](https://juce.com), used under its AGPLv3 license.
