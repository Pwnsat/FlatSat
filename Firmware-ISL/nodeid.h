/* - nodeid.h : node id persisted in flash (EEPROM), one logical id per board. */
#ifndef FIRMWARE_NODEID_H
#define FIRMWARE_NODEID_H
#include <stdint.h>
#include <stdbool.h>

#define NODEID_MAGIC 0x4E  /* 'N' */
#define NODEID_BLOB_LEN 3  /* magic, id, checksum */

/* Pure serialization, host-testable. */
void    nodeIdEncode(uint8_t node_id, uint8_t *blob);
uint8_t nodeIdDecode(const uint8_t *blob);  /* 0x00 if invalid */

/* Arduino glue (flash-backed). */
void    nodeIdBegin(void);            /* load from EEPROM at setup */
uint8_t nodeIdGet(void);              /* current id, or 0x00 if unassigned */
bool    nodeIdIsAssigned(void);
bool    nodeIdStore(uint8_t node_id); /* validate + persist; false if invalid */
void    nodeIdClear(void);            /* erase the stored id -> SOLO mode (ISL off) */
#endif // FIRMWARE_NODEID_H
