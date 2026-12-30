# sPHENIX TPC Dead-Channel Calibration

## Overview

This directory contains the software used to determine, validate, and improve the dead-channel calibrations for the sPHENIX Time Projection Chamber.

The calibration identifies unreliable TPC channels so that their hits can be removed before clustering and track reconstruction. The corresponding reconstruction subsystem, `TpcHitPruner`, resides in the `TpcConditions` package of the sPHENIX coresoftware repository.

The software is organized into three complementary operational procedures:

- **Determination:** Generation of dead-channel calibrations from online monitoring information.
- **Validation:** Independent evaluation of existing calibrations using hit occupancy measured during offline reconstruction.
- **Recalibration:** Generation of new or replacement calibrations using offline reconstruction occupancy.

The determination procedure reproduces the historical calibrations. The validation and recalibration procedures provide mechanisms for improving calibration quality and recovering runs for which the original determination was unsuccessful.

## Directory organization

| Directory | Purpose |
|---|---|
| `determine/` | Original dead-channel determination and CDB payload generation. |
| `determine/run_selection/` | Run selection, input availability, duration accounting, and completion checks. |
| `determine/run_selection/cad/` | CAD luminosity-counting history and run-to-store mapping. |
| `validate/` | Reconstruction-based validation of dead-channel calibrations and hit pruning. |
| `recalibrate/` | Occupancy-based generation of new or replacement calibrations. |
| `bless_this_mess/` | Archived development software and historical investigations. |

Each directory contains its own README describing the software, execution procedures, validation tests, and applicable limitations.

The `bless_this_mess/` directory is retained for historical reference. It is not part of the operational calibration procedure, and no operational software should depend upon its contents.

## Scientific approach

The TPC contains 158,976 physical tracking pads distributed among 24 side/sector combinations and 48 radial layers.

Dead-channel determination uses relative channel occupancy, referred to as epsilon, together with the known organization of the TPC electronics and high-voltage systems.

Channels are classified hierarchically:

| Classification | CDB reason code | Description |
|---|---:|---|
| HV | 1 | Channels associated with an identified dead high-voltage stripe. |
| FEE | 2 | Channels associated with an identified dead front-end electronics board. |
| SAMPA | 4 | Channels associated with an identified dead SAMPA group. |
| WTF | 0 | Residual individual low-response channels. |

The hierarchical classification is important because channels belonging to a failed hardware group do not necessarily exhibit strictly zero measured occupancy. Noise and signals associated with neighboring functioning detector regions can produce apparent occupancy in otherwise unreliable channels.

The calibration is therefore not simply a list of channels with zero occupancy.

## Shared resources

Files used by multiple operational procedures are maintained in this top-level directory to avoid inconsistent copies.

### Electronics mapping

- `tpc_electronics_map.csv`: Mapping between online monitoring histogram bins and TPC electronics addresses.
- `tpc_electronics_with_cdb.csv`: Electronics mapping augmented with reconstruction layer and pad information.

The mapping includes the conversion between electronics ordering and reconstruction pad ordering, including the reversal of sector-local pad ordering between the two TPC sides.

The electronics mapping covers 159,744 electronics channel positions, of which 158,976 correspond to physical tracking pads.

### Run lists

| File | Number of runs | Description |
|---|---:|---|
| `alltpc_runlist_RUNDATABASE.txt` | 3413 | Original run database selection. |
| `alltpc_runlist_CANDIDATES.txt` | 3382 | Candidates after exclusion of unsuitable TPC operating conditions. |
| `alltpc_runlist_FILES_COMPLETE.txt` | 3202 | Candidates with all 48 online monitoring files present. |
| `alltpc_runlist_FILES_INCOMPLETE.txt` | 180 | Candidates with incomplete online monitoring input. |
| `alltpc_runlist_CDB.txt` | 3161 | Runs with successfully generated historical calibrations. |
| `alltpc_runlist_PRUNED.txt` | 3160 | Historical physics run selection after removal of the Vernier scan run. |

These lists document the historical calibration campaign. They should not be interpreted as immutable selections for all future physics analyses.

### Supporting information

- `BAD_RUNS.txt`: Historical run exclusions and their reasons.
- `run_durations.csv`: Run beginning and ending times and durations.
- `run_to_store.csv`: Association of runs with locally defined CAD luminosity-counting intervals.
- `tpcmon_file_completeness.csv`: Online monitoring file availability for candidate runs.

