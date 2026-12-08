#!/bin/bash
# dsnight.sh <tag> <cmu index> <spectra dir> <boundaries> (nohup on the login node, submits and waits): the proposal chain on one more dataset.
# chunk lists -> stretch2.C mode 0 (C_mu x F(T sector) on the group's per-run spectra) -> hadd per block and half -> TSC fits -> dump; in parallel tgain.C for tower states. Last line DSNIGHT_<tag>_DONE.
tag=$1; icm=$2; dir=$3; bnd=$4; source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 >/dev/null 2>&1
W=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/tsc/ds; cd $W; mkdir -p $tag/log $tag/logs $tag/str0 $tag/tg; echo "start $tag $(date)"
wq() { while [ "$(condor_q $1 -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 60; done; }
ls $dir | sed -e 's/out_//; s/.root//' | sort -n > $tag/runs.txt; wc -l $tag/runs.txt; rm -f $tag/chunk_*.txt; split -l 45 -d -a 2 $tag/runs.txt $tag/chunk_; for f in $tag/chunk_??; do mv $f $f.txt; done; ls $tag/chunk_*.txt | wc -l
cat > $tag/job.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
cd $W
if [ "\$2" = "tg" ]; then mkdir -p $tag/tgb/\$1; cp ../tgain.C $tag/tgb/\$1/; cd $tag/tgb/\$1; root -l -b -q -e ".L tgain.C+" -e "tgain(\"$W/$tag/chunk_\$1.txt\",\"$dir\",\"$W/$tag/tg/g_\$1\")"; exit; fi
root -l -b -q "stretch2.C(\"$tag/chunk_\$1.txt\",\"$dir\",\"$tag/str\$2/s_\$1\",\$2,\"$tag\",$icm,\"$bnd\")"; ls $tag/str\$2/s_\$1_e*.root | wc -l
EOS
chmod +x $tag/job.sh
cat > $tag/str.sub <<EOS
universe = vanilla
executable = $W/$tag/job.sh
arguments = \$(c) \$(m)
output = $tag/log/j_\$(m)_\$(c).out
error = $tag/log/j_\$(m)_\$(c).err
log = /tmp/nagle_ds_$tag.log
request_memory = 4000MB
getenv = False
queue c,m from (
$(for m in 0 tg; do for f in $tag/chunk_??.txt; do c=$(basename $f .txt); echo "${c#chunk_}, $m"; done; done)
)
EOS
cl=$(condor_submit $tag/str.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "cluster $cl"; wq $cl; echo "stretch done $(date)"; cat $tag/str0/s_*.log | grep -c "no "; cat $tag/str0/s_*.log | grep -c period; cat $tag/tg/g_*.idx | wc -l
m=0; mkdir -p $tag/merged$m; tags=""
for j in 1 2 3 4 5 6 7; do ok=0; for h in A B; do if ls $tag/str$m/s_*_e$j$h.root >/dev/null 2>&1; then hadd -f -k $tag/merged$m/e$j$h.root $tag/str$m/s_*_e$j$h.root > $tag/logs/hadd_e$j$h.log 2>&1; ok=$((ok+1)); fi; done
  if [ $ok = 2 ]; then hadd -f $tag/merged$m/e$j.root $tag/merged$m/e${j}A.root $tag/merged$m/e${j}B.root > $tag/logs/hadd_e$j.log 2>&1; tags="$tags e$j e${j}A e${j}B"; fi; done
hadd -f $tag/merged$m/allA.root $tag/merged$m/e?A.root > $tag/logs/hadd_allA.log 2>&1; hadd -f $tag/merged$m/allB.root $tag/merged$m/e?B.root > $tag/logs/hadd_allB.log 2>&1; hadd -f $tag/merged$m/all.root $tag/merged$m/allA.root $tag/merged$m/allB.root > $tag/logs/hadd_all.log 2>&1
tags="$tags all allA allB"; echo "hadd done $(date) tags $tags"
cat > $tag/fit.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
cd $W/$tag; M=/sphenix/user/nagle/ProjectGold/hcalslope/macros/fit_lce.C; mkdir -p lce0
root -l -b -q "\$M(\"merged0/\$1.root\",\"lce0\",\"\$1_b0.02\",0,0.02,1.0,\"0.20\")" > logs/fit_\$1_ih.log 2>&1; echo "ih rc \$?"
root -l -b -q "\$M(\"merged0/\$1.root\",\"lce0\",\"\$1_b0.04\",1,0.04,2.5,\"1.00 1.20\")" > logs/fit_\$1_oh.log 2>&1; echo "oh rc \$?"
EOS
chmod +x $tag/fit.sh
cat > $tag/fit.sub <<EOS
universe = vanilla
executable = $W/$tag/fit.sh
arguments = \$(t)
output = $tag/log/fit_\$(t).out
error = $tag/log/fit_\$(t).err
log = /tmp/nagle_dsfit_$tag.log
request_memory = 4000MB
getenv = False
queue t from (
$(for t in $tags; do echo $t; done)
)
EOS
cl=$(condor_submit $tag/fit.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "fit cluster $cl"; wq $cl; echo "fits done $(date)"
ls $tag/lce0/*.root | sed -e "s#\($tag/lce0/lce_\(.*\)\.root\)#\2 \1#" > $tag/cplist0.txt; root -l -b -q "/sphenix/user/nagle/ProjectGold/hcalslope/cdbwork/src/dumpcp.C(\"$tag/cplist0.txt\",\"$tag/cp_dump0.txt\")" 2>&1 | tail -1; wc -l $tag/cp_dump0.txt; echo "DSNIGHT_${tag}_DONE $(date)"
