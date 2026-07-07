# SideKick — Sidechain Compressor VST3

A sidechain compressor/ducker plugin built with JUCE 8. Feed it a kick (or any trigger) via FL Studio's sidechain routing and it ducks the track it sits on.

## Parameters

| Parameter | Range | What it does |
|---|---|---|
| Threshold | -60 to 0 dB | Level the *sidechain* signal must exceed to trigger ducking |
| Ratio | 1:1 to 20:1 | How hard the signal is ducked above threshold |
| Attack | 0.1–100 ms | How fast ducking kicks in (keep low, ~1 ms, for pumping) |
| Release | 10–1000 ms | How fast the signal recovers (this shapes the "pump") |
| Makeup | 0–24 dB | Output gain compensation |
| Mix | 0–100% | Parallel compression (100% = full ducking) |
| SC Listen | toggle | Monitor the sidechain signal to verify routing |
| Ext SC | toggle | Off = compressor uses its own input as the detector (normal compressor mode) |

## Building (Windows, for FL Studio)

Requirements: Visual Studio 2022 (with "Desktop development with C++"), CMake 3.22+, Git.

```powershell
cd SideKick
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

CMake fetches JUCE automatically on first configure. With `COPY_PLUGIN_AFTER_BUILD TRUE`, the VST3 is copied to `C:\Program Files\Common Files\VST3\` automatically (run the build from an elevated terminal, or copy `build\SideKick_artefacts\Release\VST3\SideKick.vst3` there manually).

Then in FL Studio: **Options → Manage plugins → Find more plugins** (make sure the VST3 folder is scanned), and SideKick appears under installed effects.

### macOS / Linux
Same commands, just `cmake -B build && cmake --build build --config Release`. On Linux you need dev packages first: `libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype6-dev libfontconfig1-dev`.

## Sidechain routing in FL Studio

1. Put SideKick on the mixer track you want ducked (e.g., your bass/pad bus).
2. Select the **kick's mixer track**, then right-click the small arrow at the bottom of the *target* track (the one with SideKick) and choose **Sidechain to this track**.
3. Open SideKick, click the plugin's **gear icon → Processing tab** (the plugin wrapper), and under the input connectors make sure **Sidechain input** is mapped to sidechain source 1.
4. Enable **SC Listen** briefly — you should hear only the kick. Turn it off, pull **Threshold** down until the GR meter pumps on every kick hit.

Classic pump starting point: Threshold −35 dB, Ratio 8:1, Attack 0.5 ms, Release 150–250 ms (tune release to your tempo), Mix 100%.

## Notes

- The detector is a peak-sensing envelope follower with hard-knee downward compression — deliberately aggressive, which is what you want for ducking. If you later want smoother musical compression, an RMS detector and soft knee are easy additions in `processBlock`.
- State is saved with the project via `AudioProcessorValueTreeState`, so presets/undo work in FL Studio.
