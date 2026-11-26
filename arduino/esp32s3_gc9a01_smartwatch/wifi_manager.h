/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/wifi_manager.h
 * PROJECT: ChronoS3 — 2.4GHz WiFi Scanner, Saved NVS Auto-Connect & NTP Clock
 * ============================================================================
 * Features:
 *  - Asynchronous non-blocking 2.4GHz WiFi scan (WiFi.scanNetworks(true))
 *  - Displays up to 16 nearby networks sorted by signal strength (RSSI)
 *  - Full 2x2 Button Matrix On-Screen Keyboard (a-z, A-Z, 0-9, symbols)
 *  - NVS Credential Persistence ("chronos3_wifi"): saves SSID & password once
 *    connected and silently auto-reconnects on reboot!
 *  - Automatic NTP Time & Date Sync (pool.ntp.org / time.google.com / time.nist.gov)
 *    supporting both UTC and Local Timezone (auto-detected via IP or chosen in Settings).
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <time.h>
#include <sys/time.h>
#include "rotary_input.h"
#include "watch_settings.h"

#define MAX_WIFI_NETWORKS   16
#define WIFI_MAX_PASS_LEN   63
#define WIFI_KB_CHAR_COUNT  36   // 9 columns x 4 rows of characters
#define WIFI_KB_ACTION_CNT   5   // [CASE], [SPC], [DEL], [CLR], [JOIN]
#define WIFI_KB_TOTAL_KEYS  (WIFI_KB_CHAR_COUNT + WIFI_KB_ACTION_CNT)

enum WifiUiMode : uint8_t {
  WIFI_UI_LIST       = 0,
  WIFI_UI_KEYBOARD   = 1,
  WIFI_UI_CONNECTING = 2
};

struct WifiNetworkEntry {
  char    ssid[33];
  int32_t rssi;
  uint8_t channel;
  bool    secure;
};

struct WatchDateTime {
  bool     synced;       // true when valid NTP date/time (>= 2024) is active
  uint8_t  hour;         // 0..23
  uint8_t  minute;       // 0..59
  uint8_t  second;       // 0..59
  float    smoothSec;    // 0.000 .. 59.999
  uint16_t year;         // e.g. 2026
  uint8_t  month;        // 1..12
  uint8_t  day;          // 1..31
  uint8_t  wday;         // 0=SUN .. 6=SAT
  char     dateShort[16]; // e.g. "MON 23 NOV"
  char     dateIso[12];   // e.g. "2026-11-23"
  const char *tzTag;      // e.g. "UTC", "IST", "PST", "LOC"
};

struct WifiManagerState {
  bool       radioEnabled;
  bool       scanning;
  uint32_t   scanStartMs;
  WifiUiMode uiMode;

  WifiNetworkEntry networks[MAX_WIFI_NETWORKS];
  uint8_t    networkCount;
  uint8_t    cursorRow;          // 0..networkCount-1 = APs, +0=RESCAN, +1=WIFI ON/OFF, +2=FORGET (if saved)

  // Target network + keyboard password entry
  char       targetSsid[33];
  bool       targetSecure;
  char       password[WIFI_MAX_PASS_LEN + 1];
  uint8_t    passwordLen;
  uint8_t    kbPage;             // 0=lower+nums, 1=UPPER+syms, 2=extra syms
  uint8_t    kbCursor;           // 0..WIFI_KB_TOTAL_KEYS-1

  // NVS Saved Credentials (Auto-reconnect on reboot)
  bool       hasSavedCreds;
  bool       autoConnecting;
  uint32_t   autoConnectStartMs;
  char       savedSsid[33];
  char       savedPass[WIFI_MAX_PASS_LEN + 1];

  // Connection state
  bool       connected;
  bool       connectFinished;
  bool       connectOk;
  uint32_t   connectStartMs;
  char       connectedSsid[33];
  char       connectedIp[20];
  char       statusMsg[32];

