/*  - isl.cpp
 *
 * FlatSat-ISL v1.0.0 - inter-satellite link.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Where the link's deliberate vulnerabilities live. Four of the five ISL
 * exercises are things this file does not do:
 *
 *   ATTACK 18 - the source node id is believed. Nothing authenticates it, so
 *               any transmitter on 914 MHz with sync word 0x24 can claim to
 *               be the other satellite.
 *   ATTACK 19 - the frame counter is carried, logged and never compared
 *               against the last one seen, so a recorded frame replays.
 *   ATTACK 20 - a command that arrives over the ISL is executed without the
 *               ground-station gate the same command would meet on the
 *               uplink (see groundStationCommandAllowed() in worker.cpp).
 *   ATTACK 21 - the TTL is carried and never decremented or enforced, so a
 *               frame addressed to nobody in particular bounces between the
 *               two boards until the link is saturated.
 *   ATTACK 22 - the keep-alive announces the constellation in the clear:
 *               node ids, uptime and who is talking to whom, to anyone
 *               listening on the channel.
 *   ATTACK 23 - a frame marked as a reply is passed down to the ground as
 *               telemetry without checking that it came from the other
 *               satellite, or that it is telemetry at all.
 *
 * The honest parts -- the header layout, the hop list, the event telemetry --
 * exist so the ground station can draw what is happening, which is what makes
 * those four visible rather than mysterious.
 */
#include "isl.h"
#include "isl_logic.h"
#include "mission.h"
#include "nodeid.h"
#include "risl.h"
#include "spp.h"
#include "worker.h"
#include <Arduino.h>
#include <pico/unique_id.h>

/* v2.0.0: the node id is a runtime setting (nodeid.cpp, flash-backed), not a
 * build flag. -DSAT_ROLE_B and the two-binaries-per-role scheme are gone: one
 * firmware serves the whole fleet, and `NODE <letter>` assigns the id. An
 * unassigned board still works standalone under a provisional id, so a single
 * FlatSat is fully functional on its own. */
#define ISL_NODE_PROVISIONAL ISL_NODE_SAT_A

static uint8_t islSelfId(void) {
  return nodeIdIsAssigned() ? nodeIdGet() : ISL_NODE_PROVISIONAL;
}

/* The board's unique hardware id as a number. rp2040.getChipID() returns a
 * hex string; the duplicate-id guard and the keep-alive need it as bytes. */
static uint32_t islChipIdLo(void) {
  pico_unique_board_id_t uid;
  pico_get_unique_board_id(&uid);
  return ((uint32_t)uid.id[4] << 24) | ((uint32_t)uid.id[5] << 16) |
         ((uint32_t)uid.id[6] << 8) | (uint32_t)uid.id[7];
}

static uint16_t isl_tx_counter = 0;
static uint16_t isl_rx_count = 0;
static uint16_t isl_tx_count = 0;
static uint16_t isl_relay_count = 0;
static uint16_t isl_drop_count = 0;
static uint16_t isl_last_peer_counter = 0;
static uint16_t isl_beacon_rx = 0;
static uint16_t isl_beacon_tx = 0;
static unsigned long isl_last_beacon_ms = 0;
static unsigned long isl_last_rx_ms = 0;
static float isl_last_rssi = 0.0f;
static float isl_last_snr = 0.0f;

static bool isl_reply_route = false;
static uint8_t isl_reply_peer = ISL_NODE_BROADCAST;

/* Solo vs ISL. True only when a node id is assigned AND the ISL radio was
 * brought up. In solo mode (no node id) the ISL radio is never configured: spi0
 * is left entirely to the ground radio and the board emits no ISL beacons, so a
 * single board behaves exactly like the non-ISL firmware. */
static bool s_isl_active = false;

