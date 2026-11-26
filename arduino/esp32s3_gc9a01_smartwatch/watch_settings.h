/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/watch_settings.h
 * PROJECT: ChronoS3 — NVS-Persisted Watch, Timezone & OV2640 Camera Settings
 * ============================================================================
 * Settings persisted in ESP32-S3 Flash NVS ("chronos3"):
 *   0. Startup Audio   : ON / OFF  (I2S startup chime at power-on)
 *   1. Boot Animation  : ON / OFF  (Animated ST7789 boot splash screen)
 *   2. Default Menu    : GRID / LIST (Square 3x2 Tile Grid or Square Card List)
 *   3. Boot Screen     : CLOCK / MENU (Start on Watch Face or Main Menu)
 *   4. Watch Face      : CHRONO / ORBITAL / RADAR (Moved out of dial into Settings)
 *   5. Timezone        : AUTO (Local IP) / UTC / IST / EST / CST / MST / PST /
 *                        CET / GST / SGT / JST / AEST (NTP Clock Sync)
 *   6. Cam Photo Res   : SVGA(800) / XGA(1024) / SXGA(1280) / UXGA(1600) [OV2640]
 *   7. Cam Quality     : HIGH(Q6) / MED(Q10) / FAST(Q15) [OV2640 HW JPEG]
 *   8. Cam WhiteBal    : AUTO / SUNNY / CLOUDY / OFFICE / HOME [OV2640 AWB]
 *   9. Cam NightMode   : OFF / ON (OV2640 16x Gain Ceiling + AEC2 + Bright Boost)
 *  10. Test Boot Audio : Triggers I2S startup chime immediately
 */

#ifndef WATCH_SETTINGS_H
#define WATCH_SETTINGS_H

#include <Arduino.h>
#include <Preferences.h>
#include "rotary_input.h"

#define SETTINGS_ITEM_COUNT 12
#define TIMEZONE_PRESET_COUNT 12

enum DefaultMenuStyle : uint8_t {
  MENU_STYLE_GRID = 0,   // Modern 3x2 Square Tile Grid (native to 240x240 ST7789)
  MENU_STYLE_LIST = 1    // Compact Scrollable Square Card List
};

enum BootStartScreen : uint8_t {
  BOOT_TO_CLOCK = 0,     // Boot to Watch Face (Home)
  BOOT_TO_MENU  = 1      // Boot straight into Main Menu
};

enum Ov2640PhotoRes : uint8_t {
  CAM_RES_SVGA = 0,      // 800 x 600  (Fast)
  CAM_RES_XGA  = 1,      // 1024 x 768 (HD)
  CAM_RES_SXGA = 2,      // 1280 x 1024 (1.3MP Crisp Default)
  CAM_RES_UXGA = 3       // 1600 x 1200 (2.0MP Full OV2640 Max)
};

enum Ov2640JpegQualityPreset : uint8_t {
  CAM_QUAL_HIGH = 0,     // JPEG Quality 6  (Ultra-Sharp)
  CAM_QUAL_MED  = 1,     // JPEG Quality 10 (Balanced)
  CAM_QUAL_FAST = 2      // JPEG Quality 15 (Compact)
};

struct TimezonePreset {
  const char *label;     // Displayed in Settings pill
  const char *shortTag;  // Displayed on Watch Face
  int32_t     offsetSec; // Fixed UTC offset in seconds (ignored when index == 0 AUTO)
};

static const TimezonePreset kTimezonePresets[TIMEZONE_PRESET_COUNT] = {
  { "AUTO",     "LOC",  0      }, // 0: Auto-detect Local UTC offset via IP on WiFi connect
  { "UTC+0",    "UTC",  0      }, // 1: Coordinated Universal Time
  { "IST+5:30", "IST",  19800  }, // 2: India Standard Time (+05:30)
  { "EST-5",    "EST", -18000  }, // 3: US Eastern (-05:00)
  { "CST-6",    "CST", -21600  }, // 4: US Central (-06:00)
  { "MST-7",    "MST", -25200  }, // 5: US Mountain (-07:00)
  { "PST-8",    "PST", -28800  }, // 6: US Pacific (-08:00)
  { "CET+1",    "CET",  3600   }, // 7: Central European (+01:00)
  { "GST+4",    "GST",  14400  }, // 8: Gulf / Dubai (+04:00)
  { "SGT+8",    "SGT",  28800  }, // 9: Singapore / China (+08:00)
  { "JST+9",    "JST",  32400  }, // 10: Japan / Korea (+09:00)
  { "AEST+10",  "AEST", 36000  }  // 11: Australia Eastern (+10:00)
};

