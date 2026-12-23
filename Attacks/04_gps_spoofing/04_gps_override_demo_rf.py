#!/usr/bin/env python3
# -*- coding: utf-8 -*-
#
# 04_gps_override_demo_rf.py -- one-shot GPS "spoof" via the DEMO-ONLY debug
# hook (SPP_APID_TC_GPS_OVERRIDE, 0x14) added to the firmware variant in
# firmware/gps-debug-demo/, sent over the same HackRF uplink every other
# attack in this dossier uses. Defaults to Area 51 (37.2431N, -115.7930W).
#
# THIS IS NOT THE REAL RF GPS SPOOFING ATTACK. Real RF spoofing against the
# FlatSat's u-blox NEO-6M was attempted extensively and confirmed blocked by
# a hardware limitation: this HackRF has no active TCXO reference
# (`hackrf_debug --si5351c -n 0 -r` returns `[0] -> 0x51`), and GPS L1 needs
# frequency precision a stock HackRF can't provide. See steps.txt.
#
# This instead shows what a SUCCESSFUL spoof looks like on the PWNSAT-C3
# dashboard, using a debug command in a separate firmware build
# (firmware/gps-debug-demo/, the real firmware untouched). Requires that
# build flashed; it does NOT work against the real firmware. It proves "GPS
# telemetry is trusted with no plausibility check," not "the GPS radio link
# was spoofed" (that's the real attack, still blocked by the missing TCXO).
#
# Payload (13 bytes, matches commandGpsOverrideHandler() in worker.cpp):
#   lat_e7 (int32 LE), lon_e7 (int32 LE), alt_cm (int32 LE), satellites (u8)

import argparse
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "lib"))

from pwnsat_packets import build_tc, encrypt_payload  # noqa: E402

from require_gnuradio import check as _check_gnuradio  # noqa: E402
_check_gnuradio()

from pwnsat_lora_tx import UPLINK_FREQ_HZ, transmit_packet  # noqa: E402

GPS_OVERRIDE_APID = 0x14

# Area 51 (Groom Lake) -- same target as 04_gps_spoofing.py.
DEFAULT_LAT = 37.2431
DEFAULT_LON = -115.7930
DEFAULT_ALT_M = 1360.0
DEFAULT_SATS = 10


def build_gps_override_payload(lat: float, lon: float, alt_m: float, sats: int) -> bytes:
    lat_e7 = int(round(lat * 1e7))
    lon_e7 = int(round(lon * 1e7))
    alt_cm = int(round(alt_m * 100))
    return (
        lat_e7.to_bytes(4, "little", signed=True)
        + lon_e7.to_bytes(4, "little", signed=True)
        + alt_cm.to_bytes(4, "little", signed=True)
        + bytes([sats & 0xFF])
    )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lat", type=float, default=DEFAULT_LAT,
                        help=f"fake latitude, decimal degrees (default {DEFAULT_LAT}, Area 51)")
    parser.add_argument("--lon", type=float, default=DEFAULT_LON,
                        help=f"fake longitude, decimal degrees (default {DEFAULT_LON})")
    parser.add_argument("--alt", type=float, default=DEFAULT_ALT_M,
                        help=f"fake altitude, meters (default {DEFAULT_ALT_M})")
    parser.add_argument("--sats", type=int, default=DEFAULT_SATS,
                        help=f"fake satellite count to report (default {DEFAULT_SATS})")
    parser.add_argument("--seq", type=int, default=1, help="starting SPP sequence count")
    parser.add_argument("--apid", type=lambda x: int(x, 0), default=GPS_OVERRIDE_APID,
                        help="TC APID (default 0x14 as shipped; use 0x16 on the "
                             "FlatSat-ISL firmware, where 0x14 is ISL_RELAY)")
    parser.add_argument("--encrypt", choices=["on", "off"], default="on",
                        help="encrypt the payload to match the secure link (default on)")
    parser.add_argument("--tx-gain", type=int, default=20, help="HackRF TX (VGA) gain, dB")
    parser.add_argument("--frequency", type=int, default=UPLINK_FREQ_HZ,
                        help=f"uplink frequency, Hz (default {UPLINK_FREQ_HZ})")
    parser.add_argument("--quiet", action="store_true",
                        help="hide hackrf_transfer's own output")
    args = parser.parse_args()

    print("=" * 66)
    print("PWNSAT GPS override DEMO -- debug hook, NOT the real RF GPS spoof")
    print("(see this script's own header and steps.txt for the distinction)")
    print(f"Target: lat={args.lat} lon={args.lon} alt={args.alt}m sats={args.sats}")
    print("=" * 66)

    payload = build_gps_override_payload(args.lat, args.lon, args.alt, args.sats)
    body = encrypt_payload(payload) if args.encrypt == "on" else payload
    raw_spp = build_tc(args.apid, body, args.seq)

    print(f"[*] TC APID 0x{args.apid:03X} (GPS_OVERRIDE), seq={args.seq}, "
          f"encrypt={args.encrypt}, payload={payload.hex()}")
    t0 = time.time()
    transmit_packet(raw_spp, frequency=args.frequency, device_args="hackrf",
                    tx_gain=args.tx_gain, verbose=not args.quiet)
    print(f"[+] Sent in {time.time()-t0:.3f}s. Check PWNSAT-C3's GPS/NAV panel and "
          f"map -- the position should jump to the target immediately (no wait for "
          f"reacquisition, unlike the real RF attack).")
    print("    Requires firmware/gps-debug-demo/firmware-debug-gps.uf2 flashed -- this ")
    print("    command does not exist in the real New-firmware/ build.")


if __name__ == "__main__":
    main()
