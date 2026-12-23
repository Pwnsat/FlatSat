/*  - risl.h
 *
 * FlatSat-ISL v1.0.0 - radio1 as the inter-satellite link.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * In the v1.0.x line radio1 was the downlink transmitter. Here it belongs to
 * the ISL instead, half duplex: it sits in receive and only leaves it to put
 * a frame on the link. The ground link moves to radio0 (see rdownlink.cpp in
 * this folder), which is why that side becomes half duplex too.
 *
 * A separate channel and sync word keep the link off the ground frequencies:
 * neither the GS receiver nor the attack scripts for 00-07 see ISL traffic
 * unless they retune on purpose.
 */
#ifndef FIRMWARE_RISL_H
#define FIRMWARE_RISL_H
#include <Arduino.h>

#define ISL_FREQ (914)
#define ISL_BW (250)
#define ISL_SF (7)
#define ISL_CR (5)
/* Private sync word, distinct from the 0x12 both ground links use. */
#define ISL_SYNC_WORD (0x24)
/* Two boards on a desk. Low power keeps the link where the lab is. */
/* ISL TX power. The stable firmware keeps the low 2 dBm the bench was designed
 * around (boards must sit close). The rfboost TEST variant (-DISL_RF_BOOST)
 * raises it to the SX1262 maximum to widen the marginal B->A link budget. */
#ifdef ISL_RF_BOOST
#define ISL_TX_POWER_DBM (22)
#else
#define ISL_TX_POWER_DBM (2)
#endif
/* Longest frame the link accepts: ISL header + one SPP packet. */
#define ISL_MAX_FRAME_BYTES (255)

typedef void (*islPacketReceivedCb)(uint8_t *buffer, uint16_t buffer_len,
                                    float rssi, float snr);

bool islRadioConfigure(void);
void islRadioRegisterCb(islPacketReceivedCb recv_cb);
void islRadioCheckPacketReceived(void);
bool islRadioTransmit(const uint8_t *buffer, uint16_t buffer_len);

/* Consecutive failed transmits -- the watchdog's primary wedge signal
 * (reset to 0 on the first success). */
uint16_t islRadioTxFailStreak(void);
void islRadioResetTxFailStreak(void);
#endif // FIRMWARE_RISL_H
