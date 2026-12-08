#!/usr/bin/env python3
"""cmu.py: PROPOSAL C_mu tables (2026-12-01). C_mu(tower, period) = simulated muon energy / measured muon peak at 21 C, GeV per low-gain ADC.
  measured peak : prop_<det>.txt (chain/tw2.py: truncated mean in raw high-gain ADC, every cosmic run scaled to 21 C with the SECTOR temperature, summed per period)
  simulated     : ../sim/hanpu/hanpu_tm_<det>.txt column 4 = truncated mean of Hanpu's simulated tower histogram (full chain: Geant4, waveform simulation, template fit, same muon selection),
                  in the units that give GeV per low-gain ADC when divided by the high-gain ADC peak (the factor 32 between the gains is inside, as in chain/abs_scale.py)
Periods of the files: pp24, AuAu24, AuAu25, pp25, OO.
  pp24   : OHCal = the 8 p+p 2024 runs; IHCal = the 28 runs before p+p 2024 and the 8 p+p 2024 runs together (same tower pattern within statistics, 2026-12-01)
  AuAu24 : Au+Au 2024 and the cosmics right after it (172 runs) ; AuAu25 : the three Au+Au 2025 blocks together ; pp25 ; OO
  blocks are combined with the muon counts as weights.
Towers with fewer than 300 muons in a period or no simulated peak: C_mu = ring median of the period x (tower / ring median) of the all-period C_mu when that exists, else the ring median (flag 2 / 3).
Switching towers (two gain levels): the value is for the HIGH state (flag 1), column C_low gives the low state (about twice larger) where the cosmics saw it.
Output cmu_<det>.txt: ieta iphi | per period: C_mu flag err(%) | then per period C_low (0 if not seen) ; cmu_out.txt summary."""
import numpy as np
BL = ['pre', 'pp24', 'AuAu24', 'AuAu25a', 'AuAu25b', 'AuAu25c', 'pp25', 'OO', 'after']; PER = ['pp24', 'AuAu24', 'AuAu25', 'pp25', 'OO']
COMB = {'HCALOUT': {'pp24': ['pp24'], 'AuAu24': ['AuAu24'], 'AuAu25': ['AuAu25a', 'AuAu25b', 'AuAu25c'], 'pp25': ['pp25'], 'OO': ['OO']},
        'HCALIN': {'pp24': ['pre', 'pp24'], 'AuAu24': ['AuAu24'], 'AuAu25': ['AuAu25a', 'AuAu25b', 'AuAu25c'], 'pp25': ['pp25'], 'OO': ['OO']}}
