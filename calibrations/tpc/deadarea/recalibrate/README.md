# TPC Dead-Channel Recalibration

## Purpose

This directory provides a mechanism for determining TPC dead-channel calibrations using hit occupancy information collected during offline reconstruction by `TpcHitPruner`.

There are two principal applications:

- Recovery of calibrations for runs for which the original online monitoring information was missing or unsuitable for analysis.
- Replacement of existing calibrations when offline reconstruction identifies significant discrepancies between measured occupancy and the existing dead-channel map.

The original dead-channel determination procedure is reused rather than independently implementing a second classification algorithm.

## Method

The occupancy histograms collected BEFORE hit pruning are translated into synthetic online monitoring histograms using the inverse electronics mapping.

The synthetic histograms reproduce the input format expected by the original dead-channel determination macro. The `Channels_Always` normalization is set to unity, and the half-sector normalization correction is explicitly disabled because the offline occupancy histograms do not require the online monitoring normalization correction.

All subsequent classification procedures are retained, including the hierarchical identification of:

- Dead HV stripes.
- Dead FEE boards.
- Dead SAMPA groups.
- Residual individual dead channels (WTF).

The standard CDB generation macro is used without modification.

Using BEFORE rather than AFTER occupancy is essential. The existing calibration must not suppress the information needed to determine its replacement.

## Software inventory

| File | Purpose |
|---|---|
| `MakeSyntheticOnlMon.C` | Translates offline occupancy into synthetic TPCMON histograms. |
| `Recalibrate.sh` | Executes the complete recalibration procedure for one run. |
| `compare_dead_channels.py` | Compares two calibrations and reports a classification migration matrix. |

The following shared files are used directly from their authoritative locations:

- `../tpc_electronics_with_cdb.csv`
- `../determine/plot_tpc_epsilon_afterburner_sparse.C`
- `../determine/make_tpc_dead_cdb.C`

No duplicate copies of the determination macros or electronics mapping are maintained here.

## Directory setup

Execute `setup_directories.csh` from the parent directory, specifying the desired bulk storage location.

The recalibration procedure uses two symbolic links:

- `synthetic_TPCMON/`
- `workspace/`

Both point to directories in bulk storage. Generated data are excluded from Git.

The driver creates separate run-specific subdirectories, allowing multiple runs to be processed without mixing their calibration products.

## Execution

The input is a ROOT QA file containing the BEFORE occupancy histograms produced by `TpcHitPruner`.

From this directory, execute:

```tcsh
./Recalibrate.sh RUNNUMBER INPUT_QA_FILE
```

For example:

```tcsh
time ./Recalibrate.sh 79513 ../validate/TpcHitPruner_79513_0_qa.root
```

The driver performs the following operations:

1. Generates and validates 48 synthetic TPCMON ROOT files.
2. Executes the standard dead-channel determination macro with half-sector corrections disabled.
3. Checks for successful completion of the dead-channel determination.
4. Generates and validates the CDB payload using the standard CDB generation macro.

Existing run-specific workspaces are not overwritten. A failed execution must be inspected before its generated directories are removed and the procedure repeated.

## Output organization

For run 79513, the generated files are organized as follows:

```text
synthetic_TPCMON/
    run_79513/
        48 synthetic TPCMON ROOT files

workspace/
    run_79513/
        work/
        onlmon/
            csv/
            root/
            pdf/
        DeadAnalysis/
            CDB_Files/
                tpc_dead_channels_79513.root
```

The original online monitoring products and historical CDB payloads are not modified.

## Comparing calibrations

When an existing calibration is available, the migration utility can be used to compare it with the recalibrated result:

```tcsh
python3 compare_dead_channels.py 79513 \
    ../onlmon/csv/tpc_dead_channels_79513.csv \
    workspace/run_79513/onlmon/csv/tpc_dead_channels_79513.csv \
    --changes migration_79513.csv
```

The comparison uses physical channel addresses rather than CSV row ordering.

The migration matrix distinguishes newly masked channels, newly unmasked channels, and channels whose classification has changed while remaining masked.

