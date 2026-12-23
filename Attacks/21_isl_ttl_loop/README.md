# 21 — A frame that will not die

One sentence: a frame addressed to a satellite that is not there circulates
between the boards that are, because nobody decrements or checks its TTL.

| | |
|---|---|
| **Segment** | inter-satellite |
| **Target** | FlatSat-ISL firmware v2.0.1 |
| **Transports** | RF (the attack lives on the radio link) |
| **Needs hardware** | yes — **two** FlatSats (the loop needs two relays) + an SDR |
| **Needs the ground station** | no — PWNSAT-C3 only to watch the IDS |
| **Class** | SPARTA EX-0014 (denial) / CWE-834 (excessive iteration) |
| **Time to run** | a couple of minutes |

## The flaw

`isl.cpp`, `islRelay`. A frame not for this board is relayed, and the TTL
field rides along untouched:

```c
// ATTACK 21 -- the ttl is carried but never decremented or checked, so a
// frame for a node that is not on the link is relayed for ever.
```

The header has a TTL. The relay path reads it, copies it, and never spends
it. With two boards and a destination that is not on the link, each board
relays the other's relay: a loop bounded only by the radio, not by the
protocol.

## Prerequisites

```sh
# Two boards on flatsat-isl-v2.0.1.uf2, ids assigned (NODE A / NODE B).
# Address the frame to a third id (0x0C) that no board holds.
```

## Run it

```sh
# RF: inject a frame for an absent node with a high TTL.
python3 21_isl_ttl_loop_rf.py --dst 0x0C --ttl 15
```

There is no USB variant: an arbitrary TTL cannot be set through the
legitimate ISL_RELAY telecommand (the board stamps its own default TTL), and
the firmware has no ISL-frame injector over USB. The attack is on the radio.

## Expected output

**Not yet** (needs two boards). Success is both boards logging relay lines
for the same counter, over and over.

## How to confirm it worked

The two boards trade `[ISL] not for me, relaying` for one counter without
end; the relay counters climb. In PWNSAT-C3 the IDS raises FS-IDS-0021 and
the hop list for that counter keeps growing.

## What the IDS sees

| | |
|---|---|
| **Rule** | `FS-IDS-0021` (`IslRelayStormRule`) |
| **Triggers on** | more than `ISL_RELAY_STORM_THRESHOLD` RELAY events (0x15) for one counter |
| **MITRE ATT&CK** | T0814 (denial of service) — `correlated` |
| **SPARTA** | EX-0014 — `correlated` |

## Mitigation

Decrement the TTL on every relay and drop the frame at zero; refuse to relay
a frame whose hop list already contains this node. Both are one line each in
`islRelay`. The lab keeps the flaw to show a header field that is carried but
never enforced is the same as no field at all.

## Status

| | |
|---|---|
| **Script** | written |
| **Confirmed on hardware** | not yet |
| **Walkthrough** | pending |

## References

- Firmware finding: `isl.cpp` `islRelay`, ATTACK 21 comment.
- IDS rule: `ids/flatsat_ids/rules/isl_path.py` `IslRelayStormRule`.
