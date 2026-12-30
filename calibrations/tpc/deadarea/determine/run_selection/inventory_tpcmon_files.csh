#!/bin/tcsh -f

set input = "../../TPCMON"
set output = "../../onlmon/monitor_stats/MonitoredRuns.txt"

if ( ! -d "$input" ) then
    echo "ERROR: TPCMON input directory not found: $input"
    exit 1
endif

mkdir -p ../../onlmon/monitor_stats

echo "Inventorying TPCMON files..."

ls -U1 "$input" | grep -E '^Run_[6-8][0-9]{4}-TPCMON_[0-9]+\.root$' | sort > "${output}.tmp"

if ( $status != 0 || -z "${output}.tmp" ) then
    echo "ERROR: TPCMON inventory failed."
    exit 1
endif

mv "${output}.tmp" "$output"

echo "Inventory completed:"
wc -l "$output"
