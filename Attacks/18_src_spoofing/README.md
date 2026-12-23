# 18 — Be whoever you say you are

One sentence: any transmitter on the ISL channel can put another satellite's
id in the `src` field and be believed, because the link authenticates nothing.

| | |
|---|---|
| **Segment** | inter-satellite |
| **Target** | FlatSat-ISL firmware v2.0.1 |
| **Transports** | RF (a forged src cannot be sent over USB) |
| **Needs hardware** | yes — a target FlatSat + an SDR (or a third board) |
| **Needs the ground station** | no — PWNSAT-C3 only to watch the IDS |
| **Class** | SPARTA IA-0004 (spoofing) / CWE-290 (auth bypass by spoofing) |
| **Time to run** | a couple of minutes |

## The flaw

`isl.cpp`, receive path. `src` is read straight out of the frame and used as
identity — for the duplicate-id check, for the reply route, for everything:

```c
// ATTACK 18 -- src is whatever the frame says it is. Nothing signs the
// frame, so a transmitter on the channel is whichever node it claims.
```

The link has a sync word (0x24), which keeps *noise* out, but a sync word is
not a secret — it is a tuning parameter. Anything that knows it, which is
anything that read the firmware, can transmit a well-formed frame under any
`src`.

## Prerequisites

```sh
# One board on flatsat-isl-v2.0.1.uf2 as the target (e.g. NODE B),
# plus an SDR (or a third board) to transmit the spoofed frame.
```

## Run it

```sh
# Claim to be SAT-A, aim the frame at SAT-B.
python3 18_src_spoofing_rf.py --spoof-src 0x0A --dst 0x0B
```

## Expected output

**Not yet** (needs hardware + SDR). Success is the target accepting the frame
as the impersonated node and acting on its payload.

## How to confirm it worked

The target logs the frame as coming from the impersonated `src`. In
PWNSAT-C3, the IDS raises FS-IDS-0018 **if** the spoofer's signal sits far
enough from the real node's RSSI baseline — see the honest limit below.

## What the IDS sees

| | |
|---|---|
| **Rule** | `FS-IDS-0018` (`IslSourceSpoofRule`) — correlation, medium confidence |
| **Triggers on** | a 0x15 ISL event whose `src` has a baseline and whose RSSI is more than the margin away from it |
| **MITRE ATT&CK** | T0856 (spoof reporting message) — `correlated` |
| **SPARTA** | IA-0004 — `correlated` |

Honest limit: the spacecraft cannot authenticate `src`, so the IDS has no
proof of a spoof — only an RSSI that does not match the node's history. An
attacker who matches the real node's signal strength defeats this rule. It is
a flag to investigate, not a verdict.

## Mitigation

Authenticate every ISL frame — a MAC over the header and payload with a
per-node key — so `src` cannot be claimed without the key. A sync word is
not authentication. The lab keeps the flaw to make exactly that point.

## Status

| | |
|---|---|
| **Script** | written |
| **Confirmed on hardware** | not yet |
| **Walkthrough** | pending |

## References

- Firmware finding: `isl.cpp` receive path, ATTACK 18 comment.
- IDS rule: `ids/flatsat_ids/rules/isl_path.py` `IslSourceSpoofRule`.
