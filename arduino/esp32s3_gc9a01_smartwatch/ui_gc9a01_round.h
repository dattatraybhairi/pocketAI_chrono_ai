/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/ui_gc9a01_round.h
 * PROJECT: ChronoS3 — 240x240 Square ST7789 UI, Icons, Watch Faces & Games
 * ============================================================================
 * Features:
 *  - Crisp 240x240 Square ST7789 HUD Frame with corner L-brackets & ruler ticks
 *  - Detailed vector logos/icons inside all 7 Menu items
 *  - 3 Animated Watch Faces (Ultra Chrono, Cyber Orbital, Radar Telemetry)
 *  - 4-Game 2x2 Button Matrix Arcade Suite (Orbit Breaker, Radar Defense,
 *    Cyber Tunnel, Flappy Bird) controlled via UP, DOWN, OK, and MENU keys
 */

#ifndef UI_GC9A01_ROUND_H
#define UI_GC9A01_ROUND_H

#include <Arduino.h>
#include <WiFi.h>
#include <Arduino_GFX_Library.h>
#include <math.h>
#include "pin_config.h"
#include "rotary_input.h"
#include "camera_handycam.h"
#include "sd_gallery.h"
#include "usb_sd_reader.h"
#include "ai_vision_speaker.h"
#include "music_player.h"
#include "wifi_manager.h"
#include "wifi_radio.h"
#include "watch_settings.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#define MENU_ITEM_COUNT 7

static const char *kMenuLabels[MENU_ITEM_COUNT] = {
  "HandyCam", "SD Gallery", "I2S Music", "WiFi Radio", "WiFi Scan", "Games", "Settings"
};

static const char *kMenuShortLabels[MENU_ITEM_COUNT] = {
  "Camera", "Gallery", "Music", "Radio", "WiFi", "Games", "Settings"
};

static const char *kMenuSubtitles[MENU_ITEM_COUNT] = {
  "OV2640 2MP Cam", "/DCIM Photos", "MP3 & WAV Audio",
  "Radio Garden MP3", "2.4GHz Scan/Join", "4-Game Arcade", "USB, NTP & Cam"
};

static const uint16_t kMenuColors[MENU_ITEM_COUNT] = {
  COLOR_CYAN_ACCENT, COLOR_EMERALD, COLOR_AMBER, COLOR_ROSE, COLOR_CYAN_ACCENT, COLOR_VIOLET, COLOR_AMBER
};

inline void polarToScreen(float radius, float angleDeg, int16_t &outX, int16_t &outY) {
  float rad = (angleDeg - 90.0f) * ((float)M_PI / 180.0f);
  outX = (int16_t)(TFT_CENTER_X + radius * cosf(rad));
  outY = (int16_t)(TFT_CENTER_Y + radius * sinf(rad));
}

inline float shortestAngleDiffDeg(float a, float b) {
  float d = fmodf(a - b + 540.0f, 360.0f) - 180.0f;
  return fabsf(d);
}

inline void drawCircularBezelTicks(Arduino_Canvas *cv, uint16_t ringColor = COLOR_CYAN_ACCENT) {
  // 240x240 Square ST7789 Outer Border + Corner Reticle Accents
  cv->drawRect(0, 0, TFT_WIDTH, TFT_HEIGHT, ringColor);
  cv->drawRect(2, 2, TFT_WIDTH - 4, TFT_HEIGHT - 4, COLOR_PANEL_SLATE);

  // Corner L-brackets
  const int16_t cLen = 14;
  // Top-Left
  cv->drawFastHLine(1, 1, cLen, ringColor);
  cv->drawFastVLine(1, 1, cLen, ringColor);
  // Top-Right
  cv->drawFastHLine(TFT_WIDTH - 1 - cLen, 1, cLen, ringColor);
  cv->drawFastVLine(TFT_WIDTH - 2, 1, cLen, ringColor);
  // Bottom-Left
  cv->drawFastHLine(1, TFT_HEIGHT - 2, cLen, ringColor);
  cv->drawFastVLine(1, TFT_HEIGHT - 1 - cLen, cLen, ringColor);
  // Bottom-Right
  cv->drawFastHLine(TFT_WIDTH - 1 - cLen, TFT_HEIGHT - 2, cLen, ringColor);
  cv->drawFastVLine(TFT_WIDTH - 2, TFT_HEIGHT - 1 - cLen, cLen, ringColor);

  // Perimeter ruler ticks along top and bottom edges of the 240x240 square display
  for (int16_t x = 20; x <= 220; x += 20) {
    bool major = (x % 60 == 0);
    cv->drawFastVLine(x, 2, major ? 5 : 3, major ? COLOR_TEXT_WHITE : COLOR_TEXT_MUTED);
    cv->drawFastVLine(x, TFT_HEIGHT - (major ? 7 : 5), major ? 5 : 3, major ? COLOR_TEXT_WHITE : COLOR_TEXT_MUTED);
  }
}

/**
 * Draws a crisp, detailed vector icon/logo centered at (cx, cy) for each of the 6 Menu items:
 * 0: HandyCam (Camera logo with prism, lens rings & shutter LED)
 * 1: SD Gallery (Framed mountain landscape & sun photo logo)
 * 2: WiFi (Concentric dual-weight signal waves logo)
 * 3: Bluetooth (BLE Nordic rune logo)
 * 4: Games (Arcade Gamepad D-pad + action buttons logo)
 * 5: Watch Face (Chronograph clock face + hands logo)
 */
inline void drawMenuLogo(Arduino_Canvas *cv, uint8_t iconId, int16_t cx, int16_t cy, uint16_t fgColor, uint16_t bgColor) {
  switch (iconId) {
    case 0: // HANDYCAM CAMERA LOGO
      cv->fillRoundRect(cx - 9, cy - 6, 18, 13, 3, fgColor);
      cv->fillRect(cx - 4, cy - 9, 8, 3, fgColor);
      cv->fillCircle(cx, cy, 4, bgColor);
      cv->fillCircle(cx, cy, 2, fgColor);
      cv->fillCircle(cx + 5, cy - 3, 1, bgColor);
      break;

    case 1: // SD GALLERY PHOTO LOGO
      cv->drawRoundRect(cx - 9, cy - 7, 18, 14, 2, fgColor);
      cv->drawRoundRect(cx - 8, cy - 6, 16, 12, 2, fgColor);
      cv->fillCircle(cx - 4, cy - 2, 2, fgColor); // Sun
      // Mountain peaks
      cv->fillTriangle(cx - 7, cy + 5, cx - 1, cy - 1, cx + 4, cy + 5, fgColor);
      cv->fillTriangle(cx - 1, cy + 5, cx + 4, cy - 2, cx + 7, cy + 5, fgColor);
      break;

    case 2: // I2S MUSIC PLAYER (BEAMED EIGHTH NOTES LOGO)
      cv->fillCircle(cx - 4, cy + 4, 3, fgColor);
      cv->fillCircle(cx + 4, cy + 2, 3, fgColor);
      cv->drawLine(cx - 2, cy + 4, cx - 2, cy - 6, fgColor);
      cv->drawLine(cx - 1, cy + 4, cx - 1, cy - 6, fgColor);
      cv->drawLine(cx + 6, cy + 2, cx + 6, cy - 8, fgColor);
      cv->drawLine(cx + 7, cy + 2, cx + 7, cy - 8, fgColor);
      cv->drawLine(cx - 2, cy - 6, cx + 7, cy - 8, fgColor);
      cv->drawLine(cx - 2, cy - 5, cx + 7, cy - 7, fgColor);
      break;

    case 3: // WIFI RADIO / RADIO GARDEN TOWER + WAVES LOGO
      cv->fillCircle(cx, cy - 1, 2, fgColor);
      // Tower mast & tripod legs
      cv->drawLine(cx, cy + 1, cx - 5, cy + 8, fgColor);
      cv->drawLine(cx, cy + 1, cx + 5, cy + 8, fgColor);
      cv->drawLine(cx - 3, cy + 5, cx + 3, cy + 5, fgColor);
      // Left & right broadcast arcs
      cv->drawLine(cx - 5, cy - 4, cx - 7, cy - 1, fgColor);
      cv->drawLine(cx - 7, cy - 1, cx - 5, cy + 2, fgColor);
      cv->drawLine(cx + 5, cy - 4, cx + 7, cy - 1, fgColor);
      cv->drawLine(cx + 7, cy - 1, cx + 5, cy + 2, fgColor);
      cv->drawLine(cx - 8, cy - 6, cx - 10, cy - 1, fgColor);
      cv->drawLine(cx - 10, cy - 1, cx - 8, cy + 4, fgColor);
      cv->drawLine(cx + 8, cy - 6, cx + 10, cy - 1, fgColor);
      cv->drawLine(cx + 10, cy - 1, cx + 8, cy + 4, fgColor);
      break;

    case 4: // WIFI SIGNAL LOGO
      cv->fillCircle(cx, cy + 5, 2, fgColor);
      cv->drawLine(cx - 4, cy + 1, cx, cy - 2, fgColor);
      cv->drawLine(cx, cy - 2, cx + 4, cy + 1, fgColor);
      cv->drawLine(cx - 7, cy - 2, cx, cy - 6, fgColor);
      cv->drawLine(cx, cy - 6, cx + 7, cy - 2, fgColor);
      cv->drawLine(cx - 7, cy - 1, cx, cy - 5, fgColor);
      cv->drawLine(cx, cy - 5, cx + 7, cy - 1, fgColor);
      break;

    case 5: // GAMES CONTROLLER LOGO
      cv->fillRoundRect(cx - 9, cy - 5, 18, 10, 4, fgColor);
      // D-pad
      cv->fillRect(cx - 6, cy - 1, 5, 2, bgColor);
      cv->fillRect(cx - 4, cy - 3, 2, 5, bgColor);
      // Action buttons
      cv->fillCircle(cx + 4, cy - 1, 1, bgColor);
      cv->fillCircle(cx + 6, cy + 1, 1, bgColor);
      break;

    default: // SETTINGS GEAR LOGO
      cv->fillCircle(cx, cy, 6, fgColor);
      // 8 Gear Teeth
      cv->fillRect(cx - 1, cy - 9, 3, 4, fgColor);
      cv->fillRect(cx - 1, cy + 6, 3, 4, fgColor);
      cv->fillRect(cx - 9, cy - 1, 4, 3, fgColor);
      cv->fillRect(cx + 6, cy - 1, 4, 3, fgColor);
      cv->fillRect(cx - 7, cy - 7, 3, 3, fgColor);
      cv->fillRect(cx + 5, cy - 7, 3, 3, fgColor);
      cv->fillRect(cx - 7, cy + 5, 3, 3, fgColor);
      cv->fillRect(cx + 5, cy + 5, 3, 3, fgColor);
      cv->fillCircle(cx, cy, 3, bgColor);
      break;
  }
}

/**
 * ============================================================================
 * ANDROID WEAR-OS ANIMATED WATCH FACES (60+ FPS Sub-Second Interpolation)
 * ============================================================================
 */
