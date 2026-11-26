/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/rotary_input.h
 * PROJECT: ChronoS3 — 2x2 Button Matrix Keypad Driver (UP, DOWN, OK, MENU)
 * ============================================================================
 * Hardware Wiring (2x2 Matrix):
 *   - Row 1    : GPIO 2
 *   - Row 2    : GPIO 14
 *   - Column 1 : GPIO 41 (INPUT_PULLUP)
 *   - Column 2 : GPIO 42 (INPUT_PULLUP)
 *
 * Matrix Button Mapping:
 *   - [Row 1, Col 1] (GPIO 2  + GPIO 41) -> UP          (EVT_CCW / Previous)
 *   - [Row 1, Col 2] (GPIO 2  + GPIO 42) -> DOWN        (EVT_CW  / Next)
 *   - [Row 2, Col 1] (GPIO 14 + GPIO 41) -> OK / SELECT (EVT_SINGLE_CLICK)
 *   - [Row 2, Col 2] (GPIO 14 + GPIO 42) -> MENU / BACK (EVT_DOUBLE_CLICK; Hold >= 500ms = EVT_LONG_PRESS Home)
 */

#ifndef ROTARY_INPUT_H
#define ROTARY_INPUT_H

#include <Arduino.h>
#include "pin_config.h"

enum WatchScreen {
  SCREEN_HOME = 0,
  SCREEN_MENU,
  SCREEN_CAMERA,
  SCREEN_GALLERY,
  SCREEN_MUSIC,
  SCREEN_RADIO,
  SCREEN_WIFI,
  SCREEN_GAMES,
  SCREEN_SETTINGS,
  SCREEN_USB_DRIVE
};

enum RotaryEvent {
  EVT_NONE = 0,
  EVT_CW,            // Mapped to Matrix Key: DOWN (Next / +1)
  EVT_CCW,           // Mapped to Matrix Key: UP   (Prev / -1)
  EVT_SINGLE_CLICK,  // Mapped to Matrix Key: OK / SELECT
  EVT_DOUBLE_CLICK,  // Mapped to Matrix Key: MENU / BACK
  EVT_LONG_PRESS,    // Mapped to Matrix Key: Hold MENU / BACK >= 500ms -> Go Home
  EVT_CAM_BUTTON     // Dedicated GPIO 0 Button (GND -> GPIO 0): Open Camera / Snap Photo
};

enum MatrixKeyId {
  MKEY_NONE = -1,
  MKEY_UP   = 0,  // Row 1 (GPIO 2),  Col 1 (GPIO 41)
  MKEY_DOWN = 1,  // Row 1 (GPIO 2),  Col 2 (GPIO 42)
  MKEY_OK   = 2,  // Row 2 (GPIO 14), Col 1 (GPIO 41)
  MKEY_MENU = 3   // Row 2 (GPIO 14), Col 2 (GPIO 42)
};

static const uint8_t kMatrixRowPins[2] = { MATRIX_ROW1_PIN, MATRIX_ROW2_PIN };
static const uint8_t kMatrixColPins[2] = { MATRIX_COL1_PIN, MATRIX_COL2_PIN };

static bool     g_keyStablePressed[4]  = { false, false, false, false };
static bool     g_keyLastRaw[4]        = { false, false, false, false };
static uint32_t g_keyLastChangeMs[4]   = { 0, 0, 0, 0 };
static uint32_t g_keyPressStartMs[4]   = { 0, 0, 0, 0 };
static uint32_t g_keyLastRepeatMs[4]   = { 0, 0, 0, 0 };
static bool     g_menuLongHandled      = false;
static uint32_t g_screenChangeLockoutUntilMs = 0;

// Dedicated GPIO 0 Camera / Shutter button debounce state (Active-LOW to GND)
static bool     g_camBtnStablePressed  = false;
static bool     g_camBtnLastRaw        = false;
static uint32_t g_camBtnLastChangeMs   = 0;

/**
 * Initializes the 2x2 Button Matrix GPIOs + Dedicated GPIO 0 Camera Button:
 * - Rows (GPIO 2, GPIO 14) idle HIGH (open-drain style scanning)
 * - Columns (GPIO 41, GPIO 42) use internal pull-ups (INPUT_PULLUP)
 * - GPIO 0 Camera Button wired between GPIO 0 and GND uses INPUT_PULLUP (Active-LOW)
 */
inline void initRotarySwitch() {
  for (uint8_t r = 0; r < 2; r++) {
    pinMode(kMatrixRowPins[r], OUTPUT);
    digitalWrite(kMatrixRowPins[r], HIGH);
  }
  for (uint8_t c = 0; c < 2; c++) {
    pinMode(kMatrixColPins[c], INPUT_PULLUP);
  }
#if (CAM_BUTTON_PIN >= 0)
  pinMode(CAM_BUTTON_PIN, INPUT_PULLUP);
  g_camBtnLastRaw       = (digitalRead(CAM_BUTTON_PIN) == LOW);
  g_camBtnStablePressed = g_camBtnLastRaw;
  g_camBtnLastChangeMs  = millis();
#endif
}

