#!/bin/bash
# cdbjobs.sh <tag> (nohup on sphnxuser01): cdbmake.py <tag>, then write all files with cdbwrite.C in condor chunks of 1000 rows, then read every file back (cdbread.C). Last line CDBJOBS_<tag>_DONE.
tag=$1; C=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
cd $C; python3 cdbmake.py $tag 2>&1 | grep -v Warn; n=$(wc -l < $tag/table.txt); mkdir -p $tag/log; rm -f $tag/chunks.txt
for ((a = 0; a < n; a += 1000)); do echo "$a $((a + 1000))" >> $tag/chunks.txt; done
cat > $tag/job.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
cd $C; root -l -b -q "cdbwrite.C(\"$tag/table.txt\",\$1,\$2)" 2>&1 | tail -1; root -l -b -q "cdbread.C(\"$tag/table.txt\",\$1,\$2)" 2>&1 | tail -1
EOS
chmod +x $tag/job.sh; grep -q sphenix_setup $tag/job.sh || exit 1
printf "universe = vanilla\nexecutable = $C/$tag/job.sh\narguments = \$(a) \$(b)\noutput = $tag/log/w_\$(a).out\nerror = $tag/log/w_\$(a).err\nlog = /tmp/nagle_cdbw_$tag.log\nrequest_memory = 2000MB\ngetenv = False\nqueue a,b from $tag/chunks.txt\n" > $tag/w.sub
cl=$(condor_submit $tag/w.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "write cluster $cl, rows $n, $(date)"
while [ "$(condor_q $cl -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 30; done
cat $tag/log/w_*.out | awk '/cdbwrite/{w+=$3} /cdbread/{r+=$3; if ($(NF-2)+0 > m) m = $(NF-2)+0; x+=$NF} END {print "written", w, "read back", r, "max rel diff", m, "mismatches", x}'
echo "files $(ls $tag/calib | wc -l) calib, $(ls $tag/status | wc -l) status, $(du -sh $tag | cut -f1)"; echo "CDBJOBS_${tag}_DONE $(date)"
