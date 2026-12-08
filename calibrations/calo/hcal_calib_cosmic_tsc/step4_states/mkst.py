#!/usr/bin/env python3
"""mkst.py (2026-12-07): states5/<ds>.npz -> tsc/ds/st_<tag>.txt for stretch3.C, 'cal tower run state' for every run of the chunk lists of the tag (state 1 low, 2 unclear),
in the labels of the spectra (pp25, OO, AA25 spectra are from before the IHCal swap fix: labels exchanged back). A run without a measurement takes the nearest measured run."""
import numpy as np, glob
N = '/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod'; W = N + '/tsc/ds'
PAIRS = [(10, 18, 19), (10, 60, 61), (10, 62, 63), (13, 60, 61), (13, 62, 63)]; perm = np.arange(1536)
for e, a, b in PAIRS: perm[e * 64 + a], perm[e * 64 + b] = e * 64 + b, e * 64 + a
for ds, tag, pre, ch in (('pp24', 'PP24S', 0, W + '/PP24A/chunk_??.txt'), ('AA24', 'AA24S', 0, W + '/AA24A/chunk_??.txt'), ('pp25', 'PP25S', 1, W + '/PP25A/chunk_??.txt'), ('OO', 'OOS', 1, W + '/OOA/chunk_??.txt'), ('AA25', 'AA25S', 1, N + '/physT/chunk_??.txt')):
    z = np.load('%s/states5/%s.npz' % (N, ds)); mr = z['runs']; S = z['state'].copy()
    if pre: S[:, 0] = S[:, 0][:, perm]
    runs = sorted(int(x) for f in glob.glob(ch) for x in open(f).read().split()); o = open('%s/st_%s.txt' % (W, tag), 'w'); n = [0, 0]
    for r in runs:
        i = int(np.argmin(np.abs(mr - r)))
        for c in (0, 1):
            for t in np.nonzero(S[i, c])[0]: o.write('%d %d %d %d\n' % (c, t, r, S[i, c, t])); n[S[i, c, t] - 1] += 1
    o.close(); print('%s: %d runs, low tower-runs %d, unclear %d' % (tag, len(runs), n[0], n[1]))
