/*  - worker.h
 *
 * firmware - By astrobyte 18/03/26.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
#ifndef FIRMWARE_WORKER_H
#define FIRMWARE_WORKER_H
#include <Arduino.h>

void telemetrySCWorker(void);
void telemetryRadioWorker(void);
void telemetryDashboardWorker(void);
void commandHandler(uint8_t *buffer, uint16_t buffer_len);
void commandHandlerRadio(uint8_t *buffer, uint16_t buffer_len);
void commandHandlerUSB(uint8_t *buffer, uint16_t buffer_len);
/* Inter-satellite link hooks (FlatSat-ISL line). isl.cpp calls these; it
 * never reaches into the telemetry statics itself. */
void commandHandlerISL(uint8_t *buffer, uint16_t buffer_len);
void islTelemetryForwardToGround(const uint8_t *packet, uint16_t packet_len);
void islTelemetryTransmitIslEvent(uint8_t event, uint8_t src, uint8_t dst,
                                  uint16_t counter, uint8_t ttl,
                                  uint8_t hop_count, uint8_t flags, float rssi,
                                  float snr);
#endif // FIRMWARE_WORKER_H
