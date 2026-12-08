#!/bin/bash
# fix3.sh (2026-12-02 23h EST): after fix2.sh, rewrite AA25 with cdbmake.py that also takes the group's GRL runs (adds 76098, the one AA25 GRL run
# without DST_CALOFITTING); AA24, OO, pp25, pp24 already got the GRL runs inside fix2.sh (cdbmake.py was updated while it ran AA25). Last line FIX3_DONE.
C=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles; cd $C
until grep -q FIX2_DONE fix2.log; do sleep 60; done
bash cdbjobs.sh AA25 > cdbjobs3_AA25.log 2>&1; grep -v "^To monitor" cdbjobs3_AA25.log | cut -c1-330
for t in pp24 AA24 AA25 pp25 OO; do echo "$t files $(ls $t/calib | grep -c HCALOUT)"; done
echo "FIX3_DONE $(date)"
