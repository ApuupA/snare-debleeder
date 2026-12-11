"""Compare the compiled plugin DSP (RenderTool output) with Saturn 2 exports and the Python model."""
import sys
sys.path.insert(0, 'tools'); sys.path.insert(0, 'analysis')
import numpy as np
from wavio import read_wav
import debleeder_model as M
from validate import band_env_db
SR = 48000

for name, src, prefix, n in [('snare', 'test-signals/Snare.wav', 'test-signals/Saturn_Snare_', 108 * SR),
                             ('test', 'test-signals/SnareDebleeder_TestSignal_48k_f32.wav', 'test-signals/Saturn_TestSignal_', None)]:
    x = read_wav(src)[0][:n, 0]
    y0 = read_wav(prefix + '0.0.wav')[0][:n, 0]
    k = np.dot(y0, x) / np.dot(x, x)
    act = band_env_db(y0) > band_env_db(y0).max() - 50
    lp, hp = M.split(x)
    gr = M.gain_reduction_db(x)
    tag = 'Snare' if name == 'snare' else 'Test'
    p0 = read_wav(f'analysis/plugin_renders/Plugin_{tag}_0.0.wav')[0][:n, 0]
    print(f'== {name}: plugin at 0% vs input: max abs diff {np.max(np.abs(p0 - x)):.2e} '
          f'(null {20*np.log10(np.sqrt(np.mean((p0-x)**2))/np.sqrt(np.mean(x**2))+1e-20):.1f} dB)')
    for a in ['0.3', '0.5', '1.0']:
        p = read_wav(f'analysis/plugin_renders/Plugin_{tag}_{a}.wav')[0][:n, 0]
        sat = read_wav(f'{prefix}m{a}.wav')[0][:n, 0]
        mdl = lp + hp * 10 ** (float(a) * gr / 20)
        e_sat = (band_env_db(k * p) - band_env_db(sat))[act]
        e_mdl = (band_env_db(p) - band_env_db(mdl))[act]
        null_mdl = 20 * np.log10(np.sqrt(np.mean((p - mdl) ** 2)) / np.sqrt(np.mean(mdl ** 2)))
        print(f'  amount {a}: vs Saturn  rms {np.sqrt(np.mean(e_sat**2)):.2f} dB  bias {np.mean(e_sat):+.2f} dB   |  '
              f'vs Python model rms {np.sqrt(np.mean(e_mdl**2)):.3f} dB, null {null_mdl:.1f} dB')
