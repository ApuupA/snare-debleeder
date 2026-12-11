import sys, json
sys.path.insert(0, 'tools')
import numpy as np
from wavio import read_wav
from extract_gain import gain_track, SR

x = read_wav('test-signals/SnareDebleeder_TestSignal_48k_f32.wav')[0][:, 0]
m = json.load(open('test-signals/SnareDebleeder_TestSignal_manifest.json'))
E = [q for q in m['sections'] if q['name'] == 'E_timing_4k'][0]
a, b = E['start'] - SR // 2, E['start'] + E['length']
y0 = read_wav('test-signals/Saturn_TestSignal_0.0.wav')[0][a:b, 0]

def curve(L, T=-12.0, W=12.0):
    return np.where(L > T + W / 2, 0.0, np.where(L < T - W / 2, L - T, -(T + W / 2 - L) ** 2 / (2 * W)))

HOP = 6
traj = {}
for d in ['m0.5', 'm1.0']:
    y = read_wav(f'test-signals/Saturn_TestSignal_{d}.wav')[0][a:b, 0]
    c, g, k = gain_track(x[a:b], y, y0, win=24, hop=HOP)
    gd = 20 * np.log10(np.clip(np.abs(g), 1e-5, None))
    c = c + a
    for i in [2, 5, 7, 12]:  # release steps
        t0 = E['steps'][i]['start']
        sel = (c >= t0 + 48) & (c < t0 + int(0.95 * SR))
        hi, lo = E['steps'][i - 1]['level_db'], E['steps'][i]['level_db']
        pre = gd[(c > t0 - 2400) & (c < t0 - 240)].mean()
        traj[(d, hi, lo)] = ((c[sel] - t0) / SR, gd[sel], pre)

def model(t, hi, lo, dep, p, tau, tau2, R=36.0):
    # detector smoothed in u = amp**p domain (p->0 == dB domain), instant attack
    if p < 1e-3:
        L = lo + (hi - lo) * np.exp(-t / tau)
    else:
        uh, ul = 10 ** (p * hi / 20), 10 ** (p * lo / 20)
        L = 20 / p * np.log10(ul + (uh - ul) * np.exp(-t / tau))
    gr = dep * np.maximum(curve(L), -R)
    if tau2 > 0:  # extra one-pole on gain reduction (dB), release only
        dt = np.diff(t, prepend=t[0])
        out = np.empty_like(gr); s = dep * max(curve(np.array(hi)), -R)
        for i in range(len(gr)):
            a_ = np.exp(-dt[i] / tau2)
            s = gr[i] if gr[i] > s else a_ * s + (1 - a_) * gr[i]
            out[i] = s
        gr = out
    return gr

def err(params):
    p, tau, tau2 = params
    e = []
    for (d, hi, lo), (t, meas, pre) in traj.items():
        dep = 0.5 if d == 'm0.5' else 1.0
        mdl = model(t, hi, lo, dep, p, tau, tau2)
        off = pre - dep * curve(np.array(float(hi)))  # tiny constant offset per run
        e.append((mdl + off - meas) ** 2)
    return np.sqrt(np.mean(np.concatenate(e)))

results = []
for p in [0.0, 0.1, 0.2, 0.3, 0.5, 0.75, 1.0]:
    for tau in np.geomspace(0.02, 0.5, 40):
        results.append((err((p, tau, 0)), p, tau, 0))
results.sort()
print('no gain smoothing, best:', [tuple(np.round(r, 4)) for r in results[:3]])
best = results[0]
res2 = []
for p in [0.0, 0.1, 0.2, 0.3, 0.5, 1.0]:
    for tau in np.geomspace(0.02, 0.4, 16):
        for tau2 in [0.01, 0.02, 0.04, 0.06, 0.1, 0.15]:
            res2.append((err((p, tau, tau2)), p, tau, tau2))
res2.sort()
print('with gain smoothing, best:', [tuple(np.round(r, 4)) for r in res2[:3]])
bp = res2[0][1:] if res2[0][0] < best[0] else best[1:]
print('chosen', bp)
for key, (t, meas, pre) in traj.items():
    dep = 0.5 if key[0] == 'm0.5' else 1.0
    mdl = model(t, key[1], key[2], dep, *bp) + pre - dep * curve(np.array(float(key[1])))
    idx = [np.argmin(np.abs(t - q)) for q in (0.01, 0.05, 0.1, 0.2, 0.3, 0.5, 0.8)]
    print(key, ' '.join(f'{meas[i]:6.1f}/{mdl[i]:6.1f}' for i in idx))
