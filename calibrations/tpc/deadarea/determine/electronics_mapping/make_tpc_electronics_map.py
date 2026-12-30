#!/usr/bin/env python3
"""Generate the POMS TPC electronics lookup, independent of ROOT/CDB/geometry."""
import csv
from pathlib import Path

FEE_TRANSFORM = (10, 11, 0, 2, 1, 25, 23, 24, 22, 21, 20, 6, 7,
                 3, 13, 12, 5, 4, 9, 8, 14, 16, 15, 17, 19, 18)
MC_SECTORS = (5, 4, 3, 2, 1, 0, 11, 10, 9, 8, 7, 6)


def main():
    assert sorted(FEE_TRANSFORM) == list(range(26))
    inverse_fee = [None] * 26
    for fee, fee_m in enumerate(FEE_TRANSFORM):
        inverse_fee[fee_m] = fee
    assert all(FEE_TRANSFORM[inverse_fee[m]] == m for m in range(26))

    output = Path(__file__).resolve().parents[2] / 'tpc_electronics_map.csv'
    fields = ('ebdc', 'poms_server_0', 'poms_server_1', 'root_bin', 'poms_x',
              'fee', 'fee_m', 'fee_channel', 'sampa', 'sampa_channel',
              'group8', 'channel_in_group8', 'side', 'sector')
    n = 0
    with output.open('w', newline='') as fp:
        writer = csv.writer(fp, lineterminator='\n')
        writer.writerow(fields)
        for ebdc in range(24):
            side = 1 if ebdc < 12 else 0
            sector = MC_SECTORS[ebdc % 12]
            for x in range(26 * 256):
                fee_m, channel = divmod(x, 256)
                fee = inverse_fee[fee_m]
                sampa, sampa_channel = divmod(channel, 32)
                group8, channel_in_group8 = divmod(sampa_channel, 8)
                root_bin = x + 1
                assert x == FEE_TRANSFORM[fee] * 256 + channel
                assert channel == sampa * 32 + sampa_channel
                assert sampa_channel == group8 * 8 + channel_in_group8
                writer.writerow((ebdc, ebdc, ebdc + 24, root_bin, x,
                                 fee, fee_m, channel, sampa, sampa_channel,
                                 group8, channel_in_group8, side, sector))
                n += 1
    assert n == 24 * 26 * 256
    print(f'Wrote {n:,} records to {output}')
    print('Validated FEE permutation, histogram bin, SAMPA and group8 conversions.')
    print('POMS servers ebdc and ebdc+24 share the same electronics map.')


if __name__ == '__main__':
    main()