/* Watchdog: the two SX1262 share spi0. A corrupt read-back can
 * leave radioIsl wedged -- transmits failing with CHIP_NOT_FOUND, or deaf --
 * until a power cycle. These bound how long that is tolerated before the
 * radio is re-initialized in place. STALL/COOLDOWN in ms; FAIL_LIMIT in a row.
 * (Mirrored by the host tests in test/test_isl_logic.) */
#define ISL_WD_STALL_MS 20000UL
#define ISL_WD_TX_FAIL_LIMIT 3
#define ISL_WD_COOLDOWN_MS 10000UL
// When the in-place reinit keeps failing (begin() returns CHIP_NOT_FOUND), the
// spi0 bus is corrupt enough that only a full power cycle recovers it. After
// this many consecutive failed reinits, reboot the MCU -- an automatic
// equivalent of the manual power cycle, so a wedge self-heals without a human.
#define ISL_WD_REBOOT_FAIL_LIMIT 3
// The reinit's begin() can SUCCEED yet the radio stays deaf (rx never resumes):
// an in-place reinit is not enough, only a full reboot is. So also reboot when
// the radio has been silent this long despite the reinits -- keyed on rx age,
// not on begin() failing. Guarded by "heard at least once" below so an absent
// peer never triggers an endless reboot loop.
#define ISL_WD_REBOOT_STALL_MS 60000UL
#define ISL_RX_AGE_NEVER 0xFFFFFFFFUL
static unsigned long isl_last_reinit_ms = 0;
static uint16_t isl_reinit_count = 0;
static uint16_t isl_reinit_fail_streak = 0;

static isl_event_record_t isl_last_event = {0};

static void islRecordEvent(uint8_t event, uint8_t src, uint8_t dst,
                           uint16_t counter, uint8_t ttl, const uint8_t *hops,
                           uint8_t hop_count) {
  isl_last_event.event = event;
  isl_last_event.src = src;
  isl_last_event.dst = dst;
  isl_last_event.counter = counter;
  isl_last_event.ttl = ttl;
  isl_last_event.hop_count = (hop_count > ISL_MAX_HOPS) ? ISL_MAX_HOPS : hop_count;
  if (hops != NULL && isl_last_event.hop_count > 0) {
    memcpy(isl_last_event.hops, hops, isl_last_event.hop_count);
  }
  isl_last_event.when_ms = millis();
  isl_last_event.valid = true;
}

const isl_event_record_t *islLastEvent(void) { return &isl_last_event; }

uint8_t islNodeId(void) { return islSelfId(); }

const char *islRoleName(void) {
  static char name[6]; /* "SAT-A" */
  snprintf(name, sizeof(name), "SAT-%c", islNodeIdToLetter(islSelfId()));
  return name;
}

/* With N nodes there is no single "peer". Kept for the serial view / beacon
 * target: broadcast, so every neighbour hears the keep-alive. */
uint8_t islPeerId(void) { return ISL_NODE_BROADCAST; }

uint16_t islRxCount(void) { return isl_rx_count; }
uint16_t islTxCount(void) { return isl_tx_count; }
uint16_t islRelayCount(void) { return isl_relay_count; }
uint16_t islDropCount(void) { return isl_drop_count; }
uint16_t islLastPeerCounter(void) { return isl_last_peer_counter; }
uint16_t islBeaconRxCount(void) { return isl_beacon_rx; }
uint16_t islBeaconTxCount(void) { return isl_beacon_tx; }
float islLastRssi(void) { return isl_last_rssi; }
float islLastSnr(void) { return isl_last_snr; }

uint32_t islLastRxAgeMs(void) {
  if (isl_last_rx_ms == 0) {
    return 0xFFFFFFFF;
  }
  return (uint32_t)(millis() - isl_last_rx_ms);
}

bool islReplyRouteActive(void) { return isl_reply_route; }
uint8_t islReplyRoutePeer(void) { return isl_reply_peer; }

void islReplyRouteSet(bool active, uint8_t peer) {
  isl_reply_route = active;
  isl_reply_peer = peer;
}

