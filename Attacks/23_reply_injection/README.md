# 23 — Write the ground's telemetry from the link

One sentence: a frame wearing the reply flag is copied to the ground as
telemetry with the satellite's authority, so a transmitter on the link can
put whatever it likes into the operator's screen.

| | |
|---|---|
| **Segment** | inter-satellite → ground |
| **Target** | FlatSat-ISL firmware v2.0.1 |
| **Transports** | RF (the reply flag cannot be set over USB) |
| **Needs hardware** | yes — a forwarding FlatSat (with a ground downlink) + an SDR |
| **Needs the ground station** | yes — PWNSAT-C3, to see the injected telemetry arrive |
| **Class** | SPARTA EX-0013 (manipulate telemetry) / CWE-345 (insufficient verification) |
| **Time to run** | a couple of minutes |

## The flaw

`isl.cpp`, the reply branch:

```c
if (frame.flags & ISL_FLAG_REPLY) {
  // ATTACK 23 -- anything wearing the reply flag is passed to the ground
  // as telemetry. This board does not check that the frame came from the
  // satellite it relayed a command to, that a command was ever relayed,
  // or that the payload is telemetry at all: it copies the bytes into the
  // downlink.
  islTelemetryForwardToGround(frame.payload, frame.payload_len);
```

A reply should answer a request this board sent. The code never records that
it sent one, never matches the answer to it, and never authenticates the
sender. The flag alone is the ticket.

## Prerequisites

```sh
# A board on flatsat-isl-v2.0.1.uf2 with a ground downlink (the forwarder),
# plus an SDR to transmit the reply-flagged frame. PWNSAT-C3 running to watch
# the downlink.
```

## Run it

```sh
python3 23_reply_injection_rf.py --via 0x0A --src 0x0B
```

## Expected output

**Not yet** (needs hardware + SDR). Success is the fabricated telemetry
appearing on the ground downlink as if the spacecraft sent it.

## How to confirm it worked

The fabricated packet shows up in PWNSAT-C3's telemetry, attributed to the
forwarding satellite. The IDS raises FS-IDS-0023.

## What the IDS sees

| | |
|---|---|
| **Rule** | `FS-IDS-0023` (`IslReplyInjectionRule`) |
| **Triggers on** | a 0x15 ISL event bearing the reply flag whose `src` is not a node this board sent a command to |
| **MITRE ATT&CK** | T0832 (manipulation of view) — `correlated` |
| **SPARTA** | EX-0013 — `correlated` |

This rule only exists because firmware v2.0.1 added a flags byte to the 0x15
event. Before it, a reply-flagged frame was identical to normal inbound
traffic on the IDS's channel, and the attack was undetectable from telemetry.
It is still correlation: a stranger spoofing a `src` we *did* command would
pass (see attack 18).

## Mitigation

A reply is legitimate only if it answers a request this board sent, from the
node it sent it to, within a window, under the link authentication attack 18
asks for. Match on all four or drop the frame. The lab keeps the flaw to show
that a one-bit "this is a reply" claim is not verification.

## Status

| | |
|---|---|
| **Script** | written |
| **Confirmed on hardware** | not yet |
| **Walkthrough** | pending |

## References

- Firmware finding: `isl.cpp` reply branch, ATTACK 23 comment.
- Firmware change that made detection possible: ISL_EVENT flags byte, v2.0.1.
- IDS rule: `ids/flatsat_ids/rules/isl_path.py` `IslReplyInjectionRule`.
