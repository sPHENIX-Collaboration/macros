#!/usr/bin/env python3

from pathlib import Path

base = Path("../..")

database_file = base / "alltpc_runlist_RUNDATABASE.txt"
bad_runs_file = base / "BAD_RUNS.txt"
output_file = base / "alltpc_runlist_CANDIDATES.txt"

initial_categories = {
    "# No grafana records",
    "# TPC voltage at standby:",
}

runs = [
    int(line.strip())
    for line in database_file.read_text().splitlines()
    if line.strip()
]

excluded = set()
active = False

for line in bad_runs_file.read_text().splitlines():
    line = line.strip()

    if not line:
        continue

    if line.startswith("#"):
        active = line in initial_categories
    elif active:
        excluded.add(int(line))

candidates = [run for run in runs if run not in excluded]

assert len(runs) == len(set(runs)), "Duplicate database runs"
assert excluded.issubset(runs), "Excluded run absent from database list"
assert len(excluded) == 31, "Unexpected initial exclusion count"

output_file.write_text(
    "".join(f"{run}\n" for run in candidates)
)

print(f"Database runs:       {len(runs)}")
print(f"Initial exclusions:  {len(excluded)}")
print(f"Candidate runs:      {len(candidates)}")
print(f"Wrote {output_file}")