static bool islParseFrame(const uint8_t *buffer, uint16_t len,
                          isl_frame_t *frame) {
  if (buffer == NULL || frame == NULL || len < ISL_HEADER_LEN) {
    return false;
  }
  frame->version = (buffer[0] >> 4) & 0x0F;
  frame->flags = buffer[0] & 0x0F;
  frame->src = buffer[1];
  frame->dst = buffer[2];
  frame->ttl = buffer[3];
  frame->counter = ((uint16_t)buffer[4] << 8) | buffer[5];
  frame->hop_count = buffer[6];

  if (frame->version != ISL_VERSION || frame->hop_count > ISL_MAX_HOPS) {
    return false;
  }
  const uint16_t header_total = ISL_HEADER_LEN + frame->hop_count;
  if (len <= header_total) {
    return false;
  }
  memcpy(frame->hops, &buffer[ISL_HEADER_LEN], frame->hop_count);
  frame->payload = &buffer[header_total];
  frame->payload_len = len - header_total;
  return true;
}

static uint16_t islBuildFrame(uint8_t *out, uint16_t out_len, uint8_t src,
                              uint8_t dst, uint8_t ttl, uint16_t counter,
                              uint8_t flags, const uint8_t *hops,
                              uint8_t hop_count, const uint8_t *payload,
                              uint16_t payload_len) {
  const uint16_t total = ISL_HEADER_LEN + hop_count + payload_len;
  if (out == NULL || total > out_len || hop_count > ISL_MAX_HOPS) {
    return 0;
  }
  out[0] = (uint8_t)((ISL_VERSION << 4) | (flags & 0x0F));
  out[1] = src;
  out[2] = dst;
  out[3] = ttl;
  out[4] = (uint8_t)(counter >> 8);
  out[5] = (uint8_t)(counter & 0xFF);
  out[6] = hop_count;
  out[7] = 0; /* reserved, keeps the header 8 bytes */
  if (hop_count > 0) {
    memcpy(&out[ISL_HEADER_LEN], hops, hop_count);
  }
  memcpy(&out[ISL_HEADER_LEN + hop_count], payload, payload_len);
  return total;
}

bool islSendPacket(uint8_t dst, uint8_t flags, const uint8_t *spp,
                   uint16_t spp_len) {
  uint8_t frame[ISL_MAX_FRAME_BYTES];
  uint8_t hops[1] = {islSelfId()};
  const uint16_t len =
      islBuildFrame(frame, sizeof(frame), islSelfId(), dst, ISL_DEFAULT_TTL,
                    ++isl_tx_counter, flags, hops, 1, spp, spp_len);
  if (len == 0) {
    isl_drop_count++;
    Serial.println("[WARN] ISL frame too long to send");
    return false;
  }
  Serial.printf("[ISL] tx -> 0x%02X flags 0x%X ctr 0x%04X payload %u B\r\n", dst,
                flags, isl_tx_counter, spp_len);
  if (!islRadioTransmit(frame, len)) {
    Serial.println("[ISL] tx failed");
    return false;
  }
  isl_tx_count++;
  islRecordEvent(ISL_EVENT_TX, islSelfId(), dst, isl_tx_counter,
                 ISL_DEFAULT_TTL, hops, 1);
  islTelemetryTransmitIslEvent(ISL_EVENT_TX, islSelfId(), dst, isl_tx_counter,
                               ISL_DEFAULT_TTL, 1, flags, 0.0f, 0.0f);
  return true;
}

