"""Recover Saturn's time-varying high-band gain g(t) from an export.

Model: y = LP(x) + g(t) * HP(x), where LP is a zero-phase filter with
|LP| = 1/(1+(f/fc)^4) (LR4 magnitude) and HP = x - LP. The constant output
offset (pan law etc.) is taken from the Dynamics 0.0 export.
"""
import numpy as np

SR = 48000


def split(x, fc=1000.0):
    n = 1 << int(np.ceil(np.log2(len(x) + 8192)))
    X = np.fft.rfft(x, n)
    f = np.fft.rfftfreq(n, 1 / SR)
    lp = np.fft.irfft(X / (1 + (f / fc) ** 4), n)[: len(x)]
    return lp, x - lp


def gain_track(x, y, y0, win=24, hop=12):
    """Least-squares g per window. Returns (centre_sample, g_linear)."""
    k = np.dot(y0, x) / np.dot(x, x)  # base output gain at Dynamics 0
    lp, hp = split(x)
    r = y / k - lp
    c_rh = np.cumsum(np.r_[0, r * hp])
    c_hh = np.cumsum(np.r_[0, hp * hp])
    starts = np.arange(0, len(x) - win, hop)
    num = c_rh[starts + win] - c_rh[starts]
    den = c_hh[starts + win] - c_hh[starts]
    return starts + win // 2, num / np.maximum(den, 1e-30), k