  // NTP Time & Auto Local Timezone state
  bool       ntpStarted;
  bool       timeSynced;
  bool       autoTzTaskRunning;
};

static WifiManagerState g_wifi = {
  false,
  false,
  0,
  WIFI_UI_LIST,
  {},
  0,
  0,
  "",
  true,
  "",
  0,
  0,
  0,
  false,
  false,
  0,
  "",
  "",
  false,
  false,
  false,
  0,
  "",
  "0.0.0.0",
  "WIFI OFF (0mA)",
  false,
  false,
  false
};

static volatile bool    g_autoTzResultReady = false;
static volatile int32_t g_autoTzResultSec   = 0;

// 3 Keyboard pages (36 chars each: 9 columns x 4 rows)
static const char kWifiKbPages[3][WIFI_KB_CHAR_COUNT + 1] = {
  "abcdefghijklmnopqrstuvwxyz0123456789",
  "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%&*-_.",
  "?/+=()[]{}:;,~^|\\\"'<>`0123456789@#$_"
};

// ---------------- NVS SAVED WIFI CREDENTIALS ----------------

inline void loadSavedWifiCredentials() {
  Preferences prefs;
  g_wifi.hasSavedCreds = false;
  g_wifi.savedSsid[0]  = '\0';
  g_wifi.savedPass[0]  = '\0';

  if (prefs.begin("chronos3_wifi", true /* readOnly */)) {
    bool saved = prefs.getBool("saved", false);
    String s   = prefs.getString("ssid", "");
    String p   = prefs.getString("pass", "");
    prefs.end();

    if (saved && s.length() > 0 && s.length() < sizeof(g_wifi.savedSsid)) {
      strncpy(g_wifi.savedSsid, s.c_str(), sizeof(g_wifi.savedSsid) - 1);
      g_wifi.savedSsid[sizeof(g_wifi.savedSsid) - 1] = '\0';
      strncpy(g_wifi.savedPass, p.c_str(), sizeof(g_wifi.savedPass) - 1);
      g_wifi.savedPass[sizeof(g_wifi.savedPass) - 1] = '\0';
      g_wifi.hasSavedCreds = true;
      Serial.printf("[WIFI] Loaded saved NVS network: \"%s\" (pass len=%u)\n",
                    g_wifi.savedSsid, (unsigned)strlen(g_wifi.savedPass));
    }
  }
}

inline void saveWifiCredentials(const char *ssid, const char *pass) {
  if (!ssid || ssid[0] == '\0') return;
  const char *safePass = pass ? pass : "";

  strncpy(g_wifi.savedSsid, ssid, sizeof(g_wifi.savedSsid) - 1);
  g_wifi.savedSsid[sizeof(g_wifi.savedSsid) - 1] = '\0';
  strncpy(g_wifi.savedPass, safePass, sizeof(g_wifi.savedPass) - 1);
  g_wifi.savedPass[sizeof(g_wifi.savedPass) - 1] = '\0';
  g_wifi.hasSavedCreds = true;

  Preferences prefs;
  if (prefs.begin("chronos3_wifi", false /* readWrite */)) {
    prefs.putBool("saved", true);
    prefs.putString("ssid", g_wifi.savedSsid);
    prefs.putString("pass", g_wifi.savedPass);
    prefs.end();
    Serial.printf("[WIFI] Saved credentials to NVS for \"%s\"\n", g_wifi.savedSsid);
  }
}

inline void forgetSavedWifiCredentials() {
  g_wifi.hasSavedCreds = false;
  g_wifi.savedSsid[0]  = '\0';
  g_wifi.savedPass[0]  = '\0';
  Preferences prefs;
  if (prefs.begin("chronos3_wifi", false /* readWrite */)) {
    prefs.clear();
    prefs.end();
  }
  strncpy(g_wifi.statusMsg, "SAVED WIFI CLEARED", sizeof(g_wifi.statusMsg));
  Serial.println("[WIFI] Cleared saved WiFi credentials from NVS");
}

