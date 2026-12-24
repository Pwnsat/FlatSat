<div align="center">

<img src="https://raw.githubusercontent.com/wiki/Pwnsat/FlatSat/flatsat-wiki-banner.png" alt="FlatSat Satellite Security Research Platform Banner" width="100%">

# FlatSat v1.0.6

**The world’s first open-source and hardware platform vulnerable-by-design, engineered specifically to learn space hacking and aerospace cybersecurity.**

</div>

---

## Welcome to FlatSat

FlatSat is a hardware-based training platform designed to be vulnerable on purpose. It is built for hackers, engineers, and space enthusiasts who want to dive deep into space-grade systems, learn cybersecurity concepts, and prototype their own payloads in a safe, controlled environment.

The project simulates critical real-world satellite subsystems, orbital telemetry, and authentic aerospace communication protocols, serving as a bridge between hardware hacking and aerospace security research.

---

## What You Can Do With FlatSat

* **Hands-on Learning:** Use FlatSat as the hardware companion to your aerospace cybersecurity studies, featuring lessons on binary exploitation, secure communication, reverse engineering, and space protocols.
* **Hack Real Vulnerabilities:** Explore and exploit firmware designed to simulate historical or realistic software failures in orbiting infrastructure.
* **Join Space CTFs:** Participate in space-themed Capture The Flag challenges that simulate real satellite operation scenarios, turning your board into your own spacecraft.
* **Prototype Your Payloads:** Use the onboard components to develop and test your own payload logic, radio communication, or telemetry systems before deploying larger projects.
* **Run a Multi-Board Constellation:** Flash the [`Firmware-ISL/`](Firmware-ISL/) variant to link several boards over a dedicated inter-satellite radio — satellite-to-satellite beacons, commands, and relays, with each board's identity set at runtime (`NODE`).

---

## Hardware Overview

FlatSat's physical architecture layout is fully accessible and designed for open hardware auditing:

* **On-Board Computer (OBC):** Powered by the dual-core Raspberry Pi RP2040 microcontroller.
* **Dual RF Link Subsystem:** Equipped with two independent Semtech SX1262 sub-GHz LoRa modules dedicated to Uplink (receive) and Downlink (transmit) configurations.
* **Onboard Sensors:** Features a BME280 environmental sensor and a LIS2DH12 3-axis accelerometer to emulate real spatial telemetry.
* **Exposed Auditing Interfaces:** Physical header connector breakouts for direct bus monitoring via UART, I2C, and SWD debug lines.

> **RF Compliance Note:** FlatSat operates exclusively within standard license-free ISM bands (typically 433 MHz or 915 MHz depending on your region). This ensures a legal, safe educational ecosystem that does not interfere with production space systems or critical ground infrastructure.

---

## Firmware & Attacks

* **[`Firmware/`](Firmware/):** The vulnerable-by-design firmware source, a pre-built `.uf2` ready to flash (`Firmware/build/`), and `platformio.ini` to build it yourself. See [`Firmware/README.md`](Firmware/README.md) for the full diff against the public baseline.
* **[`Firmware-ISL/`](Firmware-ISL/):** The inter-satellite-link (ISL) firmware variant — a single build for the whole fleet with a second LoRa radio for satellite-to-satellite links, plus the optional GPS-override demo build the `04`/`05` attacks use. **It also runs on a single board:** with no node id assigned it boots in SOLO mode with the ISL radio off, so one FlatSat behaves just like `Firmware/`; assign a node (`NODE <A|B|...>`) only when you have more boards to link. See [`Firmware-ISL/README.md`](Firmware-ISL/README.md) → "Use it solo or in a constellation". Includes a pre-built `.uf2` (`Firmware-ISL/binaries/`) and `platformio.ini`.
* **[`Attacks/`](Attacks/):** Twenty-four attack scripts (`00`–`23`) exploiting the vulnerabilities above — the satellite space link (`00`–`07`, RF and USB), the PWNSAT-C3 ground portal (`08`–`17`, HTTP), and the inter-satellite link (`18`–`23`, RF). See [`Attacks/README.md`](Attacks/README.md) for the full index and each folder's own walkthrough.

---

## Technical Documentation and Guides (Wiki)

All deep technical documentation, source analysis, and setup guides have been centralized. If you want to start compiling, debugging, or exploiting the platform, please visit the [FlatSat Wiki](https://github.com/Pwnsat/FlatSat/wiki):

* **[01. Quick Start Guide](https://github.com/Pwnsat/FlatSat/wiki/Getting-Started):** Toolchain setup, compiling the firmware, flashing the RP2040, and verifying hardware operations.
* **[02. Hardware Anatomy](https://github.com/Pwnsat/FlatSat/wiki/Hardware-Anatomy-&-Specifications):** Physical layout, schematics, pinouts, and hardware debugging ports.
* **[03. Core Firmware Architecture](https://github.com/Pwnsat/FlatSat/wiki/Firmware-&-System-Architecture):** Deep dive into the Asymmetric Multiprocessing (AMP) architecture dividing tasks across Core 0 and Core 1.
* **[04. Space Packet Protocol (CCSDS)](https://github.com/Pwnsat/FlatSat/wiki/Space-Packet-Protocol---CCSDS):** Aerospace framing standards, packet encapsulation structure, and the active APID registry.
* **[05. Offensive Attack Vectors](https://github.com/Pwnsat/FlatSat/wiki/Satellite-Hacking-&-Attack-Vectors):** The security playground. Explaining packet fuzzing, telecommand spoofing, buffer overflows, and unauthorized subsystem manipulation.
* **[06. Attack Walkthroughs (00–07)](https://github.com/Pwnsat/FlatSat/wiki/Attack-Walkthroughs-00-07):** Step-by-step: prerequisites, the exact command, and how to confirm each of the 8 validated attacks worked against real hardware.

---

## Collaboration and Community

This project is an open-source initiative maintained by PWNSAT and Electronic Cats. Contributions are highly welcome.

## Disclaimer

This project was created for educational purposes, to teach and learn aerospace cybersecurity. Neither PWNSAT nor Electronic Cats are responsible for how the knowledge, code, or tools hosted in this repository are used. Use only against hardware, firmware, or signal sources you own or are explicitly authorized to test.

## License

Electronic Cats invests time and resources providing this open source design, please support Electronic Cats and open-source hardware by purchasing products from Electronic Cats!

Designed by PWNSAT and Electronic Cats.

Hardware released under an CERN Open Hardware Licence v1.2. See the LICENSE_HARDWARE file for more information. Firmware and attack scripts are released under GPL-2.0-or-later — see LICENSE_FIRMWARE and Attacks/LICENSE.

PWNSAT and Electronic Cats are a registered trademark, please do not use if you sell these PCBs.

# Special Thanks
A special thanks to **Alex Lynd**. His support made it possible to kick off the first version of the project, and his contribution remains a fundamental part of PWNSAT. His work will always be embedded in what this project has become.

