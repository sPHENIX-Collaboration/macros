#!/usr/bin/env python3
"""xfer.py A B [dirA dirB]: energy scale of dataset B against dataset A after the full chain (C_mu x F(T sector) / TSC), same collision system.
Input: per-run sector spectra written by the closure pass (<tag>/str5/s_*_sec.f32, Au+Au 2025: ../str5/s_*_sec.f32). Sum over all runs and the 32 sectors, then stretch B onto A.
Windows OHCal 1.6-2.9 GeV, IHCal 0.3-1.0 GeV, and in addition by sector (rms of the 32 sector ratios). Output appended to xfer_out.txt."""
import numpy as np, glob, sys
A, B = sys.argv[1], sys.argv[2]; DA = sys.argv[3] if len(sys.argv) > 3 else A; DB = sys.argv[4] if len(sys.argv) > 4 else B; RMIN = int(sys.argv[5]) if len(sys.argv) > 5 else 0   # runs of A below RMIN left out
WIN = {1: (1.6, 2.9), 0: (0.3, 1.0)}; edges = np.arange(301) * 0.01
def load(d, rmin=0):
    X = None
    for f in glob.glob('%s/str5/s_*_sec.f32' % d):
        r = np.loadtxt(f[:-4] + '.idx', ndmin=1); a = np.fromfile(f, np.float32).reshape(-1, 2, 32, 300).astype(float)[r >= rmin].sum(axis=0); X = a if X is None else X + a
    return X
def stretch(h, ref, lo, hi):
    cum = np.concatenate([[0], np.cumsum(ref)]); b0, b1 = int(round(lo / 0.01)), int(round(hi / 0.01)); y = h[b0:b1]; gs = np.linspace(0.90, 1.10, 201); c2 = []
    for g in gs:
        m = np.diff(np.interp(edges[b0:b1 + 1] / g, edges, cum)); m = m * y.sum() / m.sum(); c2.append((((y - m) ** 2) / np.maximum(m, 1)).sum())
    c2 = np.array(c2); k = int(np.clip(np.argmin(c2), 2, len(gs) - 3)); a = np.polyfit(gs[k - 2:k + 3], c2[k - 2:k + 3], 2); return -a[1] / (2 * a[0])
XA = load(DA, RMIN); XB = load(DB); o = open('xfer_out.txt', 'a')
for d, dn in ((1, 'OHCal'), (0, 'IHCal')):
    g = 100 * (stretch(XB[d].sum(axis=0), XA[d].sum(axis=0), *WIN[d]) - 1); gs = np.array([100 * (stretch(XB[d, s], XA[d, s], *WIN[d]) - 1) for s in range(32)])
    s = '%s against %s, %s: energy scale %+.2f%%, sector by sector rms %.2f%% (window %.1f-%.1f GeV)' % (B, A, dn, g, gs.std(), *WIN[d]); print(s); o.write(s + '\n')
o.close()
