
#!/usr/bin/env python3

import csv
from sqlalchemy import create_engine, text

DATABASE = "postgresql://phnxrc@sphnxdaqdbreplica.sdcc.bnl.gov/daq"

with open("../../alltpc_runlist_CANDIDATES.txt") as f:
    runs = sorted({int(line.strip()) for line in f if line.strip()})

engine = create_engine(DATABASE)

query = text("""
    SELECT
        runnumber,
        extract(epoch from brtimestamp AT TIME ZONE 'America/New_York')
            AS begin_run,
        extract(epoch from ertimestamp AT TIME ZONE 'America/New_York')
            AS end_run
    FROM run
    WHERE runnumber IN :runs
""").bindparams(__import__("sqlalchemy").bindparam("runs", expanding=True))

with engine.connect() as conn:
    rows = conn.execute(query, {"runs": runs}).fetchall()

engine.dispose()

results = {int(r.runnumber): r for r in rows}

with open("../../onlmon/monitor_stats/run_durations.csv", "w", newline="") as f:
    writer = csv.writer(f, lineterminator='\n')
    writer.writerow(["run", "begin", "end", "duration_seconds"])

    for run in runs:
        r = results.get(run)
        if r is None or r.begin_run is None or r.end_run is None:
            writer.writerow([run, "", "", ""])
        else:
            begin = int(r.begin_run)
            end = int(r.end_run)
            writer.writerow([run, begin, end, end - begin])

print(f"Requested {len(runs)} runs")
print(f"Database returned {len(rows)} records")
print("Wrote run_durations.csv")
