import sys
sys.path.insert(0, 'tools'); sys.path.insert(0, 'analysis')
import numpy as np
from wavio import read_wav
import debleeder_model as M
from validate import band_env_db
SR = 48000
sl = slice(0, 30 * SR)
x = read_wav('test-signals/Snare.wav')[0][sl, 0]
lp, hp = M.split(x)
y0 = read_wav('test-signals/Saturn_Snare_0.0.wav')[0][sl, 0]
y1 = read_wav('test-signals/Saturn_Snare_m1.0.wav')[0][sl, 0]
k = np.dot(y0, x) / np.dot(x, x)
e0 = band_env_db(y0); es = band_env_db(y1); ex = band_env_db(x)
act = e0 > e0.max() - 50

def score(det, label, **kw):
    gr = M.gain_reduction_db(det, **kw)
    em = band_env_db(k * (lp + hp * 10 ** (gr / 20)))
    df = (em - es)[act]
    bins = []
    for lo in range(-56, -31, 6):
        s = act & (ex >= lo) & (ex < lo + 6)
        bins.append(np.median((em - es)[s]) if s.sum() > 20 else np.nan)
    print(f'{label:28s} rms {np.sqrt(np.mean(df**2)):5.2f} mean {np.mean(df):5.2f} | err by band level -56..-32: ' + ' '.join(f'{b:5.1f}' for b in bins))

if __name__ == '__main__':
    print('Saturn GR by band level: ' + ' '.join(f'{np.median((es-e0)[act&(ex>=lo)&(ex<lo+6)]):5.1f}' for lo in range(-56,-31,6)))
    score(hp, 'hp')
    score(x, 'full')
    for a in [0.1, 0.25, 0.5]:
        score(hp + a * lp, f'hp + {a}*lp')
    # first-order (6 dB/oct) and 2nd-order highpass detectors at 1 kHz via FFT
    n = 1 << int(np.ceil(np.log2(len(x) + 8192))); X = np.fft.rfft(x, n); f = np.fft.rfftfreq(n, 1 / SR)
    for order in [1, 2]:
        s = 1j * f / 1000
        H = s / (s + 1) if order == 1 else s ** 2 / (s ** 2 + np.sqrt(2) * s + 1)
        score(np.fft.irfft(X * H, n)[:len(x)], f'HP order {order} (6/12 dB/oct)')