def rr(x): return 1.4826 * np.median(np.abs(x - np.median(x)))
out = open('cmu_out.txt', 'w')
def P(s): print(s); out.write(s + '\n')
ie = np.arange(1536) // 64
for det, hn in (('HCALOUT', 'ohcal'), ('HCALIN', 'ihcal')):
    sim = np.zeros(1536)
    for r in np.loadtxt('../sim/hanpu/hanpu_tm_%s.txt' % hn): sim[int(r[0]) * 64 + int(r[1])] = r[3]
    pk = {s: np.zeros((1536, 9)) for s in 'HL'}; er = {s: np.zeros((1536, 9)) for s in 'HL'}; nn = {s: np.zeros((1536, 9)) for s in 'HL'}; sw = np.zeros(1536, bool)
    for l in open('prop_%s.txt' % det):
        if l[0] == '#': continue
        w = l.split(); t = int(w[0]) * 64 + int(w[1]); s = 'L' if w[2] == 'L' else 'H'; sw[t] |= w[2] != 'N'
        pk[s][t] = [float(v) for v in w[3::3]]; er[s][t] = [float(v) for v in w[4::3]]; nn[s][t] = [float(v) for v in w[5::3]]
    def comb(s, blocks):
        k = [BL.index(b) for b in blocks]; n = nn[s][:, k]; p = pk[s][:, k]; ok = (n >= 300) & (p > 0); wsum = (n * ok).sum(1)
        m = np.where(wsum > 0, (p * n * ok).sum(1) / np.maximum(wsum, 1), 0); e = np.where(wsum > 0, np.sqrt(((1.4 * er[s][:, k]) ** 2 * (n * ok) ** 2).sum(1)) / np.maximum(wsum, 1), 0); return m, e, wsum
    C = np.zeros((1536, 5)); F = np.zeros((1536, 5), int); E = np.zeros((1536, 5)); CL = np.zeros((1536, 5))
    for j, p in enumerate(PER):
        m, e, n = comb('H', COMB[det][p]); ok = (m > 0) & (sim > 0); C[ok, j] = sim[ok] / m[ok]; E[ok, j] = 100 * e[ok] / m[ok]; F[sw & ok, j] = 1
        ml, el, nl = comb('L', COMB[det][p]); okl = (ml > 0) & (sim > 0); CL[okl, j] = sim[okl] / ml[okl]
        # a switching tower seen only in the low state in this period: high-state value = low-state value / (its own level ratio), flagged 4
    good = (C > 0).all(1) & ~sw; allp = np.where(good, np.exp(np.log(np.where(C > 0, C, 1)).mean(1)), 0)
    rat = {}
    for t in np.nonzero(sw)[0]:
        k = (C[t] > 0) & (CL[t] > 0)
        if k.any(): rat[t] = np.median(CL[t][k] / C[t][k])
    medrat = np.median(list(rat.values())) if rat else 2.12
    for j in range(5):
        for t in np.nonzero(sw & (C[:, j] == 0) & (CL[:, j] > 0))[0]: C[t, j] = CL[t, j] / rat.get(t, medrat); F[t, j] = 4
        for t in np.nonzero(sw & (C[:, j] > 0) & (CL[:, j] == 0))[0]: CL[t, j] = 0
        ring = np.array([np.median(C[(ie == i) & (C[:, j] > 0) & (F[:, j] == 0), j]) for i in range(24)]); ringall = np.array([np.median(allp[(ie == i) & (allp > 0)]) for i in range(24)])
        for t in np.nonzero(C[:, j] == 0)[0]:
            others = C[t][C[t] > 0]
            if len(others): k = np.nonzero(C[t] > 0)[0]; C[t, j] = ring[ie[t]] * np.median(C[t, k] / np.array([np.median(C[(ie == ie[t]) & (C[:, kk] > 0) & (F[:, kk] == 0), kk]) for kk in k])); F[t, j] = 2
            else: C[t, j] = ring[ie[t]]; F[t, j] = 3
    o = open('cmu_%s.txt' % det, 'w'); o.write('# ieta iphi | ' + ' | '.join('%s: C_mu flag err%%' % p for p in PER) + ' | C_low per period   (GeV per low-gain ADC at 21 C; flag 0 measured, 1 switching tower high state, 2 scaled from other periods, 3 ring median, 4 from the low state)\n')
    for t in range(1536): o.write('%d %d ' % (t // 64, t % 64) + ' '.join('%.6e %d %.2f' % (C[t, j], F[t, j], E[t, j]) for j in range(5)) + ' ' + ' '.join('%.6e' % v for v in CL[t]) + '\n')
    o.close()
    P('==== %s: C_mu at 21 C, GeV per low-gain ADC' % det)
    for j, p in enumerate(PER):
        m0 = F[:, j] == 0; P('  %-7s median %.6f  tower spread %.1f%%  statistical error median %.2f%%  | measured %d, switching %d, scaled from other periods %d, ring median %d, from low state %d | against the all-period value: median %+.2f%% spread %.2f%%'
              % (p, np.median(C[m0, j]), 100 * rr(C[m0, j]) / np.median(C[m0, j]), np.median(E[m0, j]), m0.sum(), (F[:, j] == 1).sum(), (F[:, j] == 2).sum(), (F[:, j] == 3).sum(), (F[:, j] == 4).sum(), 100 * np.median(C[good, j] / allp[good] - 1), 100 * rr(C[good, j] / allp[good])))
    P('  switching towers %d, low / high level ratio median %.3f; towers with no simulated peak %d' % (sw.sum(), medrat, (sim <= 0).sum()))
out.close()
