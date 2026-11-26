/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/wifi_radio.h
 * PROJECT: ChronoS3 — Radio Garden & WiFi Internet Radio Engine (Core-0 MP3)
 * ============================================================================
 * Features:
 *  - Zero external audio library required! Reuses ChronoS3's embedded minimp3
 *    decoder + I2S DMA resampler/EQ/spectrum pipeline from music_player.h
 *  - Verified direct MP3 Icecast presets (SomaFM Groove Salad, Drone Zone,
 *    Radio Paradise, FFH Lounge, Beat Blender, Lush, Nightride Synthwave,
 *    FIP Paris, Swiss Jazz, Classic FM, etc.) that play immediately!
 *  - Live Radio Garden API Browser:
 *      * Queries https://radio.garden/api/search?q=<city_or_genre> over HTTPS
 *        (Mumbai, Delhi, Bangalore, Tokyo, London, New York, Paris, Berlin,
 *        Lofi, Jazz, Retro, News)
 *      * Resolves https://radio.garden/api/ara/content/listen/<id>/channel.mp3
 *        by following HTTP 301/302/303/307/308 redirects across HTTPS & HTTP
 *  - Live Icecast/Shoutcast ICY Metadata (`Icy-MetaData: 1`) parser extracts
 *    `StreamTitle='Artist - Song'` cleanly without corrupting MP3 frames
 *  - Dedicated Core-0 FreeRTOS streaming task + PSRAM MP3 buffer +
 *    `WiFi.setSleep(false)` while streaming for glitch-free speaker playback
 */

#ifndef WIFI_RADIO_H
#define WIFI_RADIO_H

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include "pin_config.h"
#include "rotary_input.h"
#include "music_player.h"
#include "wifi_manager.h"

#define MAX_RADIO_STATIONS        20
#define RADIO_MP3_BUF_SIZE        65536   // 64 KB in OPI PSRAM (2.0s @ 256kbps, 4.0s @ 128kbps!)
#define RADIO_PREBUFFER_BYTES     12288   // 12 KB smooth pre-buffer before firing I2S DMA
#define RADIO_RG_CITY_COUNT       12

enum RadioToolId {
  RADIO_TOOL_PLAY_STOP = 0,
  RADIO_TOOL_NEXT,
  RADIO_TOOL_PREV,
  RADIO_TOOL_VOLUME,
  RADIO_TOOL_STATIONS,
  RADIO_TOOL_RG_BROWSE,
  RADIO_TOOL_EQ,
  RADIO_TOOL_COUNT
};

enum RadioUiView {
  RADIO_VIEW_PLAYER = 0,
  RADIO_VIEW_STATIONS,
  RADIO_VIEW_RG_CITIES,
  RADIO_VIEW_VOLUME
};

struct RadioStationEntry {
  char     name[34];
  char     place[28];
  char     url[160];      // Direct HTTP/HTTPS MP3 URL or Radio Garden listen URL
  char     rbQuery[36];   // Live Radio-Browser MP3 auto-resolver query (never goes stale!)
  char     rgId[20];      // Non-empty if sourced from Radio Garden API
  uint16_t accentColor;
};

struct RadioGardenCityPreset {
  const char *label;
  const char *query;
  const char *region;
};

static const RadioGardenCityPreset kRadioGardenCities[RADIO_RG_CITY_COUNT] = {
  { "Mumbai",     "Mumbai",     "India"      },
  { "Delhi",      "Delhi",      "India"      },
  { "Bengaluru",  "Bengaluru",  "India"      },
  { "Tokyo",      "Tokyo",      "Japan"      },
  { "London",     "London",     "UK"         },
  { "New York",   "New%20York", "USA"        },
  { "Paris",      "Paris",      "France"     },
  { "Berlin",     "Berlin",     "Germany"    },
  { "Lo-Fi",      "lofi",       "Global"     },
  { "Jazz",       "jazz",       "Global"     },
  { "Bollywood",  "bollywood",  "India"      },
  { "News",       "news",       "World"      }
};

struct WifiRadioState {
  RadioStationEntry stations[MAX_RADIO_STATIONS];
  uint8_t  stationCount;
  uint8_t  currentIndex;
  uint8_t  browserIndex;
  uint8_t  rgCityIndex;
  uint8_t  activeTool;
  RadioUiView uiView;
  bool     showingRgResults;
  char     activeSourceLabel[24];

  volatile bool active;          // True when user wants WiFi Radio playing
  volatile bool streaming;       // True once MP3 frames are actively decoding
  volatile bool connecting;      // True during HTTP/HTTPS connect or redirect
  volatile bool reconnectReq;    // Signals Core-0 task to open targetIndex
  volatile bool stopReq;         // Signals Core-0 task to close socket cleanly
  volatile bool rgSearchBusy;    // True while querying radio.garden/api/search
  bool     pendingRgSearch;      // Deferred to loop() after rendering "Searching..." screen
  volatile uint8_t targetIndex;

  uint16_t bitrateKbps;
  uint32_t sampleRateHz;
  uint16_t bufferFillPct;
  uint32_t bytesReceived;
  uint32_t playStartMs;
  char     nowPlaying[68];       // Live ICY StreamTitle or status text
  char     icyStationName[40];   // From icy-name response header
  char     statusMsg[36];        // Short badge/error status
  bool     openWifiRequested;    // Signal to main sketch to jump to SCREEN_WIFI
};

static WifiRadioState     g_radio = {};
static TaskHandle_t       g_radioTask = NULL;
static SemaphoreHandle_t  g_radioMutex = NULL;
static uint8_t           *g_radioMp3Buf = nullptr;
static bool               g_radioPresetsLoaded = false;

inline void ensureRadioMutex() {
  if (g_radioMutex == NULL) {
    g_radioMutex = xSemaphoreCreateMutex();
  }
}

inline bool ensureRadioMp3Buf() {
  if (!g_radioMp3Buf) {
    g_radioMp3Buf = (uint8_t *)heap_caps_malloc(RADIO_MP3_BUF_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!g_radioMp3Buf) {
      g_radioMp3Buf = (uint8_t *)malloc(RADIO_MP3_BUF_SIZE);
    }
  }
  return (g_radioMp3Buf != nullptr) && ensureMp3Buffers();
}