/**
 * Scans the physical 2x2 matrix by pulling one row LOW at a time and reading
 * Column 1 (GPIO 41) and Column 2 (GPIO 42).
 */
inline void scanMatrixRawState(bool outPressed[4]) {
  for (uint8_t r = 0; r < 2; r++) {
    // Drive active row LOW, keep other row HIGH
    digitalWrite(kMatrixRowPins[r], LOW);
    delayMicroseconds(25); // Allow column capacitance to settle

    for (uint8_t c = 0; c < 2; c++) {
      uint8_t keyIdx = r * 2 + c;
      outPressed[keyIdx] = (digitalRead(kMatrixColPins[c]) == LOW);
    }

    // Restore row HIGH
    digitalWrite(kMatrixRowPins[r], HIGH);
  }
}

/**
 * Polls the 2x2 Button Matrix Keypad with 18ms per-key debounce,
 * auto-repeat on UP/DOWN keys, instant OK/SELECT press, and MENU/BACK press
 * (plus 500ms hold on MENU/BACK for EVT_LONG_PRESS to jump straight to HOME).
 */
inline RotaryEvent pollRotarySwitch(bool /*instantSingleClick*/ = true) {
  uint32_t nowMs = millis();

  bool rawPressed[4];
  scanMatrixRawState(rawPressed);
#if (CAM_BUTTON_PIN >= 0)
  bool camRaw = (digitalRead(CAM_BUTTON_PIN) == LOW);
#else
  bool camRaw = false;
#endif

  // Post-screen-change lockout window (180ms) so button release bounce never re-triggers
  if ((int32_t)(g_screenChangeLockoutUntilMs - nowMs) > 0) {
    for (uint8_t k = 0; k < 4; k++) {
      g_keyLastRaw[k]       = rawPressed[k];
      g_keyStablePressed[k] = rawPressed[k];
      g_keyLastChangeMs[k]  = nowMs;
    }
    g_camBtnLastRaw       = camRaw;
    g_camBtnStablePressed = camRaw;
    g_camBtnLastChangeMs  = nowMs;
    return EVT_NONE;
  }

#if (CAM_BUTTON_PIN >= 0)
  // Dedicated GPIO 0 Camera / Shutter Button (Active-LOW to GND)
  if (camRaw != g_camBtnLastRaw) {
    g_camBtnLastRaw      = camRaw;
    g_camBtnLastChangeMs = nowMs;
  }
  if ((nowMs - g_camBtnLastChangeMs) >= KEY_DEBOUNCE_MS) {
    if (camRaw != g_camBtnStablePressed) {
      g_camBtnStablePressed = camRaw;
      if (g_camBtnStablePressed) {
        return EVT_CAM_BUTTON;
      }
    }
  }
#endif

  for (uint8_t k = 0; k < 4; k++) {
    if (rawPressed[k] != g_keyLastRaw[k]) {
      g_keyLastRaw[k]      = rawPressed[k];
      g_keyLastChangeMs[k] = nowMs;
    }

    if ((nowMs - g_keyLastChangeMs[k]) >= KEY_DEBOUNCE_MS) {
      if (rawPressed[k] != g_keyStablePressed[k]) {
        g_keyStablePressed[k] = rawPressed[k];

        if (g_keyStablePressed[k]) {
          // Key Newly Pressed Down
          g_keyPressStartMs[k] = nowMs;
          g_keyLastRepeatMs[k] = nowMs;

          if (k == MKEY_UP) {
            return EVT_CCW;
          }
          if (k == MKEY_DOWN) {
            return EVT_CW;
          }
          if (k == MKEY_OK) {
            return EVT_SINGLE_CLICK;
          }
          if (k == MKEY_MENU) {
            g_menuLongHandled = false;
            return EVT_DOUBLE_CLICK;
          }
        } else {
          // Key Released
          if (k == MKEY_MENU) {
            g_menuLongHandled = false;
          }
        }
      }
    }

    // Auto-repeat when holding UP or DOWN (great for scrolling lists or steering games)
    if (g_keyStablePressed[k] && (k == MKEY_UP || k == MKEY_DOWN)) {
      if ((nowMs - g_keyPressStartMs[k]) >= KEY_REPEAT_DELAY_MS &&
          (nowMs - g_keyLastRepeatMs[k]) >= KEY_REPEAT_RATE_MS) {
        g_keyLastRepeatMs[k] = nowMs;
        return (k == MKEY_UP) ? EVT_CCW : EVT_CW;
      }
    }

    // Long-press on MENU key (>= 500ms hold) jumps immediately to HOME screen
    if (k == MKEY_MENU && g_keyStablePressed[MKEY_MENU] && !g_menuLongHandled) {
      if ((nowMs - g_keyPressStartMs[MKEY_MENU]) >= KEY_LONG_PRESS_MS) {
        g_menuLongHandled = true;
        return EVT_LONG_PRESS;
      }
    }
  }

  return EVT_NONE;
}

inline void clearRotaryAfterScreenChange() {
  uint32_t nowMs = millis();
  g_screenChangeLockoutUntilMs = nowMs + 180u;
}

#endif // ROTARY_INPUT_H
