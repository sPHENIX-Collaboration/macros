#!/bin/bash
# readback.sh <tag> <spec area> <dataset name for the macro> <run> [<run> ...] (nohup on sphnxuser01): the new per-run CDB files through the real reconstruction.
# The group's Fun4All_HCal.C (unchanged copy, CaloTowerCalib with set_directURL) runs on the same segments as our C_mu spectra (every 20th), once with the per-run files
# HCAL*_calib_ADC_to_ETower_<run>.root. Then tgain.C on both spectra: tower gain against its eta ring in the run. Proposal working = flat towers. Last line READBACK_<tag>_DONE.
tag=$1; area=$2; dsn=$3; shift 3; RUNS="$*"
N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; S=$N/$area; C=$N/cdbfiles; R=$C/readback/$tag; mkdir -p $R/log $R/spec $R/out
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
rm -f $R/jobs.txt; for r in $RUNS; do awk -v r=$r '$1 == r' $S/jobs.txt >> $R/jobs.txt; echo $r; done > $R/runs.txt; echo "jobs $(wc -l < $R/jobs.txt)"
cat > $R/job.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
r=\$1; d=\$2; o=$R/out/\$r; mkdir -p \$o; T=\${_CONDOR_SCRATCH_DIR:-/tmp}/rb_\$\$; mkdir -p \$T; cd \$T; echo \$d > one.list; cp $S/macro/Fun4All_HCal.C $S/macro/HcalCalibDatasetinputs.h .
root -b -q "Fun4All_HCal.C(0,\"one.list\",\"$dsn\",\"$C/$tag/calib/HCALOUT_calib_ADC_to_ETower_\$r.root\",\"$C/$tag/calib/HCALIN_calib_ADC_to_ETower_\$r.root\")" > run.log 2>&1; rc=\$?
grep -m2 "calib_ADC_to_ETower" run.log > \$o/calib_used_\$(basename \$d .root).txt; mv OUTHIST_*.root \$o/ 2>/dev/null; echo "\$r \$(basename \$d) rc \$rc"; cd /; rm -rf \$T
EOS
chmod +x $R/job.sh; grep -q sphenix_setup $R/job.sh || exit 1
printf "universe = vanilla\nexecutable = $R/job.sh\narguments = \$(r) \$(d)\noutput = $R/log/j_\$(Process).out\nerror = $R/log/j_\$(Process).err\nlog = /tmp/nagle_rb_$tag.log\nrequest_memory = 3000MB\ngetenv = False\nqueue r,d from $R/jobs.txt\n" > $R/rb.sub
cl=$(condor_submit $R/rb.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "cluster $cl $(date)"
while [ "$(condor_q $cl -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 30; done; cat $R/log/j_*.out | awk '{print $NF}' | sort | uniq -c
for r in $RUNS; do hadd -f -k $R/spec/out_$r.root $R/out/$r/OUTHIST_*.root > /dev/null 2>&1; done; head -2 $R/out/$(echo $RUNS | cut -d' ' -f1)/calib_used_*.txt | head -3
cd $R; cp $N/tsc/tgain.C .; root -l -b -q -e ".L tgain.C+" -e "tgain(\"runs.txt\",\"$R/spec\",\"g_new\")" > /dev/null 2>&1; root -l -b -q -e ".L tgain.C+" -e "tgain(\"runs.txt\",\"$S/spec\",\"g_cmu\")" > /dev/null 2>&1
python3 - <<'EOP'
import numpy as np
for nm, lab in (('g_cmu', 'C_mu file only (one per dataset)'), ('g_new', 'new per-run file')):
    ix = np.loadtxt(nm + '.idx', ndmin=2); a = np.fromfile(nm + '.f32', np.float32).reshape(-1, 2, 1536, 2)
    for i, r in enumerate(ix[:, 0].astype(int)):
        for c, cn in ((1, 'OHCal'), (0, 'IHCal')):
            g = a[i, c, :, 0].astype(float); n = a[i, c, :, 1]; e = np.repeat(np.arange(24), 64); p = np.tile(np.arange(64), 24)
            ok = (n >= 200) & (g > 0.3) & ~(((e <= 4) | (e >= 21)) & (p >= 12) & (p <= 20)); x = np.log(g[ok]); x -= np.median(x); rr = 1.4826 * np.median(np.abs(x))
            print('%-34s run %d %s: towers %d, tower gain against its ring, robust rms %.2f%%, rms %.2f%%, beyond 5%% %d' % (lab, r, cn, ok.sum(), 100 * rr, 100 * x.std(), (np.abs(x) > 0.05).sum()))
EOP
echo "READBACK_${tag}_DONE $(date)"
