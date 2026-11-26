/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/esp32s3_gc9a01_smartwatch.ino
 * PROJECT: ChronoS3 — ESP32-S3-CAM (M2145) + ST7789 (240x240 Square) Smart Watch
 * ============================================================================
 * Main Arduino Sketch Entry Point (.ino) — ST7789 + 2x2 Matrix Architecture:
 *   1. Display: ST7789 240x240 Square IPS on SPI2_HOST (FSPI), SPI Mode 3,
 *      20 MHz, SCK=GPIO 47, MOSI=GPIO 21, DC=GPIO 1, RST=GPIO 48, CS=-1,
 *      MISO=-1, 3-Wire SPI, DMA=SPI_DMA_CH_AUTO, Invert=true, RGB=false, Rotation=3.
 *   2. Input: 2x2 Button Matrix (Row 1=GPIO 2, Row 2=GPIO 14, Col 1=GPIO 41, Col 2=GPIO 42)
 *      with UP, DOWN, OK/SELECT, and MENU/BACK buttons.
 *   3. WiFi starts OFF at boot (0mA RF draw). Open WiFi Scan from the menu to
 *      scan nearby 2.4GHz networks, type passwords on the on-screen keyboard, and join.
 */

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <Arduino_GFX_Library.h>

#include "pin_config.h"
#include "rotary_input.h"
#include "watch_settings.h"
#include "camera_handycam.h"
#include "sd_gallery.h"
#include "usb_sd_reader.h"
#include "ai_vision_speaker.h"
#include "music_player.h"
#include "wifi_manager.h"
#include "wifi_radio.h"
#include "ui_gc9a01_round.h"

// ---------------- ST7789 240x240 SQUARE DISPLAY & PSRAM CANVAS ----------------
// SPI Host: SPI2_HOST (FSPI) | SPI Mode: 3 | SCK: 47 | MOSI: 21 | DC: 1 | RST: 48 | CS: -1 | MISO: -1
Arduino_DataBus *bus = new Arduino_ESP32SPI(
  TFT_DC_PIN   /* DC  = GPIO 1  */,
  TFT_CS_PIN   /* CS  = -1      */,
  TFT_SCLK_PIN /* SCK = GPIO 47 */,
  TFT_MOSI_PIN /* MOSI= GPIO 21 */,
  TFT_MISO_PIN /* MISO= -1      */,
  FSPI         /* SPI2_HOST     */
);
Arduino_GFX *gfx = new Arduino_ST7789(
  bus,
  TFT_RST_PIN     /* RST = GPIO 48 */,
  TFT_ROTATION    /* Rotation = 3 (0=0°, 1=90°, 2=180°, 3=270°) */,
  TFT_INVERT      /* IPS / Invert = true */,
  TFT_WIDTH       /* 240 */,
  TFT_HEIGHT      /* 240 */,
  TFT_COL_OFFSET1 /* col_offset1 = 0  */,
  TFT_ROW_OFFSET1 /* row_offset1 = 0  */,
  TFT_COL_OFFSET2 /* col_offset2 = 0  */,
  TFT_ROW_OFFSET2 /* row_offset2 = 80 (FIXES 80px left shift at Rotation 3!) */
);
Arduino_Canvas *canvas = new Arduino_Canvas(TFT_WIDTH, TFT_HEIGHT, gfx);

// ---------------- GLOBAL WATCH OS STATE ----------------
// WiFi defaults to FALSE (OFF) at boot to keep ESP32-S3 cool!
static WatchScreen g_screen         = SCREEN_HOME;
static uint8_t g_watchFace          = 0;
static uint8_t g_menuIndex          = 0;
static bool g_wifiEnabled           = false;
static int16_t g_paddleDeg          = 90;
static uint32_t g_lastRenderMs      = 0;

