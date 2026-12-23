# 15 — Pass reports by id, with nobody checking whose they are

The list shows your own reports. Changing the number in the URL shows
everyone else's, including the administrator's restricted ones.

| | |
|---|---|
| **Segment** | ground |
| **Target** | Ops Portal inside PWNSAT-C3 (`/ops/reports/{id}`) |
| **Transports** | HTTP |
| **Needs hardware** | no |
| **Needs the ground station** | yes — `PWNSAT_C3_OPS_PORTAL=1` |
| **Class** | OWASP A01 (broken access control, IDOR) / CWE-639 |
| **Time to run** | under a minute |

## The flaw

`backend/ops_portal/station.py`. The list is scoped properly:

```python
rows = conn.execute(
    "SELECT id, title, visibility FROM reports WHERE owner = ? ORDER BY id",
    (user["username"],)).fetchall()
```

The detail page is not:

```python
row = conn.execute(
    "SELECT id, owner, visibility, title, body FROM reports WHERE id = ?",
    (report_id,)).fetchone()
```

Same table, same session, one `AND owner = ?` apart. The owner column is
read — and then printed in the header rather than compared against the
account asking. The `visibility` column exists too, and is also only
displayed. Ids are sequential, so there is nothing to guess.

This is worth noticing precisely because the query is parameterised and the
page requires a session: it looks careful. Access control is not input
validation, and doing one well says nothing about the other.

## Prerequisites

```sh
cd PWNSAT-C3
PWNSAT_C3_OPS_PORTAL=1 uvicorn backend.app:app --app-dir . --host 127.0.0.1
```

## Run it

```sh
python3 15_report_idor_http.py --target http://127.0.0.1:8000 --range 1001-1010
```

## Expected output

From a real run, signed in as the shift operator:

```text
[*] signed in as operator; the portal lists 2 reports as mine: 1001, 1002
  [ ] 1001  owner operator  Pass 0417 — FLATSAT
  [ ] 1002  owner operator  Pass 0418 — FLATSAT
  [+] 1003  owner jlopez    Link budget review
  [+] 1005  owner admin     Station handover notes
  [+] 1006  owner admin     Uplink key custody
        Fictional lab values. Uplink AES-128 key held in the safe: 0011...

[+] 4 reports that belong to other accounts were readable
```

## How to confirm it worked

Report 1006 is seeded as `owner = admin`, `visibility = restricted` in
`ops-portal/data/seed_passes.sql`. Reading it from the `operator` session is
the whole proof. The station logs an ordinary `GET /ops/reports/1006` — a
successful request, because it was one.

The same class of flaw sits one level up on `/ops/admin`, which lists the
accounts and never looks at the session's role.

## What the IDS sees

Pending: rules land in phase 4. Worth saying that this one is hard to catch
from traffic alone — the requests are well-formed and authenticated; what
gives it away is one session walking a range of ids it has never been shown.

| | |
|---|---|
| **Rule** | `flatsat-15-idor` (not written yet) |
| **Triggers on** | sequential ids fetched by a session, outside the set the list offered it |
| **MITRE ATT&CK** | T1530 data from information repositories |
| **SPARTA** | — |

## Mitigation

Scope the query to the owner — `WHERE id = ? AND owner = ?` — or fetch the
row and compare `row["owner"]` against the session before rendering, with the
administrator role as an explicit exception rather than an accident. Deny by
default: a handler that does not state who may see a record should not serve
it. Unguessable ids are not a fix; they only slow down the counting.

OWASP Broken Access Control; CWE-639.

The lab keeps the flaw: it is exercise 15, and report 1006 is what makes
exercise 14's consequences concrete.

## Status

| | |
|---|---|
| **Script** | validated against the lab portal |
| **Confirmed on hardware** | n/a |
| **Walkthrough** | pending (phase 8) |

## References

- OWASP: Broken Access Control, Insecure Direct Object Reference
- CWE-639: Authorization Bypass Through User-Controlled Key
- `backend/ops_portal/station.py`, comment `ATTACK 15`
