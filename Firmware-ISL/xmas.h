/*  - xmas.h
 *
 * firmware - PWNSAT Christmas Edition 2026.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Seasonal console banner and the SANTA-1 delivery run (menu option 4).
 *
 * SANTA-1 is not a cosmetic animation: it originates a real telecommand on
 * this board, relays it to the peer over the inter-satellite link, and waits
 * for the peer's reply, timing the round trip from the link counters. Every
 * number it prints is read back from isl.h, never faked -- a demo that
 * prints invented telemetry teaches the audience to distrust the console.
 *
 * It is also attack 21 performed in the open: the peer executes a
 * telecommand that never passed the ground-station gate. See the debrief.
 */
#ifndef FIRMWARE_XMAS_H
#define FIRMWARE_XMAS_H
#include <Arduino.h>

/** @brief Seasonal boot/menu banner. Replaces the DEFCON Edition art. */
void xmasPrintBanner(void);

/** @brief Begin the SANTA-1 delivery run (console menu option 4). */
void xmasMissionStart(void);

/** @brief Drive the run while it waits for the peer. Call from the console
 *         worker; returns immediately when no run is in flight. */
void xmasMissionWorker(void);

/** @brief True while a run is waiting on the peer. */
bool xmasMissionActive(void);

/** @brief Undocumented console key '0'. Link health, dressed as a list. */
void xmasPrintNaughtyNice(void);

#endif // FIRMWARE_XMAS_H
