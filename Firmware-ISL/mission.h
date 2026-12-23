/*  - mission.h
 *
 * firmware - By astrobyte 18/03/26.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
#ifndef FIRMWARE_MISSION_H
#define FIRMWARE_MISSION_H
#include <Arduino.h>

#define FIRMWARE_PATCH 0
#define FIRMWARE_MINOR 0
#define FIRMWARE_MAJOR 1

/* FlatSat-ISL is its own line: v1.0.0 of the ISL firmware, built from the
 * v1.0.3 baseline. The role (SAT-A or SAT-B) is fixed at build time by the
 * SAT_ROLE flag in platformio.ini; see isl.h for what the role decides. */
/* v2.0.0: one binary for the whole fleet (runtime NODE id, no -DSAT_ROLE_B),
 * N-node beacon slots, SANTA-1 solvable standalone, and the IDS event channel
 * (APID 0x20) ported from the v1.0.5 ground line. Supersedes the v1.1.0
 * Christmas Edition: seasonal banner, reordered menu and the SANTA-1 run. */
/* v2.0.1: the ISL_EVENT (APID 0x15) payload grew a flags byte (payload[11]),
 * so the IDS can tell a reply-flagged frame (attack 23) from normal inbound
 * traffic -- the two were identical on this channel before. */
#define ISL_FIRMWARE_PATCH 1
#define ISL_FIRMWARE_MINOR 0
#define ISL_FIRMWARE_MAJOR 2

#define MAX_PAYLOAD_CHUNK 128
#define SPACECRAFT_ID 0x01

#define SC_TM_ID_ACCE_X 0x01
#define SC_TM_ID_ACCE_Y 0x02
#define SC_TM_ID_ACCE_Z 0x03
#define SC_TM_ID_ACCE_TMP 0x04

#define SC_TM_ID_BME_TEMPERATURE 0x05
#define SC_TM_ID_BME_PRESSURE 0x06
#define SC_TM_ID_BME_ALTITUDE 0x07
#define SC_TM_ID_BME_HUMIDITY 0x08

#define SC_TM_ID_SIM_THRUSTER0 0x09
#define SC_TM_ID_SIM_THRUSTER1 0x0A

#define MISSION_MODE_SAFE 0x00
#define MISSION_MODE_NOMINAL 0x01
#define MISSION_MODE_PAYLOAD 0x02
#define MISSION_MODE_SCIENCE 0x03
#define MISSION_MODE_CONTINGENCY 0x04

#define MISSION_FLAG_BME_OK 0x01
#define MISSION_FLAG_ACC_OK 0x02
#define MISSION_FLAG_GPS_UART_OK 0x04
#define MISSION_FLAG_GPS_FIX 0x08
#define MISSION_FLAG_SECURE_LINK 0x10
#define MISSION_FLAG_PAYLOAD_ARMED 0x20
#define MISSION_FLAG_USB_DEBUG 0x40
#define MISSION_FLAG_GPS_NMEA_ACTIVE 0x80

#define GPS_STATUS_UART_OK 0x01
#define GPS_STATUS_CONNECTED 0x02
#define GPS_STATUS_NMEA_ACTIVE 0x04
#define GPS_STATUS_FIX_VALID 0x08
#define GPS_STATUS_TIME_VALID 0x10

#define GS_STATUS_MODE_ENABLED 0x01
#define GS_STATUS_GPS_VALID 0x02
#define GS_STATUS_WITHIN_RANGE 0x04
#define GS_STATUS_AUTH_ACTIVE 0x08
#define GS_STATUS_HANDSHAKE_PENDING 0x10
#define GS_STATUS_GATE_OPEN 0x20

/* APIDS TC */
// On Board Computer
#define SPP_APID_TC_PING 0x01
#define SPP_APID_TC_RESETC 0x02
#define SPP_APID_TC_SEND_FW 0x03
// EPS
#define SPP_APID_TC_SET_THRUSTER 0x04
// Communications
#define SPP_APID_TC_SET_BEACON_RATE 0x05
#define SPP_APID_TC_BROADCAST_MSG 0x06
#define SPP_APID_TC_FLASH 0x07
#define SPP_APID_TC_AES_CONFIG 0x0A
#define SPP_APID_TC_FLASH_READ 0x0B
#define SPP_APID_TC_GET_STATUS 0x0C
#define SPP_APID_TC_SET_MISSION_MODE 0x0D
#define SPP_APID_TC_GET_NAV 0x0E
#define SPP_APID_TC_GET_PAYLOAD_STATUS 0x0F
#define SPP_APID_TC_DEBUG_CONFIG 0x10
#define SPP_APID_TC_GS_MODE 0x11
#define SPP_APID_TC_GS_ACCESS 0x12
#define SPP_APID_TC_GS_STATUS 0x13
// Inter-satellite link (FlatSat-ISL line only)
#define SPP_APID_TC_ISL_RELAY 0x14
#define SPP_APID_TC_ISL_STATUS 0x15
// ATTACK 04 (GPS override demo): debug-only TC, handled only in the
// -DGPS_OVERRIDE_DEMO build. 0x16 is free here (0x14 is ISL_RELAY on this
// line), so it does not clash with the ISL relay path.
#define SPP_APID_TC_GPS_OVERRIDE 0x16
/* APIDS TM */
// On Board Computer
#define SPP_APID_TM_PING 0x01
#define SPP_APID_TM_RESETC 0x02
#define SPP_APID_TM_SEND_FW 0x03
// EPS
#define SPP_APID_TM_SET_THRUSTER 0x04
// Communications
#define SPP_APID_TM_SET_BEACON_RATE 0x05
#define SPP_APID_TM_BROADCAST_MSG 0x06
#define SPP_APID_TM_FLASH 0x07
#define SPP_APID_TM_SEND_TM 0x08
#define SPP_APID_TM_ERROR 0x09
#define SPP_APID_TM_AES_CONFIG 0x0A
#define SPP_APID_TM_FLASH_READ 0x0B
#define SPP_APID_TM_STATUS 0x0C
#define SPP_APID_TM_MISSION_MODE 0x0D
#define SPP_APID_TM_NAV 0x0E
#define SPP_APID_TM_PAYLOAD_STATUS 0x0F
#define SPP_APID_TM_DEBUG_CONFIG 0x10
#define SPP_APID_TM_GS_MODE 0x11
#define SPP_APID_TM_GS_ACCESS 0x12
#define SPP_APID_TM_GS_STATUS 0x13
// Inter-satellite link (FlatSat-ISL line only)
#define SPP_APID_TM_ISL_STATUS 0x14
#define SPP_APID_TM_ISL_EVENT 0x15
// IDS event channel (ported from v1.0.5; cleartext, USB only; see ids_events.h)
#define SPP_APID_TM_IDS_EVENT 0x20

/* What an ISL event reports. One event per frame, so the ground station can
 * draw the link and the relay path instead of guessing at it. */
#define ISL_EVENT_RX 0x00
#define ISL_EVENT_TX 0x01
#define ISL_EVENT_RELAY 0x02
#define ISL_EVENT_DROP 0x03

#endif // FIRMWARE_MISSION_H
