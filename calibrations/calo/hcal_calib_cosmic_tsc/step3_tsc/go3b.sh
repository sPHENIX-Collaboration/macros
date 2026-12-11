#!/bin/bash
# go3b.sh <tag> <area> <cml> <icm> <bnd> (nohup on sphnxuser01), 2026-12-03 22:50: second half of go3.sh. The serial per-run hadd of go3.sh took 1-3 min
# per run (two days for p+p 2024), so go3.sh was stopped after its spectra and redo steps (no failures) and the merge runs here as one condor job per run,
# into a NEW folder specall/ (the partial spec/ of go3.sh is left as it is). Then the proposal chain of go3.sh unchanged, reading specall/. Last line GO3_<tag>_DONE.
tag=$1; area=$2; cml=$3; icm=$4; bnd=$5
N=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod; A=$N/allseg; S=$A/$area; W=$N/tsc/ds; P=$N/prop/cdb
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
wq() { while [ "$(condor_q $1 -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 120; done; }
[ -e $S/specall ] && { echo "$S/specall exists, stop"; exit 1; }
[ -e $W/$tag ] && { echo "$W/$tag exists, stop"; exit 1; }
cd $S; mkdir -p specall log_merge; echo "go3b $tag start $(date)"
ls out > merge_runs.txt; echo "runs to merge $(wc -l < merge_runs.txt)"
cat > merge.sh <<EOS
#!/bin/bash
# merge.sh <run>: all job spectra of one run into specall/out_<run>.root
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 > /dev/null 2>&1
r=\$1; n=\$(ls $S/out/\$r/OUTHIST_*.root 2>/dev/null | wc -l); T=\${_CONDOR_SCRATCH_DIR:-/tmp}/m${tag}_\$\$; mkdir -p \$T; cd \$T
hadd -k out_\$r.root $S/out/\$r/OUTHIST_*.root > hadd.log 2>&1; rc=\$?; [ \$rc -eq 0 ] && cp out_\$r.root $S/specall/out_\$r.root; echo "\$r rc \$rc inputs \$n"; cd /; rm -rf \$T
EOS
chmod +x merge.sh
printf "universe = vanilla\nexecutable = $S/merge.sh\narguments = \$(r)\noutput = log_merge/m_\$(r).out\nerror = log_merge/m_\$(r).err\nlog = /tmp/nagle_${tag}_go3b.log\nrequest_memory = 4000MB\npriority = 10\ngetenv = False\nqueue r from merge_runs.txt\n" > merge.sub
cl=$(condor_submit merge.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "merge cluster $cl $(date)"; wq $cl
while read r; do grep -q " rc 0 " log_merge/m_$r.out 2>/dev/null && [ -s specall/out_$r.root ] || echo $r; done < merge_runs.txt > merge_failed.txt
echo "merged $(ls specall | wc -l) runs, failed $(wc -l < merge_failed.txt) $(date)"
if [ -s merge_failed.txt ]; then mkdir -p log_merge/first; while read r; do mv log_merge/m_$r.out log_merge/m_$r.err log_merge/first/ 2>/dev/null; done < merge_failed.txt
  sed "s/merge_runs.txt/merge_failed.txt/" merge.sub > merge2.sub; cl=$(condor_submit merge2.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "merge redo cluster $cl"; wq $cl
  while read r; do grep -q " rc 0 " log_merge/m_$r.out 2>/dev/null && [ -s specall/out_$r.root ] || echo $r; done < merge_runs.txt > merge_failed2.txt; echo "failed after redo $(wc -l < merge_failed2.txt)"; fi
du -sh out specall
# proposal chain, as go3.sh, reading specall/
cd $W; printf "${tag}_OH_0 $P/cmu_ohcal_${cml}_21C.root\n${tag}_IH_0 $P/cmu_ihcal_${cml}_21C.root\n" > base_$tag.txt; root -l -b -q "dumpbase.C(\"base_$tag.txt\",\"base_${tag}_dump.txt\")" 2>&1 | grep $tag
( flock 9; grep -v "^${tag}_" base_dump.txt > base_tmp_$tag.txt; cat base_tmp_$tag.txt base_${tag}_dump.txt > base_dump.txt; rm -f base_tmp_$tag.txt ) 9> base_dump.lock; wc -l base_dump.txt
./dsnight.sh $tag $icm $S/specall "$bnd" > dsnight_$tag.log 2>&1; tail -n 2 dsnight_$tag.log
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
cd $W; root -l -b -q "stretch2.C(\"$tag/chunk_\$1.txt\",\"$S/specall\",\"$tag/str5/s_\$1\",5,\"$tag\",$icm,\"$bnd\")"
EOS
chmod +x $tag/job5.sh
printf "universe = vanilla\nexecutable = $W/$tag/job5.sh\narguments = \$(c)\noutput = $tag/log/j5_\$(c).out\nerror = $tag/log/j5_\$(c).err\nlog = /tmp/nagle_ds5_$tag.log\nrequest_memory = 4000MB\ngetenv = False\nqueue c from (\n$(for f in $tag/chunk_??.txt; do c=$(basename $f .txt); echo ${c#chunk_}; done)\n)\n" > $tag/j5.sub
cl=$(condor_submit $tag/j5.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); wq $cl
python3 closure2.py $tag 2>&1 | grep -v Warn
echo "GO3_${tag}_DONE $(date)"
