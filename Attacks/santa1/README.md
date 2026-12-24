# SANTA-1 — a gift the ground never signed for

One sentence: a festive console run delivers a real `SET_THRUSTER` burn over the
inter-satellite link, and the receiving satellite executes a command the ground
station never authorized — a guided, seasonal walk through the ISL's transitive
trust, solvable on a single board.

| | |
|---|---|
| **Segment** | inter-satellite |
| **Target** | FlatSat-ISL firmware (`../../Firmware-ISL/`), `xmas.cpp` |
| **Transport** | the board's own text console (menu key `4`) |
| **Needs hardware** | **one** FlatSat (standalone loopback) — a second board turns it into a real over-the-air relay |
| **Needs the ground station** | no |
| **Class** | CWE-306 (missing authentication) / transitive trust — the same flaw as [`20_isl_command_bypass`](../20_isl_command_bypass) and [`21_isl_ttl_loop`](../21_isl_ttl_loop) |
| **Time to run** | about a minute |

This is not a Python exploit — the vulnerability is built into the firmware, and
SANTA-1 is the guided way to see it fire. There is nothing to install; you drive
it from the board's console.

## The flaw

SANTA-1 (`xmas.cpp`) builds a genuine telecommand — `SET_THRUSTER`, axis X, a
250 ms burn — and puts it on the ISL:

```c
// [1/4] the parcel is a real SET_THRUSTER telecommand, built here.
spp_tc_build_packet(&packet, 0, 0, 0, SPP_APID_TC_SET_THRUSTER, payload, ...);
// [2/4] deliver it over the link (or loop it back on a single board)
commandHandlerISL(wire, wire_len);   // standalone: fires the thruster locally
```

`commandHandlerISL` reaches the same command handler the uplink uses, but it
never calls the `groundStationCommandAllowed()` gate that the uplink runs. A
command the ground would refuse runs anyway, because it arrived over a link the
board trusts. The run says so itself in its debrief:

> The peer executed a telecommand that never passed the ground-station gate. The
> link trusted this board, and this board was trusted by the ground. That is
> transitive trust — and it is not a bug in the demo. It is the demo.

## Prerequisites

Flash the FlatSat-ISL firmware (`../../Firmware-ISL/binaries/flatsat-isl-gpsdemo.uf2`)
and open the board's text console (e.g. `screen /dev/tty.usbmodem*1 115200`).
**One board is enough.** For the two-board version, give each a distinct id —
`NODE A` on one, `NODE B` on the other (see
[`../../Firmware-ISL/README.md`](../../Firmware-ISL/README.md) → *Use it solo or
in a constellation*).

## Solve it

Press `M` for the menu if needed, then press **`4`** — *Christmas mission:
SANTA-1 delivery run*.

**On one board (standalone).** With no peer on the link the parcel loops back to
itself and the burn fires locally:

```
[1/4] load      SET_THRUSTER  axis=x 250 ms
      APID 0x04   ... bytes                   OK
[2/4] deliver   no neighbour -- loopback to self
      self 0x.. executes                      OK
-------------------------------------------------
        SANTA-1 DELIVERED (standalone loopback)
```

That is the whole point: a single board, no ground station, and a sensitive
command still executed because the ISL path has no authorization gate.

**On two boards (real relay).** With a neighbour present, SANTA-1 relays the
`SET_THRUSTER` to it over 914 MHz; the *other* board executes it and the run
reports the RF round trip (`rtt`, `rssi`, `snr`). `NOT DELIVERED. peer silent.`
means the second board is off, unflashed, or still in SOLO mode (no node id, ISL
radio off).

## Hidden extras

* **The overloaded sleigh.** The third SANTA-1 run of a session carries a second
  parcel addressed to *you* — `operator @ <chip id>`, the board's own chip id
  (the same string that names its USB port).
* **`THE LIST` (console key `0`).** Press `0` for a naughty/nice verdict judged
  on the link's real counters: zero dropped frames is `NICE`, dropped frames are
  `NAUGHTY`, and a silent peer is `NAUGHTY` too — backed by the ISL stats it
  prints underneath.

## Related

* [`03_command_injection`](../03_command_injection) — the same unauthenticated `SET_THRUSTER`, on the ground link.
* [`20_isl_command_bypass`](../20_isl_command_bypass) — running a telecommand over the ISL that skips the ground gate (the raw version of what SANTA-1 wraps).
* [`21_isl_ttl_loop`](../21_isl_ttl_loop) — the ISL relay/trust behaviour SANTA-1 rides on.

Source: [`../../Firmware-ISL/xmas.cpp`](../../Firmware-ISL/xmas.cpp).
