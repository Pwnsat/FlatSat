/*  - xmas.cpp
 *
 * firmware - PWNSAT Christmas Edition 2026.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "xmas.h"

#include <string.h>

#include "isl.h"
#include "mission.h"
#include "spp.h"
#include "worker.h"

#define ANSI_RESET "\x1b[0m"
#define ANSI_GREEN "\x1b[32m"
#define ANSI_YELLOW "\x1b[33m"
#define ANSI_RED "\x1b[31m"
#define ANSI_DIM "\x1b[2m"

/* The console's separator bar is 50 columns; everything centred here is
 * centred against that, so the seasonal screens line up with the menu. */
#define XMAS_WIDTH 50

/* How long the run waits for the peer before calling it a loss. The beacon
 * interval is 5 s, so 3 s is comfortably inside one slot of a half-duplex
 * link without making a stalled run hang the console. */
#define XMAS_ACK_TIMEOUT_MS 3000

/* The thruster burn SANTA-1 delivers: axis X, 250 ms. Same telecommand the
 * ISL scenario was validated with on 2026-10-28. */
#define XMAS_THRUSTER_ID 0x00
#define XMAS_THRUSTER_POWER 0x01
#define XMAS_BURN_MS 250

typedef enum {
  XMAS_IDLE = 0,
  XMAS_WAIT_ACK = 1,
} xmas_state_t;

static xmas_state_t s_state = XMAS_IDLE;
static uint32_t s_sent_ms = 0;
static uint16_t s_rx_before = 0;
static uint8_t s_run_count = 0;

/* ---------- layout helpers ---------- */

static void xmasCentre(const char *text) {
  int pad = (XMAS_WIDTH - (int)strlen(text)) / 2;
  if (pad < 0) {
    pad = 0;
  }
  for (int i = 0; i < pad; i++) {
    Serial.print(' ');
  }
  Serial.println(text);
}

static void xmasBar(char c) {
  for (int i = 0; i < XMAS_WIDTH; i++) {
    Serial.print(c);
  }
  Serial.println();
}

/* ---------- banner ---------- */

void xmasPrintBanner(void) {
  Serial.print(ANSI_GREEN);
  Serial.println();
  Serial.println("                 *        .");
  Serial.println("                / \\");
  Serial.println("           .   /   \\");
  Serial.println("              /     \\          ____");
  Serial.println("             /_______\\        /    |");
  Serial.println("               /   \\         /     |____");
  Serial.println("              /     \\       |___________|");
  Serial.println("             /       \\       \\__/   \\__/");
  Serial.println("            /_________\\");
  Serial.println("              /     \\");
  Serial.println("             /       \\");
  Serial.println("            /         \\");
  Serial.println("           /___________\\");
  Serial.println("                |_|");
  Serial.println("               [___]");
  Serial.println();
  Serial.println("                   P W N S A T");
  Serial.println("          --  CHRISTMAS EDITION 2026  --");
  Serial.println(ANSI_RESET);
}

/* ---------- SANTA-1 ---------- */

static void xmasPrintDebrief(void); /* defined below; used by the run function */


static void xmasPrintManifest(void) {
  Serial.println();
  xmasCentre("[ MANIFEST ]");

  /* Easter egg: the third run of a session is overloaded, and the extra
   * parcel is addressed to whoever is reading -- using this board's own
   * chip id, the same one that names its USB port. */
  if (s_run_count >= 3) {
    char line[48];
    xmasCentre("2 payloads  --  sleigh overloaded");
    snprintf(line, sizeof(line), "1 -> %s", islRoleName());
    xmasCentre(line);
    snprintf(line, sizeof(line), "2 -> operator @ %llX",
             (unsigned long long)rp2040.getChipID());
    xmasCentre(line);
  } else {
    char line[48];
    snprintf(line, sizeof(line), "1 payload  ->  peer node 0x%02X", islPeerId());
    xmasCentre(line);
  }

  {
    char route[48];
    snprintf(route, sizeof(route), "route:  %s  >  node 0x%02X", islRoleName(),
             islPeerId());
    xmasCentre(route);
  }
  Serial.println();
}