inline void renderHomeWatchFace(Arduino_Canvas *cv, uint8_t faceStyle, bool wifiOn) {
  cv->fillScreen(COLOR_BG_OBSIDIAN);

  uint32_t nowMs = millis();
  WatchDateTime dt;
  getWatchDateTime(dt);
  float smoothSec = dt.smoothSec;
  uint8_t ss = dt.second;
  uint8_t mm = dt.minute;
  uint8_t hh = dt.hour;

  if (faceStyle == 0) {
    // ------------------------------------------------------------------------
    // FACE 0: WEAR-OS "ULTRA CHRONO" ANALOG + DIGITAL + REAL DATE & LIVE ECG
    // ------------------------------------------------------------------------
    drawCircularBezelTicks(cv, COLOR_CYAN_ACCENT);

    // Outer sweeping sub-second progress trail dot
    float secDeg = smoothSec * 6.0f;
    int16_t sxDot, syDot;
    polarToScreen(106.0f, secDeg, sxDot, syDot);
    cv->fillCircle(sxDot, syDot, 3, COLOR_CYAN_ACCENT);

    // 12 Hour indices around r=98
    for (int i = 0; i < 12; i++) {
      int16_t ix, iy;
      polarToScreen(98.0f, i * 30.0f, ix, iy);
      cv->fillCircle(ix, iy, (i % 3 == 0) ? 2 : 1, (i % 3 == 0) ? COLOR_TEXT_WHITE : COLOR_TEXT_MUTED);
    }

    // Top Complication Pill (Real NTP Date + Timezone or WiFi status)
    cv->fillRoundRect(54, 30, 132, 16, 8, COLOR_PANEL_SLATE);
    cv->drawRoundRect(54, 30, 132, 16, 8, dt.synced ? COLOR_EMERALD : (g_wifi.connected ? COLOR_CYAN_ACCENT : COLOR_TEXT_MUTED));
    cv->setTextSize(1);
    cv->setTextColor(dt.synced ? COLOR_EMERALD : COLOR_CYAN_ACCENT);
    cv->setCursor(62, 34);
    if (dt.synced) {
      cv->printf("%s %s", dt.dateShort, dt.tzTag);
    } else {
      const char *wfTag = g_wifi.connected ? "NTP..." : (g_wifi.autoConnecting ? "WIFI.." : (wifiOn ? "WIFI*" : "WIFI-"));
      cv->printf("%s  %uJPG", wfTag, g_gallery.fileCount);
    }

    // Digital Time Window at Center-Top
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setTextSize(3);
    cv->setCursor(52, 62);
    cv->printf("%02u:%02u", hh, mm);
    cv->setTextSize(2);
    cv->setTextColor(COLOR_CYAN_ACCENT);
    cv->setCursor(148, 68);
    cv->printf(":%02u", ss);

    // Animated Live Heart-Rate / Telemetry Sine Waveform at Lower Subdial
    cv->fillRoundRect(56, 146, 128, 30, 6, COLOR_PANEL_SLATE);
    cv->drawRoundRect(56, 146, 128, 30, 6, 0x1926);
    int16_t prevY = 161;
    for (int x = 60; x < 180; x += 2) {
      float phase = (x * 0.14f) - (nowMs * 0.008f);
      int16_t wy = (int16_t)(161 + sinf(phase) * 8.0f * cosf(phase * 0.35f));
      cv->drawLine(x - 2, prevY, x, wy, COLOR_EMERALD);
      prevY = wy;
    }

    // Analog Hour, Minute, and Smooth Sweeping Second Hands
    float minDeg  = (mm + smoothSec / 60.0f) * 6.0f;
    float hourDeg = ((hh % 12) + mm / 60.0f) * 30.0f;

    int16_t hx, hy, mx, my, sx, sy, scx, scy;
    polarToScreen(52.0f, hourDeg, hx, hy);
    polarToScreen(76.0f, minDeg, mx, my);
    polarToScreen(92.0f, secDeg, sx, sy);
    polarToScreen(18.0f, secDeg + 180.0f, scx, scy);

    // Thick Hour & Minute Hands
    cv->drawLine(TFT_CENTER_X, TFT_CENTER_Y, hx, hy, COLOR_TEXT_WHITE);
    cv->drawLine(TFT_CENTER_X + 1, TFT_CENTER_Y, hx + 1, hy, COLOR_TEXT_WHITE);
    cv->drawLine(TFT_CENTER_X, TFT_CENTER_Y, mx, my, COLOR_CYAN_ACCENT);
    // Sweeping Second Hand with Counterweight
    cv->drawLine(scx, scy, sx, sy, COLOR_ROSE);
    cv->fillCircle(TFT_CENTER_X, TFT_CENTER_Y, 5, COLOR_TEXT_WHITE);
    cv->fillCircle(TFT_CENTER_X, TFT_CENTER_Y, 2, COLOR_ROSE);
  } else if (faceStyle == 1) {
    // ------------------------------------------------------------------------
    // FACE 1: WEAR-OS "CYBER ORBITAL" COUNTER-ROTATING SATELLITE RINGS
    // ------------------------------------------------------------------------
    drawCircularBezelTicks(cv, COLOR_VIOLET);

    float angle1 = (nowMs * 0.045f);
    float angle2 = -(nowMs * 0.032f);
    float angle3 = (smoothSec * 6.0f);

    cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 96, 0x2145);
    cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 80, 0x2145);
    cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 64, 0x2145);

    // Draw glowing animated arc segments on each orbit ring
    for (int a = 0; a < 90; a += 4) {
      int16_t ox, oy;
      polarToScreen(96.0f, angle1 + a, ox, oy);
      cv->fillCircle(ox, oy, 2, COLOR_CYAN_ACCENT);
      polarToScreen(80.0f, angle2 + a, ox, oy);
      cv->fillCircle(ox, oy, 2, COLOR_VIOLET);
    }

    int16_t satX, satY;
    polarToScreen(64.0f, angle3, satX, satY);
    cv->fillCircle(satX, satY, 4, COLOR_EMERALD);

    // Center Digital Lockup with Real Date + Timezone
    cv->setTextColor(COLOR_CYAN_ACCENT);
    cv->setTextSize(1);
    cv->setCursor(74, 80);
    if (dt.synced) {
      cv->printf("%s %s", dt.dateShort, dt.tzTag);
    } else {
      cv->print("CHRONO-S3");
    }

    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setTextSize(3);
    cv->setCursor(58, 100);
    cv->printf("%02u:%02u", hh, mm);

    cv->setTextColor(COLOR_EMERALD);
    cv->setTextSize(1);
    cv->setCursor(78, 134);
    if (dt.synced) {
      cv->printf("%04u  :%02u", (unsigned)dt.year, ss);
    } else {
      cv->printf("SEC .%02u", ss);
    }
  } else {
    // ------------------------------------------------------------------------
    // FACE 2: WEAR-OS "RADAR TELEMETRY" SWEEPING HORIZON FACE
    // ------------------------------------------------------------------------
    drawCircularBezelTicks(cv, COLOR_EMERALD);
    cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 84, 0x1264);
    cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 48, 0x1264);
    cv->drawLine(20, TFT_CENTER_Y, 220, TFT_CENTER_Y, 0x1264);
    cv->drawLine(TFT_CENTER_X, 20, TFT_CENTER_X, 220, 0x1264);

    // Sweeping Radar Beam
    float sweepDeg = (nowMs % 4000) * (360.0f / 4000.0f);
    int16_t rx, ry;
    polarToScreen(106.0f, sweepDeg, rx, ry);
    cv->drawLine(TFT_CENTER_X, TFT_CENTER_Y, rx, ry, COLOR_EMERALD);

    cv->fillRoundRect(42, 68, 156, 52, 8, COLOR_PANEL_SLATE);
    cv->drawRoundRect(42, 68, 156, 52, 8, COLOR_EMERALD);
    cv->setTextColor(COLOR_EMERALD);
    cv->setTextSize(2);
    cv->setCursor(54, 76);
    cv->printf("%02u:%02u:%02u", hh, mm, ss);
    cv->setTextSize(1);
    cv->setTextColor(COLOR_CYAN_ACCENT);
    cv->setCursor(56, 102);
    cv->printf("%s %s", dt.synced ? dt.dateIso : "WAIT NTP SYNC", dt.tzTag);

    cv->setTextSize(1);
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(54, 134);
    cv->printf("CAM: OV2640 %s", getLiveViewfinderResTag());
    cv->setCursor(54, 148);
    cv->printf("SD : %u PHOTOS", g_gallery.fileCount);
  }

  // Live Now-Playing Music Widget on Home Watch Face when music is actively playing
  if (g_music.playing && g_music.trackCount > 0) {
    const MusicTrackInfo &trk = g_music.tracks[g_music.trackIndex % g_music.trackCount];
    uint16_t mAccent = trk.accentColor;

    cv->fillRoundRect(38, 142, 164, 46, 10, COLOR_PANEL_SLATE);
    cv->drawRoundRect(38, 142, 164, 46, 10, mAccent);

    // Mini spinning vinyl disc on left
    int16_t vcx = 54, vcy = 165;
    cv->fillCircle(vcx, vcy, 11, COLOR_BG_OBSIDIAN);
    cv->drawCircle(vcx, vcy, 11, mAccent);
    cv->fillCircle(vcx, vcy, 4, mAccent);
    cv->fillCircle(vcx, vcy, 1, COLOR_BG_OBSIDIAN);
    float spinRad = ((nowMs / 12) % 360) * ((float)M_PI / 180.0f);
    cv->drawLine(vcx, vcy, vcx + (int16_t)(9.0f * cosf(spinRad)), vcy + (int16_t)(9.0f * sinf(spinRad)), COLOR_TEXT_WHITE);

    // Track Title & Elapsed Time
    cv->setTextSize(1);
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(70, 148);
    cv->printf("%.15s", trk.title);

    uint16_t elMin = g_music.elapsedSec / 60;
    uint16_t elSec = g_music.elapsedSec % 60;
    cv->setTextColor(mAccent);
    cv->setCursor(70, 161);
    cv->printf("%02u/%02u  %02u:%02u", g_music.trackIndex + 1, g_music.trackCount, elMin, elSec);

    // Mini 5-bar animated equalizer on right
    for (uint8_t b = 0; b < 5; b++) {
      uint8_t lvl = g_music.spectrum[(b * 3) % 16];
      int16_t bh = (int16_t)((lvl * 18) / 100);
      if (bh < 3) bh = 3;
      cv->fillRect(168 + b * 5, 173 - bh, 3, bh, (b % 2 == 0) ? mAccent : COLOR_CYAN_ACCENT);
    }

    // Mini track progress bar at bottom of widget
    cv->fillRect(70, 176, 120, 4, COLOR_BG_OBSIDIAN);
    uint16_t progW = (trk.durationSec > 0)
                       ? (uint16_t)min(120UL, (unsigned long)((g_music.elapsedSec * 120UL) / trk.durationSec))
                       : (uint16_t)((nowMs / 250) % 120);
    cv->fillRect(70, 176, progW, 4, mAccent);
  } else if (g_radio.active && g_radio.stationCount > 0) {
    // Live WiFi Radio / Radio Garden Mini Widget on Home Watch Face
    const RadioStationEntry &st = g_radio.stations[g_radio.currentIndex % g_radio.stationCount];
    uint16_t rAccent = st.accentColor;

    cv->fillRoundRect(34, 142, 172, 46, 10, COLOR_PANEL_SLATE);
    cv->drawRoundRect(34, 142, 172, 46, 10, rAccent);

    // Pulsing Radio Signal Globe on left
    int16_t rcx = 50, rcy = 165;
    cv->fillCircle(rcx, rcy, 10, COLOR_BG_OBSIDIAN);
    cv->drawCircle(rcx, rcy, 10, rAccent);
    int16_t pulseR = (int16_t)(3 + ((nowMs / 180) % 6));
    cv->drawCircle(rcx, rcy, pulseR, COLOR_EMERALD);
    cv->fillCircle(rcx, rcy, 2, COLOR_TEXT_WHITE);

    cv->setTextSize(1);
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(66, 148);
    cv->printf("%.15s", st.name);

    cv->setTextColor(COLOR_EMERALD);
    cv->setCursor(66, 160);
    cv->printf("LIVE %.11s", g_radio.nowPlaying);

    // Mini 5-bar animated spectrum
    for (uint8_t b = 0; b < 5; b++) {
      uint8_t lvl = g_music.spectrum[(b * 3) % 16];
      int16_t bh = (int16_t)((lvl * 16) / 100);
      if (bh < 3) bh = 3;
      cv->fillRect(172 + b * 5, 173 - bh, 3, bh, (b % 2 == 0) ? rAccent : COLOR_EMERALD);
    }

    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(66, 173);
    cv->printf("%uk VOL:%u%%", (unsigned)g_radio.bitrateKbps, (unsigned)g_music.volumePct);
  }

  cv->setTextSize(1);
  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(34, 214);
  cv->print("OK/MENU:APPS   GPIO0:CAM");
}

/**
 * ============================================================================
 * ST7789 240x240 ANIMATED BOOT SPLASH (Toggled via Settings -> Boot Animation)
 * ============================================================================
 */
inline void playBootAnimation(Arduino_Canvas *cv) {
  static const char *kBootStages[4] = {
    "ST7789 IPS 240x240",
    "OPI PSRAM + SD_MMC",
    "CAMERA + I2S AUDIO",
    "CHRONO-S3 READY!"
  };

  for (uint8_t step = 0; step <= 24; step++) {
    cv->fillScreen(COLOR_BG_OBSIDIAN);

    // Expanding corner frame brackets converging inward
    int16_t inset = (int16_t)(24 - step);
    int16_t boxX = 4 + inset;
    int16_t boxY = 4 + inset;
    int16_t boxW = TFT_WIDTH - 8 - inset * 2;
    int16_t boxH = TFT_HEIGHT - 8 - inset * 2;
    uint16_t frameCol = (step >= 20) ? COLOR_EMERALD : COLOR_CYAN_ACCENT;
    cv->drawRoundRect(boxX, boxY, boxW, boxH, 10, frameCol);

    // Center pulsing geometric ChronoS3 emblem
    int16_t rOuter = (int16_t)(16 + (step * 24) / 24);
    int16_t rInner = (int16_t)(8 + (step * 14) / 24);
    cv->drawRoundRect(TFT_CENTER_X - rOuter, 88 - rOuter, rOuter * 2, rOuter * 2, 10, COLOR_PANEL_SLATE);
    cv->drawRoundRect(TFT_CENTER_X - rOuter, 88 - rOuter, rOuter * 2, rOuter * 2, 10, frameCol);
    cv->fillRoundRect(TFT_CENTER_X - rInner, 88 - rInner, rInner * 2, rInner * 2, 6, COLOR_PANEL_SLATE);
    cv->drawRoundRect(TFT_CENTER_X - rInner, 88 - rInner, rInner * 2, rInner * 2, 6, COLOR_VIOLET);

    // Sweeping watch hand inside emblem
    int16_t hx, hy;
    polarToScreen((float)(rInner - 4), (float)(step * 15), hx, hy);
    cv->drawLine(TFT_CENTER_X, 88, hx, hy - (TFT_CENTER_Y - 88), COLOR_TEXT_WHITE);
    cv->fillCircle(TFT_CENTER_X, 88, 3, frameCol);

    // Brand Title
    cv->setTextSize(2);
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(66, 140);
    cv->print("CHRONO-S3");

    // Progress Bar
    cv->fillRoundRect(34, 170, 172, 10, 4, COLOR_PANEL_SLATE);
    uint16_t fillW = (uint16_t)((168UL * step) / 24UL);
    if (fillW > 2) {
      cv->fillRoundRect(36, 172, fillW, 6, 3, frameCol);
    }

    // Boot Stage Label
    uint8_t stageIdx = (step < 6) ? 0 : (step < 12) ? 1 : (step < 19) ? 2 : 3;
    cv->setTextSize(1);
    cv->setTextColor(COLOR_TEXT_MUTED);
    int16_t slen = (int16_t)strlen(kBootStages[stageIdx]);
    cv->setCursor(TFT_CENTER_X - slen * 3, 190);
    cv->print(kBootStages[stageIdx]);

    cv->flush();
    delay(32);
  }
  delay(140);
}

/**
 * ============================================================================
 * NEW 240x240 SQUARE LAUNCHER MENU (3x2 Square Tile Grid OR Square Card List)
 * Replaces the circular dial with a crisp native square ST7789 layout!
 * ============================================================================
 */
inline void renderMainMenu(Arduino_Canvas *cv, uint8_t activeIdx) {
  activeIdx = activeIdx % MENU_ITEM_COUNT;
  uint16_t themeColor = kMenuColors[activeIdx];

  cv->fillScreen(COLOR_BG_OBSIDIAN);
  drawCircularBezelTicks(cv, themeColor);

  // Top Square Status Header (Real NTP Time + Date + WiFi)
  WatchDateTime dt;
  getWatchDateTime(dt);

  cv->fillRoundRect(10, 9, 220, 19, 5, COLOR_PANEL_SLATE);
  cv->setTextSize(1);
  cv->setTextColor(COLOR_TEXT_WHITE);
  cv->setCursor(16, 15);
  cv->printf("%02u:%02u", dt.hour, dt.minute);

  cv->setTextColor(dt.synced ? COLOR_CYAN_ACCENT : themeColor);
  cv->setCursor(62, 15);
  if (dt.synced) {
    cv->printf("%s %s", dt.dateShort, dt.tzTag);
  } else {
    cv->print(g_settings.defaultMenuStyle == MENU_STYLE_LIST ? "APPS LIST" : "MAIN MENU");
  }

  cv->setTextColor(g_wifi.connected ? COLOR_EMERALD : (g_wifi.autoConnecting ? COLOR_AMBER : COLOR_TEXT_MUTED));
  cv->setCursor(184, 15);
  cv->print(g_wifi.connected ? "WIFI+" : (g_wifi.autoConnecting ? "WIFI." : "WIFI-"));

  if (g_settings.defaultMenuStyle == MENU_STYLE_LIST) {
    // ------------------------------------------------------------------------
    // STYLE 1: COMPACT SQUARE CARD LIST (4 visible cards, smooth scroll)
    // ------------------------------------------------------------------------
    const uint8_t kVisRows = 4;
    int16_t startRow = (int16_t)activeIdx - 1;
    if (startRow + kVisRows > MENU_ITEM_COUNT) startRow = MENU_ITEM_COUNT - kVisRows;
    if (startRow < 0) startRow = 0;

    for (uint8_t r = 0; r < kVisRows; r++) {
      uint8_t idx = (uint8_t)(startRow + r);
      if (idx >= MENU_ITEM_COUNT) break;

      int16_t ry = 35 + (int16_t)(r * 41);
      bool sel = (idx == activeIdx);
      uint16_t accent = kMenuColors[idx];
      uint16_t cardBg = sel ? accent : COLOR_PANEL_SLATE;
      uint16_t iconBg = sel ? COLOR_BG_OBSIDIAN : COLOR_BG_OBSIDIAN;
      uint16_t iconFg = accent;
      uint16_t titleCol = sel ? COLOR_BG_OBSIDIAN : COLOR_TEXT_WHITE;
      uint16_t subCol   = sel ? COLOR_BG_OBSIDIAN : COLOR_TEXT_MUTED;

      cv->fillRoundRect(12, ry, 216, 36, 7, cardBg);
      cv->drawRoundRect(12, ry, 216, 36, 7, sel ? COLOR_TEXT_WHITE : accent);

      // Left Square Icon Badge
      cv->fillRoundRect(18, ry + 5, 26, 26, 6, iconBg);
      drawMenuLogo(cv, idx, 31, ry + 18, iconFg, iconBg);

      // Title + Subtitle
      cv->setTextColor(titleCol);
      cv->setCursor(52, ry + 7);
      cv->print(kMenuLabels[idx]);

      cv->setTextColor(subCol);
      cv->setCursor(52, ry + 20);
      cv->print(kMenuSubtitles[idx]);

      // Right selection chevron
      cv->setTextColor(titleCol);
      cv->setCursor(214, ry + 14);
      cv->print(sel ? ">" : " ");
    }
  } else {
    // ------------------------------------------------------------------------
    // STYLE 0 (DEFAULT): MODERN 3x2 SCROLLABLE SQUARE APP TILE GRID (7 Apps)
    // ------------------------------------------------------------------------
    uint8_t activeRow = activeIdx / 3;
    uint8_t topRow = (activeRow >= 2) ? (uint8_t)(activeRow - 1) : 0;

    for (uint8_t vr = 0; vr < 2; vr++) {
      uint8_t row = topRow + vr;
      for (uint8_t col = 0; col < 3; col++) {
        uint8_t i = (uint8_t)(row * 3 + col);
        if (i >= MENU_ITEM_COUNT) continue;
        int16_t tx = 10 + (int16_t)(col * 75);
        int16_t ty = 35 + (int16_t)(vr * 74);
        bool sel = (i == activeIdx);
        uint16_t accent = kMenuColors[i];

        uint16_t tileBg = sel ? accent : COLOR_PANEL_SLATE;
        uint16_t iconBg = COLOR_BG_OBSIDIAN;
        uint16_t iconFg = accent;
        uint16_t lblCol = sel ? COLOR_BG_OBSIDIAN : COLOR_TEXT_WHITE;

        cv->fillRoundRect(tx, ty, 70, 68, 9, tileBg);
        if (sel) {
          cv->drawRoundRect(tx - 1, ty - 1, 72, 70, 10, COLOR_TEXT_WHITE);
          cv->drawRoundRect(tx, ty, 70, 68, 9, COLOR_TEXT_WHITE);
        } else {
          cv->drawRoundRect(tx, ty, 70, 68, 9, accent);
        }

        // Centered Icon Container inside Tile
        int16_t icx = tx + 35;
        int16_t icy = ty + 25;
        cv->fillRoundRect(icx - 15, icy - 15, 30, 30, 8, iconBg);
        drawMenuLogo(cv, i, icx, icy, iconFg, iconBg);

        // Centered Short Label
        int16_t lblLen = (int16_t)strlen(kMenuShortLabels[i]);
        cv->setTextColor(lblCol);
        cv->setCursor(icx - (lblLen * 3), ty + 51);
        cv->print(kMenuShortLabels[i]);
      }
    }

    // Active App Info Strip above footer (with scroll row hint)
    cv->fillRoundRect(10, 185, 220, 20, 6, COLOR_PANEL_SLATE);
    cv->drawRoundRect(10, 185, 220, 20, 6, themeColor);
    cv->setTextColor(themeColor);
    cv->setCursor(16, 191);
    cv->printf("%u/%u %s", (unsigned)(activeIdx + 1), (unsigned)MENU_ITEM_COUNT, kMenuLabels[activeIdx]);
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(124, 191);
    cv->printf("%.15s", kMenuSubtitles[activeIdx]);
  }

  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(22, 214);
  cv->print("UP/DN:SEL OK:OPEN MENU:HOME");
}

