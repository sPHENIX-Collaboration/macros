#!/bin/bash
# freeze2.sh (2026-12-05): tag v20261205 = every-segment TSC for p+p 2024, Au+Au 2024, p+p 2025, O+O (cdbfilesA_20261205) + Au+Au 2025 unchanged from v20261203.
# Read-only copy with MD5SUMS, GRL coverage, comparison with v20261203, route A reconstruction check on one O+O segment, macros branch propDir -> new tag
# (old patches kept as *.20261203). Nothing deleted, nothing committed or pushed. Last line FREEZE2_DONE.
N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; C=$N/cdbfiles; A=$N/cdbfilesA_20261205; O=$C/v20261203; V=$C/v20261205
R=/sphenix/user/nagle/ProjectGold/review; M=$R/macros_hcalprop; H=$M/calibrations/calo/hcal_calib_year2; P=$H/proposal
until grep -q MKA_DONE $A/night.log 2>/dev/null; do sleep 120; done; echo "files built $(date)"; grep "CDBJOBS\|mismatch\|files " $A/night.log
[ -e $V ] && { echo "$V exists, stop"; exit 1; }
mkdir -p $V/check
for t in pp24 AA24 pp25 OO; do mkdir -p $V/$t; cp -a $A/$t/calib $A/$t/status $A/$t/table.txt $A/$t/make_out.txt $V/$t/; done
mkdir -p $V/AA25; cp -r $O/AA25/calib $O/AA25/status $O/AA25/table.txt $O/AA25/make_out.txt $V/AA25/; chmod -R u+w $V/AA25
cp $O/check/check_prop.C $O/check/TowCheck.C $V/check/; cp $A/cdbmake.py $V/check/cdbmake_v20261205.py
sed -e 's/v20261203/v20261205/g' -e '4s/.*/Tag v20261205 is a frozen, read-only copy made 2026-12-05. It replaces v20261203 for p+p 2024, Au+Au 2024, p+p 2025 and O+O, whose TSC now comes from every DST segment (Au+Au 2025 is unchanged). v20261203 stays as it is./' $O/INSTRUCTIONS_TO_TEST.md > $V/INSTRUCTIONS_TO_TEST.md
G=/sphenix/user/anjsmenon/work_2026/RunList/Physics/Calo/goodRuns/grls/
for p in "pp24 run2pp_ana509_2024p022_v001" "AA24 run2auau_ana509_2024p022_v001" "AA25 run3auau_pro001_pcdb001_v001" "pp25 run3pp_new_newcdbtag_v008" "OO run3oo_pro001_pcdb001_v001"; do
  set -- $p; ls $V/$1/calib | grep HCALOUT | sed 's/.*_\([0-9]*\)\.root/\1/' | sort -u > /tmp/nag_tag5_$1.txt; awk '{print $1+0}' $G${2}_dst_calofitting_grl.list | sort -u > /tmp/nag_tgrl5_$1.txt
  echo "$1: runs $(wc -l < /tmp/nag_tag5_$1.txt), calib files $(ls $V/$1/calib | wc -l), status files $(ls $V/$1/status | wc -l), GRL runs without a file $(comm -13 /tmp/nag_tag5_$1.txt /tmp/nag_tgrl5_$1.txt | wc -l)"
done
python3 - $O $V <<'EOP'
import sys, numpy as np
O, V = sys.argv[1:3]
def rd(f):
    D = {}
    for l in open(f):
        w = l.split()
        if w[0] == 'C': D[(w[1], int(w[2]))] = np.array(w[7:], float)
        if w[0] == 'S': D[('S' + w[1], int(w[2]))] = np.array(w[7:], float)
    return D
def rob(x): x = x[np.isfinite(x)]; return 1.4826 * np.median(np.abs(x - np.median(x)))
for t in ('pp24', 'AA24', 'AA25', 'pp25', 'OO'):
    a, b = rd('%s/%s/table.txt' % (O, t)), rd('%s/%s/table.txt' % (V, t))
    for det in ('HCALIN', 'HCALOUT'):
        ks = [k for k in a if k[0] == det and k in b]; r = np.array([b[k] / a[k] for k in ks]); g = np.isfinite(r) & (r > 0)
        st = sum(int((a[('S' + det, k[1])] != b[('S' + det, k[1])]).sum()) for k in ks)
        print('%s %s: runs %d (old %d, new %d), new/old GeV per ADC median %.5f, tower spread robust %.2f%%, runs identical %d, status values changed %d'
              % (t, det, len(ks), sum(k[0] == det for k in a), sum(k[0] == det for k in b), np.median(r[g]), rob(r[g]) * 100, sum(np.array_equal(a[k], b[k]) for k in ks), st))
EOP
# route A on one O+O segment
f=$(head -1 $N/allseg/oo/lists/$(ls $N/allseg/oo/lists | head -1)); r=$(basename $f | sed 's/.*-000\([0-9]*\)-.*/\1/'); echo "route A file $f run $r"
mkdir -p /sphenix/user/nagle/finalcheck_20261205; cd /sphenix/user/nagle/finalcheck_20261205; cp $V/check/check_prop.C $V/check/TowCheck.C .
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 >/dev/null 2>&1
root -l -b -q "check_prop.C(\"$f\",\"$V/OO\",200)" 2>&1 | grep "^FILE\|TOWCHECK" | head -12
cd $V; find . -type f ! -name MD5SUMS | sort | xargs md5sum > MD5SUMS; echo "md5 $(wc -l < MD5SUMS) files, $(du -sh $V | cut -f1)"
chmod -R a-w $V; chmod u+w $V; echo "read-only $(date)"
cd $M; grep -c "cdbfiles/v20261203/" $H/HcalCalibDatasetinputs.h; sed -i "s#cdbfiles/v20261203/#cdbfiles/v20261205/#" $H/HcalCalibDatasetinputs.h; grep -c "cdbfiles/v20261205/" $H/HcalCalibDatasetinputs.h
cp $A/cdbmake.py $P/5_cdb/cdbmake.py; cp $C/freeze2.sh $P/5_cdb/freeze2.sh
git add -A calibrations/calo/hcal_calib_year2; git diff --cached --stat | tail -1
cd $R/patches_hcalprop; for f in *.patch; do [ -e $f.20261203 ] || cp $f $f.20261203; done
(cd $M; git diff --cached) > macros_hcal-calib-proposal.patch; ls -l $R/patches_hcalprop | tail -6
echo "FREEZE2_DONE $(date)"