void dispatchRotaryEvent(RotaryEvent evt) {
  if (evt == EVT_NONE) return;

  // Dedicated GPIO 0 Camera Button (connected between GPIO 0 and GND):
  // - From any screen -> Safely exits USB Drive if active, then opens Camera immediately!
  // - Already in Camera -> Takes a photo to SD card!
  if (evt == EVT_CAM_BUTTON) {
    if (g_screen == SCREEN_USB_DRIVE) {
      exitUsbSdReaderMode();
    }
    if (g_screen != SCREEN_CAMERA) {
      g_gallery.fullscreenMode = false;
      g_gameMode = 0;
      stopWifiRadio();
      stopMusicAndFreeRamForCamera();
      if (!g_camState.initialized) {
        initOV2640Camera();
      }
      g_camState.streaming  = true;
      g_camState.activeTool = CAM_TOOL_SNAP;
      g_screen = SCREEN_CAMERA;
    } else {
      captureHandyCamFrameToSD();
      clearRotaryAfterScreenChange();
    }
    return;
  }

  // Global Long-Press (>= 500ms hold on MENU button): Safely eject USB Drive if active & go HOME!
  if (evt == EVT_LONG_PRESS) {
    if (g_screen == SCREEN_USB_DRIVE) {
      exitUsbSdReaderMode();
    }
    g_gallery.fullscreenMode = false;
    g_gameMode = 0;
    g_screen = SCREEN_HOME;
    return;
  }

  switch (g_screen) {
    case SCREEN_HOME:
      // Watch face wallpapers are configured in Settings (removed from Home dial)
      if (evt == EVT_SINGLE_CLICK || evt == EVT_DOUBLE_CLICK) g_screen = SCREEN_MENU;
      break;

    case SCREEN_MENU:
      if (evt == EVT_CW) g_menuIndex = (g_menuIndex + 1) % MENU_ITEM_COUNT;
      else if (evt == EVT_CCW) g_menuIndex = (g_menuIndex + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;
      else if (evt == EVT_SINGLE_CLICK) {
        const WatchScreen kTargets[MENU_ITEM_COUNT] = {
          SCREEN_CAMERA, SCREEN_GALLERY, SCREEN_MUSIC, SCREEN_RADIO,
          SCREEN_WIFI, SCREEN_GAMES, SCREEN_SETTINGS
        };
        g_screen = kTargets[g_menuIndex];
        if (g_screen == SCREEN_CAMERA) {
          // Always stop radio/music playback & free ~32 KB MP3 decoder RAM when Camera opens
          stopWifiRadio();
          stopMusicAndFreeRamForCamera();
          if (!g_camState.initialized) {
            initOV2640Camera();
          }
        } else if (g_screen == SCREEN_GALLERY) {
          // Always rescan /DCIM newest-first so newly captured photos appear immediately
          if (!g_gallery.mounted) initSDCardGallery();
          else scanSDGalleryFolder();
        } else if (g_screen == SCREEN_WIFI) {
          openWifiScreenAndScan(g_wifiEnabled);
        } else if (g_screen == SCREEN_RADIO) {
          initWifiRadioState();
          // Auto-start current preset station on entry if WiFi is connected and not already streaming
          if (WiFi.status() == WL_CONNECTED && !g_radio.active && !g_radio.connecting) {
            playWifiRadioStation(g_radio.currentIndex);
          }
        } else if (g_screen == SCREEN_MUSIC) {
          stopWifiRadio();
          ensureMp3Buffers();
          if (!g_music.initialized || g_music.trackCount == 0) {
            initMusicPlayer();
          }
          if (g_music.trackCount > 0) {
            if (!g_music.audioFile) {
              g_music.requestedTrackIndex = g_music.trackIndex;
              g_music.trackChangeRequested = true;
            }
            g_music.dmaBufferedUntilUs = micros();
            g_music.playing = true;
          }
        }
      } else if (evt == EVT_DOUBLE_CLICK) {
        g_screen = SCREEN_HOME;
      }
      break;

    case SCREEN_CAMERA:
      if (evt == EVT_CW) g_camState.activeTool = (g_camState.activeTool + 1) % CAM_TOOL_COUNT;
      else if (evt == EVT_CCW) g_camState.activeTool = (g_camState.activeTool + CAM_TOOL_COUNT - 1) % CAM_TOOL_COUNT;
      else if (evt == EVT_SINGLE_CLICK) {
        if (g_camState.activeTool == CAM_TOOL_SNAP) {
          captureHandyCamFrameToSD();
        } else if (g_camState.activeTool == CAM_TOOL_DETECT) {
          g_camState.aiHudVisible = true;
          if (g_camState.initialized) {
            camera_fb_t *fb = esp_camera_fb_get();
            if (fb) {
              // 1. Run local on-device inference first (without speaking yet)
              runLocalAIInference(fb, &g_localTarget, false);
              esp_camera_fb_return(fb);
            }
          }
          // 2. Immediately render & flush the detected label + bounding box to the 240x240 display
          renderHandyCamScreen(canvas);
          canvas->flush();
          // 3. Speak the detected object once at a calm, clear pace over I2S DMA
          speakLocalAITarget(g_localTarget.speechText);
          // 4. Drain any queued button clicks/bounces that occurred during speech
          clearRotaryAfterScreenChange();
        } else if (g_camState.activeTool == CAM_TOOL_WB) {
          cycleCameraWbMode();
        } else if (g_camState.activeTool == CAM_TOOL_NIGHT) {
          toggleCameraNightBoost();
        } else if (g_camState.activeTool == CAM_TOOL_STREAM) {
          if (!g_camState.initialized) {
            stopMusicAndFreeRamForCamera();
            initOV2640Camera();
          }
          g_camState.streaming = !g_camState.streaming;
        } else if (g_camState.activeTool == CAM_TOOL_ZOOM) {
          cycleCameraZoom();
        } else if (g_camState.activeTool == CAM_TOOL_FILTER) {
          cycleCameraFilter();
        } else if (g_camState.activeTool == CAM_TOOL_EXPOSURE) {
          cycleCameraExposure();
        }
      } else if (evt == EVT_DOUBLE_CLICK) {
        g_screen = SCREEN_MENU;
      }
      break;

    case SCREEN_GALLERY:
      if (evt == EVT_CW && g_gallery.fileCount > 0) {
        g_gallery.selectedIndex = (g_gallery.selectedIndex + 1) % g_gallery.fileCount;
      } else if (evt == EVT_CCW && g_gallery.fileCount > 0) {
        g_gallery.selectedIndex = (g_gallery.selectedIndex + g_gallery.fileCount - 1) % g_gallery.fileCount;
      } else if (evt == EVT_SINGLE_CLICK) {
        g_gallery.fullscreenMode = !g_gallery.fullscreenMode;
      } else if (evt == EVT_DOUBLE_CLICK) {
        if (g_gallery.fullscreenMode) g_gallery.fullscreenMode = false;
        else g_screen = SCREEN_MENU;
      }
      break;

    case SCREEN_MUSIC:
      if (evt == EVT_DOUBLE_CLICK) {
        if (g_music.songListOpen) {
          g_music.songListOpen = false;
        } else if (g_music.volumeEditMode) {
          g_music.volumeEditMode = false;
        } else {
          g_screen = SCREEN_MENU;
        }
      } else {
        handleMusicRotaryEvent(evt);
      }
      break;

    case SCREEN_RADIO:
      if (handleWifiRadioRotaryEvent(evt)) {
        g_screen = SCREEN_MENU;
      } else if (g_radio.openWifiRequested) {
        g_radio.openWifiRequested = false;
        openWifiScreenAndScan(g_wifiEnabled);
        g_screen = SCREEN_WIFI;
      }
      break;

    case SCREEN_WIFI:
      if (handleWifiRotaryEvent(evt, g_wifiEnabled)) {
        g_screen = SCREEN_MENU;
      }
      break;

    case SCREEN_GAMES:
      if (handleGamesRotaryEvent(evt, g_paddleDeg)) {
        g_screen = SCREEN_MENU;
      }
      break;

    case SCREEN_SETTINGS: {
      bool testAudioRequested = false;
      bool camSettingsChanged = false;
      bool tzChanged = false;
      bool openUsbReader = false;
      if (handleSettingsRotaryEvent(evt, g_watchFace, testAudioRequested, camSettingsChanged, tzChanged, openUsbReader)) {
        g_screen = SCREEN_MENU;
      } else if (openUsbReader) {
        stopWifiRadio();
        stopMusicAndFreeRamForCamera();
        enterUsbSdReaderMode();
        g_screen = SCREEN_USB_DRIVE;
      } else if (tzChanged) {
        applyTimezoneAndSyncNtp();
      } else if (camSettingsChanged) {
        if (g_camState.initialized) {
          applyCameraSensorQuality(esp_camera_sensor_get());
        }
      } else if (testAudioRequested) {
        stopWifiRadio();
        if (g_music.playing) {
          g_music.playing = false;
          delay(25);
        }
        playStartupChimeI2S();
        clearRotaryAfterScreenChange();
      }
      break;
    }

    case SCREEN_USB_DRIVE:
      if (evt == EVT_SINGLE_CLICK || evt == EVT_DOUBLE_CLICK) {
        exitUsbSdReaderMode();
        g_screen = SCREEN_SETTINGS;
      }
      break;
  }
}

void setup() {
  // IMPORTANT: Keep ESP32-S3 at 240 MHz (do NOT call setCpuFrequencyMhz(160))!
  // The ESP32-S3 LCD_CAM peripheral requires PLL_F240M_CLK (240MHz) to generate
  // the 20MHz XCLK on GPIO 15 for M2145 / OV2640 sensor initialization.
  Serial.begin(115200);
  Serial.println("Booting ChronoS3 (WiFi Scanner + Keyboard, Newest-First Gallery, Core-0 Audio)...");

#if (TFT_BL_PIN >= 0)
  pinMode(TFT_BL_PIN, OUTPUT);
  digitalWrite(TFT_BL_PIN, HIGH);
#endif

  // Keep WiFi persistent flash managed cleanly by our NVS store ("chronos3_wifi")
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);

  // Load persisted Settings from ESP32 NVS (Audio, Boot Anim, Menu, Watch Face, Timezone, OV2640)
  loadWatchSettings();
  g_watchFace = g_settings.watchFaceStyle;
  g_screen    = (g_settings.bootScreen == BOOT_TO_MENU) ? SCREEN_MENU : SCREEN_HOME;

  // 1. Initialize ST7789 240x240 Square Display Canvas FIRST (SPI2_HOST, 20MHz, SPI_MODE3 via CS=-1)
  // so its 115,200-byte contiguous framebuffer allocation succeeds before any heap fragmentation.
  canvas->begin(TFT_SPI_FREQ_HZ);
  gfx->invertDisplay(TFT_INVERT);
  canvas->fillScreen(COLOR_BG_OBSIDIAN);

  // Optional Animated Boot Splash (configurable ON/OFF in Settings)
  if (g_settings.bootAnimation) {
    playBootAnimation(canvas);
  }

  // 2. Pre-allocate MP3 decoder workspace right after canvas->begin() while heap is unfragmented!
  ensureMp3Buffers();

  // 3. Initialize SD Card, I2S Speaker, Local AI, and OV2640 High-Res Viewfinder
  initSDCardGallery();
  initI2SSpeaker();
  initLocalAIModel();
  initOV2640Camera();

  // 3B. Non-blocking Auto-Reconnect to Saved WiFi (from NVS) -> Auto-syncs NTP Date & Time!
  autoConnectSavedWifiOnBoot(g_wifiEnabled);

  // 4. Initialize 2x2 Button Matrix + Dedicated GPIO 0 Camera Shutter Button
  initRotarySwitch();

  // 5. Draw Initial Boot Screen (Watch Face or Default Menu) & Optional Startup Audio Chime
  if (g_screen == SCREEN_MENU) {
    renderMainMenu(canvas, g_menuIndex);
  } else {
    renderHomeWatchFace(canvas, g_watchFace, g_wifiEnabled);
  }
  canvas->flush();

  if (g_settings.startupAudio) {
    playStartupChimeI2S();
  }
}

