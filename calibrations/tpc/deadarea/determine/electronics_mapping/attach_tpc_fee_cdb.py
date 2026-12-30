#!/usr/bin/env python3
"""Join Fun4All CDB layer/phi to the Step-1 electronics lookup by poms_x."""
import csv
from pathlib import Path

base = Path(__file__).resolve().parent
cdb = {}
with (base / 'tpc_fee_cdb.csv').open(newline='') as f:
    for row in csv.DictReader(f):
        key = int(row['poms_x'])
        assert key not in cdb, f'duplicate CDB key {key}'
        cdb[key] = (row['layer'], row['cdb_phi'])
assert set(cdb) == set(range(6656)), 'CDB must contain exactly keys 0..6655'
source = base.parent.parent / 'tpc_electronics_map.csv'
target = base.parent.parent / 'tpc_electronics_with_cdb.csv'
with source.open(newline='') as inp, target.open('w', newline='') as out:
    reader = csv.DictReader(inp)
    writer = csv.writer(out, lineterminator='\n')
    writer.writerow(reader.fieldnames + ['layer', 'cdb_phi'])
    count = 0
    for row in reader:
        writer.writerow([row[field] for field in reader.fieldnames] + list(cdb[int(row['poms_x'])]))
        count += 1
assert count == 24 * 6656, f'unexpected number of rows: {count}'
print(f'Wrote {count:,} records to {target}')