// ---------------- NTP TIME & LOCAL TIMEZONE SYNC ----------------

/**
 * Lightweight background Core-0 task that fetches the local UTC offset in seconds
 * (e.g. 19800 for IST +05:30, -28800 for PST -08:00) without ever blocking the UI!
 */
inline void autoTimezoneLookupTask(void *param) {
  (void)param;
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.setConnectTimeout(2500);
    http.setTimeout(2500);
    if (http.begin("http://ip-api.com/line/?fields=offset")) {
      int code = http.GET();
      if (code == 200) {
        String body = http.getString();
        body.trim();
        if (body.length() > 0 && (body[0] == '-' || (body[0] >= '0' && body[0] <= '9'))) {
          int32_t sec = (int32_t)body.toInt();
          if (sec >= -43200 && sec <= 50400) {
            g_autoTzResultSec   = sec;
            g_autoTzResultReady = true;
            Serial.printf("[NTP] Auto-detected local UTC offset: %+ld sec\n", (long)sec);
          }
        }
      }
      http.end();
    }
  }
  g_wifi.autoTzTaskRunning = false;
  vTaskDelete(NULL);
}

inline void applyTimezoneAndSyncNtp() {
  int32_t offsetSec = getActiveTimezoneOffsetSec();
  configTime(offsetSec, 0, "pool.ntp.org", "time.google.com", "time.nist.gov");
  g_wifi.ntpStarted = true;
  Serial.printf("[NTP] Sync configured: TZ=%s (offset %+ld sec)\n",
                getActiveTimezoneLabel(), (long)offsetSec);

  // If user selected AUTO (tzIndex == 0) and WiFi is online, detect local offset asynchronously
  if (g_settings.tzIndex == 0 && WiFi.status() == WL_CONNECTED && !g_wifi.autoTzTaskRunning) {
    g_wifi.autoTzTaskRunning = true;
    BaseType_t ok = xTaskCreatePinnedToCore(
      autoTimezoneLookupTask,
      "ntp_tz_auto",
      4096,
      NULL,
      1,
      NULL,
      0
    );
    if (ok != pdPASS) {
      g_wifi.autoTzTaskRunning = false;
    }
  }
}

/**
 * Returns real NTP local/UTC Date & Time once synced (year >= 2024),
 * or smooth uptime fallback before first WiFi NTP sync.
 */
inline void getWatchDateTime(WatchDateTime &dt) {
  static const char *kWdays[7]  = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
  static const char *kMonths[12] = {
    "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
    "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
  };

  struct timeval tv;
  gettimeofday(&tv, NULL);
  struct tm tmInfo;
  localtime_r(&tv.tv_sec, &tmInfo);

  dt.tzTag = getActiveTimezoneShortTag();

  if (tmInfo.tm_year >= (2024 - 1900)) {
    dt.synced    = true;
    dt.hour      = (uint8_t)tmInfo.tm_hour;
    dt.minute    = (uint8_t)tmInfo.tm_min;
    dt.second    = (uint8_t)tmInfo.tm_sec;
    dt.smoothSec = (float)tmInfo.tm_sec + ((float)tv.tv_usec / 1000000.0f);
    dt.year      = (uint16_t)(tmInfo.tm_year + 1900);
    dt.month     = (uint8_t)(tmInfo.tm_mon + 1);
    dt.day       = (uint8_t)tmInfo.tm_mday;
    dt.wday      = (uint8_t)(tmInfo.tm_wday % 7);

    snprintf(dt.dateShort, sizeof(dt.dateShort), "%s %02u %s",
             kWdays[dt.wday], (unsigned)dt.day, kMonths[(dt.month - 1) % 12]);
    snprintf(dt.dateIso, sizeof(dt.dateIso), "%04u-%02u-%02u",
             (unsigned)dt.year, (unsigned)dt.month, (unsigned)dt.day);
    g_wifi.timeSynced = true;
  } else {
    uint32_t nowMs = millis();
    dt.synced    = false;
    dt.smoothSec = (nowMs % 60000u) / 1000.0f;
    dt.second    = (uint8_t)dt.smoothSec;
    dt.minute    = (uint8_t)((nowMs / 60000u) % 60u);
    dt.hour      = (uint8_t)((10u + (nowMs / 3600000u)) % 24u);
    dt.year      = 2026;
    dt.month     = 1;
    dt.day       = 1;
    dt.wday      = 4;
    strncpy(dt.dateShort, "SYNC WIFI", sizeof(dt.dateShort));
    strncpy(dt.dateIso,   "--/--/----", sizeof(dt.dateIso));
  }
}

