# 08 — Commissioning credentials, and an injectable sign-in

The station's own sign-in lets you in twice over: the shift account still
carries the password it was commissioned with, and the credential check can
be rewritten from the form.

| | |
|---|---|
| **Segment** | ground |
| **Target** | Ops Portal inside PWNSAT-C3 (`/ops/login`) |
| **Transports** | HTTP |
| **Needs hardware** | no |
| **Needs the ground station** | yes — `PWNSAT_C3_OPS_PORTAL=1` |
| **Class** | OWASP A07 (identification and authentication) and A03 (injection) / CWE-521, CWE-89 |
| **Time to run** | under a minute |

## The flaw

`backend/ops_portal/auth.py`, in `login()`:

```python
sql = ("SELECT id, username, role, fullname FROM operators "
       f"WHERE username = '{username}' AND password = '{password}'")
row = conn.execute(sql).fetchone()
```

Two separate problems meet on one page.

The **account**: `operator` / `pwnsat` is the shift account, seeded at
commissioning, never forced to change, and nothing counts failed attempts —
so it is both guessable and brute-forceable, and a thousand wrong tries cost
the attacker nothing.

The **check**: the form goes into the statement as text. A quote in the
username closes the literal and the rest is parsed as SQL, so `admin'-- `
comments the password comparison out of existence. The query returns a row;
the application treats that as proof of identity and copies the row's role
into the session.

What the page gets right is the rest: it does use the result's own role
rather than trusting the client, it does regenerate the session id, and a
wrong password really is refused. Only the two things above are wrong, which
is what makes this worth teaching.

## Prerequisites

```sh
cd PWNSAT-C3
PWNSAT_C3_OPS_PORTAL=1 uvicorn backend.app:app --app-dir . --host 127.0.0.1
```

## Run it

```sh
python3 08_default_credentials_http.py --target http://127.0.0.1:8000
```

## Expected output

From a real run:

```text
[*] 08a -- the commissioning password
    a wrong password is refused, as it should be
[+] operator / pwnsat still works: signed in as operator
    no lockout either: the wrong attempt above cost nothing

[*] 08b -- the same page, rewritten from the form
    username: admin'--  (the password is never compared)
[+] signed in as admin without a password
```

## How to confirm it worked

The portal header shows the account and role it believes you are: after the
second part it reads `admin · admin`, and `/ops/admin` opens. Nothing on the
station side logs a failure, because as far as the application is concerned
nothing failed.

## What the IDS sees

Pending: rules land in phase 4.

| | |
|---|---|
| **Rule** | `flatsat-08-auth` (not written yet) |
| **Triggers on** | repeated sign-in attempts; quote characters in the username field |
| **MITRE ATT&CK** | T1078.001 default accounts; T1190 |
| **SPARTA** | — |

## Mitigation

Bind the parameters — the same query with `WHERE username = ? AND password = ?`
has no injection to find. Store a salted hash (argon2, bcrypt, scrypt) and
compare in constant time instead of keeping passwords in the clear. Force a
password change on first sign-in so a commissioning secret cannot survive
into operations, and rate-limit or lock the account after repeated failures.

OWASP Authentication cheat sheet; OWASP SQL Injection Prevention cheat sheet.

The lab keeps both: 08 is the way into everything else in the ground block.

## Status

| | |
|---|---|
| **Script** | validated against the lab portal |
| **Confirmed on hardware** | n/a — never leaves the ground station |
| **Walkthrough** | pending (phase 8) |

## References

- OWASP: Authentication, SQL Injection Prevention
- CWE-521 weak password requirements; CWE-89 SQL injection
- `backend/ops_portal/auth.py`, comment `ATTACK 08`
