# HCal calibration from cosmics and collisions: the code that makes the CDB files

Folder `calibrations/calo/hcal_calib_cosmic_tsc/` (2026-12-07; before that `hcal_calib_year2/proposal/`).
GeV per ADC of a tower in a run = C_mu x F(T_region - 21 C) / TSC, times exactly 2 in a run where a half-height tower is in its low state.

| Folder | What it does |
|---|---|
| `config/datasets.txt` | one block per dataset: runs, good-run list, spectra, trigger name, C_mu period, TSC blocks; the common settings |
| `step1_temperature/` | region temperature per run from the heartbeat database |
| `step2_cmu/` | cosmic muon peak per tower and period at 21 C, simulation tables, C_mu |
| `step3_tsc/` | collision spectra on every segment (trigger by name, `trigruns.sh`), TSC fit on state-corrected spectra (`refitS.sh`, `stretch3.C`), closure |
| `step4_states/` | tower gain per run (`tgain.C`), half-height state (`states5.py`, `mkst.py`), status |
| `step5_cdb/` | per-run calibration and status files, global bad-tower map, read-back, freeze (`cdbmakeD.py`, `cdbjobsD.sh`, `freeze4.sh`) |
| `qa/` | hit QA of a tag read through CaloTowerStatus and CaloTowerCalib |

Reading the files needs no code from here: `CaloTowerCalib` reads `<DET>_calib_ADC_to_ETower`, `CaloTowerStatus` reads `<DET>_BadTowerMap` and `<DET>_GlobalBadTowerMap`.
The scripts were run on SDCC under `/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod` and still carry that path and their own copies of some settings;
`config/datasets.txt` is the reference list. `hcal_calib_year2/Fun4All_HCal.C` (option "proposal") and `HcalCalibDatasetinputs.h` (`propDir`, `mbTriggerName`) make the spectra.

The sections below are the working notes of the steps, in the order they were written.

# HCal calibration proposal: C_mu x F(T) / TSC, one CDB file per run

Proposal for the five datasets p+p 2024 (run2pp), Au+Au 2024 (run2auau), Au+Au 2025 (run3auau),
p+p 2025 (run3pp) and O+O (run3oo). Slides: nagle_hcalcalib_everything.pdf (calibration group, 2026-12-03).

    GeV per ADC (tower, run) = C_mu(tower, dataset) x F(T_region(run) - 21 C) / TSC(tower, run)

| Factor | What it is |
|---|---|
| T_region | median of the 48 temperature sensors of the tower's region in the run (32 regions = 4 iphi x 12 ieta, north and south separate; not the physical 2 x 24 sector), heartbeat database |
| F | exp(a (T_region - 21 C)), a = 0.0370 (OHCal), 0.0361 (IHCal) per C, one slope from 822 cosmic runs |
| C_mu | simulated muon energy / measured muon peak, cosmic runs of the dataset each scaled to 21 C and summed |
| TSC | tower slope calibration in collisions, tower against its eta ring, per clock-phase period (Au+Au 2025) or per dataset; includes the half-height state of a tower run by run |

The files are read by the existing `CaloTowerCalib` (field `<DET>_calib_ADC_to_ETower`) and `CaloTowerStatus`
(`<DET>_BadTowerMap`, int field `status`, 0 good, 1 dead, 3 gain off its level), no change to reconstruction.

## Order of the steps

Scripts are the ones used for the proposal, with the absolute paths of that work
(`/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod`, `/sphenix/user/nagle/ProjectGold/...`).
They need those paths replaced by settings before they run anywhere else; nothing else is site specific.

