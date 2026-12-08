#!/usr/bin/env python3
"""cdbmake.py [tag ...]: per-run HCal CDB tables of the proposal (2026-12-02), one energy calibration and one tower status per run and calorimeter.
  GeV per ADC (tower t, run r) = C_mu(t, period of the dataset, 21 C) x exp(a (T_sector(r) - 21 C)) / TSC(t, r)
    a = 0.0370 (OHCal), 0.0361 (IHCal) per C; T_sector = median of the 48 sensors of the tower's sector in run r (physT/tsec_all.txt), sector = iphi/4 + 16 (ieta/12)
    TSC(t, r) = TSC of the tower in the block of run r (clock-phase period in Au+Au 2025, one per dataset otherwise)
                x, for towers with two gain levels in collisions, g_state(r) / <g_state> of the block (counts weighted): the half-height state run by run
  status (CaloTowerStatus field 'status', 0 good, 1 dead, 3 unclear): 1 = dead for the whole dataset (summed counts below 5% of the ring median), and in Au+Au also no counts in the run (N < 200);
    3 = gain off its level by more than 10% in the run (Au+Au only). One p+p run has too few counts per tower for per-run states.
  half-height factor only for towers whose two levels differ by 1.8 to 2.6 (Au+Au, O+O); p+p keeps the dataset TSC for them.
    Runs without a state measurement take the states (half-height and status) of the nearest measured run (fixed 2026-12-02 after the read-back).
Runs = DST_CALOFITTING runs in the FileCatalog (calofitting_runs.txt) and all runs of the group's good-run list of the dataset.
Inputs: ../prop/cmu_HCAL{IN,OUT}.txt, TSC tables, ../physT/tsec_all.txt, ../tsc/status_aa25.npz, ../tsc/tg4/status_<tag>.npz.
Output: <tag>/table.txt rows 'C|S det run icm Tmean_sector T_from_run out_file v[1536]' (v in ieta*64+iphi order), <tag>/make_out.txt summary."""
import numpy as np, sys, os
N = '/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod'; OUT = N + '/cdbfilesA_20261205'
A = {0: 0.0361, 1: 0.0370}; DN = {0: 'HCALIN', 1: 'HCALOUT'}
DS = {'pp24': (0, [47749, 49250, 51280, 52290, 52810, 53430], N + '/tsc/ds/tsc_table_PP24A.txt', (47287, 53880), N + '/tsc/tg4/status_pp24.npz'),
      'AA24': (1, [54500], N + '/tsc/ds/tsc_table_AA24A.txt', (54128, 54974), N + '/tsc/tg4/status_AA24.npz'),
      'AA25': (2, [68224, 69272, 73817, 75268, 77680, 78101], N + '/tsc/tsc_table.txt.lo0.30', (66484, 79150), N + '/tsc/status_aa25.npz'),
      'pp25': (3, [80000, 80600, 81200], N + '/tsc/ds/tsc_table_PP25A.txt', (79269, 81668), N + '/tsc/tg4/status_pp25.npz'),
      'OO': (4, [82550], N + '/tsc/ds/tsc_table_OOA.txt', (82374, 82703), N + '/tsc/tg4/status_OO.npz')}
e = np.repeat(np.arange(24), 64); p = np.tile(np.arange(64), 24); sec = p // 4 + 16 * (e // 12)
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
prod0 = set(int(l.split('|')[0]) for l in open(OUT + '/calofitting_runs.txt'))   # runs with DST_CALOFITTING in the FileCatalog (any tag)
# 2026-12-02 23h: plus every run of the group's good-run list of the dataset (HcalCalibDatasetinputs.h runList), 117 GRL runs had no DST_CALOFITTING in the catalog
G = '/sphenix/user/anjsmenon/work_2026/RunList/Physics/Calo/goodRuns/grls/'
GRL = {'pp24': G + 'run2pp_ana509_2024p022_v001_dst_calofitting_grl.list', 'AA24': G + 'run2auau_ana509_2024p022_v001_dst_calofitting_grl.list',
       'AA25': G + 'run3auau_pro001_pcdb001_v001_dst_calofitting_grl.list', 'pp25': G + 'run3pp_new_newcdbtag_v008_dst_calofitting_grl.list',
       'OO': G + 'run3oo_pro001_pcdb001_v001_dst_calofitting_grl.list'}
