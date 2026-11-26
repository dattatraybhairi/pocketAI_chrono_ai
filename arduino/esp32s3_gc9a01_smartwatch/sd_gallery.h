/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/sd_gallery.h
 * PROJECT: ChronoS3 — Native 240x240 HD MicroSD Gallery & OV2640 Capture Engine
 * ============================================================================
 * Crystal-Clear Full-Native 240x240 Gallery Pipeline:
 *  - Upgraded preview buffer from 120x120 (blocky 2x2 upscale) to FULL NATIVE
 *    240x240 RGB565 (115.2 KB in 8MB OPI PSRAM) for 1:1 pixel-sharp ST7789 display!
 *  - High-resolution JPEG decoder uses JPG_SCALE_2X (800x600 / 640x512 / 512x384 /
 *    400x300) or JPG_SCALE_NONE (<=640px) — NEVER blurry DC-only JPG_SCALE_8X!
 *  - 2x2 SWAR box-filtered supersampling downscales decoded high-res frames into
 *    razor-sharp, anti-aliased 240x240 native ST7789 images.
 *  - Automatically ignores legacy 120x120 (.RGB 28.8KB) sidecars, re-decodes the
 *    original high-res .JPG cleanly, and caches the new 240x240 sidecar on SD.
 *  - Dedicated OV2640 Hardware JPEG capture up to UXGA 1600x1200 (2MP) Q=6 with
 *    verified 4KB chunked SD_MMC writes and SOI/EOI validation.
 */

#ifndef SD_GALLERY_H
#define SD_GALLERY_H

#include <Arduino.h>
#include "esp_idf_version.h"
#include "FS.h"
#include "SD_MMC.h"
#include "esp_camera.h"
#include "img_converters.h"
#include "pin_config.h"
#include "camera_handycam.h"

#define MAX_GALLERY_FILES 128
#define PREVIEW_W         240
#define PREVIEW_H         240
#define PREVIEW_PIXELS    (PREVIEW_W * PREVIEW_H)
#define PREVIEW_BYTES     (PREVIEW_PIXELS * sizeof(uint16_t))

struct SDPhotoEntry {
  char filename[24];
  char fullPath[48];
  uint32_t sizeBytes;
};

struct SDGalleryState {
  bool mounted = false;
  SDPhotoEntry files[MAX_GALLERY_FILES];
  uint16_t fileCount = 0;
  uint16_t selectedIndex = 0;
  bool fullscreenMode = false;
  bool showExifOverlay = true;

  // Lazy-allocated FULL NATIVE 240x240 true-color RGB565 buffer (115.2 KB in PSRAM)
  uint16_t *previewBuf = NULL;
  int16_t loadedIndex = -1;
  uint16_t decodedW = PREVIEW_W;
  uint16_t decodedH = PREVIEW_H;
  uint16_t photoOrigW = 0;
  uint16_t photoOrigH = 0;

  // Live SD capture status toast (displayed on camera HUD for 2.5s)
  bool lastSaveOk = true;
  uint32_t lastSaveMs = 0;
  char lastStatusMsg[36] = "";
};

static SDGalleryState g_gallery;

inline void setGalleryStatus(bool ok, const char *msg) {
  g_gallery.lastSaveOk = ok;
  g_gallery.lastSaveMs = millis();
  strncpy(g_gallery.lastStatusMsg, msg, sizeof(g_gallery.lastStatusMsg) - 1);
  g_gallery.lastStatusMsg[sizeof(g_gallery.lastStatusMsg) - 1] = '\0';
}

inline bool ensurePreviewBuffer() {
  if (g_gallery.previewBuf != NULL) return true;
  if (psramFound()) {
    g_gallery.previewBuf = (uint16_t *)ps_malloc(PREVIEW_BYTES);
  } else {
    g_gallery.previewBuf = (uint16_t *)malloc(PREVIEW_BYTES);
  }
  if (g_gallery.previewBuf != NULL) {
    memset(g_gallery.previewBuf, 0, PREVIEW_BYTES);
    return true;
  }
  return false;
}

/**
 * Reliable chunked SD_MMC file writer (4 KB chunks + flush + byte-count check)
 * Prevents partial/corrupted writes on 1-bit SD_MMC buses under high-res JPEGs.
 */
