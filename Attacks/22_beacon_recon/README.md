# 22 — Map the fleet by listening

One sentence: the keep-alive beacon announces each satellite's id, uptime and
chip id in the clear, so anyone within range can draw the constellation
without ever transmitting.

| | |
|---|---|
| **Segment** | inter-satellite |
| **Target** | FlatSat-ISL firmware v2.0.1 |
| **Transports** | RF, receive only (the attacker listens; nothing is sent) |
| **Needs hardware** | yes — any FlatSat beaconing + an SDR to listen |
| **Needs the ground station** | no |
| **Class** | SPARTA REC-0001 (reconnaissance) / CWE-319 (cleartext transmission) |
| **Time to run** | as long as you care to listen |

## The flaw

`isl.cpp`, `islSendBeacon`. Every slot the board broadcasts a beacon whose
payload is its uptime and chip id, under its node id, with no encryption:

```c
// ATTACK 22 -- the beacon is a recon gift: node id, uptime and the low word
// of the unique chip id, broadcast in the clear every few seconds.
```

Nothing here is wrong as code — a keep-alive is how nodes find each other.
The flaw is that it is legible to anyone, and that the information it leaks
(who exists, how many, how long up, which hardware) is exactly what an
attacker needs before attacks 18–23.

## Prerequisites

```sh
# At least one board on flatsat-isl-v2.0.1.uf2, beaconing (its default).
# An SDR tuned to 914 MHz, sync 0x24, in receive only.
```

## Run it

```sh
python3 22_beacon_recon_rf.py
```

## Expected output

**Not yet** (needs an SDR receiver). Success is a growing list of nodes with
their uptime and chip id, built entirely from traffic the fleet volunteers.

## How to confirm it worked

You have the constellation — ids, count, uptimes, chip ids — and the fleet
has no way to know you were there. That absence is the finding.

## What the IDS sees

**Nothing, by construction.** This is the one attack the spacecraft cannot
detect, and the honest entry here says so rather than inventing a rule:

| | |
|---|---|
| **Rule** | none — a passive listener produces no traffic, and the firmware emits no telemetry event for a beacon (isl.cpp returns before the event path). There is nothing for an IDS to see. |
| **Finding type** | posture / exposure, not intrusion detection |
| **MITRE ATT&CK** | T0842 (eavesdropping) — `correlated` |
| **SPARTA** | REC-0001 — `correlated` |

Treating this as a detectable event would be dishonest. It is a design
exposure, surfaced once in the IDS's posture notes, not a traffic alert.

## Mitigation

The detection answer is wrong here — you cannot detect a listener. The fix is
to stop leaking: encrypt the beacon, or at least drop the chip id and
randomise the schedule so uptime and fleet size are not free. The lab keeps
the beacon in the clear so the constellation view has something to draw and
so this exposure is visible to teach.

## Status

| | |
|---|---|
| **Script** | written |
| **Confirmed on hardware** | not yet |
| **Walkthrough** | pending |

## References

- Firmware finding: `isl.cpp` `islSendBeacon`, ATTACK 22 comment.
- Why there is no rule: `ids/flatsat_ids/rules/isl_path.py` module docstring.