for tag in (sys.argv[1:] or list(DS)):
    icm, ED, tf, (r0, r1), sf = DS[tag]; os.makedirs('%s/%s/calib' % (OUT, tag), exist_ok=True); os.makedirs('%s/%s/status' % (OUT, tag), exist_ok=True)
    grl = set(int(l.split()[0]) for l in open(GRL[tag]) if l.strip()); prod = prod0 | grl
    print('%s: %d GRL runs, %d of them without DST_CALOFITTING in the catalog' % (tag, len(grl), len(grl - prod0)))
    tsc = {}
    for l in open(tf):
        if l[0] == '#': continue
        w = l.split(); tsc[(int(w[0]), int(w[1]) - 1)] = np.array(w[2:], float)
    withT = sorted(r for r in ts[0] if r0 <= r <= r1 and r in ts[1]); notemp = sorted(r for r in prod if r0 <= r <= r1 and not (r in ts[0] and r in ts[1]))
    tfrom = {r: r for r in withT if r in prod}
    for r in notemp: tfrom[r] = min(withT, key=lambda q: abs(q - r))      # no sector temperature: the nearest run with one
    runs = sorted(tfrom)
    st = np.load(sf) if os.path.exists(sf) else None
    # rules (2026-12-02 evening): per-run states are used only where one run measures them well
    PERRUN_STATUS = tag in ('AA25', 'AA24'); PERRUN_HH = tag in ('AA25', 'AA24', 'OO')
    srun = {}; deadset = {0: np.zeros(1536, bool), 1: np.zeros(1536, bool)}
    if st is not None:
        meas = ((st['counts'] >= 200).mean(axis=2) > 0.5).all(axis=1)       # a measured run: half of the towers or more have 200 counts, both calorimeters
        srun = {int(r): i for i, r in enumerate(st['runs']) if meas[i]}
        for c in (0, 1):                                                     # dead for the whole dataset: summed counts below 5% of the ring median
            tot = st['counts'][meas, c].sum(0); rm = np.array([np.median(tot[e == k]) for k in range(24)])[e]; deadset[c] = tot < 0.05 * rm
    blk = np.digitize(runs, ED); mr = np.array(sorted(srun)); nnear = {0: 0, 1: 0}
    # half-height factor per run: g_state / <g_state> of the block, for towers with two levels
    hh = {}; nsw = {0: 0, 1: 0}
    if st is not None:
        S = st['status']; L = st['level']; LL = st['lowlevel']; C = st['counts']; sb = np.digitize(st['runs'], ED)
        for c in (0, 1):
            rat = np.where(np.isfinite(LL[c]), L[c] / np.where(np.isfinite(LL[c]), LL[c], 1), 0); sw = np.nonzero(np.isfinite(LL[c]) & (rat > 1.8) & (rat < 2.6))[0] if PERRUN_HH else np.array([], int); nsw[c] = len(sw); swset = set(sw.tolist())
            for t in sw:
                g = np.where(S[:, c, t] == 3, LL[c, t], L[c, t]); use = (S[:, c, t] == 0) | (S[:, c, t] == 3)
                for j in set(sb.tolist()):
                    m = use & (sb == j) & meas
                    if m.sum() == 0: continue
                    gbar = (C[m, c, t] * g[m]).sum() / C[m, c, t].sum()
                    for i in np.nonzero(sb == j)[0]: hh[(c, int(t), int(st['runs'][i]))] = g[i] / gbar if use[i] else 1.0
    tab = open('%s/%s/table.txt' % (OUT, tag), 'w'); nst = {0: 0, 1: 0}; nbad = {0: 0, 1: 0}; nlow = {0: 0, 1: 0}; allc = {0: [], 1: []}
    for r, j in zip(runs, blk):
        for c in (0, 1):
            T = ts[c][tfrom[r]][sec]; tb = tsc.get((c, j), np.ones(1536)).copy(); tb[(tb <= 0) | ~np.isfinite(tb)] = 1.0
            status = np.zeros(1536, int)
            status[deadset[c]] = 1
            if srun:
                rs = r if r in srun else int(mr[np.argmin(np.abs(mr - r))])    # no state measurement in this run: the nearest measured run
                nst[c] += r in srun; nnear[c] += r not in srun; s = st['status'][srun[rs], c]
                if PERRUN_STATUS: status[s == 1] = 1; status[(s == 2) & (status == 0)] = 3
                nlow[c] += int((s == 3).sum())
                for t in range(1536):
                    if (c, t, rs) in hh: tb[t] *= hh[(c, t, rs)]
            nbad[c] += int((status > 0).sum())
            v = cmu[c][icm] * np.exp(A[c] * (T - 21.0)) / tb; v[cmu[c][icm] <= 0] = 0.0; allc[c].append(v)
            tab.write('C %s %d %d %.3f %d %s/%s/calib/%s_calib_ADC_to_ETower_%d.root ' % (DN[c], r, icm, np.median(T), tfrom[r], OUT, tag, DN[c], r) + ' '.join('%.7g' % x for x in v) + '\n')
            tab.write('S %s %d %d %.3f %d %s/%s/status/%s_BadTowerMap_%d.root ' % (DN[c], r, icm, np.median(T), tfrom[r], OUT, tag, DN[c], r) + ' '.join('%d' % x for x in status) + '\n')
    tab.close()
    o = open('%s/%s/make_out.txt' % (OUT, tag), 'w')
    for c in (1, 0):
        a = np.array(allc[c]); s = '%s %s [per-run status %s, per-run half-height %s, dead for the dataset %d]: runs %d (%d-%d), production runs without a sector temperature %d (nearest run used) %s, runs with a state measurement %d, from the nearest measured run %d, towers with two levels %s, flagged tower-runs %d, low-state tower-runs %d, mean GeV/ADC %.4g, run-to-run rms of the calorimeter mean %.2f%%' % (
            tag, DN[c], PERRUN_STATUS, PERRUN_HH, int(deadset[c].sum()), len(runs), runs[0], runs[-1], len(notemp), notemp[:8], nst[c], nnear[c], nsw.get(c, 'n/a'), nbad[c], nlow[c], a.mean(), 100 * np.std(a.mean(1)) / a.mean())
        print(s); o.write(s + '\n')
    o.close()
