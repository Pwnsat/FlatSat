# 11 — Command injection in the antenna diagnostic

The reachability check builds a shell command line out of the target field,
so the field can end the ping and start something else.

| | |
|---|---|
| **Segment** | ground |
| **Target** | Ops Portal inside PWNSAT-C3 (`/ops/antenna`) |
| **Transports** | HTTP |
| **Needs hardware** | no |
| **Needs the ground station** | yes — `PWNSAT_C3_OPS_PORTAL=1` |
| **Class** | OWASP A03 (injection) / CWE-78 |
| **Time to run** | under a minute |

## The flaw

`backend/ops_portal/station.py`, in `antenna()`:

```python
proc = subprocess.run(f"ping -c 2 {target}", shell=True,
                      capture_output=True, text=True, timeout=20)
```

`shell=True` means the string is handed to `/bin/sh`, and the shell — not the
application — decides where the target ends. A `;`, `&&`, a backtick or a
`$(...)` all start something new.

What makes it quiet is that the ping still runs. The page returns a
plausible diagnostic with the extra output mixed in, so nothing looks broken
to the operator who glances at it.

## Prerequisites

```sh
cd PWNSAT-C3
PWNSAT_C3_OPS_PORTAL=1 uvicorn backend.app:app --app-dir . --host 127.0.0.1
```

## Run it

```sh
python3 11_antenna_command_injection_http.py --target http://127.0.0.1:8000
```

The script asks the station to report the account it runs as. That is the
question the exercise is about — what would this be worth to an attacker —
and it touches nothing.

## Expected output

From a real run:

```text
[*] signed in as operator
[*] the diagnostic doing its job: 2 packets transmitted, 2 packets received, 0.0% packet loss
[*] same field: '127.0.0.1; id -un; uname -s'
[+] the station answered with the output of a command it was never asked to run:
    romel
    Darwin
    there is no container here: that is the account the ground station runs as.
```

## How to confirm it worked

The answer contains output no `ping` ever produces. Compare the user name
with `whoami` on the station's host: they match, because the command ran
there, as that account, with that account's access to the filesystem, the
serial ports and the network.

## What the IDS sees

Pending: rules land in phase 4.

| | |
|---|---|
| **Rule** | `flatsat-11-command-injection` (not written yet) |
| **Triggers on** | shell metacharacters in the `target` field; diagnostic responses that do not look like ping output |
| **MITRE ATT&CK** | T1059 command and scripting interpreter |
| **SPARTA** | — |

## Mitigation

Do not call a shell:

```python
subprocess.run(["ping", "-c", "2", target], capture_output=True, text=True, timeout=20)
```

With `shell=False` and an argument list, the target is one argument whatever
it contains. Validate it as an address or hostname before using it, and give
the process no more privilege than a ping needs. A library that speaks ICMP
directly is better still — then there is no command line at all.

OWASP Command Injection, WSTG-INPV-12; CWE-78.

The lab keeps the flaw: it is exercise 11.

## Status

| | |
|---|---|
| **Script** | validated against the lab portal |
| **Confirmed on hardware** | n/a — never leaves the ground station |
| **Walkthrough** | pending (phase 8) |

## References

- OWASP: Command Injection; WSTG-INPV-12
- CWE-78: OS Command Injection
- `backend/ops_portal/station.py`, comment `ATTACK 11`
