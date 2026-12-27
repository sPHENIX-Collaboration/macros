# TPC Electronics Mapping

## Purpose

This directory contains the software used to establish the correspondence between the TPC online monitoring (POMS) histogram bins, the TPC electronics channels, and the physical tracking pads defined by the sPHENIX Conditions Database (CDB).

The resulting mapping tables provide the electronics and geometry information required by the dead-area determination software.

## File Inventory

| File | Purpose |
|---|---|
| `make_tpc_electronics_map.py` | Generates the electronics mapping independently of ROOT, CDB, and detector geometry. |
| `export_tpc_fee_cdb.C` | Exports the physical pad information from the Fun4All CDB calibration `TPC_FEE_CHANNEL_MAP`. |
| `attach_tpc_fee_cdb.py` | Combines the electronics mapping with the CDB pad information using `poms_x` as the common key. |
| `tpc_fee_cdb.csv` | Reference export of the CDB pad mapping for one sector. |
| `README.md` | This documentation. |

The two authoritative output tables reside in the top-level `deadarea` directory:

- `../../tpc_electronics_map.csv`
- `../../tpc_electronics_with_cdb.csv`

These tables are included in the repository so that downstream software can be executed without regenerating the electronics mapping.

## Channel Accounting

Each TPC sector contains 26 FEEs, each with 256 electronics channels. Each FEE contains eight SAMPAs, each with 32 channels.

| Population | Per sector | Entire TPC |
|---|---:|---:|
| Electronics channel positions | 6,656 | 159,744 |
| Instrumented tracking pads | 6,624 | 158,976 |
| Other channel positions | 32 | 768 |

The electronics mapping tables intentionally include all electronics channel positions, not merely the instrumented tracking pads.

The 48 POMS monitoring servers are associated with 24 EBDCs. Servers `ebdc` and `ebdc+24` share the same electronics mapping.

## Dependencies

The two Python programs require Python 3 and use only standard-library modules.

The CDB export macro requires ROOT and a configured sPHENIX offline software environment providing `CDBInterface`, `CDBTTree`, and `recoConsts`, together with access to the CDB calibration files.

No software from `bless_this_mess` is required.

## Regenerating the Mapping

Execute the following commands from `determine/electronics_mapping`.

### Step 1: Generate the electronics lookup

```sh
python3 make_tpc_electronics_map.py
```

This produces `../../tpc_electronics_map.csv`, containing 159,744 records.

The program validates the FEE permutation and the conversions between POMS histogram bins, FEE channels, SAMPA channels, and groups of eight channels.

### Step 2: Export the CDB pad mapping

```sh
root -l -b -q 'export_tpc_fee_cdb.C("newcdbtag",79513,"tpc_fee_cdb.csv")'
```

This produces `tpc_fee_cdb.csv`, containing 6,656 records with the following fields:

- `poms_x`
- `layer`
- `cdb_phi`

The reference calibration was obtained using:

- Calibration name: `TPC_FEE_CHANNEL_MAP`
- Global tag: `newcdbtag`
- Timestamp: `79513`
- Payload filename: `8dc723e570afae13e631329f092db3ec_TpcFeePadPlacementv4-ana494_2024p022-ana500.root`

The payload was retrieved from:

```text
/cvmfs/sphenix.sdcc.bnl.gov/calibrations/sphnxpro/cdb/TPC_FEE_CHANNEL_MAP/8d/c7/
```

This step is unnecessary when using the reference `tpc_fee_cdb.csv` already included in the repository.

### Step 3: Combine the electronics and CDB mappings

```sh
python3 attach_tpc_fee_cdb.py
```

This produces `../../tpc_electronics_with_cdb.csv`, containing 159,744 records.

The program verifies that the CDB export contains exactly 6,656 unique keys spanning the range 0 through 6,655. It appends the CDB layer and phi information to each electronics record.

## Validation

On December 26, 2026, the complete mapping procedure was tested in a fresh clone of the reorganized repository.

All three mapping tables were independently regenerated and compared against the original reference files using the Unix `cmp` command.

| Mapping table | Records | Regression result |
|---|---:|---|
| `tpc_electronics_map.csv` | 159,744 | Byte-for-byte identical |
| `tpc_fee_cdb.csv` | 6,656 | Byte-for-byte identical |
| `tpc_electronics_with_cdb.csv` | 159,744 | Byte-for-byte identical |

The Python programs were subsequently updated to write the authoritative mapping tables directly into the top-level `deadarea` directory. Both programs were executed again, and both output tables remained byte-for-byte identical to their reference copies.

The Python CSV writers explicitly use Unix LF line endings to ensure reproducibility.

No changes to the electronics mapping algorithms were required during the repository reorganization.

## Precautions

The regeneration commands overwrite their respective output tables. Preserve reference copies before experimenting with different electronics permutations, CDB global tags, or timestamps.

The regression tests establish reproducibility of the existing mapping for the specified CDB calibration. They do not establish that the same calibration applies to every possible run or future detector configuration.