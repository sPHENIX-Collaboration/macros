"""tscfix.py [lo] [write]: rebuild the five TSC tables from the fit dumps with the lower clamp lo (default 0.5 = as built).
Checks that lo = 0.5 reproduces the existing tables, lists towers with raw fit values below 0.5.
With 'write', writes <table>.lo<lo> next to each table (does not overwrite the existing tables)."""
import numpy as np, sys
N = '/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/tsc'
lo = float(sys.argv[1]) if len(sys.argv) > 1 else 0.5; write = 'write' in sys.argv
e = np.repeat(np.arange(24), 64); p = np.tile(np.arange(64), 24)
chim = ((e <= 4) | (e >= 21)) & (p >= 12) & (p <= 20); unb = (p <= 5) | ((p >= 26) & (p <= 37)) | (p >= 58); cen = (e >= 4) & (e <= 19)
def tscn(t, lo):
    t = np.where((t < lo) | (t > 1.3), 1., t); y = t.copy()
    for i in range(24): y[e == i] = t[e == i] / np.mean(t[(e == i) & unb])
    y[chim] = 1; return y
def raw(cp, k, d):
    return cp['%s_b0.02_ih_0.20_1.00' % k] if d == 0 else np.where(cen, cp['%s_b0.04_oh_1.00_2.50' % k], cp['%s_b0.04_oh_1.20_2.50' % k])
# (table, dump, list of keys per block)
T = [(N + '/tsc_table.txt', N + '/cp_dump0.txt', ['e%d' % i for i in range(1, 8)]),
     (N + '/ds/tsc_table_AA24.txt', N + '/ds/AA24/cp_dump0.txt', None),
     (N + '/ds/tsc_table_PP24N.txt', N + '/ds/PP24N/cp_dump0.txt', None),
     (N + '/ds/tsc_table_pp25.txt', N + '/ds/pp25/cp_dump0.txt', None),
     (N + '/ds/tsc_table_OO.txt', N + '/ds/OO/cp_dump0.txt', None)]
for tf, df, keys in T:
    old = {}; head = []
    for l in open(tf):
        if l[0] == '#': head.append(l); continue
        w = l.split(); old[(int(w[0]), int(w[1]))] = np.array(w[2:], float)
    cp = {l.split()[0]: np.array(l.split()[2:], float) for l in open(df)}
    nb = max(b for (_, b) in old)
    out = []
    for d in (0, 1):
        for b in range(1, nb + 1):
            k = keys[b - 1] if keys else 'all'
            r = raw(cp, k, d); new = tscn(r, lo); out.append((d, b, new))
            low = np.nonzero((r < 0.5) & ~chim)[0]
            dif = np.max(np.abs(tscn(r, 0.5) - old[(d, b)]))
            if b == 1 or keys:
                print('%s det %d block %d: as-built reproduced to %.1e; raw < 0.5 (not chimney): %s' % (tf.split('/')[-1], d, b, dif,
                      ' '.join('(%d,%d)%.3f' % (e[t], p[t], r[t]) for t in low)))
    if write:
        o = open(tf + '.lo%.2f' % lo, 'w')
        o.write('# %s rebuilt 2026-12-02 22h with fit values kept down to %.2f (half-height towers in their low state), else as %s\n' % (tf.split('/')[-1], lo, tf.split('/')[-1]))
        for d, b, v in out: o.write('%d %d ' % (d, b) + ' '.join('%.6f' % x for x in v) + '\n')
        o.close(); print('wrote', tf + '.lo%.2f' % lo)
