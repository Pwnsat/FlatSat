# 12 — The mission plan is the program

The upload keeps whatever name and type it is given, and validating a plan
runs it. Between those two decisions, an uploaded file becomes code.

| | |
|---|---|
| **Segment** | ground |
| **Target** | Ops Portal inside PWNSAT-C3 (`/ops/missionplan`) |
| **Transports** | HTTP |
| **Needs hardware** | no |
| **Needs the ground station** | yes — `PWNSAT_C3_OPS_PORTAL=1` |
| **Class** | OWASP A03 / A08 (unrestricted upload, code execution) / CWE-434, CWE-94 |
| **Time to run** | under a minute |

## The flaw

`backend/ops_portal/station.py`. The upload:

```python
destination = os.path.join(str(UPLOADS_DIR), plan.filename or "plan.txt")
with open(destination, "wb") as fh:
    fh.write(await plan.read())
```

and the validation:

```python
exec(compile(source, plan, "exec"), {"log": lines.append, "__name__": "plan"})
```

Neither half is obviously absurd on its own. Plans are text files operators
exchange, and "run the plan's own checks" sounds like validation. Together
they mean the station executes a file a web user chose, under a name that
web user chose — `os.path.join` with a client-supplied name also lets the
file land outside the upload directory.

This is what a web shell is in a Python ground station: no `.php`, no web
server quirk, just data that gets executed because somebody called it
validation.

## Prerequisites

```sh
cd PWNSAT-C3
PWNSAT_C3_OPS_PORTAL=1 uvicorn backend.app:app --app-dir . --host 127.0.0.1
```

## Run it

```sh
python3 12_mission_plan_execution_http.py --target http://127.0.0.1:8000
```

The plan it uploads reports where it is running and nothing else. Clean up
afterwards: `rm ops-portal/uploads/pass-0419.plan`.

## Expected output

From a real run:

```text
[*] signed in as operator
[+] stored as pass-0419.plan -- name and type kept exactly as sent
[+] 'validating' the plan ran it:
    plan executed by the station
    python 3.13.13, pid 85362, user romel
```

## How to confirm it worked

The file is on disk under `ops-portal/uploads/` with the exact name that was
sent, and the output carries the station's own pid — the same process
serving the portal, not a sandbox.

Worth trying in the walkthrough: the pid is identical to exercise 11's and
exercise 10's. Three different flaws, one process, one account.

## What the IDS sees

Pending: rules land in phase 4.

| | |
|---|---|
| **Rule** | `flatsat-12-plan-upload` (not written yet) |
| **Triggers on** | uploads whose content is not a plan; a validation run that produces output a plan cannot |
| **MITRE ATT&CK** | T1505.003 web shell |
| **SPARTA** | — |

## Mitigation

Split the two decisions and fix both. Store uploads outside any directory the
application executes or serves, under a name the server generates, with the
extension derived from a verified content type. Then parse the plan — a
plan is a list of commands with times, which a parser reads and a validator
checks against limits. `exec()` over operator input is never validation.

OWASP Unrestricted File Upload; CWE-434; CWE-94.

The lab keeps the flaw: it is exercise 12.

## Status

| | |
|---|---|
| **Script** | validated against the lab portal |
| **Confirmed on hardware** | n/a |
| **Walkthrough** | pending (phase 8) |

## References

- OWASP: Unrestricted File Upload cheat sheet
- CWE-434: Unrestricted Upload of File with Dangerous Type
- `backend/ops_portal/station.py`, comment `ATTACK 12`