static void islRelay(const isl_frame_t *frame) {
  uint8_t out[ISL_MAX_FRAME_BYTES];
  uint8_t hops[ISL_MAX_HOPS];
  uint8_t hop_count = frame->hop_count;

  memcpy(hops, frame->hops, hop_count);
  if (hop_count < ISL_MAX_HOPS) {
    hops[hop_count++] = islSelfId();
  }

  // ATTACK 21 -- the TTL travels on untouched. A correct relay would
  // decrement it here and drop the frame at zero; this one forwards whatever
  // it was given, so two boards relaying to each other never stop.
  const uint16_t len = islBuildFrame(
      out, sizeof(out), frame->src, frame->dst, frame->ttl, frame->counter,
      frame->flags | ISL_FLAG_RELAYED, hops, hop_count, frame->payload,
      frame->payload_len);
  if (len == 0) {
    isl_drop_count++;
    return;
  }
  if (islRadioTransmit(out, len)) {
    isl_relay_count++;
    islRecordEvent(ISL_EVENT_RELAY, frame->src, frame->dst, frame->counter,
                   frame->ttl, hops, hop_count);
    islTelemetryTransmitIslEvent(ISL_EVENT_RELAY, frame->src, frame->dst,
                                 frame->counter, frame->ttl, hop_count,
                                 frame->flags, 0.0f, 0.0f);
  }
}

/* The keep-alive. It carries this board's uptime, which is enough for the
 * other end to tell a live neighbour from a replayed recording -- if anyone
 * checked it, which is exactly what ATTACK 19 is about. No telemetry event
 * is emitted for beacons: one frame every few seconds would drown the ground
 * downlink in noise. The link state they keep fresh is reported by
 * SPP_APID_TM_ISL_STATUS when the ground asks.
 *
 * ATTACK 22 -- the beacon is the constellation announcing itself in the
 * clear, on a fixed channel, on a fixed cadence. Node ids, uptime and, over
 * a few minutes, which satellite answers which: enough to map the
 * constellation and time an injection, from a receiver that never transmits
 * and therefore never shows up anywhere. Nothing here is encrypted or
 * authenticated, and the cadence makes the traffic trivial to recognise.
 *
 * Mitigation: authenticate the link (a shared key and a MAC over the
 * header), keep the identifiers out of the clear, and randomise the cadence
 * so the pattern itself stops being a beacon. */
static void islSendBeacon(void) {
  uint8_t frame[ISL_MAX_FRAME_BYTES];
  uint8_t hops[1] = {islSelfId()};
  const uint32_t uptime_s = millis() / 1000U;
  // ATTACK 22 -- the keep-alive announces this board in the clear: uptime and,
  // now, the unique chip id. The chip id is what lets a neighbour tell two
  // boards sharing a logical id apart (the duplicate-id guard); carried
  // openly, it is also free reconnaissance for anyone listening.
  const uint32_t chip_lo = islChipIdLo();
  const uint8_t payload[8] = {
      (uint8_t)(uptime_s >> 24), (uint8_t)(uptime_s >> 16),
      (uint8_t)(uptime_s >> 8),  (uint8_t)uptime_s,
      (uint8_t)(chip_lo >> 24),  (uint8_t)(chip_lo >> 16),
      (uint8_t)(chip_lo >> 8),   (uint8_t)chip_lo};

  // Broadcast so every neighbour hears it, whatever its id.
  const uint16_t len = islBuildFrame(frame, sizeof(frame), islSelfId(),
                                     ISL_NODE_BROADCAST, 1, ++isl_tx_counter,
                                     ISL_FLAG_BEACON, hops, 1, payload,
                                     sizeof(payload));
  if (len == 0) {
    return;
  }
  if (islRadioTransmit(frame, len)) {
    isl_beacon_tx++;
  }
}

