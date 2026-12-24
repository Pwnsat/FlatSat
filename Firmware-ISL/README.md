# FlatSat-ISL firmware

**Current version: v2.1.0.** FlatSat-ISL is its own firmware line, built on the
v1.0.3 base firmware (see [`../Firmware/README.md`](../Firmware/README.md) for
the base feature set and its vulnerabilities, all of which this line inherits).
It adds an **inter-satellite link (ISL)** so boards talk to each other, not only
to the ground, and ships as a single binary for the whole fleet.

## Use it solo (one board) or in a constellation (ISL)

**The same binary covers both cases — you do not flash a different firmware for
one board vs several.** The mode is chosen at runtime by whether a node id is
assigned, and it is **persisted to flash**, so you set it once:

* **One board (default).** Out of the box, with no node id assigned, the board
  runs in **SOLO mode: the ISL radio is never brought up.** It behaves exactly
  like the non-ISL base firmware — ground telemetry over USB/RF, no ISL beacons,
  and the second radio never contends for the shared SPI bus. Nothing to
  configure. The boot log shows:

  ```
  [INFO] SOLO mode: no node id -- ISL radio OFF. Run 'NODE <A|B|...>' to join a constellation.
  ```

* **Two or more boards (constellation).** On **each** board, open the console,
  press `2` for the SPACECAN prompt, and assign a distinct node letter:

  ```
  SPACECAN> NODE A      # second board: NODE B, third: NODE C, ...
  ```

  The board saves it and **reboots to bring the ISL link up**. From then on it
  boots straight into ISL (`[INFO] ISL role SAT-A, node 0x0A, ...`). To go back
  to a single board, run `NODE SOLO` (reboots with the ISL radio off again).

> **Why solo turns the ISL radio off:** the two SX1262 radios share one SPI bus.
> A board with no peer has nothing to talk to, so SOLO leaves that radio down and
> gives the bus entirely to the ground radio — the single-board path stays rock
> solid. Only assign a node id when you actually have another board to link to.

## What this line adds over the base firmware

* **Inter-satellite link (ISL):** a second SX1262 LoRa radio (`risl.cpp`/`.h`,
  914 MHz) carrying satellite-to-satellite beacons, commands and relays
  (`isl.cpp`, `isl_logic.cpp`, `isl_view.cpp`). Command/data frames between
  boards are encrypted; beacons are plaintext.
* **One binary for the whole fleet — and for a single board:** the node id is a
  runtime setting (`NODE <letter>`, persisted to flash — `nodeid.cpp`), not a
  build flag. The old per-role SAT-A/SAT-B split is gone. With **no** node id
  assigned the board runs **SOLO** (ISL radio never configured), so the same
  image serves a lone board and a constellation — see "Use it solo or in a
  constellation" above.
* **IDS event channel (APID `0x20`):** structured events emitted at each
  command exit (origin USB / RADIO / ISL), ported from the v1.0.5 ground line
  (`ids_events.cpp`/`.h`), consumed by the SpaceCOP IDS.
* **N-node beacon slots** and a standalone SANTA-1 scenario (`xmas.cpp`).

### Changelog

* **v2.0.0:** one binary for the whole fleet (runtime `NODE` id), N-node beacon
  slots, SANTA-1 solvable standalone, and the IDS event channel (APID `0x20`).
* **v2.0.1:** the `ISL_EVENT` (APID `0x15`) payload gained a flags byte so the
  IDS can tell a reply-flagged frame (attack 23) from normal inbound traffic.
* **v2.1.0:** SOLO mode and plug-and-play boot. With no node id assigned the ISL
  radio is never configured, so a single board is as stable as the base firmware
  and the same image works solo or in a constellation. `NODE SOLO` returns an
  assigned board to single-board mode; assigning a node id (`NODE <letter>`) or
  clearing it now reboots to apply the change cleanly. The board also now **boots
  straight into quiet mode**, streaming SPP telemetry on the binary CDC with no
  console interaction — press `M` for the menu, or a mode key (`1`-`5`, e.g. `2`
  for the SPACECAN console where `NODE` lives) at any time.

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
the `flatsat_isl_gpsdemo` environment (Flash ~8.4%; 375296-byte
UF2). To flash: hold the Pico's BOOTSEL button while plugging it in over USB,
then copy the `.uf2` onto the mass-storage volume that appears — the board
reboots into the new firmware on its own. It is a clean recompile of the
source; flash and test it on your own hardware before relying on it for a live
demo.
