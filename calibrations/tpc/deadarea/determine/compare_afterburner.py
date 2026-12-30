import argparse
import filecmp
import time
import sys
from pathlib import Path

parser = argparse.ArgumentParser(
    description="Compare afterburner CSV products against a reference."
)
parser.add_argument(
    "reference",
    type=Path,
    help="Reference deadarea directory"
)
args = parser.parse_args()

reference = args.reference / "onlmon/csv"
generated = Path("../onlmon/csv")

runs = Path("../alltpc_runlist_CDB.txt").read_text().split()

prefixes = [
    "tpc_afterburner",
    "tpc_dead_channels",
    "tpc_dead_sampa",
    "tpc_fee_fraction",
    "tpc_hv_dead_fraction",
    "tpc_hv_mask",
    "tpc_module_unassigned",
    "tpc_module_uo_safe",
    "tpc_run_summary",
    "tpc_sampa_uo",
]

if not reference.is_dir():
    sys.exit(f"ERROR: Reference directory not found: {reference}")

if not generated.is_dir():
    sys.exit(f"ERROR: Generated directory not found: {generated}")

if not runs:
    sys.exit("ERROR: Empty run list")


def format_time(seconds):
    seconds = int(seconds)
    hours, remainder = divmod(seconds, 3600)
    minutes, seconds = divmod(remainder, 60)
    return f"{hours:02d}:{minutes:02d}:{seconds:02d}"


identical = 0
different = 0
missing = 0

total = len(runs)
start = time.monotonic()

print(f"Reference: {reference.resolve()}")
print(f"Generated: {generated.resolve()}")
print(f"Runs:      {total}")
print(f"Files:     {total * len(prefixes)}")
print(flush=True)

for index, run in enumerate(runs, start=1):
    for prefix in prefixes:
        name = f"{prefix}_{run}.csv"
        old = reference / name
        new = generated / name

        if not old.is_file() or not new.is_file():
            print(f"MISSING: {name}", flush=True)
            missing += 1
        elif filecmp.cmp(old, new, shallow=False):
            identical += 1
        else:
            print(f"DIFFERENT: {name}", flush=True)
            different += 1

    if index % 100 == 0 or index == total:
        elapsed = time.monotonic() - start
        remaining = elapsed * (total - index) / index

        print(
            f"Runs: {index:5d}/{total} "
            f"({100 * index / total:6.2f}%)  "
            f"Identical: {identical:5d}  "
            f"Different: {different}  "
            f"Missing: {missing}  "
            f"Elapsed: {format_time(elapsed)}  "
            f"ETA: {format_time(remaining)}",
            flush=True
        )

print()
print(f"Runs:       {total}")
print(f"Expected:   {total * len(prefixes)}")
print(f"Identical:  {identical}")
print(f"Different:  {different}")
print(f"Missing:    {missing}")
print(f"Elapsed:    {format_time(time.monotonic() - start)}")

sys.exit(1 if different or missing else 0)
