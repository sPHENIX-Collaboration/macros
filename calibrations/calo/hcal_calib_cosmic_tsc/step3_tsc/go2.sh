#!/bin/bash
# go2.sh <tag> <spec area> <dataset name for the macro> <C_mu file label> <icm> <TSC block boundaries> (nohup on sphnxuser01): per-run spectra from the NEW production
# (DST_CALOFITTING ana588_pcdb004_v001) with an unchanged copy of the group's Fun4All_HCal.C and our C_mu files, every 20th segment of runs with GL1 bit 12 enabled,
# then merge, dsnight.sh (proposal chain + TSC fits), TSC table (all-run TSC in every block), closure (stretch2.C mode 5), closure2.py. Last line GO2_<tag>_DONE.
# 2026-12-02: PP24N (p+p 2024, spec area pp24spec) and AA25N (Au+Au 2025, aa25spec): same production, macro, trigger as AA24 (aa24spec).
tag=$1; area=$2; dsn=$3; cml=$4; icm=$5; bnd=$6
N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; S=$N/$area; W=$N/tsc/ds; P=$N/prop/cdb
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
wq() { while [ "$(condor_q $1 -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 120; done; }
cd $S; echo "start $tag $(date)"
# runs with bit 12 (MBD N&S, vtx < 10 cm) enabled; the macro requires it (LiteCaloEval set_reqMinBias, didTriggerFire(12))
R=$(awk '{print $1}' allfiles.txt | sort -u | paste -sd,)
echo "$R" | tr ',' '\n' > allruns.txt; $(dirname $0)/trigruns.sh "${TRIGNAME:-MBD N&S >= 1, vtx < 10 cm}" allruns.txt > physruns.txt; echo "runs with bit 12: $(wc -l < physruns.txt)"   # 2026-12-07: runs with the trigger of this name enabled (TRIGNAME), was scaledown12>=0
awk 'NR==FNR{ok[$1]=1; next} ($1 in ok){s=$2; sub(/\.root$/,"",s); n=split(s,a,"-"); if ((a[n]+0) % 20 == 0) print $1, $2}' physruns.txt allfiles.txt > jobs.txt; echo "jobs $(wc -l < jobs.txt)"
rm -f job.sh job2.sh; cat > job2.sh <<EOS
#!/bin/bash
# job.sh <run> <dst file>: spectra of one segment
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
r=\$1; d=\$2; o=$S/out/\$r; mkdir -p \$o; T=\${_CONDOR_SCRATCH_DIR:-/tmp}/${tag}_\$\$; mkdir -p \$T; cd \$T; echo \$d > one.list
cp $S/macro/Fun4All_HCal.C $S/macro/HcalCalibDatasetinputs.h .
root -b -q "Fun4All_HCal.C(0,\"one.list\",\"$dsn\",\"$P/cmu_ohcal_${cml}_21C.root\",\"$P/cmu_ihcal_${cml}_21C.root\")" > run.log 2>&1; rc=\$?
mv OUTHIST_*.root \$o/ 2>/dev/null; echo "\$r \$(basename \$d) rc \$rc"; cd /; rm -rf \$T
EOS
chmod +x job2.sh; grep -q sphenix_setup job2.sh || { echo "job2.sh has no setup line"; exit 1; }
printf "universe = vanilla\nexecutable = $S/job2.sh\narguments = \$(r) \$(d)\noutput = log/j_\$(Process).out\nerror = log/j_\$(Process).err\nlog = /tmp/nagle_${tag}spec.log\nrequest_memory = 3000MB\ngetenv = False\nqueue r,d from jobs.txt\n" > spec.sub
cl=$(condor_submit spec.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "spectra cluster $cl"; wq $cl; echo "spectra done $(date)"; grep -h " rc " log/j_*.out | awk '{print $NF}' | sort | uniq -c
mkdir -p spec; for r in $(ls out); do n=$(ls out/$r/OUTHIST_*.root 2>/dev/null | wc -l); [ $n -lt 2 ] && continue; hadd -f -k spec/out_$r.root out/$r/OUTHIST_*.root > /dev/null 2>&1; done; echo "merged $(ls spec | wc -l) runs $(date)"
cd $W; printf "${tag}_OH_0 $P/cmu_ohcal_${cml}_21C.root\n${tag}_IH_0 $P/cmu_ihcal_${cml}_21C.root\n" > base_$tag.txt; root -l -b -q "dumpbase.C(\"base_$tag.txt\",\"base_${tag}_dump.txt\")" 2>&1 | grep $tag
( flock 9; grep -v "^${tag}_" base_dump.txt > base_tmp_$tag.txt; cat base_tmp_$tag.txt base_${tag}_dump.txt > base_dump.txt; rm -f base_tmp_$tag.txt ) 9> base_dump.lock; wc -l base_dump.txt
./dsnight.sh $tag $icm $S/spec "$bnd" > dsnight_$tag.log 2>&1; tail -n 2 dsnight_$tag.log
nb=$(( $(echo "$bnd" | tr ',' '\n' | wc -l) + 1 ))
python3 - $tag $nb <<'EOP'
import numpy as np, sys
tag, nb = sys.argv[1], int(sys.argv[2])
e = np.repeat(np.arange(24), 64); p = np.tile(np.arange(64), 24); chim = ((e <= 4) | (e >= 21)) & (p >= 12) & (p <= 20); unb = (p <= 5) | ((p >= 26) & (p <= 37)) | (p >= 58); cen = (e >= 4) & (e <= 19)
def tscn(t):
    t = np.where((t < 0.3) | (t > 1.3), 1., t); y = t.copy()
    for i in range(24): y[e == i] = t[e == i] / np.mean(t[(e == i) & unb])
    y[chim] = 1; return y
cp = {l.split()[0]: np.array(l.split()[2:], float) for l in open('%s/cp_dump0.txt' % tag)}; o = open('tsc_table_%s.txt' % tag, 'w'); o.write('# tsc_table_%s.txt, all-run TSC in every block\n' % tag)
for d in (0, 1):
    A = tscn(cp['all_b0.02_ih_0.20_1.00']) if d == 0 else tscn(np.where(cen, cp['all_b0.04_oh_1.00_2.50'], cp['all_b0.04_oh_1.20_2.50']))
    for j in range(1, nb + 1): o.write('%d %d ' % (d, j) + ' '.join('%.6f' % x for x in A) + '\n')
o.close()
EOP
mkdir -p $tag/str5
cat > $tag/job5.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
cd $W; root -l -b -q "stretch2.C(\"$tag/chunk_\$1.txt\",\"$S/spec\",\"$tag/str5/s_\$1\",5,\"$tag\",$icm,\"$bnd\")"
EOS
chmod +x $tag/job5.sh
printf "universe = vanilla\nexecutable = $W/$tag/job5.sh\narguments = \$(c)\noutput = $tag/log/j5_\$(c).out\nerror = $tag/log/j5_\$(c).err\nlog = /tmp/nagle_ds5_$tag.log\nrequest_memory = 4000MB\ngetenv = False\nqueue c from (\n$(for f in $tag/chunk_??.txt; do c=$(basename $f .txt); echo ${c#chunk_}; done)\n)\n" > $tag/j5.sub
cl=$(condor_submit $tag/j5.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); wq $cl
python3 closure2.py $tag 2>&1 | grep -v Warn
if [ $tag = AA25N ]; then python3 xfer.py AuAu24 AuAu25new AA24 AA25N 2>&1 | grep against; python3 xfer.py AuAu25group AuAu25new .. AA25N 2>&1 | grep against; fi
if [ $tag = PP24N ]; then python3 xfer.py pp24new pp25 PP24N pp25 2>&1 | grep against; python3 xfer.py pp24new_from48795 pp25 PP24N pp25 48795 2>&1 | grep against; python3 xfer.py pp24group pp24new pp24 PP24N 2>&1 | grep against; fi
echo "GO2_${tag}_DONE $(date)"