The CAD store mapping is a diagnostic resource. Store assignment is not itself a requirement for calibration generation.

## Directory and environment setup

The software is intended to execute within the sPHENIX computing environment at BNL.

The required reconstruction libraries, ROOT, Python, database access, and input data must be available as appropriate for the selected procedure.

The repository separates software and reference information from potentially large generated data products.

From this directory, execute:

```tcsh
./setup_directories.csh /path/to/bulk/storage
```

The setup script creates the required storage directories and symbolic links.

Generated products are organized under locations including:

- `onlmon/`
- `DeadAnalysis/`
- `out/`
- `err/`
- `log/`
- `recalibrate/synthetic_TPCMON/`
- `recalibrate/workspace/`

These generated products are excluded from Git.

The `TPCMON` symbolic link provides access to the original online monitoring histograms. For historical processing at BNL, it points to:

```text
/sphenix/lustre01/sphnxpro/commissioning/online_monitoring/histograms/TPCMON
```

The original online monitoring files are treated as read-only input.

An example local environment configuration is provided in `setup_local.csh.example`.

Individual operational procedures should be executed from the directories specified in their respective READMEs.

## Operational workflow

### 1. Determine

The original determination procedure uses online monitoring histograms to calculate relative channel occupancy.

The principal stages are:

1. Select candidate physics runs.
2. Identify runs with unsuitable or unavailable TPC operating conditions.
3. Determine online monitoring file availability.
4. Construct the electronics-to-reconstruction mapping.
5. Calculate and normalize relative channel occupancy.
6. Identify dead HV stripes, FEE boards, SAMPA groups, and residual individual channels.
7. Generate sparse dead-channel lists.
8. Generate and validate CDB payloads.

The determination software includes batch-processing facilities and utilities for verifying the completeness and reproducibility of the calibration campaign.

See [determine/README.md](determine/README.md).

### 2. Validate

The `TpcHitPruner` reconstruction subsystem removes hits associated with channels identified in the dead-channel calibration.

The subsystem operates directly on integer hit-set keys and pad indices in `TRKR_HITSET`, after TPC hit unpacking and laser-event rejection and before clustering.

Occupancy histograms collected BEFORE and AFTER pruning serve two purposes:

- Verify that the reconstruction subsystem removes exactly the hits specified by the calibration.
- Independently evaluate the agreement between the existing calibration and the observed detector response.

The validation software compares the measured occupancy with the calibration epsilon and identifies channel-level discrepancies.

The BEFORE occupancy is retained independently of the pruning decision, allowing the calibration to be evaluated without bias from its own application.

When no calibration is available, `TpcHitPruner` continues with an empty mask and forces occupancy histogramming on. This permits collection of the information needed to generate a calibration.

See [validate/README.md](validate/README.md).

### 3. Recalibrate

The recalibration procedure translates the BEFORE occupancy histograms into synthetic online monitoring histograms.

This allows the original dead-channel determination software to be reused without developing a second independent classification algorithm.

The synthetic input has unity `Channels_Always` normalization, and the online-monitoring-specific half-sector correction is disabled.

The remaining hierarchical classification and CDB generation procedures are unchanged.

The recalibration products are stored independently of the original calibration products.

Recalibration can be used to:

- Generate calibrations for previously uncalibrated runs.
- Improve existing calibrations when reconstruction identifies significant discrepancies.
- Investigate changes in detector response.

See [recalibrate/README.md](recalibrate/README.md).

## Historical run accounting

The original run database selection contained 3,413 runs.

Of these, 31 were excluded based on TPC operating conditions:

- 8 runs without the required Grafana records.
- 23 runs with the TPC at standby voltage.

This left 3,382 calibration candidates.

Of the candidate runs:

- 180 had incomplete online monitoring input.
- 41 had complete online monitoring input but unsuccessful dead-channel determination.
- 3,161 had successful calibration generation.

One additional run, corresponding to a Vernier scan, was retained in the calibration collection but removed from the historical physics run selection.

The historical calibration campaign therefore successfully calibrated approximately 93.5% of the candidate runs by run count.

The 221 unsuccessful calibration candidates represent potential targets for occupancy-based recalibration.

