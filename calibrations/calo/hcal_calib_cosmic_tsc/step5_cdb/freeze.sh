#!/bin/bash
# freeze.sh (2026-12-03): after fix3.sh, copy the five datasets into the read-only tag v20261203 with MD5SUMS, the test instructions and check macros,
# check every GRL run has a file, then point the macros branch (propDir) at the tag, update proposal/ and regenerate both patches
# (old patches kept as *.20261202). Nothing is deleted. Last line FREEZE_DONE.
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; C=$N/cdbfiles; V=$C/v20261203; ST=/sphenix/user/nagle/tagstage
R=/sphenix/user/nagle/ProjectGold/review; M=$R/macros_hcalprop; H=$M/calibrations/calo/hcal_calib_year2; P=$H/proposal
cd $C
until grep -q FIX3_DONE fix3.log 2>/dev/null; do sleep 60; done; echo "fix3 done, freezing $(date)"
[ -e $V ] && { echo "$V exists, stop"; exit 1; }
mkdir -p $V/check
for t in pp24 AA24 AA25 pp25 OO; do mkdir -p $V/$t; cp -a $t/calib $t/status $t/table.txt $t/make_out.txt $V/$t/; done
cp check/check_prop.C check/TowCheck.C $V/check/; cp $ST/INSTRUCTIONS_TO_TEST.md $V/
G=/sphenix/user/anjsmenon/work_2026/RunList/Physics/Calo/goodRuns/grls/
for p in "pp24 run2pp_ana509_2024p022_v001" "AA24 run2auau_ana509_2024p022_v001" "AA25 run3auau_pro001_pcdb001_v001" "pp25 run3pp_new_newcdbtag_v008" "OO run3oo_pro001_pcdb001_v001"; do
  set -- $p; ls $V/$1/calib | grep HCALOUT | sed 's/.*_\([0-9]*\)\.root/\1/' | sort -u > /tmp/nag_tag_$1.txt; awk '{print $1+0}' $G${2}_dst_calofitting_grl.list | sort -u > /tmp/nag_tgrl_$1.txt
  echo "$1: runs $(wc -l < /tmp/nag_tag_$1.txt), calib files $(ls $V/$1/calib | wc -l), status files $(ls $V/$1/status | wc -l), GRL runs without a file $(comm -13 /tmp/nag_tag_$1.txt /tmp/nag_tgrl_$1.txt | wc -l)"
done
cd $V; find . -type f ! -name MD5SUMS | sort | xargs md5sum > MD5SUMS; echo "md5 $(wc -l < MD5SUMS) files, $(du -sh $V | cut -f1)"
chmod -R a-w $V; chmod u+w $V; echo "read-only $(date)"
# git branch: propDir -> tag, scripts of tonight into proposal/
cd $M
sed -i "s#cosinv/newprod/cdbfiles/\(pp24\|AA24\|AA25\|pp25\|OO\)\"#cosinv/newprod/cdbfiles/v20261203/\1\"#" $H/HcalCalibDatasetinputs.h; grep -c "cdbfiles/v20261203/" $H/HcalCalibDatasetinputs.h
cp $C/cdbmake.py $C/fix2.sh $C/fix3.sh $C/freeze.sh $C/check/check_prop.C $C/check/TowCheck.C $ST/INSTRUCTIONS_TO_TEST.md $P/5_cdb/
cp $ST/tscfix.py $ST/go2.sh $P/3_tsc/; cp $ST/README.md $P/README.md
git add -A calibrations/calo/hcal_calib_year2; git diff --cached --stat | tail -1
cd $R/patches_hcalprop; for f in *.patch; do [ -e $f.20261202 ] || mv $f $f.20261202; done
(cd $M; git diff --cached) > macros_hcal-calib-proposal.patch; (cd $R/coresoftware_hcalprop; git diff --cached; git diff) > coresoftware_hcal-litecaloeval-trigbit.patch
ls -l $R/patches_hcalprop; grep -c "^diff --git" macros_hcal-calib-proposal.patch
echo "FREEZE_DONE $(date)"
