/*  - rdownlink.cpp
 *
 * FlatSat-ISL v1.0.0 - the ground link, now half duplex on radio0.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * In the v1.0.x line each radio had one direction: radio0 listened to the
 * uplink on 918 MHz, radio1 transmitted the downlink on 916. The ISL needs a
 * radio of its own, so radio1 moves there (risl.cpp) and radio0 now does
 * both ground directions: it sits in receive on 918 and retunes to 916 only
 * for as long as a transmission takes.
 *
 * The cost is real and is part of what the line is for: while the board is
 * transmitting telemetry it is deaf to the uplink, so some telecommands sent
 * during a downlink burst are simply never heard. The plan measures that
 * against v1.0.5 rather than hiding it.
 *
 * The interface is unchanged on purpose -- worker.cpp calls the same four
 * functions as before, including the broadcast one with its frequency
 * argument, which keeps attack 02 working exactly as it does on the ground
 * line.
 */
#include "rdownlink.h"
#include "led.h"
#include "pins.h"
#include "ruplink.h"
#include <Arduino.h>
#include <RadioLib.h>
#include <SPI.h>

/* radio0 and its receive-interrupt gate live in ruplink.cpp. */
extern SX1262 radio0;
extern volatile bool enableInterruptRadio;

static void log_line(const char *type, const char *msg) {
  Serial.printf("[%s] %s\r\n", type, msg);
}

/** Retune to the downlink, transmit, and go straight back to listening. */
static bool groundTransmitAt(uint16_t frequency, uint8_t *buffer,
                             uint16_t buffer_len) {
  enableInterruptRadio = false;

  bool ok = true;
  if (radio0.setFrequency(frequency) != RADIOLIB_ERR_NONE) {
    log_line("ERROR", "Ground radio retune failed");
    ok = false;
  } else {
    radio0.setOutputPower(10);
    int state = radio0.transmit(buffer, buffer_len);
    if (state != RADIOLIB_ERR_NONE) {
      log_line("ERROR", "Ground radio transmit error");
      Serial.printf("Error: %d\r\n", state);
      ok = false;
    }
  }

  // Back to the uplink whatever happened: a board stuck on the downlink
  // frequency is a board that has lost the ground.
  radio0.setFrequency(UPLINK_FREQ);
  radio0.setOutputPower(22);
  radio0.startReceive();
  enableInterruptRadio = true;

  ledBlink(8, ok ? LED_COLOR_WHITE : LED_COLOR_RED);
  return ok;
}

void downlinkRadioConfigure(void) {
  // Nothing to configure: radio0 is already up from uplinkRadioConfigure(),
  // and radio1 belongs to the ISL now. Kept so firmware.ino and the ground
  // line stay the same shape.
  log_line("INFO", "Ground downlink shares radio0 (half duplex)");
}

bool downlinkRadioTransmit(uint8_t *buffer, uint16_t buffer_len) {
  return groundTransmitAt(DOWNLINK_FREQ, buffer, buffer_len);
}

bool downlinkRadioTransmitBroadcast(uint16_t frequency, uint8_t *buffer,
                                    uint16_t buffer_len) {
  // Still takes the frequency straight from the telecommand (attack 02).
  return groundTransmitAt(frequency, buffer, buffer_len);
}

void downlinkRadioTransmitNBlock(uint8_t *buffer, uint16_t buffer_len) {
  // Half duplex has no useful non-blocking send: the radio has to be back on
  // the uplink before the next telecommand arrives, so there is nothing to
  // do later. Callers that used this keep working, they just block briefly.
  (void)groundTransmitAt(DOWNLINK_FREQ, buffer, buffer_len);
}

void downlinkRadioCheckTransmition(void) {
  // Nothing to poll: transmission finishes inside groundTransmitAt().
}