inline void renderRadialMenu(Arduino_Canvas *cv, uint8_t activeIdx) {
  renderMainMenu(cv, activeIdx);
}

inline uint16_t applySoftwareIspFilter(uint16_t px, uint8_t filterMode) {
  if (filterMode == 0) return px;
  uint8_t r = (px >> 11) & 0x1F;
  uint8_t g = (px >> 5)  & 0x3F;
  uint8_t b = px & 0x1F;
  uint8_t luma = (uint8_t)((r * 2 + g + b * 2) >> 2); // 0..63

  if (filterMode == 1) {
    // IR_NIGHT: Emerald monochrome night-vision amplification
    uint8_t gOut = (luma > 48) ? 63 : (uint8_t)((luma * 5) >> 2);
    uint8_t rbOut = luma >> 3;
    return (uint16_t)((rbOut << 11) | (gOut << 5) | rbOut);
  } else if (filterMode == 2) {
    // THERMAL: False-color FLIR heat palette (Blue -> Violet -> Red -> Yellow)
    if (luma < 16) return (uint16_t)((0 << 11) | ((luma * 2) << 5) | 24);
    if (luma < 32) return (uint16_t)((((luma - 16) * 2) << 11) | (8 << 5) | (31 - (luma - 16)));
    if (luma < 48) return (uint16_t)((31 << 11) | (((luma - 32) * 3) << 5) | 0);
    return (uint16_t)((31 << 11) | (63 << 5) | ((luma - 48) * 2));
  } else {
    // CYBER: High-contrast neon cyan/magenta edge tint
    uint8_t cR = (luma > 30) ? (uint8_t)(r >> 1) : (uint8_t)min(31, r + 10);
    uint8_t cG = (luma > 24) ? (uint8_t)min(63, g + 16) : (uint8_t)(g >> 1);
    uint8_t cB = (uint8_t)min(31, b + 12);
    return (uint16_t)((cR << 11) | (cG << 5) | cB);
  }
}

inline void renderHandyCamScreen(Arduino_Canvas *cv) {
  cv->fillScreen(COLOR_BG_OBSIDIAN);

  bool drewHardwareFrame = false;

  if (g_camState.initialized && g_camState.streaming) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb && fb->format == PIXFORMAT_RGB565 && fb->buf != NULL) {
      uint16_t srcW = fb->width;
      uint16_t srcH = fb->height;
      const uint16_t *src = (const uint16_t *)fb->buf;

      // High-Res Center-Crop + Digital Zoom (1x/2x/4x) + 2x2 Box-Filter Supersampling
      // For VGA (640x480) at 1x zoom, cropDim=480 -> every ST7789 pixel averages 4 real OV2640 pixels!
      uint16_t cropDim = min(srcW, srcH) / g_camState.zoomLevel;
      if (cropDim < 16) cropDim = 16;
      uint16_t offsetX = (srcW - cropDim) / 2;
      uint16_t offsetY = (srcH - cropDim) / 2;

      bool useBox2x2    = (cropDim >= 440);
      bool useAntiAlias = (!useBox2x2 && cropDim >= 300);
      uint8_t fMode     = g_camState.filterMode;
      uint16_t *dstFb   = cv->getFramebuffer();

      for (int16_t y = 0; y < 240; y++) {
        uint16_t *dstRow = dstFb ? (dstFb + ((int32_t)y * 240)) : NULL;
        for (int16_t x = 0; x < 240; x++) {
          int16_t rx, ry;
#if (CAM_ROTATION == 1)
          rx = y;
          ry = 239 - x;
#elif (CAM_ROTATION == 2)
          rx = 239 - x;
          ry = 239 - y;
#elif (CAM_ROTATION == 3)
          rx = 239 - y;
          ry = x;
#else
          rx = x;
          ry = y;
#endif
          uint16_t sx = offsetX + (uint16_t)(((uint32_t)rx * cropDim) / 240);
          uint16_t sy = offsetY + (uint16_t)(((uint32_t)ry * cropDim) / 240);
          uint32_t row0 = (uint32_t)sy * srcW;

          uint16_t lePx;
          if (useBox2x2) {
            // Crisp center-weighted 50/25/25 anti-aliasing (sharper than flat 4-px blur & 25% faster)
            uint16_t sx1 = (sx + 1 < srcW) ? (uint16_t)(sx + 1) : sx;
            uint16_t sy1 = (sy + 1 < srcH) ? (uint16_t)(sy + 1) : sy;
            uint16_t p00 = swapRgb565ByteOrder(src[row0 + sx]);
            uint16_t p10 = swapRgb565ByteOrder(src[row0 + sx1]);
            uint16_t p01 = swapRgb565ByteOrder(src[(uint32_t)sy1 * srcW + sx]);
            lePx = avg2Rgb565(p00, avg2Rgb565(p10, p01));
          } else if (useAntiAlias) {
            uint16_t sx1 = (sx + 1 < srcW) ? (uint16_t)(sx + 1) : sx;
            uint16_t sy1 = (sy + 1 < srcH) ? (uint16_t)(sy + 1) : sy;
            uint16_t p00 = swapRgb565ByteOrder(src[row0 + sx]);
            uint16_t p11 = swapRgb565ByteOrder(src[(uint32_t)sy1 * srcW + sx1]);
            lePx = avg2Rgb565(p00, p11);
          } else {
            lePx = swapRgb565ByteOrder(src[row0 + sx]);
          }

          // Apply ISP color filter on true RGB565 BEFORE panel inversion
          if (fMode != 0) {
            lePx = applySoftwareIspFilter(lePx, fMode);
          }
#if SOFTWARE_INVERT_COLORS
          lePx = COLOR_FIX(lePx);
#endif
          if (dstRow) {
            dstRow[x] = lePx;
          } else {
            cv->writePixelPreclipped(x, y, lePx);
          }
        }
      }
      drewHardwareFrame = true;
    }
    if (fb) esp_camera_fb_return(fb);
  }

  // If camera is paused OR hardware sensor fell back to On-Chip Synthetic Viewfinder:
  if (!drewHardwareFrame) {
    uint32_t nowMs = millis();
    uint16_t gridColor = (g_camState.filterMode == 1) ? 0x03E0 :
                         (g_camState.filterMode == 2) ? 0x780F : 0x1145;
    // Draw animated synthetic lab bench oscilloscope & radar target so viewfinder is always live
    for (int16_t r = 36; r <= 108; r += 36) {
      cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, r, gridColor);
    }
    cv->drawLine(16, TFT_CENTER_Y, 224, TFT_CENTER_Y, gridColor);
    cv->drawLine(TFT_CENTER_X, 16, TFT_CENTER_X, 224, gridColor);

    if (g_camState.streaming) {
      // Simulated bench oscilloscope casing + live sine/square signal in viewfinder
      int16_t boxHalf = (int16_t)(38 * g_camState.zoomLevel);
      if (boxHalf > 84) boxHalf = 84;
      cv->drawRoundRect(TFT_CENTER_X - boxHalf, TFT_CENTER_Y - (boxHalf * 3) / 4,
                        boxHalf * 2, (boxHalf * 3) / 2, 6, COLOR_CYAN_ACCENT);

      uint16_t waveColor = (g_camState.filterMode == 2) ? COLOR_AMBER : COLOR_EMERALD;
      int16_t prevY = TFT_CENTER_Y;
      for (int16_t x = TFT_CENTER_X - boxHalf + 6; x < TFT_CENTER_X + boxHalf - 6; x += 2) {
        float phase = (x * 0.12f / g_camState.zoomLevel) - (nowMs * 0.007f);
        int16_t wy = TFT_CENTER_Y + (int16_t)(sinf(phase) * (14.0f * g_camState.zoomLevel));
        if (wy < 28) wy = 28;
        if (wy > 186) wy = 186;
        cv->drawLine(x - 2, prevY, x, wy, waveColor);
        prevY = wy;
      }
    }

    // Compact status pill (shows PAUSED or SYNTH VIEWFINDER + click to retry hardware probe)
    cv->fillRoundRect(42, 38, 156, 14, 6, COLOR_PANEL_SLATE);
    cv->setTextSize(1);
    cv->setTextColor(COLOR_AMBER);
    cv->setCursor(48, 41);
    if (g_camState.initialized) {
      cv->print("   VIEWFINDER PAUSED   ");
    } else {
      cv->printf("SYNTH CAM (ERR 0x%03X)", (unsigned)(g_camState.lastError & 0xFFF));
    }
  }

  drawCircularBezelTicks(cv, COLOR_CYAN_ACCENT);
  cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 42, COLOR_CYAN_ACCENT);

  // Local AI Object Detection Reticle Overlay (when triggered via [AI DETECT])
  if (g_camState.aiHudVisible && g_localTarget.detected) {
    int16_t bx = (int16_t)((g_localTarget.boxXmin * 240) / 1000);
    int16_t by = (int16_t)((g_localTarget.boxYmin * 240) / 1000);
    int16_t bw = (int16_t)(((g_localTarget.boxXmax - g_localTarget.boxXmin) * 240) / 1000);
    int16_t bh = (int16_t)(((g_localTarget.boxYmax - g_localTarget.boxYmin) * 240) / 1000);
    if (bx < 36) bx = 36;
    if (by < 48) by = 48;
    if (bw < 60) bw = 60;
    if (bh < 50) bh = 50;
    if (bx + bw > 204) bw = 204 - bx;
    if (by + bh > 182) bh = 182 - by;

    cv->drawRect(bx, by, bw, bh, COLOR_EMERALD);
    cv->drawRect(bx + 1, by + 1, bw - 2, bh - 2, COLOR_EMERALD);

    // Top identification banner showing actual detected class & confidence
    cv->fillRoundRect(34, 34, 172, 14, 4, COLOR_EMERALD);
    cv->setTextSize(1);
    cv->setTextColor(COLOR_BG_OBSIDIAN);
    cv->setCursor(38, 37);
    cv->printf("%.21s %d%%", g_localTarget.primaryLabel, g_localTarget.confidencePct);
  }

  // Top OV2640 Telemetry Strip (Live Stream Res + Snap Res + Zoom + WB + Night)
  cv->fillRoundRect(10, 10, 220, 16, 5, COLOR_BG_OBSIDIAN);
  cv->setTextColor(!psramFound() ? COLOR_ROSE : (g_settings.camNightBoost ? COLOR_AMBER : COLOR_CYAN_ACCENT));
  cv->setTextSize(1);
  cv->setCursor(16, 14);
  cv->printf("%s %s>%s %ux %s%s",
    g_camState.streaming ? "HD" : "PAU",
    getLiveViewfinderResTag(),
    getSelectedOv2640ResLabel(),
    (unsigned)g_camState.zoomLevel,
    getOv2640WbShortLabel(),
    g_settings.camNightBoost ? " N+" : ""
  );

  static const char *kFilterNames[4] = {"NORM", "IR", "THERM", "CYBER"};
  char toolLabel[24];
  switch (g_camState.activeTool % CAM_TOOL_COUNT) {
    case CAM_TOOL_SNAP:
      snprintf(toolLabel, sizeof(toolLabel), "SNAP %s (G0)", getSelectedOv2640ResLabel());
      break;
    case CAM_TOOL_DETECT:
      strncpy(toolLabel, "AI DETECT", sizeof(toolLabel));
      break;
    case CAM_TOOL_WB:
      snprintf(toolLabel, sizeof(toolLabel), "WB: %s", getOv2640WbShortLabel());
      break;
    case CAM_TOOL_NIGHT:
      snprintf(toolLabel, sizeof(toolLabel), "NIGHT: %s", g_settings.camNightBoost ? "ON" : "OFF");
      break;
    case CAM_TOOL_ZOOM:
      snprintf(toolLabel, sizeof(toolLabel), "ZOOM: %ux", (unsigned)g_camState.zoomLevel);
      break;
    case CAM_TOOL_FILTER:
      snprintf(toolLabel, sizeof(toolLabel), "FX: %s", kFilterNames[g_camState.filterMode % 4]);
      break;
    case CAM_TOOL_EXPOSURE:
      snprintf(toolLabel, sizeof(toolLabel), "EV: %+d", (int)g_camState.exposureEv);
      break;
    case CAM_TOOL_STREAM:
    default:
      strncpy(toolLabel, g_camState.streaming ? "PAUSE CAM" : "RESUME CAM", sizeof(toolLabel));
      break;
  }

  uint16_t pillBg = (g_camState.activeTool == CAM_TOOL_NIGHT && g_settings.camNightBoost)
                      ? COLOR_AMBER : COLOR_CYAN_ACCENT;
  cv->fillRoundRect(42, 194, 156, 20, 7, pillBg);
  cv->setTextColor(COLOR_BG_OBSIDIAN);
  int16_t tLen = (int16_t)strlen(toolLabel);
  cv->setCursor(TFT_CENTER_X - ((tLen + 2) * 3), 200);
  cv->printf("[%s]", toolLabel);

  // Show 2.5s SD Card Capture / Error Toast right above the tool pill
  if (g_gallery.lastStatusMsg[0] != '\0' && (millis() - g_gallery.lastSaveMs) < 2500) {
    uint16_t toastBorder = g_gallery.lastSaveOk ? COLOR_EMERALD : COLOR_ROSE;
    cv->fillRoundRect(34, 166, 172, 20, 6, COLOR_BG_OBSIDIAN);
    cv->drawRoundRect(34, 166, 172, 20, 6, toastBorder);
    cv->setTextColor(toastBorder);
    cv->setTextSize(1);
    cv->setCursor(42, 172);
    cv->print(g_gallery.lastStatusMsg);
  }
}

