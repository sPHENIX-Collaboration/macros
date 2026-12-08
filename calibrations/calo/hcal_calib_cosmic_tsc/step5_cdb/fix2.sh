#!/bin/bash
# fix2.sh (2026-12-02 ~22h EST): TSC tables rebuilt with fit values kept down to 0.3 (was 0.5, which set half-height towers in their low state,
# fit 0.45-0.50, to 1 and left them 50% low in the files). Rewrites the CDB files of all five datasets and redoes the Au+Au read-backs.
# Old outputs are moved to <tag>_tsc05 and readback/<tag>_tsc05, nothing is deleted. Last line FIX2_DONE.
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; C=$N/cdbfiles
echo "start $(date)"
python3 $N/tsc/tscfix.py 0.3 write | grep wrote
cd $C
cp cdbmake.py cdbmake_tsc05.py
sed -i "s#\(tsc_table[A-Za-z0-9_]*\.txt\)'#\1.lo0.30'#g" cdbmake.py
grep -o "tsc_table[A-Za-z0-9_.]*" cdbmake.py | sort | uniq -c
for t in AA25 AA24 OO pp25 pp24; do
  [ -d ${t}_tsc05 ] || mv $t ${t}_tsc05
  bash cdbjobs.sh $t > cdbjobs2_$t.log 2>&1; grep -v "^To monitor" cdbjobs2_$t.log | cut -c1-330
done
[ -d readback/AA25_tsc05 ] || mv readback/AA25 readback/AA25_tsc05
bash readback.sh AA25 aa25spec run2auau 74244 77195 > readback2_AA25.log 2>&1; grep "per-run\|C_mu" readback2_AA25.log
[ -d readback/AA24_tsc05 ] || mv readback/AA24 readback/AA24_tsc05
bash readback.sh AA24 aa24spec run2auau 54693 54684 > readback2_AA24.log 2>&1; grep "per-run\|C_mu" readback2_AA24.log
echo "FIX2_DONE $(date)"
