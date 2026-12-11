#!/usr/bin/env python3
"""Generate the Saturn 2 measurement pack for the Snare Debleeder project.

Writes one mono 48 kHz / 32-bit float WAV containing every test section back
to back, plus a JSON manifest with the exact sample positions of each section
and step. Running the same file through Saturn at several Dynamics settings
lets us map the expander's static curve, timing, and crossover shape.

Usage: python3 make_test_signals.py [output_dir]
"""

import json
import struct
import sys
from pathlib import Path

import numpy as np

SR = 48_000
SEED = 12345
GAP_S = 1.0  # silence between sections, lets the expander fully release

rng = np.random.default_rng(SEED)


def db(x):
    return 10.0 ** (x / 20.0)


def silence(seconds):
    return np.zeros(int(round(seconds * SR)))


def fade(sig, ms=5.0):
    """Raised-cosine fade in/out so step edges don't splatter into the high band."""
    n = min(int(SR * ms / 1000), len(sig) // 2)
    if n > 0:
        ramp = 0.5 - 0.5 * np.cos(np.linspace(0, np.pi, n))
        sig[:n] *= ramp
        sig[-n:] *= ramp[::-1]
    return sig


def sine(freq, seconds, peak_db):
    t = np.arange(int(round(seconds * SR))) / SR
    return db(peak_db) * np.sin(2 * np.pi * freq * t)


def pink_noise(n):
    """Pink noise (-3 dB/oct) via FFT shaping, normalised to 1.0 RMS."""
    white = rng.standard_normal(n)
    spec = np.fft.rfft(white)
    f = np.fft.rfftfreq(n, 1 / SR)
    f[0] = f[1]
    spec /= np.sqrt(f)
    spec[f < 20] = 0
    out = np.fft.irfft(spec, n)
    return out / np.sqrt(np.mean(out ** 2))


def highpass_noise(n, cutoff_hz):
    """White noise brick-wall high-passed via FFT, normalised to 1.0 RMS (cymbal-ish wash)."""
    white = rng.standard_normal(n)
    spec = np.fft.rfft(white)
    f = np.fft.rfftfreq(n, 1 / SR)
    spec[f < cutoff_hz] = 0
    # gentle tilt down above 8 kHz so it isn't pure hiss
    spec *= np.where(f > 8000, np.sqrt(8000 / np.maximum(f, 1)), 1.0)
    out = np.fft.irfft(spec, n)
    return out / np.sqrt(np.mean(out ** 2))


def log_sweep(f0, f1, seconds, peak_db):
    t = np.arange(int(round(seconds * SR))) / SR
    k = np.log(f1 / f0)
    phase = 2 * np.pi * f0 * seconds / k * (np.exp(t / seconds * k) - 1)
    return fade(db(peak_db) * np.sin(phase), 20)


def synth_snare(peak_db):
    """Crude snare: decaying 190 Hz body + decaying noise crack, 400 ms long."""
    n = int(0.4 * SR)
    t = np.arange(n) / SR
    body = np.sin(2 * np.pi * 190 * t) * np.exp(-t / 0.045)
    crack = rng.standard_normal(n) * np.exp(-t / 0.07)
    hit = 0.6 * body + 0.5 * crack
    hit[: int(0.0005 * SR)] *= np.linspace(0, 1, int(0.0005 * SR))
    return hit / np.max(np.abs(hit)) * db(peak_db)


# ---------------------------------------------------------------- sections

sections = []  # (name, description, signal, steps)


def staircase(name, desc, gen, levels, step_s):
    parts, steps, pos = [], [], 0
    for lvl in levels:
        seg = fade(gen(step_s, lvl))
        steps.append({"level_db": lvl, "start": pos, "length": len(seg)})
        parts.append(seg)
        pos += len(seg)
    sections.append((name, desc, np.concatenate(parts), steps))


sine_levels = list(range(-72, -5, 6))         # -72 .. -6 dBFS peak
noise_levels = list(range(-72, -17, 6))       # -72 .. -18 dBFS RMS (peaks ~ +13 dB higher)

staircase(
    "A_sine4k_up",
    "4 kHz sine, peak level stepping UP in 6 dB steps, 1.5 s each (static curve, high band only)",
    lambda s, l: sine(4000, s, l), sine_levels, 1.5)
staircase(
    "B_sine4k_down",
    "4 kHz sine, peak level stepping DOWN in 6 dB steps, 1.5 s each (hysteresis / release check)",
    lambda s, l: sine(4000, s, l), sine_levels[::-1], 1.5)
staircase(
    "C_pink_up",
    "Pink noise, RMS level stepping UP in 6 dB steps, 1.5 s each (static curve, broadband)",
    lambda s, l: pink_noise(int(round(s * SR))) * db(l), noise_levels, 1.5)
staircase(
    "D_pink_down",
    "Pink noise, RMS level stepping DOWN in 6 dB steps, 1.5 s each",
    lambda s, l: pink_noise(int(round(s * SR))) * db(l), noise_levels[::-1], 1.5)

# E: attack/release — 4 kHz tone jumping between a quiet and a loud level.
parts, steps, pos = [], [], 0
for lo, hi in [(-40, -10), (-60, -10), (-40, -3)]:
    for _ in range(2):
        for lvl, dur in [(lo, 2.0), (hi, 0.5)]:
            seg = sine(4000, dur, lvl)  # no fade: phase-continuous level jumps
            steps.append({"level_db": lvl, "start": pos, "length": len(seg)})
            parts.append(seg)
            pos += len(seg)
    seg = sine(4000, 2.0, lo)
    steps.append({"level_db": lo, "start": pos, "length": len(seg)})
    parts.append(seg)
    pos += len(seg)
# make the whole tone continuous in phase
total = sum(len(p) for p in parts)
t = np.arange(total) / SR
env = np.concatenate([np.full(len(p), np.max(np.abs(p))) for p in parts])
e_sig = fade(env * np.sin(2 * np.pi * 4000 * t))
sections.append(("E_timing_4k",
                 "4 kHz tone: 2 s quiet / 0.5 s loud jumps (attack and release times)",
                 e_sig, steps))

# F: synthetic snare hits over a constant cymbal-like wash (the real use case).
hit_levels = [-30, -24, -18, -12, -6, -3, -6, -12, -18, -24, -30]
spacing = 1.0
wash_db = -40.0
n = int(round(len(hit_levels) * spacing * SR))
f_sig = highpass_noise(n, 3000) * db(wash_db)
steps = []
for i, lvl in enumerate(hit_levels):
    start = int(round(i * spacing * SR)) + int(0.25 * SR)
    hit = synth_snare(lvl)
    end = min(start + len(hit), n)
    f_sig[start:end] += hit[: end - start]
    steps.append({"level_db": lvl, "start": start, "length": len(hit)})
sections.append(("F_snare_over_wash",
                 f"Synthetic snare hits (peak dBFS per step) over constant HP-noise 'cymbal' wash at {wash_db} dBFS RMS",
                 fade(f_sig), steps))

# G/H: log sweeps for crossover shape at a quiet and a loud level.
for name, lvl in [("G_sweep_quiet", -40), ("H_sweep_loud", -6)]:
    sig = log_sweep(20, 20000, 10.0, lvl)
    sections.append((name, f"Log sine sweep 20 Hz - 20 kHz, 10 s, {lvl} dBFS peak (crossover shape)",
                     sig, [{"level_db": lvl, "start": 0, "length": len(sig)}]))

# ---------------------------------------------------------------- assemble

out_parts = [silence(GAP_S)]
pos = len(out_parts[0])
manifest = {"sample_rate": SR, "format": "mono float32", "seed": SEED, "sections": []}
for name, desc, sig, steps in sections:
    manifest["sections"].append({
        "name": name, "description": desc, "start": pos, "length": len(sig),
        "steps": [{**s, "start": s["start"] + pos} for s in steps],
    })
    out_parts += [sig, silence(GAP_S)]
    pos += len(sig) + int(round(GAP_S * SR))
signal = np.concatenate(out_parts).astype(np.float32)
manifest["total_samples"] = int(len(signal))
manifest["total_seconds"] = round(len(signal) / SR, 3)


def write_wav_float32(path, data):
    data = np.asarray(data, dtype="<f4")
    payload = data.tobytes()
    fmt = struct.pack("<HHIIHH", 3, 1, SR, SR * 4, 4, 32)  # WAVE_FORMAT_IEEE_FLOAT
    fact = struct.pack("<I", len(data))
    body = (b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt
            + b"fact" + struct.pack("<I", 4) + fact
            + b"data" + struct.pack("<I", len(payload)) + payload)
    with open(path, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", len(body)) + body)


out_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "test-signals"
out_dir.mkdir(parents=True, exist_ok=True)
write_wav_float32(out_dir / "SnareDebleeder_TestSignal_48k_f32.wav", signal)
(out_dir / "SnareDebleeder_TestSignal_manifest.json").write_text(json.dumps(manifest, indent=2))

print(f"Wrote {manifest['total_seconds']} s, peak {20*np.log10(np.max(np.abs(signal))):.2f} dBFS")
for s in manifest["sections"]:
    print(f"  {s['start']/SR:7.2f}s  {s['length']/SR:6.2f}s  {s['name']}")
