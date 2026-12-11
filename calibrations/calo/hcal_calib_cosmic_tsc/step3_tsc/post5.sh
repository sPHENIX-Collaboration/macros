#!/bin/bash
# post5.sh <tag> <icm> <bounds> (nohup on sphnxuser01): closure step of go2.sh redone with the sphenix setup inside the condor job script
# (go2.sh wrote job5.sh without it, 2026-12-02), then closure2.py and xfer.py as in go2.sh. Last line POST5_<tag>_DONE.
tag=$1; icm=$2; bnd=$3
N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; W=$N/tsc/ds
case $tag in AA25N) S=$N/aa25spec;; PP24N) S=$N/pp24spec;; esac
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
cd $W; mkdir -p $tag/str5 $tag/log
cat > $tag/job5b.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
cd $W; root -l -b -q "stretch2.C(\"$tag/chunk_\$1.txt\",\"$S/spec\",\"$tag/str5/s_\$1\",5,\"$tag\",$icm,\"$bnd\")"
EOS
chmod +x $tag/job5b.sh; grep -q sphenix_setup $tag/job5b.sh || { echo "no setup line"; exit 1; }
printf "universe = vanilla\nexecutable = $W/$tag/job5b.sh\narguments = \$(c)\noutput = $tag/log/j5b_\$(c).out\nerror = $tag/log/j5b_\$(c).err\nlog = /tmp/nagle_ds5b_$tag.log\nrequest_memory = 4000MB\ngetenv = False\nqueue c from (\n$(for f in $tag/chunk_??.txt; do c=$(basename $f .txt); echo ${c#chunk_}; done)\n)\n" > $tag/j5b.sub
cl=$(condor_submit $tag/j5b.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "closure cluster $cl $(date)"
while [ "$(condor_q $cl -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 60; done
ls $tag/str5 | wc -l; tail -n 2 $tag/log/j5b_00.err
python3 closure2.py $tag 2>&1 | grep -v Warn
if [ $tag = AA25N ]; then python3 xfer.py AuAu24 AuAu25new AA24 AA25N 2>&1 | grep against; python3 xfer.py AuAu25group AuAu25new .. AA25N 2>&1 | grep against; fi
if [ $tag = PP24N ]; then python3 xfer.py pp24new pp25 PP24N pp25 2>&1 | grep against; python3 xfer.py pp24new_from48795 pp25 PP24N pp25 48795 2>&1 | grep against; python3 xfer.py pp24group pp24new pp24 PP24N 2>&1 | grep against; fi
echo "POST5_${tag}_DONE $(date)"