inline void renderSDGalleryScreen(Arduino_Canvas *cv) {
  cv->fillScreen(COLOR_BG_OBSIDIAN);

  if (g_gallery.fileCount == 0) {
    drawCircularBezelTicks(cv, COLOR_EMERALD);
    cv->setTextColor(COLOR_EMERALD);
    cv->setTextSize(1);
    cv->setCursor(62, 24);
    cv->print("/sdcard/DCIM (0)");
    drawMenuLogo(cv, 1, TFT_CENTER_X, 90, COLOR_EMERALD, COLOR_BG_OBSIDIAN);
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(62, 118);
    cv->print("NO CAPTURED JPGS");
    return;
  }

  bool previewReady = loadSDPhotoPreview(g_gallery.selectedIndex);

  if (g_gallery.fullscreenMode) {
    if (previewReady && g_gallery.previewBuf != NULL) {
      // FULL NATIVE 1:1 240x240 Pixel-Sharp Rendering directly into ST7789 Canvas Framebuffer!
      uint16_t srcW = g_gallery.decodedW ? g_gallery.decodedW : PREVIEW_W;
      uint16_t srcH = g_gallery.decodedH ? g_gallery.decodedH : PREVIEW_H;
      uint16_t *dstFb = cv->getFramebuffer();

      if (srcW == 240 && srcH == 240 && dstFb != NULL) {
        const uint16_t *src = g_gallery.previewBuf;
        for (uint32_t i = 0; i < (240u * 240u); i++) {
          dstFb[i] = COLOR_FIX(src[i]);
        }
      } else {
        for (int16_t y = 0; y < 240; y++) {
          uint16_t sy = (uint16_t)(((uint32_t)y * srcH) / 240);
          const uint16_t *row = g_gallery.previewBuf + ((uint32_t)sy * srcW);
          uint16_t *dstRow = dstFb ? (dstFb + ((int32_t)y * 240)) : NULL;
          for (int16_t x = 0; x < 240; x++) {
            uint16_t sx = (uint16_t)(((uint32_t)x * srcW) / 240);
            uint16_t col = COLOR_FIX(row[sx]);
            if (dstRow) dstRow[x] = col;
            else cv->writePixelPreclipped(x, y, col);
          }
        }
      }
    } else {
      cv->fillRoundRect(44, 52, 152, 116, 8, COLOR_PANEL_SLATE);
      cv->drawRoundRect(44, 52, 152, 116, 8, COLOR_EMERALD);
      drawMenuLogo(cv, 1, TFT_CENTER_X, 110, COLOR_EMERALD, COLOR_PANEL_SLATE);
    }

    drawCircularBezelTicks(cv, COLOR_EMERALD);

    // Slim Bottom EXIF HUD Strip (shows Filename, Saved JPEG Resolution & KB size)
    cv->fillRoundRect(16, 198, 208, 30, 6, COLOR_BG_OBSIDIAN);
    cv->drawRoundRect(16, 198, 208, 30, 6, COLOR_EMERALD);
    cv->setTextSize(1);
    cv->setTextColor(COLOR_EMERALD);
    cv->setCursor(22, 203);
    cv->printf("%s (%u/%u)",
      g_gallery.files[g_gallery.selectedIndex].filename,
      g_gallery.selectedIndex + 1,
      g_gallery.fileCount
    );
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(22, 215);
    if (g_gallery.photoOrigW > 0 && g_gallery.photoOrigH > 0) {
      cv->printf("%ux%u %uKB  MENU:GRID",
        (unsigned)g_gallery.photoOrigW,
        (unsigned)g_gallery.photoOrigH,
        (unsigned)((g_gallery.files[g_gallery.selectedIndex].sizeBytes + 512) / 1024)
      );
    } else {
      cv->printf("%uKB  UP/DN:NEXT MENU:BK",
        (unsigned)((g_gallery.files[g_gallery.selectedIndex].sizeBytes + 512) / 1024)
      );
    }
    return;
  }

  drawCircularBezelTicks(cv, COLOR_EMERALD);
  cv->setTextColor(COLOR_EMERALD);
  cv->setTextSize(1);
  cv->setCursor(62, 24);
  cv->printf("/sdcard/DCIM (%u)", g_gallery.fileCount);

  uint16_t pageStart = (g_gallery.selectedIndex / 4) * 4;
  for (uint8_t i = 0; i < 4; i++) {
    uint16_t fileIdx = pageStart + i;
    if (fileIdx >= g_gallery.fileCount) break;

    int16_t gx = (i % 2 == 0) ? 52 : 124;
    int16_t gy = (i < 2) ? 52 : 114;
    bool sel = (fileIdx == g_gallery.selectedIndex);

    cv->fillRoundRect(gx, gy, 64, 54, 6, COLOR_PANEL_SLATE);

    // Render live miniature color preview inside the selected thumbnail card
    if (sel && previewReady && g_gallery.previewBuf != NULL) {
      uint16_t srcW = g_gallery.decodedW ? g_gallery.decodedW : PREVIEW_W;
      uint16_t srcH = g_gallery.decodedH ? g_gallery.decodedH : PREVIEW_H;
      for (int16_t ty = 0; ty < 34; ty++) {
        uint16_t sy = (uint16_t)((ty * srcH) / 34);
        const uint16_t *row = g_gallery.previewBuf + (sy * srcW);
        for (int16_t tx = 0; tx < 58; tx++) {
          uint16_t sx = (uint16_t)((tx * srcW) / 58);
          cv->drawPixel(gx + 3 + tx, gy + 3 + ty, COLOR_FIX(row[sx]));
        }
      }
    } else {
      drawMenuLogo(cv, 1, gx + 32, gy + 19, sel ? COLOR_EMERALD : COLOR_TEXT_MUTED, COLOR_PANEL_SLATE);
    }

    cv->drawRoundRect(gx, gy, 64, 54, 6, sel ? COLOR_EMERALD : COLOR_TEXT_MUTED);
    if (sel) {
      cv->drawRoundRect(gx - 1, gy - 1, 66, 56, 7, COLOR_TEXT_WHITE);
    }

    cv->setTextColor(sel ? COLOR_EMERALD : COLOR_TEXT_WHITE);
    cv->setCursor(gx + 5, gy + 41);
    char shortName[10];
    strncpy(shortName, g_gallery.files[fileIdx].filename, 8);
    shortName[8] = '\0';
    cv->print(shortName);
  }

  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(38, 212);
  cv->print("OK:VIEW UP/DN:SEL MENU:BK");
}

/**
 * ============================================================================
 * 240x240 CIRCULAR I2S MUSIC PLAYER UI (Vinyl Disc + 16-Band Spectrum + Controls)
 * ============================================================================
 */
inline void renderMusicPlayerScreen(Arduino_Canvas *cv) {
  cv->fillScreen(COLOR_BG_OBSIDIAN);

  if (g_music.trackCount == 0) {
    drawCircularBezelTicks(cv, COLOR_ROSE);
    cv->setTextColor(COLOR_ROSE);
    cv->setTextSize(1);
    cv->setCursor(54, 26);
    cv->print("SD CARD MP3 PLAYER");
    drawMenuLogo(cv, 2, TFT_CENTER_X, 86, COLOR_ROSE, COLOR_BG_OBSIDIAN);
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(52, 118);
    cv->print("NO .MP3 / .WAV FOUND");
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(46, 134);
    cv->print("Place .mp3 files on SD");
    cv->fillRoundRect(52, 164, 136, 20, 8, COLOR_ROSE);
    cv->setTextColor(COLOR_BG_OBSIDIAN);
    cv->setCursor(62, 170);
    cv->print("[RESCAN SD CARD]");
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(48, 206);
    cv->print("OK:SCAN SD  MENU:BACK");
    return;
  }

  const MusicTrackInfo &trk = g_music.tracks[g_music.trackIndex % g_music.trackCount];
  uint16_t accent = trk.accentColor;

  drawCircularBezelTicks(cv, accent);

  // ==========================================================================
  // FULL-SCREEN INTERACTIVE SD SONG LIST BROWSER OVERLAY
  // ==========================================================================
  if (g_music.songListOpen) {
    cv->setTextSize(1);
    cv->setTextColor(accent);
    cv->setCursor(54, 24);
    cv->printf("SD SONG LIST (%02u/%02u)", g_music.browserIndex + 1, g_music.trackCount);

    // Show 5 scrollable tracks centered around g_music.browserIndex
    const uint8_t kVisibleRows = 5;
    int16_t startIdx = (int16_t)g_music.browserIndex - 2;
    if (startIdx + kVisibleRows > (int16_t)g_music.trackCount) {
      startIdx = (int16_t)g_music.trackCount - kVisibleRows;
    }
    if (startIdx < 0) startIdx = 0;

    for (uint8_t row = 0; row < kVisibleRows; row++) {
      uint8_t idx = (uint8_t)(startIdx + row);
      if (idx >= g_music.trackCount) break;

      int16_t ry = 44 + row * 27;
      bool isSelected = (idx == g_music.browserIndex);
      bool isPlayingTrack = (idx == g_music.trackIndex);

      uint16_t rowBg = isSelected ? accent : COLOR_PANEL_SLATE;
      uint16_t rowFg = isSelected ? COLOR_BG_OBSIDIAN : (isPlayingTrack ? COLOR_EMERALD : COLOR_TEXT_WHITE);

      cv->fillRoundRect(34, ry, 172, 23, 6, rowBg);
      if (!isSelected && isPlayingTrack) {
        cv->drawRoundRect(34, ry, 172, 23, 6, COLOR_EMERALD);
      }

      cv->setTextColor(rowFg);
      cv->setCursor(40, ry + 8);
      cv->printf("%c%02u %.16s",
                 isPlayingTrack ? (g_music.playing ? '>' : '*') : ' ',
                 idx + 1,
                 g_music.tracks[idx].title);

      // Format tag on right edge
      cv->setTextColor(isSelected ? COLOR_BG_OBSIDIAN : COLOR_TEXT_MUTED);
      cv->setCursor(182, ry + 8);
      cv->print((g_music.tracks[idx].format == TRACK_FMT_MP3) ? "MP3" : "WAV");
    }

    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(38, 206);
    cv->print("UP/DN:SEL OK:PLAY MENU:BK");
    return;
  }

  // Track Progress Arc along r=108
  float progRatio = (trk.durationSec > 0)
                      ? (((float)g_music.elapsedSec / (float)trk.durationSec > 1.0f)
                          ? 1.0f
                          : ((float)g_music.elapsedSec / (float)trk.durationSec))
                      : 0.0f;
  int maxDeg = (int)(progRatio * 360.0f);
  for (int deg = 0; deg < maxDeg; deg += 4) {
    int16_t px, py;
    polarToScreen(108.0f, (float)deg, px, py);
    cv->fillCircle(px, py, 2, accent);
  }

  // Top Header: Status + Track Index + Volume
  static const char *kEqNames[4] = {"BASS+", "FLAT", "CHIP", "LOFI"};
  cv->setTextSize(1);
  cv->setTextColor(accent);
  cv->setCursor(52, 24);
  cv->printf("%s %02u/%02u VOL:%u%%",
             g_music.playing ? "PLAY" : "PAUS",
             g_music.trackIndex + 1,
             g_music.trackCount,
             g_music.volumePct);

  // Spinning Vinyl Record Disc at (64, 72) + Track Info Card on Right
  int16_t vcx = 64, vcy = 72;
  cv->fillCircle(vcx, vcy, 24, COLOR_PANEL_SLATE);
  cv->drawCircle(vcx, vcy, 24, accent);
  cv->drawCircle(vcx, vcy, 17, 0x2145);
  cv->fillCircle(vcx, vcy, 8, accent);
  cv->fillCircle(vcx, vcy, 3, COLOR_BG_OBSIDIAN);

  float spinDeg = g_music.playing ? ((millis() / 12) % 360) : 45.0f;
  int16_t vx1, vy1;
  float rad = spinDeg * ((float)M_PI / 180.0f);
  vx1 = vcx + (int16_t)(20.0f * cosf(rad));
  vy1 = vcy + (int16_t)(20.0f * sinf(rad));
  cv->drawLine(vcx, vcy, vx1, vy1, COLOR_TEXT_WHITE);

  // Track Title, Artist, Elapsed Time & EQ Badge on Right of Vinyl
  cv->setTextColor(COLOR_TEXT_WHITE);
  cv->setCursor(96, 52);
  cv->printf("%.17s", trk.title);

  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(96, 65);
  cv->printf("%.16s", trk.artist);

  uint16_t elMin = g_music.elapsedSec / 60;
  uint16_t elSec = g_music.elapsedSec % 60;
  uint16_t duMin = trk.durationSec / 60;
  uint16_t duSec = trk.durationSec % 60;
  cv->setTextColor(accent);
  cv->setCursor(96, 79);
  cv->printf("%02u:%02u/%02u:%02u %s",
             elMin, elSec, duMin, duSec,
             kEqNames[g_music.eqPreset % 4]);

  // 16-Band Real-Time Audio Spectrum Visualizer (y = 104..148)
  cv->fillRoundRect(40, 104, 160, 44, 6, COLOR_PANEL_SLATE);
  cv->drawRoundRect(40, 104, 160, 44, 6, 0x1926);

  for (uint8_t b = 0; b < 16; b++) {
    uint8_t lvl = g_music.playing ? g_music.spectrum[b] : 12;
    int16_t barH = (int16_t)((lvl * 34) / 100);
    if (barH < 3) barH = 3;
    int16_t bx = 46 + b * 9;
    int16_t by = 144 - barH;
    uint16_t barCol = (b < 5) ? COLOR_CYAN_ACCENT : (b < 11) ? accent : COLOR_ROSE;
    cv->fillRect(bx, by, 6, barH, barCol);
  }

  // Codec & Bitrate Readout Row (or Volume Bar when adjusting volume via rotary)
  if (g_music.volumeEditMode) {
    cv->fillRoundRect(44, 154, 152, 12, 4, COLOR_PANEL_SLATE);
    uint16_t volBarW = (uint16_t)((g_music.volumePct * 148) / 100);
    cv->fillRoundRect(46, 156, volBarW, 8, 3, COLOR_EMERALD);
  } else if (g_music.statusText[0] != '\0') {
    cv->setTextColor(COLOR_AMBER);
    cv->setCursor(44, 156);
    cv->printf("%.25s", g_music.statusText);
  } else {
    const char *fmtBadge = (trk.format == TRACK_FMT_MP3) ? "MP3" : "WAV";
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(48, 156);
    cv->printf("SD %s %ukbps %uHz", fmtBadge, trk.kbps, (unsigned)trk.sampleRateHz);
  }

  // Active Action Pill at Bottom
  uint16_t pillCol = g_music.volumeEditMode ? COLOR_EMERALD : accent;
  cv->fillRoundRect(44, 172, 152, 20, 8, pillCol);
  cv->setTextColor(COLOR_BG_OBSIDIAN);
  cv->setCursor(52, 178);

  if (g_music.volumeEditMode) {
    cv->printf("[VOL:%3u%% ROT:+/-]", g_music.volumePct);
  } else {
    switch (g_music.activeTool % MUS_TOOL_COUNT) {
      case MUS_TOOL_PLAY_PAUSE:
        cv->print(g_music.playing ? "[PAUSE PLAYBACK]" : "[PLAY TRACK]");
        break;
      case MUS_TOOL_NEXT:
        cv->print("[NEXT TRACK >>]");
        break;
      case MUS_TOOL_PREV:
        cv->print("[<< PREV TRACK]");
        break;
      case MUS_TOOL_VOLUME:
        cv->printf("[VOLUME: %u%%]", g_music.volumePct);
        break;
      case MUS_TOOL_SONG_LIST:
        cv->printf("[SONG LIST (%u)]", g_music.trackCount);
        break;
      case MUS_TOOL_EQ_MODE:
        cv->printf("[EQ: %s]", kEqNames[g_music.eqPreset % 4]);
        break;
      case MUS_TOOL_RESCAN:
      default:
        cv->print("[RESCAN SD CARD]");
        break;
    }
  }

  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(42, 208);
  if (g_music.volumeEditMode) {
    cv->print("UP/DN:VOL +/-  OK:DONE");
  } else {
    cv->print("OK:ACT UP/DN:TOOL MENU:BK");
  }
}

inline void drawWifiSignalBars(Arduino_Canvas *cv, int16_t x, int16_t y, int32_t rssi, uint16_t activeCol, uint16_t dimCol) {
  uint8_t bars = (rssi >= -55) ? 4 : (rssi >= -68) ? 3 : (rssi >= -80) ? 2 : 1;
  for (uint8_t b = 0; b < 4; b++) {
    int16_t bh = (int16_t)(4 + b * 3);
    int16_t bx = x + b * 5;
    int16_t by = y + (13 - bh);
    cv->fillRect(bx, by, 3, bh, (b < bars) ? activeCol : dimCol);
  }
}

