# 17 — The tracker fetches whatever it is told to

Refreshing the orbital elements fetches the URL in the form — from the ground
station, which sits somewhere your browser does not.

| | |
|---|---|
| **Segment** | ground |
| **Target** | Ops Portal inside PWNSAT-C3 (`/ops/track`, `source` parameter) |
| **Transports** | HTTP |
| **Needs hardware** | no |
| **Needs the ground station** | yes — `PWNSAT_C3_OPS_PORTAL=1` |
| **Class** | OWASP A10 (SSRF) / CWE-918 |
| **Time to run** | under a minute |

## The flaw

`backend/ops_portal/tracking.py`, in `track()`:

```python
raw = urllib.request.urlopen(source, timeout=10).read().decode("utf-8", "replace")
```

No allow-list, no scheme check, no address check. The feature is reasonable —
element sets do get refreshed from CelesTrak — but the station will fetch
anything, and `urllib` speaks `file://` as happily as `https://`.

The fetch runs with the station's position on the network, so it reaches
loopback services and anything else the operator's browser cannot. And the
response comes back on the page, which turns a blind SSRF into a read.

## Prerequisites

```sh
cd PWNSAT-C3
PWNSAT_C3_OPS_PORTAL=1 uvicorn backend.app:app --app-dir . --host 127.0.0.1
```

## Run it

```sh
python3 17_tracker_ssrf_http.py --target http://127.0.0.1:8000 --file /etc/hosts
```

The script stands up its own loopback-only service to stand in for something
internal — a rotator controller's API, a metadata service — so the
demonstration does not depend on anything real being there.

## Expected output

From a real run:

```text
[*] what the field is for: an element set over https
    ISS (ZARYA)
[*] same field, local scheme: file:///etc/hosts
[+] the station read a local file and handed it back:
    ##
    # Host Database
[*] same field, a loopback-only service at http://127.0.0.1:8098/
[+] the station fetched it for us: internal-service: rotator controller, token ROT-7781-LAB
```

## How to confirm it worked

The file contents match `/etc/hosts` on the station's host, and the stand-in
service's banner could only have been read by something that reached
`127.0.0.1` on that machine.

**A detail worth keeping:** pointing the field at the station itself hangs
instead of answering. The fetch is a blocking call inside an async route, so
it holds the event loop and the station cannot serve its own request — a
denial of service hiding inside the SSRF. One request per worker is enough.

## What the IDS sees

Pending: rules land in phase 4.

| | |
|---|---|
| **Rule** | `flatsat-17-ssrf` (not written yet) |
| **Triggers on** | `source` values that are not the configured element provider; outbound fetches to private or loopback addresses |
| **MITRE ATT&CK** | T1190 |
| **SPARTA** | — |

## Mitigation

Keep a fixed list of element sources and let the operator pick one, rather
than type a URL. If a URL must be accepted: allow only `https`, resolve the
host and refuse private, loopback and link-local addresses (re-checking after
redirects), cap the response size, and never echo the body back. Better
still, refresh the elements on a schedule from the server and leave the
request path out of it entirely.

And make the fetch non-blocking, or it is also a way to stall the station.

OWASP SSRF Prevention cheat sheet; CWE-918.

The lab keeps the flaw: it is exercise 17.

## Status

| | |
|---|---|
| **Script** | validated against the lab portal |
| **Confirmed on hardware** | n/a |
| **Walkthrough** | pending (phase 8) |

## References

- OWASP: Server Side Request Forgery Prevention
- CWE-918
- `backend/ops_portal/tracking.py`, comment `ATTACK 17`
