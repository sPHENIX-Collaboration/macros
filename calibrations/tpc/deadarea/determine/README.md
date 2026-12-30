# Historical TPC Dead-Channel Determination

## Purpose

This directory contains the operational software used to determine
TPC dead-channel calibrations from historical online monitoring
histograms and convert the results into CDB payloads suitable for
use by TpcHitPruner.

The procedure has been reproduced in a clean repository checkout,
using independent output storage, and compared against the original
historical calibration results.

The objective of this directory is historical reproducibility.
Independent validation using reconstructed TPC hits is performed
in ../validate/. Future calibration using reconstructed occupancy
histograms is performed in ../recalibrate/.

## Prerequisites

- Access to the SDCC computing environment.
- The sPHENIX offline software environment, including ROOT
  and CDBTTree.
- Access to the historical TPC online monitoring ROOT files.
- Python 3 for run selection and regression utilities.
- HTCondor for large-scale processing.
- Sufficient external storage for generated analysis products.

Complete the directory and storage setup described in the parent
README.md before executing the procedures below.

All commands in this document are executed from determine/
unless explicitly stated otherwise.

The shell commands assume tcsh.

Initialize the sPHENIX software environment:

    source /opt/sphenix/core/bin/sphenix_setup.csh -n new

## Directory organization

| File or directory | Purpose |
| --- | --- |
| electronics_mapping/ | Construction of the electronics-to-pad mapping |
| run_selection/ | Historical run selection and input completeness checks |
| plot_tpc_epsilon_afterburner_sparse.C | Main dead-channel determination algorithm |
| ProcessDead.sh | Per-run analysis execution wrapper |
| condor_dead_analysis.job | Full historical analysis submission |
| compare_afterburner.py | Exact CSV regression comparison |
| make_tpc_dead_cdb.C | Generation and internal validation of CDB payloads |
| ProduceCDB.sh | Per-run CDB generation wrapper |
| condor_generate_cdb.job | Full CDB production submission |
| compare_cdb_payloads.C | Exact calibration-value regression comparison |

The authoritative run lists and electronics mapping tables are
maintained in the parent directory. They are not duplicated here.

Historical development utilities in ../bless_this_mess/ are not
dependencies of this procedure.

## Step 1: Electronics mapping

The electronics mapping establishes the correspondence between
online monitoring histogram bins, electronics identifiers,
TPC sectors, layers, and pad coordinates.

See electronics_mapping/README.md for the complete procedure
and its regression tests.

The resulting mapping used by the dead-channel determination
algorithm is:

    ../tpc_electronics_with_cdb.csv

The TPC contains 158976 active pad channels. The electronics
mapping also accounts for 768 inactive electronics positions.

## Step 2: Run selection

See run_selection/README.md for the complete historical run
selection procedure, including DAQ database queries, conditions
exclusions, online monitoring file inventory, and CAD store
assignment.

The historical run population is:

| Selection stage | Runs |
| --- | ---: |
| Initial DAQ database selection | 3413 |
| Excluded for TPC conditions deficiencies | 31 |
| Candidate runs | 3382 |
| Incomplete online monitoring input | 180 |
| Complete online monitoring input | 3202 |
| Failed dead-channel determination | 41 |
| Successful dead-channel determination | 3161 |

The principal input list for dead-channel determination is:

    ../alltpc_runlist_FILES_COMPLETE.txt

The principal input list for CDB generation is:

    ../alltpc_runlist_CDB.txt

CAD store assignment is useful for diagnosing common failures
across runs but is not itself a requirement for CDB generation.

## Step 3: Dead-channel determination

The main analysis macro is:

    plot_tpc_epsilon_afterburner_sparse.C

The algorithm uses the Channels_in_Packet and Channels_Always
histograms from the online monitoring files.

The analysis includes:

- Electronics-to-pad mapping.
- Preliminary response normalization.
- Half-sector response corrections.
- Final response normalization.
- Identification of dead HV regions.
- Identification of dead FEE boards.
- Identification of dead SAMPA groups.
- Identification of remaining low-response individual channels.

The individual-channel category is historically designated WTF.

The classification hierarchy prevents channels assigned to
a larger hardware failure from being counted again in a
subsequent classification.

Sector-edge exclusions are used in portions of the analysis
to avoid interpreting normal geometrical response variations
as dead-channel behavior.

### Single-run execution

For example:

    root -l -b -q 'plot_tpc_epsilon_afterburner_sparse.C(79513)'

Run 79513 is a useful reference run for testing.

Run 75240 is a useful short-duration reference run.

Run 71812 is a known historical failure associated with an
invalid preliminary median.

### Condor production

