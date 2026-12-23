"""Shared RF transmit point for the ISL attack scripts (18-23).

Every _rf.py variant builds the same frame bytes as its _usb.py sibling (via
_isl_lib) and hands them here. The one lab-specific thing -- how your SDR puts
those bytes on the air -- lives in one place, not six.

The ISL radio parameters are the firmware's: 914.0 MHz, LoRa, sync word 0x24
(see ruplink.cpp / isl.cpp on the boards). Fill in transmit() with the lab's
attack SDR -- a HackRF or PlutoSDR (the RTL-SDR is the ground-downlink RX and
cannot transmit) -- via a GNU Radio LoRa flowgraph.
"""
from __future__ import annotations

import os
import sys

ISL_FREQ_HZ = 914_000_000
ISL_SYNC_WORD = 0x24

# The firmware's ISL LoRa PHY (risl.cpp / risl.h on the boards): 914 MHz,
# BW 250 kHz, SF7, CR 4/5 (RadioLib setCodingRate(5) == gr-lora_sdr cr=1),
# explicit header, PHY CRC ON (radioIsl.setCRC(2)). These MUST match or the
# board's radioIsl rejects the frame. NOTE: the ground uplink (918 MHz) is
# CRC-off; the ISL link is CRC-on -- the one parameter that differs.
ISL_BW_HZ = 250_000
ISL_SF = 7
ISL_CR = 1          # gr-lora_sdr cr=1 == 4/5 == RadioLib setCodingRate(5)
ISL_HAS_CRC = True  # radioIsl.setCRC(2)
ISL_IMPL_HEADER = False  # radioIsl.explicitHeader()

# The LoRa HackRF transmitter lives in lib/ with the space attacks; reuse it
# rather than duplicating the gr-lora_sdr flowgraph.
_LORA_TX_LIB = os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib")


def transmit(frame: bytes, *, freq_hz: int = ISL_FREQ_HZ,
             sync_word: int = ISL_SYNC_WORD, repeats: int = 1,
             tx_gain: int = 47, verbose: bool = False) -> None:
    """Put `frame` on the 914 MHz ISL channel `repeats` times via the HackRF.

    Wired to the same gr-lora_sdr + hackrf_transfer path the space attacks use
    (pwnsat_lora_tx.PwnsatLoraTX), configured for the ISL PHY. `frame` is the
    complete ISL LoRa payload the _rf.py script built -- put on air verbatim.
    Must run under a Python with gnuradio.lora_sdr importable (the rfvenv).
    """
    if _LORA_TX_LIB not in sys.path:
        sys.path.insert(0, _LORA_TX_LIB)
    from require_gnuradio import check as _check_gnuradio  # noqa: E402
    _check_gnuradio()
    from pwnsat_lora_tx import PwnsatLoraTX  # noqa: E402

    tx = PwnsatLoraTX(
        device_args="hackrf", frequency=freq_hz,
        bandwidth=ISL_BW_HZ, spreading_factor=ISL_SF, coding_rate=ISL_CR,
        sync_word=[sync_word], has_crc=ISL_HAS_CRC, impl_header=ISL_IMPL_HEADER,
        tx_gain=tx_gain,
    )
    for _ in range(max(1, repeats)):
        tx.transmit(frame, verbose=verbose)


def receive(*, freq_hz: int = ISL_FREQ_HZ, sync_word: int = ISL_SYNC_WORD,
            window_s: float = 6.0, rf_gain: int = 45):
    """Yield raw ISL frames heard on the channel. Passive: transmits nothing.

    Wired to gr-lora_sdr's capture+decode (pwnsat_lora_rx_capture), tuned to the
    ISL PHY (914 MHz, SF7, BW250, CR4/5, explicit header, CRC on, sync 0x24).
    Captures in short windows and yields every ISL frame decoded in each -- the
    firmware beacons every few seconds, so a handful of windows maps the fleet.
    Receive only: the SDR never keys up, which is the whole point of attack 22.
    """
    if _LORA_TX_LIB not in sys.path:
        sys.path.insert(0, _LORA_TX_LIB)
    from require_gnuradio import check as _check_gnuradio  # noqa: E402
    _check_gnuradio()
    from pwnsat_lora_rx_capture import listen_for_response  # noqa: E402

    while True:
        frames = listen_for_response(
            frequency=freq_hz, duration_s=window_s, rf_gain=rf_gain,
            bandwidth=ISL_BW_HZ, spreading_factor=ISL_SF, coding_rate=ISL_CR,
            has_crc=ISL_HAS_CRC, impl_header=ISL_IMPL_HEADER,
            sync_word=[sync_word], verbose=False,
        )
        for fr in frames:
            yield bytes(fr)