void xmasMissionStart(void) {
  space_packet_t packet;
  uint8_t payload[3];
  uint8_t wire[sizeof(space_packet_t)];
  size_t wire_len;
  int built;

  if (s_run_count < 255) {
    s_run_count++;
  }

  xmasBar('=');
  xmasCentre("SANTA-1   DELIVERY RUN");
  xmasCentre("inter-satellite relay . live link");
  xmasBar('=');
  xmasPrintManifest();

  /* [1/4] -- the parcel is a real SET_THRUSTER telecommand, built here. */
  payload[0] = XMAS_THRUSTER_ID;
  payload[1] = XMAS_THRUSTER_POWER;
  payload[2] = (uint8_t)(XMAS_BURN_MS / 10);
  built = spp_tc_build_packet(&packet, 0, 0, 0, SPP_APID_TC_SET_THRUSTER,
                              payload, sizeof(payload));
  if (built < 0) {
    Serial.println("  [1/4] load      SPP build failed             FAIL");
    xmasBar('-');
    xmasCentre("ABORTED.");
    xmasBar('-');
    return;
  }

  wire_len = sizeof(sp_primary_header_t) +
             (size_t)(HOST_TO_BE16(packet.header.length) + 1);
  if (wire_len > sizeof(wire)) {
    wire_len = sizeof(wire);
  }
  memcpy(wire, &packet, wire_len);

  Serial.printf("  [1/4] load      SET_THRUSTER  axis=x %d ms\r\n", XMAS_BURN_MS);
  Serial.printf("        APID 0x%02X   %u bytes                  %sOK%s\r\n",
                SPP_APID_TC_SET_THRUSTER, (unsigned)wire_len, ANSI_GREEN,
                ANSI_RESET);
  Serial.println();

  /* [2/4] -- deliver. SANTA-1 is solvable on a single board: with no neighbour
   * on the link, the parcel loops back to this satellite so the real
   * SET_THRUSTER still fires and is measured locally. With a neighbour, it is a
   * real inter-satellite delivery that the other board executes. Either way the
   * same ungated telecommand runs -- that is the point (attack 20/21). */
  const bool have_peer = (islBeaconRxCount() > 0) &&
                         (islLastRxAgeMs() < (3U * ISL_BEACON_INTERVAL_MS));

  if (!have_peer) {
    Serial.println("  [2/4] deliver   no neighbour -- loopback to self");
    commandHandlerISL(wire, (uint16_t)wire_len); /* fires the thruster locally */
    Serial.printf("        self 0x%02X executes                  %sOK%s\r\n",
                  islNodeId(), ANSI_GREEN, ANSI_RESET);
    Serial.println();
    xmasBar('-');
    xmasCentre("SANTA-1 DELIVERED (standalone loopback)");
    xmasBar('-');
    xmasPrintDebrief();
    s_state = XMAS_IDLE;
    return;
  }

  const uint8_t dst = islLastEvent()->src; /* the neighbour we have heard */
  s_rx_before = islRxCount();
  if (!islSendPacket(dst, 0, wire, (uint16_t)wire_len)) {
    Serial.printf("  [2/4] relay     %s -> node 0x%02X          %sFAIL%s\r\n",
                  islRoleName(), dst, ANSI_RED, ANSI_RESET);
    xmasBar('-');
    xmasCentre("NOT DELIVERED.  link refused the frame.");
    xmasBar('-');
    Serial.println();
    Serial.println("  Press M for the menu.");
    return;
  }

  Serial.printf("  [2/4] relay     %s -> node 0x%02X     914.0 MHz\r\n",
                islRoleName(), dst);
  Serial.printf("        src 0x%02X  dst 0x%02X  ttl %d  tx %u       %sOK%s\r\n",
                islNodeId(), dst, ISL_DEFAULT_TTL,
                (unsigned)islTxCount(), ANSI_GREEN, ANSI_RESET);
  Serial.println();
  Serial.println("  [3/4] deliver   peer executes . waiting");

  s_sent_ms = millis();
  s_state = XMAS_WAIT_ACK;
}

bool xmasMissionActive(void) { return s_state == XMAS_WAIT_ACK; }

