#!/usr/bin/env python3
"""Attack 22: map the constellation by listening to its beacons. Passive.

The beacon goes out every few seconds in the clear, carrying the node id,
uptime and chip id (isl.cpp islSendBeacon). A receiver that never transmits
can draw the whole fleet from it. This script only listens -- that is the
point: there is nothing for the spacecraft to detect, because the attacker
leaves no trace. Radio receive is lab-specific (_isl_rf.receive).
"""
from __future__ import annotations

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from _isl_lib import ISL_FLAG_BEACON, ISL_HEADER_LEN  # noqa: E402
import _isl_rf  # noqa: E402


def parse_beacon(frame: bytes):
    """Pull what a beacon leaks: src id, uptime, chip id. None if not a beacon.

    The payload sits after the 8-byte header and the hop list (hop_count at
    byte 6), exactly as the firmware's islParseFrame skips them.
    """
    if len(frame) < ISL_HEADER_LEN:
        return None
    flags = frame[0] & 0x0F
    if not (flags & ISL_FLAG_BEACON):
        return None
    src = frame[1]
    hop_count = frame[6]
    payload = frame[ISL_HEADER_LEN + hop_count:]
    if len(payload) < 8:
        return None
    (uptime,) = struct.unpack_from(">I", payload, 0)
    (chip_lo,) = struct.unpack_from(">I", payload, 4)
    return {"node": src, "uptime_s": uptime, "chip_id": f"0x{chip_lo:08X}"}


def main() -> int:
    print("[*] listening for ISL beacons (passive -- transmitting nothing)")
    seen: dict[int, dict] = {}
    for frame in _isl_rf.receive():
        b = parse_beacon(frame)
        if b is None:
            continue
        seen[b["node"]] = b
        print(f"[+] SAT-{chr(ord('A') + b['node'] - 0x0A)}  "
              f"uptime {b['uptime_s']}s  chip {b['chip_id']}")
        print(f"    constellation so far: {sorted(seen)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
