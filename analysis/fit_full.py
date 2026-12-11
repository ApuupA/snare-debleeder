"""Fit detector params (full-band detector) against Saturn exports: test signal + real snare."""
import sys, ctypes, itertools
sys.path.insert(0, 'tools'); sys.path.insert(0, 'analysis')
import numpy as np
from wavio import read_wav
import debleeder_model as M
from validate import band_env_db
SR = 48000
lib = ctypes.CDLL('tools/envfast.dylib')
lib.gr_track.argtypes = [ctypes.POINTER(ctypes.c_double)] * 2 + [ctypes.c_long] + [ctypes.c_double] * 6

def gr_fast(x, p, tdet, tgr, T=-12.0, W=12.0, R=36.0):
    x = np.ascontiguousarray(x, dtype=np.float64); out = np.empty_like(x)
    a = np.exp(-1 / (tdet * SR)); a2 = np.exp(-1 / (tgr * SR)) if tgr > 0 else 0.0
    lib.gr_track(x.ctypes.data_as(ctypes.POINTER(ctypes.c_double)), out.ctypes.data_as(ctypes.POINTER(ctypes.c_double)),
                 len(x), p, a, a2, T, W, R)
    return out

def load(src, prefix, sl, sets):
    x = read_wav(src)[0][sl, 0]; lp, hp = M.split(x)
    y0 = read_wav(prefix + '0.0.wav')[0][sl, 0]; k = np.dot(y0, x) / np.dot(x, x)
    e0 = band_env_db(y0); act = e0 > e0.max() - 50
    tg = {s: band_env_db(read_wav(prefix + s + '.wav')[0][sl, 0]) for s in sets}
    return dict(x=x, lp=lp, hp=hp, k=k, act=act, tg=tg)

SETS = ['m0.5', 'm1.0']
DATA = {
    'test': load('test-signals/SnareDebleeder_TestSignal_48k_f32.wav', 'test-signals/Saturn_TestSignal_', slice(None), SETS),
    'snare': load('test-signals/Snare.wav', 'test-signals/Saturn_Snare_', slice(0, 108 * SR), SETS),
}

def evaluate(p, tdet, tgr, **kw):
    res = {}
    for name, D in DATA.items():
        gr = gr_fast(D['x'], p, tdet, tgr, **kw)
        errs = []
        for s in SETS:
            em = band_env_db(D['k'] * (D['lp'] + D['hp'] * 10 ** (float(s[1:]) * gr / 20)))
            errs.append((em - D['tg'][s])[D['act']])
        e = np.concatenate(errs)
        res[name] = (np.sqrt(np.mean(e ** 2)), np.mean(e))
    return res

if __name__ == '__main__':
    rows = []
    for p, tdet, tgr in itertools.product([0.25, 0.5, 1.0, 2.0], [0.002, 0.005, 0.01, 0.02, 0.04, 0.08], [0.0, 0.05, 0.1, 0.15, 0.2, 0.3]):
        r = evaluate(p, tdet, tgr)
        rows.append((r['test'][0] + r['snare'][0], p, tdet, tgr, r))
    rows.sort(key=lambda q: q[0])
    for q in rows[:8]:
        r = q[4]
        print(f'p={q[1]:<5} tdet={q[2]*1000:5.1f}ms tgr={q[3]*1000:5.0f}ms | test rms {r["test"][0]:.2f} bias {r["test"][1]:+.2f} | snare rms {r["snare"][0]:.2f} bias {r["snare"][1]:+.2f}')