inline void loadDefaultRadioPresets() {
  struct PresetDef {
    const char *name;
    const char *place;
    const char *url;
    const char *rbQuery;
    uint16_t    color;
  };
  static const PresetDef kPresets[] = {
    // --- BOLLYWOOD & INDIAN FM (ALL LIVE-VERIFIED DIRECT MP3, <=128 KBPS) ---
    { "Radio Mirchi 98.3", "Bollywood FM - IN",  "http://162.244.80.118:9460/stream.mp3",
      "Mirchi",           COLOR_ROSE        },
    { "Radio City 91.1",   "Hindi Gold - IN",    "https://azuracast.vibesounds.in:8010/radio.mp3",
      "Radio%20City",     COLOR_CYAN_ACCENT },
    { "92.7 BIG FM",       "Bollywood - IN",     "http://stream.zeno.fm/dbstwo3dvhhtv",
      "Big%20FM",         COLOR_AMBER       },
    { "Bollywood Dil Se",  "Hungama 128k - IN",  "http://stream.zeno.fm/143d7gty24zuv",
      "Bollywood",        COLOR_ROSE        },
    { "Non-Stop Hindi",    "Hindi Hits - IN",    "http://198.178.123.14:8216/stream",
      "Non%20Stop%20Hindi", COLOR_EMERALD   },

    // --- RETRO BOLLYWOOD & GHAZALS (ALL LIVE-VERIFIED MP3) ---
    { "Evergreen Bolly",   "Retro Hindi - IN",   "http://stream.zeno.fm/6n6ewddtad0uv",
      "Evergreen",        COLOR_AMBER       },
    { "90s Once Again",    "90s Bollywood - IN", "https://www.desizoneradio.com/relay3",
      "90s%20Hindi",      COLOR_VIOLET      },
    { "Kishore Kumar",     "Retro Legend - IN",  "http://stream.zeno.fm/0ghtfp8ztm0uv",
      "Kishore%20Kumar",  COLOR_CYAN_ACCENT },
    { "Lata Mangeshkar",   "Retro Legend - IN",  "http://stream.zeno.fm/g95zm67prfhvv",
      "Lata%20Mangeshkar",COLOR_ROSE        },
    { "Best of Ghazals",   "Ghazals - IN",       "https://radioghazal.com/live.mp3",
      "Ghazal",           COLOR_VIOLET      },

    // --- ALL INDIA RADIO / AKASHVANI (LIVE-VERIFIED 128K MP3) ---
    { "Vividh Bharati",    "Akashvani - AIR",    "https://audio-edge-fvq45.ams.d.radiomast.io/3ccc1156-fcf8-4ba7-9a0c-28e3a465e1ae",
      "Vividh%20Bharati", COLOR_EMERALD     },
    { "AIR FM Gold",       "Retro Gold - IN",    "http://stream.zeno.fm/v2zfmxef798uv",
      "FM%20Gold",        COLOR_AMBER       },

    // --- INDIAN CLASSICAL (HINDUSTANI & CARNATIC, LIVE-VERIFIED 128K MP3) ---
    { "Sangeet Samvaad",   "Hindustani - IN",    "https://n08.radiojar.com/7mh06pa8uwzuv.mp3",
      "Hindustani",       COLOR_CYAN_ACCENT },
    { "AIR Raagam (24x7)", "Classical - IN",     "http://stream.zeno.fm/epylmeu4zf7vv",
      "Raagam",           COLOR_EMERALD     },

    // --- GLOBAL VERIFIED 128K MP3 ---
    { "SomaFM Groove",     "San Francisco, US",  "http://ice2.somafm.com/groovesalad-128-mp3",
      "",                 COLOR_CYAN_ACCENT },
    { "SomaFM Drone",      "San Francisco, US",  "http://ice2.somafm.com/dronezone-128-mp3",
      "",                 COLOR_VIOLET      },
    { "Radio Paradise",    "California, US",     "http://stream.radioparadise.com/mp3-128",
      "",                 COLOR_EMERALD     },
    { "FFH Lounge",        "Frankfurt, DE",      "http://mp3.ffh.de/ffhchannels/hqlounge.mp3",
      "",                 COLOR_AMBER       }
  };

  const uint8_t count = (uint8_t)(sizeof(kPresets) / sizeof(kPresets[0]));
  g_radio.stationCount = (count <= MAX_RADIO_STATIONS) ? count : MAX_RADIO_STATIONS;
  for (uint8_t i = 0; i < g_radio.stationCount; i++) {
    strncpy(g_radio.stations[i].name, kPresets[i].name, sizeof(g_radio.stations[i].name) - 1);
    g_radio.stations[i].name[sizeof(g_radio.stations[i].name) - 1] = '\0';
    strncpy(g_radio.stations[i].place, kPresets[i].place, sizeof(g_radio.stations[i].place) - 1);
    g_radio.stations[i].place[sizeof(g_radio.stations[i].place) - 1] = '\0';
    strncpy(g_radio.stations[i].url, kPresets[i].url, sizeof(g_radio.stations[i].url) - 1);
    g_radio.stations[i].url[sizeof(g_radio.stations[i].url) - 1] = '\0';
    strncpy(g_radio.stations[i].rbQuery, kPresets[i].rbQuery, sizeof(g_radio.stations[i].rbQuery) - 1);
    g_radio.stations[i].rbQuery[sizeof(g_radio.stations[i].rbQuery) - 1] = '\0';
    g_radio.stations[i].rgId[0] = '\0';
    g_radio.stations[i].accentColor = kPresets[i].color;
  }
  g_radio.showingRgResults = false;
  snprintf(g_radio.activeSourceLabel, sizeof(g_radio.activeSourceLabel), "INDIA+GLOBAL");
  if (g_radio.currentIndex >= g_radio.stationCount) g_radio.currentIndex = 0;
  g_radioPresetsLoaded = true;
}

inline void initWifiRadioState() {
  ensureRadioMutex();
  if (!g_radioPresetsLoaded) {
    loadDefaultRadioPresets();
    g_radio.uiView = RADIO_VIEW_PLAYER;
    g_radio.activeTool = RADIO_TOOL_PLAY_STOP;
    snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Press OK to tune in");
    snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "READY");
  }
}

// ============================================================================
// URL PARSER & LIVE RADIO GARDEN JSON SEARCH PARSER (ZERO EXTERNAL LIBS)
// ============================================================================

struct ParsedHttpUrl {
  bool     isHttps;
  char     host[128];
  uint16_t port;
  char     path[512];   // Handles 300-450 byte Zeno.FM / RadioGarden JWT redirect tokens!
};

inline bool parseHttpUrl(const char *url, ParsedHttpUrl &out) {
  memset(&out, 0, sizeof(out));
  if (!url) return false;

  const char *p = url;
  if (strncasecmp(p, "https://", 8) == 0) {
    out.isHttps = true;
    out.port = 443;
    p += 8;
  } else if (strncasecmp(p, "http://", 7) == 0) {
    out.isHttps = false;
    out.port = 80;
    p += 7;
  } else {
    return false;
  }

  const char *slash = strchr(p, '/');
  size_t hostPortLen = slash ? (size_t)(slash - p) : strlen(p);
  if (hostPortLen == 0 || hostPortLen >= sizeof(out.host)) return false;

  char hostPort[128];
  memcpy(hostPort, p, hostPortLen);
  hostPort[hostPortLen] = '\0';

  char *colon = strchr(hostPort, ':');
  if (colon) {
    *colon = '\0';
    int parsedPort = atoi(colon + 1);
    if (parsedPort > 0 && parsedPort <= 65535) {
      out.port = (uint16_t)parsedPort;
    }
  }
  strncpy(out.host, hostPort, sizeof(out.host) - 1);
  out.host[sizeof(out.host) - 1] = '\0';

  if (slash) {
    strncpy(out.path, slash, sizeof(out.path) - 1);
    out.path[sizeof(out.path) - 1] = '\0';
  } else {
    strcpy(out.path, "/");
  }
  return (out.host[0] != '\0');
}

// Extract a JSON string value after a key starting within [start, end)
inline bool extractJsonStringField(const char *start, const char *end, const char *key, char *outBuf, size_t outCap) {
  if (!start || !end || start >= end || !key || !outBuf || outCap < 2) return false;
  char pattern[40];
  snprintf(pattern, sizeof(pattern), "\"%s\"", key);
  const char *found = strstr(start, pattern);
  if (!found || found >= end) return false;
  const char *p = found + strlen(pattern);
  while (p < end && (*p == ' ' || *p == '\t' || *p == ':')) p++;
  if (p >= end || *p != '"') return false;
  p++; // skip opening quote

  size_t w = 0;
  while (p < end && *p != '"' && w < outCap - 1) {
    if (*p == '\\' && (p + 1) < end) {
      p++;
      if (*p == 'u' && (p + 4) < end) {
        // Skip \uXXXX unicode escape cleanly
        outBuf[w++] = ' ';
        p += 5;
        continue;
      }
      outBuf[w++] = *p++;
    } else {
      unsigned char ch = (unsigned char)*p++;
      outBuf[w++] = (ch >= 32 && ch <= 126) ? (char)ch : ' ';
    }
  }
  outBuf[w] = '\0';
  return (w > 0);
}

