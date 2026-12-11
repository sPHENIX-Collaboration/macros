#!/bin/bash
# refitS.sh <tag> <icm> <spectra dir> <boundaries> <chunk glob> <base tag | cos67467> <per-block 0|1> (2026-12-07, nohup on the login node; submits and waits)
# TSC refit with the half-height states applied as a factor of exactly 2 (stretch3.C, st_<tag>.txt from states5.py + mkst.py). Chain as dsnight.sh / go3b.sh:
# stretch3 mode 0 (C_mu x F(T region) x 2 in the low state) -> hadd per block and half -> LiteCaloEval fits -> dump -> tsc_table_<tag>.txt (clamp 0.3-1.3,
# ring mean over the unbiased phi, chimney 1; per-block 1 = one TSC per block (Au+Au 2025), 0 = all-run TSC in every block) -> stretch3 mode 5 closure. Last line REFITS_<tag>_DONE.
tag=$1; icm=$2; dir=$3; bnd=$4; chg=$5; bsrc=$6; perblk=$7
W=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/tsc/ds; cd $W
[ -e $W/$tag ] && { echo "$W/$tag exists, stop"; exit 1; }
[ -s st_$tag.txt ] || { echo "no st_$tag.txt"; exit 1; }
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
mkdir -p $tag/log $tag/logs $tag/str0 $tag/str5 $tag/merged0 $tag/lce0; echo "start $tag $(date)"
wq() { while [ "$(condor_q $1 -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 60; done; }
for f in $chg; do cp $f $tag/$(basename $f); done; cat $tag/chunk_??.txt | sort -n > $tag/runs.txt; echo "runs $(wc -l < $tag/runs.txt) chunks $(ls $tag/chunk_??.txt | wc -l)"
( flock 9
  if [ "$bsrc" = "cos67467" ]; then grep -E '^(oh|ih)_cos67467 ' /sphenix/user/nagle/ProjectGold/hcalslope/aa25/ref_dump.txt | awk -v t=$tag '{printf "%s_%s_0", t, ($1=="oh_cos67467"?"OH":"IH"); for (i=3;i<=NF;i++) printf " %s", $i; printf "\n"}' >> base_dump.txt
  else grep "^${bsrc}_" base_dump.txt | sed "s/^${bsrc}_/${tag}_/" > base_tmpS_$tag.txt; cat base_tmpS_$tag.txt >> base_dump.txt; rm -f base_tmpS_$tag.txt; fi ) 9> base_dump.lock
echo "base lines $(grep -c "^${tag}_" base_dump.txt), fields $(grep "^${tag}_" base_dump.txt | awk '{print NF}' | tr '\n' ' ')"
cat > $tag/job.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
cd $W
root -l -b -q "stretch3.C(\"$tag/chunk_\$1.txt\",\"$dir\",\"$tag/str\$2/s_\$1\",\$2,\"$tag\",$icm,\"$bnd\")"; ls $tag/str\$2/s_\$1_e*.root | wc -l
EOS
chmod +x $tag/job.sh
sub() { printf "universe = vanilla\nexecutable = $W/$tag/job.sh\narguments = \$(c) $1\noutput = $tag/log/j_$1_\$(c).out\nerror = $tag/log/j_$1_\$(c).err\nlog = /tmp/nagle_refitS_$tag.log\nrequest_memory = 4000MB\ngetenv = False\nqueue c from (\n$(for f in $tag/chunk_??.txt; do c=$(basename $f .txt); echo ${c#chunk_}; done)\n)\n" > $tag/str$1.sub; condor_submit $tag/str$1.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'; }
cl=$(sub 0); echo "stretch cluster $cl"; wq $cl; echo "stretch done $(date): runs with a period $(cat $tag/str0/s_*.log | grep -c period), without temperature or file $(cat $tag/str0/s_*.log | grep -c 'no ')"
m=0; tags=""
for j in 1 2 3 4 5 6 7; do ok=0; for h in A B; do if ls $tag/str$m/s_*_e$j$h.root >/dev/null 2>&1; then hadd -f -k $tag/merged$m/e$j$h.root $tag/str$m/s_*_e$j$h.root > $tag/logs/hadd_e$j$h.log 2>&1; ok=$((ok+1)); fi; done
  if [ $ok = 2 ]; then hadd -f $tag/merged$m/e$j.root $tag/merged$m/e${j}A.root $tag/merged$m/e${j}B.root > $tag/logs/hadd_e$j.log 2>&1; [ "$perblk" = 1 ] && tags="$tags e$j"; fi; done
hadd -f $tag/merged$m/allA.root $tag/merged$m/e?A.root > $tag/logs/hadd_allA.log 2>&1; hadd -f $tag/merged$m/allB.root $tag/merged$m/e?B.root > $tag/logs/hadd_allB.log 2>&1; hadd -f $tag/merged$m/all.root $tag/merged$m/allA.root $tag/merged$m/allB.root > $tag/logs/hadd_all.log 2>&1
tags="$tags all allA allB"; echo "hadd done $(date) tags $tags"
cat > $tag/fit.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
cd $W/$tag; M=/sphenix/user/nagle/ProjectGold/hcalslope/macros/fit_lce.C
root -l -b -q "\$M(\"merged0/\$1.root\",\"lce0\",\"\$1_b0.02\",0,0.02,1.0,\"0.20\")" > logs/fit_\$1_ih.log 2>&1; echo "ih rc \$?"
root -l -b -q "\$M(\"merged0/\$1.root\",\"lce0\",\"\$1_b0.04\",1,0.04,2.5,\"1.00 1.20\")" > logs/fit_\$1_oh.log 2>&1; echo "oh rc \$?"
EOS
chmod +x $tag/fit.sh
printf "universe = vanilla\nexecutable = $W/$tag/fit.sh\narguments = \$(t)\noutput = $tag/log/fit_\$(t).out\nerror = $tag/log/fit_\$(t).err\nlog = /tmp/nagle_refitSfit_$tag.log\nrequest_memory = 4000MB\ngetenv = False\nqueue t from (\n$(for t in $tags; do echo $t; done)\n)\n" > $tag/fit.sub
cl=$(condor_submit $tag/fit.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "fit cluster $cl"; wq $cl; echo "fits done $(date): $(cat $tag/log/fit_*.out | grep -c 'rc 0') of $(( 2 * $(echo $tags | wc -w) )) rc 0"
ls $tag/lce0/*.root | sed -e "s#\($tag/lce0/lce_\(.*\)\.root\)#\2 \1#" > $tag/cplist0.txt; root -l -b -q "/sphenix/user/nagle/ProjectGold/hcalslope/cdbwork/src/dumpcp.C(\"$tag/cplist0.txt\",\"$tag/cp_dump0.txt\")" 2>&1 | tail -1; wc -l $tag/cp_dump0.txt
nb=$(( $(echo "$bnd" | tr ',' '\n' | grep -c .) + 1 ))
python3 - $tag $nb $perblk <<'EOP'
import numpy as np, sys
tag, nb, perblk = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
e = np.repeat(np.arange(24), 64); p = np.tile(np.arange(64), 24); chim = ((e <= 4) | (e >= 21)) & (p >= 12) & (p <= 20); unb = (p <= 5) | ((p >= 26) & (p <= 37)) | (p >= 58); cen = (e >= 4) & (e <= 19)
def tscn(t):
    t = np.where((t < 0.3) | (t > 1.3), 1., t); y = t.copy()
    for i in range(24): y[e == i] = t[e == i] / np.mean(t[(e == i) & unb])
    y[chim] = 1; return y
cp = {l.split()[0]: np.array(l.split()[2:], float) for l in open('%s/cp_dump0.txt' % tag)}; o = open('tsc_table_%s.txt' % tag, 'w')
o.write('# tsc_table_%s.txt (2026-12-07), half-height states applied as a factor of exactly 2 before the fit; %s; clamp 0.3 to 1.3\n' % (tag, 'one TSC per block' if perblk else 'all-run TSC in every block'))
for d in (0, 1):
    for j in range(1, nb + 1):
        k = 'e%d' % j if perblk else 'all'
        A = tscn(cp[k + '_b0.02_ih_0.20_1.00']) if d == 0 else tscn(np.where(cen, cp[k + '_b0.04_oh_1.00_2.50'], cp[k + '_b0.04_oh_1.20_2.50']))
        o.write('%d %d ' % (d, j) + ' '.join('%.6f' % x for x in A) + '\n')
        if j == 1 or perblk: print('%s det %d block %d: TSC rms %.2f%%, values below 0.75: %s' % (tag, d, j, 100 * A[~chim].std(), ' '.join('(%d,%d) %.3f' % (e[t], p[t], A[t]) for t in np.nonzero((A < 0.75) & ~chim)[0])))
o.close()
EOP
cl=$(sub 5); echo "closure cluster $cl"; wq $cl; python3 closure2.py $tag 2>&1 | grep -v Warn | cut -c1-300
echo "REFITS_${tag}_DONE $(date)"