void loop() {
  // Service Core-0 I2S Music track state & non-blocking 2.4GHz WiFi scan/connect
  serviceMusicPlayerI2S();
  serviceWifiManager();
  g_wifiEnabled = g_wifi.radioEnabled;

  // Drain accumulated 2x2 Matrix button events; if a screen change occurs,
  // absorb any button release bounce so it never misfires inside the new screen!
  bool hadInput = false;
  RotaryEvent evt;
  while ((evt = pollRotarySwitch(false)) != EVT_NONE) {
    WatchScreen prevScreen = g_screen;
    dispatchRotaryEvent(evt);
    hadInput = true;
    if (g_screen != prevScreen) {
      clearRotaryAfterScreenChange();
      break;
    }
  }

  // Run Games, Camera, and Radial Menu at full unthrottled FPS;
  // pace active Music playback UI at 110ms (~9 FPS) while Core 0 streams I2S DMA
  uint32_t nowMs = millis();
  bool highFpsScreen = (
    g_screen == SCREEN_GAMES ||
    g_screen == SCREEN_CAMERA ||
    g_screen == SCREEN_MENU
  );
  bool audioStreaming = g_music.playing || g_radio.active;
  uint32_t targetFrameIntervalMs =
    (audioStreaming && (g_screen == SCREEN_MUSIC || g_screen == SCREEN_RADIO || g_screen == SCREEN_HOME))
      ? 110u
      : 30u;

  if (hadInput || highFpsScreen || (nowMs - g_lastRenderMs) >= targetFrameIntervalMs) {
    g_lastRenderMs = nowMs;

    switch (g_screen) {
      case SCREEN_HOME:
        renderHomeWatchFace(canvas, g_watchFace, g_wifiEnabled);
        break;
      case SCREEN_MENU:
        renderMainMenu(canvas, g_menuIndex);
        break;
      case SCREEN_CAMERA:
        renderHandyCamScreen(canvas);
        break;
      case SCREEN_GALLERY:
        renderSDGalleryScreen(canvas);
        break;
      case SCREEN_MUSIC:
        renderMusicPlayerScreen(canvas);
        break;
      case SCREEN_RADIO:
        renderWifiRadioScreen(canvas);
        break;
      case SCREEN_WIFI:
        renderWifiScreen(canvas, g_wifiEnabled);
        break;
      case SCREEN_GAMES:
        renderGamesScreen(canvas, g_paddleDeg);
        break;
      case SCREEN_SETTINGS:
        renderSettingsScreen(canvas);
        break;
      case SCREEN_USB_DRIVE:
        renderUsbDriveScreen(canvas);
        break;
    }

    // Core 0 streams I2S DMA independently while Core 1 flushes the 20MHz ST7789 SPI display
    canvas->flush();

    // Run deferred Radio Garden HTTPS city search right after "Fetching live stations..." is flushed
    if (g_radio.pendingRgSearch) {
      executePendingRadioGardenSearch();
      g_lastRenderMs = 0; // Force immediate re-render with search results
    }
  }

  delay(1);
}
