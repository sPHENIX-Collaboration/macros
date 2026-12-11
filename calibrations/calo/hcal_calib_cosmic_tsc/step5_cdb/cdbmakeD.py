#!/usr/bin/env python3
"""cdbmakeD.py [ds ...] (2026-12-07): tables of tag v20261208 = tag v20261207 with three changes asked for at the Calo Calib meeting of 2026-12-07.
 1. Half-height towers, all five datasets (p+p included): the state of each tower in each run from collisions (states5.py, two levels a factor 2 apart),
    and the constant of a low-state run is exactly 2 x the high-state constant. The TSC is refitted on spectra with the low-state runs scaled by 2
    (stretch3.C, refitS.sh, tsc_table_<tag>S.txt), so the ring normalization no longer contains a tower at half height.
      GeV per ADC (tower t, run r) = C_mu(t, period, 21 C) x exp(a (T_region(r) - 21 C)) / TSC(t, block of r) x (2 if t is in the low state in r)
 2. IHCal (10,18) and (10,19) recovered: status 0 unless dead in the run (Au+Au 2024 spectra made again without the global bad-tower map, allseg/aa24u).
 3. Proposed global bad-tower maps per dataset (towers flagged in every run of the dataset), to replace HCALIN_GlobalBadTowerMap 54128-54974.
 Status: the rows of v20261207, except (a) the pair above, (b) towers with a low or unclear state in the dataset: unclear (3) only where states5 says so.
 Runs, period, T_from_run as in v20261207 (rows of its tables). pp25, OO, AA25: TSC from spectra before the IHCal swap fix, the five pairs exchanged as in v20261206.
Output cdbfilesD_20261208/<ds>/table.txt (C and S rows), table_global.txt, make_out.txt."""
import numpy as np, sys, os
N = '/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod'; OUT = N + '/cdbfilesD_20261208'; B = N + '/cdbfilesB_20261206'; C7 = N + '/cdbfilesC_20261207'
A = {0: 0.0361, 1: 0.0370}; DN = {0: 'HCALIN', 1: 'HCALOUT'}; CI = {'HCALIN': 0, 'HCALOUT': 1}
DS = {'pp24': (0, [47749, 49250, 51280, 52290, 52810, 53430], 'PP24S', (47287, 53880), 0), 'AA24': (1, [54500], 'AA24S', (54128, 54974), 0),
      'AA25': (2, [68224, 69272, 73817, 75268, 77680, 78101], 'AA25S', (66484, 79150), 1), 'pp25': (3, [80000, 80600, 81200], 'PP25S', (79269, 81668), 1), 'OO': (4, [82550], 'OOS', (82374, 82703), 1)}
PAIRS = [(10, 18, 19), (10, 60, 61), (10, 62, 63), (13, 60, 61), (13, 62, 63)]; perm = np.arange(1536)
for e_, a_, b_ in PAIRS: perm[e_ * 64 + a_], perm[e_ * 64 + b_] = e_ * 64 + b_, e_ * 64 + a_
e = np.repeat(np.arange(24), 64); p = np.tile(np.arange(64), 24); sec = p // 4 + 16 * (e // 12); PAIR = [10 * 64 + 18, 10 * 64 + 19]
cmu = {}
for d in (0, 1):
    v = np.zeros((5, 1536))
    for l in open(N + '/prop/cmu_%s.txt' % DN[d]):
        if l[0] == '#': continue
        w = l.split(); t = int(w[0]) * 64 + int(w[1])
        for k in range(5): v[k, t] = float(w[2 + 3 * k])
    cmu[d] = v
ts = {0: {}, 1: {}}
for l in open(N + '/physT/tsec_all.txt'):
    w = l.split(); ts[1 if w[1] == '0' else 0][int(w[0])] = np.array(w[4:36], float)