static void islFrameReceived(uint8_t *buffer, uint16_t len, float rssi,
                             float snr) {
  isl_frame_t frame;
  if (!islParseFrame(buffer, len, &frame)) {
    isl_drop_count++;
    Serial.println("[WARN] ISL frame malformed");
    return;
  }

  isl_rx_count++;
  isl_last_rx_ms = millis();
  isl_last_rssi = rssi;
  isl_last_snr = snr;

  // ATTACK 18 -- frame.src is taken at face value. There is no shared
  // secret, no signature and no challenge: whoever says "I am SAT-A" is
  // SAT-A as far as this board is concerned.
  //
  // ATTACK 19 -- the counter is recorded for telemetry and then forgotten.
  // Nothing compares it with the last one seen, so a frame captured off the
  // air works again, unchanged, for as long as the boards are up.
  isl_last_peer_counter = frame.counter;

  if (frame.flags & ISL_FLAG_BEACON) {
    // The neighbour saying "still here". It updates the link state and
    // nothing else: no event, no relay, no command.
    isl_beacon_rx++;
    if (frame.payload_len >= 8) {
      const uint32_t peer_chip =
          ((uint32_t)frame.payload[4] << 24) |
          ((uint32_t)frame.payload[5] << 16) |
          ((uint32_t)frame.payload[6] << 8) | (uint32_t)frame.payload[7];
      if (islIsDuplicateId(frame.src, peer_chip, islSelfId(), islChipIdLo())) {
        Serial.printf("[WARN] duplicate node id 0x%02X on the link -- two "
                      "boards share SAT-%c\r\n",
                      frame.src, islNodeIdToLetter(frame.src));
      }
    }
    return;
  }

  islRecordEvent(ISL_EVENT_RX, frame.src, frame.dst, frame.counter, frame.ttl,
                 frame.hops, frame.hop_count);
  islTelemetryTransmitIslEvent(ISL_EVENT_RX, frame.src, frame.dst,
                               frame.counter, frame.ttl, frame.hop_count,
                               frame.flags, rssi, snr);

  Serial.printf("[ISL] rx src 0x%02X dst 0x%02X flags 0x%X ttl %u hops %u "
                "payload %u B\r\n",
                frame.src, frame.dst, frame.flags, frame.ttl, frame.hop_count,
                frame.payload_len);

  if (frame.dst != islSelfId() && frame.dst != ISL_NODE_BROADCAST) {
    Serial.printf("[ISL] not for me (0x%02X), relaying\r\n", islSelfId());
    islRelay(&frame);
    return;
  }

  if (frame.flags & ISL_FLAG_REPLY) {
    Serial.println("[ISL] reply for the ground, forwarding down");
    // ATTACK 23 -- anything wearing the reply flag is passed to the ground
    // as telemetry. This board does not check that the frame came from the
    // satellite it relayed a command to, that a command was ever relayed,
    // or that the payload is telemetry at all: it copies the bytes into the
    // downlink. A transmitter on the ISL channel can therefore write
    // whatever it likes into the ground station's telemetry stream, with
    // this satellite's authority -- including status that contradicts what
    // the spacecraft is actually doing.
    //
    // Mitigation: a relayed reply is only a reply if it answers a request
    // this board sent, from the node it sent it to, within a window, and
    // carries the same authentication the link should have had in the first
    // place. Everything else is a frame from a stranger.
    islTelemetryForwardToGround(frame.payload, frame.payload_len);
    return;
  }

  // A telecommand for this board, arriving over the link. The reply route is
  // set first so whatever telemetry the command produces goes back over the
  // ISL instead of out of the ground downlink this board may not have.
  Serial.println("[ISL] telecommand for me, executing");
  islReplyRouteSet(true, frame.src);
  commandHandlerISL((uint8_t *)frame.payload, frame.payload_len);
  islReplyRouteSet(false, ISL_NODE_BROADCAST);
}

void islConfigure(void) {
  nodeIdBegin();
  if (!nodeIdIsAssigned()) {
    // SOLO mode: no node id assigned. Do NOT bring up the ISL radio at all --
    // leave spi0 to the ground radio and send no beacons, so one board is as
    // stable as the non-ISL firmware. Run 'NODE <A|B|...>' to join a
    // constellation; the board reboots to bring the ISL link up.
    s_isl_active = false;
    Serial.println("[INFO] SOLO mode: no node id -- ISL radio OFF. "
                   "Run 'NODE <A|B|...>' to join a constellation.");
    return;
  }
  islRadioConfigure();
  islRadioRegisterCb(islFrameReceived);
  s_isl_active = true;
  Serial.printf("[INFO] ISL role %s, node 0x%02X, peer 0x%02X\r\n",
                islRoleName(), islSelfId(), islPeerId());
}

