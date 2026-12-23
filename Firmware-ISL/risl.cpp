/*  - risl.cpp
 *
 * FlatSat-ISL v1.0.0 - radio1 as the inter-satellite link.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
#include "risl.h"
#include "led.h"
#include "pins.h"
#include <Arduino.h>
#include <RadioLib.h>
#include <SPI.h>

static SPIClassRP2040 spiRadio1(spi0, PIN_SPI_RADIO1_CIPO, PIN_RADIO1_NSS,
                                PIN_SPI_RADIO1_SCK, PIN_SPI_RADIO1_COPI);
SX1262 radioIsl = new Module(PIN_RADIO1_NSS, PIN_RADIO1_DIO1, PIN_RADIO1_RST,
                             PIN_RADIO1_BSY, spiRadio1);

static islPacketReceivedCb isl_recv_cb = NULL;

static volatile bool islReceivedFlag = false;
static volatile bool islInterruptEnabled = true;

static uint16_t isl_tx_fail_streak = 0;
uint16_t islRadioTxFailStreak(void) { return isl_tx_fail_streak; }
void islRadioResetTxFailStreak(void) { isl_tx_fail_streak = 0; }

static void log_line(const char *type, const char *msg) {
  Serial.printf("[%s] %s\r\n", type, msg);
}

static void isl_received_flag(void) {
  if (!islInterruptEnabled) {
    return;
  }
  islReceivedFlag = true;
}

void islRadioRegisterCb(islPacketReceivedCb recv_cb) { isl_recv_cb = recv_cb; }

bool islRadioConfigure(void) {
  // Called at boot and whenever the watchdog decides the ISL radio is wedged;
  // begin() reads back registers to confirm the chip is present. Returns false
  // when that read-back fails (CHIP_NOT_FOUND): the watchdog uses that to know
  // an in-place reinit did not take and to escalate to a full MCU reboot.
  spiRadio1.begin();

  // tcxoVoltage=0.0 for the same reason as the other two radios: these
  // modules use a plain XTAL, and RadioLib's 1.6V default waits forever for
  // a TCXO that is not there.
  int state = radioIsl.begin(434.0, 125.0, 9, 7,
                             RADIOLIB_SX126X_SYNC_WORD_PRIVATE, 10, 8, 0.0,
                             false);
  if (state != RADIOLIB_ERR_NONE) {
    log_line("ERROR", "ISL radio init failed");
    Serial.printf("Error: %d\r\n", state);
    return false;
  }
  radioIsl.setFrequency(ISL_FREQ);
  radioIsl.setBandwidth(ISL_BW);
  radioIsl.setSpreadingFactor(ISL_SF);
  radioIsl.setCodingRate(ISL_CR);
  radioIsl.setSyncWord(ISL_SYNC_WORD);
  radioIsl.setOutputPower(ISL_TX_POWER_DBM);
#ifdef ISL_RF_BOOST
  // TEST variant only: raise the PA current limit so the SX1262 can actually
  // reach +22 dBm, and turn on the receiver's boosted-gain mode for a few dB
  // more sensitivity on the weak B->A path. Both are no-ops in the stable build.
  radioIsl.setCurrentLimit(140.0);
  radioIsl.setRxBoostedGainMode(true);
#endif
  radioIsl.setRfSwitchPins(RADIOLIB_NC, PIN_RADIO1_ANT_SW);
  radioIsl.setPacketReceivedAction(isl_received_flag);
  radioIsl.explicitHeader();
  // CRC on, unlike the ground uplink: a corrupt ISL frame is noise, not an
  // exercise. Everything the ISL exercises are about is in the header the
  // firmware does not check, not in bit errors.
  radioIsl.setCRC(2);
  radioIsl.startReceive();
  Serial.printf("[INFO] ISL radio on %d MHz, sync 0x%02X, %d dBm\r\n", ISL_FREQ,
                ISL_SYNC_WORD, ISL_TX_POWER_DBM);
  return true;
}

void islRadioCheckPacketReceived(void) {
  if (!islReceivedFlag) {
    return;
  }
  islReceivedFlag = false;
  islInterruptEnabled = false;

  int recvLen = radioIsl.getPacketLength();
  if (recvLen > 0) {
    uint8_t frame[ISL_MAX_FRAME_BYTES];
    if (recvLen > (int)sizeof(frame)) {
      recvLen = sizeof(frame);
    }
    int state = radioIsl.readData(frame, recvLen);
    if (state == RADIOLIB_ERR_NONE) {
      if (isl_recv_cb != NULL) {
        isl_recv_cb(frame, recvLen, radioIsl.getRSSI(), radioIsl.getSNR());
      }
      ledBlink(4, LED_COLOR_GREEN);
    } else {
      Serial.printf("[WARN] ISL recv error: %d\r\n", state);
    }
  }

  radioIsl.startReceive();
  islInterruptEnabled = true;
}

bool islRadioTransmit(const uint8_t *buffer, uint16_t buffer_len) {
  // Half duplex: stop listening, send, go back to listening. Frames the peer
  // sends during this window are lost.
  islInterruptEnabled = false;
  int state = radioIsl.transmit((uint8_t *)buffer, buffer_len);
  radioIsl.startReceive();
  islInterruptEnabled = true;

  if (state != RADIOLIB_ERR_NONE) {
    isl_tx_fail_streak++;
    Serial.printf("[ERROR] ISL transmit error: %d (streak %u)\r\n", state,
                  isl_tx_fail_streak);
    ledBlink(4, LED_COLOR_RED);
    return false;
  }
  isl_tx_fail_streak = 0;
  ledBlink(4, LED_COLOR_WHITE);
  return true;
}
