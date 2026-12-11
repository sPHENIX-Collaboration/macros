#!/bin/bash
# cdbjobsD.sh <ds> (2026-12-07, nohup on a login node): write the files of cdbfilesD_20261208/<ds>/table.txt and table_global.txt (cdbwriteD.C = cdbwrite.C with version 20261208)
# in condor chunks of 1000 rows and read every file back (cdbread.C). Last line CDBJOBSD_<ds>_DONE.
ds=$1; N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; C=$N/cdbfilesD_20261208
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
cd $C; [ -e $ds/chunks.txt ] && { echo "$ds/chunks.txt exists, stop"; exit 1; }
[ -e cdbwriteD.C ] || sed -e 's/"version", 20261202/"version", 20261208/; s/void cdbwrite(/void cdbwriteD(/' $N/cdbfiles/cdbwrite.C > cdbwriteD.C
[ -e cdbread.C ] || cp $N/cdbfilesC_20261207/cdbread.C .
grep -c 20261208 cdbwriteD.C; n=$(wc -l < $ds/table.txt); mkdir -p $ds/log
for ((a = 0; a < n; a += 1000)); do echo "$a $((a + 1000))" >> $ds/chunks.txt; done
cat > $ds/job.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
cd $C; root -l -b -q "cdbwriteD.C(\"$ds/table.txt\",\$1,\$2)" 2>&1 | tail -1; root -l -b -q "cdbread.C(\"$ds/table.txt\",\$1,\$2)" 2>&1 | tail -1
EOS
chmod +x $ds/job.sh
printf "universe = vanilla\nexecutable = $C/$ds/job.sh\narguments = \$(a) \$(b)\noutput = $ds/log/w_\$(a).out\nerror = $ds/log/w_\$(a).err\nlog = /tmp/nagle_cdbwD_$ds.log\nrequest_memory = 2000MB\ngetenv = False\nqueue a,b from $ds/chunks.txt\n" > $ds/w.sub
cl=$(condor_submit $ds/w.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "write cluster $cl, rows $n, $(date)"
while [ "$(condor_q $cl -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 30; done
cat $ds/log/w_*.out | awk '/cdbwrite/{w+=$3} /cdbread/{r+=$3; if ($(NF-2)+0 > m) m = $(NF-2)+0; x+=$NF} END {print "written", w, "read back", r, "max rel diff", m, "mismatches", x}'
root -l -b -q "cdbwriteD.C(\"$ds/table_global.txt\")" 2>&1 | tail -1; ls $ds/global
echo "files $(ls $ds/calib | wc -l) calib, $(ls $ds/status | wc -l) status, $(du -sh $ds | cut -f1)"; echo "CDBJOBSD_${ds}_DONE $(date)"
