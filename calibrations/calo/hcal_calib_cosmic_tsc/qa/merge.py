# merge.py (2026-12-06): sum the HitQA outputs per dataset into qaB/merged/qa_<ds>.txt for plot_qaB.C. Tag v20261207: AA24/AA25 from out3 (jobs3, v20261207 status),
# pp24/pp25/OO from out2 (jobs2, v20261206 = v20261207 for these three).
# Per tower: hits, esum, good tower-events summed; header "# events N files M" plus the per-event sums.
import glob, os, sys
import numpy as np
Q = '/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/qaB'
os.makedirs(Q + '/merged', exist_ok=True)
for ds in ('pp24', 'AA24', 'AA25', 'pp25', 'OO'):
    fs = sorted(glob.glob('%s/%s/%s_*.txt' % (Q, 'out3' if ds in ('AA24', 'AA25') else 'out2', ds)))
    tot = None; nev = 0; nfile = 0; head = np.zeros(8)
    for f in fs:
        h = open(f).readline().split()
        a = np.loadtxt(f, comments='#')
        if a.shape != (3072, 6): print('skip', f, a.shape); continue
        nev += int(h[2]); nfile += 1
        head += np.array([float(h[i]) for i in (9, 11, 13, 15, 20, 22, 24, 26)])
        if tot is None: tot = a.copy()
        else: tot[:, 3:] += a[:, 3:]
    if tot is None: print(ds, 'no files'); continue
    with open('%s/merged/qa_%s.txt' % (Q, ds), 'w') as o:
        o.write('# events %d files %d | IHCal hits sum %.6g sumsq %.6g esum %.6g sumsq %.6g | OHCal hits sum %.6g sumsq %.6g esum %.6g sumsq %.6g\n' % ((nev, nfile) + tuple(head)))
        for r in tot: o.write('%d %d %d %.0f %.6g %.0f\n' % tuple(r))
    print(ds, 'files', nfile, 'of', len(fs), 'events', nev)
