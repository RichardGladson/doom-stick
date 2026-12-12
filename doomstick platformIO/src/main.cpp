/*
    doomstick
    Hardware: ESP32-C3 SuperMini
              0.96" SSD1306 OLED in LANDSCAPE (128×64)
              Primary: BOOT (GPIO0) — single=next, double=back, hold=select
              Secondary: MOVE (GPIO6), SELECT (GPIO10)
              I2C: SDA=GPIO5, SCL=GPIO7

    Display pipeline: Simple Rendering Method
    (u8g2.clearBuffer → draw → u8g2.sendBuffer + optional mirror)
*/
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <esp_wifi.h>

#include "../include/pindefs.h"
#include "../include/sleep_manager.h"
#include "../include/display_mirror.h"
#include "../include/setting.h"
#include "../include/radio_manager.h"

#include "../include/beacon_spam.h"
#include "../include/deauth.h"
#include "../include/handshake_capture.h"
#include "../include/camera_deauther.h"
#include "../include/pwnagotchi_spam.h"
#include "../include/superscanner.h"

// Landscape: 128 wide × 64 tall
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

bool dangerousActionsEnabled = true;

// ---- sleep / activity stubs ----
unsigned long lastActivity = 0;

void updateLastActivity() {
  lastActivity = millis();
}

void updateSleepTimeout(unsigned long) {}
void wakeDisplay() {}
void checkIdle() {}

bool anyButtonPressed() {
  return digitalRead(BUTTON_PIN_MOVE) == LOW ||
         digitalRead(BUTTON_PIN_SELECT) == LOW ||
         digitalRead(BUTTON_PIN_BOOT) == LOW;
}

// ---- apps ----
struct AppEntry {
  const char* name;
  void (*setup)();
  void (*loop)();
  void (*cleanup)();
};

void cleanupWiFi() {
  esp_wifi_stop();
  esp_wifi_deinit();
}

AppEntry apps[] = {
  { "Beacon Spam",   beaconSpamSetup,       beaconSpamLoop,       cleanupWiFi },
  { "WiFi Deauth",   deauthSetup,           deauthLoop,           cleanupWiFi },
  { "SuperSniffer",  superscannerSetup,     superscannerLoop,     superscannerCleanup },
  { "Camera Deauth", cameraDeautherSetup,   cameraDeautherLoop,   cameraDeautherCleanup },
  { "PMKID/EAPOL",   handshakeCaptureSetup, handshakeCaptureLoop, cleanupWiFi },
  { "Pwnagotchi",    pwnagotchiSpamSetup,   pwnagotchiSpamLoop,   cleanupWiFi },
};
constexpr int APP_COUNT = sizeof(apps) / sizeof(apps[0]);

// Always start on first item
int selected = 0;
bool inApp = false;

// ---------------------------------------------------------------------------
// BOOT gesture engine (GPIO0) — millis() only, non-blocking
//
//   SINGLE  → next item / MOVE
//   DOUBLE  → back / exit app
//   HOLD    → select / launch (threshold = BOOT_HOLD_MS)
//
// While held, holdFill 0..100 is updated so the UI can show a progress bar.
// ---------------------------------------------------------------------------
enum BootGesture : uint8_t {
  BOOT_GESTURE_NONE = 0,
  BOOT_GESTURE_SINGLE,
  BOOT_GESTURE_DOUBLE,
  BOOT_GESTURE_HOLD
};

static const unsigned long BOOT_DEBOUNCE_MS = 30;
static const unsigned long BOOT_DOUBLE_MS   = 350;
static const unsigned long BOOT_HOLD_MS     = 700;   // long-press threshold

static bool          bootHoldFired     = false;
static bool          bootPendingSingle = false;
static unsigned long bootPressStart    = 0;
static unsigned long bootLastRelease   = 0;
static uint8_t       holdFill          = 0;   // 0–100 for progress UI

// Returns gesture that became ready this call; updates holdFill while pressed.
static BootGesture pollBootButton() {
  BootGesture result = BOOT_GESTURE_NONE;
  const unsigned long now = millis();
  const bool rawDown = digitalRead(BUTTON_PIN_BOOT) == LOW;

  static unsigned long lastEdgeMs = 0;
  static bool stableDown = false;

  if (rawDown != stableDown) {
    if (now - lastEdgeMs >= BOOT_DEBOUNCE_MS) {
      stableDown = rawDown;
      lastEdgeMs = now;

      if (stableDown) {
        bootPressStart = now;
        bootHoldFired  = false;
        holdFill       = 0;
      } else {
        const unsigned long held = now - bootPressStart;
        if (!bootHoldFired && held < BOOT_HOLD_MS) {
          if (bootPendingSingle && (now - bootLastRelease) < BOOT_DOUBLE_MS) {
            bootPendingSingle = false;
            result = BOOT_GESTURE_DOUBLE;
          } else {
            bootPendingSingle = true;
            bootLastRelease   = now;
          }
        }
        bootHoldFired = false;
        holdFill = 0;
      }
    }
  }

  if (stableDown && !bootHoldFired) {
    unsigned long held = now - bootPressStart;
    if (held >= BOOT_HOLD_MS) {
      bootHoldFired     = true;
      bootPendingSingle = false;
      holdFill          = 100;
      result            = BOOT_GESTURE_HOLD;
    } else {
      holdFill = (uint8_t)((held * 100UL) / BOOT_HOLD_MS);
    }
  }

  if (bootPendingSingle && (now - bootLastRelease) >= BOOT_DOUBLE_MS) {
    bootPendingSingle = false;
    if (result == BOOT_GESTURE_NONE) {
      result = BOOT_GESTURE_SINGLE;
    }
  }

  return result;
}

