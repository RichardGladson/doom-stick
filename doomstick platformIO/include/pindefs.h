/*
    doomstick - subset of doomBOX by Richard Gladson
    Adapted for ESP32-C3 SuperMini + 0.96" OLED + BOOT-primary control
    https://github.com/RichardGladson/doomBOX
    Copyright (c) 2026 Richard Gladson

    Licensed under the GNU General Public License v3.0
    https://www.gnu.org/licenses/gpl-3.0.html

    SPDX-License-Identifier: GPL-3.0-only
*/
#ifndef PINDEFS_H
#define PINDEFS_H

// doomstick: ESP32-C3 SuperMini
// Display (I2C): SDA=5, SCL=7
// Primary input: BOOT (GPIO 0)
// Secondary: MOVE (6), SELECT (10)

// ---- Display (I2C) ----
#define OLED_SDA            5
#define OLED_SCL            7

// ---- Buttons ----
#define BUTTON_PIN_BOOT     0   // PRIMARY: single=MOVE, double=BACK, hold=SELECT
#define BUTTON_PIN_MOVE     6   // Secondary: cycle
#define BUTTON_PIN_SELECT   10  // Secondary: select / long-press exit

// Compatibility aliases used throughout original modules
#define BUTTON_PIN_UP       BUTTON_PIN_MOVE
#define BUTTON_PIN_DOWN     BUTTON_PIN_MOVE
#define BUTTON_PIN_CENTER   BUTTON_PIN_SELECT
#define BUTTON_PIN_LEFT     BUTTON_PIN_SELECT
#define BUTTON_PIN_RIGHT    BUTTON_PIN_SELECT

#define NEOPIXEL_PIN        -1

#endif // PINDEFS_H