// ---------------- WIFI RADIO, SCAN & AUTO-CONNECT ----------------

inline void turnOffWifiRadio() {
  WiFi.scanDelete();
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  g_wifi.radioEnabled    = false;
  g_wifi.scanning        = false;
  g_wifi.autoConnecting  = false;
  g_wifi.connected       = false;
  g_wifi.connectFinished = false;
  g_wifi.connectOk       = false;
  g_wifi.uiMode          = WIFI_UI_LIST;
  g_wifi.networkCount    = 0;
  g_wifi.cursorRow       = 0;
  g_wifi.connectedSsid[0] = '\0';
  strncpy(g_wifi.connectedIp, "0.0.0.0", sizeof(g_wifi.connectedIp));
  strncpy(g_wifi.statusMsg, "WIFI OFF (0mA)", sizeof(g_wifi.statusMsg));
  Serial.println("[WIFI] Radio powered OFF (0mA Cool Mode)");
}

/**
 * Non-blocking boot auto-reconnect using NVS-saved WiFi SSID & password.
 * If no saved network exists, keeps WiFi radio OFF (0mA Cool Mode).
 */
inline void autoConnectSavedWifiOnBoot(bool &wifiEnabledOut) {
  loadSavedWifiCredentials();
  if (!g_wifi.hasSavedCreds || g_wifi.savedSsid[0] == '\0') {
    WiFi.mode(WIFI_OFF);
    wifiEnabledOut = false;
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_11dBm);
  WiFi.disconnect(false, false);
  delay(15);

  if (g_wifi.savedPass[0] != '\0') {
    WiFi.begin(g_wifi.savedSsid, g_wifi.savedPass);
  } else {
    WiFi.begin(g_wifi.savedSsid);
  }

  strncpy(g_wifi.targetSsid, g_wifi.savedSsid, sizeof(g_wifi.targetSsid) - 1);
  g_wifi.targetSsid[sizeof(g_wifi.targetSsid) - 1] = '\0';
  strncpy(g_wifi.password, g_wifi.savedPass, sizeof(g_wifi.password) - 1);
  g_wifi.password[sizeof(g_wifi.password) - 1] = '\0';
  g_wifi.passwordLen = (uint8_t)strlen(g_wifi.password);

  g_wifi.radioEnabled       = true;
  g_wifi.autoConnecting     = true;
  g_wifi.autoConnectStartMs = millis();
  g_wifi.connected          = false;
  snprintf(g_wifi.statusMsg, sizeof(g_wifi.statusMsg), "AUTO: %.20s", g_wifi.savedSsid);
  wifiEnabledOut = true;
  Serial.printf("[WIFI] Boot auto-connecting to saved network \"%s\"...\n", g_wifi.savedSsid);
}

