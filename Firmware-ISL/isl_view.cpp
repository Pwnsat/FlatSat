/*  - isl_view.cpp
 *
 * FlatSat-ISL v1.0.0 - the inter-satellite link, drawn on the serial console.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Console option 4. The ground line's console has a sensor dashboard and a
 * SpaceCAN bus; this line adds the one thing that is new about it -- the link
 * between the two boards -- as a live picture instead of a log:
 *
 *   both satellites, with this board marked;
 *   the link itself, which animates in the direction the last frame went and
 *   turns yellow and then red as the peer goes quiet;
 *   the counters, the signal and the last frame's header, which is where the
 *   exercises show up: a counter that stops moving under a replay, a source
 *   that claims to be the neighbour, a TTL that never drops, a hop list that
 *   keeps growing while a relay loop builds.
 *
 * Plain ANSI, repainted in place, so `screen` or `minicom` show it without
 * anything installed.
 */
#include "isl.h"
#include "mission.h"
#include "risl.h"
#include <Arduino.h>

#define ISL_VIEW_INTERVAL_MS 400
/* Both boards beacon every ISL_BEACON_INTERVAL_MS, so a link that is up has
 * been heard from well inside these windows. Two missed beacons is stale,
 * six is lost. */
#define ISL_LINK_FRESH_MS 12000
#define ISL_LINK_STALE_MS 30000

#define ANSI_RESET "\033[0m"
#define ANSI_DIM "\033[2m"
#define ANSI_BOLD "\033[1m"
#define ANSI_GREEN "\033[32m"
#define ANSI_YELLOW "\033[33m"
#define ANSI_RED "\033[31m"
#define ANSI_CYAN "\033[36m"
#define ANSI_AMBER "\033[33;1m"

static unsigned long s_last_paint_ms = 0;
static uint8_t s_phase = 0;

static const char *nodeName(uint8_t node) {
  switch (node) {
  case ISL_NODE_SAT_A:
    return "SAT-A";
  case ISL_NODE_SAT_B:
    return "SAT-B";
  case ISL_NODE_BROADCAST:
    return "ALL";
  default:
    return "????";
  }
}

static const char *eventName(uint8_t event) {
  switch (event) {
  case ISL_EVENT_RX:
    return "RX   ";
  case ISL_EVENT_TX:
    return "TX   ";
  case ISL_EVENT_RELAY:
    return "RELAY";
  case ISL_EVENT_DROP:
    return "DROP ";
  default:
    return "?????";
  }
}

/* The link as a line of dashes with one marker running along it, in the
 * direction of the last frame. Dead link: a broken line, no marker. */
static void paintLink(const char *colour, bool alive, bool to_the_right) {
  const uint8_t width = 21;
  char line[32];

  for (uint8_t i = 0; i < width; i++) {
    line[i] = alive ? '-' : ' ';
  }
  line[width] = '\0';

  if (alive) {
    const uint8_t pos = to_the_right ? (s_phase % width)
                                     : (width - 1 - (s_phase % width));
    line[pos] = to_the_right ? '>' : '<';
  } else {
    line[width / 2 - 1] = '/';
    line[width / 2 + 1] = '/';
  }

  Serial.printf("  [ %s%s%s ] %s((%s))%s [ %s%s%s ]\r\n",
                ANSI_BOLD, islRoleName(), ANSI_RESET, colour, line, ANSI_RESET,
                ANSI_BOLD, nodeName(islPeerId()), ANSI_RESET);
}

void islDashboardWorker(void) {
  const unsigned long now = millis();
  if (now - s_last_paint_ms < ISL_VIEW_INTERVAL_MS) {
    return;
  }
  s_last_paint_ms = now;
  s_phase++;

  const uint32_t age = islLastRxAgeMs();
  const bool ever_heard = (age != 0xFFFFFFFF);
  const bool alive = ever_heard && age < ISL_LINK_STALE_MS;
  const char *colour = !ever_heard ? ANSI_RED
                       : (age < ISL_LINK_FRESH_MS) ? ANSI_GREEN
                       : (age < ISL_LINK_STALE_MS) ? ANSI_YELLOW
                                                   : ANSI_RED;
  const char *state = !ever_heard ? "NO CONTACT"
                      : (age < ISL_LINK_FRESH_MS) ? "LINK UP"
                      : (age < ISL_LINK_STALE_MS) ? "LINK STALE"
                                                  : "LINK LOST";

  const isl_event_record_t *last = islLastEvent();
  const bool outbound = last->valid && (last->src == islNodeId());

  /* Home the cursor and clear, so the panel stays in place. */
  Serial.print("\033[H\033[2J");
  Serial.printf("%s== FLATSAT-ISL v%d.%d.%d ==%s  role %s  node 0x%02X  "
                "peer 0x%02X\r\n",
                ANSI_AMBER, ISL_FIRMWARE_MAJOR, ISL_FIRMWARE_MINOR,
                ISL_FIRMWARE_PATCH, ANSI_RESET, islRoleName(), islNodeId(),
                islPeerId());
  Serial.printf("%s   link %d MHz  sync 0x%02X  %d dBm  |  ground 918/916 MHz "
                "half duplex%s\r\n\r\n",
                ANSI_DIM, ISL_FREQ, ISL_SYNC_WORD, ISL_TX_POWER_DBM,
                ANSI_RESET);

  paintLink(colour, alive, outbound);

  if (ever_heard) {
    Serial.printf("        %s%s%s   last heard %lu.%lus ago   rssi %.1f dBm   "
                  "snr %.1f dB\r\n\r\n",
                  colour, state, ANSI_RESET, (unsigned long)(age / 1000U),
                  (unsigned long)((age % 1000U) / 100U), islLastRssi(),
                  islLastSnr());
  } else {
    Serial.printf("        %s%s%s   nothing heard from the peer yet\r\n\r\n",
                  colour, state, ANSI_RESET);
  }

  Serial.printf("  tx %-5u rx %-5u relay %-5u drop %-5u\r\n", islTxCount(),
                islRxCount(), islRelayCount(), islDropCount());
  Serial.printf("  beacons  sent %-5u heard %-5u   every %u ms\r\n",
                islBeaconTxCount(), islBeaconRxCount(),
                ISL_BEACON_INTERVAL_MS);

  if (last->valid) {
    Serial.printf("  last  %s%s%s  %s -> %s   ctr 0x%04X   ttl %u   hops ",
                  ANSI_CYAN, eventName(last->event), ANSI_RESET,
                  nodeName(last->src), nodeName(last->dst), last->counter,
                  last->ttl);
    if (last->hop_count == 0) {
      Serial.print("-");
    }
    for (uint8_t i = 0; i < last->hop_count; i++) {
      Serial.printf("%s%s", nodeName(last->hops[i]),
                    (i + 1 < last->hop_count) ? ">" : "");
    }
    Serial.printf("   %lums ago\r\n", (unsigned long)(now - last->when_ms));
  } else {
    Serial.println("  last  -- no frame on the link yet --");
  }

  Serial.printf("  peer counter 0x%04X %s(never checked -- see ATTACK 19)%s\r\n",
                islLastPeerCounter(), ANSI_DIM, ANSI_RESET);
  Serial.printf("\r\n%s  GS ))) 918 -> [ %s ] -- isl 914 --> [ %s ]%s\r\n",
                ANSI_DIM, islRoleName(), nodeName(islPeerId()), ANSI_RESET);
  Serial.printf("%s  Press M for the menu.%s\r\n", ANSI_DIM, ANSI_RESET);
}
