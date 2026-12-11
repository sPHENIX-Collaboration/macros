#!/usr/bin/env python3
"""tw2.py (cluster, condor): PROPOSAL cosmic constants, tower muon peak per period at 21 C with the SECTOR temperature (2026-12-01).
Recipe: temperature of a tower in a run = median of the readings of the 48 sensors of its sector (sector = 4 iphi x 12 ieta; readings outside 10-32 C dropped);
each cosmic run: ADC axis of every tower scaled by exp(+a (T_sector - 21)), a = 0.0370 (OHCal), 0.0361 (IHCal) per C; spectra summed over the runs of a period;
towers that switch between two gain levels are summed separately for the high and the low state (state of each run from keep_final4/dref_state_<det>.txt).
Periods: pre (before p+p 2024), pp24, AuAu24 (with the cosmics right after it, to 55662), AuAu25a/b/c, pp25, OO, after (to 82823).
Outputs: prop_<det>.txt  ieta iphi | per period: peak_ADC_at_21C err muons  (truncated mean, raw high-gain ADC) ; for switching towers a second line with state L
         prop_<det>_spec.npz  summed spectra (period, state, tower, 500 bins of 32 ADC) for the gamma fit ; prop_runs.txt  run period Tmedian_OHCal Tmedian_IHCal"""
import numpy as np, glob, os, collections
passes = ['p1', 'p2', 'p3', 'p4']; NB = 500; SL = {'HCALOUT': 0.0370, 'HCALIN': 0.0361}; TREF = 21.0
BL = [('pre', 0, 47286), ('pp24', 47287, 53880), ('AuAu24', 53881, 55662), ('AuAu25a', 66484, 69999), ('AuAu25b', 70000, 74999), ('AuAu25c', 75000, 79150), ('pp25', 79151, 81668), ('OO', 81669, 82703), ('after', 82704, 82823)]
SKIP = set(int(x) for x in '49172,73878,73879,73880,74631,74645,74646,74647,75895,76270,79683,67485,67486,67490,74630,67501,68194,69526,69535,71560,79327,69685,72806,45782,69727,68255,68257'.split(','))
def blk(r):
    for i, (n, lo, hi) in enumerate(BL):
        if lo <= r <= hi: return i
    return -1
files = collections.defaultdict(list)
for p in passes:
    for f in sorted(glob.glob('%s/u16/r*_HCALOUT.u16' % p)): b = os.path.basename(f)[:-12]; files[int(b[1:6])].append('%s/u16/%s' % (p, b))
files = {r: v for r, v in files.items() if r <= 82823 and r not in SKIP and blk(r) >= 0}; runs = sorted(files); xc = (np.arange(NB) + 0.5) * 32.; xe = np.arange(NB + 1) * 32.
def tmean(h, x):
    n = h.sum()
    if n <= 0: return np.nan, np.nan, 0
    m = (h * x).sum() / n
    for it in range(6):
        w = (x > 0.5 * m) & (x < 2 * m); nw = h[w].sum()
        if nw <= 0: return np.nan, np.nan, 0
        m = (h[w] * x[w]).sum() / nw
    w = (x > 0.5 * m) & (x < 2 * m); nw = h[w].sum(); return m, np.sqrt(max((h[w] * (x[w] - m) ** 2).sum() / nw, 0)) / np.sqrt(nw), nw
cm = np.loadtxt('p1/u16/chmap.txt', dtype=int); ch2t = np.zeros(1536, int); ch2t[cm[:, 0]] = cm[:, 1] * 64 + cm[:, 2]; tw = np.arange(1536); sec = (tw % 64) // 4 + 16 * ((tw // 64) // 12)
HBA = [np.genfromtxt(f, delimiter=',') for f in glob.glob('hb_p*.csv')]; Tmed = {}
for d, hbid in (('HCALOUT', 0), ('HCALIN', 1)):
    Tsec = {}
    for a in HBA:
        a = a[(a[:, 1] == hbid) & (a[:, 2] < 1536)]
        for r in np.unique(a[:, 0]).astype(int):
            m = a[:, 0] == r; t = np.full(1536, np.nan); t[ch2t[a[m, 2].astype(int)]] = a[m, 4]; t[(t < 10) | (t > 32)] = np.nan
            if np.isfinite(t).sum() < 500: continue
            ts = np.array([np.nanmedian(t[sec == s]) if np.isfinite(t[sec == s]).sum() >= 8 else np.nan for s in range(32)]); ts[~np.isfinite(ts)] = np.nanmedian(t); Tsec[r] = ts; Tmed.setdefault(r, {})[d] = np.nanmedian(t)
    # state of the switching towers, run by run
    state = {}
    for l in open('keep_final4/dref_state_%s.txt' % d):
        if l[0] == '#': continue
        h, b = l.split('|'); ie, ip, lev = h.split(); y = b.split(); r = np.array(y[0::3], int); v = np.array(y[1::3], float); k = ~np.isin(r, list(SKIP)); r, v = r[k], v[k]
        if len(r) < 10: continue
        lq = np.log(v); s = np.sort(lq); lo, hi = s[1], s[-2]
        if not 0.6 < hi - lo < 0.95: continue
        state[int(ie) * 64 + int(ip)] = dict(zip(r.tolist(), (lq <= (lo + hi) / 2).astype(int).tolist()))     # 1 = low state
    U = np.zeros((len(BL), 2, 1536, NB), np.float32); nrun = np.zeros(len(BL), int); a = SL[d]; nomiss = 0
    for r in runs:
        if r not in Tsec: continue
        b = blk(r); s = np.zeros((1536, NB))
        for f in files[r]: s += np.fromfile('%s_%s.u16' % (f, d), dtype=np.uint16).reshape(1536, NB)
        nrun[b] += 1; g = np.exp(a * (Tsec[r][sec] - TREF))
        for t in range(1536):
            if s[t].sum() == 0: continue
            st = 0
            if t in state:
                if r not in state[t]: nomiss += 1; continue
                st = state[t][r]
            # rebin the spectrum onto the same axis after scaling the ADC by g[t] (bin contents shared in proportion to the overlap)
            c = np.concatenate([[0], np.cumsum(s[t])]); U[b, st, t] += np.diff(np.interp(xe / g[t], xe, c))
    o = open('prop_%s.txt' % d, 'w'); o.write('# ' + ' '.join('%s(%d)' % (n, nrun[i]) for i, (n, lo, hi) in enumerate(BL)) + '   switching towers %d, tower-runs without a state %d\n' % (len(state), nomiss))
    for t in range(1536):
        for st in ((0, 1) if t in state else (0,)):
            row = '%d %d %s' % (t // 64, t % 64, 'N' if t not in state else 'HL'[st])
            for b in range(len(BL)): m, e, n = tmean(U[b, st, t].astype(float), xc); row += ' %.2f %.3f %d' % (m if np.isfinite(m) else 0, e if np.isfinite(e) else 0, n)
            o.write(row + '\n')
    o.close(); np.savez_compressed('prop_%s_spec.npz' % d, U=U, blocks=[n for n, lo, hi in BL], nrun=nrun); print(d, 'runs per period', nrun.tolist(), 'switching towers', len(state), flush=True)
o = open('prop_runs.txt', 'w')
for r in sorted(Tmed): o.write('%d %d %.3f %.3f\n' % (r, blk(r), Tmed[r].get('HCALOUT', np.nan), Tmed[r].get('HCALIN', np.nan)))
o.close(); print('TW2_DONE')