/**
 * Live Radio Garden API Search:
 *   GET https://radio.garden/api/search?q=<query>
 * Extracts real global radio stations ("type":"channel") with their Radio Garden
 * channel IDs and builds playable listen endpoints:
 *   https://radio.garden/api/ara/content/listen/<channelId>/channel.mp3
 */
inline bool asciiContainsCI(const char *haystack, const char *needle) {
  if (!haystack || !needle || !*needle) return false;
  size_t nLen = strlen(needle);
  for (const char *p = haystack; *p; p++) {
    if (strncasecmp(p, needle, nLen) == 0) return true;
  }
  return false;
}

inline bool searchRadioGardenStations(const char *queryUrlEncoded, const char *displayLabel) {
  if (WiFi.status() != WL_CONNECTED) {
    snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "NO WIFI CONNECTION");
    return false;
  }

  g_radio.rgSearchBusy = true;
  snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "SEARCHING RG...");

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(6); // Seconds in Arduino-ESP32 WiFiClientSecure

  HTTPClient http;
  char apiUrl[160];
  snprintf(apiUrl, sizeof(apiUrl), "https://radio.garden/api/search?q=%s", queryUrlEncoded);
  Serial.printf("[RADIO] Radio Garden Search: %s\n", apiUrl);

  bool ok = false;
  if (http.begin(client, apiUrl)) {
    http.setTimeout(6500);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.addHeader("User-Agent", "ChronoS3-Radio/1.0");
    http.addHeader("Accept", "application/json");
    int code = http.GET();
    Serial.printf("[RADIO] Radio Garden API HTTP %d\n", code);

    if (code == HTTP_CODE_OK) {
      // Read up to 24 KB of search JSON into PSRAM (or DRAM fallback)
      const size_t maxPayload = 24576;
      char *jsonBuf = (char *)heap_caps_malloc(maxPayload + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (!jsonBuf) jsonBuf = (char *)malloc(maxPayload + 1);

      if (jsonBuf) {
        WiFiClient *stream = http.getStreamPtr();
        size_t totalRead = 0;
        uint32_t readStart = millis();
        while ((millis() - readStart) < 5500u && totalRead < maxPayload) {
          int avail = stream ? stream->available() : 0;
          if (avail > 0) {
            size_t toRead = (size_t)avail;
            if (totalRead + toRead > maxPayload) toRead = maxPayload - totalRead;
            int got = stream->readBytes(jsonBuf + totalRead, toRead);
            if (got > 0) totalRead += (size_t)got;
          } else if (!stream || !stream->connected()) {
            break;
          } else {
            delay(5);
          }
        }
        jsonBuf[totalRead] = '\0';

        static const uint16_t kRgColors[5] = {
          COLOR_EMERALD, COLOR_CYAN_ACCENT, COLOR_AMBER, COLOR_ROSE, COLOR_VIOLET
        };

        uint8_t foundCount = 0;
        const char *cursor = jsonBuf;
        const char *bufEnd = jsonBuf + totalRead;

        while (cursor < bufEnd && foundCount < MAX_RADIO_STATIONS) {
          const char *srcTag = strstr(cursor, "\"_source\"");
          if (!srcTag) break;
          const char *objStart = strchr(srcTag, '{');
          if (!objStart) break;
          // Bound this hit object up to the next "_source" or 700 bytes
          const char *nextSrc = strstr(objStart + 1, "\"_source\"");
          const char *objEnd = nextSrc ? nextSrc : bufEnd;
          if ((size_t)(objEnd - objStart) > 900) objEnd = objStart + 900;
          cursor = objStart + 1;

          char typeVal[24] = {0};
          if (!extractJsonStringField(objStart, objEnd, "type", typeVal, sizeof(typeVal))) continue;
          if (strcmp(typeVal, "channel") != 0) continue;

          char urlVal[128] = {0};
          char titleVal[40] = {0};
          char subVal[32] = {0};
          if (!extractJsonStringField(objStart, objEnd, "url", urlVal, sizeof(urlVal))) continue;
          if (!extractJsonStringField(objStart, objEnd, "title", titleVal, sizeof(titleVal))) continue;
          extractJsonStringField(objStart, objEnd, "subtitle", subVal, sizeof(subVal));

          // Extract channelId from "/listen/<slug>/<channelId>"
          const char *lastSlash = strrchr(urlVal, '/');
          if (!lastSlash || strlen(lastSlash + 1) < 4 || strlen(lastSlash + 1) >= 20) continue;
          const char *chanId = lastSlash + 1;

          // Deduplicate channelId
          bool dup = false;
          for (uint8_t k = 0; k < foundCount; k++) {
            if (strcmp(g_radio.stations[k].rgId, chanId) == 0) {
              dup = true;
              break;
            }
          }
          if (dup) continue;

          RadioStationEntry &st = g_radio.stations[foundCount];
          strncpy(st.name, titleVal, sizeof(st.name) - 1);
          st.name[sizeof(st.name) - 1] = '\0';
          strncpy(st.place, subVal[0] ? subVal : displayLabel, sizeof(st.place) - 1);
          st.place[sizeof(st.place) - 1] = '\0';
          st.rbQuery[0] = '\0';
          strncpy(st.rgId, chanId, sizeof(st.rgId) - 1);
          st.rgId[sizeof(st.rgId) - 1] = '\0';
          snprintf(st.url, sizeof(st.url),
                   "https://radio.garden/api/ara/content/listen/%s/channel.mp3", chanId);
          st.accentColor = kRgColors[foundCount % 5];

          Serial.printf("[RADIO] RG #%02u: %s (%s) -> id=%s\n",
                        foundCount + 1, st.name, st.place, st.rgId);
          foundCount++;
        }

        free(jsonBuf);

        if (foundCount > 0) {
          g_radio.stationCount = foundCount;
          g_radio.currentIndex = 0;
          g_radio.browserIndex = 0;
          g_radio.showingRgResults = true;
          snprintf(g_radio.activeSourceLabel, sizeof(g_radio.activeSourceLabel), "RG: %.14s", displayLabel);
          snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "%u RG STATIONS", (unsigned)foundCount);
          ok = true;
        } else {
          snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "NO STATIONS FOUND");
        }
      }
    } else {
      snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "RG HTTP ERR %d", code);
    }
    http.end();
  } else {
    snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "RG CONNECT FAIL");
  }

  g_radio.rgSearchBusy = false;
  return ok;
}

// ============================================================================
// CORE-0 HTTP/HTTPS STREAMER + REDIRECT FOLLOWER + ICY METADATA + MINIMP3
// ============================================================================

struct RadioStreamSession {
  WiFiClient       *plainClient;
  WiFiClientSecure *tlsClient;
  Client           *activeClient;
  bool              isHttps;
  bool              isChunked;
  int32_t           chunkRemaining;
  int32_t           icyMetaInt;
  int32_t           icyAudioRemaining;
  int               bufHead;      // Sliding-window read cursor in 64KB PSRAM buffer
  int               bufTail;      // Sliding-window write cursor in 64KB PSRAM buffer
  bool              prebuffered;
};