for ds in (sys.argv[1:] or list(DS)):
    icm, ED, stag, (r0, r1), pre = DS[ds]; os.makedirs('%s/%s/calib' % (OUT, ds), exist_ok=True); os.makedirs('%s/%s/status' % (OUT, ds), exist_ok=True); os.makedirs('%s/%s/global' % (OUT, ds), exist_ok=True)
    tsc = {}
    for l in open('%s/tsc/ds/tsc_table_%s.txt' % (N, stag)):
        if l[0] == '#': continue
        w = l.split(); tsc[(int(w[0]), int(w[1]) - 1)] = np.array(w[2:], float)
    z = np.load('%s/states5/%s.npz' % (N, ds)); mr = z['runs']; S5 = z['state']; cnt = z['counts'].astype(float)
    swd = {c: ((S5[:, c] > 0).any(axis=0)) for c in (0, 1)}
    # v20261207 rows: calibration from cdbfilesB (unchanged in v20261207), status from cdbfilesC for Au+Au
    oldC = {}; oldS = {}; head = {}
    fB = B + '/%s/table.txt' % ds
    if ds == 'AA25' and os.path.exists(B + '/AA25/table_pathsCdbfilesAA25.txt'): pass
    for l in open(fB):
        w = l.split(); k = (CI[w[1]], int(w[2]))
        if w[0] == 'C': oldC[k] = np.array(w[7:], float); head[k] = w[:6]
        else: oldS[k] = np.array(w[7:], int)
    if ds in ('AA24', 'AA25'):
        for l in open(C7 + '/%s/table_status.txt' % ds):
            w = l.split(); oldS[(CI[w[1]], int(w[2]))] = np.array(w[7:], int)
    runs = sorted(set(r for (_, r) in oldC)); blk = np.digitize(runs, ED)
    tab = open('%s/%s/table.txt' % (OUT, ds), 'w'); o = open('%s/%s/make_out.txt' % (OUT, ds), 'w'); allS = {0: [], 1: []}; rat = {0: [], 1: []}; nlow = {0: 0, 1: 0}; nunc = {0: 0, 1: 0}; npair = [0, 0]; nreset = {0: 0, 1: 0}
    def P(s): print(s); o.write(s + '\n')
    for r, j in zip(runs, blk):
        i5 = int(np.argmin(np.abs(mr - r)))
        for c in (0, 1):
            hd = head[(c, r)]; tfrom = int(hd[5]); T = ts[c][tfrom][sec]; tb = tsc[(c, j)].copy(); tb[(tb <= 0) | ~np.isfinite(tb)] = 1.0
            q = cmu[c][icm] / tb; q[cmu[c][icm] <= 0] = 0.0
            if pre and c == 0: q = q[perm]
            st = S5[i5, c]; v = q * np.exp(A[c] * (T - 21.0)) * np.where(st == 1, 2.0, 1.0); nlow[c] += int((st == 1).sum())
            s = oldS[(c, r)].copy()
            m = swd[c] & (s == 3); nreset[c] += int(m.sum()); s[m] = 0; m = (st == 2) & (s == 0); s[m] = 3; nunc[c] += int(m.sum())
            if c == 0:
                rm = np.median(cnt[i5, 0][e == 10])
                for t in PAIR:
                    if s[t] in (1, 3): s[t] = 0; npair[0] += 1   # v20261207 had the pair masked: 3 (unclear), or 1 from older spectra (p+p 2024 (10,19) in 797 runs, Au+Au 2024 under the CDB global map). Dead only by the counts below.
                    if mr[i5] == r and rm >= 200 and cnt[i5, 0, t] < 0.05 * rm and s[t] == 0: s[t] = 1; npair[1] += 1
            allS[c].append(s); ov = oldC[(c, r)]; rat[c].append(np.where((ov > 0) & (v > 0), v / np.where(ov > 0, ov, 1), np.nan))
            tab.write('C %s %d %d %s %d %s/%s/calib/%s_calib_ADC_to_ETower_%d.root ' % (DN[c], r, icm, hd[4], tfrom, OUT, ds, DN[c], r) + ' '.join('%.7g' % x for x in v) + '\n')
            tab.write('S %s %d %d %s %d %s/%s/status/%s_BadTowerMap_%d.root ' % (DN[c], r, icm, hd[4], tfrom, OUT, ds, DN[c], r) + ' '.join('%d' % x for x in s) + '\n')
    tab.close(); tg = open('%s/%s/table_global.txt' % (OUT, ds), 'w')
    P('==== %s v20261208: runs %d (%d-%d), TSC %s, IHCal pair status 3 -> 0 in %d tower-runs, dead in the run %d' % (ds, len(runs), runs[0], runs[-1], stag, npair[0], npair[1]))
    for c in (1, 0):
        Sm = np.array(allS[c]); R = np.array(rat[c]); g = (Sm > 0).all(axis=0); gs = np.where(g, Sm.max(axis=0), 0)
        tg.write('S %s %d %d 0 %d %s/%s/global/%s_GlobalBadTowerMap_%d-%d.root ' % (DN[c], r0, icm, r1, OUT, ds, DN[c], r0, r1) + ' '.join('%d' % x for x in gs) + '\n')
        med = np.nanmedian(R, axis=0); ch = np.nonzero(np.abs(med - 1) > 0.005)[0]; ringm = np.array([np.nanmedian(med[(e == k) & ~swd[c]]) for k in range(24)])
        P('-- %s: low-state tower-runs %d, unclear (3) from the states %d, old unclear flags of state towers removed %d, masked fraction %.3f%% (v20261207 rows %.3f%%), global map towers %d: %s' % (
            DN[c], nlow[c], nunc[c], nreset[c], 100. * (Sm > 0).mean(), 100. * np.mean([(oldS[(c, r)] > 0).mean() for r in runs]), int(g.sum()), ' '.join('(%d,%d)' % (t // 64, t % 64) for t in np.nonzero(g)[0][:120])))
        P('   new / v20261207 constant: tower-runs within 0.1%% %.2f%%, within 0.5%% %.2f%%, beyond 2%% %.3f%%; ring medians (towers without states) off 1 by more than 0.3%%: %s' % (
            100 * np.nanmean(np.abs(R - 1) < 0.001), 100 * np.nanmean(np.abs(R - 1) < 0.005), 100 * np.nanmean(np.abs(R - 1) > 0.02), ' '.join('ring %d %+.2f%%' % (k, 100 * (ringm[k] - 1)) for k in range(24) if abs(ringm[k] - 1) > 0.003)))
        P('   towers whose median new / old differs from their ring by more than 0.5%%: ' + ' '.join('(%d,%d) %.3f' % (t // 64, t % 64, med[t] / ringm[e[t]]) for t in ch if abs(med[t] / ringm[e[t]] - 1) > 0.005))
        for t in np.nonzero(swd[c])[0]:
            x = R[:, t]; x = x[np.isfinite(x)]
            if len(x): P('   state tower (%d,%d): new / old min %.3f median %.3f max %.3f' % (t // 64, t % 64, x.min(), np.median(x), x.max()))
    tg.close(); o.close()
