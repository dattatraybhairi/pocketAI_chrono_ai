/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/camera_handycam.h
 * PROJECT: ChronoS3 — Dedicated OV2640 High-Res Supersampled Viewfinder Driver
 * ============================================================================
 * Eliminates pixelation on the 240x240 ST7789 display:
 *   1. Runs OV2640 live stream in HIGH-RES VGA (640x480) RGB565 in OPI PSRAM!
 *      - Forces OV2640 out of noisy/blocky CIF (400x296) subsampling into its
 *        sharp SVGA full-sensor optical readout.
 *      - Center 480x480 region is 2x2 area-averaged (SWAR RGB565 supersampling)
 *        into 240x240 native ST7789 pixels -> zero aliasing, zero pixelation!
 *      - At 2x zoom, displays crisp 1:1 native 240x240 pixels with zero upscale blur!
 *   2. Active frame-arrival self-test during init with automatic graceful fallback:
 *      VGA 640x480 (2FB) -> HVGA 480x320 (2FB) -> VGA (1FB) -> QVGA -> 240x240 -> QQVGA
 *   3. Full OV2640 ISP Calibration (AWB+Gain+5 WB modes, AEC+AEC2, Night 16x Boost,
 *      BPC, WPC, RAW_GMA, LENC, DCW, tuned Contrast/Saturation).
 */

#ifndef CAMERA_HANDYCAM_H
#define CAMERA_HANDYCAM_H

#include <Arduino.h>
#include "esp_camera.h"
#include "pin_config.h"
#include "watch_settings.h"

enum CameraControlTool {
  CAM_TOOL_SNAP = 0,
  CAM_TOOL_DETECT,
  CAM_TOOL_WB,
  CAM_TOOL_NIGHT,
  CAM_TOOL_ZOOM,
  CAM_TOOL_FILTER,
  CAM_TOOL_EXPOSURE,
  CAM_TOOL_STREAM,
  CAM_TOOL_COUNT
};

struct HandyCamState {
  bool initialized = false;
  bool syntheticFallback = false;
  bool streaming = true;
  bool aiHudVisible = false;
  uint8_t activeTool = 0;
  uint8_t zoomLevel = 1;     // 1x, 2x, 4x
  uint8_t filterMode = 0;    // 0=Normal, 1=IR_Night, 2=Thermal, 3=Cyber
  int8_t exposureEv = 0;     // -2 .. +2
  uint16_t fps = 24;
  esp_err_t lastError = ESP_OK;
  uint8_t activeProfile = 0;
  uint16_t sensorPid = 0;
  uint16_t liveW = 0;        // Actual live viewfinder frame width (e.g. 640)
  uint16_t liveH = 0;        // Actual live viewfinder frame height (e.g. 480)
};

static HandyCamState g_camState;

// Fast Little-Endian <-> Big-Endian RGB565 byte swap
inline uint16_t swapRgb565ByteOrder(uint16_t px) {
  return (uint16_t)((px >> 8) | (px << 8));
}

// Branchless SWAR RGB565 exact 2-pixel average (zero channel bleed, 3 CPU ops)
inline uint16_t avg2Rgb565(uint16_t a, uint16_t b) {
  return (uint16_t)((a & b) + (((a ^ b) & 0xF7DEu) >> 1));
}

// Branchless 2x2 box-filter supersampling average of 4 LE RGB565 pixels
inline uint16_t avg4Rgb565(uint16_t a, uint16_t b, uint16_t c, uint16_t d) {
  return avg2Rgb565(avg2Rgb565(a, b), avg2Rgb565(c, d));
}

inline framesize_t getSelectedOv2640Framesize() {
  switch (g_settings.camPhotoRes % 4) {
    case CAM_RES_SVGA: return FRAMESIZE_SVGA;  // 800x600
    case CAM_RES_XGA:  return FRAMESIZE_XGA;   // 1024x768
    case CAM_RES_UXGA: return FRAMESIZE_UXGA;  // 1600x1200 (Full 2MP)
    case CAM_RES_SXGA:
    default:           return FRAMESIZE_SXGA;  // 1280x1024 (1.3MP)
  }
}

