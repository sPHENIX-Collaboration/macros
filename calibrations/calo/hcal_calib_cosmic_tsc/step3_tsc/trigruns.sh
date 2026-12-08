#!/bin/bash
# trigruns.sh "<GL1 trigger name>" <file with run numbers> (2026-12-07)
# Prints the runs of the list in which the named trigger is enabled (scaledown >= 0), whatever bit carries it.
# Names from the DAQ database table gl1_triggernames (runnumber, runnumber_last, index, triggername); replaces "scaledown12 >= 0" typed in the scripts.
name="$1"; list="$2"; R=$(tr '\n' ',' < "$list" | sed 's/,$//'); q() { psql -h sphnxdaqdbreplica -d daq -At -F' ' -c "$1"; }
q "select distinct t.index from gl1_triggernames t, gl1_scaledown s where s.runnumber in ($R) and s.runnumber between t.runnumber and t.runnumber_last and t.triggername = '$name' order by 1" | while read idx; do
  q "select s.runnumber from gl1_scaledown s, gl1_triggernames t where s.runnumber in ($R) and s.runnumber between t.runnumber and t.runnumber_last and t.triggername = '$name' and t.index = $idx and s.scaledown$(printf %02d $idx) >= 0"
done | sort -n | uniq
