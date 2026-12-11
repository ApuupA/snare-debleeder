# Saturn 2 de-bleed trick: measured behaviour

Source: your exports in `test-signals/` (Dynamics 0.0 to −1.0 in 0.1 steps, test signal + 108 s of real snare).
All exports are dual-mono stereo, sample-aligned with no offset. Every number below is measured relative to the Dynamics 0.0 export, which removes the constant level drop of about 2 dB at 0.0 (most likely pan law or routing in the bounce).

## The model (matches Saturn within ~1 dB)

| Block | Measured behaviour |
|---|---|
| Crossover | **1000 Hz, Linkwitz-Riley 24 dB/oct magnitude, zero phase** (phase-compensated / linear-phase). Low + high add back to perfectly flat. |
| Low band | Untouched. |
| Detector | **Full-band input** (not just the high band), peak, instant attack, ~5 ms release. |
| Gain curve | Downward expander: threshold **−12 dBFS** (sine peak), **12 dB soft knee**, slope 1 dB of reduction per dB below threshold at full depth (1:2). |
| Range | **36 dB × depth.** At −1.0 the floor is −36 dB, reached at about −48 dBFS input. |
| Gain smoothing | Instant attack (under 0.5 ms, no lookahead); **~100 ms release** on the gain reduction. In practice the gain fully recovers in about 450–900 ms, depending on depth. |
| Knob | Dynamics 0 to −1.0 **scales the gain reduction in dB linearly** (−0.5 = half the dB of −1.0). Timing does not change with the knob. |

Accuracy of the reference model ([debleeder_model.py](../tools/debleeder_model.py)) against Saturn, measured on the >1 kHz band envelope (10 ms):

| Dynamics | Saturn median GR on your snare | Model error (RMS) |
|---|---|---|
| −0.1 | −1.8 dB | 0.15 dB |
| −0.3 | −5.5 dB | 0.34 dB |
| −0.5 | −9.2 dB | 0.56 dB |
| −0.7 | −12.9 dB | 0.78 dB |
| −1.0 | −18.3 dB | 1.06 dB |

## Why the trick works on snare

The detector listens to the whole snare mic, so each hit (with its loud body under 1 kHz) opens the gate instantly. Cymbal bleed between hits is quiet, so the top end above 1 kHz is pushed down by up to 36 dB. The low band is never touched, which is why the body and tone stay intact.

## Things to decide for the plugin

1. **The threshold is fixed at −12 dBFS.** Saturn's result depends on how hot the snare track is. A one-knob plugin can copy that exactly, or add a hidden or optional input-level trim.
2. **Zero-phase crossover means latency.** A linear-phase FIR at 1 kHz needs roughly 5–20 ms, which Pro Tools compensates automatically. A minimum-phase Linkwitz-Riley crossover has no latency but adds a slight phase shift around 1 kHz. We could offer both.
3. Saturn at Dynamics 0.0 is not perfectly transparent (about 0.3 dB of level-dependent change, null around −39 dB). Our plugin can be fully clean at 0.

## Listening check

`analysis/renders/Model_Snare_m0.5.wav` and `Model_Snare_m1.0.wav` are the first 108 s of `Snare.wav` processed by the model, at the same level as Saturn's exports. A/B them against `Saturn_Snare_m0.5.wav` / `Saturn_Snare_m1.0.wav`.
