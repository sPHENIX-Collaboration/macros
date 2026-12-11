#!/bin/bash

export macropath="/sphenix/user/hanpuj/HCalCosmics/simulation"

lines_per_job=160

total_dst_lines=$(wc -l < $macropath/dst_calo_waveform.list)
total_jobs=$(( (total_dst_lines + lines_per_job - 1) / lines_per_job ))
 
export targetDir="/sphenix/user/hanpuj/HCalCosmics/simulation/condor"
for ((i=0; i<total_jobs; i++)); do
    start_line=$(( i * lines_per_job + 1 ))
    end_line=$(( start_line + lines_per_job - 1 ))

    mkdir -p "${targetDir}/OutDir$i"
    export WorkDir="${targetDir}/OutDir$i"
    pushd "${WorkDir}"

    cp -v "$macropath/CondorRunCaloSimAna.sh" "CondorRunTC$i.sh"
    cp "$macropath/Fun4All_HCalCosmicsSim.C" "${WorkDir}/Fun4All_HCalCosmicsSim.C"
    chmod +x "CondorRunTC$i.sh"

    sed -n "${start_line},${end_line}p" $macropath/dst_calo_waveform.list > dst_list.list

    cat >>ff.sub<< EOF
PeriodicHold                  = (NumJobStarts>=1 && JobStatus == 1)
concurrency_limits            = CONCURRENCY_LIMIT_DEFAULT:100
+JobFlavour                   = "workday"
transfer_input_files          = ${WorkDir}/CondorRunTC$i.sh
Executable                    = CondorRunTC$i.sh
Universe                      = vanilla
Notification                  = Never
GetEnv                        = True
Priority                      = +40
Output                        = test.out
Error                         = test.err
Log                           = /tmp/hj2552/test.log
Notify_user                   = hj2552@columbia.edu

Queue
EOF

    condor_submit ff.sub
    popd
done