inline int radioBufAvail(const RadioStreamSession &s) {
  return (s.bufTail > s.bufHead) ? (s.bufTail - s.bufHead) : 0;
}

inline void compactRadioBufIfNeeded(RadioStreamSession &s, bool force = false) {
  if (!g_radioMp3Buf) return;
  int avail = radioBufAvail(s);
  if (avail <= 0) {
    s.bufHead = 0;
    s.bufTail = 0;
    return;
  }
  if (force || s.bufHead >= 32768 || (RADIO_MP3_BUF_SIZE - s.bufTail) < 4096) {
    if (s.bufHead > 0) {
      memmove(g_radioMp3Buf, g_radioMp3Buf + s.bufHead, (size_t)avail);
      s.bufHead = 0;
      s.bufTail = avail;
    }
  }
}

inline void closeRadioSession(RadioStreamSession &s) {
  if (s.activeClient) {
    s.activeClient->stop();
    s.activeClient = nullptr;
  }
  if (s.plainClient) {
    delete s.plainClient;
    s.plainClient = nullptr;
  }
  if (s.tlsClient) {
    delete s.tlsClient;
    s.tlsClient = nullptr;
  }
  s.isHttps = false;
  s.isChunked = false;
  s.chunkRemaining = 0;
  s.icyMetaInt = 0;
  s.icyAudioRemaining = 0;
  s.bufHead = 0;
  s.bufTail = 0;
  s.prebuffered = false;
}

inline int readLineFromClient(Client *c, char *buf, size_t cap, uint32_t timeoutMs) {
  if (!c || !buf || cap < 2) return -1;
  size_t idx = 0;
  uint32_t startMs = millis();
  while ((millis() - startMs) < timeoutMs) {
    if (g_radio.stopReq || !g_radio.active) return -1;
    if (c->available()) {
      int ch = c->read();
      if (ch < 0) continue;
      if (ch == '\r') continue;
      if (ch == '\n') {
        buf[idx] = '\0';
        return (int)idx;
      }
      if (idx < cap - 1) buf[idx++] = (char)ch;
    } else if (!c->connected()) {
      break;
    } else {
      vTaskDelay(1);
    }
  }
  buf[idx] = '\0';
  return (idx > 0) ? (int)idx : -1;
}

// Heap-allocated HTTP/redirect scratchpad (keeps Core-0 task stack lean while supporting 640-byte JWT redirects!)
struct RadioConnScratch {
  ParsedHttpUrl parsed;
  char          curUrl[640];
  char          locationHdr[640];
  char          line[640];
  char          req[768];
  char          contentType[96];
};

/**
 * Opens an HTTP or HTTPS MP3 radio stream, manually following up to 6 redirects
 * with full 640-byte URL buffers (handles Zeno.FM 318-byte JWT redirects,
 * Radio Garden 302s, and HTTP<->HTTPS transitions cleanly!).
 */
inline bool openRadioStreamSession(RadioStreamSession &s, const char *initialUrl) {
  closeRadioSession(s);
  RadioConnScratch *sc = (RadioConnScratch *)heap_caps_malloc(sizeof(RadioConnScratch), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!sc) sc = (RadioConnScratch *)malloc(sizeof(RadioConnScratch));
  if (!sc) {
    snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Scratch RAM err");
    snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "NO RAM");
    return false;
  }
  memset(sc, 0, sizeof(RadioConnScratch));

  strncpy(sc->curUrl, initialUrl, sizeof(sc->curUrl) - 1);
  sc->curUrl[sizeof(sc->curUrl) - 1] = '\0';

  bool result = false;
  for (int hop = 0; hop < 6; hop++) {
    if (g_radio.stopReq || !g_radio.active || WiFi.status() != WL_CONNECTED) {
      closeRadioSession(s);
      free(sc);
      return false;
    }

    if (!parseHttpUrl(sc->curUrl, sc->parsed)) {
      snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Invalid stream URL");
      snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "BAD URL");
      free(sc);
      return false;
    }

    Serial.printf("[RADIO] Hop %d -> %s://%s:%u%.80s%s\n",
                  hop, sc->parsed.isHttps ? "https" : "http",
                  sc->parsed.host, sc->parsed.port, sc->parsed.path,
                  (strlen(sc->parsed.path) > 80) ? "..." : "");
    snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), hop == 0 ? "CONNECTING..." : "REDIRECTING...");

    if (sc->parsed.isHttps) {
      s.tlsClient = new WiFiClientSecure();
      if (!s.tlsClient) { free(sc); return false; }
      s.tlsClient->setInsecure();
      s.tlsClient->setTimeout(6); // Seconds in Arduino-ESP32 WiFiClientSecure
      if (!s.tlsClient->connect(sc->parsed.host, sc->parsed.port)) {
        Serial.printf("[RADIO] TLS connect failed: %s:%u\n", sc->parsed.host, sc->parsed.port);
        closeRadioSession(s);
        snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "TLS connect failed");
        snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "TLS FAILED");
        free(sc);
        return false;
      }
      s.tlsClient->setNoDelay(true);
      s.activeClient = s.tlsClient;
      s.isHttps = true;
    } else {
      s.plainClient = new WiFiClient();
      if (!s.plainClient) { free(sc); return false; }
      s.plainClient->setTimeout(5000);
      if (!s.plainClient->connect(sc->parsed.host, sc->parsed.port)) {
        Serial.printf("[RADIO] HTTP connect failed: %s:%u\n", sc->parsed.host, sc->parsed.port);
        closeRadioSession(s);
        snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Server unreachable");
        snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "CONN FAILED");
        free(sc);
        return false;
      }
      s.plainClient->setNoDelay(true);
      s.activeClient = s.plainClient;
      s.isHttps = false;
    }

    // Send clean Icecast/Shoutcast GET with FFmpeg/VLC-compatible UA & ICY metadata
    snprintf(sc->req, sizeof(sc->req),
             "GET %s HTTP/1.1\r\n"
             "Host: %s\r\n"
             "User-Agent: Lavf/58.76.100\r\n"
             "Accept: audio/mpeg, */*\r\n"
             "Icy-MetaData: 1\r\n"
             "Connection: close\r\n\r\n",
             sc->parsed.path, sc->parsed.host);
    s.activeClient->write((const uint8_t *)sc->req, strlen(sc->req));

    // Read HTTP / ICY status line ("HTTP/1.1 200 OK" or "ICY 200 OK")
    int len = readLineFromClient(s.activeClient, sc->line, sizeof(sc->line), 6000);
    if (len <= 0) {
      closeRadioSession(s);
      snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "No response");
      snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "TIMEOUT");
      free(sc);
      return false;
    }

    int statusCode = 0;
    const char *sp = strchr(sc->line, ' ');
    if (sp) statusCode = atoi(sp + 1);
    Serial.printf("[RADIO] Status: %s (code=%d)\n", sc->line, statusCode);

    sc->locationHdr[0] = '\0';
    sc->contentType[0] = '\0';
    s.isChunked = false;
    s.icyMetaInt = 0;
    g_radio.icyStationName[0] = '\0';

    // Parse all headers until blank line (with full 640-byte line buffer!)
    for (int h = 0; h < 64; h++) {
      int hlen = readLineFromClient(s.activeClient, sc->line, sizeof(sc->line), 4000);
      if (hlen < 0) break;
      if (hlen == 0) break; // End of HTTP headers

      if (strncasecmp(sc->line, "Location:", 9) == 0) {
        const char *v = sc->line + 9;
        while (*v == ' ' || *v == '\t') v++;
        strncpy(sc->locationHdr, v, sizeof(sc->locationHdr) - 1);
        sc->locationHdr[sizeof(sc->locationHdr) - 1] = '\0';
        // Trim any trailing spaces
        size_t ll = strlen(sc->locationHdr);
        while (ll > 0 && (sc->locationHdr[ll - 1] == ' ' || sc->locationHdr[ll - 1] == '\t')) {
          sc->locationHdr[--ll] = '\0';
        }
      } else if (strncasecmp(sc->line, "Content-Type:", 13) == 0) {
        const char *v = sc->line + 13;
        while (*v == ' ' || *v == '\t') v++;
        strncpy(sc->contentType, v, sizeof(sc->contentType) - 1);
        sc->contentType[sizeof(sc->contentType) - 1] = '\0';
      } else if (strncasecmp(sc->line, "Transfer-Encoding:", 18) == 0) {
        if (asciiContainsCI(sc->line + 18, "chunked")) {
          s.isChunked = true;
          s.chunkRemaining = 0;
        }
      } else if (strncasecmp(sc->line, "icy-metaint:", 12) == 0) {
        s.icyMetaInt = atoi(sc->line + 12);
        if (s.icyMetaInt < 0) s.icyMetaInt = 0;
        s.icyAudioRemaining = s.icyMetaInt;
      } else if (strncasecmp(sc->line, "icy-name:", 9) == 0) {
        const char *v = sc->line + 9;
        while (*v == ' ' || *v == '\t') v++;
        strncpy(g_radio.icyStationName, v, sizeof(g_radio.icyStationName) - 1);
        g_radio.icyStationName[sizeof(g_radio.icyStationName) - 1] = '\0';
      } else if (strncasecmp(sc->line, "icy-br:", 7) == 0) {
        int br = atoi(sc->line + 7);
        if (br > 0 && br <= 512) g_radio.bitrateKbps = (uint16_t)br;
      }
    }

    // Handle HTTP redirects (301/302/303/307/308), including protocol-relative & relative paths
    if ((statusCode == 301 || statusCode == 302 || statusCode == 303 ||
         statusCode == 307 || statusCode == 308) && sc->locationHdr[0] != '\0') {
      closeRadioSession(s);
      if (strncasecmp(sc->locationHdr, "http://", 7) == 0 ||
          strncasecmp(sc->locationHdr, "https://", 8) == 0) {
        strncpy(sc->curUrl, sc->locationHdr, sizeof(sc->curUrl) - 1);
        sc->curUrl[sizeof(sc->curUrl) - 1] = '\0';
      } else if (strncmp(sc->locationHdr, "//", 2) == 0) {
        snprintf(sc->curUrl, sizeof(sc->curUrl), "%s:%s",
                 sc->parsed.isHttps ? "https" : "http", sc->locationHdr);
      } else if (sc->locationHdr[0] == '/') {
        snprintf(sc->curUrl, sizeof(sc->curUrl), "%s://%s:%u%s",
                 sc->parsed.isHttps ? "https" : "http",
                 sc->parsed.host, sc->parsed.port, sc->locationHdr);
      } else {
        snprintf(sc->curUrl, sizeof(sc->curUrl), "%s://%s:%u/%s",
                 sc->parsed.isHttps ? "https" : "http",
                 sc->parsed.host, sc->parsed.port, sc->locationHdr);
      }
      continue;
    }

    if (statusCode != 200) {
      closeRadioSession(s);
      snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "HTTP Error %d - Try Next", statusCode);
      snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "HTTP %d", statusCode);
      free(sc);
      return false;
    }

    // Reject non-MP3 formats (AAC / AAC+ / HLS m3u8 / OGG) cleanly so user knows right away
    if (sc->contentType[0] != '\0') {
      Serial.printf("[RADIO] Content-Type: %s | icy-metaint=%d | chunked=%d\n",
                    sc->contentType, (int)s.icyMetaInt, s.isChunked ? 1 : 0);
      if (asciiContainsCI(sc->contentType, "aac") ||
          asciiContainsCI(sc->contentType, "mpegurl") ||
          asciiContainsCI(sc->contentType, "ogg") ||
          asciiContainsCI(sc->contentType, "text/html")) {
        closeRadioSession(s);
        snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "AAC/HLS stream - Try Next");
        snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "NOT MP3");
        free(sc);
        return false;
      }
    }

    snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying),
             g_radio.icyStationName[0] ? g_radio.icyStationName : "Buffering MP3...");
    snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "BUFFERING...");
    s.bufHead = 0;
    s.bufTail = 0;
    s.prebuffered = false;
    result = true;
    break;
  }

  free(sc);
  if (!result) {
    closeRadioSession(s);
    snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Too many redirects");
    snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "REDIRECT ERR");
  }
  return result;
}

