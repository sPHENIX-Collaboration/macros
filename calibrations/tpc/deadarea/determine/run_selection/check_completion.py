import csv
from pathlib import Path

base = Path("../..")
csv_dir = base / "onlmon/csv"
output = base / "onlmon/monitor_stats"
output.mkdir(parents=True, exist_ok=True)


def read_runs(filename):
    return {
        int(line)
        for line in (base / filename).read_text().split()
    }


def write_runs(filename, runs):
    with (output / filename).open("w") as f:
        for run in sorted(runs):
            f.write(f"{run}\n")


candidates = read_runs("alltpc_runlist_CANDIDATES.txt")
complete_input = read_runs("alltpc_runlist_FILES_COMPLETE.txt")

with (base / "run_to_store.csv").open() as f:
    mapped = {int(row["run"]) for row in csv.DictReader(f)}

completed = set()

for path in sorted(csv_dir.glob("tpc_run_summary_*.csv")):
    run = int(path.stem.split("_")[-1])

    with path.open() as f:
        rows = list(csv.DictReader(f))

    detail = csv_dir / f"tpc_dead_channels_{run}.csv"

    if (
        len(rows) == 1
        and int(rows[0]["run"]) == run
        and rows[0]["status"] == "COMPLETE"
        and detail.is_file()
        and detail.stat().st_size > 0
    ):
        completed.add(run)
    else:
        print(f"INVALID completion: {run}")

incomplete_input = candidates - complete_input
failed_analysis = complete_input - completed
unexpected = completed - complete_input

print()
print(f"Candidate runs:             {len(candidates)}")
print(f"Complete OnlMon input:      {len(complete_input)}")
print(f"Incomplete OnlMon input:    {len(incomplete_input)}")
print(f"Successful analyses:        {len(completed)}")
print(f"Failed analyses:            {len(failed_analysis)}")
print(f"Unexpected completions:     {len(unexpected)}")

print()
print(f"CAD-mapped runs:            {len(mapped)}")
print(f"Mapped but not completed:   {len(mapped - completed)}")
print(f"Completed but not mapped:   {len(completed - mapped)}")

write_runs("completed_runs.txt", completed)
write_runs("failed_analysis.txt", failed_analysis)
write_runs("incomplete_input.txt", incomplete_input)
write_runs("missing_completion.txt", mapped - completed)
write_runs("unexpected_completion.txt", unexpected)
write_runs("recovery_candidates.txt", candidates - completed)
