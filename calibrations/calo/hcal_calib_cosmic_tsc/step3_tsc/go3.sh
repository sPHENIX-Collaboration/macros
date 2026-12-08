#!/bin/bash
# go3.sh <tag> <area> <dsn> <cml> <icm> <bnd> <dataset> <prodtag> <K> (nohup on sphnxuser01), 2026-12-03: the ALL-SEGMENT TSC pass, candidate final.
# As go2.sh (same group macro copy, our C_mu at 21 C, GL1 bit 12, then dsnight.sh, all-run TSC table with the 0.3 clamp, closure2.py), with
#   - every DST_CALOFITTING segment of the runs with bit 12 enabled, <prodtag> of <dataset> from the FileCatalog, K segments per condor job;
#   - the macro copy reads only the towers it uses (BranchSelect off for TOWERS_CEMC, TOWERS_SEPD, TOWERS_ZDC; checked bin by bin against the
#     unchanged macro on one segment, allseg_timing/), which removes 86% of the bytes;
#   - kept for later adjustments: one spectra file pair per job (every m-th segment of a run, 1 MeV OHCal / 0.1 MeV IHCal), one per run
#     (spec/out_<run>.root), the dsnight blocks and halves, all fit dumps; manifest.txt (job, run, first and last segment, files) and the job logs.
#   - resubmits failed or missing jobs once before merging.
# Nothing existing is overwritten: the area must be new. Last line GO3_<tag>_DONE.
tag=$1; area=$2; dsn=$3; cml=$4; icm=$5; bnd=$6; dset=$7; ptag=$8; K=$9
N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; A=$N/allseg; S=$A/$area; W=$N/tsc/ds; P=$N/prop/cdb
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
wq() { while [ "$(condor_q $1 -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 300; done; }
[ -e $S ] && { echo "$S exists, stop"; exit 1; }
[ -e $W/$tag ] && { echo "$W/$tag exists, stop"; exit 1; }
mkdir -p $S/lists $S/log $S/out $S/macro; cd $S; echo "start $tag $(date)"
cp $A/macro/Fun4All_HCal.C $A/macro/HcalCalibDatasetinputs.h macro/
psql -h sphnxdbreplica -d FileCatalog -At -F' ' -c "select runnumber, segment, filename from datasets where dsttype='DST_CALOFITTING' and dataset='$dset' and tag='$ptag' order by runnumber, segment" > allfiles.txt
echo "segments in the catalog $(wc -l < allfiles.txt), runs $(awk '{print $1}' allfiles.txt | sort -u | wc -l)"
R=$(awk '{print $1}' allfiles.txt | sort -u | paste -sd,)
echo "$R" | tr ',' '\n' > allruns.txt; $(dirname $0)/trigruns.sh "${TRIGNAME:-MBD N&S >= 1, vtx < 10 cm}" allruns.txt > physruns.txt; echo "runs with bit 12: $(wc -l < physruns.txt)"   # 2026-12-07: runs with the trigger of this name enabled (TRIGNAME), was scaledown12>=0
# job lists: m = ceil(n / K) jobs per run of n segments, job c takes every m-th segment from c, so each job samples the whole run.
# priority = -(100 c / m): condor runs the same fraction of every run of every dataset first, a pass stopped early is an unbiased fraction.
awk -v K=$K 'FNR==1{pass++} pass==1{ok[$1]=1; next} pass==2{if ($1 in ok) n[$1]++; next}
  ($1 in ok){ m = int((n[$1] + K - 1) / K); i = idx[$1]++; c = i % m; f = sprintf("lists/%d_%04d.list", $1, c); print $3 >> f; close(f)
    key = $1 " " c; if (!(key in seen)) { seen[key] = 1; order[++q] = key; M[key] = m } cnt[key]++ }
  END { for (j = 1; j <= q; j++) { split(order[j], a, " "); printf "%d %04d %d %d %d\n", a[1], a[2], M[order[j]], cnt[order[j]], -int(100 * a[2] / M[order[j]]) } }' physruns.txt allfiles.txt allfiles.txt > manifest.txt
awk '{print $1, $2, $5}' manifest.txt > jobs.txt; echo "jobs $(wc -l < jobs.txt), segments $(awk '{s += $4} END {print s}' manifest.txt) (manifest: run job jobs_in_run segments priority)"
cat > job3.sh <<EOS
#!/bin/bash
# job3.sh <run> <chunk>: spectra of the K segments in lists/<run>_<chunk>.list, one file pair per job
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
r=\$1; c=\$2; o=$S/out/\$r; mkdir -p \$o; T=\${_CONDOR_SCRATCH_DIR:-/tmp}/${tag}_\$\$; mkdir -p \$T; cd \$T; cp $S/lists/\${r}_\${c}.list in.list
cp $S/macro/Fun4All_HCal.C $S/macro/HcalCalibDatasetinputs.h .
t0=\$(date +%s); root -b -q "Fun4All_HCal.C(0,\"in.list\",\"$dsn\",\"$P/cmu_ohcal_${cml}_21C.root\",\"$P/cmu_ihcal_${cml}_21C.root\")" > run.log 2>&1; rc=\$?
n=\$(ls OUTHIST_*.root 2>/dev/null | wc -l); for f in OUTHIST_*.root; do [ -e "\$f" ] && mv \$f \$o/\${f%.root}_c\${c}.root; done
echo "\$r \$c rc \$rc files \$n sec \$((\$(date +%s) - t0))"; tail -n 5 run.log; cd /; rm -rf \$T
EOS
chmod +x job3.sh; grep -q sphenix_setup job3.sh || { echo "job3.sh has no setup line"; exit 1; }
mksub() { printf "universe = vanilla\nexecutable = $S/job3.sh\narguments = \$(r) \$(c)\npriority = \$(p)\noutput = log/j_\$(r)_\$(c).out\nerror = log/j_\$(r)_\$(c).err\nlog = /tmp/nagle_${tag}_go3.log\nrequest_memory = 3000MB\ngetenv = False\nqueue r,c,p from $1\n" > $2; }
mksub jobs.txt spec.sub; cl=$(condor_submit spec.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "spectra cluster $cl $(date)"; wq $cl; echo "spectra done $(date)"
# one resubmission of jobs without rc 0 and two files
while read r c p; do grep -q "rc 0 files 2" log/j_${r}_${c}.out 2>/dev/null || echo "$r $c $p"; done < jobs.txt > redo1.txt; echo "to redo $(wc -l < redo1.txt)"
if [ -s redo1.txt ]; then mkdir -p log/first; while read r c p; do mv log/j_${r}_${c}.out log/j_${r}_${c}.err log/first/ 2>/dev/null; done < redo1.txt
  mksub redo1.txt redo1.sub; cl=$(condor_submit redo1.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "redo cluster $cl"; wq $cl; fi
while read r c p; do grep -q "rc 0 files 2" log/j_${r}_${c}.out 2>/dev/null || echo "$r $c"; done < jobs.txt > failed.txt; echo "failed after redo $(wc -l < failed.txt) $(date)"
grep -h " rc " log/j_*.out | awk '{n++; s += $8} END {print "jobs", n, "mean sec per job", s / n}'
mkdir -p spec; for r in $(ls out); do n=$(ls out/$r/OUTHIST_*.root 2>/dev/null | wc -l); [ $n -lt 2 ] && continue; hadd -f -k spec/out_$r.root out/$r/OUTHIST_*.root > /dev/null 2>&1; done; echo "merged $(ls spec | wc -l) runs $(date)"
du -sh out spec
# proposal chain, as go2.sh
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
cp = {l.split()[0]: np.array(l.split()[2:], float) for l in open('%s/cp_dump0.txt' % tag)}; o = open('tsc_table_%s.txt' % tag, 'w'); o.write('# tsc_table_%s.txt, all-run TSC in every block, clamp 0.3 to 1.3\n' % tag)
for d in (0, 1):
    A = tscn(cp['all_b0.02_ih_0.20_1.00']) if d == 0 else tscn(np.where(cen, cp['all_b0.04_oh_1.00_2.50'], cp['all_b0.04_oh_1.20_2.50']))
    for j in range(1, nb + 1): o.write('%d %d ' % (d, j) + ' '.join('%.6f' % x for x in A) + '\n')
o.close()
EOP
mkdir -p $tag/str5 $tag/log
cat > $tag/job5.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
cd $W; root -l -b -q "stretch2.C(\"$tag/chunk_\$1.txt\",\"$S/spec\",\"$tag/str5/s_\$1\",5,\"$tag\",$icm,\"$bnd\")"
EOS
chmod +x $tag/job5.sh
printf "universe = vanilla\nexecutable = $W/$tag/job5.sh\narguments = \$(c)\noutput = $tag/log/j5_\$(c).out\nerror = $tag/log/j5_\$(c).err\nlog = /tmp/nagle_ds5_$tag.log\nrequest_memory = 4000MB\ngetenv = False\nqueue c from (\n$(for f in $tag/chunk_??.txt; do c=$(basename $f .txt); echo ${c#chunk_}; done)\n)\n" > $tag/j5.sub
cl=$(condor_submit $tag/j5.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); wq $cl
python3 closure2.py $tag 2>&1 | grep -v Warn
echo "GO3_${tag}_DONE $(date)"
