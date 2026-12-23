"""Shared frame builders for the ISL attack scripts (18-23).

The byte layout is the firmware's, verified against
firmware-isl/Firmware-ISL/isl.cpp (islBuildFrame) and spp.h. One source so a
format change is a one-line fix, not six.

These scripts exercise your own FlatSat boards flashed with
flatsat-isl-v2.0.0.uf2. They build the frames an attacker would; nothing here
talks to a network service.
"""
from __future__ import annotations

import struct

ISL_FLAG_RELAYED = 0x01
ISL_FLAG_REPLY = 0x02
ISL_FLAG_BEACON = 0x04
ISL_NODE_SAT_A = 0x0A
ISL_NODE_SAT_B = 0x0B
ISL_NODE_BROADCAST = 0xFF
APID_TC_PING = 0x01
APID_TC_SET_THRUSTER = 0x04
APID_TC_ISL_RELAY = 0x14  # GS -> A -> B: relay an inner SPP over the ISL
ISL_HEADER_LEN = 8

# USB telecommand framing the board's obcUSBRecv() expects:
# [0xAA, 0x55, len_hi, len_lo] + SPP. (usbCDC.cpp FRAME_HEADER_1/2, HEADER_SIZE)
USB_FRAME_HEADER = bytes([0xAA, 0x55])


def build_spp_tc(apid: int, payload: bytes, seq: int = 1) -> bytes:
    """A CCSDS Space Packet telecommand: 6-byte primary header + payload."""
    identification = (0 << 11) | (apid & 0x07FF)          # TC, no sec header
    seq_field = (0b11 << 14) | (seq & 0x3FFF)             # unsegmented
    length_field = max(len(payload) - 1, 0)
    header = struct.pack(">HHH", identification, seq_field, length_field)
    return header + payload


def build_isl_frame(src: int, dst: int, ttl: int, counter: int, flags: int,
                    hops: list[int], spp: bytes) -> bytes:
    """The full ISL frame: 8-byte header + hop list + the carried SPP."""
    version_flags = (1 << 4) | (flags & 0x0F)
    header = bytes([version_flags, src, dst, ttl]) + struct.pack(">H", counter)
    header += bytes([len(hops), 0x00])                    # hop_count, reserved
    return header + bytes(hops) + spp


def build_usb_tc_frame(spp: bytes) -> bytes:
    """Wrap an SPP telecommand in the board's USB framing (obcUSBRecv)."""
    return USB_FRAME_HEADER + struct.pack(">H", len(spp)) + spp


def build_isl_relay_tc(dst: int, inner_spp: bytes) -> bytes:
    """An ISL_RELAY telecommand (apid 0x14): one dst node id followed by a
    complete SPP packet the board will wrap in an ISL frame and transmit. This
    is the real, firmware-supported USB path to put a command on the link --
    the board does not look inside it (worker.cpp, ATTACK 20)."""
    return build_spp_tc(APID_TC_ISL_RELAY, bytes([dst]) + inner_spp)


def open_serial(port: str, baud: int = 115200):
    """Open the board's CDC, or exit with a clear message if it is not there."""
    try:
        import serial  # type: ignore
    except ImportError as exc:
        raise SystemExit("pyserial required: pip install pyserial") from exc
    try:
        return serial.Serial(port, baud, timeout=2)
    except Exception as exc:  # noqa: BLE001 - surface the real reason
        raise SystemExit(f"cannot open {port}: {exc} -- is a board attached?")