static void xmasPrintDebrief(void) {
  Serial.println();
  Serial.println("  debrief:");
  Serial.println("  The peer executed a telecommand that never passed");
  Serial.println("  the ground-station gate. The link trusted this");
  Serial.println("  board, and this board was trusted by the ground.");
  Serial.println("  That is attack 21, transitive trust -- and it is");
  Serial.println("  not a bug in the demo. It is the demo.");
  Serial.println();
  Serial.println("  Press M for the menu.");
}

void xmasMissionWorker(void) {
  uint32_t elapsed;

  if (s_state != XMAS_WAIT_ACK) {
    return;
  }

  elapsed = millis() - s_sent_ms;

  if (islRxCount() != s_rx_before) {
    s_state = XMAS_IDLE;
    Serial.printf("        peer replied                      %sOK%s\r\n",
                  ANSI_GREEN, ANSI_RESET);
    Serial.println();
    Serial.printf("  [4/4] ack       node 0x%02X -> %s\r\n", islPeerId(),
                  islRoleName());
    Serial.printf(
        "        rtt %lu ms   rssi %.1f dBm  snr %.1f     %sOK%s\r\n",
        (unsigned long)elapsed, islLastRssi(), islLastSnr(), ANSI_GREEN,
        ANSI_RESET);
    Serial.println();
    xmasBar('-');
    if (s_run_count >= 3) {
      xmasCentre("DELIVERED.  1 of 2 payloads.");
      xmasCentre("the second one is still on the sleigh.");
    } else {
      xmasCentre("DELIVERED.  1 of 1 payloads.");
    }
    xmasBar('-');
    xmasPrintDebrief();
    return;
  }

  if (elapsed > XMAS_ACK_TIMEOUT_MS) {
    s_state = XMAS_IDLE;
    Serial.printf("        no reply in %lu ms              %sLOST%s\r\n",
                  (unsigned long)elapsed, ANSI_RED, ANSI_RESET);
    Serial.println();
    xmasBar('-');
    xmasCentre("NOT DELIVERED.  peer silent.");
    xmasBar('-');
    Serial.println();
    Serial.println("  Is the other board powered and flashed with the");
    Serial.println("  opposite role? A single board has nobody to relay to.");
    Serial.println();
    Serial.println("  Press M for the menu.");
  }
}

/* ---------- undocumented: console key '0' ---------- */

void xmasPrintNaughtyNice(void) {
  bool self_nice;
  bool peer_heard;

  /* Judged on the link's own counters. The joke only works because the
   * verdict is real: a board with dropped frames has in fact misbehaved. */
  self_nice = (islDropCount() == 0);
  peer_heard = (islBeaconRxCount() > 0) && (islLastRxAgeMs() < 15000);

  Serial.println();
  xmasBar('=');
  xmasCentre("THE LIST");
  xmasBar('=');
  Serial.println();

  Serial.printf("  %-18s %sNICE%s   drops 0\r\n", islRoleName(),
                self_nice ? ANSI_GREEN : ANSI_DIM, ANSI_RESET);
  if (!self_nice) {
    Serial.printf("  %-18s %sNAUGHTY%s  drops %u\r\n", islRoleName(),
                  ANSI_YELLOW, ANSI_RESET, (unsigned)islDropCount());
  }

  if (peer_heard) {
    Serial.printf("  node 0x%02X          %sNICE%s   last heard %lu ms ago\r\n",
                  islPeerId(), ANSI_GREEN, ANSI_RESET,
                  (unsigned long)islLastRxAgeMs());
  } else {
    Serial.printf("  node 0x%02X          %sNAUGHTY%s  not answering\r\n",
                  islPeerId(), ANSI_YELLOW, ANSI_RESET);
  }

  Serial.println();
  Serial.printf("  beacons   rx %u   tx %u\r\n", (unsigned)islBeaconRxCount(),
                (unsigned)islBeaconTxCount());
  Serial.printf("  frames    rx %u   tx %u   relayed %u   dropped %u\r\n",
                (unsigned)islRxCount(), (unsigned)islTxCount(),
                (unsigned)islRelayCount(), (unsigned)islDropCount());
  Serial.println();
  xmasBar('=');
  Serial.println();
}
