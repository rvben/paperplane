#!/usr/bin/env python3
"""Log NOTE4 telemetry over Bluetooth, independently of USB. Ctrl-C stops."""
import argparse
import asyncio
from datetime import datetime, timezone
import json
from pathlib import Path
import struct


ROOT = Path(__file__).resolve().parents[1]
CHAR = '0000fff2-0000-1000-8000-00805f9b34fb'


def decode(raw):
    if len(raw) != 10:
        raise ValueError('Unexpected NOTE4 telemetry length')
    version, page, volume, flags, mv, uptime = struct.unpack('<BBBBHI', raw)
    if version != 1 or page > 7 or volume > 100:
        raise ValueError('Unsupported NOTE4 telemetry')
    return dict(page=page, volume=volume, battery_mv=mv,
                battery_valid=bool(flags & 1), charging=bool(flags & 2),
                uptime_seconds=uptime)


async def monitor(args):
    from bleak import BleakClient
    address = args.address
    log = ROOT / 'runtime/note4/battery-monitor.jsonl'
    log.parent.mkdir(parents=True, exist_ok=True)

    def emit(row):
        row['observed_at'] = datetime.now(timezone.utc).isoformat()
        line = json.dumps(row)
        print(line, flush=True)
        with log.open('a') as out:
            out.write(line + '\n')

    count = 0
    while True:
        try:
            async with BleakClient(address, timeout=15) as client:
                while client.is_connected:
                    row = decode(await client.read_gatt_char(CHAR))
                    emit(dict(event='reading', transport='BLE', **row))
                    count += 1
                    if args.samples and count >= args.samples:
                        return
                    await asyncio.sleep(args.interval)
        except Exception as exc:
            emit(dict(event='unavailable', reason=str(exc)))
        if args.samples:
            raise SystemExit('Bluetooth check interrupted; see monitor log')
        await asyncio.sleep(10)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--address', required=True, help='Previously identified NOTE4 Bluetooth address')
    parser.add_argument('--interval', type=int, default=10)
    parser.add_argument('--samples', type=int, default=0, help='0 logs until Ctrl-C')
    args = parser.parse_args()
    if args.interval < 1 or args.samples < 0:
        parser.error('Interval must be positive and samples nonnegative')
    try:
        asyncio.run(monitor(args))
    except KeyboardInterrupt:
        pass
