#!/bin/tcsh

source /opt/sphenix/core/bin/sphenix_setup.csh -n new

if ( -e ../setup_local.csh ) then
    source ../setup_local.csh
endif

if ( $#argv != 1 ) then
    echo "Usage: $0 PROCESS"
    exit 1
endif

set PROCESS = $1
@ LINE = $PROCESS + 1

set RUNNUMBER = `sed -n "${LINE}p" ../alltpc_runlist_CDB.txt`

if ("$RUNNUMBER" == "") then
    echo "ERROR: no run number for process ${PROCESS}"
    exit 1
endif

echo "Condor process: ${PROCESS}"
echo "Run number:     ${RUNNUMBER}"

set PAYLOAD = "../DeadAnalysis/CDB_Files/tpc_dead_channels_${RUNNUMBER}.root"

root -l -b -q "make_tpc_dead_cdb.C(${RUNNUMBER})"

set ROOT_STATUS = $status

if ( $ROOT_STATUS != 0 ) then
    echo "ERROR: CDB generation failed for run ${RUNNUMBER}"
    exit $ROOT_STATUS
endif

if ( ! -s "$PAYLOAD" ) then
    echo "ERROR: missing or empty CDB payload for run ${RUNNUMBER}"
    exit 2
endif

echo "SUCCESS: validated CDB payload for run ${RUNNUMBER}"

exit 0
