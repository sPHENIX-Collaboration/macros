#!/bin/bash

source /sphenix/u/hj2552/setup.sh

echo "------------------setting up environment--------------------"
export Cur_dir=$(pwd)
echo "running area:" ${Cur_dir}
echo "-------------------------running----------------------------"
cd ${Cur_dir}
ls

# Run the ROOT macro with the combined string as an argument
root -l -b -q 'Fun4All_HCalCosmicsSim.C(0, "dst_list.list", "hist_ohcal.root", "hist_ihcal.root")'

echo "JOB COMPLETE!"
