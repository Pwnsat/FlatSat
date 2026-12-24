#include "nodeid.h"
#include "isl_logic.h"

static uint8_t nodeIdChecksum(uint8_t magic, uint8_t id) {
  return (uint8_t)(magic ^ id ^ 0x5A);
}

void nodeIdEncode(uint8_t node_id, uint8_t *blob) {
  blob[0] = NODEID_MAGIC;
  blob[1] = node_id;
  blob[2] = nodeIdChecksum(NODEID_MAGIC, node_id);
}

uint8_t nodeIdDecode(const uint8_t *blob) {
  if (blob[0] != NODEID_MAGIC) {
    return 0x00;
  }
  if (blob[2] != nodeIdChecksum(blob[0], blob[1])) {
    return 0x00;
  }
  if (!islNodeIdValid(blob[1])) {
    return 0x00;
  }
  return blob[1];
}

#ifdef ARDUINO
#include <Arduino.h>
#include <EEPROM.h>

#define NODEID_EEPROM_BASE 0 /* first bytes of the emulated EEPROM */
static uint8_t s_node_id = 0x00;

void nodeIdBegin(void) {
  EEPROM.begin(256);
  uint8_t blob[NODEID_BLOB_LEN];
  for (uint8_t i = 0; i < NODEID_BLOB_LEN; i++) {
    blob[i] = EEPROM.read(NODEID_EEPROM_BASE + i);
  }
  s_node_id = nodeIdDecode(blob);
}

uint8_t nodeIdGet(void) { return s_node_id; }
bool nodeIdIsAssigned(void) { return s_node_id != 0x00; }

bool nodeIdStore(uint8_t node_id) {
  if (!islNodeIdValid(node_id)) {
    return false;
  }
  uint8_t blob[NODEID_BLOB_LEN];
  nodeIdEncode(node_id, blob);
  for (uint8_t i = 0; i < NODEID_BLOB_LEN; i++) {
    EEPROM.write(NODEID_EEPROM_BASE + i, blob[i]);
  }
  EEPROM.commit();
  s_node_id = node_id;
  return true;
}

void nodeIdClear(void) {
  /* Invalidate the stored blob so the board comes up unassigned -> SOLO mode
   * (the ISL radio is never configured). */
  for (uint8_t i = 0; i < NODEID_BLOB_LEN; i++) {
    EEPROM.write(NODEID_EEPROM_BASE + i, 0xFF);
  }
  EEPROM.commit();
  s_node_id = 0x00;
}
#endif // ARDUINO
