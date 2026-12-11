#!/usr/bin/env python3
"""mkC.py <ds> (2026-12-06 night): tag v20261207 = tag v20261206 with one change, the per-run 'unclear' flag (status 3, gain off its level by more than 10%)
is taken only from runs with enough collision statistics.
 Found 2026-12-06: in runs with few counts per tower the per-run gain is biased up and wider (Au+Au 2024 OHCal median gain/level 1.07 and 41% of the towers
 flagged at 200-1500 counts, 0.998 and 0.06% above 8000 counts), so the 10% cut flags statistical tails, not towers.
 Rule: for each calorimeter, a well-measured run has a median of at least 8000 counts per tower (and is a measured run of the state search). A run takes the
 unclear flags of itself if it is well measured, otherwise of the nearest well-measured run (as runs without a measurement already did).
 Unchanged: dead flags (status 1, dataset and per-run), IHCal (10,18)/(10,19) status 3, the pair exchange, every calibration file.
 Only Au+Au 2024 and Au+Au 2025 have per-run unclear flags; p+p 2024, p+p 2025, O+O are identical to v20261206 (symlinked).
Input cdbfilesB_20261206/<ds>/table.txt (S rows), output cdbfilesC_20261207/<ds>/table_status.txt and make_out.txt."""
import numpy as np, sys, os
N = '/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod'; B = N + '/cdbfilesB_20261206'; OUT = N + '/cdbfilesC_20261207'
ds = sys.argv[1]; MINC = 8000
NPZ = {'AA24': N + '/tsc/tg4/status_AA24.npz', 'AA25': N + '/tsc/status_aa25.npz'}
SWAP_NPZ = ds == 'AA25'                               # AA25 state spectra are from the production before the swap fix, as in mkB.py
PAIRS = [(10, 18, 19), (10, 60, 61), (10, 62, 63), (13, 60, 61), (13, 62, 63)]
perm = np.arange(1536)
for e, a, b in PAIRS: perm[e * 64 + a], perm[e * 64 + b] = e * 64 + b, e * 64 + a
keep3 = np.zeros(1536, bool); keep3[10 * 64 + 18] = keep3[10 * 64 + 19] = True
z = np.load(NPZ[ds]); runs = z['runs']; St = z['status']; C = z['counts']
meas = ((C >= 200).mean(axis=2) > 0.5).all(axis=1)
unc = {}; good = {}
for c in (0, 1):
    u = St[:, c, :] == 2
    if c == 0 and SWAP_NPZ: u = u[:, perm]
    unc[c] = u
    good[c] = np.nonzero(meas & (np.median(C[:, c], axis=1) >= MINC))[0]
f = B + '/%s/table.txt' % ds
if ds == 'AA25' and not os.path.exists(B + '/AA25/table_pathsCdbfilesAA25.txt'): f = B + '/AA25/table.txt'   # before the path fix the values are the same
if ds == 'AA25' and os.path.exists(B + '/AA25/table_pathsCdbfilesAA25.txt'): f = B + '/AA25/table_pathsCdbfilesAA25.txt'
os.makedirs('%s/%s/status' % (OUT, ds), exist_ok=True)
tab = open('%s/%s/table_status.txt' % (OUT, ds), 'w'); cnt = {c: [0, 0, 0] for c in (0, 1)}; nown = {0: 0, 1: 0}; rows = 0
for l in open(f):
    if l[0] != 'S': continue
    w = l.split(); det, run = w[1], int(w[2]); c = 0 if det == 'HCALIN' else 1
    s = np.array(w[7:], int); assert len(s) == 1536
    old3 = int(((s == 3) & ~keep3).sum())
    s[(s == 3) & ~keep3] = 0
    g = good[c]; i = g[np.argmin(np.abs(runs[g] - run))]; nown[c] += int(runs[i] == run)
    new = unc[c][i] & (s == 0); s[new] = 3
    cnt[c][0] += old3; cnt[c][1] += int(new.sum()); cnt[c][2] += 1
    path = '%s/%s/status/%s_BadTowerMap_%d.root' % (OUT, ds, det, run)
    tab.write(' '.join(w[:6] + [path] + ['%d' % x for x in s]) + '\n'); rows += 1
tab.close()
msg = []
for c, dn in ((1, 'OHCal'), (0, 'IHCal')):
    msg.append('%s %s v20261207: well-measured runs (>= %d counts per tower) %d of %d measured, file runs %d (%d with their own flags), unclear tower-runs %d -> %d, mean unclear fraction %.3f%% -> %.3f%%'
               % (ds, dn, MINC, len(good[c]), int(meas.sum()), cnt[c][2], nown[c], cnt[c][0], cnt[c][1], 100 * cnt[c][0] / (1536 * cnt[c][2]), 100 * cnt[c][1] / (1536 * cnt[c][2])))
msg = '\n'.join(msg + ['rows %d, input %s' % (rows, f)]); print(msg); open('%s/%s/make_out.txt' % (OUT, ds), 'w').write(msg + '\n')
