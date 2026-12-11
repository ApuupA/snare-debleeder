"""Reference model of the Snare Debleeder (Saturn 2 de-bleed trick), offline.

Parameters measured from Saturn 2 exports (see analysis/FINDINGS.md):
  crossover   1000 Hz, LR4 magnitude (24 dB/oct), zero phase, HP = x - LP
  detector    peak of the FULL-BAND input, instant attack, 5 ms one-pole release
  curve       expander, threshold -12 dBFS, 12 dB soft knee, 1 dB GR per dB at full depth
  range       36 dB at full depth
  smoothing   extra one-pole release on gain reduction (dB), instant attack
  amount      0..1 scales the GR in dB (Saturn Dynamics 0 .. -1.0)
"""
import numpy as np

SR = 48000
FC = 1000.0
T, W, RANGE = -12.0, 12.0, 36.0
P, TAU_DET, TAU_GR = 1.0, 0.005, 0.100


def split(x, fc=FC):
    n = 1 << int(np.ceil(np.log2(len(x) + 8192)))
    X = np.fft.rfft(x, n)
    f = np.fft.rfftfreq(n, 1 / SR)
    lp = np.fft.irfft(X / (1 + (f / fc) ** 4), n)[: len(x)]
    return lp, x - lp


def curve(L):
    return np.maximum(np.where(L > T + W / 2, 0.0,
                      np.where(L < T - W / 2, L - T, -(T + W / 2 - L) ** 2 / (2 * W))), -RANGE)


def gain_reduction_db(det, p=P, tau_det=TAU_DET, tau_gr=TAU_GR):
    """Full-depth GR in dB (<= 0) per sample."""
    u = np.abs(det) ** p
    a = np.exp(-1 / (tau_det * SR))
    env = np.empty_like(u)
    e = 0.0
    for i, v in enumerate(u.tolist()):
        e = v if v > e else a * e + (1 - a) * v
        env[i] = e
    L = 20 / p * np.log10(np.maximum(env, 1e-12))
    gr = curve(L)
    if tau_gr > 0:
        a2 = np.exp(-1 / (tau_gr * SR))
        out = np.empty_like(gr)
        s = 0.0
        for i, v in enumerate(gr.tolist()):
            s = v if v > s else a2 * s + (1 - a2) * v
            out[i] = s
        gr = out
    return gr


def process(x, amount, **kw):
    lp, hp = split(x)
    gr = gain_reduction_db(x, **kw)  # detector listens to the full-band input
    return lp + hp * 10 ** (amount * gr / 20), gr
