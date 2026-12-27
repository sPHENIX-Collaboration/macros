#!/usr/bin/env python3

import requests
import json
import csv
from pathlib import Path
from datetime import datetime, timezone


PROM_URL = "http://130.199.6.28:9090/api/v1/query_range"

QUERY = (
    'sphenix_cad_relMon{'
    'short_name=~"Luminosity Counting Start Timestamp|'
    'Luminosity Counting Stop Timestamp"'
    '}'
)

# Query one calendar month at a time.
# At 5-minute sampling even a 31-day month is only 8928 points,
# safely below the Prometheus 11,000-point limit.
MONTHS = [
    ("2025-07-01T00:00:00Z", "2025-08-01T00:00:00Z", "2025-07"),
    ("2025-08-01T00:00:00Z", "2025-09-01T00:00:00Z", "2025-08"),
    ("2025-09-01T00:00:00Z", "2025-10-01T00:00:00Z", "2025-09"),
    ("2025-10-01T00:00:00Z", "2025-11-01T00:00:00Z", "2025-10"),
    ("2025-11-01T00:00:00Z", "2025-12-01T00:00:00Z", "2025-11"),
    ("2025-12-01T00:00:00Z", "2026-01-01T00:00:00Z", "2025-12"),
    ("2026-01-01T00:00:00Z", "2026-02-01T00:00:00Z", "2026-01"),
    ("2026-02-01T00:00:00Z", "2026-03-01T00:00:00Z", "2026-02"),
]

STEP = "5m"

OUTPUT_DIR = Path("../../../onlmon/monitor_stats/cad/live")
OUTPUT_DIR.mkdir(parents=True, exist_ok=True)

OUTPUT_CSV = OUTPUT_DIR / "cad_lumi_counting.csv"


# ----------------------------------------------------------------------
# Fetch all months
# ----------------------------------------------------------------------

events = set()

total_series = 0

for begin, end, tag in MONTHS:

    raw_file = OUTPUT_DIR / f"cad_lumi_counting_raw_{tag}.json"

    params = {
        "query": QUERY,
        "start": begin,
        "end": end,
        "step": STEP,
    }

    print()
    print("Querying Prometheus...")
    print("Month:", tag)
    print("Query:", QUERY)
    print("Begin:", begin)
    print("End:  ", end)

    response = requests.get(
        PROM_URL,
        params=params,
        timeout=300
    )

    if not response.ok:
        print("HTTP status:", response.status_code)
        print("Prometheus says:")
        print(response.text)
        raise SystemExit(1)

    data = response.json()

    # Preserve the complete raw Prometheus response for this month.
    with open(raw_file, "w") as f:
        json.dump(data, f, indent=2)

    print("Wrote raw response:", raw_file)

    results = data.get("data", {}).get("result", [])

    print("Prometheus series:", len(results))

    total_series += len(results)

    # ------------------------------------------------------------------
    # Extract CAD event timestamps.
    #
    # IMPORTANT:
    # The Prometheus SAMPLE TIME is not the event time.
    #
    # CAD publishes the actual Unix timestamp of the luminosity-counting
    # event as the VALUE of the metric.  This is also why the Grafana
    # annotation uses "useValueForTime".
    # ------------------------------------------------------------------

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

            # Ignore unset/invalid timestamps.
            if event_time <= 0:
                continue

            event_time = int(event_time)

            # Prometheus may report the same CAD timestamp repeatedly.
            # The set removes those repetitions while preserving every
            # distinct CAD event value.
            events.add((event_time, event_type))


# ----------------------------------------------------------------------
# Sort all unique events from all months into one chronological history.
# ----------------------------------------------------------------------

events = sorted(events)


# ----------------------------------------------------------------------
# Write unified event table.
# ----------------------------------------------------------------------

with open(OUTPUT_CSV, "w", newline="") as f:

    writer = csv.writer(f)

    writer.writerow([
        "timestamp",
        "utc",
        "event"
    ])

    for event_time, event_type in events:

        utc_string = datetime.fromtimestamp(
            event_time,
            tz=timezone.utc
        ).isoformat()

        writer.writerow([
            event_time,
            utc_string,
            event_type
        ])


# ----------------------------------------------------------------------
# Summary
# ----------------------------------------------------------------------

n_start = sum(1 for _, event_type in events if event_type == "START")
n_stop = sum(1 for _, event_type in events if event_type == "STOP")

print()
print("CAD LUMINOSITY COUNTING FETCH COMPLETE")
print("--------------------------------------")
print("Monthly queries   :", len(MONTHS))
print("Prometheus series :", total_series)
print("Unique events     :", len(events))
print("START events      :", n_start)
print("STOP events       :", n_stop)
print("Event table       :", OUTPUT_CSV)

print()
print("First 10 events:")

for event_time, event_type in events[:10]:

    utc_string = datetime.fromtimestamp(
        event_time,
        tz=timezone.utc
    ).isoformat()

    print(event_time, utc_string, event_type)


print()
print("Last 10 events:")

for event_time, event_type in events[-10:]:

    utc_string = datetime.fromtimestamp(
        event_time,
        tz=timezone.utc
    ).isoformat()

    print(event_time, utc_string, event_type)