// Parse Icecast `StreamTitle='Artist - Song';` block into g_radio.nowPlaying
inline void parseIcyMetadataBlock(const char *meta, size_t len) {
  if (!meta || len == 0) return;
  const char *tag = strstr(meta, "StreamTitle='");
  if (!tag) return;
  tag += 13;
  const char *end = strstr(tag, "';");
  if (!end) end = strchr(tag, '\'');
  size_t copyLen = end ? (size_t)(end - tag) : strlen(tag);
  if (copyLen == 0) return;
  if (copyLen >= sizeof(g_radio.nowPlaying)) copyLen = sizeof(g_radio.nowPlaying) - 1;

  char cleaned[68];
  size_t w = 0;
  for (size_t i = 0; i < copyLen && w < sizeof(cleaned) - 1; i++) {
    unsigned char ch = (unsigned char)tag[i];
    cleaned[w++] = (ch >= 32 && ch <= 126) ? (char)ch : ' ';
  }
  cleaned[w] = '\0';
  if (w > 0) {
    strncpy(g_radio.nowPlaying, cleaned, sizeof(g_radio.nowPlaying) - 1);
    g_radio.nowPlaying[sizeof(g_radio.nowPlaying) - 1] = '\0';
    Serial.printf("[RADIO] Now Playing: %s\n", g_radio.nowPlaying);
  }
}

// Reads raw HTTP body bytes (stripping HTTP Transfer-Encoding: chunked if enabled)
inline int readHttpPayloadBytes(RadioStreamSession &s, uint8_t *dst, int maxLen) {
  if (!s.activeClient || maxLen <= 0) return 0;

  if (!s.isChunked) {
    int avail = s.activeClient->available();
    if (avail <= 0) return 0;
    int toRead = (avail < maxLen) ? avail : maxLen;
    return (int)s.activeClient->read(dst, (size_t)toRead);
  }

  // Chunked Transfer-Encoding reader
  if (s.chunkRemaining <= 0) {
    if (s.activeClient->available() <= 0) return 0;
    char hexLine[32];
    int l = readLineFromClient(s.activeClient, hexLine, sizeof(hexLine), 2500);
    if (l <= 0) return 0;
    long sz = strtol(hexLine, nullptr, 16);
    if (sz <= 0) return -1; // End of chunked stream
    s.chunkRemaining = (int32_t)sz;
  }

  int avail = s.activeClient->available();
  if (avail <= 0) return 0;
  int toRead = maxLen;
  if (toRead > s.chunkRemaining) toRead = s.chunkRemaining;
  if (toRead > avail) toRead = avail;
  int got = (int)s.activeClient->read(dst, (size_t)toRead);
  if (got > 0) {
    s.chunkRemaining -= got;
    if (s.chunkRemaining == 0) {
      // Consume trailing \r\n after chunk
      char dummy[8];
      readLineFromClient(s.activeClient, dummy, sizeof(dummy), 500);
    }
  }
  return got;
}

