# abs_scale.py: PROVISIONAL. The cosmic ADC -> GeV constant at 21 C under each open choice, on one common tower sample, relative to the group's current method applied to the new DSTs
# (simulated gamma-fit peak / data gamma-fit peak). Output abs_scale_out.txt and fig_abs.txt for plot_abs.C
import numpy as np, collections
def rr(x): return 1.4826 * np.median(np.abs(x - np.median(x)))
G = np.fromfile('cg_group.bin', np.float32).reshape(-1, 1536).astype(float); L = [l.split() for l in open('cg_group.txt')]; ix = {(int(l[0]), int(l[1])): k for k, l in enumerate(L)}
G24 = collections.defaultdict(lambda: np.full(1536, np.nan))
for l in open('cg_2024.txt'):
    w = l.split(); G24[(w[0], int(w[2]))][int(w[3]) * 64 + int(w[4])] = float(w[5])
TG = {(79767, 1): 21.0837, (79767, 0): 20.1721, (82716, 1): 20.5636, (82716, 0): 19.5944}
T24 = {('ohcal', 48795): 20.2160, ('ohcal', 53883): 21.5605, ('ohcal', 54608): 21.7239, ('ihcal', 48795): 21.4964, ('ihcal', 53883): 22.4775, ('ihcal', 54608): 22.5654}
out = open('abs_scale_out.txt', 'w'); fig = open('fig_abs.txt', 'w')
def P(s): print(s); out.write(s + '\n')
for d, det, hn, sl, wav in ((1, 'HCALOUT', 'ohcal', 0.0368, 0.9607), (0, 'HCALIN', 'ihcal', 0.0363, 0.9603)):
    gd = np.loadtxt('final4/gfit_final4_%s_tower.txt' % det); dr = np.loadtxt('final4/dref_%s.txt' % det); hs = np.loadtxt('../sim/hanpu/fittingresult_%s.txt' % hn); ht = np.loadtxt('../sim/hanpu/hanpu_tm_%s.txt' % hn)
    D = {int(r[0]) * 64 + int(r[1]): r for r in dr}; H = {int(r[0]) * 64 + int(r[1]): r for r in hs}; HT = {int(r[0]) * 64 + int(r[1]): r for r in ht}; cg = np.full(1536, np.nan); ct = np.full(1536, np.nan); sw = set()
    for l in open('fig_state.txt'):
        if l[0] == '#' and ('OHCal' if d == 1 else 'IHCal') in l: a = l.split('(')[1].strip(')\n').split(','); sw.add(int(a[0]) * 64 + int(a[1]))
    for r in gd:
        t = int(r[0]) * 64 + int(r[1])
        if t in sw or t not in D or t not in H or r[2] <= 0 or r[5] <= 0 or D[t][4] <= 0 or r[4] > 5 or H[t][2] <= 0 or HT[t][3] <= 0: continue
        cg[t] = H[t][2] / (r[2] * D[t][4] / r[5]); ct[t] = HT[t][3] / D[t][4]
    m = np.isfinite(cg) & np.isfinite(ct); ref = cg
    rows = [('Current method, new DSTs', np.ones(1536)), ('Truncated mean as the peak', ct / ref), ('and template artifact removed', ct / ref / 0.988), ('and visible energy / sampling fraction', ct / ref / wav)]
    for run, nm in ((79767, 'Current file, p+p 2025'), (82716, 'Current file, O+O')):
        g = G[ix[(run, d)]] * np.exp(-sl * (TG[(run, d)] - 21.0)); g[g <= 0] = np.nan; rows.append((nm, g / ref))
    for run, nm in ((48795, 'Current file, p+p 2024'), (53883, 'Current file, Oct 2024'), (54608, 'Current file, Au+Au 2024')):
        g = G24[(hn, run)] * np.exp(-sl * (T24[(hn, run)] - 21.0)); g[g <= 0] = np.nan; rows.append((nm, g / ref))
    P('==== %s, %d common towers, reference = current method on the new DSTs, median constant %.6f GeV per low-gain ADC at 21 C' % (det, m.sum(), np.median(cg[m])))
    for i, (nm, q) in enumerate(rows):
        k = m & np.isfinite(q); med = np.median(q[k]); s = rr(q[k]) / med; P('   %-52s %+6.2f%%   tower spread %.2f%%   towers %d' % (nm, 100 * (med - 1), 100 * s, k.sum())); fig.write('R %d %d %.5f %.5f %s\n' % (d, i, med, s, nm))
    for run in (79767,):
        g = G[ix[(run, d)]] * np.exp(-sl * (TG[(run, d)] - 21.0)); k = m & (g > 0)
        for t in np.nonzero(k)[0]: fig.write('T %d %d %d %.5f %.5f\n' % (d, t // 64, t % 64, g[t] / cg[t] / np.median(g[k] / cg[k]), ct[t] / cg[t] / np.median(ct[k] / cg[k])))
out.close(); fig.close()
