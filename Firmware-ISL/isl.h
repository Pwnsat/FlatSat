/*  - isl.h
 *
 * FlatSat-ISL v1.0.0 - inter-satellite link.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The ISL carries ordinary SPP packets between two FlatSats on radio1.
 * Every frame on the link is an ISL header followed by one complete SPP
 * packet, so both ends keep using the same telecommand and telemetry code
 * they use with the ground.
 *
 *   byte 0   version (high nibble) | flags (low nibble)
 *   byte 1   src   node id  (0x0A = SAT-A, 0x0B = SAT-B)
 *   byte 2   dst   node id  (0xFF = broadcast)
 *   byte 3   ttl   hops this frame may still take
 *   byte 4-5 counter, big endian, incremented by the originator
 *   byte 6   hop_count: how many node ids follow
 *   byte 7   inner length, high byte unused today (kept for alignment)
 *   byte 8.. hop_count node ids, then the inner SPP packet
 *
 * The header exists so the ground station can draw the link: who sent a
 * frame, to whom, how many hops it took and in what order. C3 gets the same
 * information as telemetry (SPP_APID_TM_ISL_EVENT), one event per frame.
 *
 * Four of the deliberate vulnerabilities of this firmware line live in how
 * this header is *not* checked -- see isl.cpp. The format itself is honest.
 */
#ifndef FIRMWARE_ISL_H
#define FIRMWARE_ISL_H
#include <Arduino.h>

#define ISL_VERSION 1
#define ISL_HEADER_LEN 8
#define ISL_MAX_HOPS 8
#define ISL_MAX_FRAME 255
#define ISL_DEFAULT_TTL 4

#define ISL_NODE_SAT_A 0x0A
#define ISL_NODE_SAT_B 0x0B
#define ISL_NODE_BROADCAST 0xFF

/* flags (low nibble of byte 0) */
#define ISL_FLAG_RELAYED 0x01 /* set by a node that forwarded the frame */
#define ISL_FLAG_REPLY 0x02   /* telemetry travelling back towards the GS */
#define ISL_FLAG_BEACON 0x04  /* keep-alive: the link itself, not traffic */

/* Each board announces itself on the link on this cadence, so "is the other
 * satellite there?" has an answer in the absence of traffic -- which is what
 * a real inter-satellite link does, and what makes a dead link visible as a
 * dead link rather than as silence. SAT-B offsets its turn by half the
 * interval so the two do not talk over each other on a half-duplex radio. */
#define ISL_BEACON_INTERVAL_MS 5000

/* v2.0.0: nodes spread their beacons across the interval by id slot instead of
 * the old "SAT-B at half interval". The slot count is the fleet size the
 * spacing is planned for; more boards than this still work (the modulo in
 * islBeaconSlotOffset keeps them in range) but may share a slot. */
#define ISL_SLOT_COUNT 3

typedef struct {
  uint8_t version;
  uint8_t flags;
  uint8_t src;
  uint8_t dst;
  uint8_t ttl;
  uint16_t counter;
  uint8_t hop_count;
  uint8_t hops[ISL_MAX_HOPS];
  const uint8_t *payload;
  uint16_t payload_len;
} isl_frame_t;

/** @brief This board's node id, fixed at build time by the role. */
uint8_t islNodeId(void);
const char *islRoleName(void);

/** @brief Wire the ISL radio and the frame handler. Call once at setup. */
void islConfigure(void);

/** @brief Called from loop(): drains anything the ISL radio received. */
void islWorker(void);

/** @brief True when ISL is active (a node id is assigned and the radio is up).
 *  False in solo mode, where the ISL radio is never configured. */
bool islActive(void);

/** @brief Wrap one SPP packet and put it on the link. */
bool islSendPacket(uint8_t dst, uint8_t flags, const uint8_t *spp,
                   uint16_t spp_len);

/** @brief Telemetry reply route: true while a command from the ISL is being
 *  answered, so the reply goes back the way it came instead of to the GS. */
bool islReplyRouteActive(void);
void islReplyRouteSet(bool active, uint8_t peer);
uint8_t islReplyRoutePeer(void);

/** @brief The other board's node id. */
uint8_t islPeerId(void);

/** @brief What happened last on the link, for the serial link view. */
typedef struct {
  uint8_t event;     /* ISL_EVENT_RX / TX / RELAY / DROP */
  uint8_t src;
  uint8_t dst;
  uint8_t ttl;
  uint8_t hop_count;
  uint8_t hops[ISL_MAX_HOPS];
  uint16_t counter;
  unsigned long when_ms;
  bool valid;
} isl_event_record_t;

const isl_event_record_t *islLastEvent(void);

/** @brief Live link view on the serial console (menu option 4). */
void islDashboardWorker(void);

/** @brief Link state, for SPP_APID_TM_ISL_STATUS. */
uint16_t islRxCount(void);
uint16_t islTxCount(void);
uint16_t islRelayCount(void);
uint16_t islDropCount(void);
uint16_t islBeaconRxCount(void);
uint16_t islBeaconTxCount(void);
uint32_t islLastRxAgeMs(void);
uint16_t islLastPeerCounter(void);
float islLastRssi(void);
float islLastSnr(void);
#endif // FIRMWARE_ISL_H