inline bool writeBufferToSDVerified(const char *path, const uint8_t *data, size_t len) {
  if (!g_gallery.mounted || !data || len == 0) return false;
  if (!SD_MMC.exists("/DCIM")) {
    SD_MMC.mkdir("/DCIM");
  }
  File f = SD_MMC.open(path, FILE_WRITE);
  if (!f) {
    Serial.printf("[SD] ERROR: Cannot open %s for write\n", path);
    return false;
  }
  size_t totalWritten = 0;
  const size_t kChunk = 4096;
  while (totalWritten < len) {
    size_t toWrite = len - totalWritten;
    if (toWrite > kChunk) toWrite = kChunk;
    size_t w = f.write(data + totalWritten, toWrite);
    if (w == 0) {
      Serial.printf("[SD] ERROR: Write stalled at %u/%u bytes on %s\n",
                    (unsigned)totalWritten, (unsigned)len, path);
      f.close();
      SD_MMC.remove(path);
      return false;
    }
    totalWritten += w;
  }
  f.flush();
  f.close();
  return (totalWritten == len);
}

/**
 * Inspects JPEG SOF0/SOF2 marker to read actual width & height before decoding,
 * preventing buffer overflows when opening high-res JPEGs from SD card.
 */
inline bool parseJpegDimensions(const uint8_t *buf, size_t len, uint16_t &outW, uint16_t &outH) {
  if (!buf || len < 16 || buf[0] != 0xFF || buf[1] != 0xD8) return false;
  size_t idx = 2;
  while (idx + 9 < len) {
    if (buf[idx] != 0xFF) {
      idx++;
      continue;
    }
    uint8_t marker = buf[idx + 1];
    if (marker == 0xFF) {
      idx++;
      continue;
    }
    if (marker == 0xD8 || marker == 0xD9 || (marker >= 0xD0 && marker <= 0xD7)) {
      idx += 2;
      continue;
    }
    uint16_t segLen = (uint16_t)((buf[idx + 2] << 8) | buf[idx + 3]);
    if (segLen < 2 || idx + 2 + segLen > len) break;

    // SOF0 (Baseline) or SOF2 (Progressive)
    if (marker == 0xC0 || marker == 0xC2) {
      outH = (uint16_t)((buf[idx + 5] << 8) | buf[idx + 6]);
      outW = (uint16_t)((buf[idx + 7] << 8) | buf[idx + 8]);
      return (outW > 0 && outH > 0);
    }
    idx += 2 + segLen;
  }
  return false;
}

/**
 * Center-crops (with optional digital zoom), area-supersamples (2x2 box filter
 * when cropDim >= 440, 2-tap anti-alias when >= 300), and rotates an RGB565 source
 * image into g_gallery.previewBuf (FULL NATIVE 240x240, un-inverted Little-Endian RGB565).
 */
inline void buildRotatedPreviewFromRgb565(
  const uint16_t *src,
  uint16_t srcW,
  uint16_t srcH,
  bool swapEndian,
  uint8_t zoomLevel = 1
) {
  if (!src || srcW == 0 || srcH == 0 || !ensurePreviewBuffer()) return;
  if (zoomLevel < 1) zoomLevel = 1;

  uint16_t cropDim = ((srcW < srcH) ? srcW : srcH) / zoomLevel;
  if (cropDim < 16) cropDim = 16;
  uint16_t offX = (srcW - cropDim) / 2;
  uint16_t offY = (srcH - cropDim) / 2;

  bool useBox2x2   = (cropDim >= 440);
  bool useAntiAlias = (!useBox2x2 && cropDim >= 300);

  uint16_t *dst = g_gallery.previewBuf;

  for (uint16_t y = 0; y < PREVIEW_H; y++) {
    uint16_t *dstRow = dst + ((uint32_t)y * PREVIEW_W);
    for (uint16_t x = 0; x < PREVIEW_W; x++) {
      uint16_t rx, ry;
#if (CAM_ROTATION == 1)
      rx = y;
      ry = (PREVIEW_W - 1) - x;
#elif (CAM_ROTATION == 2)
      rx = (PREVIEW_W - 1) - x;
      ry = (PREVIEW_H - 1) - y;
#elif (CAM_ROTATION == 3)
      rx = (PREVIEW_H - 1) - y;
      ry = x;
#else
      rx = x;
      ry = y;
#endif
      uint16_t sx = offX + (uint16_t)(((uint32_t)rx * cropDim) / PREVIEW_W);
      uint16_t sy = offY + (uint16_t)(((uint32_t)ry * cropDim) / PREVIEW_H);
      uint32_t row0 = (uint32_t)sy * srcW;

      uint16_t outPx;
      if (useBox2x2) {
        uint16_t sx1 = (sx + 1 < srcW) ? (uint16_t)(sx + 1) : sx;
        uint16_t sy1 = (sy + 1 < srcH) ? (uint16_t)(sy + 1) : sy;
        uint32_t row1 = (uint32_t)sy1 * srcW;
        uint16_t p00 = src[row0 + sx];
        uint16_t p10 = src[row0 + sx1];
        uint16_t p01 = src[row1 + sx];
        uint16_t p11 = src[row1 + sx1];
        if (swapEndian) {
          p00 = swapRgb565ByteOrder(p00);
          p10 = swapRgb565ByteOrder(p10);
          p01 = swapRgb565ByteOrder(p01);
          p11 = swapRgb565ByteOrder(p11);
        }
        outPx = avg4Rgb565(p00, p10, p01, p11);
      } else if (useAntiAlias) {
        uint16_t sx1 = (sx + 1 < srcW) ? (uint16_t)(sx + 1) : sx;
        uint16_t sy1 = (sy + 1 < srcH) ? (uint16_t)(sy + 1) : sy;
        uint16_t p00 = src[row0 + sx];
        uint16_t p11 = src[(uint32_t)sy1 * srcW + sx1];
        if (swapEndian) {
          p00 = swapRgb565ByteOrder(p00);
          p11 = swapRgb565ByteOrder(p11);
        }
        outPx = avg2Rgb565(p00, p11);
      } else {
        uint16_t p00 = src[row0 + sx];
        outPx = swapEndian ? swapRgb565ByteOrder(p00) : p00;
      }
      dstRow[x] = outPx;
    }
  }
  g_gallery.decodedW = PREVIEW_W;
  g_gallery.decodedH = PREVIEW_H;
}