bool islActive(void) { return s_isl_active; }

void islWorker(void) {
  if (!s_isl_active) {
    return;  // SOLO mode: the ISL radio was never configured, nothing to do.
  }
  islRadioCheckPacketReceived();

  // Watchdog. Re-initialize radioIsl in place when it looks wedged -- a run of
  // failed transmits, or a long rx silence after the link was up -- so a bus
  // collision no longer means "dead until the next power cycle". Throttled by
  // the cooldown so a genuinely absent peer is never mistaken for a wedge.
  const uint32_t isl_rx_age = islLastRxAgeMs();
  const unsigned long wd_now = millis();
  if (islRadioLooksWedged(isl_rx_age, islRadioTxFailStreak(),
                          (uint32_t)(wd_now - isl_last_reinit_ms),
                          ISL_WD_STALL_MS, ISL_WD_TX_FAIL_LIMIT,
                          ISL_WD_COOLDOWN_MS)) {
    isl_reinit_count++;
    Serial.printf("[WARN] ISL radio wedged (rx_age %lu ms, tx_fail %u) -- "
                  "reinit #%u\r\n",
                  (unsigned long)isl_rx_age, islRadioTxFailStreak(),
                  isl_reinit_count);
    const bool reinit_ok = islRadioConfigure();
    islRadioResetTxFailStreak();
    isl_last_reinit_ms = millis();

    // Two ways the wedge is unrecoverable in place:
    //  (a) begin() keeps failing -- the chip is unreachable over spi0; or
    //  (b) begin() succeeds yet rx never resumes -- the radio is still deaf.
    // (b) is the common case, so key the reboot on how long rx has been silent.
    // Only once the link has been up at least once this boot (rx_age != NEVER),
    // so an absent peer does not cause an endless reboot loop.
    const bool begin_unrecoverable =
        !reinit_ok && (++isl_reinit_fail_streak >= ISL_WD_REBOOT_FAIL_LIMIT);
    const bool deaf_too_long =
        isl_rx_age != ISL_RX_AGE_NEVER && isl_rx_age >= ISL_WD_REBOOT_STALL_MS;
    if (reinit_ok) {
      isl_reinit_fail_streak = 0;
    }
    if (begin_unrecoverable || deaf_too_long) {
      // An in-place reinit cannot clear this wedge; only a power cycle does.
      // Reboot the MCU so the link self-heals instead of staying dead until a
      // human unplugs the board.
      Serial.printf("[ERROR] ISL radio unrecoverable in place (rx_age %lu ms, "
                    "begin_ok %d) -- rebooting MCU\r\n",
                    (unsigned long)isl_rx_age, (int)reinit_ok);
      Serial.flush();
      delay(50);
      rp2040.reboot();
    }
  }

  // The radio is half duplex, so nodes must not beacon in step. v2.0.0 spreads
  // them across the interval by node-id slot (SAT-A at 0, SAT-B a third in, ...)
  // instead of the old SAT-A/SAT-B half-interval split.
  const uint8_t slot_index = (uint8_t)(islSelfId() - ISL_NODE_SAT_A);
  const unsigned long offset =
      islBeaconSlotOffset(slot_index, ISL_SLOT_COUNT, ISL_BEACON_INTERVAL_MS);
  const unsigned long now = millis();
  if (isl_last_beacon_ms == 0) {
    isl_last_beacon_ms = now + offset;
    return;
  }
  if ((long)(now - isl_last_beacon_ms) >= (long)ISL_BEACON_INTERVAL_MS) {
    isl_last_beacon_ms = now;
    islSendBeacon();
  }
}
