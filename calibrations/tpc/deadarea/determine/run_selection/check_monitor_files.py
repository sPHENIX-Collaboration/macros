
import re
from collections import defaultdict

available = defaultdict(set)

with open("../../onlmon/monitor_stats/MonitoredRuns.txt") as f:
    for line in f:
        m = re.fullmatch(r"Run_(\d+)-TPCMON_(\d+)\.root", line.strip())
        if m:
            run, server = map(int, m.groups())
            if 0 <= server < 48:
                available[run].add(server)

with open("../../alltpc_runlist_CANDIDATES.txt") as f:
    runs = [int(line.strip()) for line in f if line.strip()]

complete = []
incomplete = []

with open("../../onlmon/monitor_stats/tpcmon_file_completeness.csv", "w") as csv:
    csv.write("run,n_files,missing_servers\n")

    for run in runs:
        missing = sorted(set(range(48)) - available[run])
        csv.write(
            f'{run},{48-len(missing)},"'
            + " ".join(map(str, missing)) + '"\n'
        )
        if missing:
            incomplete.append(run)
        else:
            complete.append(run)

with open("../../onlmon/monitor_stats/alltpc_runlist_FILES_COMPLETE.txt", "w") as f:
    for run in complete:
        f.write(f"{run}\n")

with open("../../onlmon/monitor_stats/alltpc_runlist_FILES_INCOMPLETE.txt", "w") as f:
    for run in incomplete:
        f.write(f"{run}\n")

print("Total runs:", len(runs))
print("Complete (48 files):", len(complete))
print("Incomplete:", len(incomplete))
