# 09 — Telemetry log traversal

The log viewer hands back any file the ground station can read, not just the
pass logs it was built for.

| | |
|---|---|
| **Segment** | ground |
| **Target** | Ops Portal inside PWNSAT-C3 (`/ops/logs`) |
| **Transports** | HTTP |
| **Needs hardware** | no |
| **Needs the ground station** | yes — started with `PWNSAT_C3_OPS_PORTAL=1` |
| **Class** | OWASP A01 (broken access control, path traversal) / CWE-22 |
| **Time to run** | under a minute |

## The flaw

`backend/ops_portal/station.py`, in `logs()`:

```python
target = os.path.join(str(LOGS_DIR), requested)
raw = open(target, "r", encoding="utf-8", errors="replace").read()
```

The name from the query string is joined onto the log directory and opened.
Nothing normalises the result and nothing checks that it is still inside
`LOGS_DIR`, so `../` climbs out of it — and an absolute path skips it
entirely, because `os.path.join` discards everything before an absolute
second argument.

What the page gets right is what makes the flaw reachable: it does list the
real logs, it does require a portal session, and it renders the file safely
once it has it. Only the path is unchecked, which is usually how this looks
in the wild.

## Prerequisites

```sh
cd PWNSAT-C3
PWNSAT_C3_OPS_PORTAL=1 uvicorn backend.app:app --app-dir . --host 127.0.0.1
```

A portal account. The shift account `operator` / `pwnsat` is the one
exercise 08 hands you.

## Run it

```sh
python3 09_log_traversal_http.py --target http://127.0.0.1:8000 --path /etc/hosts
```

`--path` takes an absolute path or a relative one with `../`; both work, for
different reasons.

## Expected output

From a real run:

```text
[*] signed in to the portal as operator
[*] gateway.log through the viewer: 239 bytes (the intended use)
[+] /etc/hosts came back through the log viewer: 213 bytes
--- first lines ---
    ##
    # Host Database
    #
    # localhost is used to configure the loopback interface
```

## How to confirm it worked

Compare against the file itself: `wc -c /etc/hosts` matches the byte count
the script reports. On the station side, the request shows up in the uvicorn
log as a plain `GET /ops/logs` — nothing in the application notices that it
served a file from outside its data directory, which is the point.

## What the IDS sees

Pending: the rules land in phase 4 of the plan. Until then this attack is
undetected by the lab's own tooling, which is worth saying out loud rather
than leaving the section empty.

| | |
|---|---|
| **Rule** | `flatsat-09-log-traversal` (not written yet) |
| **Triggers on** | a `log` parameter that leaves the log directory |
| **MITRE ATT&CK** | T1083 file and directory discovery |
| **SPARTA** | — (stops on the ground) |

## Mitigation

Take a key, not a path: look the requested name up in the list of files the
viewer is allowed to serve, and serve nothing else. If a path really must be
built, resolve it (`Path(...).resolve()`) and refuse anything whose resolved
form is not inside the log directory — checking the string before resolving
is the usual mistake, because `..` survives it.

See the OWASP Path Traversal page and CWE-22.

The lab keeps the flaw: it is exercise 09, and the whole ground-segment
chain assumes it works.

## Status

| | |
|---|---|
| **Script** | validated against the lab portal |
| **Confirmed on hardware** | n/a — this one never leaves the ground station |
| **Walkthrough** | pending (phase 8) |

## References

- OWASP: Path Traversal; File Inclusion
- CWE-22: Improper Limitation of a Pathname to a Restricted Directory
- The flaw's own comment: `backend/ops_portal/station.py`, `ATTACK 09`