inline void renderWifiScreen(Arduino_Canvas *cv, bool wifiEnabled) {
  cv->fillScreen(COLOR_BG_OBSIDIAN);
  uint16_t frameCol = g_wifi.connected ? COLOR_EMERALD : (wifiEnabled ? COLOR_CYAN_ACCENT : COLOR_TEXT_MUTED);
  drawCircularBezelTicks(cv, frameCol);

  // ==========================================================================
  // MODE 1: LIVE WIFI CONNECTION PROGRESS / RESULT VIEW
  // ==========================================================================
  if (g_wifi.uiMode == WIFI_UI_CONNECTING) {
    uint16_t cardCol = !g_wifi.connectFinished ? COLOR_CYAN_ACCENT :
                       (g_wifi.connectOk ? COLOR_EMERALD : COLOR_ROSE);
    drawMenuLogo(cv, 3, TFT_CENTER_X, 32, cardCol, COLOR_BG_OBSIDIAN);

    cv->setTextSize(1);
    cv->setTextColor(cardCol);
    cv->setCursor(62, 48);
    cv->print(g_wifi.connectFinished
                ? (g_wifi.connectOk ? "WIFI CONNECTED!" : "CONNECTION FAILED")
                : "CONNECTING TO WIFI");

    cv->fillRoundRect(16, 66, 208, 92, 8, COLOR_PANEL_SLATE);
    cv->drawRoundRect(16, 66, 208, 92, 8, cardCol);

    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(26, 78);
    cv->printf("SSID: %.22s", g_wifi.targetSsid);

    if (!g_wifi.connectFinished) {
      uint32_t elapsedSec = (millis() - g_wifi.connectStartMs) / 1000u;
      cv->setTextColor(COLOR_CYAN_ACCENT);
      cv->setCursor(26, 98);
      cv->printf("AUTH & DHCP... (%us)", (unsigned)elapsedSec);

      // Animated sweep bar
      cv->fillRect(26, 118, 188, 10, COLOR_BG_OBSIDIAN);
      int16_t sweepX = 26 + (int16_t)((millis() / 7) % 140);
      cv->fillRect(sweepX, 118, 48, 10, COLOR_CYAN_ACCENT);

      cv->setTextColor(COLOR_TEXT_MUTED);
      cv->setCursor(26, 138);
      cv->print("Press OK/MENU to cancel");
    } else if (g_wifi.connectOk) {
      WatchDateTime wdt;
      getWatchDateTime(wdt);
      cv->setTextColor(COLOR_EMERALD);
      cv->setCursor(26, 96);
      cv->printf("IP  : %s", g_wifi.connectedIp);
      cv->setTextColor(COLOR_TEXT_WHITE);
      cv->setCursor(26, 112);
      cv->printf("SAVED FOR AUTO-REBOOT!");
      cv->setTextColor(COLOR_CYAN_ACCENT);
      cv->setCursor(26, 128);
      if (wdt.synced) {
        cv->printf("NTP : %02u:%02u %s %s", wdt.hour, wdt.minute, wdt.dateShort, wdt.tzTag);
      } else {
        cv->printf("NTP : SYNCING (%s)...", getActiveTimezoneLabel());
      }
      cv->setTextColor(COLOR_TEXT_MUTED);
      cv->setCursor(26, 142);
      cv->printf("RSSI: %d dBm", (int)WiFi.RSSI());
    } else {
      cv->setTextColor(COLOR_ROSE);
      cv->setCursor(26, 100);
      cv->printf("ERR : %.22s", g_wifi.statusMsg);
      cv->setTextColor(COLOR_TEXT_MUTED);
      cv->setCursor(26, 120);
      cv->print("Check password & 2.4GHz");
      cv->setCursor(26, 134);
      cv->print("band, then try again.");
    }

    cv->fillRoundRect(46, 172, 148, 22, 8, cardCol);
    cv->setTextColor(COLOR_BG_OBSIDIAN);
    cv->setCursor(58, 179);
    cv->print("[OK: BACK TO LIST]");

    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(46, 212);
    cv->print("OK/MENU: NETWORK LIST");
    return;
  }

  // ==========================================================================
  // MODE 2: ON-SCREEN PASSWORD KEYBOARD (9x4 CHAR GRID + 5 ACTION KEYS)
  // ==========================================================================
  if (g_wifi.uiMode == WIFI_UI_KEYBOARD) {
    static const char *kPageTags[3] = { "abc", "ABC", "#+=" };
    uint8_t page = g_wifi.kbPage % 3;

    // Top SSID + Keyboard Page Header
    cv->setTextSize(1);
    cv->setTextColor(COLOR_CYAN_ACCENT);
    cv->setCursor(10, 12);
    cv->printf("NET:%.17s", g_wifi.targetSsid);
    cv->setTextColor(COLOR_AMBER);
    cv->setCursor(196, 12);
    cv->printf("[%s]", kPageTags[page]);

    // Live Password Text Field (shows last 24 typed characters + blinking cursor)
    cv->fillRoundRect(10, 25, 220, 22, 5, COLOR_PANEL_SLATE);
    cv->drawRoundRect(10, 25, 220, 22, 5, COLOR_CYAN_ACCENT);

    uint8_t showOffset = (g_wifi.passwordLen > 24) ? (uint8_t)(g_wifi.passwordLen - 24) : 0;
    bool blinkOn = ((millis() / 420) % 2) == 0;
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(16, 32);
    if (g_wifi.passwordLen == 0) {
      cv->setTextColor(COLOR_TEXT_MUTED);
      cv->print(blinkOn ? "Enter password_" : "Enter password");
    } else {
      cv->printf("%s%c", g_wifi.password + showOffset, blinkOn ? '_' : ' ');
    }
    cv->setTextColor(COLOR_EMERALD);
    cv->setCursor(202, 32);
    cv->printf("%2u", (unsigned)g_wifi.passwordLen);

    // 9 columns x 4 rows Character Key Grid (keys 0..35)
    const char *pageChars = kWifiKbPages[page];
    for (uint8_t idx = 0; idx < WIFI_KB_CHAR_COUNT; idx++) {
      uint8_t col = idx % 9;
      uint8_t row = idx / 9;
      int16_t kx = 8 + (int16_t)(col * 25);
      int16_t ky = 53 + (int16_t)(row * 24);
      bool sel = (g_wifi.kbCursor == idx);

      cv->fillRoundRect(kx, ky, 23, 21, 4, sel ? COLOR_CYAN_ACCENT : COLOR_PANEL_SLATE);
      cv->drawRoundRect(kx, ky, 23, 21, 4, sel ? COLOR_TEXT_WHITE : COLOR_TEXT_MUTED);

      cv->setTextColor(sel ? COLOR_BG_OBSIDIAN : COLOR_TEXT_WHITE);
      cv->setCursor(kx + 8, ky + 7);
      cv->print(pageChars[idx]);
    }

    // Bottom Action Keys Row (keys 36..40): [CASE] [SPC] [DEL] [CLR] [JOIN]
    static const char *kNextPageLabels[3] = { "ABC", "#+=", "abc" };
    const char *actLabels[WIFI_KB_ACTION_CNT] = {
      kNextPageLabels[page], "SPC", "DEL", "CLR", "JOIN"
    };
    const int16_t actX[WIFI_KB_ACTION_CNT] = { 8, 53, 94, 137, 180 };
    const int16_t actW[WIFI_KB_ACTION_CNT] = { 42, 38, 40, 40, 52 };
    const uint16_t actAccent[WIFI_KB_ACTION_CNT] = {
      COLOR_AMBER, COLOR_CYAN_ACCENT, COLOR_ROSE, COLOR_ROSE, COLOR_EMERALD
    };

    for (uint8_t a = 0; a < WIFI_KB_ACTION_CNT; a++) {
      uint8_t keyId = (uint8_t)(WIFI_KB_CHAR_COUNT + a);
      bool sel = (g_wifi.kbCursor == keyId);
      uint16_t bg = sel ? actAccent[a] : COLOR_PANEL_SLATE;
      uint16_t fg = sel ? COLOR_BG_OBSIDIAN : actAccent[a];

      cv->fillRoundRect(actX[a], 153, actW[a], 24, 5, bg);
      cv->drawRoundRect(actX[a], 153, actW[a], 24, 5, sel ? COLOR_TEXT_WHITE : actAccent[a]);

      int16_t textLen = (int16_t)strlen(actLabels[a]);
      cv->setTextColor(fg);
      cv->setCursor(actX[a] + (actW[a] - textLen * 6) / 2, 161);
      cv->print(actLabels[a]);
    }

    // Current Key Preview Strip
    cv->fillRoundRect(10, 184, 220, 16, 4, COLOR_PANEL_SLATE);
    cv->setCursor(16, 188);
    if (g_wifi.kbCursor < WIFI_KB_CHAR_COUNT) {
      cv->setTextColor(COLOR_CYAN_ACCENT);
      cv->printf("KEY: '%c'   OK:TYPE  MENU:LIST", pageChars[g_wifi.kbCursor]);
    } else {
      uint8_t a = g_wifi.kbCursor - WIFI_KB_CHAR_COUNT;
      cv->setTextColor(actAccent[a]);
      if (a == 0) cv->print("SWITCH CASE / SYMBOLS (OK)");
      else if (a == 1) cv->print("INSERT SPACE CHARACTER (OK)");
      else if (a == 2) cv->print("DELETE LAST CHARACTER (OK)");
      else if (a == 3) cv->print("CLEAR ENTIRE PASSWORD (OK)");
      else cv->print("CONNECT TO WIFI NETWORK (OK)");
    }

    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(28, 212);
    cv->print("UP/DN:KEY  OK:PRESS  MENU:BK");
    return;
  }

  // ==========================================================================
  // MODE 3: 2.4GHz WIFI NETWORK SCANNER & SELECTABLE LIST
  // ==========================================================================
  cv->setTextSize(1);
  cv->setTextColor(frameCol);
  cv->setCursor(44, 12);
  cv->print("WIFI 2.4GHz SCANNER");

  // Status / Connected IP Banner
  cv->fillRoundRect(12, 24, 216, 20, 5, COLOR_PANEL_SLATE);
  cv->drawRoundRect(12, 24, 216, 20, 5, frameCol);
  if (g_wifi.scanning) {
    cv->setTextColor(COLOR_CYAN_ACCENT);
    cv->setCursor(18, 28);
    cv->print("SCANNING NEARBY WIFI...");
    int16_t sweepX = 162 + (int16_t)((millis() / 12) % 44);
    cv->fillRect(160, 30, 62, 8, COLOR_BG_OBSIDIAN);
    cv->fillRect(sweepX, 30, 18, 8, COLOR_CYAN_ACCENT);
  } else if (g_wifi.connected) {
    cv->setTextColor(COLOR_EMERALD);
    cv->setCursor(18, 30);
    cv->printf("OK:%.10s %s", g_wifi.connectedSsid, g_wifi.connectedIp);
  } else {
    cv->setTextColor(wifiEnabled ? COLOR_AMBER : COLOR_TEXT_MUTED);
    cv->setCursor(18, 30);
    cv->printf("%.32s", g_wifi.statusMsg);
  }

  // Scrollable List: [0..networkCount-1] = WiFi APs, [+0] = RESCAN, [+1] = WIFI OFF/ON, [+2] = FORGET
  uint8_t extraActions = g_wifi.hasSavedCreds ? 3 : 2;
  uint8_t totalRows = (uint8_t)(g_wifi.networkCount + extraActions);
  if (g_wifi.cursorRow >= totalRows) g_wifi.cursorRow = 0;

  const uint8_t kVisRows = 5;
  int16_t startRow = (int16_t)g_wifi.cursorRow - 2;
  if (startRow + kVisRows > (int16_t)totalRows) startRow = (int16_t)totalRows - kVisRows;
  if (startRow < 0) startRow = 0;

  for (uint8_t r = 0; r < kVisRows; r++) {
    uint8_t rowIdx = (uint8_t)(startRow + r);
    if (rowIdx >= totalRows) break;

    int16_t ry = 49 + (int16_t)(r * 31);
    bool sel = (rowIdx == g_wifi.cursorRow);

    if (rowIdx < g_wifi.networkCount) {
      const WifiNetworkEntry &net = g_wifi.networks[rowIdx];
      bool isConn  = (g_wifi.connected && strcmp(g_wifi.connectedSsid, net.ssid) == 0);
      bool isSaved = (g_wifi.hasSavedCreds && strcmp(g_wifi.savedSsid, net.ssid) == 0);
      uint16_t rowBg = sel ? (isConn ? COLOR_EMERALD : COLOR_CYAN_ACCENT) : COLOR_PANEL_SLATE;
      uint16_t rowFg = sel ? COLOR_BG_OBSIDIAN : (isConn ? COLOR_EMERALD : COLOR_TEXT_WHITE);
      uint16_t subFg = sel ? COLOR_BG_OBSIDIAN : (isSaved ? COLOR_AMBER : COLOR_TEXT_MUTED);

      cv->fillRoundRect(12, ry, 216, 27, 5, rowBg);
      if (!sel && isConn) {
        cv->drawRoundRect(12, ry, 216, 27, 5, COLOR_EMERALD);
      } else if (!sel && isSaved) {
        cv->drawRoundRect(12, ry, 216, 27, 5, COLOR_AMBER);
      }

      // SSID Name
      cv->setTextColor(rowFg);
      cv->setCursor(18, ry + 4);
      cv->printf("%02u.%.21s", (unsigned)(rowIdx + 1), net.ssid);

      // Security + Channel + RSSI + Status Tag
      cv->setTextColor(subFg);
      cv->setCursor(18, ry + 16);
      cv->printf("%s CH%u %ddBm %s",
                 net.secure ? "WPA" : "OPEN",
                 (unsigned)net.channel,
                 (int)net.rssi,
                 isConn ? "[ONLINE]" : (isSaved ? "[SAVED]" : ""));

      // Signal strength 4-bar meter on right
      drawWifiSignalBars(
        cv, 200, ry + 7, net.rssi,
        sel ? COLOR_BG_OBSIDIAN : (isConn ? COLOR_EMERALD : COLOR_CYAN_ACCENT),
        sel ? COLOR_PANEL_SLATE : COLOR_BG_OBSIDIAN
      );
    } else {
      uint8_t actId = rowIdx - g_wifi.networkCount;
      uint16_t actCol = (actId == 0) ? COLOR_CYAN_ACCENT :
                        (actId == 1) ? (wifiEnabled ? COLOR_ROSE : COLOR_EMERALD) : COLOR_AMBER;
      uint16_t bgCol = sel ? actCol : COLOR_PANEL_SLATE;
      uint16_t fgCol = sel ? COLOR_BG_OBSIDIAN : actCol;

      cv->fillRoundRect(12, ry, 216, 27, 5, bgCol);
      cv->drawRoundRect(12, ry, 216, 27, 5, actCol);
      cv->setTextColor(fgCol);
      cv->setCursor(22, ry + 10);
      if (actId == 0) {
        cv->print("[OK: RESCAN 2.4GHz NETWORKS]");
      } else if (actId == 1) {
        cv->print(wifiEnabled ? "[OK: TURN WIFI RADIO OFF]" : "[OK: TURN WIFI RADIO ON ]");
      } else {
        cv->printf("[FORGET: %.17s]", g_wifi.savedSsid);
      }
    }
  }

  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(28, 212);
  cv->print("UP/DN:SEL  OK:JOIN  MENU:BK");
}

/**
 * ============================================================================
 * SYSTEM SETTINGS SCREEN (Startup Audio, Boot Anim, Default Menu, Watch Face)
 * ============================================================================
 */
