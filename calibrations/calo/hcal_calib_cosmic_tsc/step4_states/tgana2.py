#!/usr/bin/env python3
"""tgana2.py <tag>: tgana.py for any dataset (2026-12-02), input tg4/<tag>/g_??.f32 from tg4.sh, outputs tg4/tgana_<tag>.txt, tg4/state_<tag>.txt, tg4/status_<tag>.npz (also gain and counts).
Original: half-height states and tower status of the Au+Au 2025 physics runs from the coarse collision gains (tgain.C: tg/g_<chunk>.f32, .idx).
G[run, cal, tower] = gain of the tower against its eta ring in the same run (cal 0 = IHCal, 1 = OHCal), N = counts in the fit window.
- level of a tower = median of G over runs; ratio = G / level.
- switching tower: at least 3 runs with ratio between 0.40 and 0.60 (low state seen from a high level) or between 1.7 and 2.5 (high state seen from a low level). State per run from the ratio to the HIGH level.
- tower-run status: 0 good (ratio to the level of its state within 10%), 1 dead (N < 200), 2 unstable (anything else), for switching towers 3 = low state.
Outputs: tgana_out.txt (summary), state_aa25.txt (switching towers: run ranges per state), status_aa25.npz (runs, status[run, cal, tower], level, ratio)."""
import numpy as np, glob, sys
tag = sys.argv[1]
ED = [68224, 69272, 73817, 75268, 77680, 78101]; CN = ['IHCal', 'OHCal']
runs = []; G = []
for f in sorted(glob.glob('tg4/%s/g_??.f32' % tag)):
    ix = np.loadtxt(f[:-4] + '.idx', ndmin=2); a = np.fromfile(f, np.float32).reshape(-1, 2, 1536, 2); assert len(a) == len(ix); runs += ix[:, 0].astype(int).tolist(); G.append(a)
runs = np.array(runs); a = np.concatenate(G); o = np.argsort(runs); runs = runs[o]; g = a[o, :, :, 0].astype(float); n = a[o, :, :, 1].astype(float); ep = np.digitize(runs, ED)
out = open('tg4/tgana_%s.txt' % tag, 'w'); st = open('tg4/state_%s.txt' % tag, 'w')
def P(s): print(s); out.write(s + '\n')
COS = {1: [(1, 50), (1, 57), (3, 33), (6, 42), (7, 33), (13, 34), (14, 45), (15, 20), (15, 23), (16, 17), (16, 20), (16, 54)], 0: [(7, 25), (7, 51), (8, 32), (8, 52), (11, 52), (15, 63), (21, 49)]}
status = np.zeros(g.shape, np.int8); level = np.zeros((2, 1536)); lowlev = np.zeros((2, 1536)); P('runs %d (%d to %d)' % (len(runs), runs[0], runs[-1]))
for c in (1, 0):
    ok = (n[:, c] >= 200) & (g[:, c] > 0); s = np.full(g[:, c].shape, 2, np.int8); s[~ok] = 1; sw = np.zeros(1536, bool); hl = np.full(1536, np.nan); ll = np.full(1536, np.nan)
    for t in range(1536):
        k = ok[:, t]
        if k.sum() < 20: continue
        x = np.log(g[k, c, t]); xs = np.sort(x); gaps = np.diff(xs); cand = [i for i in range(2, len(xs) - 3) if gaps[i] > 0.12]      # at least 3 runs on each side of a gap of 12% or more
        if cand:
            i = max(cand, key=lambda q: gaps[q]); thr = 0.5 * (xs[i] + xs[i + 1]); up = x > thr; hi_ = np.exp(np.median(x[up])); lo_ = np.exp(np.median(x[~up]))
            if hi_ / lo_ > 1.25: sw[t] = True; hl[t] = hi_; ll[t] = lo_; z = np.full(k.sum(), 2, np.int8); z[up & (np.abs(np.exp(x) / hi_ - 1) < 0.10)] = 0; z[~up & (np.abs(np.exp(x) / lo_ - 1) < 0.25)] = 3; s[k, t] = z; continue
        hl[t] = np.exp(np.median(x)); z = np.full(k.sum(), 2, np.int8); z[np.abs(np.exp(x) / hl[t] - 1) < 0.10] = 0; s[k, t] = z
    status[:, c] = s; level[c] = hl; lowlev[c] = ll; dead_all = (~ok).all(0); rh = g[:, c] / hl[None, :]
    P('==== %s: towers with a level %d, never enough counts %d' % (CN[c], np.isfinite(hl).sum(), np.isnan(hl).sum()))
    P('   tower-runs: good %.3f%%, dead %.3f%%, low state %.3f%%, unstable %.3f%%' % tuple(100. * (s == k).mean() for k in (0, 1, 3, 2)))
    P('   spread of the gain ratio of good tower-runs (robust): %.2f%%' % (100 * 1.4826 * np.median(np.abs(rh[s == 0] - 1))))
    cs = set(e * 64 + p for e, p in COS[c]); found = set(np.nonzero(sw)[0].tolist())
    P('   towers with two levels in collisions %d: %s' % (len(found), ' '.join('(%d,%d) %.2f' % (t // 64, t % 64, hl[t] / ll[t]) for t in sorted(found))))
    P('   cosmic list and two levels here %d; cosmic list but one level in these runs %s; two levels here, not in the cosmic list %s' % (len(cs & found), sorted((t // 64, t % 64) for t in cs - found), sorted((t // 64, t % 64) for t in found - cs)))
    for t in sorted(cs | found):
        z = s[:, t]; seg = []; i0 = 0
        for i in range(1, len(runs) + 1):
            if i == len(runs) or z[i] != z[i0]: seg.append('%s %d-%d (%d)' % ({0: 'H', 3: 'L', 1: 'dead', 2: '?'}[int(z[i0])], runs[i0], runs[i - 1], i - i0)); i0 = i
        st.write('%s (%d,%d) level %.3f%s, runs H %d L %d dead %d unclear %d, switches %d\n    %s\n' % (CN[c], t // 64, t % 64, hl[t], (' low %.3f' % ll[t]) if sw[t] else ' one level', (z == 0).sum(), (z == 3).sum(), (z == 1).sum(), (z == 2).sum(), len(seg) - 1, ' | '.join(seg[:40]) + (' ...' if len(seg) > 40 else '')))
    nb = (s == 2).sum(0); nd = (s == 1).sum(0); worst = np.argsort(-nb)[:25]
    P('   towers with unstable runs: %d (more than 10 runs: %d). Worst: %s' % ((nb > 0).sum(), (nb > 10).sum(), ' '.join('(%d,%d):%d' % (t // 64, t % 64, nb[t]) for t in worst if nb[t] > 10)))
    dp = [t for t in np.argsort(-nd) if 10 < nd[t] < len(runs)]; P('   towers dead in every run: %d ; dead in part of the runs (more than 10 runs): %d towers, by number of dead runs: %s' % (dead_all.sum(), len(dp), dict(zip(*np.unique(nd[dp], return_counts=True))) if dp else {}))
    P('   unstable tower-runs per clock-phase period E1-E7 (%%): ' + ' '.join('%.3f' % (100. * (s[ep == j] == 2).mean()) for j in range(7)))
    P('   runs with more than 20 unstable towers: %s' % [int(r) for r in runs[(s == 2).sum(1) > 20]][:30])
np.savez_compressed('tg4/status_%s.npz' % tag, runs=runs, status=status, level=level, lowlevel=lowlev, gain=g.astype(np.float32), counts=n.astype(np.float32)); out.close(); st.close()