Submit the complete historical analysis:

    condor_submit condor_dead_analysis.job

The submission contains 3202 jobs.

Each job receives a zero-based process index, which ProcessDead.sh
converts to a line number in alltpc_runlist_FILES_COMPLETE.txt.

The wrapper checks both the ROOT exit status and the existence
of the required completion products.

In particular, a successful ROOT exit does not necessarily
indicate successful scientific analysis. Some historical
analysis failures return a ROOT exit status of zero.

The wrapper returns exit status 2 when ROOT returns successfully
but the required analysis completion products are missing or
invalid.

The wrapper removes any previous summary and detailed dead-channel
CSV files for the selected run before executing the analysis,
preventing stale completion products from being mistaken for
successful new results.

### Output products

The analysis generates CSV, ROOT, and graphical products beneath:

    ../onlmon/

The ten CSV product families used for historical regression are:

    tpc_afterburner
    tpc_dead_channels
    tpc_dead_sampa
    tpc_fee_fraction
    tpc_hv_dead_fraction
    tpc_hv_mask
    tpc_module_unassigned
    tpc_module_uo_safe
    tpc_run_summary
    tpc_sampa_uo

Each CSV filename includes the corresponding run number.

The principal inputs to subsequent CDB generation are:

    ../onlmon/csv/tpc_run_summary_<run>.csv
    ../onlmon/csv/tpc_dead_channels_<run>.csv

The summary must indicate COMPLETE.

### Completion accounting

After production, execute:

    cd run_selection
    python3 check_completion.py
    cd ..

See run_selection/README.md for the interpretation of the
completion lists and recovery candidates.

The historical successful run list contains 3161 runs.

## Step 4: Regression of dead-channel determination

An independent historical reference directory is required.

Set the shell variable original to the absolute path of the
historical deadarea directory. This directory must contain the
original analysis products beneath onlmon/csv/.

Execute:

    time python3 compare_afterburner.py "$original"
    echo $status

The comparison checks all ten CSV product families for every
run in alltpc_runlist_CDB.txt.

Files are compared byte-for-byte, rather than by file size,
modification time, or selected numerical quantities.

The utility reports progress, elapsed time, and estimated
remaining time every 100 runs.

A nonzero exit status indicates missing or different files.

## Step 5: CDB payload generation

The macro make_tpc_dead_cdb.C converts the sparse dead-channel
analysis results into the calibration format consumed by
TpcHitPruner.

The macro validates the input summary and detailed channel
records before generating the payload.

The historical classification codes are:

| Reason code | Classification |
| ---: | --- |
| 0 | Individual low-response channel (WTF) |
| 1 | HV |
| 2 | FEE |
| 4 | SAMPA |

The online monitoring pad-coordinate convention differs from
the reconstruction convention on side 1.

The required side-1 reflection is performed during CDB
generation. The resulting CDB coordinates are reconstruction
coordinates.

This reflection must not be applied a second time by
TpcHitPruner or by subsequent validation software.

The historical calibration is run-dependent rather than
time-dependent within a run. Consequently, the BCO field
is set to zero for these payloads.

### Payload structure

Each ROOT payload contains two TTrees.

Single:

| Branch | Type |
| --- | --- |
| ITotalDeadChannels | Int_t |

Multiple:

| Branch | Type |
| --- | --- |
| Fepsilon | Float_t |
| IID | Int_t |
| Ilayer | Int_t |
| Ipad | Int_t |
| Ireason | Int_t |
| Isector | Int_t |
| Iside | Int_t |
| gbco | ULong_t |

Single contains one entry.

Multiple contains one entry for every dead-channel record.

The macro writes a temporary payload, reopens it, and checks
its contents before publishing the final filename.

Existing final or temporary payloads are not overwritten.

### Single-run execution

For example:

    root -l -b -q 'make_tpc_dead_cdb.C(79513)'

The output is:

    ../DeadAnalysis/CDB_Files/tpc_dead_channels_79513.root

Successful generation includes an internal validation result.

### Condor production

The CDB output directory should be empty before starting a
complete independent reproduction.

Submit:

    condor_submit condor_generate_cdb.job

The submission contains 3161 jobs.

Each job receives a zero-based process index, which ProduceCDB.sh
converts to a line number in alltpc_runlist_CDB.txt.

The wrapper propagates ROOT failures and checks that the
expected output payload exists and is nonempty.

All 3161 historical CDB generation jobs are expected to succeed.

## Step 6: Regression of CDB payloads

The comparison macro compares newly generated CDB payloads
against an independent historical reference.

The historical reference directory must contain the original
payloads beneath DeadAnalysis/CDB_Files/.