/**
 * Crisp 3x3 Unsharp-Mask micro-contrast filter on the native 240x240 true-color
 * Little-Endian RGB565 buffer. Runs once on photo decode/capture (~5ms on S3)
 * to restore crisp edge definition on the 1.3" ST7789 IPS panel.
 */
inline void sharpenPreview240() {
  if (!g_gallery.previewBuf) return;
  uint16_t *srcCopy = (uint16_t *)(psramFound() ? ps_malloc(PREVIEW_BYTES) : NULL);
  if (!srcCopy) return;
  memcpy(srcCopy, g_gallery.previewBuf, PREVIEW_BYTES);

  uint16_t *dst = g_gallery.previewBuf;
  for (uint16_t y = 1; y < PREVIEW_H - 1; y++) {
    uint32_t row  = (uint32_t)y * PREVIEW_W;
    uint32_t rowU = row - PREVIEW_W;
    uint32_t rowD = row + PREVIEW_W;
    for (uint16_t x = 1; x < PREVIEW_W - 1; x++) {
      uint16_t c = srcCopy[row + x];
      uint16_t u = srcCopy[rowU + x];
      uint16_t d = srcCopy[rowD + x];
      uint16_t l = srcCopy[row + x - 1];
      uint16_t r = srcCopy[row + x + 1];

      int cr = (int)((c >> 11) & 0x1F);
      int cg = (int)((c >> 5)  & 0x3F);
      int cb = (int)(c & 0x1F);

      int ar = (int)(((u >> 11) & 0x1F) + ((d >> 11) & 0x1F) + ((l >> 11) & 0x1F) + ((r >> 11) & 0x1F)) >> 2;
      int ag = (int)(((u >> 5)  & 0x3F) + ((d >> 5)  & 0x3F) + ((l >> 5)  & 0x3F) + ((r >> 5)  & 0x3F)) >> 2;
      int ab = (int)((u & 0x1F) + (d & 0x1F) + (l & 0x1F) + (r & 0x1F)) >> 2;

      // Boost local edge detail by ~50% ((c - avg) >> 1) with clean saturation clamping
      int nr = cr + ((cr - ar) >> 1);
      int ng = cg + ((cg - ag) >> 1);
      int nb = cb + ((cb - ab) >> 1);

      if (nr < 0) nr = 0; else if (nr > 31) nr = 31;
      if (ng < 0) ng = 0; else if (ng > 63) ng = 63;
      if (nb < 0) nb = 0; else if (nb > 31) nb = 31;

      dst[row + x] = (uint16_t)((nr << 11) | (ng << 5) | nb);
    }
  }
  free(srcCopy);
}