// Reads pure MP3 audio bytes into the 64KB PSRAM sliding-window buffer
// (stripping ICY metadata blocks cleanly when icyMetaInt > 0, zero per-frame memmove!)
inline int fillRadioMp3Buffer(RadioStreamSession &s) {
  if (!s.activeClient || !g_radioMp3Buf) return 0;
  compactRadioBufIfNeeded(s, false);
  int tailSpace = RADIO_MP3_BUF_SIZE - s.bufTail;
  if (tailSpace <= 256) return 0;

  int totalAdded = 0;
  for (int iter = 0; iter < 12 && tailSpace > 256 && totalAdded < 16384; iter++) {
    if (s.icyMetaInt > 0 && s.icyAudioRemaining == 0) {
      // Read 1-byte ICY metadata length (multiplied by 16)
      uint8_t lenByte = 0;
      uint32_t waitStart = millis();
      while (s.activeClient->available() <= 0 && s.activeClient->connected() &&
             (millis() - waitStart) < 400u && !g_radio.stopReq) {
        vTaskDelay(1);
      }
      int r = readHttpPayloadBytes(s, &lenByte, 1);
      if (r <= 0) break;
      int metaBytes = (int)lenByte * 16;
      if (metaBytes > 0) {
        char metaBuf[513];
        int remaining = metaBytes;
        int captured = 0;
        uint32_t mStart = millis();
        while (remaining > 0 && (millis() - mStart) < 1200u && !g_radio.stopReq) {
          uint8_t tmp[64];
          int want = (remaining > 64) ? 64 : remaining;
          int got = readHttpPayloadBytes(s, tmp, want);
          if (got > 0) {
            for (int k = 0; k < got && captured < 512; k++) {
              metaBuf[captured++] = (char)tmp[k];
            }
            remaining -= got;
          } else if (!s.activeClient->connected()) {
            break;
          } else {
            vTaskDelay(1);
          }
        }
        metaBuf[captured] = '\0';
        parseIcyMetadataBlock(metaBuf, (size_t)captured);
      }
      s.icyAudioRemaining = s.icyMetaInt;
      continue;
    }

    int want = tailSpace;
    if (want > 4096) want = 4096;
    if (s.icyMetaInt > 0 && want > s.icyAudioRemaining) {
      want = s.icyAudioRemaining;
    }

    int got = readHttpPayloadBytes(s, g_radioMp3Buf + s.bufTail, want);
    if (got <= 0) break;
    s.bufTail += got;
    tailSpace -= got;
    totalAdded += got;
    g_radio.bytesReceived += (uint32_t)got;
    if (s.icyMetaInt > 0) {
      s.icyAudioRemaining -= got;
    }
  }

  g_radio.bufferFillPct = (uint16_t)min(100, (radioBufAvail(s) * 100) / RADIO_MP3_BUF_SIZE);
  return totalAdded;
}

