# CAD Reference Data

This directory preserves the original CAD luminosity-counting data retrieved on September 19, 2026.

These files are historical inputs and regression references. They must not be overwritten by subsequent executions of the analysis scripts.

## File inventory

| File | Contents |
|---|---|
| `cad_lumi_counting_raw_2025-07.json` | July 2025 Prometheus response |
| `cad_lumi_counting_raw_2025-08.json` | August 2025 Prometheus response |
| `cad_lumi_counting_raw_2025-09.json` | September 2025 Prometheus response |
| `cad_lumi_counting_raw_2025-10.json` | October 2025 Prometheus response |
| `cad_lumi_counting_raw_2025-11.json` | November 2025 Prometheus response |
| `cad_lumi_counting_raw_2025-12.json` | December 2025 Prometheus response |
| `cad_lumi_counting_raw_2026-01.json` | January 2026 Prometheus response |
| `cad_lumi_counting_raw_2026-02.json` | February 2026 Prometheus response |
| `cad_lumi_counting.csv` | 1,365 distinct CAD announcements |
| `cad_lumi_counting_clean.csv` | 1,230 cleaned CAD announcements defining 615 intervals |

The JSON files contain the complete original monthly Prometheus responses, including metric labels, sample timestamps, and metric values.

Both CSV files retain their original CRLF line-ending convention.

## Provenance and validation

The files were copied from the original deadarea calibration development directory during the repository reorganization.

On December 26, 2026:

- All eight JSON responses were independently retrieved from the original Prometheus server and found to be byte-for-byte identical.
- Both CSV tables were independently regenerated from the preserved data and found to be byte-for-byte identical.
- The resulting run-to-store mapping reproduced the historical `run_to_store.csv` exactly.

See `../README.md` for the extraction, cleaning, assignment, and regression-test procedures.