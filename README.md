# Snare Debleeder (Scumlight Studio)

A one-knob plugin that reduces cymbal bleed in snare mics. It reproduces the FabFilter Saturn 2 trick: split the signal at 1 kHz, then apply negative Dynamics to the top band only.

- **Debleed 0–100 %** corresponds to Saturn's high-band Dynamics from 0 to −1.0.
- Matches Saturn within about 1 dB (see [analysis/FINDINGS.md](analysis/FINDINGS.md)).
- The 1 kHz split is linear phase, with 2.5 ms latency that the host compensates. At 0 % the plugin passes the signal through bit-transparently (delayed by the latency).
- Works on mono and stereo tracks. On stereo, one detector controls both channels.
- The meter shows the current top-end reduction.

## Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target SnareDebleeder_VST3
```

The VST3 is copied to `~/Library/Audio/Plug-Ins/VST3/Snare Debleeder.vst3` automatically.
Other targets: `SnareDebleeder_AU`, `SnareDebleeder_Standalone`, and `SnareDebleeder_AAX`. The AAX build uses the AAX SDK from the SCUMVERB project and needs PACE signing before retail Pro Tools will load it.

## Tests

```bash
./build/HostTest_artefacts/Release/HostTest
```

Loads the built VST3 and checks latency, transparency at 0 %, hit preservation, bleed reduction, bypass with latency, and state save/restore. It also writes `Renders/SnareDebleeder_UI.png`.

```bash
./build/RenderTool_artefacts/Release/RenderTool in.wav out.wav 0.5
python3 analysis/compare_plugin.py
```

`RenderTool` renders a file through the DSP. `compare_plugin.py` compares those renders with the Saturn exports and the Python reference model in `tools/debleeder_model.py`.

## Layout

| Path | Contents |
|---|---|
| `Source/DebleederDSP.h` | All the DSP: crossover FIR, detector, expander curve (JUCE-free) |
| `Source/PluginProcessor.*`, `Source/PluginEditor.*` | Plugin wrapper and UI |
| `Tests/` | Host test and offline renderer |
| `tools/`, `analysis/`, `test-signals/` | Measurement pack, Saturn analysis, Python reference model |

## Versioning

The version comes from one place: `project(... VERSION x.y.z)` in `CMakeLists.txt`. It shows up in the plugin UI, the bundle info and the host's plugin list. For a new release, bump it, commit, then tag `vx.y.z` and create a GitHub release with the zipped VST3 attached.
