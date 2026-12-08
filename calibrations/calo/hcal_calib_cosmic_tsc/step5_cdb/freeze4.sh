#!/bin/bash
# freeze4.sh (2026-12-07, nohup on sphnxuser02): tag v20261208 = cdbfilesD_20261208 (after the Calo Calib meeting of 2026-12-07):
# half-height state run by run in all five datasets with exactly a factor 2, TSC refitted on state-corrected spectra, IHCal (10,18)/(10,19) recovered,
# proposed global bad-tower map per dataset. Read-only copy with MD5SUMS, GRL coverage, comparison with v20261207, reconstruction read-back of one segment per dataset,
# macros worktree propDir -> v20261208, then codeupd.sh (scripts + patches). v20261207 is not touched. Nothing uploaded, committed or pushed. Last line FREEZE4_DONE.
N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; C=$N/cdbfiles; D=$N/cdbfilesD_20261208; O=$C/v20261207; V=$C/v20261208
R=/sphenix/user/nagle/ProjectGold/review; H=$R/macros_hcalprop/calibrations/calo/hcal_calib_year2
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
until grep -q AA24U2_DONE $N/aa24u_part2.log 2>/dev/null; do sleep 60; done
for t in pp24 AA24 AA25 pp25 OO; do grep -q "CDBJOBSD_${t}_DONE" $N/cdbjobsD_$t.log || { echo "$t files not done, stop"; exit 1; }; echo "$t: $(grep -h 'mismatches' $N/cdbjobsD_$t.log | awk '{s+=$NF; n++} END {print n" read-back lines, mismatches "s}')"; done
[ -e $V ] && { echo "$V exists, stop"; exit 1; }
mkdir -p $V/check
for t in pp24 AA24 AA25 pp25 OO; do mkdir -p $V/$t; cp -a $D/$t/calib $D/$t/status $D/$t/global $D/$t/table.txt $D/$t/table_global.txt $D/$t/make_out.txt $V/$t/; done
cp $O/check/check_prop.C $O/check/TowCheck.C $V/check/; cp $N/cdbmakeD.py $N/cdbjobsD.sh $N/states5.py $N/mkst.py $N/tsc/ds/stretch3.C $N/tsc/ds/refitS.sh $V/check/; cp $N/states5/*.txt $V/check/ 2>/dev/null
sed -e 's/v20261207/v20261208/g' $O/INSTRUCTIONS_TO_TEST.md > $V/INSTRUCTIONS_TO_TEST.md
cat >> $V/INSTRUCTIONS_TO_TEST.md <<'EOT'

## What is new in v20261208 (2026-12-07, after the Calo Calib meeting)

Tag v20261208 is a frozen, read-only copy. The tag shown at the meeting, v20261207, stays as it is.

- Half-height towers: the state of every tower in every run is found from collisions with one method in all five datasets (p+p included).
  A run in the low state gets exactly a factor 2 on top of C_mu x F(T) / TSC. The TSC is fitted after that factor.
- A low-state tower no longer enters the eta-ring normalization of the TSC at half its value (six ring and dataset cases were 2% low in v20261207).
- IHCal (10,18) and (10,19): status good (0), except in runs where the tower has no counts.
- New folder `<ds>/global/`: `<DET>_GlobalBadTowerMap_<first run>-<last run>.root`, the towers masked in every run of the dataset (same key and field `status`
  as the per-run map). To use it instead of the map in the CDB: `CaloTowerStatus::set_directURL_globalHotMap(file)`. For Au+Au 2024 this is needed to get the
  recovered pair back, because the global map in the CDB (runs 54128-54974) masks it.
- `check/` holds the scripts that made the tables (`states5.py`, `mkst.py`, `stretch3.C`, `refitS.sh`, `cdbmakeD.py`, `cdbjobsD.sh`) and the state summary per dataset.
EOT
G=/sphenix/user/anjsmenon/work_2026/RunList/Physics/Calo/goodRuns/grls/
for p in "pp24 run2pp_ana509_2024p022_v001" "AA24 run2auau_ana509_2024p022_v001" "AA25 run3auau_pro001_pcdb001_v001" "pp25 run3pp_new_newcdbtag_v008" "OO run3oo_pro001_pcdb001_v001"; do
  set -- $p; ls $V/$1/calib | grep HCALOUT | sed 's/.*_\([0-9]*\)\.root/\1/' | sort -u > /tmp/nag_tag8_$1.txt; awk '{print $1+0}' $G${2}_dst_calofitting_grl.list | sort -u > /tmp/nag_tgrl8_$1.txt
  echo "$1: runs $(wc -l < /tmp/nag_tag8_$1.txt), calib files $(ls $V/$1/calib | wc -l), status files $(ls $V/$1/status | wc -l), global files $(ls $V/$1/global | wc -l), runs as in v20261207 $(ls $O/$1/calib | grep -c HCALOUT), GRL runs without a file $(comm -13 /tmp/nag_tag8_$1.txt /tmp/nag_tgrl8_$1.txt | wc -l)"
done
python3 - $O $V <<'EOP'
import sys, os, numpy as np
O, V = sys.argv[1:3]
def rd(d):
    D = {}
    for fn in ('table.txt', 'table_status.txt'):
        f = d + '/' + fn
        if not os.path.exists(f): continue
        for l in open(f):
            w = l.split()
            if w[0] == 'C': D[(w[1], int(w[2]))] = np.array(w[7:], float)
            if w[0] == 'S': D[('S' + w[1], int(w[2]))] = np.array(w[7:], float)
    return D
def rob(x): x = x[np.isfinite(x)]; return 1.4826 * np.median(np.abs(x - np.median(x)))
for t in ('pp24', 'AA24', 'AA25', 'pp25', 'OO'):
    a, b = rd('%s/%s' % (O, t)), rd('%s/%s' % (V, t))
    for det in ('HCALIN', 'HCALOUT'):
        ks = [k for k in a if k[0] == det and k in b]; r = np.array([b[k] / a[k] for k in ks]); g = np.isfinite(r) & (r > 0)
        sa = np.array([a[('S' + det, k[1])] for k in ks if ('S' + det, k[1]) in a and ('S' + det, k[1]) in b]); sb = np.array([b[('S' + det, k[1])] for k in ks if ('S' + det, k[1]) in a and ('S' + det, k[1]) in b])
        m = (sb > 0).mean(axis=1) * 100 if len(sb) else np.zeros(1)
        print('%s %s: runs %d (old %d, new %d), new/old GeV per ADC median %.5f, robust spread %.3f%%, within 0.1%% %.2f%%, beyond 2%% %.3f%%; status rows compared %d, values changed %d (old masked %d, new masked %d); masked per run mean %.2f%% worst %.2f%%, in every run %d'
              % (t, det, len(ks), sum(k[0] == det for k in a), sum(k[0] == det for k in b), np.median(r[g]), rob(r[g]) * 100, 100 * (np.abs(r[g] - 1) < 1e-3).mean(), 100 * (np.abs(r[g] - 1) > 0.02).mean(),
                 len(sa), int((sa != sb).sum()) if len(sa) else -1, int((sa > 0).sum()) if len(sa) else -1, int((sb > 0).sum()) if len(sb) else -1, m.mean(), m.max(), int((sb > 0).all(axis=0).sum()) if len(sb) else -1))
EOP
# reconstruction read-back, one segment per dataset (check_prop.C as for the earlier tags)
mkdir -p /sphenix/user/nagle/finalcheck_20261208; cd /sphenix/user/nagle/finalcheck_20261208; cp $V/check/check_prop.C $V/check/TowCheck.C .
for t in pp24 AA24 AA25 pp25 OO; do f=$(awk -v t=$t '$1==t {print $3; exit}' $N/qaB/jobs2.txt); echo "read-back $t $f"; root -l -b -q "check_prop.C(\"$f\",\"$V/$t\",200)" 2>&1 | grep "^FILE\|TOWCHECK" | head -8 | cut -c1-300; done
cd $V; find . -type f ! -name MD5SUMS | sort | xargs md5sum > MD5SUMS; echo "md5 $(wc -l < MD5SUMS) files, $(du -sh $V | cut -f1)"
chmod -R a-w $V; chmod u+w $V; echo "read-only $(date)"
echo "propDir lines v20261207: $(grep -c 'cdbfiles/v20261207/' $H/HcalCalibDatasetinputs.h)"; sed -i "s#cdbfiles/v20261207/#cdbfiles/v20261208/#" $H/HcalCalibDatasetinputs.h; echo "propDir lines v20261208: $(grep -c 'cdbfiles/v20261208/' $H/HcalCalibDatasetinputs.h)"
cp $N/freeze4.sh $H/hcal_calib_cosmic_tsc/step5_cdb/freeze4.sh
bash /sphenix/user/nagle/codeupd.sh
echo "FREEZE4_DONE $(date)"