// Tiny hold progress bar + ms hint at bottom of screen (landscape 128×64)
static void drawHoldProgress() {
  if (holdFill == 0) return;

  // Track background
  u8g2.drawFrame(0, 60, 128, 4);
  // Fill
  int w = (holdFill * 126) / 100;
  if (w > 0) u8g2.drawBox(1, 61, w, 2);

  // Numeric hint: "hold 700ms" when starting to press
  if (holdFill < 100) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%ums", (unsigned)BOOT_HOLD_MS);
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(98, 59, buf);
  }
}

void drawMenu() {
  u8g2.clearBuffer();

  // Title bar
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(2, 10, "doomstick");
  u8g2.drawHLine(0, 12, 128);

  // Visible rows: 4 items fit comfortably in landscape
  const int visible = 4;
  int start = 0;
  if (selected >= visible) start = selected - visible + 1;
  if (start < 0) start = 0;
  if (start > APP_COUNT - visible) start = max(0, APP_COUNT - visible);

  u8g2.setFont(u8g2_font_6x12_tf);
  for (int i = 0; i < visible && (start + i) < APP_COUNT; i++) {
    int idx = start + i;
    int y = 24 + i * 11;
    if (idx == selected) {
      u8g2.drawBox(0, y - 9, 128, 11);
      u8g2.setDrawColor(0);
      u8g2.drawStr(4, y, apps[idx].name);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(4, y, apps[idx].name);
    }
  }

  // Footer: navigation hint (hidden while hold progress is active)
  if (holdFill == 0) {
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawHLine(0, 55, 128);
    u8g2.drawStr(2, 62, "BOOT: tap=next  hold=run  x2=back");
  } else {
    drawHoldProgress();
  }

  u8g2.sendBuffer();
  displayMirrorSend(u8g2);
}

void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(BUTTON_PIN_MOVE,   INPUT_PULLUP);
  pinMode(BUTTON_PIN_SELECT, INPUT_PULLUP);
  pinMode(BUTTON_PIN_BOOT,   INPUT_PULLUP);

  Wire.begin(OLED_SDA, OLED_SCL);
  u8g2.begin();
  u8g2.setContrast(200);

  // Splash
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x13_tf);
  u8g2.drawStr(28, 28, "doomstick");
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(22, 44, "BOOT = primary");
  u8g2.sendBuffer();
  delay(800);

  displayMirrorSetup();
  selected = 0;          // always start on first item
  inApp = false;
  updateLastActivity();
  drawMenu();
}

void loop() {
  static unsigned long lastMove = 0;
  static unsigned long lastSel  = 0;
  const unsigned long debounce = 220;

  bool moveNow = digitalRead(BUTTON_PIN_MOVE) == LOW;
  bool selNow  = digitalRead(BUTTON_PIN_SELECT) == LOW;

  BootGesture boot = pollBootButton();

  // Redraw menu when hold progress changes (live bar)
  static uint8_t lastHoldFill = 0;
  if (!inApp && holdFill != lastHoldFill) {
    lastHoldFill = holdFill;
    drawMenu();
  }

  if (!inApp) {
    // Secondary MOVE button
    if (moveNow && (millis() - lastMove > debounce)) {
      lastMove = millis();
      selected = (selected + 1) % APP_COUNT;
      updateLastActivity();
      drawMenu();
      while (digitalRead(BUTTON_PIN_MOVE) == LOW) delay(5);
    }

    // BOOT single → next
    if (boot == BOOT_GESTURE_SINGLE) {
      selected = (selected + 1) % APP_COUNT;
      updateLastActivity();
      drawMenu();
    }

    // SELECT button or BOOT hold → launch
    bool launch = false;
    if (selNow && (millis() - lastSel > debounce)) {
      lastSel = millis();
      while (digitalRead(BUTTON_PIN_SELECT) == LOW) delay(5);
      launch = true;
    }
    if (boot == BOOT_GESTURE_HOLD) {
      launch = true;
    }

    if (launch) {
      updateLastActivity();
      holdFill = 0;
      inApp = true;
      if (apps[selected].setup) apps[selected].setup();

      unsigned long holdStart = 0;
      while (inApp) {
        if (apps[selected].loop) apps[selected].loop();

        // Secondary: long SELECT exits
        if (digitalRead(BUTTON_PIN_SELECT) == LOW) {
          if (holdStart == 0) holdStart = millis();
          else if (millis() - holdStart > 1500) {
            if (apps[selected].cleanup) apps[selected].cleanup();
            inApp = false;
            while (digitalRead(BUTTON_PIN_SELECT) == LOW) delay(5);
            selected = selected; // keep position
            drawMenu();
            break;
          }
        } else {
          holdStart = 0;
        }

        // BOOT double → exit app
        BootGesture b = pollBootButton();
        if (b == BOOT_GESTURE_DOUBLE) {
          if (apps[selected].cleanup) apps[selected].cleanup();
          inApp = false;
          drawMenu();
          break;
        }

        delay(1);
      }
    }
  } else {
    if (boot == BOOT_GESTURE_DOUBLE) {
      if (apps[selected].cleanup) apps[selected].cleanup();
      inApp = false;
      drawMenu();
    }
  }
}