struct WatchSettings {
  bool    startupAudio;
  bool    bootAnimation;
  uint8_t defaultMenuStyle;
  uint8_t bootScreen;
  uint8_t watchFaceStyle;

  // NTP Clock Timezone (0=AUTO local IP offset, 1=UTC, 2=IST, etc.)
  uint8_t tzIndex;
  int32_t autoTzOffsetSec; // Last auto-detected local UTC offset cached in NVS

  // Dedicated OV2640 Sensor Enhancement Settings
  uint8_t camPhotoRes;     // 0=SVGA, 1=XGA, 2=SXGA, 3=UXGA
  uint8_t camJpegQual;     // 0=HIGH(Q6), 1=MED(Q10), 2=FAST(Q15)
  uint8_t camWbMode;       // 0=AUTO, 1=SUNNY, 2=CLOUDY, 3=OFFICE, 4=HOME
  bool    camNightBoost;   // false=Clean 4x Gain, true=Night 16x Gain + Bright Boost
};

static WatchSettings g_settings = {
  true,            // startupAudio = ON
  true,            // bootAnimation = ON
  MENU_STYLE_GRID, // defaultMenuStyle = Square 3x2 Grid
  BOOT_TO_CLOCK,   // bootScreen = Watch Face
  0,               // watchFaceStyle = Ultra Chrono
  0,               // tzIndex = AUTO (Local IP timezone; falls back to cached/UTC)
  0,               // autoTzOffsetSec = 0 until WiFi auto-detects local offset
  CAM_RES_SXGA,    // camPhotoRes = SXGA 1280x1024 (1.3MP)
  CAM_QUAL_HIGH,   // camJpegQual = HIGH (Q=6)
  0,               // camWbMode = AUTO
  false            // camNightBoost = OFF
};

static uint8_t g_settingsCursor = 0;

inline int32_t getActiveTimezoneOffsetSec() {
  uint8_t idx = g_settings.tzIndex % TIMEZONE_PRESET_COUNT;
  if (idx == 0) {
    return g_settings.autoTzOffsetSec;
  }
  return kTimezonePresets[idx].offsetSec;
}

inline const char *getActiveTimezoneShortTag() {
  uint8_t idx = g_settings.tzIndex % TIMEZONE_PRESET_COUNT;
  if (idx == 0) {
    return (g_settings.autoTzOffsetSec == 0) ? "UTC" : "LOC";
  }
  return kTimezonePresets[idx].shortTag;
}

inline const char *getActiveTimezoneLabel() {
  return kTimezonePresets[g_settings.tzIndex % TIMEZONE_PRESET_COUNT].label;
}

inline void loadWatchSettings() {
  Preferences prefs;
  if (prefs.begin("chronos3", true /* readOnly */)) {
    g_settings.startupAudio     = prefs.getBool("bootAudio", true);
    g_settings.bootAnimation    = prefs.getBool("bootAnim", true);
    g_settings.defaultMenuStyle = prefs.getUChar("menuStyle", MENU_STYLE_GRID) % 2;
    g_settings.bootScreen       = prefs.getUChar("bootScr", BOOT_TO_CLOCK) % 2;
    g_settings.watchFaceStyle   = prefs.getUChar("watchFace", 0) % 3;
    g_settings.tzIndex          = prefs.getUChar("tzIdx", 0) % TIMEZONE_PRESET_COUNT;
    g_settings.autoTzOffsetSec  = prefs.getInt("autoTzSec", 0);
    g_settings.camPhotoRes      = prefs.getUChar("camRes", CAM_RES_SXGA) % 4;
    g_settings.camJpegQual      = prefs.getUChar("camQual", CAM_QUAL_HIGH) % 3;
    g_settings.camWbMode        = prefs.getUChar("camWb", 0) % 5;
    g_settings.camNightBoost    = prefs.getBool("camNight", false);
    prefs.end();
  }
  Serial.printf("[SETTINGS] Loaded: Audio=%s Anim=%s Menu=%s Boot=%s Face=%u TZ=%s(%ld) OV2640[Res=%u Q=%u WB=%u Night=%u]\n",
                g_settings.startupAudio ? "ON" : "OFF",
                g_settings.bootAnimation ? "ON" : "OFF",
                g_settings.defaultMenuStyle == MENU_STYLE_GRID ? "GRID" : "LIST",
                g_settings.bootScreen == BOOT_TO_MENU ? "MENU" : "CLOCK",
                (unsigned)g_settings.watchFaceStyle,
                getActiveTimezoneLabel(),
                (long)getActiveTimezoneOffsetSec(),
                (unsigned)g_settings.camPhotoRes,
                (unsigned)g_settings.camJpegQual,
                (unsigned)g_settings.camWbMode,
                (unsigned)g_settings.camNightBoost);
}

