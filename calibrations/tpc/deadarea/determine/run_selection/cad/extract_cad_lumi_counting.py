#!/usr/bin/env python3

import csv
import json
from pathlib import Path
from datetime import datetime, timezone

BASE = Path("../../../onlmon/monitor_stats/cad")
INPUT_DIR = Path("reference")
OUTPUT_FILE = BASE / "cad_lumi_counting.csv"

MONTHS = [
    "2025-07",
    "2025-08",
    "2025-09",
    "2025-10",
    "2025-11",
    "2025-12",
    "2026-01",
    "2026-02",
]

events = set()
total_series = 0

for month in MONTHS:

    filename = INPUT_DIR / f"cad_lumi_counting_raw_{month}.json"

    with filename.open() as f:
        data = json.load(f)

    if data.get("status") != "success":
        raise RuntimeError(f"Invalid Prometheus response: {filename}")

    results = data["data"]["result"]
    total_series += len(results)

    print(f"{month}: {len(results)} series")

    for series in results:

        metric = series.get("metric", {})
        short_name = metric.get("short_name", "")

        if short_name == "Luminosity Counting Start Timestamp":
            event_type = "START"
        elif short_name == "Luminosity Counting Stop Timestamp":
            event_type = "STOP"
        else:
            continue

        for sample_time, value_string in series.get("values", []):

            try:
                event_time = float(value_string)
            except (ValueError, TypeError):
                continue

            if event_time <= 0:
                continue

            events.add((int(event_time), event_type))

events = sorted(events)

with OUTPUT_FILE.open("w", newline="") as f:

    writer = csv.writer(f)

    writer.writerow(["timestamp", "utc", "event"])

    for event_time, event_type in events:

        utc = datetime.fromtimestamp(
            event_time, tz=timezone.utc
        ).isoformat()

        writer.writerow([event_time, utc, event_type])

print()
print("Monthly files     :", len(MONTHS))
print("Prometheus series :", total_series)
print("Unique events     :", len(events))
print("START events      :", sum(t == "START" for _, t in events))
print("STOP events       :", sum(t == "STOP" for _, t in events))
print("Output            :", OUTPUT_FILE)