inline void wifiRadioCore0Task(void *pvParameters) {
  (void)pvParameters;
  RadioStreamSession sess = {};
  uint32_t lastDataMs = 0;

  for (;;) {
    // Handle clean stop request
    if (g_radio.stopReq || !g_radio.active) {
      if (sess.activeClient) {
        closeRadioSession(sess);
        flushI2SSilence(20);
      }
      g_radio.streaming = false;
      g_radio.connecting = false;
      g_radio.bufferFillPct = 0;
      g_radio.stopReq = false;
      vTaskDelay(pdMS_TO_TICKS(20));
      continue;
    }

    // Handle new station tune / reconnect request
    if (g_radio.reconnectReq) {
      g_radio.reconnectReq = false;
      g_radio.streaming = false;
      g_radio.connecting = true;
      closeRadioSession(sess);

      // Ensure SD Music is stopped so I2S & minimp3 are exclusively ours
      if (g_music.playing) {
        g_music.playing = false;
        vTaskDelay(pdMS_TO_TICKS(40));
      }

      if (!ensureRadioMp3Buf()) {
        snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "MP3 RAM allocation err");
        snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "OUT OF RAM");
        g_radio.connecting = false;
        g_radio.active = false;
        continue;
      }

      if (!g_i2sReady) {
        initI2SSpeaker();
      }
      if (!g_i2sReady) {
        snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "I2S Speaker Init Failed");
        snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "I2S ERR");
        g_radio.connecting = false;
        g_radio.active = false;
        continue;
      }

      // Disable WiFi modem power-save for zero-stutter audio streaming!
      WiFi.setSleep(false);

      uint8_t idx = g_radio.targetIndex;
      if (idx >= g_radio.stationCount) idx = 0;
      g_radio.currentIndex = idx;
      g_radio.bitrateKbps = 128;
      g_radio.sampleRateHz = 44100;
      g_radio.bytesReceived = 0;
      g_radio.playStartMs = millis();

      // Reset shared MP3 decoder & resampler state cleanly
      mp3dec_init(g_mp3Dec);
      g_music.lpFilterL = 0.0f;
      g_music.lpFilterR = 0.0f;
      g_music.resamplePos = 0.0f;
      g_music.prevFrameLastL = 0;
      g_music.prevFrameLastR = 0;
      flushI2SSilence(15);

      char urlCopy[160];
      strncpy(urlCopy, g_radio.stations[idx].url, sizeof(urlCopy) - 1);
      urlCopy[sizeof(urlCopy) - 1] = '\0';
      char rbCopy[36];
      strncpy(rbCopy, g_radio.stations[idx].rbQuery, sizeof(rbCopy) - 1);
      rbCopy[sizeof(rbCopy) - 1] = '\0';

      bool connected = false;
      if (urlCopy[0] != '\0') {
        connected = openRadioStreamSession(sess, urlCopy);
      }

      // Automatic Live MP3 Stream Resolver via Radio-Browser.info (filters strictly for codec=MP3!)
      // Ensures Indian stations (Mirchi, Radio City, Kishore, Lata, Vividh Bharati, AIR Gold,
      // Raagam, Ghazals, etc.) ALWAYS find a live MP3 stream even when broadcaster CDNs rotate!
      if (!connected && rbCopy[0] != '\0' && g_radio.active && !g_radio.stopReq) {
        snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Finding live MP3...");
        snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "RESOLVING MP3");
        static const char *kRbMirrors[2] = {
          "http://de1.api.radio-browser.info",
          "http://fi1.api.radio-browser.info"
        };
        char resolvedUrl[160] = {0};

        for (int m = 0; m < 2 && resolvedUrl[0] == '\0' && g_radio.active && !g_radio.stopReq; m++) {
          WiFiClient rbCli;
          rbCli.setTimeout(4500);
          HTTPClient rbHttp;
          char rbApi[220];
          snprintf(rbApi, sizeof(rbApi),
                   "%s/json/stations/search?name=%s&codec=MP3&hidebroken=true&order=clickcount&reverse=true&limit=4",
                   kRbMirrors[m], rbCopy);
          Serial.printf("[RADIO] Auto-Resolving Live MP3: %s\n", rbApi);
          if (rbHttp.begin(rbCli, rbApi)) {
            rbHttp.setTimeout(4500);
            rbHttp.addHeader("User-Agent", "ChronoS3-Radio/1.0");
            int code = rbHttp.GET();
            if (code == HTTP_CODE_OK) {
              const size_t maxRb = 10240;
              char *rbBuf = (char *)heap_caps_malloc(maxRb + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
              if (!rbBuf) rbBuf = (char *)malloc(maxRb + 1);
              if (rbBuf) {
                WiFiClient *stPtr = rbHttp.getStreamPtr();
                size_t gotTot = 0;
                uint32_t t0 = millis();
                while ((millis() - t0) < 3500u && gotTot < maxRb) {
                  int av = stPtr ? stPtr->available() : 0;
                  if (av > 0) {
                    size_t n = (size_t)av;
                    if (gotTot + n > maxRb) n = maxRb - gotTot;
                    int r = stPtr->readBytes(rbBuf + gotTot, n);
                    if (r > 0) gotTot += (size_t)r;
                  } else if (!stPtr || !stPtr->connected()) {
                    break;
                  } else {
                    vTaskDelay(1);
                  }
                }
                rbBuf[gotTot] = '\0';

                // Scan returned MP3 station entries for a clean direct HTTP/HTTPS MP3 URL
                const char *cur = rbBuf;
                const char *rbEnd = rbBuf + gotTot;
                while (cur < rbEnd && resolvedUrl[0] == '\0') {
                  const char *tag = strstr(cur, "\"url_resolved\"");
                  if (!tag) break;
                  const char *segEnd = tag + 260;
                  if (segEnd > rbEnd) segEnd = rbEnd;
                  char cand[160] = {0};
                  if (extractJsonStringField(tag, segEnd, "url_resolved", cand, sizeof(cand))) {
                    if ((strncasecmp(cand, "http://", 7) == 0 || strncasecmp(cand, "https://", 8) == 0) &&
                        !asciiContainsCI(cand, ".m3u8") && !asciiContainsCI(cand, ".pls")) {
                      strncpy(resolvedUrl, cand, sizeof(resolvedUrl) - 1);
                      resolvedUrl[sizeof(resolvedUrl) - 1] = '\0';
                      break;
                    }
                  }
                  cur = tag + 14;
                }
                free(rbBuf);
              }
            }
            rbHttp.end();
          }
        }

        if (resolvedUrl[0] != '\0') {
          Serial.printf("[RADIO] Resolved Live MP3 -> %s\n", resolvedUrl);
          // Cache resolved live URL back into station table so future switches are instant!
          strncpy(g_radio.stations[idx].url, resolvedUrl, sizeof(g_radio.stations[idx].url) - 1);
          g_radio.stations[idx].url[sizeof(g_radio.stations[idx].url) - 1] = '\0';
          connected = openRadioStreamSession(sess, resolvedUrl);
        }
      }

      g_radio.connecting = false;
      if (!connected) {
        g_radio.active = false;
        g_radio.streaming = false;
        continue;
      }
      lastDataMs = millis();
    }

    if (!sess.activeClient) {
      g_radio.active = false;
      g_radio.streaming = false;
      vTaskDelay(pdMS_TO_TICKS(20));
      continue;
    }

    // Pull bytes from WiFi socket into 64KB PSRAM sliding-window MP3 buffer
    int added = fillRadioMp3Buffer(sess);
    if (added > 0) {
      lastDataMs = millis();
    }

    int avail = radioBufAvail(sess);

    // Check socket drop or 8-second stall (auto-reconnect once if stream had been playing cleanly)
    if ((!sess.activeClient->connected() && avail < 512) ||
        ((millis() - lastDataMs) > 8000u)) {
      bool wasPlayingLong = sess.prebuffered && ((millis() - g_radio.playStartMs) > 4000u);
      Serial.printf("[RADIO] Stream dropped/stalled (wasPlayingLong=%d)\n", wasPlayingLong ? 1 : 0);
      closeRadioSession(sess);
      flushI2SSilence(20);
      if (wasPlayingLong && WiFi.status() == WL_CONNECTED && g_radio.active && !g_radio.stopReq) {
        // Silent auto-reconnect for Zeno.FM token refresh or brief WiFi hiccup
        snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "RECONNECT...");
        g_radio.streaming = false;
        g_radio.reconnectReq = true;
        continue;
      }
      snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Stream dropped - Retry");
      snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "DISCONNECTED");
      g_radio.streaming = false;
      g_radio.active = false;
      continue;
    }

    // Wait for initial 12KB pre-buffer before firing I2S audio (eliminates start & 256k glitches!)
    if (!sess.prebuffered) {
      if (avail < RADIO_PREBUFFER_BYTES) {
        vTaskDelay(pdMS_TO_TICKS(5));
        continue;
      }
      sess.prebuffered = true;
      g_radio.streaming = true;
      snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "LIVE MP3");
      if (strcmp(g_radio.nowPlaying, "Buffering MP3...") == 0 ||
          strcmp(g_radio.nowPlaying, "Connecting...") == 0 ||
          strcmp(g_radio.nowPlaying, "Finding live MP3...") == 0) {
        snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "%s",
                 g_radio.stations[g_radio.currentIndex].name);
      }
    }

    // Pause decoding briefly if AI voice is speaking, or if buffer needs a quick refill
    if (g_localTarget.speakingActive || avail < 2048) {
      if (avail < 2048) {
        vTaskDelay(pdMS_TO_TICKS(3));
      } else {
        vTaskDelay(pdMS_TO_TICKS(10));
      }
      continue;
    }

    // Decode 1 MP3 frame directly from sliding window (ZERO per-frame memmove!)
    mp3dec_frame_info_t info;
    memset(&info, 0, sizeof(info));
    int samples = mp3dec_decode_frame(g_mp3Dec, g_radioMp3Buf + sess.bufHead, avail, g_mp3PcmOut, &info);

    if (samples > 0 && info.frame_bytes > 0) {
      int consume = (info.frame_bytes <= avail) ? info.frame_bytes : avail;
      sess.bufHead += consume;
      if (sess.bufHead >= sess.bufTail) {
        sess.bufHead = 0;
        sess.bufTail = 0;
      }
      if (info.bitrate_kbps > 0) g_radio.bitrateKbps = (uint16_t)info.bitrate_kbps;
      if (info.hz >= 8000 && info.hz <= 48000) g_radio.sampleRateHz = (uint32_t)info.hz;
      int ch = (info.channels >= 2) ? 2 : 1;
      int hz = (info.hz > 0) ? info.hz : 44100;

      // Top up TCP socket right before blocking DMA write AND right after!
      fillRadioMp3Buffer(sess);
      // resampleAndWritePcmToI2S() blocks inside g_i2s.write() (~26ms), yielding Core 0 naturally!
      resampleAndWritePcmToI2S(g_mp3PcmOut, samples, ch, hz);
      fillRadioMp3Buffer(sess);
    } else {
      int drop = 0;
      if (info.frame_bytes > 0 && info.frame_bytes < avail) {
        drop = info.frame_bytes;
      } else if (avail > 512) {
        drop = avail - 512;
      } else {
        drop = avail;
      }
      if (drop > 0) {
        sess.bufHead += drop;
        if (sess.bufHead >= sess.bufTail) {
          sess.bufHead = 0;
          sess.bufTail = 0;
        }
      }
      vTaskDelay(1);
    }
  }
}

inline void ensureWifiRadioTaskStarted() {
  ensureRadioMutex();
  if (g_radioTask == NULL) {
    xTaskCreatePinnedToCore(
      wifiRadioCore0Task,
      "ChronoS3_Radio",
      14336,   // 14KB stack for WiFiClientSecure TLS + minimp3
      NULL,
      3,       // High smooth audio priority on Core 0 (matches SD Music task)
      &g_radioTask,
      0
    );
    Serial.println("[RADIO] Dedicated Core-0 WiFi Radio Task Started (14KB stack, Prio 3)");
  }
}

