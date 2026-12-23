# FlatSat-ISL firmware

**Current version: v2.0.1.** FlatSat-ISL is its own firmware line, built on the
v1.0.3 base firmware (see [`../Firmware/README.md`](../Firmware/README.md) for
the base feature set and its vulnerabilities, all of which this line inherits).
It adds an **inter-satellite link (ISL)** so boards talk to each other, not only
to the ground, and ships as a single binary for the whole fleet.

## What this line adds over the base firmware

* **Inter-satellite link (ISL):** a second SX1262 LoRa radio (`risl.cpp`/`.h`,
  914 MHz) carrying satellite-to-satellite beacons, commands and relays
  (`isl.cpp`, `isl_logic.cpp`, `isl_view.cpp`). Command/data frames between
  boards are encrypted; beacons are plaintext.
* **One binary for the whole fleet:** the node id is a runtime setting
  (`NODE <letter>`, persisted to flash — `nodeid.cpp`), not a build flag. The
  old per-role SAT-A/SAT-B split is gone.
* **IDS event channel (APID `0x20`):** structured events emitted at each
  command exit (origin USB / RADIO / ISL), ported from the v1.0.5 ground line
  (`ids_events.cpp`/`.h`), consumed by the SpaceCOP IDS.
* **N-node beacon slots** and a standalone SANTA-1 scenario (`xmas.cpp`).

### Changelog

* **v2.0.0:** one binary for the whole fleet (runtime `NODE` id), N-node beacon
  slots, SANTA-1 solvable standalone, and the IDS event channel (APID `0x20`).
* **v2.0.1:** the `ISL_EVENT` (APID `0x15`) payload gained a flags byte so the
  IDS can tell a reply-flagged frame (attack 23) from normal inbound traffic.

## Build

`platformio.ini` defines three firmware environments (all share `fw_base`):

| Environment | Flags | Use |
|---|---|---|
| `flatsat_isl` | `-DUSE_TINYUSB` | stable fleet firmware |
| `flatsat_isl_rfboost` | `+ -DISL_RF_BOOST` | raises ISL TX power (2 → 22 dBm) for a marginal B→A link |
| `flatsat_isl_gpsdemo` | `+ -DGPS_OVERRIDE_DEMO` | adds the `SPP_APID_TC_GPS_OVERRIDE` (0x16) demo hook used by the `04`/`05` attacks |

Build one with, e.g., `pio run -e flatsat_isl_gpsdemo`. Host-side unit tests
(no Arduino, no radio) run with `pio test -e native` (`test/`). Board and
`lib_deps` are the same as the base firmware (RP2040 / earlephilhower core,
RadioLib, NeoPixelBus, LIS2DH12, BME280).

## GPS-override demo (attacks 04 and 05)

`-DGPS_OVERRIDE_DEMO` compiles in one telecommand
(`SPP_APID_TC_GPS_OVERRIDE`, APID `0x16` on this line) that latches a forced GPS
position `gpsRead()` returns with no plausibility check. The `04_gps_spoofing`
demo and the `05_gs_auth_spoofing` prerequisite use it to place the satellite
inside the ground-station range gate. It exists only in the `gpsdemo` build; the
`flatsat_isl` and `flatsat_isl_rfboost` images never see it.

## Pre-built binary

`binaries/flatsat-isl-gpsdemo.uf2` is a clean build of this exact source with
the `flatsat_isl_gpsdemo` environment (Flash 8.4%, 175248 bytes; 374784-byte
UF2). To flash: hold the Pico's BOOTSEL button while plugging it in over USB,
then copy the `.uf2` onto the mass-storage volume that appears — the board
reboots into the new firmware on its own. It is a clean recompile of the
source; flash and test it on your own hardware before relying on it for a live
demo.
