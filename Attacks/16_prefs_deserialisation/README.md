# 16 — The preferences cookie is a program

Table density and map layer ride in a cookie, and the station unpickles it on
every page. A pickle is not data; it is a small program the loader runs.

| | |
|---|---|
| **Segment** | ground |
| **Target** | Ops Portal inside PWNSAT-C3 (`ops_prefs` cookie, every page) |
| **Transports** | HTTP |
| **Needs hardware** | no |
| **Needs the ground station** | yes — `PWNSAT_C3_OPS_PORTAL=1` |
| **Class** | OWASP A08 (software and data integrity failures) / CWE-502 |
| **Time to run** | under a minute |

## The flaw

`backend/ops_portal/__init__.py`, in `load_prefs()`:

```python
raw = request.cookies.get("ops_prefs")
prefs = pickle.loads(base64.b64decode(raw))
```

`pickle.loads()` on bytes from the request. The format carries instructions —
"call this callable with these arguments" — which the loader follows while
rebuilding the object. Any object that defines `__reduce__` chooses what runs.

Two details make it worse than it looks. It is read by the shared chrome, so
**every** page in the portal is an entry point, including ones that do nothing
else. And the cookie is not signed, so there is nothing to forge: the client
simply sets it.

The giveaway in review is that the cookie is treated as a value. The code
reads as "load the preferences"; what it means is "run whatever the browser
sent".

## Prerequisites

```sh
cd PWNSAT-C3
PWNSAT_C3_OPS_PORTAL=1 uvicorn backend.app:app --app-dir . --host 127.0.0.1
```

## Run it

```sh
python3 16_prefs_deserialisation_http.py --target http://127.0.0.1:8000
```

The payload writes one marker file into the system temp directory and the
script deletes it afterwards. That is the entire effect: the exercise is that
the cookie decided what the station did.

## Expected output

From a real run:

```text
[*] signed in as operator
[*] a legitimate preferences cookie is just a pickled dict (48 chars)
[*] the same cookie, carrying an object that names a callable (284 chars)
[*] requested /ops once, with that cookie attached
[+] the station ran it: /var/folders/.../T/pwnsat-exercise-16.txt
    written by the ops_prefs cookie at 12:44:42
```

## How to confirm it worked

The marker file exists, with a timestamp from the moment the page was
requested, and the station's log shows one ordinary `GET /ops 200`. Nothing
was uploaded, no parameter was injected, no error appeared: the request was
well-formed and the application did exactly what it was written to do.

## What the IDS sees

Pending: rules land in phase 4. This one is nearly invisible in traffic — the
tell is the cookie's shape (base64 that starts with a pickle opcode, size
well above a preferences dict), not the request.

| | |
|---|---|
| **Rule** | `flatsat-16-prefs` (not written yet) |
| **Triggers on** | `ops_prefs` cookies that do not decode to the expected JSON shape |
| **MITRE ATT&CK** | T1059 |
| **SPARTA** | — |

## Mitigation

Do not unpickle anything from outside the process. Keep preferences
server-side against the session id, or serialise them as JSON and validate
each field against its allowed values on the way in. If an object really must
travel through the client, sign it and verify the signature before parsing —
and even then, pick a format that does not execute.

OWASP Deserialization cheat sheet; CWE-502; the warning at the top of
Python's own `pickle` documentation.

The lab keeps the flaw: it is exercise 16.

## Status

| | |
|---|---|
| **Script** | validated against the lab portal |
| **Confirmed on hardware** | n/a |
| **Walkthrough** | pending (phase 8) |

## References

- OWASP: Deserialization cheat sheet
- CWE-502: Deserialization of Untrusted Data
- `backend/ops_portal/__init__.py`, comment `ATTACK 16`