inline void saveWatchSettings() {
  Preferences prefs;
  if (prefs.begin("chronos3", false /* readWrite */)) {
    prefs.putBool("bootAudio", g_settings.startupAudio);
    prefs.putBool("bootAnim", g_settings.bootAnimation);
    prefs.putUChar("menuStyle", g_settings.defaultMenuStyle);
    prefs.putUChar("bootScr", g_settings.bootScreen);
    prefs.putUChar("watchFace", g_settings.watchFaceStyle);
    prefs.putUChar("tzIdx", g_settings.tzIndex);
    prefs.putInt("autoTzSec", g_settings.autoTzOffsetSec);
    prefs.putUChar("camRes", g_settings.camPhotoRes);
    prefs.putUChar("camQual", g_settings.camJpegQual);
    prefs.putUChar("camWb", g_settings.camWbMode);
    prefs.putBool("camNight", g_settings.camNightBoost);
    prefs.end();
  }
}

inline void saveAutoTimezoneOffset(int32_t offsetSec) {
  // Sanity-clamp UTC offset to valid earth range [-12h .. +14h]
  if (offsetSec < -43200 || offsetSec > 50400) return;
  g_settings.autoTzOffsetSec = offsetSec;
  Preferences prefs;
  if (prefs.begin("chronos3", false /* readWrite */)) {
    prefs.putInt("autoTzSec", offsetSec);
    prefs.end();
  }
}

/**
 * Handles 2x2 Matrix button input on SCREEN_SETTINGS.
 * Returns true if caller should exit back to SCREEN_MENU.
 */
inline bool handleSettingsRotaryEvent(
  RotaryEvent evt,
  uint8_t &watchFaceOut,
  bool &testAudioRequestedOut,
  bool &camSettingsChangedOut,
  bool &tzChangedOut,
  bool &openUsbReaderOut
) {
  testAudioRequestedOut = false;
  camSettingsChangedOut = false;
  tzChangedOut          = false;
  openUsbReaderOut      = false;

  if (evt == EVT_DOUBLE_CLICK) {
    return true;
  }
  if (evt == EVT_CW) {
    g_settingsCursor = (uint8_t)((g_settingsCursor + 1) % SETTINGS_ITEM_COUNT);
    return false;
  }
  if (evt == EVT_CCW) {
    g_settingsCursor = (uint8_t)((g_settingsCursor + SETTINGS_ITEM_COUNT - 1) % SETTINGS_ITEM_COUNT);
    return false;
  }
  if (evt == EVT_SINGLE_CLICK) {
    switch (g_settingsCursor) {
      case 0:
        openUsbReaderOut = true;
        break;
      case 1:
        g_settings.startupAudio = !g_settings.startupAudio;
        saveWatchSettings();
        break;
      case 2:
        g_settings.bootAnimation = !g_settings.bootAnimation;
        saveWatchSettings();
        break;
      case 3:
        g_settings.defaultMenuStyle = (uint8_t)((g_settings.defaultMenuStyle + 1) % 2);
        saveWatchSettings();
        break;
      case 4:
        g_settings.bootScreen = (uint8_t)((g_settings.bootScreen + 1) % 2);
        saveWatchSettings();
        break;
      case 5:
        g_settings.watchFaceStyle = (uint8_t)((g_settings.watchFaceStyle + 1) % 3);
        watchFaceOut = g_settings.watchFaceStyle;
        saveWatchSettings();
        break;
      case 6:
        g_settings.tzIndex = (uint8_t)((g_settings.tzIndex + 1) % TIMEZONE_PRESET_COUNT);
        tzChangedOut = true;
        saveWatchSettings();
        break;
      case 7:
        g_settings.camPhotoRes = (uint8_t)((g_settings.camPhotoRes + 1) % 4);
        camSettingsChangedOut = true;
        saveWatchSettings();
        break;
      case 8:
        g_settings.camJpegQual = (uint8_t)((g_settings.camJpegQual + 1) % 3);
        camSettingsChangedOut = true;
        saveWatchSettings();
        break;
      case 9:
        g_settings.camWbMode = (uint8_t)((g_settings.camWbMode + 1) % 5);
        camSettingsChangedOut = true;
        saveWatchSettings();
        break;
      case 10:
        g_settings.camNightBoost = !g_settings.camNightBoost;
        camSettingsChangedOut = true;
        saveWatchSettings();
        break;
      case 11:
        testAudioRequestedOut = true;
        break;
    }
  }
  return false;
}

#endif // WATCH_SETTINGS_H
