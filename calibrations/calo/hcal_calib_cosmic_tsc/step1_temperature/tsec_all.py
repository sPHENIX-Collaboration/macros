#!/usr/bin/env python3
"""tsec_all.py: sector temperature of every physics run (all datasets) from hb_tow_all_<k>.csv (run, det 0=OHCal 1=IHCal, channel, n, T). Same definition as tsc/tsec.py.
Output tsec_all.txt: run hb_det T_calorimeter n_sensors then 32 sector temperatures."""
import numpy as np, glob
cm = np.loadtxt('../chain/p1/u16/chmap.txt', dtype=int); ch2t = np.zeros(1536, int); ch2t[cm[:, 0]] = cm[:, 1] * 64 + cm[:, 2]; tw = np.arange(1536); sec = (tw % 64) // 4 + 16 * ((tw // 64) // 12)
o = open('tsec_all.txt', 'w'); n = 0
for f in sorted(glob.glob('hb_tow_all_?.csv')):
    hb = np.genfromtxt(f, delimiter=',')
    for d in (0, 1):
        h = hb[(hb[:, 1] == d) & (hb[:, 2] < 1536)]; h = h[np.argsort(h[:, 0], kind='stable')]; runs, start = np.unique(h[:, 0], return_index=True); start = list(start) + [len(h)]
        for i, r in enumerate(runs):
            q = h[start[i]:start[i + 1]]; t = np.full(1536, np.nan); t[ch2t[q[:, 2].astype(int)]] = q[:, 4]; t[(t < 10) | (t > 32)] = np.nan; ng = int(np.isfinite(t).sum())
            if ng < 500: continue
            tc = np.nanmedian(t); ts = [np.nanmedian(t[sec == s]) if np.isfinite(t[sec == s]).sum() >= 8 else tc for s in range(32)]
            o.write('%d %d %.3f %d ' % (r, d, tc, ng) + ' '.join('%.3f' % v for v in ts) + '\n'); n += 1
o.close(); print('tsec_all rows', n)
