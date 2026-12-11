#!/usr/bin/env python3
"""mkB.py <ds> (2026-12-06): tag v20261206 = tag v20261205 with three changes from the tower-status recheck (btcheck.py):
 1. IHCal cable-swap indexing (coresoftware 11a3dc7b8, CaloTowerBuilder, default on from ana.588): all productions are to be redone with the fix, so every
    dataset gets the fixed indexing. pp24 and AA24 already have it (TSC from the ana588 new production). AA25, pp25, OO (TSC and states from spectra
    before the fix): the entries of the five pairs (10,18)(10,19) (10,60)(10,61) (10,62)(10,63) (13,60)(13,61) (13,62)(13,63) are exchanged, calib and status.
 2. IHCal (10,18) and (10,19): status 3 (unclear) in every dataset, as in AA24 (counts 0 and 21x the ring in pp24, (10,19) 1.4-1.8x in the others).
 3. Per-run dead towers in every dataset: status 1 where the tower has counts below 5% of its ring median in that run (ring median >= 200), measured runs only
    (runs without a collision measurement keep the dataset status). Flags from spectra before the fix are moved to the fixed indexing; for the eight other
    swap-pair towers a flag is set on both partners.
Input cdbfiles/v20261205/<ds>/table.txt, output cdbfilesB_20261206/<ds>/table.txt (paths to cdbfilesB_20261206) and make_out.txt."""
import numpy as np, sys, os
N = '/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod'; OUT = N + '/cdbfilesB_20261206'
ds = sys.argv[1]
NPZ = {'pp24': N + '/tsc/tg4/status_pp24.npz', 'AA24': N + '/tsc/tg4/status_AA24.npz', 'AA25': N + '/tsc/status_aa25.npz', 'pp25': N + '/tsc/tg4/status_pp25.npz', 'OO': N + '/tsc/tg4/status_OO.npz'}
SWAP_FILES = ds in ('AA25', 'pp25', 'OO')            # file constants in the indexing before the fix
SWAP_NPZ = ds in ('AA25', 'pp25', 'OO', 'pp24')      # per-run spectra of the state search before the fix (AA24 from the ana588 production)
PAIRS = [(10, 18, 19), (10, 60, 61), (10, 62, 63), (13, 60, 61), (13, 62, 63)]
perm = np.arange(1536)
for e, a, b in PAIRS: perm[e * 64 + a], perm[e * 64 + b] = e * 64 + b, e * 64 + a
other8 = [e * 64 + x for e, a, b in PAIRS[1:] for x in (a, b)]
eta = np.arange(1536) // 64
z = np.load(NPZ[ds]); runs = z['runs']; n = z['counts'][:, 0 if True else 0].astype(float)
dead = {}
for c in (0, 1):
    nc = z['counts'][:, c].astype(float)
    rm = np.array([[np.median(nc[i, eta == e]) for e in range(24)] for i in range(len(runs))])[:, eta]
    d = (rm >= 200) & (nc < 0.05 * rm)
    if c == 0 and SWAP_NPZ:
        d = d[:, perm]
        for t in other8:
            p = perm[t]; both = d[:, t] | d[:, p]; d[:, t] = both; d[:, p] = both
    dead[c] = {int(r): d[i] for i, r in enumerate(runs)}
os.makedirs('%s/%s/calib' % (OUT, ds), exist_ok=True); os.makedirs('%s/%s/status' % (OUT, ds), exist_ok=True)
tab = open('%s/%s/table.txt' % (OUT, ds), 'w'); cnt = {'swap_rows': 0, 'mask_1018': 0, 'dead_new': {0: 0, 1: 0}, 'rows': 0}
for l in open('%s/cdbfiles/v20261205/%s/table.txt' % (N, ds)):
    w = l.split(); kind, det, run = w[0], w[1], int(w[2]); head = w[:6]; path = w[6]; v = w[7:]; assert len(v) == 1536
    c = 0 if det == 'HCALIN' else 1
    path = path.replace(N + '/cdbfilesA_20261205/', OUT + '/')
    path = path.replace(N + '/cdbfiles/%s/' % ds, OUT + '/%s/' % ds)   # 2026-12-06: AA25 rows of v20261205 point to cdbfiles/AA25 (v20261203), keep them out of it
    if c == 0 and SWAP_FILES: v = [v[perm[i]] for i in range(1536)]; cnt['swap_rows'] += 1
    if kind == 'S':
        s = np.array(v, int)
        if c == 0:
            for t in (10 * 64 + 18, 10 * 64 + 19):
                if s[t] == 0: s[t] = 3; cnt['mask_1018'] += 1
        if run in dead[c]:
            new = dead[c][run] & (s != 1); s[new] = 1; cnt['dead_new'][c] += int(new.sum())
        v = ['%d' % x for x in s]
    tab.write(' '.join(head + [path] + v) + '\n'); cnt['rows'] += 1
tab.close()
msg = '%s v20261206: rows %d, IHCal rows with the pair exchange %d, (10,18)/(10,19) set to 3 in %d tower-runs, new per-run dead tower-runs IHCal %d OHCal %d (files swapped %s, state spectra swapped %s)' % (
    ds, cnt['rows'], cnt['swap_rows'], cnt['mask_1018'], cnt['dead_new'][0], cnt['dead_new'][1], SWAP_FILES, SWAP_NPZ)
print(msg); open('%s/%s/make_out.txt' % (OUT, ds), 'w').write(msg + '\n')