inline void startWifiScan() {
  WiFi.mode(WIFI_STA);
  // 8.5 dBm Eco TX keeps ESP32-S3 cool during scanning & normal close-range WiFi use
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.scanDelete();

  g_wifi.radioEnabled = true;
  g_wifi.scanning     = true;
  g_wifi.scanStartMs  = millis();
  g_wifi.uiMode       = WIFI_UI_LIST;
  strncpy(g_wifi.statusMsg, "SCANNING 2.4GHz...", sizeof(g_wifi.statusMsg));

  int16_t res = WiFi.scanNetworks(true /* async */, false /* hide hidden */);
  if (res == WIFI_SCAN_FAILED) {
    g_wifi.scanning = false;
    strncpy(g_wifi.statusMsg, "SCAN FAILED - RETRY", sizeof(g_wifi.statusMsg));
    Serial.println("[WIFI] Async scan failed to start");
  } else {
    Serial.println("[WIFI] Started async 2.4GHz network scan...");
  }
}

inline void openWifiScreenAndScan(bool &wifiEnabledOut) {
  g_wifi.uiMode = WIFI_UI_LIST;
  if (!g_wifi.radioEnabled || g_wifi.networkCount == 0) {
    startWifiScan();
  }
  wifiEnabledOut = g_wifi.radioEnabled;
}

inline void beginWifiConnect(const char *ssid, const char *pass) {
  if (!ssid || ssid[0] == '\0') return;
  WiFi.scanDelete();
  g_wifi.scanning       = false;
  g_wifi.autoConnecting = false;

  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_11dBm);
  WiFi.disconnect(false, false);
  delay(20);

  if (pass && pass[0] != '\0') {
    WiFi.begin(ssid, pass);
  } else {
    WiFi.begin(ssid);
  }

  g_wifi.radioEnabled    = true;
  g_wifi.uiMode          = WIFI_UI_CONNECTING;
  g_wifi.connectStartMs  = millis();
  g_wifi.connectFinished = false;
  g_wifi.connectOk       = false;
  g_wifi.connected       = false;
  strncpy(g_wifi.statusMsg, "CONNECTING...", sizeof(g_wifi.statusMsg));
  Serial.printf("[WIFI] Connecting to \"%s\" (pass len=%u)...\n", ssid, (unsigned)(pass ? strlen(pass) : 0));
}

inline void onWifiConnectedSuccess(const char *ssid, const char *pass, bool persistToNvs) {
  g_wifi.connected       = true;
  g_wifi.autoConnecting  = false;
  g_wifi.connectFinished = true;
  g_wifi.connectOk       = true;

  strncpy(g_wifi.connectedSsid, ssid, sizeof(g_wifi.connectedSsid) - 1);
  g_wifi.connectedSsid[sizeof(g_wifi.connectedSsid) - 1] = '\0';
  String ipStr = WiFi.localIP().toString();
  strncpy(g_wifi.connectedIp, ipStr.c_str(), sizeof(g_wifi.connectedIp) - 1);
  g_wifi.connectedIp[sizeof(g_wifi.connectedIp) - 1] = '\0';
  snprintf(g_wifi.statusMsg, sizeof(g_wifi.statusMsg), "IP: %s", g_wifi.connectedIp);

  if (persistToNvs) {
    saveWifiCredentials(ssid, pass);
  }
  Serial.printf("[WIFI] Connected to \"%s\" -> IP %s\n", g_wifi.connectedSsid, g_wifi.connectedIp);

  // Immediately fetch NTP Time & Date (UTC or Local Timezone)!
  applyTimezoneAndSyncNtp();
}

