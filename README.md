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

1. Copy the zip over and unzip it.
2. Move the files:
   - `Transformer Gate.component` → `~/Library/Audio/Plug-Ins/Components/` (Logic and Live)
   - `Transformer Gate.vst3` → `~/Library/Audio/Plug-Ins/VST3/` (Live)
3. The plugin is not notarized, so macOS may block it after the copy. Clear the download flag in Terminal:
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Transformer Gate.component" ~/Library/Audio/Plug-Ins/VST3/"Transformer Gate.vst3"
   ```
4. Live: Settings → Plug-Ins → turn on "Use Audio Units v2" and/or "Use VST3 Plug-In System Folders", then Rescan. Logic: it scans on launch; check Plug-in Manager if it shows as failed.
5. Try it first in a throwaway project.

## Build

JUCE 8.0.15 is a git submodule. After cloning, fetch it with `git submodule update --init`.

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/StressTest_artefacts/Release/StressTest     # offline stress test + CPU benchmark
```

Only the Xcode command line tools are needed (no full Xcode). Requires `cmake` and `ninja` (Homebrew).

## Test results (2026-11-18, M4)

- Randomize: 200 rolls, all values in range, step 1 always on

- Apple `auval`: AU VALIDATION SUCCEEDED
- StressTest: 4 sample rates × 6 block sizes (1 to 2048) × random/min/max/stopped-transport parameter sweeps, no invalid output; settings save/restore round trip OK
- CPU: about 0.08% of one core per stereo instance (48 kHz, 128-sample buffer)
