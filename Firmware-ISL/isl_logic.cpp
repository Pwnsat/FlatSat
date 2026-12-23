#include "isl_logic.h"

uint32_t islBeaconSlotOffset(uint8_t slot_index, uint8_t node_count,
                             uint32_t interval_ms) {
  if (node_count == 0) {
    return 0;
  }
  if (slot_index >= node_count) {
    slot_index = (uint8_t)(slot_index % node_count);
  }
  return (interval_ms / node_count) * slot_index;
}

bool islNodeIdValid(uint8_t node_id) {
  return node_id >= 0x0A && node_id <= 0x23;
}

uint8_t islNodeIdFromLetter(char letter) {
  if (letter >= 'a' && letter <= 'z') {
    letter = (char)(letter - ('a' - 'A'));
  }
  if (letter < 'A' || letter > 'Z') {
    return 0x00;
  }
  return (uint8_t)(0x0A + (letter - 'A'));
}

char islNodeIdToLetter(uint8_t node_id) {
  if (!islNodeIdValid(node_id)) {
    return '?';
  }
  return (char)('A' + (node_id - 0x0A));
}

bool islShouldRelay(uint8_t dst, uint8_t self_node_id, bool is_beacon) {
  if (is_beacon) {
    return false;
  }
  const uint8_t ISL_BROADCAST = 0xFF; /* mirrors ISL_NODE_BROADCAST in isl.h */
  return dst != self_node_id && dst != ISL_BROADCAST;
}

bool islIsDuplicateId(uint8_t beacon_node_id, uint64_t beacon_chip_id,
                      uint8_t self_node_id, uint64_t self_chip_id) {
  return beacon_node_id == self_node_id && beacon_chip_id != self_chip_id;
}

bool islRadioLooksWedged(uint32_t rx_age_ms, uint16_t tx_fail_streak,
                         uint32_t ms_since_last_reinit, uint32_t stall_ms,
                         uint16_t tx_fail_limit, uint32_t cooldown_ms) {
  /* Throttle: never re-init twice inside the cooldown, so a radio that stays
   * silent (a genuinely absent peer) does not get re-initialized on a loop. */
  if (ms_since_last_reinit < cooldown_ms) {
    return false;
  }
  const bool tx_wedged =
      tx_fail_limit != 0 && tx_fail_streak >= tx_fail_limit;
  /* UINT32_MAX means "never received": not a stall, just nobody to hear. */
  const bool rx_stalled =
      stall_ms != 0 && rx_age_ms != UINT32_MAX && rx_age_ms >= stall_ms;
  return tx_wedged || rx_stalled;
}
