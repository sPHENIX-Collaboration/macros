#!/usr/bin/env python3
"""states5.py [ds ...] (2026-12-07): half-height state of every tower in every measured physics run, one method for all five datasets, factor exactly 2.
Input: per-run tower gain against its eta ring and counts (tgain.C) on spectra in energy = ADC x C_mu (high state, 21 C):
  pp24 ds/PP24A, AA24 ds/AA24A (ana588 production, fixed IHCal indexing), pp25 ds/PP25A, OO ds/OOA (productions before the swap fix, labels exchanged here),
  AA25 tsc/status_aa25.npz (1037 runs, group spectra, one cosmic file, labels before the fix), put on the C_mu base tower by tower with the runs shared with ds/AA25N.
Model per tower: x = ln(gain) in a run is at m (high state) or at m - ln 2 (low state). Two-state path over the runs in run order (Viterbi):
  cost of a run = min(((x - level) / sigma)^2 / 2, CAP), sigma^2 = S0^2 + (K / sqrt(counts))^2; cost of a change of state SW. m = median of x + ln 2 * [low].
  Runs with fewer than 200 counts carry no measurement and take the state of the path. A run more than 4 sigma and more than 15% from the level of its state is 'unclear' (2).
Output states5/<ds>.npz (runs, state[run, cal, tower] 0 high 1 low 2 unclear, level[cal, tower], gain, counts; fixed indexing, cal 0 IHCal 1 OHCal), states5/<ds>.txt."""
import numpy as np, glob, sys, os
N = '/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod'; O = N + '/states5'; os.makedirs(O, exist_ok=True)
SRC = {'pp24': ('PP24A', 0), 'AA24': ('AA24U', 0), 'AA25': (None, 1), 'pp25': ('PP25A', 1), 'OO': ('OOA', 1)}
PAIRS = [(10, 18, 19), (10, 60, 61), (10, 62, 63), (13, 60, 61), (13, 62, 63)]; perm = np.arange(1536)
for e, a, b in PAIRS: perm[e * 64 + a], perm[e * 64 + b] = e * 64 + b, e * 64 + a
LN2 = np.log(2.); S0, K, CAP, SW = 0.035, 3.5, 18., 8.; CN = ['IHCal', 'OHCal']
def load(tag):
    R = []; G = []
    for f in sorted(glob.glob('%s/tsc/ds/%s/tg/g_??.f32' % (N, tag))):
        ix = np.loadtxt(f[:-4] + '.idx', ndmin=2); a = np.fromfile(f, np.float32).reshape(-1, 2, 1536, 2); R += ix[:, 0].astype(int).tolist(); G.append(a)
    R = np.array(R); a = np.concatenate(G); o = np.argsort(R); return R[o], a[o, :, :, 0].astype(float), a[o, :, :, 1].astype(float)
def path(x, sig, m):
    eH = np.minimum(((x - m) / sig) ** 2 / 2, CAP); eL = np.minimum(((x - m + LN2) / sig) ** 2 / 2, CAP); n = len(x); c = np.zeros((n, 2)); bk = np.zeros((n, 2), int); c[0] = eH[0], eL[0]
    for i in range(1, n):
        for s, em in ((0, eH[i]), (1, eL[i])):
            a = c[i - 1, s]; b = c[i - 1, 1 - s] + SW
            if a <= b: c[i, s] = a + em; bk[i, s] = s
            else: c[i, s] = b + em; bk[i, s] = 1 - s
    st = np.zeros(n, int); st[-1] = int(c[-1, 1] < c[-1, 0])
    for i in range(n - 1, 0, -1): st[i - 1] = bk[i, st[i]]
    return st
