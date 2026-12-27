#!/bin/tcsh

#
# Establish the standard sPHENIX environment.
#
source /opt/sphenix/core/bin/sphenix_setup.csh -n new

#
# Optionally overlay a developer-specific environment.
#
if ( -e ../setup_local.csh ) then
    source ../setup_local.csh
endif

if ( $#argv != 1 ) then
    echo "Usage: $0 PROCESS"
    exit 1
endif

set PROCESS = $1
@ LINE = $PROCESS + 1

set RUNNUMBER = `sed -n "${LINE}p" ../alltpc_runlist_FILES_COMPLETE.txt`

if ("$RUNNUMBER" == "") then
    echo "ERROR: no run number for process ${PROCESS}"
    exit 1
endif

echo "Condor process: ${PROCESS}"
echo "Run number:     ${RUNNUMBER}"

set SUMMARY = "../onlmon/csv/tpc_run_summary_${RUNNUMBER}.csv"
set DETAIL = "../onlmon/csv/tpc_dead_channels_${RUNNUMBER}.csv"

# Prevent stale results from masquerading as successful execution.
rm -f "$SUMMARY" "$DETAIL"

root -l -b -q "plot_tpc_epsilon_afterburner_sparse.C(${RUNNUMBER})"
set ROOT_STATUS = $status

if ( $ROOT_STATUS != 0 ) then
    echo "ERROR: ROOT execution failed for run ${RUNNUMBER}"
    exit $ROOT_STATUS
endif

if ( ! -s "$SUMMARY" || ! -s "$DETAIL" ) then
    echo "ERROR: incomplete dead-channel analysis for run ${RUNNUMBER}"
    exit 2
endif

grep -q "^${RUNNUMBER},COMPLETE," "$SUMMARY"

if ( $status != 0 ) then
    echo "ERROR: invalid completion summary for run ${RUNNUMBER}"
    exit 2
endif

echo "SUCCESS: completed dead-channel analysis for run ${RUNNUMBER}"

exit 0