The 31 runs excluded because of unavailable or unsuitable TPC operating conditions constitute a fundamentally different category. Recovering their dead-channel calibrations would not recover the operating-condition information required for reliable physics reconstruction.

These 31 runs are not included in the proposed calibration recovery campaign.

## Validation and reproducibility

The reorganized software was tested against the original calibration campaign using an independent repository checkout and separate bulk storage.

The original calibration products were preserved throughout the tests.

### Historical determination

| Test | Result |
|---|---|
| Run database selection | All 3413 runs reproduced. |
| Candidate run selection | All 3382 runs reproduced. |
| Online monitoring completeness | All candidate classifications reproduced. |
| Run duration accounting | Historical results reproduced exactly. |
| CAD store mapping | Historical mapping reproduced exactly. |
| Electronics mapping | Historical mapping reproduced exactly. |
| Successful determination | All 3161 runs reproduced. |
| Unsuccessful determination with complete input | All 41 historical failures reproduced. |
| Determination CSV comparison | All 31,610 files byte-identical. |
| CDB payload comparison | All 3161 payloads passed. |
| CDB channel records compared | 68,969,243 records. |

The CDB comparison verified the payload tree structure, record counts, and individual stored values. ROOT file byte identity was not required.

### Reconstruction validation

The reconstruction validation procedure was demonstrated using run 79513, segment 0.

| Quantity | Result |
|---|---:|
| Processed events | 989 |
| BEFORE hits | 196,705,933 |
| AFTER hits | 194,772,945 |
| Removed hits | 1,932,988 |
| Channel-level pruning violations | 0 |

The comparison verified the correct relationship between the reconstruction pad ordering and the calibration channel addresses.

Tests of relative pad offsets independently established that zero offset gives substantially better agreement than either a positive or negative one-pad displacement.

The validation software also supports occupancy collected in the absence of a calibration.

### Recalibration validation

The complete recalibration procedure was demonstrated using the BEFORE occupancy from run 79513.

| Classification | Original | Recalibrated |
|---|---:|---:|
| HV | 9824 | 9824 |
| FEE | 7472 | 7728 |
| SAMPA | 384 | 448 |
| WTF | 3552 | 3189 |
| Total | 21232 | 21189 |

All 17,680 channels originally classified as HV, FEE, or SAMPA failures retained exactly their original classification.

The original and recalibrated masks agreed on mask membership for 99.312% of all physical tracking pads.

The automated recalibration procedure completed in 25.22 seconds, excluding the initial reconstruction required to collect occupancy.

All ten CSV files produced by the automated procedure were byte-identical to those produced by the corresponding manual procedure.

The modified determination macro was also tested with its original online monitoring input and default normalization settings. All ten CSV files for run 79513 remained byte-identical to the historical products.

## Present limitations

The historical determination has undergone a complete regression test across the original calibration collection.

The reconstruction validation and recalibration procedures have undergone detailed tests but have not yet been exercised across the complete run population.

In particular:

- The minimum occupancy statistics required for reliable recalibration remain to be established.
- Automatic discrepancy-based recalibration recommendations require empirical thresholds derived from production data.
- The recalibration procedure has been demonstrated for one run and one reconstruction segment.
- The newly generated calibration has passed payload validation but has not yet been tested in a subsequent reconstruction pass.
- Interpretation of merged QA metadata requires further development.
- Production and validation of time-dependent dead-channel calibrations remain future work.
- Simulation-specific application of run-dependent dead-channel calibrations requires further development and validation.

A successful software validation does not independently establish the physics quality of every calibration.

## Future production strategy

The intended production strategy is to retain BEFORE and AFTER occupancy information from `TpcHitPruner` during reconstruction.

This information will permit systematic monitoring of calibration quality without requiring a separate full reconstruction campaign solely for calibration validation.

Runs with missing calibrations can be processed to collect BEFORE occupancy and subsequently recalibrated.

Runs with existing calibrations can be evaluated using the same information, allowing recalibration to be targeted where it is scientifically justified.

The immediate recovery objective is to investigate the 221 candidate runs for which the historical calibration procedure was unsuccessful.

A second important objective is the consistent application of run-dependent detector acceptance in simulation. This is particularly important for physics measurements requiring absolute efficiency corrections.

The eventual goal is a unified calibration framework in which online monitoring provides the initial calibration, offline reconstruction provides independent validation, and occupancy-based recalibration provides a mechanism for recovery and improvement.