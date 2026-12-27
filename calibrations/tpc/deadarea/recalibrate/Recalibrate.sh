#!/bin/tcsh -f
# Usage: ./Recalibrate.sh RUN QA_ROOT_FILE
if ( $#argv != 2 ) then
    echo "Usage: $0 RUN QA_ROOT_FILE"
    exit 1
endif
set run = "$argv[1]"
echo "$run" | grep -Eq '^[1-9][0-9]*$'
if ( $status != 0 ) exit 1
set input = `realpath "$argv[2]"`
if ( $status != 0 ) exit 1
if ( ! -f "$input" ) exit 1
set here = `realpath "$0"`
set here = `dirname "$here"`
set base = `dirname "$here"`
set map = "$base/tpc_electronics_with_cdb.csv"
if ( ! -f "$map" ) exit 1
if ( ! -d "$here/workspace" || ! -d "$here/synthetic_TPCMON" ) then
    echo "Run setup_directories.csh first."
    exit 1
endif
set work = "$here/workspace/run_$run"
set synthetic = "$here/synthetic_TPCMON/run_$run"
if ( -e "$work" || -e "$synthetic" ) then
    echo "ERROR: Run workspace already exists; refusing overwrite."
    exit 1
endif
source /opt/sphenix/core/bin/sphenix_setup.csh -n new
if ( $status != 0 ) exit 1
if ( -f "$base/setup_local.csh" ) then
    source "$base/setup_local.csh"
    if ( $status != 0 ) exit 1
endif
mkdir "$work"
if ( $status != 0 ) exit 1
mkdir "$synthetic"
if ( $status != 0 ) exit 1
mkdir -p "$work/work" "$work/onlmon/csv" "$work/onlmon/root" "$work/onlmon/pdf" "$work/DeadAnalysis/CDB_Files"
if ( $status != 0 ) exit 1
cd "$work/work"
if ( $status != 0 ) exit 1
root -l -b -q "${here}/MakeSyntheticOnlMon.C("${run}',"'"${input}"'","'"${synthetic}"'","'"${map}"'")'
if ( $status != 0 ) exit 1
root -l -b -q "${base}/determine/plot_tpc_epsilon_afterburner_sparse.C("${run}',"'"${map}"'","'"${synthetic}"'",false)'
if ( $status != 0 ) exit 1
set summary = "../onlmon/csv/tpc_run_summary_${run}.csv"
set detail = "../onlmon/csv/tpc_dead_channels_${run}.csv"
if ( ! -s "$summary" || ! -s "$detail" ) exit 2
grep -q "^${run},COMPLETE," "$summary"
if ( $status != 0 ) exit 2
root -l -b -q "${base}/determine/make_tpc_dead_cdb.C(${run})"
if ( $status != 0 ) exit 1
set payload = "$work/DeadAnalysis/CDB_Files/tpc_dead_channels_${run}.root"
if ( ! -s "$payload" ) exit 2
echo "SUCCESS: $payload"
exit 0