LIVE* denotes a channel not listed in the dead-channel calibration. It does not independently establish that the channel is functioning correctly.

## Validation results: run 79513

The procedure was developed and tested using run 79513.

The input occupancy histograms contained:

- 989 processed events.
- 158,976 physical tracking pads.
- 196,705,933 BEFORE hits.

The synthetic histogram translation conserved the complete BEFORE hit population and successfully validated all 48 generated ROOT files by reading them back.

All 48 normalization constants were unity, all half-sector corrections were disabled, and all 96 side/layer occupancy medians were positive.

### Classification populations

| Classification | Original OnlMon | Recalibrated | Difference |
|---|---:|---:|---:|
| HV | 9824 | 9824 | 0 |
| FEE | 7472 | 7728 | +256 |
| SAMPA | 384 | 448 | +64 |
| WTF | 3552 | 3189 | -363 |
| Total | 21232 | 21189 | -43 |

Both determinations identified 82 dead HV stripes.

### Classification migration matrix

Rows represent the original classification and columns represent the recalibrated classification.

| Original / New | LIVE* | HV | FEE | SAMPA | WTF |
|---|---:|---:|---:|---:|---:|
| LIVE* | 137219 | 0 | 240 | 62 | 223 |
| HV | 0 | 9824 | 0 | 0 | 0 |
| FEE | 0 | 0 | 7472 | 0 | 0 |
| SAMPA | 0 | 0 | 0 | 384 | 0 |
| WTF | 568 | 0 | 16 | 2 | 2966 |

All 17,680 channels originally classified as dead due to HV, FEE or SAMPA failures retained exactly their original classification.

The comparison identified:

- 568 newly unmasked channels.
- 525 newly masked channels.
- 18 reclassified channels that remained masked.
- 1,093 changes in mask membership.
- 1,111 total classification changes.

Mask membership agreement was 99.312% across the entire TPC.

The additional hardware-classified population included 302 previously unmasked channels and 18 previously classified as WTF.

These results demonstrate the importance of retaining the hierarchical hardware classification rather than treating all low-response channels as individual failures.

### Reproducibility tests

The modified dead-channel determination macro was first executed with its default arguments using the original online monitoring input. All ten generated CSV files were byte-identical to the historical results for run 79513.

The complete recalibration procedure was then executed manually:

| Stage | Wall-clock time |
|---|---:|
| Synthetic histogram generation | 8.16 s |
| Dead-channel determination | 12.62 s |
| CDB payload generation | 4.25 s |
| Total | 25.03 s |

The automated driver subsequently completed the entire procedure in 25.22 seconds.

All ten CSV files produced by the automated driver were byte-identical to those produced by the manual recalibration.

Both executions produced CDB payloads containing 21,189 dead-channel records and passed the standard CDB generator's validation.

These timings exclude the initial reconstruction required to collect the occupancy histograms.

## Present limitations and future work

The complete recalibration procedure has been demonstrated for one run. Additional tests are required to establish its reliability across collision systems, occupancy levels, detector conditions and event statistics.

The minimum occupancy statistics necessary for reliable recalibration have not yet been established.

Differences between the original and recalibrated masks do not, by themselves, prove hardware failure or recovery.

The recalibrated payload has passed the CDB generator's internal validation but has not yet been consumed in a subsequent `TpcHitPruner` reconstruction test.

The current CDB generator requires a nonempty dead-channel list. Support for a valid empty calibration would require additional development.

The original determination procedure and historical calibrations remain unchanged. Recalibration products are generated independently and are not automatically published to the central CDB.

## Recovery of missing calibrations

The historical determination identified 221 candidate runs for which calibration generation was unsuccessful:

- 180 runs with incomplete online monitoring input.
- 41 runs with complete online monitoring input but unsuccessful dead-channel determination.

Offline occupancy-based recalibration provides a potential mechanism for recovering these runs.

Recovery of these runs is distinct from the exclusion of runs for which essential TPC operating conditions are unavailable or unsuitable for physics reconstruction.