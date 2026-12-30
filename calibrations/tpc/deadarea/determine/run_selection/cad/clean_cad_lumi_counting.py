#!/usr/bin/env python3

import csv
from datetime import datetime, timezone


INPUT_FILE = "../../../onlmon/monitor_stats/cad/cad_lumi_counting.csv"
OUTPUT_FILE = "../../../onlmon/monitor_stats/cad/cad_lumi_counting_clean.csv"


# ----------------------------------------------------------------------
# Read the raw deduplicated CAD event history.
# ----------------------------------------------------------------------

events = []

with open(INPUT_FILE, newline="") as f:

    reader = csv.DictReader(f)

    for row in reader:

        events.append({
            "timestamp": int(row["timestamp"]),
            "event": row["event"].strip()
        })


events.sort(key=lambda x: x["timestamp"])


# ----------------------------------------------------------------------
# Collapse consecutive events of the same type.
#
# IMPORTANT:
# Keep the LAST member of each same-type sequence.
#
# Example:
#
#     START
#     STOP
#     STOP
#     STOP
#     START
#
# becomes
#
#     START
#     STOP   <- last STOP
#     START
#
# No attempt is made here to infer stores or repair missing events.
# This operation only removes repeated same-state CAD announcements.
# ----------------------------------------------------------------------

clean = []

for event in events:

    if not clean:
        clean.append(event)
        continue

    if event["event"] == clean[-1]["event"]:

        # Replace previous same-type event with the later one.
        clean[-1] = event

    else:

        clean.append(event)


# ----------------------------------------------------------------------
# Write cleaned history.
# ----------------------------------------------------------------------

with open(OUTPUT_FILE, "w", newline="") as f:

    writer = csv.writer(f)

    writer.writerow([
        "timestamp",
        "utc",
        "event"
    ])

    for event in clean:

        timestamp = event["timestamp"]

        utc = datetime.fromtimestamp(
            timestamp,
            tz=timezone.utc
        ).isoformat()

        writer.writerow([
            timestamp,
            utc,
            event["event"]
        ])


# ----------------------------------------------------------------------
# Diagnostics.
# ----------------------------------------------------------------------

n_input = len(events)
n_output = len(clean)
n_removed = n_input - n_output

n_start = sum(e["event"] == "START" for e in clean)
n_stop = sum(e["event"] == "STOP" for e in clean)

same_type_remaining = 0

for previous, current in zip(clean[:-1], clean[1:]):

    if previous["event"] == current["event"]:
        same_type_remaining += 1


print()
print("CAD LUMINOSITY COUNTING CLEAN COMPLETE")
print("--------------------------------------")
print("Input events        :", n_input)
print("Output events       :", n_output)
print("Removed stutters    :", n_removed)
print("START events        :", n_start)
print("STOP events         :", n_stop)
print("Same-type remaining :", same_type_remaining)
print("Output              :", OUTPUT_FILE)

print()

if clean:
    print("First event :", clean[0]["event"], clean[0]["timestamp"])
    print("Last event  :", clean[-1]["event"], clean[-1]["timestamp"])
