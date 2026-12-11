# Instructions to test the proposed HCal CDB files, tag v20261207 (SDCC)

Files of the proposal `GeV per ADC = C_mu x F(T_sector - 21 C) / TSC`, one per run and calorimeter, not uploaded.
Tag v20261207 is a frozen, read-only copy made 2026-12-06/07. Energy calibration files are those of v20261205 (TSC from every DST segment), with the IHCal cable-swap pairs exchanged in Au+Au 2025, p+p 2025 and O+O (fixed indexing, coresoftware 11a3dc7b8). Tower status: per-run dead towers from collisions in every dataset, IHCal (10,18)/(10,19) masked everywhere, and the per-run unclear flag (gain off its level by > 10%) taken only from runs with at least 8000 counts per tower (check/mkB_v20261206.py, check/mkC_v20261207.py). v20261203 and v20261205 stay as they are.
`MD5SUMS` in the tag lists a checksum for every file.
Everything below is readable by the `sphenix` group. Slides: nagle_hcalcalib_everything.pdf (CDB slide, the PR slide, Q22, Q23).

## Where

| What | Path |
|---|---|
| Energy calibration | `/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261207/<ds>/calib/<DET>_calib_ADC_to_ETower_<run>.root` |
| Tower status | `/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261207/<ds>/status/<DET>_BadTowerMap_<run>.root` |
| Values of every file as text | `/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261207/<ds>/table.txt` (rows `C` calib, `S` status: det run icm T_sector_median T_from_run file, then 1536 values, ieta*64+iphi) |
| Check macros (route A) | `/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261207/check/check_prop.C`, `TowCheck.C` |
| Patches (route B) | `/sphenix/user/nagle/ProjectGold/review/patches_hcalprop/*.patch` |
| Built library (route B, ready to use) | `/sphenix/user/nagle/ProjectGold/review/install_hcalprop` |

`<ds>` = `pp24`, `AA24`, `AA25`, `pp25`, `OO`; `<DET>` = `HCALOUT`, `HCALIN`.
Formats are the existing ones: `CDBTTree`, key `TowerInfoDefs::encode_hcal(ieta, iphi)`, float field `<DET>_calib_ADC_to_ETower`;
int field `status` (0 good, 1 dead, 3 gain off its level) and float `<DET>_sigma` (0). Single values: run, period, T_sector_median, T_from_run, version.

## Route A, the reconstruction reads the files (stock build, no patches)

`CaloTowerCalib::set_directURL` and `CaloTowerStatus::set_directURL_hotMap` take a file per run, so the stock `ana.588` build reads them.

```
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
mkdir mycheck; cd mycheck
cp /sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261207/check/*.C .
root -l -b -q 'check_prop.C("DST_CALOFITTING_run3auau_ana588_pcdb004_v001-00074244-00000.root","/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261207/AA25",200)' | grep "^FILE\|TOWCHECK"
```

Expected result (run 74244, tested 2026-12-02 on the same values): HCALIN 48 towers with status > 0 in the file, 48 flagged hot in the event; HCALOUT 0 and 0.
OHCal (16,53) and the half-height tower (16,54): calibrated energy / raw amplitude = 0.00356217 and 0.00634542 GeV, equal to the file values.
In any other macro, add per run and calorimeter:

```
calib->set_directURL("/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261207/<ds>/calib/<DET>_calib_ADC_to_ETower_<run>.root");
status->set_directURL_hotMap("/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261207/<ds>/status/<DET>_BadTowerMap_<run>.root");
```

After a CDB insert none of this is needed: `common/Calo_Calib.C` reads the same domains by name.

## Route B, the calibration chain with the two pull requests (private build)

Either use the library already built (`install_hcalprop`), or build it yourself:

```
source /opt/sphenix/core/bin/sphenix_setup.sh -n ana.588
git clone https://github.com/sPHENIX-Collaboration/coresoftware.git; cd coresoftware
git checkout d3100c815; git apply /sphenix/user/nagle/ProjectGold/review/patches_hcalprop/coresoftware_hcal-litecaloeval-trigbit.patch
mkdir ../build_lce; cd ../build_lce
../coresoftware/calibrations/calorimeter/calo_tower_slope/autogen.sh --prefix=$PWD/../install
make install
source /opt/sphenix/core/bin/setup_local.sh $PWD/../install

cd ..; git clone https://github.com/sPHENIX-Collaboration/macros.git; cd macros
git checkout 7838295; git apply /sphenix/user/nagle/ProjectGold/review/patches_hcalprop/macros_hcal-calib-proposal.patch
cd calibrations/calo/hcal_calib_year2
echo DST_CALOFITTING_run3auau_ana588_pcdb004_v001-00074244-00000.root > one.list
root -l -b -q 'Fun4All_HCal.C(1000,"one.list","run3auau","proposal","proposal")'
```

The macro prints the per-run files it uses (`OHCal calibration : /sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261207/AA25/calib/HCALOUT_calib_ADC_to_ETower_74244.root`);
`propDir` in `HcalCalibDatasetinputs.h` of the patch points to this tag.
Tested 2026-12-02 with rc 0. The scripts in `proposal/` (steps 1 to 5, README) still carry the paths of this work.

## What was checked

- Every file read back equal to its `table.txt` row (max relative difference 6e-8).
- Read back through the reconstruction (group's `Fun4All_HCal.C`, same segments as the C_mu spectra): tower against its eta ring, robust rms
  about 1% with the per-run file against 2.6 to 3.5% with the C_mu file alone (Au+Au 2025 runs 74244, 77195; Au+Au 2024 runs 54693, 54684).
  One p+p run has too few counts per tower for this test; p+p files are checked by content.

## Not final

- p+p TSC from every 20th segment (p+p 2024) or the group's spectra (p+p 2025, O+O); the p+p pass on every segment will rewrite those files.
- Recheck of the HCal bad-tower maps, global and per run, on the final calibration.