| Step | Folder | Main script | In | Out |
|---|---|---|---|---|
| 1 | `step1_temperature` | `hbtow_all.sh` + `.sql`, `tsec_all.py` | heartbeat DB, channel map `chmap.txt` | `tsec_all.txt`, run, 32 region temperatures per calorimeter |
| 2 | `step2_cmu` | `Fun4All_CosNew.C`, `tw2.py`, `cmu.py`, `cmuw.sh` | cosmic DSTs (dataset cosmics, ana588_pcdb004_v001), `tsec_all.txt`, simulated muon peaks (`sim/`: Hanpu's `Fun4All_HCalCosmicsSim.C` with `HCalCosmics` on the MDC2 cosmic sample, run 16, magnet on, 160,000 DST_CALO_WAVEFORM files; `hd.C` truncated mean per tower -> `hanpu_tm_<det>.txt`, used by `cmu.py`) | `cmu_HCALOUT.txt`, `cmu_HCALIN.txt` (C_mu per tower and dataset at 21 C), CDBTTree files |
| 3 | `step3_tsc` | `go3.sh` + `go3b.sh` (every DST segment; `go2.sh` = earlier every-20th-segment pass) -> `dsnight.sh`, `stretch2.C`, `fit_lce.C`; `post5.sh`, `closure2.py`, `xfer.py` | DST_CALOFITTING, `Fun4All_HCal.C` with the C_mu files (`allseg_macro/`: the group macro plus BranchSelect of the HCal branches only), `tsec_all.txt` | `tsc_table_<tag>.txt` (TSC per block), run-by-run closure, shifts between datasets |
| 4 | `step4_states` | `tgain.C`, `tgana2.py`, `tg4.sh` | per-run spectra of step 3 | `status_<tag>.npz`, half-height state and tower status per run |
| 5 | `step5_cdb` | `cdbjobs.sh` -> `cdbmake.py`, `cdbwrite.C`, `cdbread.C`; `readback.sh`; `check_prop.C` + `TowCheck.C` | steps 1 to 4 | `calib/<DET>_calib_ADC_to_ETower_<run>.root`, `status/<DET>_BadTowerMap_<run>.root`, read back |

`step3_tsc/fit_lce.C` (TSC fit of one spectrum file) and `step3_tsc/dumpcp.C` (fit results to a table) are copies of the versions in
`/sphenix/user/nagle/ProjectGold/hcalslope/macros` and `.../cdbwork/src` that `dsnight.sh` calls.

## Files written (tag v20261205, not uploaded)

`/sphenix/tg/tg01/jets/nagle/ProjectPP24QA/hcal5/cosinv/newprod/cdbfiles/v20261205/<tag>/{calib,status}`, tag pp24, AA24, AA25, pp25, OO,
frozen and read-only, with `MD5SUMS` and `INSTRUCTIONS_TO_TEST.md`. TSC from every DST segment for pp24, AA24, pp25, OO; AA25 unchanged from v20261203
(group spectra, seven clock-phase periods). Every run of the group's good-run lists has a file. Runs with no region temperature take the
temperatures of the nearest run (single value `T_from_run`). Single values in every file: run, period, T_region_median, T_from_run, version.
TSC values are kept down to 0.3 (`step3_tsc/tscfix.py`): a half-height tower in its low state fits at 0.45 to 0.5. v20261203 stays as it was.

## Use in the existing macros

`HcalCalibDatasetinputs.h` has `propDir` and `mbTriggerName` (the official GL1 name of the minimum-bias trigger) per dataset, and entries for run3auau and run3pp.
`Fun4All_HCal.C(n, list, dataset, "proposal", "proposal")` reads the per-run files.
No coresoftware change is needed: the stock `LiteCaloEval` requires GL1 bit 12 with `set_reqMinBias(true)`, the bit of the named trigger in every selected run.

Tested 2026-12-02: library built from the branch, `Fun4All_HCal.C` with `run3auau` and `"proposal"` on a segment of run 74244 picks
`AA25/calib/HCAL*_calib_ADC_to_ETower_74244.root` and runs to the end; all files read back equal to the tables.
The stock build reads the files through `set_directURL` and `set_directURL_hotMap` (`step5_cdb/check_prop.C`).

## Still to do

- Recheck of the HCal bad-tower maps, global and per run, on the final calibration.
- The script paths are those of this work; they become settings when the folder moves to the group area.

## Tag v20261208 (after the Calo Calib meeting of 2026-12-07)

- Half-height towers: one detection for all five datasets, `step4_states/states5.py` (per-run tower gain from `tgain.C`), `step4_states/mkst.py` writes the state lists.
  A run in the low state gets exactly a factor 2; unclear runs get status 3.
- TSC: `step3_tsc/refitS.sh` fits the TSC on spectra with the factor 2 applied (`stretch3.C`), so a low-state tower no longer enters the ring normalization at half its value.
- Files: `step5_cdb/cdbmakeD.py` (tables, IHCal (10,18)/(10,19) recovered, global bad-tower map = towers masked in every run of a dataset), `step5_cdb/cdbjobsD.sh` (write and read back).
- Trigger: runs are selected by the official trigger name (`mbTriggerName`), events by GL1 bit 12 in the stock `LiteCaloEval`; `step3_tsc/trigruns.sh "<name>" <run list>` gives the runs with the named trigger enabled.
- QA: `qa/` hit QA read through CaloTowerStatus (per-run and global map) and CaloTowerCalib.