for ds in (sys.argv[1:] or list(SRC)):
    tag, pre = SRC[ds]
    if ds == 'AA25':
        z = np.load(N + '/tsc/status_aa25.npz'); runs = z['runs']; g = z['gain'].astype(float); n = z['counts'].astype(float)
        g[:, 0] = g[:, 0][:, perm]; n[:, 0] = n[:, 0][:, perm]
        rN, gN, nN = load('AA25N'); com = np.intersect1d(runs, rN); iA = np.searchsorted(runs, com); iN = np.searchsorted(rN, com)
        for c in (0, 1):                                    # base change, tower by tower: median over shared runs of gain(C_mu base) / gain(group spectra)
            a = g[iA, c]; b = gN[iN, c]; ok = (a > 0) & (b > 0) & (n[iA, c] >= 200) & (nN[iN, c] >= 200); q = np.where(ok, b / np.where(a > 0, a, 1), np.nan)
            f = np.nanmedian(q, axis=0); f[~np.isfinite(f)] = 1.; g[:, c] *= f[None, :]
            print('AA25 %s base change factor: median %.3f, towers beyond 1.3 or below 0.77: %s' % (CN[c], np.median(f), ' '.join('(%d,%d) %.2f' % (t // 64, t % 64, f[t]) for t in np.nonzero((f > 1.3) | (f < 0.77))[0])))
    else:
        runs, g, n = load(tag)
        if pre: g[:, 0] = g[:, 0][:, perm]; n[:, 0] = n[:, 0][:, perm]
    nr = len(runs); state = np.zeros((nr, 2, 1536), np.int8); level = np.full((2, 1536), np.nan); out = open('%s/%s.txt' % (O, ds), 'w')
    def P(s): print(s); out.write(s + '\n')
    P('==== %s: %d runs %d-%d, source %s' % (ds, nr, runs[0], runs[-1], tag or 'status_aa25.npz (base changed to C_mu with AA25N)'))
    for c in (1, 0):
        sw = []; nun = 0; res = []
        for t in range(1536):
            ok = (n[:, c, t] >= 200) & (g[:, c, t] > 0)
            if ok.sum() < 5: continue
            x = np.log(g[ok, c, t]); sig = np.sqrt(S0 ** 2 + K ** 2 / n[ok, c, t]); med = np.median(x)
            m = np.median(x[x > med - 0.35]) if med > np.log(0.70) else med + LN2
            if (x < m - 0.35).sum() == 0: st = np.zeros(len(x), int)
            else:
                for it in range(4):
                    st = path(x, sig, m); m2 = np.median(x + LN2 * st)
                    if abs(m2 - m) < 1e-4: break
                    m = m2
            # a low stretch must sit at half the high level: weighted mean within 12% (or 4 sigma of the mean), else the stretch is unclear (2), not corrected
            s3 = st.copy(); i0 = 0; nbad = 0
            for i in range(1, len(st) + 1):
                if i == len(st) or st[i] != st[i0]:
                    if st[i0] == 1 and (st == 0).any():
                        w = 1 / sig[i0:i] ** 2; dm = (w * (x[i0:i] - m + LN2)).sum() / w.sum()
                        if abs(dm) > max(0.12, 4 / np.sqrt(w.sum())): s3[i0:i] = 2; nbad += 1
                    i0 = i
            st = np.where(s3 == 2, 0, st)
            level[c, t] = np.exp(m); full = np.zeros(nr, np.int8); idx = np.nonzero(ok)[0]; full[idx] = s3
            if s3.any():                                       # runs without a measurement: state of the nearest measured run
                miss = np.nonzero(~ok)[0]; full[miss] = s3[np.argmin(np.abs(runs[miss][:, None] - runs[idx][None, :]), axis=1)] if len(miss) else 0
            d = x - m + LN2 * st; unc = ((np.abs(d) > 4 * sig) & (np.abs(d) > 0.15)) | (s3 == 2); u = full.copy(); u[idx[unc]] = 2; state[:, c, t] = u; nun += int(unc.sum()); res.append(d[~unc])
            if nbad: sw.append((t, 'tower (%d,%d): %d stretch(es) off the level by another factor than 2 (gain / level %.3f), %d runs set unclear' % (t // 64, t % 64, nbad, np.exp(np.median(x[s3 == 2]) - m), int((s3 == 2).sum()))))
            if st.any():
                seg = []; i0 = 0
                for i in range(1, len(st) + 1):
                    if i == len(st) or st[i] != st[i0]: seg.append('%s %d-%d (%d)' % ('HL'[st[i0]], runs[idx[i0]], runs[idx[i - 1]], i - i0)); i0 = i
                w = n[ok, c, t]; gl = np.exp(x); sw.append((t, 'tower (%d,%d): high level %.3f, low runs %d of %d (%.0f%% of counts), measured low / high %.3f, changes %d, unclear runs %d\n      %s' % (
                    t // 64, t % 64, np.exp(m), st.sum(), len(st), 100 * w[st == 1].sum() / w.sum(), (np.median(gl[st == 1]) / np.median(gl[st == 0])) if (st == 0).any() else np.median(gl[st == 1]) / np.exp(m), len(seg) - 1, int(unc.sum()), ' | '.join(seg[:14]) + (' ...' if len(seg) > 14 else ''))))
        r = np.concatenate(res); P('-- %s: towers with a level %d, with a low state %d, unclear tower-runs %d (%.3f%%), spread of ln gain about the state level (robust) %.2f%%' % (CN[c], np.isfinite(level[c]).sum(), len(sw), nun, 100. * nun / max(1, len(r) + nun), 100 * 1.4826 * np.median(np.abs(r))))
        for t, s in sw: P('   ' + s)
    np.savez_compressed('%s/%s.npz' % (O, ds), runs=runs, state=state, level=level, gain=g.astype(np.float32), counts=n.astype(np.float32)); out.close()
