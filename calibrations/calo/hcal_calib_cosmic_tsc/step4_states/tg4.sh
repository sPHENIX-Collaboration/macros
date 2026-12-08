#!/bin/bash
# tg4.sh (nohup on sphnxuser01): tower gain of every tower in every physics run (tgain.C, ring-relative, collision data) for the four datasets other than Au+Au 2025,
# for the half-height states and the per-run tower status in the CDB files. Spectra: pp24, pp25, OO = the group's per-run histograms (read only), AA24 = ours (aa24spec).
# Output tg4/<tag>/g_<chunk>.f32/.idx. Last line TG4_DONE.
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 >/dev/null 2>&1
T=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/tsc; B=/sphenix/user/anjsmenon/work_2026; cd $T; mkdir -p tg4 log
D_pp24=$B/hcal_cosmiccalib_2024/test_condor_pp24_onlycosmics/out_run; D_AA24=/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/aa24spec/spec
D_pp25=$B/hcal_calib_year2_run3pp/condor_histmaker/out_run; D_OO=$B/onlycosmics_run3oo_hcalspectra/test_condor_oo_onlycosmics/out_run_133runs_hp2026
rm -f tg4/jobs.txt
for tag in pp24 AA24 pp25 OO; do eval D=\$D_$tag; mkdir -p tg4/$tag; ls $D | grep -o 'out_[0-9]*\.root' | grep -o '[0-9]*' | sort -n > tg4/$tag/runs.txt; split -l 60 -d -a 2 tg4/$tag/runs.txt tg4/$tag/chunk_
  for f in tg4/$tag/chunk_??; do c=${f##*_}; echo "$tag $c $D" >> tg4/jobs.txt; done; echo "$tag runs $(wc -l < tg4/$tag/runs.txt)"; done
cat > tg4/job.sh <<EOS
#!/bin/bash
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588 >/dev/null 2>&1
mkdir -p $T/tg4/build/\$1_\$2; cd $T/tg4/build/\$1_\$2; cp $T/tgain.C .
root -l -b -q -e ".L tgain.C+" -e "tgain(\"$T/tg4/\$1/chunk_\$2\",\"\$3\",\"$T/tg4/\$1/g_\$2\")" > run.log 2>&1; echo "\$1 \$2 rc \$? \$(wc -l < $T/tg4/\$1/g_\$2.idx)"
EOS
chmod +x tg4/job.sh
printf "universe = vanilla\nexecutable = $T/tg4/job.sh\narguments = \$(t) \$(c) \$(d)\noutput = log/tg4_\$(t)_\$(c).out\nerror = log/tg4_\$(t)_\$(c).err\nlog = /tmp/nagle_tg4.log\nrequest_memory = 3000MB\ngetenv = False\nqueue t,c,d from tg4/jobs.txt\n" > tg4/tg4.sub
cl=$(condor_submit tg4/tg4.sub | grep -o 'cluster [0-9]*' | grep -o '[0-9]*'); echo "cluster $cl $(date)"
while [ "$(condor_q $cl -totals 2>/dev/null | grep -c 'Total for query: 0 jobs')" != "1" ]; do sleep 60; done; cat log/tg4_*.out | sort | head -80
echo "TG4_DONE $(date)"
