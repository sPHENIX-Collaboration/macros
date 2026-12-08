#!/usr/bin/env python3
"""closure2.py <tag>: run-by-run closure of the proposed chain, energy = ADC x C_mu x F(T sector) / TSC (stretch2.C mode 5, <tag>/str5/s_<chunk>_sec.f32).
Run scale = stretch of the calorimeter spectrum (32 sectors summed) against all runs: OHCal 1.6-2.9 GeV, IHCal 0.3-1.0 GeV. Sector spread = rms of the 32 sector scales in a run.
Output <tag>/closure_out.txt, <tag>/closure_runs.txt (run cal scale sector_spread)."""
import numpy as np, glob, sys
tag = sys.argv[1]; WIN = {1: (1.6, 2.9), 0: (0.3, 1.0)}; edges = np.arange(301) * 0.01
def rr(x): x = x[np.isfinite(x)]; return 1.4826 * np.median(np.abs(x - np.median(x)))
def stretch(h, ref, lo, hi):
    cum = np.concatenate([[0], np.cumsum(ref)]); b0, b1 = int(round(lo / 0.01)), int(round(hi / 0.01)); y = h[b0:b1]
    if y.sum() < 500: return np.nan
    gs = np.linspace(0.90, 1.10, 81); c2 = []
    for g in gs:
        m = np.diff(np.interp(edges[b0:b1 + 1] / g, edges, cum)); m = m * y.sum() / m.sum(); c2.append((((y - m) ** 2) / np.maximum(m, 1)).sum())
    c2 = np.array(c2); k = int(np.argmin(c2))
    if k < 2 or k > len(gs) - 3: return np.nan
    a = np.polyfit(gs[k - 2:k + 3], c2[k - 2:k + 3], 2); return -a[1] / (2 * a[0])
runs = []; X = []
for f in sorted(glob.glob('%s/str5/s_??_sec.f32' % tag)):
    r = np.loadtxt(f[:-4] + '.idx', ndmin=1).astype(int); runs += r.tolist(); X.append(np.fromfile(f, np.float32).reshape(len(r), 2, 32, 300))
runs = np.array(runs); X = np.concatenate(X).astype(float); o = np.argsort(runs); runs = runs[o]; X = X[o]
out = open('%s/closure_out.txt' % tag, 'w'); fr = open('%s/closure_runs.txt' % tag, 'w')
def P(s): print(s, flush=True); out.write(s + '\n')
for d, dn in ((1, 'OHCal'), (0, 'IHCal')):
    C = X[:, d].sum(axis=1); ref = C.sum(axis=0); g = 100 * np.log(np.array([stretch(C[i], ref, *WIN[d]) for i in range(len(runs))])); g -= np.nanmedian(g)
    S = X[:, d]; rs = S.sum(axis=0); sg = np.full((len(runs), 32), np.nan)
    for i in range(len(runs)):
        for s in range(32): sg[i, s] = stretch(S[i, s], rs[s], *WIN[d])
    sg = 100 * np.log(sg); sp = np.nanstd(sg - np.nanmean(sg, axis=1)[:, None], axis=1)
    for i in range(len(runs)): fr.write('%d %d %.4f %.4f\n' % (runs[i], d, g[i], sp[i]))
    k = np.isfinite(g); P('%s %s: runs %d, run scale rms %.3f%% robust %.3f%%, within 1%% %.1f%%, within 0.5%% %.1f%%, sector spread inside a run (median) %.2f%%, runs beyond 1%%: %s' % (tag, dn, k.sum(), np.nanstd(g), rr(g), 100 * (np.abs(g[k]) < 1).mean(), 100 * (np.abs(g[k]) < 0.5).mean(), np.nanmedian(sp), [int(r) for r in runs[k & (np.abs(g) > 1)]][:20]))
out.close(); fr.close()
