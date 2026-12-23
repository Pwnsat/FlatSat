/* - isl_logic.h : pure ISL logic, no Arduino / no radio, host-testable. */
#ifndef FIRMWARE_ISL_LOGIC_H
#define FIRMWARE_ISL_LOGIC_H
#include <stdint.h>
#include <stdbool.h>

/* Spread node_count beacons evenly across interval_ms so half-duplex
 * transmitters do not talk over each other. slot_index is this node's 0-based
 * position among the nodes. Returns the per-interval offset in ms. */
uint32_t islBeaconSlotOffset(uint8_t slot_index, uint8_t node_count,
                             uint32_t interval_ms);

/* Node id helpers. Logical ids run A=0x0A .. Z=0x23; 0x00 means unassigned
 * and 0xFF is broadcast. */
bool    islNodeIdValid(uint8_t node_id);
uint8_t islNodeIdFromLetter(char letter);  /* 'A'/'a' -> 0x0A; 0x00 if invalid */
char    islNodeIdToLetter(uint8_t node_id); /* 0x0A -> 'A'; '?' if invalid */

/* Relay decision: true when a received frame is for someone else (not us, not
 * broadcast) and is not a beacon. */
bool islShouldRelay(uint8_t dst, uint8_t self_node_id, bool is_beacon);

/* Duplicate-id guard: true when a received beacon carries our own logical id
 * but a different chip id -- another board impersonating or colliding with us. */
bool islIsDuplicateId(uint8_t beacon_node_id, uint64_t beacon_chip_id,
                      uint8_t self_node_id, uint64_t self_chip_id);

/* Watchdog decision for the ISL radio. Returns true when the radio looks
 * wedged and should be re-initialized. The two radios share the spi0 bus;
 * a bad read-back can leave the SX1262 stuck transmitting
 * errors or deaf, and only a re-init (or power cycle) recovers it.
 *   rx_age_ms            : ms since the last received ISL frame; UINT32_MAX = never.
 *   tx_fail_streak       : consecutive failed transmits.
 *   ms_since_last_reinit : ms since the last watchdog re-init (throttle).
 *   stall_ms             : rx silence that counts as a stall (0 disables).
 *   tx_fail_limit        : tx failures in a row that count as wedged (0 disables).
 *   cooldown_ms          : minimum gap between re-inits.
 * A radio that has never received (rx_age_ms == UINT32_MAX) is NOT a stall: a
 * board alone on the link has nothing to hear, so only tx failures flag it. */
bool islRadioLooksWedged(uint32_t rx_age_ms, uint16_t tx_fail_streak,
                         uint32_t ms_since_last_reinit, uint32_t stall_ms,
                         uint16_t tx_fail_limit, uint32_t cooldown_ms);
#endif // FIRMWARE_ISL_LOGIC_H
