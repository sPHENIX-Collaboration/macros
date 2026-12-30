#!/usr/bin/env python3
"""Compare two sparse TPC dead-channel CSV calibrations."""
import argparse
import csv
from collections import Counter
from pathlib import Path

LABELS = ('LIVE*', 'HV', 'FEE', 'SAMPA', 'WTF')

def pads(layer):
    return 94 if layer <= 22 else 128 if layer <= 38 else 192

def read_map(path, run):
    result = {}
    with open(path, newline='') as f:
        reader = csv.DictReader(f)
        required = {'run', 'side', 'sector', 'layer', 'phi_index', 'classification'}
        if not required.issubset(reader.fieldnames or []):
            raise ValueError(f'{path}: missing required columns')
        for row in reader:
            if int(row['run']) != run:
                raise ValueError(f'{path}: unexpected run at line {reader.line_num}')
            s, sec, l, p = key = tuple(int(row[k]) for k in ('side','sector','layer','phi_index'))
            c = row['classification'].strip()
            if not (0 <= s < 2 and 0 <= sec < 12 and 7 <= l <= 54 and 0 <= p < pads(l)):
                raise ValueError(f'{path}: invalid address {key}')
            if key in result or c not in LABELS[1:]:
                raise ValueError(f'{path}: duplicate address or invalid classification: {key}, {c}')
            result[key] = c
    summary = Path(path).with_name(f'tpc_run_summary_{run}.csv')
    with summary.open(newline='') as f:
        rows = list(csv.DictReader(f))
    if len(rows) != 1 or int(rows[0]['run']) != run or rows[0]['status'] != 'COMPLETE':
        raise ValueError(f'{summary}: incomplete or invalid summary')
    counts = Counter(result.values())
    if int(rows[0]['tracking_pads']) != 158976 or int(rows[0]['total_dead']) != len(result):
        raise ValueError(f'{summary}: total mismatch')
    for c in LABELS[1:]:
        if int(rows[0][c.lower()+'_dead']) != counts[c]:
            raise ValueError(f'{summary}: {c} count mismatch')
    return result

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('run', type=int)
    parser.add_argument('original')
    parser.add_argument('new')
    parser.add_argument('--changes', help='Optional CSV of changed channels (no overwrite)')
    args = parser.parse_args()
    old, new = (read_map(p, args.run) for p in (args.original, args.new))
    matrix = Counter()
    changes = []
    for s in range(2):
        for sec in range(12):
            for l in range(7,55):
                for p in range(pads(l)):
                    key = (s,sec,l,p)
                    a,b = old.get(key,LABELS[0]),new.get(key,LABELS[0])
                    matrix[a,b] += 1
                    if a != b:
                        changes.append((*key,a,b))
    assert sum(matrix.values()) == 158976
    print(f'Run {args.run}: rows original, columns new')
    print(f'{"Original":>10}' + ''.join(f'{c:>10}' for c in (*LABELS,'Total')))
    for a in LABELS:
        print(f'{a:>10}' + ''.join(f'{matrix[a,b]:>10d}' for b in LABELS) + f'{sum(matrix[a,b] for b in LABELS):>10d}')
    print(f'{"Total":>10}' + ''.join(f'{sum(matrix[a,b] for a in LABELS):>10d}' for b in LABELS) + f'{sum(matrix.values()):>10d}')
    recovered = len(old.keys()-new.keys())
    discovered = len(new.keys()-old.keys())
    both = old.keys() & new.keys()
    reclassified = sum(old[k]!=new[k] for k in both)
    print(f'\nRecovered (newly unmasked): {recovered}')
    print(f'Discovered (newly masked): {discovered}')
    print(f'Masked in both: {len(both)}')
    print(f'Reclassified among masked in both: {reclassified}')
    print(f'Mask membership changes: {recovered+discovered}')
    print(f'Net dead-pad change: {len(new)-len(old):+d}')
    print(f'All classification changes: {len(changes)}')
    print('LIVE* means unlisted, not proven live.')
    if args.changes:
        with open(args.changes,'x',newline='') as f:
            w=csv.writer(f)
            w.writerow(['side','sector','layer','phi_index','original','new'])
            w.writerows(changes)

if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError) as e:
        raise SystemExit(f'ERROR: {e}')
