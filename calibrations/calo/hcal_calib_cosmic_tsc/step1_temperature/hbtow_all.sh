#!/bin/bash
# hbtow_all.sh (nohup on the login node, database queries only): per-tower heartbeat temperature for every physics run with more than 500k events, all five datasets -> hb_tow_all_<k>.csv, then sector medians tsec_all.txt
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 >/dev/null 2>&1
cd /sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/physT; date
for f in hbtow_all_?.sql; do k=${f#hbtow_all_}; k=${k%.sql}; psql -h sphnxdaqdbreplica.sdcc.bnl.gov -U phnxro daq -At -F, -f $f > hb_tow_all_$k.tmp 2>> hbtow_all.err && mv hb_tow_all_$k.tmp hb_tow_all_$k.csv; wc -l hb_tow_all_$k.csv; date; done
nice python3 tsec_all.py 2>&1 | grep -v Warn; date; echo HBTOW_ALL_DONE