/**
 * Decodes ANY high-res JPEG (240x240 up to 1600x1200 UXGA) into FULL NATIVE 240x240
 * g_gallery.previewBuf at maximum sharpness:
 *   - Uses JPG_SCALE_NONE (1:1) for <=640px photos
 *   - Uses JPG_SCALE_2X (400x300 .. 800x600) for SVGA/XGA/SXGA/UXGA when PSRAM is available
 *   - Never degrades to DC-only JPG_SCALE_8X unless memory is completely exhausted
 */
inline bool decodeJpegToPreviewBuf(const uint8_t *jpgBuf, size_t jpgLen) {
  if (!jpgBuf || jpgLen < 16 || !ensurePreviewBuffer()) return false;

  uint16_t jpgW = 240;
  uint16_t jpgH = 240;
  if (parseJpegDimensions(jpgBuf, jpgLen, jpgW, jpgH)) {
    g_gallery.photoOrigW = jpgW;
    g_gallery.photoOrigH = jpgH;
  }

  bool hasPsram = psramFound();

  // Select highest-clarity decode scale that keeps short side >= 240px for 2x2 supersampling!
  uint16_t div = 1;
  if (hasPsram) {
    if (jpgW > 640 || jpgH > 640) {
      div = 2; // 1600x1200->800x600, 1280x1024->640x512, 1024x768->512x384, 800x600->400x300
    } else {
      div = 1; // 640x480, 320x240, 240x240 decoded at full 1:1 native clarity!
    }
  } else {
    if (jpgW >= 960 || jpgH >= 960) div = 4;
    else if (jpgW > 320 || jpgH > 320) div = 2;
    else div = 1;
  }

  uint16_t decW = (jpgW + div - 1) / div;
  uint16_t decH = (jpgH + div - 1) / div;
  if (decW == 0 || decH == 0) return false;

  size_t decBytes = (size_t)decW * (size_t)decH * sizeof(uint16_t) + 8192;
  uint16_t *tmpBuf = (uint16_t *)(hasPsram ? ps_malloc(decBytes) : malloc(decBytes));

  // Graceful step-down if memory is tight (try 4x before ever touching 8x)
  if (!tmpBuf && div < 4) {
    div = 4;
    decW = (jpgW + 3) / 4;
    decH = (jpgH + 3) / 4;
    decBytes = (size_t)decW * (size_t)decH * sizeof(uint16_t) + 4096;
    tmpBuf = (uint16_t *)(hasPsram ? ps_malloc(decBytes) : malloc(decBytes));
  }
  if (!tmpBuf) {
    div = 8;
    decW = (jpgW + 7) / 8;
    decH = (jpgH + 7) / 8;
    decBytes = (size_t)decW * (size_t)decH * sizeof(uint16_t) + 2048;
    tmpBuf = (uint16_t *)malloc(decBytes);
    if (!tmpBuf) return false;
  }

  memset(tmpBuf, 0, decBytes);
  bool ok = false;
  if (div == 1) {
    ok = jpg2rgb565(jpgBuf, jpgLen, (uint8_t *)tmpBuf, JPG_SCALE_NONE);
  } else if (div == 2) {
    ok = jpg2rgb565(jpgBuf, jpgLen, (uint8_t *)tmpBuf, JPG_SCALE_2X);
  } else if (div == 4) {
    ok = jpg2rgb565(jpgBuf, jpgLen, (uint8_t *)tmpBuf, JPG_SCALE_4X);
  } else {
    ok = jpg2rgb565(jpgBuf, jpgLen, (uint8_t *)tmpBuf, JPG_SCALE_8X);
  }

  if (ok) {
    // CRITICAL FIX FOR ARDUINO-ESP32 3.x (ESP-IDF 5.x):
    // esp32-camera's jpg2rgb565() uses esp_jpeg_decode() with flags.swap_color_bytes = 0,
    // which outputs NATIVE LITTLE-ENDIAN RGB565! Byte-swapping it turns photos into dark
    // negative-film colors. Only legacy Arduino-ESP32 2.x (IDF 4.x) needed byte-swapping.
#if defined(ESP_IDF_VERSION_MAJOR) && (ESP_IDF_VERSION_MAJOR >= 5)
    const bool kJpg2Rgb565NeedsSwap = false;
#else
    const bool kJpg2Rgb565NeedsSwap = true;
#endif
    uint16_t exactW = jpgW / div;
    uint16_t exactH = jpgH / div;
    if (exactW == 0) exactW = decW;
    if (exactH == 0) exactH = decH;
    buildRotatedPreviewFromRgb565(tmpBuf, exactW, exactH, kJpg2Rgb565NeedsSwap, 1);
    sharpenPreview240();
  }
  free(tmpBuf);
  return ok;
}