inline int getSelectedOv2640JpegQuality() {
  switch (g_settings.camJpegQual % 3) {
    case CAM_QUAL_FAST: return 15;
    case CAM_QUAL_MED:  return 10;
    case CAM_QUAL_HIGH:
    default:            return 6; // Ultra-high OV2640 hardware JPEG clarity
  }
}

inline const char *getSelectedOv2640ResLabel() {
  static const char *kResLabels[4] = { "SVGA", "XGA", "SXGA", "2MP" };
  return kResLabels[g_settings.camPhotoRes % 4];
}

inline const char *getOv2640WbShortLabel() {
  static const char *kWbShort[5] = { "AUTO", "SUN", "CLD", "OFC", "HOM" };
  return kWbShort[g_settings.camWbMode % 5];
}

inline const char *getLiveViewfinderResTag() {
  if (!psramFound()) return "NOPSR";
  if (g_camState.liveW >= 640) return "VGA";
  if (g_camState.liveW >= 480) return "HVGA";
  if (g_camState.liveW >= 320) return "QVGA";
  if (g_camState.liveW >= 240) return "240p";
  return "LOW";
}

inline void populateBaseCameraConfig(camera_config_t &config) {
  memset(&config, 0, sizeof(camera_config_t));
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = CAM_PIN_D0;
  config.pin_d1       = CAM_PIN_D1;
  config.pin_d2       = CAM_PIN_D2;
  config.pin_d3       = CAM_PIN_D3;
  config.pin_d4       = CAM_PIN_D4;
  config.pin_d5       = CAM_PIN_D5;
  config.pin_d6       = CAM_PIN_D6;
  config.pin_d7       = CAM_PIN_D7;
  config.pin_xclk     = CAM_PIN_XCLK;
  config.pin_pclk     = CAM_PIN_PCLK;
  config.pin_vsync    = CAM_PIN_VSYNC;
  config.pin_href     = CAM_PIN_HREF;
  config.pin_sccb_sda = CAM_PIN_SIOD;
  config.pin_sccb_scl = CAM_PIN_SIOC;
  config.pin_pwdn     = CAM_PIN_PWDN;
  config.pin_reset    = CAM_PIN_RESET;
  config.pixel_format = PIXFORMAT_RGB565;
  config.jpeg_quality = getSelectedOv2640JpegQuality();
}

/**
 * Full OV2640 DSP & ISP Calibration for sharp, vivid, low-noise imaging
 * in both daylight and low-light indoor environments.
 */
inline void applyCameraSensorQuality(sensor_t *s) {
  if (!s) return;

  bool night = g_settings.camNightBoost;
  uint8_t wbMode = g_settings.camWbMode % 5;

  // 1. Sensor Orientation (follows pin_config.h)
  if (s->set_hmirror)       s->set_hmirror(s, CAM_HMIRROR);
  if (s->set_vflip)         s->set_vflip(s, CAM_VFLIP);

  // 2. White Balance & Color Accuracy (OV2640 AWB + Gain + Mode)
  if (s->set_whitebal)      s->set_whitebal(s, 1);
  if (s->set_awb_gain)      s->set_awb_gain(s, 1);
  if (s->set_wb_mode)       s->set_wb_mode(s, wbMode);

  // 3. Auto Exposure + DSP Night-AEC + Gain Ceiling
  int8_t effEv = g_camState.exposureEv + (night ? 1 : 0);
  if (effEv > 2) effEv = 2;
  if (effEv < -2) effEv = -2;
  if (s->set_exposure_ctrl) s->set_exposure_ctrl(s, 1);
  if (s->set_aec2)          s->set_aec2(s, 1);
  if (s->set_ae_level)      s->set_ae_level(s, effEv);
  if (s->set_gain_ctrl)     s->set_gain_ctrl(s, 1);
  // 4x ceiling in daylight keeps grain/noise ultra-low; 16x ceiling brightens dim rooms
  if (s->set_gainceiling)   s->set_gainceiling(s, night ? GAINCEILING_16X : GAINCEILING_4X);

  // 4. OV2640 Optical & Pixel Defect Corrections
  if (s->set_bpc)           s->set_bpc(s, 1);       // Black Pixel Cancellation
  if (s->set_wpc)           s->set_wpc(s, 1);       // White Pixel Cancellation
  if (s->set_raw_gma)       s->set_raw_gma(s, 1);   // Full Gamma Curve (dynamic range)
  if (s->set_lenc)          s->set_lenc(s, 1);      // Lens Shading Correction (removes vignetting)
  if (s->set_dcw)           s->set_dcw(s, 1);       // Clean Downsize Scaling

  // 5. OV2640 SDE Color & Crisp Micro-Contrast Tuning
  if (s->set_special_effect)s->set_special_effect(s, 0); // Normal SDE
  if (s->set_denoise)       s->set_denoise(s, 0);        // Preserve crisp edges (no blur)
  if (s->set_contrast)      s->set_contrast(s, night ? 1 : 2); // Crisp punchy IPS micro-contrast
  if (s->set_saturation)    s->set_saturation(s, 1);           // Vivid natural color
  if (s->set_brightness)    s->set_brightness(s, night ? 1 : 0);
  if (s->set_quality)       s->set_quality(s, getSelectedOv2640JpegQuality());
}