inline void renderSettingsScreen(Arduino_Canvas *cv) {
  cv->fillScreen(COLOR_BG_OBSIDIAN);
  drawCircularBezelTicks(cv, COLOR_ROSE);

  // Header
  drawMenuLogo(cv, 5, 28, 20, COLOR_ROSE, COLOR_BG_OBSIDIAN);
  cv->setTextSize(1);
  cv->setTextColor(COLOR_ROSE);
  cv->setCursor(48, 16);
  cv->print("SYSTEM SETTINGS");
  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(192, 16);
  cv->printf("%u/%u", (unsigned)(g_settingsCursor + 1), (unsigned)SETTINGS_ITEM_COUNT);

  static const char *kSetNames[SETTINGS_ITEM_COUNT] = {
    "USB SD Reader",
    "Startup Audio",
    "Boot Animation",
    "Default Menu",
    "Boot Screen",
    "Watch Face",
    "Timezone (NTP)",
    "OV2640 Res",
    "OV2640 Quality",
    "OV2640 WB",
    "OV2640 Night",
    "Test Boot Audio"
  };
  static const char *kFaceNames[3] = { "CHRONO", "ORBITAL", "RADAR" };
  static const char *kResNames[4]  = { "SVGA", "XGA", "SXGA", "2MP" };
  static const char *kQualNames[3] = { "HIGH", "MED", "FAST" };
  static const char *kWbNames[5]   = { "AUTO", "SUNNY", "CLOUDY", "OFFICE", "HOME" };

  const uint8_t kVisRows = 5;
  int16_t startRow = (int16_t)g_settingsCursor - 2;
  if (startRow + kVisRows > SETTINGS_ITEM_COUNT) startRow = SETTINGS_ITEM_COUNT - kVisRows;
  if (startRow < 0) startRow = 0;

  for (uint8_t r = 0; r < kVisRows; r++) {
    uint8_t idx = (uint8_t)(startRow + r);
    if (idx >= SETTINGS_ITEM_COUNT) break;

    int16_t ry = 36 + (int16_t)(r * 33);
    bool sel = (idx == g_settingsCursor);

    const char *valText = "";
    uint16_t valCol = COLOR_CYAN_ACCENT;

    switch (idx) {
      case 0:
        valText = g_usbReader.usbSupported ? "OTG" : "SETUP";
        valCol  = g_usbReader.usbSupported ? COLOR_CYAN_ACCENT : COLOR_AMBER;
        break;
      case 1:
        valText = g_settings.startupAudio ? "ON" : "OFF";
        valCol  = g_settings.startupAudio ? COLOR_EMERALD : COLOR_TEXT_MUTED;
        break;
      case 2:
        valText = g_settings.bootAnimation ? "ON" : "OFF";
        valCol  = g_settings.bootAnimation ? COLOR_EMERALD : COLOR_TEXT_MUTED;
        break;
      case 3:
        valText = (g_settings.defaultMenuStyle == MENU_STYLE_GRID) ? "GRID" : "LIST";
        valCol  = COLOR_CYAN_ACCENT;
        break;
      case 4:
        valText = (g_settings.bootScreen == BOOT_TO_MENU) ? "MENU" : "CLOCK";
        valCol  = COLOR_AMBER;
        break;
      case 5:
        valText = kFaceNames[g_settings.watchFaceStyle % 3];
        valCol  = COLOR_VIOLET;
        break;
      case 6:
        valText = getActiveTimezoneLabel();
        valCol  = COLOR_EMERALD;
        break;
      case 7:
        valText = kResNames[g_settings.camPhotoRes % 4];
        valCol  = COLOR_CYAN_ACCENT;
        break;
      case 8:
        valText = kQualNames[g_settings.camJpegQual % 3];
        valCol  = COLOR_EMERALD;
        break;
      case 9:
        valText = kWbNames[g_settings.camWbMode % 5];
        valCol  = COLOR_AMBER;
        break;
      case 10:
        valText = g_settings.camNightBoost ? "ON" : "OFF";
        valCol  = g_settings.camNightBoost ? COLOR_AMBER : COLOR_TEXT_MUTED;
        break;
      case 11:
      default:
        valText = "PLAY";
        valCol  = COLOR_EMERALD;
        break;
    }

    uint16_t rowBg = sel ? COLOR_ROSE : COLOR_PANEL_SLATE;
    uint16_t lblFg = sel ? COLOR_BG_OBSIDIAN : COLOR_TEXT_WHITE;

    cv->fillRoundRect(12, ry, 216, 28, 6, rowBg);
    cv->drawRoundRect(12, ry, 216, 28, 6, sel ? COLOR_TEXT_WHITE : valCol);

    cv->setTextColor(lblFg);
    cv->setCursor(20, ry + 10);
    cv->print(kSetNames[idx]);

    // Value Pill on Right
    int16_t vLen = (int16_t)strlen(valText);
    int16_t pillW = (int16_t)(vLen * 6 + 14);
    int16_t pillX = 222 - pillW;
    cv->fillRoundRect(pillX, ry + 5, pillW, 18, 5, sel ? COLOR_BG_OBSIDIAN : valCol);
    cv->setTextColor(sel ? valCol : COLOR_BG_OBSIDIAN);
    cv->setCursor(pillX + 7, ry + 10);
    cv->print(valText);
  }

  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(24, 212);
  cv->print("UP/DN:SEL  OK:TOGGLE  MENU:BK");
}

/**
 * ============================================================================
 * NATIVE ESP32-S3 USB-OTG MICROSD CARD READER SCREEN (USBMSC)
 * ============================================================================
 */
inline void renderUsbDriveScreen(Arduino_Canvas *cv) {
  cv->fillScreen(COLOR_BG_OBSIDIAN);

  bool busy = (g_usbReader.active && (millis() - g_usbReader.lastActivityMs) < 700u);
  uint16_t themeCol = !g_usbReader.usbSupported ? COLOR_AMBER :
                      !g_usbReader.active       ? COLOR_ROSE :
                      busy                      ? COLOR_EMERALD : COLOR_CYAN_ACCENT;

  drawCircularBezelTicks(cv, themeCol);

  // Header
  cv->setTextSize(1);
  cv->setTextColor(themeCol);
  cv->setCursor(44, 14);
  cv->print("USB-OTG SD CARD READER");

  // USB Drive Vector Graphic at (120, 56)
  cv->fillRoundRect(92, 34, 56, 30, 6, COLOR_PANEL_SLATE);
  cv->drawRoundRect(92, 34, 56, 30, 6, themeCol);
  cv->fillRect(104, 64, 32, 10, themeCol);
  cv->fillRect(110, 66, 6, 5, COLOR_BG_OBSIDIAN);
  cv->fillRect(124, 66, 6, 5, COLOR_BG_OBSIDIAN);
  cv->setTextColor(COLOR_TEXT_WHITE);
  cv->setCursor(105, 45);
  cv->print("OTG SD");

  // Main Status Card
  cv->fillRoundRect(14, 82, 212, 92, 8, COLOR_PANEL_SLATE);
  cv->drawRoundRect(14, 82, 212, 92, 8, themeCol);

  if (!g_usbReader.usbSupported) {
    cv->setTextColor(COLOR_AMBER);
    cv->setCursor(24, 92);
    cv->print("ENABLE TINYUSB IN IDE:");
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(24, 110);
    cv->print("Tools -> USB Mode ->");
    cv->setTextColor(COLOR_CYAN_ACCENT);
    cv->setCursor(24, 124);
    cv->print("USB-OTG (TinyUSB)");
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(24, 144);
    cv->print("Then re-flash & plug PC");
    cv->setCursor(24, 157);
    cv->print("into board OTG USB port.");
  } else if (!g_usbReader.active) {
    cv->setTextColor(COLOR_ROSE);
    cv->setCursor(24, 102);
    cv->printf("ERR: %.24s", g_usbReader.statusMsg);
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(24, 124);
    cv->print("Insert FAT32 MicroSD");
    cv->setCursor(24, 138);
    cv->print("and re-open USB Reader.");
  } else {
    cv->setTextColor(busy ? COLOR_EMERALD : COLOR_CYAN_ACCENT);
    cv->setCursor(24, 91);
    if (busy) {
      cv->print("TRANSFERRING DATA...");
    } else if (g_usbReader.hostMounted) {
      cv->print("PC CONNECTED (CHRONOS3)");
    } else if (g_usbReader.hostEjected) {
      cv->print("EJECTED - SAFE TO EXIT");
    } else {
      cv->print("PLUG CABLE TO OTG PORT");
    }

    // SD Card Capacity + Photo Count
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(24, 108);
    if (g_usbReader.cardSizeMB >= 1024) {
      cv->printf("SD: %.1f GB  (%u JPGs)", (float)g_usbReader.cardSizeMB / 1024.0f, (unsigned)g_gallery.fileCount);
    } else {
      cv->printf("SD: %lu MB  (%u JPGs)", (unsigned long)g_usbReader.cardSizeMB, (unsigned)g_gallery.fileCount);
    }

    // Live Transfer Counters (KB / MB)
    uint32_t rdKB = g_usbReader.bytesRead / 1024u;
    uint32_t wrKB = g_usbReader.bytesWritten / 1024u;
    cv->setTextColor(COLOR_EMERALD);
    cv->setCursor(24, 124);
    cv->printf("RD: %luKB  WR: %luKB", (unsigned long)rdKB, (unsigned long)wrKB);

    // Animated Activity Bar
    cv->fillRect(24, 141, 192, 8, COLOR_BG_OBSIDIAN);
    if (busy) {
      int16_t barX = 24 + (int16_t)((millis() / 5) % 148);
      cv->fillRect(barX, 141, 44, 8, COLOR_EMERALD);
    } else if (g_usbReader.hostMounted) {
      cv->fillRect(24, 141, 192, 8, COLOR_CYAN_ACCENT);
    } else {
      int16_t barX = 24 + (int16_t)((millis() / 16) % 156);
      cv->fillRect(barX, 141, 36, 8, COLOR_TEXT_MUTED);
    }

    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(24, 157);
    cv->print("Eject on PC before exit");
  }

  // Bottom Exit Pill
  cv->fillRoundRect(38, 184, 164, 20, 7, themeCol);
  cv->setTextColor(COLOR_BG_OBSIDIAN);
  cv->setCursor(48, 190);
  cv->print("[OK/MENU: EJECT & EXIT]");

  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(28, 212);
  cv->print("USE BOARD OTG USB-C PORT");
}

/**
 * ============================================================================
 * 4-GAME SMOOTH ROTARY ARCADE SUITE (60+ FPS Delta-Time + Smooth Interpolation)
 * ============================================================================
 * Game 0: ORBIT BREAKER  (360° Smooth Perimeter Paddle + 2-Ring Core Bricks)
 * Game 1: RADAR DEFENSE  (360° Smooth Turret + Twin Laser Burst + EMP Wave)
 * Game 2: CYBER TUNNEL   (360° Polar Vortex Glider + Expanding Portal Rings)
 * Game 3: FLAPPY BIRD    (60FPS Pipe Flyer — 1x Click or Rotate Knob to Flap!)
 */
static uint8_t  g_gameMode          = 0;     // 0=Lobby, 1=Playing, 2=GameOver
static uint8_t  g_selectedGame      = 0;     // 0, 1, 2, 3
static float    g_smoothPlayerDeg   = 90.0f; // Smoothly interpolated rotary angle
static uint16_t g_gameScore         = 0;
static uint16_t g_gameBest          = 140;
static uint8_t  g_gameLives         = 3;
static uint32_t g_lastGameStepMs    = 0;
static uint32_t g_boostUntilMs      = 0;

// Game 0 (Orbit Breaker) state + 4-point ball trail
static float    g_ballX             = 120.0f;
static float    g_ballY             = 76.0f;
static float    g_ballVx            = 84.0f;
static float    g_ballVy            = 98.0f;
static float    g_trailX[4]         = {120, 120, 120, 120};
static float    g_trailY[4]         = {76, 76, 76, 76};
static uint16_t g_brickMask         = 0xFFFF; // 16 bricks across 2 concentric rings

// Game 1 (Radar Defense) state
static float    g_boltDist[6]       = {-1, -1, -1, -1, -1, -1};
static float    g_boltDeg[6]        = {0, 0, 0, 0, 0, 0};
static float    g_droneDist[4]      = {104.0f, 112.0f, 96.0f, 108.0f};
static float    g_droneDeg[4]       = {35.0f, 125.0f, 215.0f, 305.0f};

// Game 2 (Cyber Tunnel) state
static float    g_gateRadius[3]     = {16.0f, 48.0f, 80.0f};
static float    g_gateGapDeg[3]     = {60.0f, 185.0f, 305.0f};
static bool     g_gateScored[3]     = {false, false, false};

// Game 3 (Flappy Bird) state — Smooth Rotary Target Y + Flap Physics
static float    g_birdY             = 114.0f;
static float    g_birdTargetY       = 114.0f;
static float    g_birdVy            = -45.0f;
static float    g_pipeX[2]          = {178.0f, 286.0f};
static float    g_pipeGapY[2]       = {104.0f, 132.0f};
static bool     g_pipeScored[2]     = {false, false};

inline void fireRadarBolt(float aimDeg) {
  for (int i = 0; i < 6; i++) {
    if (g_boltDist[i] < 0.0f) {
      g_boltDist[i] = 16.0f;
      g_boltDeg[i]  = fmodf(aimDeg + 360.0f, 360.0f);
      break;
    }
  }
}

inline void startArcadeGame(uint8_t gameIdx, int16_t currentPaddleDeg) {
  g_selectedGame    = gameIdx % 4;
  g_gameMode        = 1;
  g_gameScore       = 0;
  g_gameLives       = 3;
  g_smoothPlayerDeg = (float)currentPaddleDeg;
  g_lastGameStepMs  = millis();
  g_boostUntilMs    = 0;

  g_ballX     = 120.0f;
  g_ballY     = 76.0f;
  g_ballVx    = 84.0f;
  g_ballVy    = 98.0f;
  g_brickMask = 0xFFFF;
  for (int i = 0; i < 4; i++) {
    g_trailX[i] = g_ballX;
    g_trailY[i] = g_ballY;
  }

  for (int i = 0; i < 6; i++) g_boltDist[i] = -1.0f;
  for (int i = 0; i < 4; i++) {
    g_droneDist[i] = 100.0f + i * 6.0f;
    g_droneDeg[i]  = (float)(i * 90 + 35);
  }

  for (int i = 0; i < 3; i++) {
    g_gateRadius[i] = 16.0f + i * 32.0f;
    g_gateGapDeg[i] = (float)((i * 120 + 60) % 360);
    g_gateScored[i] = false;
  }

  // Initialize Game 3 (Flappy Bird)
  g_birdY         = 114.0f;
  g_birdTargetY   = 114.0f;
  g_birdVy        = -45.0f;
  g_pipeX[0]      = 178.0f;
  g_pipeX[1]      = 286.0f;
  g_pipeGapY[0]   = 102.0f;
  g_pipeGapY[1]   = 134.0f;
  g_pipeScored[0] = false;
  g_pipeScored[1] = false;
}

inline bool handleGamesRotaryEvent(RotaryEvent evt, int16_t &paddleDeg) {
  if (g_gameMode == 0) {
    if (evt == EVT_CW) g_selectedGame = (g_selectedGame + 1) % 4;
    else if (evt == EVT_CCW) g_selectedGame = (g_selectedGame + 3) % 4;
    else if (evt == EVT_SINGLE_CLICK) startArcadeGame(g_selectedGame, paddleDeg);
    else if (evt == EVT_DOUBLE_CLICK) return true;
    return false;
  }

  if (g_gameMode == 1) {
    if (g_selectedGame == 3) {
      // Flappy Bird: Direct Rotary Switch control + 1x Click Flap!
      // Rotate CW = Flap/Climb UP, Rotate CCW = Swoop/Dive DOWN, 1x Click = Flap UP
      if (evt == EVT_CW) {
        paddleDeg = (paddleDeg + 16) % 360;
        g_birdTargetY -= 20.0f;
        if (g_birdTargetY < 36.0f) g_birdTargetY = 36.0f;
        g_birdVy = -95.0f;
        g_boostUntilMs = millis() + 220;
      } else if (evt == EVT_CCW) {
        paddleDeg = (paddleDeg + 344) % 360;
        g_birdTargetY += 20.0f;
        if (g_birdTargetY > 186.0f) g_birdTargetY = 186.0f;
        g_birdVy = 40.0f;
        g_boostUntilMs = millis() + 220;
      } else if (evt == EVT_SINGLE_CLICK) {
        g_birdTargetY -= 26.0f;
        if (g_birdTargetY < 36.0f) g_birdTargetY = 36.0f;
        g_birdVy = -120.0f;
        g_boostUntilMs = millis() + 220;
      } else if (evt == EVT_DOUBLE_CLICK) {
        g_gameMode = 0;
      }
      return false;
    }

    if (evt == EVT_CW) {
      paddleDeg = (paddleDeg + 16) % 360;
      if (g_selectedGame == 1) fireRadarBolt((float)paddleDeg);
    } else if (evt == EVT_CCW) {
      paddleDeg = (paddleDeg + 344) % 360;
      if (g_selectedGame == 1) fireRadarBolt((float)paddleDeg);
    } else if (evt == EVT_SINGLE_CLICK) {
      g_boostUntilMs = millis() + 650;
      if (g_selectedGame == 0) {
        g_ballVx *= 1.14f;
        g_ballVy *= 1.14f;
      } else if (g_selectedGame == 1) {
        fireRadarBolt((float)paddleDeg - 7.0f);
        fireRadarBolt((float)paddleDeg + 7.0f);
      }
    } else if (evt == EVT_DOUBLE_CLICK) {
      g_gameMode = 0;
    }
    return false;
  }

  if (evt == EVT_SINGLE_CLICK) startArcadeGame(g_selectedGame, paddleDeg);
  else if (evt == EVT_DOUBLE_CLICK) g_gameMode = 0;
  return false;
}