inline uint32_t extractPhotoSortNumber(const char *filename) {
  if (!filename) return 0;
  uint32_t num = 0;
  bool foundDigit = false;
  for (const char *p = filename; *p != '\0'; p++) {
    if (*p >= '0' && *p <= '9') {
      num = (num * 10u) + (uint32_t)(*p - '0');
      foundDigit = true;
    } else if (foundDigit) {
      break;
    }
  }
  return num;
}

inline bool isPhotoNewer(const SDPhotoEntry &a, const SDPhotoEntry &b) {
  uint32_t na = extractPhotoSortNumber(a.filename);
  uint32_t nb = extractPhotoSortNumber(b.filename);
  if (na != nb) return na > nb;
  return strcmp(a.filename, b.filename) > 0;
}

inline void scanSDGalleryFolder() {
  if (!g_gallery.mounted) return;
  g_gallery.fileCount = 0;
  g_gallery.loadedIndex = -1;
  g_gallery.selectedIndex = 0;

  File dir = SD_MMC.open("/DCIM");
  if (!dir || !dir.isDirectory()) {
    SD_MMC.mkdir("/DCIM");
    return;
  }

  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      const char *rawName = entry.name();
      const char *baseName = strrchr(rawName, '/');
      baseName = baseName ? (baseName + 1) : rawName;

      String nameStr = String(baseName);
      if ((nameStr.endsWith(".JPG") || nameStr.endsWith(".jpg")) && !nameStr.startsWith(".")) {
        SDPhotoEntry cand;
        strncpy(cand.filename, baseName, sizeof(cand.filename) - 1);
        cand.filename[sizeof(cand.filename) - 1] = '\0';
        snprintf(cand.fullPath, sizeof(cand.fullPath), "/DCIM/%s", cand.filename);
        cand.sizeBytes = (uint32_t)entry.size();

        // Insert in NEWEST-FIRST order (keeps the 128 newest photos even if >128 exist on SD!)
        if (g_gallery.fileCount < MAX_GALLERY_FILES) {
          uint16_t pos = g_gallery.fileCount++;
          while (pos > 0 && isPhotoNewer(cand, g_gallery.files[pos - 1])) {
            g_gallery.files[pos] = g_gallery.files[pos - 1];
            pos--;
          }
          g_gallery.files[pos] = cand;
        } else if (isPhotoNewer(cand, g_gallery.files[MAX_GALLERY_FILES - 1])) {
          uint16_t pos = MAX_GALLERY_FILES - 1;
          while (pos > 0 && isPhotoNewer(cand, g_gallery.files[pos - 1])) {
            g_gallery.files[pos] = g_gallery.files[pos - 1];
            pos--;
          }
          g_gallery.files[pos] = cand;
        }
      }
    }
    entry.close();
    entry = dir.openNextFile();
  }
  if (entry) entry.close();
  dir.close();
  Serial.printf("[SD] Gallery scanned: %u photos (newest: %s)\n",
                (unsigned)g_gallery.fileCount,
                g_gallery.fileCount > 0 ? g_gallery.files[0].filename : "none");
}

/**
 * Loads and decodes the selected SD card photo into FULL NATIVE 240x240 g_gallery.previewBuf.
 * Automatically ignores legacy low-res 120x120 (.RGB 28.8KB) sidecars and upgrades them
 * by decoding the original high-res .JPG cleanly!
 */