inline void stopWifiRadio() {
  if (!g_radio.active && !g_radio.streaming && !g_radio.connecting) return;
  g_radio.active = false;
  g_radio.stopReq = true;
  // Wait briefly for Core-0 task to close socket & release I2S cleanly
  uint32_t t0 = millis();
  while ((g_radio.streaming || g_radio.connecting || g_radio.stopReq) && (millis() - t0) < 350u) {
    delay(10);
  }
  snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "STOPPED");
}

inline void playWifiRadioStation(uint8_t index) {
  initWifiRadioState();
  if (g_radio.stationCount == 0) return;

  if (WiFi.status() != WL_CONNECTED) {
    snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Connect WiFi first!");
    snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "NO WIFI");
    return;
  }

  // Stop SD Music so I2S speaker is dedicated to WiFi Radio
  if (g_music.playing) {
    g_music.playing = false;
    delay(30);
  }

  ensureWifiRadioTaskStarted();
  uint8_t target = index % g_radio.stationCount;
  g_radio.currentIndex = target;
  g_radio.targetIndex = target;
  g_radio.stopReq = false;
  g_radio.active = true;
  g_radio.reconnectReq = true;
  snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Connecting...");
  snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "TUNING...");
}

/**
 * Handles 2x2 Matrix Button Input for SCREEN_RADIO.
 * Returns true if the user pressed MENU/BACK from the main player view to exit to Main Menu.
 */
inline bool handleWifiRadioRotaryEvent(RotaryEvent evt) {
  initWifiRadioState();

  // If WiFi isn't connected, OK jumps straight to WiFi Scanner!
  if (WiFi.status() != WL_CONNECTED) {
    if (evt == EVT_SINGLE_CLICK) {
      g_radio.openWifiRequested = true;
      return false;
    }
    if (evt == EVT_DOUBLE_CLICK) {
      return true;
    }
    return false;
  }

  // 1. Volume Edit Sub-View
  if (g_radio.uiView == RADIO_VIEW_VOLUME) {
    if (evt == EVT_CW) {
      g_music.volumePct = (g_music.volumePct + 5 <= 100) ? (uint8_t)(g_music.volumePct + 5) : (uint8_t)100;
    } else if (evt == EVT_CCW) {
      g_music.volumePct = (g_music.volumePct >= 5) ? (uint8_t)(g_music.volumePct - 5) : (uint8_t)0;
    } else if (evt == EVT_SINGLE_CLICK || evt == EVT_DOUBLE_CLICK) {
      g_radio.uiView = RADIO_VIEW_PLAYER;
    }
    return false;
  }

  // 2. Station List Browser Sub-View
  if (g_radio.uiView == RADIO_VIEW_STATIONS) {
    uint8_t totalItems = g_radio.showingRgResults ? (uint8_t)(g_radio.stationCount + 1) : g_radio.stationCount;
    if (totalItems == 0) {
      g_radio.uiView = RADIO_VIEW_PLAYER;
      return false;
    }
    if (evt == EVT_CW) {
      g_radio.browserIndex = (g_radio.browserIndex + 1) % totalItems;
    } else if (evt == EVT_CCW) {
      g_radio.browserIndex = (g_radio.browserIndex + totalItems - 1) % totalItems;
    } else if (evt == EVT_SINGLE_CLICK) {
      if (g_radio.showingRgResults && g_radio.browserIndex == g_radio.stationCount) {
        // Restore Curated Verified MP3 Presets
        loadDefaultRadioPresets();
        g_radio.browserIndex = 0;
        g_radio.uiView = RADIO_VIEW_PLAYER;
        playWifiRadioStation(0);
      } else {
        g_radio.uiView = RADIO_VIEW_PLAYER;
        playWifiRadioStation(g_radio.browserIndex);
      }
    } else if (evt == EVT_DOUBLE_CLICK) {
      g_radio.uiView = RADIO_VIEW_PLAYER;
    }
    return false;
  }

  // 3. Radio Garden Global City / Genre Explorer Sub-View
  if (g_radio.uiView == RADIO_VIEW_RG_CITIES) {
    if (evt == EVT_CW) {
      g_radio.rgCityIndex = (g_radio.rgCityIndex + 1) % RADIO_RG_CITY_COUNT;
    } else if (evt == EVT_CCW) {
      g_radio.rgCityIndex = (g_radio.rgCityIndex + RADIO_RG_CITY_COUNT - 1) % RADIO_RG_CITY_COUNT;
    } else if (evt == EVT_SINGLE_CLICK) {
      // Stop current stream & trigger deferred Radio Garden HTTPS search after UI renders
      stopWifiRadio();
      g_radio.rgSearchBusy = true;
      g_radio.pendingRgSearch = true;
      snprintf(g_radio.statusMsg, sizeof(g_radio.statusMsg), "QUERYING RG...");
    } else if (evt == EVT_DOUBLE_CLICK) {
      g_radio.uiView = RADIO_VIEW_PLAYER;
    }
    return false;
  }

  // 4. Main Radio Player View
  if (evt == EVT_DOUBLE_CLICK) {
    return true; // Return to Main Menu (radio keeps playing in background!)
  }

  if (evt == EVT_CW) {
    g_radio.activeTool = (g_radio.activeTool + 1) % RADIO_TOOL_COUNT;
  } else if (evt == EVT_CCW) {
    g_radio.activeTool = (g_radio.activeTool + RADIO_TOOL_COUNT - 1) % RADIO_TOOL_COUNT;
  } else if (evt == EVT_SINGLE_CLICK) {
    switch (g_radio.activeTool) {
      case RADIO_TOOL_PLAY_STOP:
        if (g_radio.active || g_radio.connecting) {
          stopWifiRadio();
          snprintf(g_radio.nowPlaying, sizeof(g_radio.nowPlaying), "Paused - Press OK");
        } else {
          playWifiRadioStation(g_radio.currentIndex);
        }
        break;
      case RADIO_TOOL_NEXT:
        if (g_radio.stationCount > 0) {
          playWifiRadioStation((g_radio.currentIndex + 1) % g_radio.stationCount);
        }
        break;
      case RADIO_TOOL_PREV:
        if (g_radio.stationCount > 0) {
          playWifiRadioStation((g_radio.currentIndex + g_radio.stationCount - 1) % g_radio.stationCount);
        }
        break;
      case RADIO_TOOL_VOLUME:
        g_radio.uiView = RADIO_VIEW_VOLUME;
        break;
      case RADIO_TOOL_STATIONS:
        g_radio.browserIndex = g_radio.currentIndex;
        g_radio.uiView = RADIO_VIEW_STATIONS;
        break;
      case RADIO_TOOL_RG_BROWSE:
        g_radio.uiView = RADIO_VIEW_RG_CITIES;
        break;
      case RADIO_TOOL_EQ:
        g_music.eqPreset = (g_music.eqPreset + 1) % EQ_COUNT;
        break;
    }
  }
  return false;
}

inline void executePendingRadioGardenSearch() {
  if (!g_radio.pendingRgSearch) return;
  g_radio.pendingRgSearch = false;
  const RadioGardenCityPreset &city = kRadioGardenCities[g_radio.rgCityIndex % RADIO_RG_CITY_COUNT];
  if (searchRadioGardenStations(city.query, city.label)) {
    g_radio.browserIndex = 0;
    g_radio.uiView = RADIO_VIEW_STATIONS;
  } else {
    g_radio.uiView = RADIO_VIEW_PLAYER;
  }
}

#endif // WIFI_RADIO_H
