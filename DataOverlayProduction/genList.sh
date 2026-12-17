psql FileCatalog -t -A -c  "select filename from datasets where segment=${1} and filename like 'DST_TRIGGERED_EVENT_seb%_${3:-run3auau_pro001_pcdb001}_%' and runnumber=${2:-72955};" > test.list