inline bool loadSDPhotoPreview(uint16_t index) {
  if (index >= g_gallery.fileCount) return false;
  if (g_gallery.loadedIndex == (int16_t)index && g_gallery.previewBuf != NULL) {
    return true;
  }
  if (!g_gallery.mounted || !ensurePreviewBuffer()) {
    return false;
  }

  const char *path = g_gallery.files[index].fullPath;
  g_gallery.photoOrigW = 0;
  g_gallery.photoOrigH = 0;

  // 1. Check if a verified true-color 240x240 HD sidecar (.IMG_XXXX.JPG.V24) exists on SD
  // (Uses .V24 extension so any legacy/byte-swapped .RGB sidecars are automatically ignored!)
  char sidecarPath[56];
  snprintf(sidecarPath, sizeof(sidecarPath), "/DCIM/.%s.V24", g_gallery.files[index].filename);
  if (SD_MMC.exists(sidecarPath)) {
    File sf = SD_MMC.open(sidecarPath, FILE_READ);
    if (sf && sf.size() == PREVIEW_BYTES) {
      size_t r = sf.read((uint8_t *)g_gallery.previewBuf, PREVIEW_BYTES);
      sf.close();
      if (r == PREVIEW_BYTES) {
        g_gallery.decodedW = PREVIEW_W;
        g_gallery.decodedH = PREVIEW_H;
        g_gallery.loadedIndex = (int16_t)index;
        // Peek JPEG header for original resolution readout in EXIF HUD
        File hf = SD_MMC.open(path, FILE_READ);
        if (hf) {
          uint8_t hdr[512];
          size_t hr = hf.read(hdr, sizeof(hdr));
          hf.close();
          uint16_t ow = 0, oh = 0;
          if (parseJpegDimensions(hdr, hr, ow, oh)) {
            g_gallery.photoOrigW = ow;
            g_gallery.photoOrigH = oh;
          }
        }
        return true;
      }
    }
    if (sf) sf.close();
  }

  // 2. Decode the full-resolution .JPG file from /DCIM at high clarity (2x/1x scale -> 240x240)
  File f = SD_MMC.open(path, FILE_READ);
  if (!f) {
    Serial.printf("[SD] Failed to open %s\n", path);
    return false;
  }

  size_t fileSize = f.size();
  if (fileSize == 0 || fileSize > 1024 * 1024) {
    f.close();
    return false;
  }

  uint8_t *jpgBuf = (uint8_t *)(psramFound() ? ps_malloc(fileSize) : malloc(fileSize));
  if (!jpgBuf) {
    f.close();
    return false;
  }

  size_t bytesRead = f.read(jpgBuf, fileSize);
  f.close();
  if (bytesRead != fileSize) {
    free(jpgBuf);
    return false;
  }

  bool ok = decodeJpegToPreviewBuf(jpgBuf, fileSize);
  free(jpgBuf);

  if (ok) {
    g_gallery.loadedIndex = (int16_t)index;
    // Cache the crisp 240x240 HD sidecar on SD so subsequent browsing is instant!
    writeBufferToSDVerified(sidecarPath, (const uint8_t *)g_gallery.previewBuf, PREVIEW_BYTES);
    Serial.printf("[SD] Decoded HD 240x240 preview for %s (%ux%u, %u bytes)\n",
                  path, (unsigned)g_gallery.photoOrigW, (unsigned)g_gallery.photoOrigH, (unsigned)fileSize);
    return true;
  }
  return false;
}

inline bool initSDCardGallery() {
  // Enable internal pull-ups on CMD (38) and D0 (40) for reliable 1-bit SD_MMC signaling
  pinMode(SD_MMC_CMD_PIN, INPUT_PULLUP);
  pinMode(SD_MMC_D0_PIN, INPUT_PULLUP);
  SD_MMC.setPins(SD_MMC_CLK_PIN, SD_MMC_CMD_PIN, SD_MMC_D0_PIN);

  // Try standard 20MHz clock first, then safe fallback speed if card has weak pull-ups
  bool mounted = SD_MMC.begin("/sdcard", true /* 1-bit */, false /* no format */, SDMMC_FREQ_DEFAULT, 10);
  if (!mounted) {
    SD_MMC.end();
    delay(20);
    mounted = SD_MMC.begin("/sdcard", true /* 1-bit */, false /* no format */, SDMMC_FREQ_PROBING, 10);
  }
  if (!mounted) {
    Serial.println("[SD] SD_MMC mount failed (insert FAT32 MicroSD or check GPIO 38/39/40)");
    g_gallery.mounted = false;
    return false;
  }

  g_gallery.mounted = true;
  if (!SD_MMC.exists("/DCIM")) {
    SD_MMC.mkdir("/DCIM");
  }
  scanSDGalleryFolder();
  Serial.printf("[SD] Mounted /sdcard/DCIM with %u captured images\n", g_gallery.fileCount);
  return true;
}

/**
 * High-Resolution OV2640 Capture & Verified MicroSD Storage:
 *   1. Auto-mounts SD card if needed & picks a strictly newer IMG_XXXX.JPG filename.
 *   2. Grabs a live 2x2-supersampled VGA RGB565 frame as instant fallback preview.
 *   3. Switches OV2640 to Native Hardware JPEG (SVGA/XGA/SXGA 1.3MP/UXGA 2MP @ Q=6)
 *      with 6 AE/AWB warm-up frames and SOI/EOI validation.
 *   4. Decodes the ACTUAL saved high-res JPEG at JPG_SCALE_2X -> 2x2 supersampled
 *      FULL NATIVE 240x240 preview buffer and caches the 240x240 .RGB sidecar.
 *   5. Cleanly restores the high-res VGA live viewfinder.
 */
