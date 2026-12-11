import sys, json
sys.path.insert(0, 'tools')
import numpy as np
from wavio import read_wav
import debleeder_model as M
SR = 48000

def band_env_db(y, win=480):  # 10 ms RMS of the >1k part
    _, hp = M.split(y)
    c = np.cumsum(np.r_[0, hp ** 2]); e = np.sqrt((c[win:] - c[:-win]) / win)
    return 20 * np.log10(e[::120] + 1e-9)

def compare(src, prefix, settings, sl=slice(None), kw={}):
    x = read_wav(src)[0][sl, 0]
    lp, hp = M.split(x)
    gr = M.gain_reduction_db(hp, **kw)
    y0 = read_wav(f'{prefix}0.0.wav')[0][sl, 0]
    k = np.dot(y0, x) / np.dot(x, x)
    e0 = band_env_db(y0)
    rows = []
    for s in settings:
        d = float(s[1:])
        ys = read_wav(f'{prefix}{s}.wav')[0][sl, 0]
        ym = k * (lp + hp * 10 ** (d * gr / 20))
        es, em = band_env_db(ys), band_env_db(ym)
        act = e0 > (e0.max() - 50)  # ignore silence
        diff = (em - es)[act]
        dsat = (es - e0)[act]
        rows.append((s, np.median(dsat), np.sqrt(np.mean(diff ** 2)), np.percentile(np.abs(diff), 90)))
    return rows

if __name__ == '__main__':
    kw = {}
    if len(sys.argv) > 1:
        p, td, tg = map(float, sys.argv[1:4]); kw = dict(p=p, tau_det=td, tau_gr=tg)
    print('setting  medianSaturnGR  modelErrRMS  modelErr90%   (dB, >1k band, 10 ms env)')
    print('-- test signal')
    for r in compare('test-signals/SnareDebleeder_TestSignal_48k_f32.wav', 'test-signals/Saturn_TestSignal_', ['m0.3', 'm0.6', 'm1.0'], kw=kw):
        print('  %-6s %8.2f %10.2f %10.2f' % r)
    print('-- real snare')
    for r in compare('test-signals/Snare.wav', 'test-signals/Saturn_Snare_', ['m0.3', 'm0.6', 'm1.0'], sl=slice(0, 108 * SR), kw=kw):
        print('  %-6s %8.2f %10.2f %10.2f' % r)
