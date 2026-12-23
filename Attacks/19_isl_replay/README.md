# 19 — Replay a link frame

One sentence: a frame captured off the ISL channel and sent again, byte for
byte, is accepted and acted on again — the link never notices it is a repeat.

| | |
|---|---|
| **Segment** | inter-satellite |
| **Target** | FlatSat-ISL firmware v2.0.1 |
| **Transports** | RF (the attack lives on the radio link) |
| **Needs hardware** | yes — two FlatSats + an SDR (capture a frame, retransmit it) |
| **Needs the ground station** | no — PWNSAT-C3 only to watch the IDS |
| **Class** | SPARTA EX-0001 / CWE-294 (replay) |
| **Time to run** | a couple of minutes |

## The flaw

`isl.cpp`, receive path:

```c
// ATTACK 19 -- the counter is recorded for telemetry and then forgotten.
// Nothing compares it with the last one seen, so a frame captured off the
// air works again, unchanged, for as long as the boards are up.
isl_last_peer_counter = frame.counter;
```

The counter exists — it rides in every frame and shows up in telemetry — but
it is never checked against the last one. The code does the hard half (carry
a monotonic counter) and skips the easy half (reject a counter that does not
advance).

## Prerequisites

```sh
# Both boards on flatsat-isl-v2.0.1.uf2, ids assigned (NODE A / NODE B).
```

## Run it

```sh
# RF: retransmit the same frame; the second copy is the replay.
python3 19_isl_replay_rf.py --count 2
```

There is no USB variant: the firmware exposes no ISL-frame injector over USB
(its `SC INJECT` console command is for the CAN bus, not the radio link), and
a replay with an unchanged counter cannot be expressed through the legitimate
ISL_RELAY telecommand, which stamps its own counter. The attack is on the
radio; so is the script.

## Expected output

**Not yet** (needs hardware). Success is the *second* identical frame
producing the same effect as the first on the target board.

## How to confirm it worked

The command runs twice though it was authorised once. In PWNSAT-C3, the ISL
counter in the constellation view does not advance between the two frames,
and the IDS raises FS-IDS-0019 on the repeat.

## What the IDS sees

| | |
|---|---|
| **Rule** | `FS-IDS-0019` (`IslReplayRule`) |
| **Triggers on** | a repeat of `(apid, sequence)` on 0x20 events whose origin is ISL |
| **MITRE ATT&CK** | T0831 (manipulation of control) — `correlated` |
| **SPARTA** | EX-0001 — `correlated` |

## Mitigation

Keep a per-peer high-water counter and drop any frame whose counter does not
exceed it, inside an authenticated frame so the counter itself cannot be
rewritten (see attack 18). A nonce or timestamp window does the same job. The
lab keeps the flaw to show that a counter you do not check buys nothing.

## Status

| | |
|---|---|
| **Script** | written |
| **Confirmed on hardware** | not yet |
| **Walkthrough** | pending |

## References

- Firmware finding: `isl.cpp` ATTACK 19 comment.
- IDS rule: `ids/flatsat_ids/rules/isl_path.py` `IslReplayRule`.