inline void renderGamesScreen(Arduino_Canvas *cv, int16_t paddleDeg) {
  cv->fillScreen(COLOR_BG_OBSIDIAN);

  static const char *kTitles[4] = {
    "01. ORBIT BREAKER",
    "02. RADAR DEFENSE",
    "03. CYBER TUNNEL",
    "04. FLAPPY BIRD"
  };
  static const char *kSubs[4] = {
    "360 Paddle Brick Pong",
    "Rotary Turret Shooter",
    "Vortex Gate Dodger",
    "1xClick / Rotate Flap"
  };
  static const uint16_t kGameColors[4] = {
    COLOR_CYAN_ACCENT, COLOR_AMBER, COLOR_VIOLET, COLOR_EMERALD
  };

  // 1. RICH COLOR-CHANGING 4-GAME SELECT LOBBY
  if (g_gameMode == 0) {
    uint16_t lobbyAccent = kGameColors[g_selectedGame % 4];
    drawCircularBezelTicks(cv, lobbyAccent);
    drawMenuLogo(cv, 4, TFT_CENTER_X, 24, lobbyAccent, COLOR_BG_OBSIDIAN);

    cv->setTextSize(1);
    cv->setTextColor(lobbyAccent);
    cv->setCursor(62, 36);
    cv->printf("ARCADE BEST: %04u", g_gameBest);

    for (uint8_t i = 0; i < 4; i++) {
      int16_t by = 48 + i * 35;
      bool sel = (g_selectedGame == i);
      uint16_t cardBorder = sel ? kGameColors[i] : COLOR_TEXT_MUTED;
      uint16_t cardBg     = sel ? 0x1926 : COLOR_PANEL_SLATE;

      cv->fillRoundRect(40, by, 160, 30, 6, cardBg);
      cv->drawRoundRect(40, by, 160, 30, 6, cardBorder);
      if (sel) {
        cv->drawRoundRect(39, by - 1, 162, 32, 7, COLOR_TEXT_WHITE);
      }

      cv->setTextColor(sel ? kGameColors[i] : COLOR_TEXT_WHITE);
      cv->setCursor(48, by + 5);
      cv->print(kTitles[i]);

      cv->setTextColor(sel ? COLOR_TEXT_WHITE : COLOR_TEXT_MUTED);
      cv->setCursor(48, by + 17);
      cv->print(kSubs[i]);
    }

    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(38, 208);
    cv->print("OK:PLAY UP/DN:SEL MENU:BK");
    return;
  }

  // 2. GAME OVER MODAL
  if (g_gameMode == 2) {
    drawCircularBezelTicks(cv, COLOR_ROSE);
    cv->fillRoundRect(42, 62, 156, 110, 10, COLOR_PANEL_SLATE);
    cv->drawRoundRect(42, 62, 156, 110, 10, COLOR_ROSE);

    cv->setTextSize(2);
    cv->setTextColor(COLOR_ROSE);
    cv->setCursor(66, 76);
    cv->print("GAME OVER");

    cv->setTextSize(1);
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(76, 106);
    cv->printf("SCORE : %04u", g_gameScore);
    cv->setTextColor(COLOR_AMBER);
    cv->setCursor(76, 122);
    cv->printf("BEST  : %04u", g_gameBest);

    cv->fillRoundRect(50, 140, 140, 20, 6, COLOR_CYAN_ACCENT);
    cv->setTextColor(COLOR_BG_OBSIDIAN);
    cv->setCursor(58, 146);
    cv->print("OK:RETRY MENU:LOBBY");
    return;
  }

  // 3. SMOOTH 60+ FPS DELTA-TIME GAMEPLAY ENGINE
  uint32_t nowMs = millis();
  float dt = (nowMs - g_lastGameStepMs) / 1000.0f;
  if (dt <= 0.0f || dt > 0.08f) dt = 0.016f;
  g_lastGameStepMs = nowMs;

  // Shortest-path angular interpolation so rotary paddle/turret/ship glides smoothly!
  float angDiff = (float)paddleDeg - g_smoothPlayerDeg;
  while (angDiff > 180.0f) angDiff -= 360.0f;
  while (angDiff < -180.0f) angDiff += 360.0f;
  g_smoothPlayerDeg = fmodf(g_smoothPlayerDeg + angDiff * 0.42f + 360.0f, 360.0f);

  bool boostActive = (nowMs < g_boostUntilMs);

  if (g_selectedGame == 0) {
    // ========================================================================
    // GAME 0: ORBIT BREAKER (Smooth 360° Paddle + 2-Ring Core + Ball Trail)
    // ========================================================================
    drawCircularBezelTicks(cv, boostActive ? COLOR_EMERALD : COLOR_CYAN_ACCENT);
    cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 102, 0x10E4);
    cv->fillCircle(TFT_CENTER_X, TFT_CENTER_Y, 10, COLOR_PANEL_SLATE);
    cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 10, COLOR_CYAN_ACCENT);

    if (g_brickMask == 0) g_brickMask = 0xFFFF;
    float ringOffset = (nowMs * 0.02f);

    for (int i = 0; i < 16; i++) {
      if (!(g_brickMask & (1 << i))) continue;
      float bRad = (i < 8) ? 30.0f : 48.0f;
      float bAng = (i % 8) * 45.0f + ((i < 8) ? ringOffset : -ringOffset);
      int16_t bx, by;
      polarToScreen(bRad, bAng, bx, by);
      uint16_t bCol = (i < 8) ? COLOR_AMBER : COLOR_VIOLET;
      cv->fillCircle(bx, by, 5, bCol);
      cv->drawCircle(bx, by, 5, COLOR_TEXT_WHITE);

      float bdx = g_ballX - bx;
      float bdy = g_ballY - by;
      if (bdx * bdx + bdy * bdy <= 85.0f) {
        g_brickMask &= ~(1 << i);
        g_ballVx = -g_ballVx;
        g_ballVy = -g_ballVy;
        g_gameScore += 25;
        if (g_gameScore > g_gameBest) g_gameBest = g_gameScore;
      }
    }

    // Shift ball motion trail
    for (int t = 3; t > 0; t--) {
      g_trailX[t] = g_trailX[t - 1];
      g_trailY[t] = g_trailY[t - 1];
    }
    g_trailX[0] = g_ballX;
    g_trailY[0] = g_ballY;

    g_ballX += g_ballVx * dt;
    g_ballY += g_ballVy * dt;

    float dx = g_ballX - TFT_CENTER_X;
    float dy = g_ballY - TFT_CENTER_Y;
    float dist = sqrtf(dx * dx + dy * dy);
    float halfSpan = boostActive ? 36.0f : 26.0f;

    if (dist >= 96.0f) {
      float ballDeg = fmodf(atan2f(dy, dx) * (180.0f / (float)M_PI) + 90.0f + 360.0f, 360.0f);
      float pDiff = shortestAngleDiffDeg(ballDeg, g_smoothPlayerDeg);

      if (pDiff <= halfSpan + 6.0f) {
        float nx = dx / dist;
        float ny = dy / dist;
        g_ballX = TFT_CENTER_X + nx * 93.0f;
        g_ballY = TFT_CENTER_Y + ny * 93.0f;

        float speed = sqrtf(g_ballVx * g_ballVx + g_ballVy * g_ballVy);
        if (speed > 155.0f) speed = 155.0f;
        float bounceRad = atan2f(-dy, -dx) + ((pDiff / halfSpan) * 0.35f);
        g_ballVx = cosf(bounceRad) * speed;
        g_ballVy = sinf(bounceRad) * speed;
        g_gameScore += 10;
        if (g_gameScore > g_gameBest) g_gameBest = g_gameScore;
      } else if (dist > 112.0f) {
        if (g_gameLives > 1) {
          g_gameLives--;
          g_ballX = 120.0f;
          g_ballY = 76.0f;
        } else {
          g_gameMode = 2;
        }
      }
    }

    // Smooth curved paddle arc around r=102
    uint16_t padCol = boostActive ? COLOR_EMERALD : COLOR_CYAN_ACCENT;
    for (float a = -halfSpan; a <= halfSpan; a += 3.0f) {
      int16_t px, py;
      polarToScreen(102.0f, g_smoothPlayerDeg + a, px, py);
      cv->fillCircle(px, py, 3, padCol);
    }

    // Draw ball motion trail + glowing plasma ball
    for (int t = 3; t >= 1; t--) {
      cv->fillCircle((int16_t)g_trailX[t], (int16_t)g_trailY[t], 4 - t, COLOR_PANEL_SLATE);
    }
    cv->fillCircle((int16_t)g_ballX, (int16_t)g_ballY, 5, COLOR_AMBER);
    cv->fillCircle((int16_t)g_ballX, (int16_t)g_ballY, 2, COLOR_TEXT_WHITE);
  } else if (g_selectedGame == 1) {
    // ========================================================================
    // GAME 1: RADAR DEFENSE (Smooth 360° Turret + Twin Laser + EMP Shockwave)
    // ========================================================================
    drawCircularBezelTicks(cv, COLOR_AMBER);
    cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 44, 0x10E4);
    cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 80, 0x10E4);

    // Dotted laser sight
    for (int r = 22; r < 104; r += 8) {
      int16_t lx, ly;
      polarToScreen((float)r, g_smoothPlayerDeg, lx, ly);
      cv->drawPixel(lx, ly, COLOR_AMBER);
    }

    // Center rotating turret
    int16_t tx, ty;
    polarToScreen(18.0f, g_smoothPlayerDeg, tx, ty);
    cv->drawLine(TFT_CENTER_X, TFT_CENTER_Y, tx, ty, COLOR_CYAN_ACCENT);
    cv->fillCircle(TFT_CENTER_X, TFT_CENTER_Y, 9, COLOR_AMBER);
    cv->fillCircle(TFT_CENTER_X, TFT_CENTER_Y, 4, COLOR_TEXT_WHITE);

    if (boostActive) {
      cv->drawCircle(TFT_CENTER_X, TFT_CENTER_Y, 28, COLOR_CYAN_ACCENT);
    }

    for (int i = 0; i < 6; i++) {
      if (g_boltDist[i] >= 0.0f) {
        g_boltDist[i] += 175.0f * dt;
        int16_t bx, by;
        polarToScreen(g_boltDist[i], g_boltDeg[i], bx, by);
        cv->fillCircle(bx, by, 3, COLOR_CYAN_ACCENT);
        if (g_boltDist[i] > 114.0f) g_boltDist[i] = -1.0f;
      }
    }

    for (int d = 0; d < 4; d++) {
      g_droneDist[d] -= (22.0f + d * 2.0f) * dt;
      int16_t dx, dy;
      polarToScreen(g_droneDist[d], g_droneDeg[d], dx, dy);
      cv->fillCircle(dx, dy, 6, COLOR_ROSE);
      cv->drawCircle(dx, dy, 6, COLOR_TEXT_WHITE);

      for (int b = 0; b < 6; b++) {
        if (g_boltDist[b] < 0.0f) continue;
        float bDiff = shortestAngleDiffDeg(g_boltDeg[b], g_droneDeg[d]);
        if (bDiff <= 16.0f && fabsf(g_boltDist[b] - g_droneDist[d]) <= 12.0f) {
          g_boltDist[b]  = -1.0f;
          g_droneDist[d] = 112.0f;
          g_droneDeg[d]  = fmodf(g_droneDeg[d] + 105.0f + d * 19.0f, 360.0f);
          g_gameScore   += 25;
          if (g_gameScore > g_gameBest) g_gameBest = g_gameScore;
          break;
        }
      }

      if (g_droneDist[d] <= 15.0f) {
        g_droneDist[d] = 112.0f;
        if (g_gameLives > 1) g_gameLives--;
        else g_gameMode = 2;
      }
    }
  } else if (g_selectedGame == 2) {
    // ========================================================================
    // GAME 2: CYBER TUNNEL (Smooth 360° Polar Vortex Gate Runner)
    // ========================================================================
    drawCircularBezelTicks(cv, COLOR_VIOLET);
    cv->fillCircle(TFT_CENTER_X, TFT_CENTER_Y, 8, COLOR_VIOLET);

    for (int g = 0; g < 3; g++) {
      g_gateRadius[g] += 40.0f * dt;
      float r = g_gateRadius[g];

      for (int deg = 0; deg < 360; deg += 12) {
        float d = shortestAngleDiffDeg((float)deg, g_gateGapDeg[g]);
        bool safe = (d <= 38.0f);
        int16_t gx, gy;
        polarToScreen(r, (float)deg, gx, gy);
        cv->fillCircle(gx, gy, safe ? 1 : 2, safe ? COLOR_EMERALD : COLOR_ROSE);
      }

      if (!g_gateScored[g] && r >= 90.0f && r <= 98.0f) {
        g_gateScored[g] = true;
        float gapDiff = shortestAngleDiffDeg(g_smoothPlayerDeg, g_gateGapDeg[g]);
        if (gapDiff <= 40.0f || boostActive) {
          g_gameScore += 30;
          if (g_gameScore > g_gameBest) g_gameBest = g_gameScore;
        } else {
          if (g_gameLives > 1) g_gameLives--;
          else g_gameMode = 2;
        }
      }

      if (r > 110.0f) {
        g_gateRadius[g] = 12.0f;
        g_gateGapDeg[g] = fmodf(g_gateGapDeg[g] + 125.0f + g * 35.0f, 360.0f);
        g_gateScored[g] = false;
      }
    }

    int16_t sx, sy;
    polarToScreen(94.0f, g_smoothPlayerDeg, sx, sy);
    cv->fillCircle(sx, sy, boostActive ? 8 : 6, boostActive ? COLOR_EMERALD : COLOR_CYAN_ACCENT);
    cv->drawCircle(sx, sy, boostActive ? 9 : 7, COLOR_TEXT_WHITE);
  } else {
    // ========================================================================
    // GAME 3: FLAPPY BIRD (Smooth 60FPS Pipe Flyer — Click or Rotate to Flap!)
    // ========================================================================
    drawCircularBezelTicks(cv, COLOR_EMERALD);

    // Scrolling ground strip at y=198
    cv->drawLine(46, 198, 194, 198, COLOR_EMERALD);
    int16_t groundScroll = (int16_t)((nowMs / 18) % 14);
    for (int16_t gx = 50 - groundScroll; gx < 190; gx += 14) {
      cv->drawLine(gx, 199, gx - 5, 204, COLOR_TEXT_MUTED);
    }

    // Bird smooth rotary interpolation + gentle gravity
    g_birdVy += 170.0f * dt;
    if (g_birdVy > 125.0f) g_birdVy = 125.0f;
    g_birdTargetY += g_birdVy * dt;

    if (g_birdTargetY < 34.0f) {
      g_birdTargetY = 34.0f;
      g_birdVy      = 0.0f;
    } else if (g_birdTargetY > 190.0f) {
      if (g_gameLives > 1) {
        g_gameLives--;
        g_birdTargetY = 106.0f;
        g_birdY       = 106.0f;
        g_birdVy      = -75.0f;
      } else {
        g_gameMode = 2;
      }
    }

    // Exponentially smooth g_birdY toward g_birdTargetY (same 0.45f glide as rotary paddle)
    g_birdY += (g_birdTargetY - g_birdY) * 0.45f;

    float pipeSpeed = 68.0f + (g_gameScore * 0.12f);
    if (pipeSpeed > 115.0f) pipeSpeed = 115.0f;
    const int16_t kGapHalf = 30;

    for (int p = 0; p < 2; p++) {
      g_pipeX[p] -= pipeSpeed * dt;

      if (g_pipeX[p] < 18.0f) {
        g_pipeX[p]      += 216.0f;
        g_pipeGapY[p]    = 78.0f + (float)((nowMs + p * 47 + g_gameScore * 13) % 68);
        g_pipeScored[p]  = false;
      }

      if (!g_pipeScored[p] && (g_pipeX[p] + 10.0f) < 68.0f) {
        g_pipeScored[p] = true;
        g_gameScore += 10;
        if (g_gameScore > g_gameBest) g_gameBest = g_gameScore;
      }

      int16_t px     = (int16_t)g_pipeX[p];
      int16_t gapTop = (int16_t)g_pipeGapY[p] - kGapHalf;
      int16_t gapBot = (int16_t)g_pipeGapY[p] + kGapHalf;

      // Render top & bottom Flappy Bird pipes inside the round viewport
      if (px >= 22 && px <= 198) {
        int16_t topH = gapTop - 32;
        if (topH > 0) {
          cv->fillRect(px, 32, 20, topH, COLOR_EMERALD);
          cv->drawRect(px, 32, 20, topH, COLOR_TEXT_WHITE);
          cv->fillRect(px - 2, gapTop - 6, 24, 6, COLOR_EMERALD);
          cv->drawRect(px - 2, gapTop - 6, 24, 6, COLOR_TEXT_WHITE);
        }

        int16_t botH = 197 - gapBot;
        if (botH > 0) {
          cv->fillRect(px, gapBot, 20, botH, COLOR_EMERALD);
          cv->drawRect(px, gapBot, 20, botH, COLOR_TEXT_WHITE);
          cv->fillRect(px - 2, gapBot, 24, 6, COLOR_EMERALD);
          cv->drawRect(px - 2, gapBot, 24, 6, COLOR_TEXT_WHITE);
        }
      }

      // Pipe collision check against bird at x=68, radius=7
      if (g_pipeX[p] <= 75.0f && (g_pipeX[p] + 20.0f) >= 61.0f) {
        if ((g_birdY - 7.0f) < (float)gapTop || (g_birdY + 7.0f) > (float)gapBot) {
          if (g_gameLives > 1) {
            g_gameLives--;
            g_birdTargetY = g_pipeGapY[p];
            g_birdY       = g_pipeGapY[p];
            g_birdVy      = -60.0f;
            g_pipeX[p]   -= 28.0f;
          } else {
            g_gameMode = 2;
          }
        }
      }
    }

    // Draw Flappy Bird character at (68, g_birdY)
    int16_t by = (int16_t)g_birdY;
    int16_t wingOffset = (g_birdVy < -15.0f) ? -4 : 1;
    cv->fillCircle(68, by, 8, COLOR_AMBER);
    cv->drawCircle(68, by, 8, COLOR_TEXT_WHITE);
    cv->fillRoundRect(60, by + wingOffset, 8, 5, 2, boostActive ? COLOR_CYAN_ACCENT : COLOR_TEXT_WHITE);
    cv->fillCircle(71, by - 2, 2, COLOR_TEXT_WHITE);
    cv->drawPixel(72, by - 2, COLOR_BG_OBSIDIAN);
    cv->fillTriangle(76, by - 2, 82, by + 1, 76, by + 4, COLOR_ROSE);
  }

  // Top Arcade HUD Pill
  cv->fillRoundRect(54, 14, 132, 16, 6, COLOR_BG_OBSIDIAN);
  cv->drawRoundRect(54, 14, 132, 16, 6, COLOR_PANEL_SLATE);
  cv->setTextSize(1);
  cv->setTextColor(COLOR_TEXT_WHITE);
  cv->setCursor(62, 18);
  cv->printf("SCR:%04u  LIVES:%u", g_gameScore, g_gameLives);
}