inline bool captureHandyCamFrameToSD() {
  // 1. Ensure MicroSD card is mounted (retry automatically if inserted after boot)
  if (!g_gallery.mounted) {
    initSDCardGallery();
  }
  if (!g_gallery.mounted) {
    setGalleryStatus(false, "ERR: NO SD CARD");
    Serial.println("[SD] Capture aborted: MicroSD card not mounted");
    return false;
  }

  // 2. Find a guaranteed unique filename strictly HIGHER than all existing IMG_XXXX.JPG files
  uint32_t maxNum = g_gallery.fileCount;
  for (uint16_t i = 0; i < g_gallery.fileCount; i++) {
    uint32_t n = extractPhotoSortNumber(g_gallery.files[i].filename);
    if (n > maxNum) maxNum = n;
  }
  uint16_t nextId = (uint16_t)(maxNum + 1);
  if (nextId == 0) nextId = 1;
  char baseName[24];
  char path[48];
  do {
    snprintf(baseName, sizeof(baseName), "IMG_%04u.JPG", (unsigned)nextId);
    snprintf(path, sizeof(path), "/DCIM/%s", baseName);
    if (!SD_MMC.exists(path)) break;
    nextId++;
  } while (nextId < 9999);

  if (!g_camState.initialized) {
    setGalleryStatus(false, "ERR: NO CAMERA");
    return false;
  }

  bool savedJpg = false;
  bool frameCaptured = false;
  uint32_t savedBytes = 0;
  uint16_t capW = g_camState.liveW ? g_camState.liveW : 640;
  uint16_t capH = g_camState.liveH ? g_camState.liveH : 480;
  bool hasPsram = psramFound();

  // 3A. Grab a crisp frame from the live VGA RGB565 viewfinder as backup / zoomed preview
  {
    camera_fb_t *vf = esp_camera_fb_get();
    if (vf && vf->format == PIXFORMAT_RGB565 && vf->buf) {
      capW = vf->width;
      capH = vf->height;
      buildRotatedPreviewFromRgb565(
        (const uint16_t *)vf->buf, capW, capH, true /* BE->LE */, g_camState.zoomLevel
      );
      frameCaptured = true;
    }
    if (vf) esp_camera_fb_return(vf);
  }

  // 3B. Dedicated OV2640 Native Hardware JPEG Capture (SVGA / XGA / SXGA 1.3MP / UXGA 2MP)
  if (hasPsram) {
    framesize_t targetFs = getSelectedOv2640Framesize();
    int targetQual = getSelectedOv2640JpegQuality();
    // Use 16MHz XCLK for 2MP UXGA so DVP bandwidth never drops bytes; 20MHz for SVGA/XGA/SXGA
    int targetXclk = (targetFs == FRAMESIZE_UXGA) ? 16000000 : 20000000;

    // Attempt user-selected high resolution first; if UXGA/SXGA fails, auto-fallback to SVGA
    for (int attempt = 0; attempt < 2 && !savedJpg; attempt++) {
      framesize_t fs = (attempt == 0) ? targetFs : FRAMESIZE_SVGA;
      int qual = (attempt == 0) ? targetQual : 10;
      int xclk = (attempt == 0) ? targetXclk : 20000000;
      if (attempt == 1 && targetFs == FRAMESIZE_SVGA) break;

      esp_camera_deinit();
      g_camState.initialized = false;

      camera_config_t hiCfg;
      populateBaseCameraConfig(hiCfg);
      hiCfg.pixel_format = PIXFORMAT_JPEG;
      hiCfg.frame_size   = fs;
      hiCfg.jpeg_quality = qual;
      hiCfg.fb_location  = CAMERA_FB_IN_PSRAM;
      hiCfg.fb_count     = 2;
      hiCfg.grab_mode    = CAMERA_GRAB_LATEST;
      hiCfg.xclk_freq_hz = xclk;

      if (esp_camera_init(&hiCfg) == ESP_OK) {
        sensor_t *s = esp_camera_sensor_get();
        applyCameraSensorQuality(s);

        // Warm up 10 frames so OV2640 full-sensor AEC & AWB fully brighten & settle
        for (int w = 0; w < 10; w++) {
          delay(65);
          camera_fb_t *warm = esp_camera_fb_get();
          if (warm) esp_camera_fb_return(warm);
        }

        camera_fb_t *fb = esp_camera_fb_get();
        if (fb && fb->format == PIXFORMAT_JPEG && fb->buf && fb->len > 1024 &&
            fb->buf[0] == 0xFF && fb->buf[1] == 0xD8 &&
            fb->buf[fb->len - 2] == 0xFF && fb->buf[fb->len - 1] == 0xD9) {
          capW = fb->width ? fb->width : 1280;
          capH = fb->height ? fb->height : 1024;
          savedJpg = writeBufferToSDVerified(path, fb->buf, fb->len);
          if (savedJpg) {
            savedBytes = (uint32_t)fb->len;
            g_gallery.photoOrigW = capW;
            g_gallery.photoOrigH = capH;
            // Decode the ACTUAL saved high-res JPEG at 2x scale -> 2x2 supersampled 240x240!
            // (If user zoomed in, keep the zoomed VGA preview so framing matches what they shot.)
            if (g_camState.zoomLevel == 1) {
              if (decodeJpegToPreviewBuf(fb->buf, fb->len)) {
                frameCaptured = true;
              }
            }
          }
        }
        if (fb) esp_camera_fb_return(fb);
      }
    }

    // Cleanly restore high-res VGA RGB565 live viewfinder
    esp_camera_deinit();
    g_camState.initialized = false;
    initOV2640Camera();
  }

  // 3C. Final safe fallback (if PSRAM disabled): encode live viewfinder RGB565 frame
  if (!savedJpg && g_camState.initialized) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb && fb->format == PIXFORMAT_RGB565 && fb->buf) {
      capW = fb->width;
      capH = fb->height;
      if (!frameCaptured) {
        buildRotatedPreviewFromRgb565((const uint16_t *)fb->buf, capW, capH, true, g_camState.zoomLevel);
        frameCaptured = true;
      }
      uint8_t *jpgBuf = NULL;
      size_t jpgLen = 0;
      bool encoded = frame2jpg(fb, 90, &jpgBuf, &jpgLen);
      if (encoded && jpgBuf && jpgLen > 128) {
        savedJpg = writeBufferToSDVerified(path, jpgBuf, jpgLen);
        if (savedJpg) savedBytes = (uint32_t)jpgLen;
      }
      if (jpgBuf) free(jpgBuf);
    }
    if (fb) esp_camera_fb_return(fb);
  }

  if (!savedJpg) {
    setGalleryStatus(false, "ERR: SD WRITE FAIL");
    Serial.printf("[SD] Failed to store %s\n", path);
    return false;
  }

  // 4. Write verified true-color 240x240 RGB565 fast gallery sidecar (.IMG_XXXX.JPG.V24)
  if (frameCaptured && g_gallery.previewBuf != NULL) {
    char sidecarPath[56];
    snprintf(sidecarPath, sizeof(sidecarPath), "/DCIM/.%s.V24", baseName);
    writeBufferToSDVerified(sidecarPath, (const uint8_t *)g_gallery.previewBuf, PREVIEW_BYTES);
  }

  // 5. Insert newly saved photo at INDEX 0 (newest first!) so Gallery immediately shows it
  uint16_t shiftLimit = (g_gallery.fileCount < MAX_GALLERY_FILES)
                          ? g_gallery.fileCount
                          : (uint16_t)(MAX_GALLERY_FILES - 1);
  for (int i = (int)shiftLimit; i > 0; i--) {
    g_gallery.files[i] = g_gallery.files[i - 1];
  }
  if (g_gallery.fileCount < MAX_GALLERY_FILES) {
    g_gallery.fileCount++;
  }
  SDPhotoEntry &slot = g_gallery.files[0];
  strncpy(slot.filename, baseName, sizeof(slot.filename) - 1);
  slot.filename[sizeof(slot.filename) - 1] = '\0';
  strncpy(slot.fullPath, path, sizeof(slot.fullPath) - 1);
  slot.fullPath[sizeof(slot.fullPath) - 1] = '\0';
  slot.sizeBytes = savedBytes;
  g_gallery.selectedIndex = 0;
  g_gallery.loadedIndex = frameCaptured ? 0 : -1;

  char toast[36];
  snprintf(toast, sizeof(toast), "OV2640 %ux%u %uKB",
           (unsigned)capW, (unsigned)capH, (unsigned)((savedBytes + 512) / 1024));
  setGalleryStatus(true, toast);
  Serial.printf("[SD] OV2640 Verified Save %s (%ux%u, %u bytes)\n",
                path, (unsigned)capW, (unsigned)capH, (unsigned)savedBytes);
  return true;
}

#endif // SD_GALLERY_H
