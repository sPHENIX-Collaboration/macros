#!/bin/bash
# cmuw.sh: write the proposal C_mu maps (per period, 21 C, high state for the switching towers) as CDBTTree files with the calibration group's converter, and read them back. Offline files, NOT uploaded.
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 >/dev/null 2>&1
cd /sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/prop; mkdir -p cdb; S=/sphenix/user/nagle/ProjectGold/hcalslope/cdbwork/src
root -l -b -q "$S/writecdb.C(\"cmu_table.txt\")" 2>&1 | tail -2; root -l -b -q "$S/readback.C(\"cmu_table.txt\",\"cmu_readback.txt\")" 2>&1 | tail -1; ls -la cdb | head -14