inline void serviceWifiManager() {
  // Apply completed background AUTO local-timezone offset safely on main loop
  if (g_autoTzResultReady) {
    g_autoTzResultReady = false;
    int32_t detectedSec = g_autoTzResultSec;
    saveAutoTimezoneOffset(detectedSec);
    if (g_settings.tzIndex == 0) {
      configTime(detectedSec, 0, "pool.ntp.org", "time.google.com", "time.nist.gov");
      Serial.printf("[NTP] Updated local clock with auto offset %+ld sec\n", (long)detectedSec);
    }
  }

  if (!g_wifi.radioEnabled) return;

  // 0. Poll silent boot auto-reconnect
  if (g_wifi.autoConnecting) {
    wl_status_t st = WiFi.status();
    if (st == WL_CONNECTED) {
      onWifiConnectedSuccess(g_wifi.savedSsid, g_wifi.savedPass, false);
    } else if (st == WL_CONNECT_FAILED || (millis() - g_wifi.autoConnectStartMs) > 15000u) {
      g_wifi.autoConnecting = false;
      Serial.println("[WIFI] Saved network unreachable at boot — radio entering Cool Mode");
      if (!g_wifi.scanning && g_wifi.uiMode != WIFI_UI_CONNECTING) {
        turnOffWifiRadio();
        return;
      }
    }
  }

  // 1. Poll async WiFi scan completion
  if (g_wifi.scanning) {
    int16_t n = WiFi.scanComplete();
    if (n >= 0) {
      g_wifi.scanning = false;
      g_wifi.networkCount = 0;

      // Collect unique non-empty SSIDs sorted by strongest RSSI
      for (int16_t i = 0; i < n; i++) {
        String s = WiFi.SSID(i);
        if (s.length() == 0) continue;
        int32_t rssi = WiFi.RSSI(i);
        bool sec = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
        uint8_t ch = (uint8_t)WiFi.channel(i);

        // Deduplicate: keep strongest AP per SSID
        int existingIdx = -1;
        for (uint8_t j = 0; j < g_wifi.networkCount; j++) {
          if (strcmp(g_wifi.networks[j].ssid, s.c_str()) == 0) {
            existingIdx = (int)j;
            break;
          }
        }
        if (existingIdx >= 0) {
          if (rssi > g_wifi.networks[existingIdx].rssi) {
            g_wifi.networks[existingIdx].rssi = rssi;
            g_wifi.networks[existingIdx].channel = ch;
            g_wifi.networks[existingIdx].secure = sec;
          }
          continue;
        }

        if (g_wifi.networkCount < MAX_WIFI_NETWORKS) {
          WifiNetworkEntry &slot = g_wifi.networks[g_wifi.networkCount++];
          strncpy(slot.ssid, s.c_str(), sizeof(slot.ssid) - 1);
          slot.ssid[sizeof(slot.ssid) - 1] = '\0';
          slot.rssi    = rssi;
          slot.channel = ch;
          slot.secure  = sec;
        }
      }

      // Insertion sort descending by RSSI
      for (uint8_t i = 1; i < g_wifi.networkCount; i++) {
        WifiNetworkEntry key = g_wifi.networks[i];
        int j = (int)i - 1;
        while (j >= 0 && g_wifi.networks[j].rssi < key.rssi) {
          g_wifi.networks[j + 1] = g_wifi.networks[j];
          j--;
        }
        g_wifi.networks[j + 1] = key;
      }

      WiFi.scanDelete();
      g_wifi.cursorRow = 0;
      snprintf(g_wifi.statusMsg, sizeof(g_wifi.statusMsg), "FOUND %u NETWORKS", (unsigned)g_wifi.networkCount);
      Serial.printf("[WIFI] Scan complete: %u unique networks found\n", (unsigned)g_wifi.networkCount);
    } else if (n == WIFI_SCAN_FAILED || (millis() - g_wifi.scanStartMs) > 10000u) {
      g_wifi.scanning = false;
      WiFi.scanDelete();
      strncpy(g_wifi.statusMsg, "SCAN TIMEOUT - RETRY", sizeof(g_wifi.statusMsg));
    }
  }

  // 2. Poll live manual connection attempt
  if (g_wifi.uiMode == WIFI_UI_CONNECTING && !g_wifi.connectFinished) {
    wl_status_t st = WiFi.status();
    if (st == WL_CONNECTED) {
      onWifiConnectedSuccess(g_wifi.targetSsid, g_wifi.password, true /* save to NVS! */);
    } else if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL || (millis() - g_wifi.connectStartMs) > 12000u) {
      g_wifi.connected       = false;
      g_wifi.connectFinished = true;
      g_wifi.connectOk       = false;
      WiFi.disconnect(false, false);
      if (st == WL_NO_SSID_AVAIL) {
        strncpy(g_wifi.statusMsg, "SSID NOT FOUND", sizeof(g_wifi.statusMsg));
      } else {
        strncpy(g_wifi.statusMsg, "WRONG PASS / TIMEOUT", sizeof(g_wifi.statusMsg));
      }
      Serial.printf("[WIFI] Connection failed (status=%d)\n", (int)st);
    }
  } else if (g_wifi.connected && WiFi.status() != WL_CONNECTED) {
    g_wifi.connected = false;
    strncpy(g_wifi.connectedIp, "0.0.0.0", sizeof(g_wifi.connectedIp));
    strncpy(g_wifi.statusMsg, "DISCONNECTED", sizeof(g_wifi.statusMsg));
  }
}

