# 20 — A command over the link, with no ground gate

One sentence: a transmitter on the ISL channel fires a thruster on a
satellite that would have refused the same command from the ground, because
the link skips the check the uplink runs.

| | |
|---|---|
| **Segment** | inter-satellite |
| **Target** | FlatSat-ISL firmware v2.0.1 |
| **Transports** | RF (forged frame), USB (via the ISL_RELAY telecommand) |
| **Needs hardware** | yes — two FlatSats (SAT-A + SAT-B) for USB; an SDR + one board for RF |
| **Needs the ground station** | no — PWNSAT-C3 only to *watch* the IDS event |
| **Class** | SPARTA EX-0012 / CWE-306 (missing authentication) |
| **Time to run** | a couple of minutes |

## The flaw

`isl.cpp`, the receive path. A frame addressed to this board whose payload is
a telecommand goes straight to the handler:

```c
// A telecommand for this board, arriving over the link.
islReplyRouteSet(true, frame.src);
commandHandlerISL((uint8_t *)frame.payload, frame.payload_len);
```

`commandHandlerISL` reaches the same command handler the uplink uses, but
with `COMMAND_SOURCE_ISL`. The uplink path guards sensitive commands with
`groundStationCommandAllowed()` in `worker.cpp`; the ISL path never calls it.
A node is trusted because it is a node. There is no concept of a command the
link is *not* allowed to carry.

## Prerequisites

```sh
# Flash both boards with the single binary, then assign ids over the console:
#   NODE A   (on the first board)
#   NODE B   (on the second)
# binaries/flatsat-isl-v2.0.1.uf2
```

## Run it

```sh
# USB: drive SAT-A to relay the command to SAT-B via the ISL_RELAY telecommand
# (SAT-A must accept a plaintext TC -- secure link off, the lab default).
python3 20_isl_command_bypass_usb.py --port /dev/cu.usbmodemfsat-XXXX --dst 0x0B

# RF: a forged frame straight onto the link (SDR, 914 MHz, sync 0x24).
python3 20_isl_command_bypass_rf.py --dst 0x0B
```

The two reach the flaw from different sides. USB uses only firmware-supported
paths (the ISL_RELAY command A already honours, which does not inspect what it
relays); RF needs no cooperating board at all. Both land a command on SAT-B
that runs without a ground-station gate.

## Expected output

**Not yet** (needs hardware). On the target board's console the success line
is the handler running the command, e.g.
`[ISL] telecommand for me, executing` followed by the thruster line.

## How to confirm it worked

On the target board: the `SET_THRUSTER` effect (the console thruster line /
the actuator), reached without any ground-station session. In PWNSAT-C3: an
IDS event (APID 0x20) with `origin = ISL (0x02)` and the executed flag.

## What the IDS sees

| | |
|---|---|
| **Rule** | `FS-IDS-0020` (`IslCommandBypassRule`) |
| **Triggers on** | a 0x20 IDS event with `origin == ISL` and `flags & EXECUTED` on a sensitive command APID |
| **MITRE ATT&CK** | T0855 (unauthorized command message) — `correlated` |
| **SPARTA** | EX-0012 — `correlated` |

This is the clean case: the firmware's own event states the fact, so the
detection is precise, not a heuristic.

## Mitigation

The link needs the same authority check as the uplink: run
`groundStationCommandAllowed()` (or an ISL-specific allow-list) before
`commandHandlerISL`, and authenticate the frame so `src` cannot be forged
(see attack 18). A node proves it may issue a command; it is not trusted for
being a node. The lab keeps the flaw so the channel stays teachable.

## Status

| | |
|---|---|
| **Script** | written |
| **Confirmed on hardware** | not yet |
| **Walkthrough** | pending |

## References

- Firmware finding: `isl.cpp` receive path, `worker.cpp groundStationCommandAllowed()`.
- IDS rule: `ids/flatsat_ids/rules/isl_path.py` `IslCommandBypassRule`.