To compare a single run:

    time root -l -b -q 'compare_cdb_payloads.C("'"${original}"'",79513)'
    echo $status

To compare the complete historical calibration:

    time root -l -b -q 'compare_cdb_payloads.C("'"${original}"'")'
    echo $status

The quoting shown above is intentional and is compatible
with tcsh.

The comparison checks:

- Required tree and branch structure.
- Branch data types.
- Tree entry counts.
- Total dead-channel counts.
- Every channel identifier.
- Every side, sector, layer, and pad coordinate.
- Every reason code.
- Every epsilon value.
- Every BCO value using its native unsigned integer type.

The comparison is entry-by-entry and requires identical
record ordering.

Floating-point values are compared exactly, without a
numerical tolerance. Two NaN values are considered equivalent.

ROOT serialization metadata and compression differences are
not compared. The objective is exact calibration-value
equivalence, not byte-for-byte ROOT file identity.

Progress, elapsed time, and estimated remaining time are
reported every 100 runs.

The macro returns a nonzero exit status if any payload
comparison fails.

## Condor job monitoring

The following commands are useful for monitoring production:

    condor_q <cluster>
    condor_history <cluster> -af ExitCode | sort -n | uniq -c

The historical submission files use individual event logs
beneath /tmp/, as required by the SDCC submission environment.

The condor_watch_q utility can also be used for convenience.
However, during validation it occasionally failed to initialize
individual job event logs and displayed incomplete progress
information.

This did not affect production.

Use condor_q and condor_history for authoritative job accounting.

## Historical regression results

The procedure was reproduced from a clean repository checkout
on December 26-27, 2026, using independent output storage.

The original historical analysis products and CDB payloads
were retained unchanged as regression references.

### Dead-channel determination

Condor cluster: 214551

| Result | Count |
| --- | ---: |
| Submitted jobs | 3202 |
| Successful analyses | 3161 |
| Historical analysis failures | 41 |

The identities of all 41 failed runs were reproduced exactly.

The complete CSV regression produced:

| Result | Count |
| --- | ---: |
| Runs compared | 3161 |
| Expected CSV files | 31610 |
| Identical CSV files | 31610 |
| Different CSV files | 0 |
| Missing CSV files | 0 |

The full byte-for-byte comparison required approximately
61 minutes.

The permanent comparison utility subsequently added progress
and ETA reporting. Its initial progress reporting was tested
against the same data.

### CDB generation pilot

The two reference runs were first generated locally and
then independently generated through Condor.

Condor pilot cluster: 214565

| Run | Calibration records | Differences |
| --- | ---: | ---: |
| 79513 | 21232 | 0 |
| 75240 | 20887 | 0 |

Both Condor jobs returned exit status zero.

The protection against overwriting an existing payload was
also tested successfully.

### Full CDB generation and regression

Condor production cluster: 214566

The full production required approximately 21 minutes.

The complete scientific regression produced:

| Result | Count |
| --- | ---: |
| Expected payloads | 3161 |
| Payloads compared | 3161 |
| Successful comparisons | 3161 |
| Failed comparisons | 0 |
| Calibration records compared | 68969243 |
| Calibration-value differences | 0 |

A total of 551753944 individual channel-level field values
were compared, in addition to the tree structures and
total dead-channel counts.

The comparison loop required 210.0 seconds.

Total wall-clock execution time, including ROOT startup,
was 3 minutes and 37.26 seconds.

The final exit status was zero.

## Known limitations and scope

The historical calibration depends on the availability and
quality of online monitoring histograms.

Of the 3382 candidate runs, 180 lacked complete online
monitoring input and 41 failed the dead-channel analysis.

These 221 runs are candidates for future calibration using
reconstructed TPC occupancy histograms.

They are distinct from the 31 runs excluded because of
underlying TPC conditions deficiencies.

The historical CDB generation macro expects a nonempty
dead-channel map. A future calibration procedure must also
allow for the possibility of a valid empty dead-channel map.

The CSV regression covers the ten designated CSV product
families for successful runs. It does not compare graphical
products, diagnostic ROOT files, or failed-run diagnostic
output byte-for-byte.

Exact historical reproducibility does not establish that
every historical dead-channel classification is physically
correct.

Independent validation using reconstructed TPC hits is the
purpose of ../validate/.

Future calibration directly from reconstructed occupancy
histograms is the purpose of ../recalibrate/.

## Conclusion

The historical dead-channel determination procedure has been
independently reproduced from its original inputs.

All 31610 designated CSV products were reproduced
byte-for-byte.

All 3161 historical CDB payloads were reproduced with exact
calibration-value agreement across 68969243 channel records.

The historical calibration procedure is therefore reproducible
without relying on archived intermediate analysis products.