/**
 * ============================================================================
 * RADIO GARDEN & WIFI INTERNET RADIO SCREEN (240x240 Square ST7789)
 * ============================================================================
 */
inline void renderWifiRadioScreen(Arduino_Canvas *cv) {
  initWifiRadioState();
  cv->fillScreen(COLOR_BG_OBSIDIAN);

  bool wifiOk = (WiFi.status() == WL_CONNECTED);
  const RadioStationEntry &st = g_radio.stations[g_radio.currentIndex % max((uint8_t)1, g_radio.stationCount)];
  uint16_t accent = wifiOk ? st.accentColor : COLOR_AMBER;
  drawCircularBezelTicks(cv, accent);

  // 1. No-WiFi Connected Prompt
  if (!wifiOk) {
    cv->fillRoundRect(14, 14, 212, 26, 7, COLOR_PANEL_SLATE);
    cv->drawRoundRect(14, 14, 212, 26, 7, COLOR_AMBER);
    cv->setTextSize(1);
    cv->setTextColor(COLOR_AMBER);
    cv->setCursor(44, 23);
    cv->print("RADIO GARDEN WIFI");

    // Radio Tower Icon
    cv->fillCircle(120, 74, 22, COLOR_PANEL_SLATE);
    cv->drawCircle(120, 74, 22, COLOR_AMBER);
    drawMenuLogo(cv, 3, 120, 74, COLOR_AMBER, COLOR_PANEL_SLATE);

    cv->setTextSize(2);
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(32, 108);
    cv->print("WIFI OFFLINE");

    cv->setTextSize(1);
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(24, 134);
    cv->print("Connect to 2.4GHz WiFi to");
    cv->setCursor(28, 148);
    cv->print("stream Radio Garden MP3!");

    cv->fillRoundRect(34, 174, 172, 28, 8, COLOR_CYAN_ACCENT);
    cv->setTextColor(COLOR_BG_OBSIDIAN);
    cv->setCursor(52, 184);
    cv->print("OK: OPEN WIFI SCAN");

    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(62, 214);
    cv->print("MENU: BACK TO APPS");
    return;
  }

  // 2. Active Radio Garden API Search Busy Banner
  if (g_radio.rgSearchBusy) {
    const RadioGardenCityPreset &city = kRadioGardenCities[g_radio.rgCityIndex % RADIO_RG_CITY_COUNT];
    cv->fillRoundRect(16, 62, 208, 106, 10, COLOR_PANEL_SLATE);
    cv->drawRoundRect(16, 62, 208, 106, 10, COLOR_EMERALD);

    cv->setTextSize(1);
    cv->setTextColor(COLOR_EMERALD);
    cv->setCursor(46, 78);
    cv->print("RADIO.GARDEN LIVE API");

    cv->setTextSize(2);
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(34, 102);
    cv->printf("%.12s", city.label);

    cv->setTextSize(1);
    cv->setTextColor(COLOR_CYAN_ACCENT);
    cv->setCursor(42, 134);
    cv->print("Fetching live stations...");
    return;
  }

  // 3. Radio Garden Global City / Genre Explorer View
  if (g_radio.uiView == RADIO_VIEW_RG_CITIES) {
    cv->fillRoundRect(10, 10, 220, 22, 6, COLOR_EMERALD);
    cv->setTextSize(1);
    cv->setTextColor(COLOR_BG_OBSIDIAN);
    cv->setCursor(22, 17);
    cv->print("RADIO GARDEN GLOBAL CITIES");

    const uint8_t kVis = 5;
    int16_t startIdx = (int16_t)g_radio.rgCityIndex - 2;
    if (startIdx + kVis > RADIO_RG_CITY_COUNT) startIdx = RADIO_RG_CITY_COUNT - kVis;
    if (startIdx < 0) startIdx = 0;

    for (uint8_t r = 0; r < kVis; r++) {
      uint8_t idx = (uint8_t)(startIdx + r);
      if (idx >= RADIO_RG_CITY_COUNT) break;
      int16_t ry = 38 + (int16_t)(r * 33);
      bool sel = (idx == g_radio.rgCityIndex);

      cv->fillRoundRect(12, ry, 216, 28, 6, sel ? COLOR_EMERALD : COLOR_PANEL_SLATE);
      cv->drawRoundRect(12, ry, 216, 28, 6, sel ? COLOR_TEXT_WHITE : COLOR_EMERALD);
      cv->setTextColor(sel ? COLOR_BG_OBSIDIAN : COLOR_TEXT_WHITE);
      cv->setCursor(20, ry + 10);
      cv->printf("%s %-12s", sel ? ">" : " ", kRadioGardenCities[idx].label);
      cv->setTextColor(sel ? COLOR_BG_OBSIDIAN : COLOR_TEXT_MUTED);
      cv->setCursor(156, ry + 10);
      cv->printf("%s", kRadioGardenCities[idx].region);
    }

    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(18, 214);
    cv->print("UP/DN:CITY OK:SEARCH MENU:BK");
    return;
  }

  // 4. Scrollable Station List Browser View
  if (g_radio.uiView == RADIO_VIEW_STATIONS) {
    uint8_t totalItems = g_radio.showingRgResults ? (uint8_t)(g_radio.stationCount + 1) : g_radio.stationCount;

    cv->fillRoundRect(10, 10, 220, 22, 6, accent);
    cv->setTextSize(1);
    cv->setTextColor(COLOR_BG_OBSIDIAN);
    cv->setCursor(18, 17);
    cv->printf("STATIONS (%s)", g_radio.activeSourceLabel);

    const uint8_t kVis = 5;
    int16_t startIdx = (int16_t)g_radio.browserIndex - 2;
    if (startIdx + kVis > totalItems) startIdx = (int16_t)totalItems - kVis;
    if (startIdx < 0) startIdx = 0;

    for (uint8_t r = 0; r < kVis; r++) {
      uint8_t idx = (uint8_t)(startIdx + r);
      if (idx >= totalItems) break;
      int16_t ry = 38 + (int16_t)(r * 33);
      bool sel = (idx == g_radio.browserIndex);
      bool isBackPresets = (g_radio.showingRgResults && idx == g_radio.stationCount);

      uint16_t rowAccent = isBackPresets ? COLOR_CYAN_ACCENT : g_radio.stations[idx].accentColor;
      cv->fillRoundRect(12, ry, 216, 28, 6, sel ? rowAccent : COLOR_PANEL_SLATE);
      cv->drawRoundRect(12, ry, 216, 28, 6, sel ? COLOR_TEXT_WHITE : rowAccent);

      if (isBackPresets) {
        cv->setTextColor(sel ? COLOR_BG_OBSIDIAN : COLOR_CYAN_ACCENT);
        cv->setCursor(22, ry + 10);
        cv->print("< LOAD CURATED MP3 PRESETS");
      } else {
        bool playingThis = (g_radio.active && idx == g_radio.currentIndex);
        cv->setTextColor(sel ? COLOR_BG_OBSIDIAN : COLOR_TEXT_WHITE);
        cv->setCursor(18, ry + 5);
        cv->printf("%s%02u %.22s", playingThis ? "*" : " ", (unsigned)(idx + 1), g_radio.stations[idx].name);
        cv->setTextColor(sel ? COLOR_BG_OBSIDIAN : COLOR_TEXT_MUTED);
        cv->setCursor(34, ry + 16);
        cv->printf("%.24s", g_radio.stations[idx].place);
      }
    }

    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(20, 214);
    cv->print("UP/DN:LIST OK:PLAY MENU:BACK");
    return;
  }

  // 5. Volume Control Overlay View
  if (g_radio.uiView == RADIO_VIEW_VOLUME) {
    cv->fillRoundRect(16, 48, 208, 132, 10, COLOR_PANEL_SLATE);
    cv->drawRoundRect(16, 48, 208, 132, 10, COLOR_EMERALD);

    cv->setTextSize(1);
    cv->setTextColor(COLOR_EMERALD);
    cv->setCursor(64, 62);
    cv->print("RADIO SPEAKER VOL");

    cv->setTextSize(3);
    cv->setTextColor(COLOR_TEXT_WHITE);
    cv->setCursor(78, 86);
    cv->printf("%3u%%", (unsigned)g_music.volumePct);

    cv->drawRoundRect(28, 126, 184, 18, 4, COLOR_TEXT_WHITE);
    uint16_t vw = (uint16_t)((180UL * g_music.volumePct) / 100UL);
    if (vw > 2) cv->fillRoundRect(30, 128, vw, 14, 3, COLOR_EMERALD);

    cv->setTextSize(1);
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(38, 156);
    cv->print("UP/DN: ADJUST  OK: DONE");
    return;
  }

  // 6. MAIN NOW-PLAYING WIFI RADIO VIEW (Sample-inspired + Live Spectrum & Tools)
  // Header Bar (CH X/Y + Live Status / Bitrate)
  cv->fillRoundRect(10, 9, 220, 24, 6, accent);
  cv->setTextSize(1);
  cv->setTextColor(COLOR_BG_OBSIDIAN);
  cv->setCursor(16, 17);
  cv->printf("CH %02u/%02u", (unsigned)(g_radio.currentIndex + 1), (unsigned)g_radio.stationCount);

  cv->setCursor(82, 17);
  if (g_radio.streaming) {
    cv->printf("%uk %u.%ukHz",
               (unsigned)g_radio.bitrateKbps,
               (unsigned)(g_radio.sampleRateHz / 1000u),
               (unsigned)((g_radio.sampleRateHz % 1000u) / 100u));
  } else {
    cv->printf("%.13s", g_radio.statusMsg);
  }

  cv->setCursor(184, 17);
  cv->print(g_radio.streaming ? "LIVE" : (g_radio.connecting ? "SYNC" : "IDLE"));

  // Station Name & City / Source
  cv->setTextSize(2);
  cv->setTextColor(COLOR_AMBER);
  cv->setCursor(12, 39);
  cv->printf("%.17s", st.name);

  cv->setTextSize(1);
  cv->setTextColor(COLOR_CYAN_ACCENT);
  cv->setCursor(12, 59);
  cv->printf("%.20s", st.place);
  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(154, 59);
  cv->printf("%.11s", g_radio.activeSourceLabel);

  // Live ICY Track / StreamTitle Box (2-line wrapped text)
  cv->fillRoundRect(10, 72, 220, 44, 7, COLOR_PANEL_SLATE);
  cv->drawRoundRect(10, 72, 220, 44, 7, g_radio.streaming ? COLOR_EMERALD : accent);
  cv->setTextSize(1);
  cv->setTextColor(COLOR_TEXT_WHITE);

  char line1[35];
  char line2[35];
  size_t npLen = strlen(g_radio.nowPlaying);
  size_t l1Len = (npLen > 33) ? 33 : npLen;
  memcpy(line1, g_radio.nowPlaying, l1Len);
  line1[l1Len] = '\0';
  if (npLen > 33) {
    size_t rem = npLen - 33;
    if (rem > 33) rem = 33;
    memcpy(line2, g_radio.nowPlaying + 33, rem);
    line2[rem] = '\0';
  } else {
    line2[0] = '\0';
  }
  cv->setCursor(16, 80);
  cv->print(line1);
  if (line2[0]) {
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(16, 94);
    cv->print(line2);
  } else {
    static const char *kRadioEqNames[4] = {"BASS+", "FLAT", "CHIP", "LOFI"};
    cv->setTextColor(COLOR_TEXT_MUTED);
    cv->setCursor(16, 96);
    cv->printf("EQ:%s  BUF:%u%%", kRadioEqNames[g_music.eqPreset % 4], (unsigned)g_radio.bufferFillPct);
  }

  // Live 16-Band Real-Time Audio Spectrum
  cv->fillRoundRect(10, 121, 220, 34, 6, COLOR_PANEL_SLATE);
  for (uint8_t b = 0; b < 16; b++) {
    uint8_t lvl = g_radio.streaming ? g_music.spectrum[b] : 8;
    int16_t bh = (int16_t)((lvl * 26) / 100);
    if (bh < 3) bh = 3;
    uint16_t barCol = (b % 3 == 0) ? accent : ((b % 3 == 1) ? COLOR_CYAN_ACCENT : COLOR_EMERALD);
    cv->fillRect(16 + (int16_t)(b * 13), 151 - bh, 9, bh, barCol);
  }

  // Volume Progress Bar (Matches sample's green volume gauge!)
  cv->setTextSize(1);
  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(12, 160);
  cv->printf("VOL:%3u%%", (unsigned)g_music.volumePct);
  cv->drawRect(68, 160, 162, 10, COLOR_TEXT_WHITE);
  uint16_t volBarW = (uint16_t)((158UL * g_music.volumePct) / 100UL);
  if (volBarW > 0) cv->fillRect(70, 162, volBarW, 6, COLOR_EMERALD);

  // Active Tool Selector Pill Bar
  static const char *kRadioToolLabels[RADIO_TOOL_COUNT] = {
    "PLAY/STOP", "NEXT CH >", "< PREV CH", "VOLUME +/-", "STATIONS", "R.GARDEN", "EQ PRESET"
  };
  const char *toolTxt = kRadioToolLabels[g_radio.activeTool % RADIO_TOOL_COUNT];
  if (g_radio.activeTool == RADIO_TOOL_PLAY_STOP) {
    toolTxt = (g_radio.active || g_radio.connecting) ? "STOP RADIO" : "PLAY RADIO";
  }

  cv->fillRoundRect(10, 176, 220, 28, 7, accent);
  cv->drawRoundRect(10, 176, 220, 28, 7, COLOR_TEXT_WHITE);
  cv->setTextSize(2);
  cv->setTextColor(COLOR_BG_OBSIDIAN);
  int16_t tLen = (int16_t)strlen(toolTxt);
  cv->setCursor(TFT_CENTER_X - (tLen * 6), 183);
  cv->print(toolTxt);

  cv->setTextSize(1);
  cv->setTextColor(COLOR_TEXT_MUTED);
  cv->setCursor(18, 214);
  cv->print("UP/DN:TOOL OK:ACT MENU:APPS");
}

#endif // UI_GC9A01_ROUND_H