inline bool initOV2640Camera() {
  if (g_camState.initialized) {
    return true;
  }

  esp_camera_deinit();

  // Internal pull-ups on SCCB I2C (GPIO 4/5) for clean OV2640 register writes
  pinMode(CAM_PIN_SIOD, INPUT_PULLUP);
  pinMode(CAM_PIN_SIOC, INPUT_PULLUP);

#if (CAM_PIN_PWDN >= 0)
  pinMode(CAM_PIN_PWDN, OUTPUT);
  digitalWrite(CAM_PIN_PWDN, LOW);
#endif
#if (CAM_PIN_RESET >= 0)
  pinMode(CAM_PIN_RESET, OUTPUT);
  digitalWrite(CAM_PIN_RESET, LOW);
  delay(10);
  digitalWrite(CAM_PIN_RESET, HIGH);
#endif

  delay(25);

  bool hasPsram = psramFound();
  Serial.printf("[OV2640] Probing sensor (PSRAM=%s, FreePSRAM=%u, FreeHeap=%u)...\n",
                hasPsram ? "OPI_OK" : "DISABLED",
                (unsigned)(hasPsram ? ESP.getFreePsram() : 0),
                (unsigned)ESP.getFreeHeap());

  struct CamInitProfile {
    const char *name;
    framesize_t frameSize;
    camera_fb_location_t fbLoc;
    size_t fbCount;
    camera_grab_mode_t grabMode;
    int xclkHz;
    bool requiresPsram;
  };

  // High-Resolution Supersampled OV2640 Viewfinder Ladder:
  // VGA (640x480) & HVGA (480x320) activate OV2640's crisp SVGA optical readout
  // instead of noisy 4x4-subsampled CIF mode, then 2x2-supersample onto 240x240!
  const CamInitProfile kProfiles[6] = {
    {"OV2640_VGA_640x480_2FB",  FRAMESIZE_VGA,     CAMERA_FB_IN_PSRAM, 2, CAMERA_GRAB_LATEST,     16000000, true},
    {"OV2640_HVGA_480x320_2FB", FRAMESIZE_HVGA,    CAMERA_FB_IN_PSRAM, 2, CAMERA_GRAB_LATEST,     16000000, true},
    {"OV2640_VGA_640x480_1FB",  FRAMESIZE_VGA,     CAMERA_FB_IN_PSRAM, 1, CAMERA_GRAB_WHEN_EMPTY, 12000000, true},
    {"OV2640_QVGA_320x240_2FB", FRAMESIZE_QVGA,    CAMERA_FB_IN_PSRAM, 2, CAMERA_GRAB_LATEST,     20000000, true},
    {"OV2640_240x240_1FB",      FRAMESIZE_240X240, CAMERA_FB_IN_PSRAM, 1, CAMERA_GRAB_WHEN_EMPTY, 20000000, true},
    {"OV2640_QQVGA_DRAM",       FRAMESIZE_QQVGA,   CAMERA_FB_IN_DRAM,  1, CAMERA_GRAB_WHEN_EMPTY, 16000000, false}
  };

  esp_err_t lastErr = ESP_FAIL;

  for (uint8_t i = 0; i < 6; i++) {
    if (kProfiles[i].requiresPsram && !hasPsram) {
      continue;
    }

    camera_config_t config;
    populateBaseCameraConfig(config);
    config.xclk_freq_hz = kProfiles[i].xclkHz;
    config.frame_size   = kProfiles[i].frameSize;
    config.fb_location  = kProfiles[i].fbLoc;
    config.fb_count     = kProfiles[i].fbCount;
    config.grab_mode    = kProfiles[i].grabMode;

    esp_err_t err = esp_camera_init(&config);
    if (err == ESP_OK) {
      sensor_t *s = esp_camera_sensor_get();
      if (s) {
        g_camState.sensorPid = s->id.PID;
        applyCameraSensorQuality(s);
      }

      // Verify actual DMA frame delivery & warm up 4 frames so AEC/AWB lock cleanly
      bool gotValidFrame = false;
      uint16_t actualW = 0, actualH = 0;
      for (int w = 0; w < 4; w++) {
        camera_fb_t *warm = esp_camera_fb_get();
        if (warm && warm->buf && warm->width > 0 && warm->height > 0) {
          gotValidFrame = true;
          actualW = warm->width;
          actualH = warm->height;
        }
        if (warm) esp_camera_fb_return(warm);
        delay(15);
      }

      if (gotValidFrame) {
        g_camState.initialized = true;
        g_camState.syntheticFallback = false;
        g_camState.lastError = ESP_OK;
        g_camState.activeProfile = i + 1;
        g_camState.liveW = actualW;
        g_camState.liveH = actualH;
        Serial.printf("[OV2640] Ready on Stage %u (%s) | Live=%ux%u | PID=0x%04x | Snap=%s Q=%d\n",
                      (unsigned)(i + 1), kProfiles[i].name,
                      (unsigned)actualW, (unsigned)actualH,
                      (unsigned)g_camState.sensorPid,
                      getSelectedOv2640ResLabel(), getSelectedOv2640JpegQuality());
        return true;
      }

      Serial.printf("[OV2640] Stage %u (%s) returned no DMA frame — stepping down...\n",
                    (unsigned)(i + 1), kProfiles[i].name);
      esp_camera_deinit();
      delay(20);
      continue;
    }

    lastErr = err;
    Serial.printf("[OV2640] Stage %u (%s) failed: 0x%x — retrying...\n",
                  (unsigned)(i + 1), kProfiles[i].name, (unsigned)err);
    esp_camera_deinit();
    delay(20);
  }

  g_camState.initialized = false;
  g_camState.syntheticFallback = true;
  g_camState.lastError = lastErr;
  g_camState.liveW = 0;
  g_camState.liveH = 0;
  Serial.printf("[OV2640] All stages failed (err=0x%x). Synthetic viewfinder active.\n",
                (unsigned)lastErr);
  return false;
}

inline void cycleCameraFilter() {
  g_camState.filterMode = (g_camState.filterMode + 1) % 4;
}

inline void cycleCameraWbMode() {
  g_settings.camWbMode = (uint8_t)((g_settings.camWbMode + 1) % 5);
  saveWatchSettings();
  if (g_camState.initialized) {
    applyCameraSensorQuality(esp_camera_sensor_get());
  }
}

inline void toggleCameraNightBoost() {
  g_settings.camNightBoost = !g_settings.camNightBoost;
  saveWatchSettings();
  if (g_camState.initialized) {
    applyCameraSensorQuality(esp_camera_sensor_get());
  }
}

inline void cycleCameraExposure() {
  g_camState.exposureEv++;
  if (g_camState.exposureEv > 2) g_camState.exposureEv = -2;
  if (g_camState.initialized) {
    applyCameraSensorQuality(esp_camera_sensor_get());
  }
}

inline void cycleCameraZoom() {
  if (g_camState.zoomLevel == 1) g_camState.zoomLevel = 2;
  else if (g_camState.zoomLevel == 2) g_camState.zoomLevel = 4;
  else g_camState.zoomLevel = 1;
}

#endif // CAMERA_HANDYCAM_H
