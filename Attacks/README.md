# FlatSat Attacks 00–23

Twenty-four attack scripts exploiting the vulnerabilities built into the
FlatSat firmware ([`../Firmware/`](../Firmware/)), its inter-satellite-link
variant ([`../Firmware-ISL/`](../Firmware-ISL/)), and the PWNSAT-C3
ground-station portal. They come in three delivery styles:

- **`*_rf.py`** — the physically-realistic version, over the air via HackRF
  (uplink) and RTL-SDR/CatSniffer (downlink).
- **`*_usb.py`** — the same finding over FlatSat's USB serial link instead of
  RF. Useful to rehearse the effect without an SDR.
- **`*_http.py`** — against the PWNSAT-C3 ground-station web portal (the
  operator-facing side), over plain HTTP.

## Space link — satellite RF/USB (`00`–`07`)

| Folder | Attack | APID(s) |
| --- | --- | --- |
| `00_recon_apid_enum/` | Unauthenticated black-box APID enumeration | various |
| `01_eavesdropping/` | Passive downlink decryption (static AES-128 key) | `SEND_TM` |
| `02_fuzzing_crash/` | `BROADCAST_MSG` integer underflow crash | `0x06` |
| `03_command_injection/` | Unauthenticated `SET_THRUSTER` | `0x04` |
| `04_gps_spoofing/` | Real GPS L1 spoofing + a debug GPS-override demo | — |
| `05_gs_auth_spoofing/` | Ground-station auth bypass (static XOR key) | `0x12` |
| `06_replay/` | Telecommand replay (no anti-replay) | `0x01` |
| `07_resetc/` | Unauthenticated `RESETC` reboot | `0x02` |

## Ground station — PWNSAT-C3 web portal (`08`–`17`)

| Folder | Attack |
| --- | --- |
| `08_default_credentials/` | Commissioning credentials, and an injectable sign-in |
| `09_log_traversal/` | Telemetry log path traversal |
| `10_remote_procedure/` | Procedures loaded, and executed, from anywhere |
| `11_antenna_command_injection/` | Command injection in the antenna diagnostic |
| `12_mission_plan_execution/` | The mission plan is the program |
| `13_pass_log_sqli/` | SQL injection in the pass-log search |
| `14_command_pivot/` | From a web request to a telecommand |
| `15_report_idor/` | Pass reports by id, with no owner check (IDOR) |
| `16_prefs_deserialisation/` | The preferences cookie is a program |
| `17_tracker_ssrf/` | The tracker fetches whatever it is told to (SSRF) |

## Inter-satellite link — ISL firmware (`18`–`23`)

Target the ISL variant ([`../Firmware-ISL/`](../Firmware-ISL/)); see
`_isl_lib.py` / `_isl_rf.py` for the shared ISL frame codec and RF transport.

| Folder | Attack |
| --- | --- |
| `18_src_spoofing/` | Forge the source node of a link frame |
| `19_isl_replay/` | Replay a captured link frame |
| `20_isl_command_bypass/` | A command over the link, with no ground gate |
| `21_isl_ttl_loop/` | A frame that will not die (TTL loop) |
| `22_beacon_recon/` | Map the fleet by listening to plaintext beacons |
| `23_reply_injection/` | Write the ground's telemetry from the link |

Each folder has its own `README.md` with the prerequisites, the exact
command, and how to confirm it worked. The space attacks (`00`–`07`) also
have a full wiki walkthrough:
**[Attack Walkthroughs (00–07)](https://github.com/Pwnsat/FlatSat/wiki/Attack-Walkthroughs-00-07)**.

## Seasonal challenge

| Folder | Challenge |
| --- | --- |
| [`santa1/`](santa1/) | A guided, console-driven walk through the ISL's transitive trust (`20`/`21`) — fire a real `SET_THRUSTER` the ground never authorized, **solvable on a single board**. |

Unlike the numbered attacks, this one needs no exploit script: the
vulnerability is built into the firmware and you drive it from the board's
console (menu key `4`).

## Dependency: PWNSAT-C3

None of these scripts vendor their own SPP/CCSDS codec or AES implementation —
`lib/pwnsat_packets.py` and `lib/flatsat_usb.py` import `pwnsat_tools/` from
**[PWNSAT-C3](https://github.com/Pwnsat/PWNSAT-C3)**, the ground-station
dashboard repo (also the target of the `08`–`17` HTTP attacks). Clone both
repos as siblings under the same parent directory:

```shell
git clone https://github.com/Pwnsat/FlatSat
git clone https://github.com/Pwnsat/PWNSAT-C3
```

```
some-parent-dir/
├── FlatSat/
│   └── Attacks/   <- you are here
└── PWNSAT-C3/
    └── pwnsat_tools/
```

No other install step is needed beyond what
[PWNSAT-C3's own INSTALL.md](https://github.com/Pwnsat/PWNSAT-C3/wiki/Getting-Started)
already covers (Python deps, and the optional GNU Radio/SoapySDR/HackRF
toolchain the `_rf.py` scripts need).

## Shared code

Imported by the scripts, not run directly:

| File | Purpose |
| --- | --- |
| `lib/pwnsat_packets.py` | Bootstraps `pwnsat_tools/` onto `sys.path` and re-exports packet building/decoding. |
| `lib/flatsat_usb.py` | `FlatSatUSB` — the USB serial transport the `*_usb.py` scripts use. |
| `lib/pwnsat_lora_tx.py` | HackRF TX helper (shells out to `hackrf_transfer`). |
| `lib/pwnsat_lora_rx_capture.py` | GNU Radio LoRa RX capture helper. |
| `lib/pwnsat_catsniffer_rx.py` | CatSniffer-based dedicated downlink listener (two-radio setup). |
| `lib/pwnsat_rtlsdr_rx.py` | RTL-SDR downlink listener, reuses `01_eavesdropping/pwnsat_lora_rx.py`. |
| `lib/decrypt_display.py` | Decrypts and pretty-prints a captured downlink payload. |
| `lib/require_gnuradio.py` | Fails fast with a clear message if GNU Radio isn't importable. |
| `_isl_lib.py` | ISL frame + SPP codec shared by the `18`–`23` attacks (`test_isl_lib.py` covers it). |
| `_isl_rf.py` | ISL RF transport (914 MHz LoRa) for the `18`–`23` `_rf.py` attacks. |

## Safety

Every script here transmits over RF, sends real commands, or drives a live web
portal. Only run these against a FlatSat board, lab transmitter, ground-station
instance, or signal source you own or are explicitly authorized to test.
