#!/usr/bin/env python3

import csv
from pathlib import Path

BASE = Path("../../../onlmon/monitor_stats")

CAD_FILE = BASE / "cad/cad_lumi_counting_clean.csv"
DURATION_FILE = BASE / "run_durations.csv"
OUTPUT_FILE = BASE / "run_to_store.csv"

# Read cleaned CAD events.

cad_events = []

with CAD_FILE.open(newline="") as f:
    for row in csv.DictReader(f):
        cad_events.append(
            (int(row["timestamp"]), row["event"].strip())
        )

cad_events.sort()

if len(cad_events) % 2 != 0:
    raise RuntimeError("CAD event count is not even")

# Construct numbered store intervals.

stores = []

for i in range(0, len(cad_events), 2):

    start_time, start_type = cad_events[i]
    stop_time, stop_type = cad_events[i + 1]

    if start_type != "START" or stop_type != "STOP":
        raise RuntimeError(
            f"CAD sequence failure at entries {i}, {i+1}: "
            f"{start_type}, {stop_type}"
        )

    stores.append({
        "store": i // 2,
        "start": start_time,
        "stop": stop_time,
    })

# Read validated DAQ run timestamps.

runs = []
run_times = {}

with DURATION_FILE.open(newline="") as f:

    for row in csv.DictReader(f):

        run = int(row["run"])
        runs.append(run)

        if not row["begin"] or not row["end"]:
            continue

        run_times[run] = (
            int(row["begin"]),
            int(row["end"])
        )

# Preserve the original midpoint assignment algorithm.

def find_store(run_begin, run_end):

    midpoint = (run_begin + run_end) // 2

    for store in stores:

        if store["start"] <= midpoint < store["stop"]:
            return store["store"]

    return None


run_to_store = {}

for run in sorted(set(runs)):

    if run not in run_times:
        continue

    begin, end = run_times[run]

    store = find_store(begin, end)

    if store is not None:
        run_to_store[run] = store

# Write the mapping.

with OUTPUT_FILE.open("w", newline="") as f:

    writer = csv.writer(f, lineterminator='\n')
    writer.writerow(["run", "store"])

    for run, store in sorted(run_to_store.items()):
        writer.writerow([run, store])

# Diagnostics.

unassigned = sorted(set(runs) - set(run_to_store))

print("CAD intervals       :", len(stores))
print("Candidate runs      :", len(runs))
print("Assigned runs       :", len(run_to_store))
print("Unassigned runs     :", len(unassigned))
print("Unassigned run list :", unassigned)
print("Output              :", OUTPUT_FILE)
