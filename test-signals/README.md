# Saturn 2 measurement pack

`SnareDebleeder_TestSignal_48k_f32.wav`: one mono file, 48 kHz, 32-bit float, 127 s long.
`SnareDebleeder_TestSignal_manifest.json` lists where each section and step sits, down to the sample. You don't need to open it.
To rebuild the file, run `python3 tools/make_test_signals.py`.

## What's in the file

| Time | Section | What it measures |
|---|---|---|
| 1 s | A: 4 kHz sine, −72 to −6 dBFS, rising in 6 dB steps | How much the high band is turned down at each input level |
| 20 s | B: the same steps, falling | Whether the result depends on direction |
| 39 s | C: pink noise, −72 to −18 dBFS RMS, rising | The same level curve with a full-range signal |
| 55 s | D: pink noise, falling | |
| 71 s | E: 4 kHz tone jumping between quiet and loud | Attack and release times |
| 93 s | F: synthetic snare hits over a constant cymbal-like noise wash | Your real use case |
| 105 s | G: sine sweep at −40 dBFS | Crossover shape at a quiet level |
| 116 s | H: sine sweep at −6 dBFS | Crossover shape at a loud level |

## Saturn 2 settings (keep these the same for every export)

- **One** band split at exactly **1000 Hz**
- Both bands: Style **Clean**, Drive **0**, Feedback **0**, Tone at its centre position, band Level **0 dB**
- No modulation assigned
- Mix **100%**, Output **0 dB**
- Quality / oversampling: note which setting you used and keep it the same for every export
- **Change only the high band's Dynamics value**

## Exports to make

Use mono, 48 kHz, 32-bit float. No normalising, no dither, no fades. Each export must start at exactly the same sample as the original file.

| File name | Setting |
|---|---|
| `SD_bypass.wav` | Saturn bypassed (or not inserted) |
| `SD_dyn_000.wav` | Saturn on, high-band Dynamics 0 |
| `SD_dyn_m010.wav` | Dynamics −10 |
| `SD_dyn_m025.wav` | Dynamics −25 |
| `SD_dyn_m050.wav` | Dynamics −50 |
| `SD_dyn_m075.wav` | Dynamics −75 |
| `SD_dyn_m100.wav` | Dynamics −100 (or Saturn's minimum) |
| `SD_dyn_yours.wav` | Your usual de-bleed setting, with the exact value in the file name |

If Saturn shows Dynamics on a different scale than −100 to +100, use the values it does show and put them in the file names.

### The easiest way in Pro Tools

1. In a 48 kHz session, import the WAV onto a mono track at the start of the session.
2. Select the clip and open Saturn 2 as **AudioSuite**. Set it to process the whole clip and create a new file, then click **Render**.
3. Export the rendered clip (**Clip List → Export Clips as Files**: WAV, mono, 48 kHz, 32-bit float).
4. Change Dynamics, undo the render, and render again for each setting.

A Bounce Mix with the plugin as an insert also works. In that case, keep the fader at 0 dB, leave nothing else on the master bus, and select the bounce range from exactly the clip start to the clip end.

## Real snare material (very useful)

- `snare_raw.wav`: a snare mic section with clear cymbal bleed, about 10–30 s
- `snare_saturn.wav`: the same section through your usual de-bleed setting, with the same start position
- A screenshot of that Saturn setting would help too