/**
 * Handles 2x2 Matrix button input on SCREEN_WIFI.
 * Returns true if the caller should exit SCREEN_WIFI back to SCREEN_MENU.
 */
inline bool handleWifiRotaryEvent(RotaryEvent evt, bool &wifiEnabledOut) {
  // 1. Connecting progress screen
  if (g_wifi.uiMode == WIFI_UI_CONNECTING) {
    if (evt == EVT_SINGLE_CLICK || evt == EVT_DOUBLE_CLICK) {
      if (!g_wifi.connectFinished) {
        WiFi.disconnect(false, false);
        strncpy(g_wifi.statusMsg, "CONNECT CANCELED", sizeof(g_wifi.statusMsg));
      }
      g_wifi.uiMode = WIFI_UI_LIST;
    }
    wifiEnabledOut = g_wifi.radioEnabled;
    return false;
  }

  // 2. On-Screen Password Keyboard
  if (g_wifi.uiMode == WIFI_UI_KEYBOARD) {
    if (evt == EVT_CW) {
      g_wifi.kbCursor = (uint8_t)((g_wifi.kbCursor + 1) % WIFI_KB_TOTAL_KEYS);
    } else if (evt == EVT_CCW) {
      g_wifi.kbCursor = (uint8_t)((g_wifi.kbCursor + WIFI_KB_TOTAL_KEYS - 1) % WIFI_KB_TOTAL_KEYS);
    } else if (evt == EVT_SINGLE_CLICK) {
      if (g_wifi.kbCursor < WIFI_KB_CHAR_COUNT) {
        if (g_wifi.passwordLen < WIFI_MAX_PASS_LEN) {
          char ch = kWifiKbPages[g_wifi.kbPage % 3][g_wifi.kbCursor];
          g_wifi.password[g_wifi.passwordLen++] = ch;
          g_wifi.password[g_wifi.passwordLen]   = '\0';
        }
      } else {
        uint8_t act = g_wifi.kbCursor - WIFI_KB_CHAR_COUNT;
        if (act == 0) {
          // Cycle keyboard page: lower -> UPPER -> symbols
          g_wifi.kbPage = (uint8_t)((g_wifi.kbPage + 1) % 3);
        } else if (act == 1) {
          // Space
          if (g_wifi.passwordLen < WIFI_MAX_PASS_LEN) {
            g_wifi.password[g_wifi.passwordLen++] = ' ';
            g_wifi.password[g_wifi.passwordLen]   = '\0';
          }
        } else if (act == 2) {
          // Backspace / DEL
          if (g_wifi.passwordLen > 0) {
            g_wifi.password[--g_wifi.passwordLen] = '\0';
          }
        } else if (act == 3) {
          // Clear entire password
          g_wifi.passwordLen = 0;
          g_wifi.password[0] = '\0';
        } else {
          // JOIN network!
          beginWifiConnect(g_wifi.targetSsid, g_wifi.password);
        }
      }
    } else if (evt == EVT_DOUBLE_CLICK) {
      // MENU cancels keyboard and returns to WiFi network list
      g_wifi.uiMode = WIFI_UI_LIST;
    }
    wifiEnabledOut = g_wifi.radioEnabled;
    return false;
  }

  // 3. WiFi Network List Mode
  if (evt == EVT_DOUBLE_CLICK) {
    wifiEnabledOut = g_wifi.radioEnabled;
    return true; // Return to Main Menu
  }

  // Rows: [0 .. networkCount-1] = APs, [+0] = RESCAN, [+1] = WIFI OFF/ON, [+2] = FORGET (if saved)
  uint8_t extraActions = g_wifi.hasSavedCreds ? 3 : 2;
  uint8_t totalRows = (uint8_t)(g_wifi.networkCount + extraActions);
  if (g_wifi.cursorRow >= totalRows) g_wifi.cursorRow = 0;

  if (evt == EVT_CW) {
    g_wifi.cursorRow = (uint8_t)((g_wifi.cursorRow + 1) % totalRows);
  } else if (evt == EVT_CCW) {
    g_wifi.cursorRow = (uint8_t)((g_wifi.cursorRow + totalRows - 1) % totalRows);
  } else if (evt == EVT_SINGLE_CLICK) {
    if (g_wifi.cursorRow < g_wifi.networkCount) {
      const WifiNetworkEntry &net = g_wifi.networks[g_wifi.cursorRow];
      bool sameSsid  = (strcmp(g_wifi.targetSsid, net.ssid) == 0);
      bool isSavedAp = (g_wifi.hasSavedCreds && strcmp(g_wifi.savedSsid, net.ssid) == 0);

      strncpy(g_wifi.targetSsid, net.ssid, sizeof(g_wifi.targetSsid) - 1);
      g_wifi.targetSsid[sizeof(g_wifi.targetSsid) - 1] = '\0';
      g_wifi.targetSecure = net.secure;

      if (!net.secure) {
        // Open network: connect directly without password keyboard
        g_wifi.passwordLen = 0;
        g_wifi.password[0] = '\0';
        beginWifiConnect(g_wifi.targetSsid, "");
      } else {
        // Secured network: pre-fill saved password (cursor on [JOIN]) or open blank keyboard
        if (isSavedAp && g_wifi.savedPass[0] != '\0') {
          strncpy(g_wifi.password, g_wifi.savedPass, sizeof(g_wifi.password) - 1);
          g_wifi.password[sizeof(g_wifi.password) - 1] = '\0';
          g_wifi.passwordLen = (uint8_t)strlen(g_wifi.password);
          g_wifi.kbCursor = WIFI_KB_CHAR_COUNT + 4; // Pre-highlight [JOIN] for 1-click connect!
        } else if (!sameSsid) {
          g_wifi.passwordLen = 0;
          g_wifi.password[0] = '\0';
          g_wifi.kbCursor = 0;
        }
        g_wifi.kbPage = 0;
        g_wifi.uiMode = WIFI_UI_KEYBOARD;
      }
    } else {
      uint8_t act = g_wifi.cursorRow - g_wifi.networkCount;
      if (act == 0) {
        startWifiScan();
      } else if (act == 1) {
        if (g_wifi.radioEnabled) {
          turnOffWifiRadio();
        } else {
          startWifiScan();
        }
      } else if (act == 2) {
        forgetSavedWifiCredentials();
        if (g_wifi.cursorRow >= g_wifi.networkCount + 2) {
          g_wifi.cursorRow = 0;
        }
      }
    }
  }

  wifiEnabledOut = g_wifi.radioEnabled;
  return false;
}

#endif // WIFI_MANAGER_H
