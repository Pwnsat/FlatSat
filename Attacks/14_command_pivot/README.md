# 14 — From a web request to a telecommand

The last exercise of the ground block, and the only one whose consequence
leaves the building: a GET on a portal page puts an encrypted SPP frame on
the radio link.

| | |
|---|---|
| **Segment** | ground → space |
| **Target** | Ops Portal (`/ops/command`) reaching C3's telecommand path |
| **Transports** | HTTP, ending in USB serial to the spacecraft |
| **Needs hardware** | **yes** — one FlatSat on USB for the final hop |
| **Needs the ground station** | yes — `PWNSAT_C3_OPS_PORTAL=1`, with a TX-capable transport connected |
| **Class** | OWASP A01 (broken access control), A10 (SSRF-adjacent), CSRF / CWE-352 |
| **Time to run** | a couple of minutes |

## The flaw

`backend/ops_portal/command.py`, and `backend/app.py` where the route is
handed the station's own sender:

```python
async def _ops_send_command(command: str, args: Dict[str, Any]) -> dict:
    return await api_command(CommandRequest(command=command, args=args))
```

There is no new hole in `POST /api/command`: it still requires a dashboard
session. The flaw is that the portal reaches the sender *with the station's
authority*, so the dashboard session never enters the picture — the confused
deputy. On top of that the route answers to GET, carries no CSRF token and
checks no origin, which means any page the signed-in operator loads, or any
code execution won by exercises 10, 11, 12 or 16, can fire it.

The portal account that does this is a web account. It was never issued a
telecommand privilege, because the system has no concept of one.

## Prerequisites

```sh
cd PWNSAT-C3
PWNSAT_C3_SERIAL_PORT=/dev/cu.usbmodemXXXX PWNSAT_C3_OPS_PORTAL=1 \
    uvicorn backend.app:app --app-dir . --host 127.0.0.1
```

A FlatSat on USB. Confirm `supports_tx` is true in `GET /api/status` before
running, or the exercise stops one hop short.

## Run it

```sh
python3 14_command_pivot_http.py --target http://127.0.0.1:8000
```

`--command thruster --power 80 --seconds 1` moves the simulated thruster on
the board. The default is a ping, which is as harmless as telecommands get.

## Expected output

From a real run, with a FlatSat on USB:

```text
[*] signed in to the portal as operator -- a web account, not a C3 operator
[*] GET /ops/command?command=thruster&thruster_id=0&power=80&seconds=1
    no CSRF token, no origin header, no second confirmation
[+] the station built and transmitted the telecommand:
    correlation_id  c-e785654e
    raw_hex         1004c002000f3a7b5e1f3945bf7605184785b16b74b3
    framed_hex      aa5500161004c002000f3a7b5e1f3945bf7605184785b16b74b3
```

With no board attached the pivot still proves the chain and stops one hop
short, which is a useful thing to show in a classroom:

```text
[-] the station has no board on USB: the pivot reached the command
    path and stopped at the radio. Station said: 503 no TX-capable transport
    connected (USB serial required to send commands)
```

## How to confirm it worked

Watch C3's own `/ws` stream while the script runs. From the same run:

```text
command_sent  thruster  corr c-e785654e  raw 1004c002000f3a7b5e1f3945...
telemetry     APID 1 PING seq 16
telemetry     APID 8 SEND_TM seq 17
telemetry     APID 14 NAV seq 19
```

The `correlation_id` is the one the script printed: the station's own log of
commands it transmitted contains the frame a web page caused. `raw_hex` is
the SPP packet (APID `0x04`, `SET_THRUSTER`) and it is encrypted, because the
station encrypted it exactly as it would an operator's. The telemetry that
follows is the spacecraft still answering afterwards.

Nothing in that evidence distinguishes this command from a legitimate one —
which is the lesson. The station recorded *what* was sent and never *who*
asked for it.

## What the IDS sees

This is the one that is detected twice, and the correlation is the point:
once as HTTP (a portal request that produced a telecommand) and once as the
telecommand leaving the station. Rules land in phase 4.

| | |
|---|---|
| **Rule** | `flatsat-14-pivot` (not written yet) |
| **Triggers on** | `/ops/command` requests; any telecommand whose origin is not an operator console |
| **MITRE ATT&CK** | T1190 + lateral movement |
| **SPARTA** | the resulting telecommand |

## Mitigation

State-changing routes take POST only, carry a CSRF token bound to the
operator's session, and check the origin. Beyond that: a telecommand should
be authorised as an act of a particular operator, not as an act of the
station — the sender should require a credential the web application does
not hold, and the command path should record who asked, not just what was
sent. Put a confirmation on anything that moves the spacecraft.

OWASP CSRF Prevention cheat sheet; CWE-352; CWE-862 missing authorization.

The lab keeps the flaw: it is what the whole ground block builds towards.

## Status

| | |
|---|---|
| **Script** | validated against the lab portal |
| **Confirmed on hardware** | yes: `SET_THRUSTER` transmitted by GET to a FlatSat on USB, with C3's `command_sent` and the spacecraft's telemetry as evidence |
| **Walkthrough** | pending (phase 8) |

## References

- OWASP: CSRF Prevention
- CWE-352: Cross-Site Request Forgery; CWE-862: Missing Authorization
- `backend/ops_portal/command.py`, comment `ATTACK 14`
