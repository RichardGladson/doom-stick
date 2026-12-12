/*
    doomBOX by Richard Gladson
    https://github.com/RichardGladson/doomBOX
    Copyright (c) 2026 Richard Gladson

    Licensed under the GNU General Public License v3.0
    https://www.gnu.org/licenses/gpl-3.0.html

    SPDX-License-Identifier: GPL-3.0-only
*/

/*
    doomBOX Superscanner
    Continuous multi-device scanner with presets
*/

#ifndef SUPERSCANNER_H
#define SUPERSCANNER_H

// Shared device-type enum used by both superscanner.cpp and signatures.h
enum SuperDeviceType {
  DEV_FLIPPER = 0,
  DEV_PINEAPPLE,
  DEV_PWNAGOTCHI,
  DEV_NYANBOX,
  DEV_AXON,
  DEV_MESHTASTIC,
  DEV_MESHCORE,
  DEV_SKIMMER,
  DEV_AIRTAG,
  DEV_SMARTTAG,
  DEV_TILE,
  DEV_RAYBAN,
  DEV_DRONE,
  DEV_FLOCK,
  // --- Phase 2 additions ---
  DEV_CAMERA,    // general consumer/commercial cameras (Wyze, Hikvision, Axis, Arlo, Blink, etc.)
  DEV_RING,      // Ring LLC specifically
  DEV_ALPR,      // automated license-plate readers
  DEV_RAVEN,     // gunshot-detection sensors (ShotSpotter/SoundThinking)
  // --- Phase 3+ addition ---
  DEV_FMDN,      // Google Find Hub + Chipolo (Find My Device Network)
  DEV_TYPE_COUNT
};

void superscannerSetup();
void superscannerLoop();
void superscannerCleanup();

#endif
