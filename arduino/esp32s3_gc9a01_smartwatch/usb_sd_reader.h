/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/usb_sd_reader.h
 * PROJECT: ChronoS3 — Native ESP32-S3 USB-OTG Mass Storage SD Card Reader
 * ============================================================================
 * Turns the ESP32-S3-CAM's dedicated Native USB-OTG port (GPIO 19 D-, GPIO 20 D+)
 * into a plug-and-play USB Flash Drive / MicroSD Card Reader ("CHRONOS3") so you
 * can transfer captured /DCIM photos and load .MP3 songs directly over USB!
 *
 * ARDUINO IDE SETTING REQUIRED FOR USB-OTG MASS STORAGE:
 *   Tools -> USB Mode: "USB-OTG (TinyUSB)"
 *   (Plug your USB-C cable into the board's OTG/USB port, not the UART/COM port.)
 *
 * Safety:
 *   - While USB SD Reader screen is active, the watch pauses local SD access so
 *     Windows/macOS/Linux has exclusive sector access (zero FAT32 corruption!).
 *   - Exiting USB SD Reader cleanly sets mediaPresent(false) and re-scans /DCIM.
 */

#ifndef USB_SD_READER_H
#define USB_SD_READER_H

#include <Arduino.h>
#include "SD_MMC.h"
#include "sd_gallery.h"

#if defined(SOC_USB_OTG_SUPPORTED) && SOC_USB_OTG_SUPPORTED && defined(ARDUINO_USB_MODE) && (ARDUINO_USB_MODE == 0)
  #define CHRONOS3_USB_OTG_MSC_AVAILABLE 1
  #include "USB.h"
  #include "USBMSC.h"
#else
  #define CHRONOS3_USB_OTG_MSC_AVAILABLE 0
#endif

struct UsbSdReaderState {
  bool     active;
  bool     usbSupported;
  bool     usbInitialized;
  bool     hostMounted;
  bool     hostEjected;
  uint32_t sectorSize;
  uint32_t numSectors;
  uint32_t cardSizeMB;
  volatile uint32_t bytesRead;
  volatile uint32_t bytesWritten;
  volatile uint32_t lastActivityMs;
  char     statusMsg[36];
};

static UsbSdReaderState g_usbReader = {
  false,
  (CHRONOS3_USB_OTG_MSC_AVAILABLE == 1),
  false,
  false,
  false,
  512,
  0,
  0,
  0,
  0,
  0,
  "IDLE"
};

#if CHRONOS3_USB_OTG_MSC_AVAILABLE

static USBMSC g_usbMsc;

static int32_t usbMscOnRead(uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize) {
  if (!g_usbReader.active || !buffer || bufsize == 0) {
    return -1;
  }
  uint32_t secSize = g_usbReader.sectorSize;
  if (secSize == 0) secSize = SD_MMC.sectorSize();
  if (secSize == 0) return -1;

  uint8_t *out = (uint8_t *)buffer;

  // Fast aligned path (standard 512B / 4KB TinyUSB transfers)
  if (offset == 0 && (bufsize % secSize) == 0) {
    uint32_t count = bufsize / secSize;
    for (uint32_t i = 0; i < count; i++) {
      if (!SD_MMC.readRAW(out + (i * secSize), lba + i)) {
        return -1;
      }
    }
  } else {
    // Unaligned / partial-sector safe fallback
    uint8_t tmp[512];
    if (secSize > sizeof(tmp)) return -1;
    uint32_t remaining = bufsize;
    uint32_t curLba    = lba + (offset / secSize);
    uint32_t curOff    = offset % secSize;
    uint32_t dstPos    = 0;
    while (remaining > 0) {
      if (!SD_MMC.readRAW(tmp, curLba)) return -1;
      uint32_t chunk = secSize - curOff;
      if (chunk > remaining) chunk = remaining;
      memcpy(out + dstPos, tmp + curOff, chunk);
      dstPos    += chunk;
      remaining -= chunk;
      curOff     = 0;
      curLba++;
    }
  }

  g_usbReader.hostMounted    = true;
  g_usbReader.hostEjected    = false;
  g_usbReader.bytesRead     += bufsize;
  g_usbReader.lastActivityMs = millis();
  return (int32_t)bufsize;
}

static int32_t usbMscOnWrite(uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize) {
  if (!g_usbReader.active || !buffer || bufsize == 0) {
    return -1;
  }
  uint32_t secSize = g_usbReader.sectorSize;
  if (secSize == 0) secSize = SD_MMC.sectorSize();
  if (secSize == 0 || secSize > 512) return -1;

  uint8_t blkBuf[512];

  if (offset == 0 && (bufsize % secSize) == 0) {
    uint32_t count = bufsize / secSize;
    for (uint32_t i = 0; i < count; i++) {
      memcpy(blkBuf, buffer + (i * secSize), secSize);
      if (!SD_MMC.writeRAW(blkBuf, lba + i)) {
        return -1;
      }
    }
  } else {
    // Partial-sector read-modify-write fallback
    uint32_t remaining = bufsize;
    uint32_t curLba    = lba + (offset / secSize);
    uint32_t curOff    = offset % secSize;
    uint32_t srcPos    = 0;
    while (remaining > 0) {
      if (!SD_MMC.readRAW(blkBuf, curLba)) return -1;
      uint32_t chunk = secSize - curOff;
      if (chunk > remaining) chunk = remaining;
      memcpy(blkBuf + curOff, buffer + srcPos, chunk);
      if (!SD_MMC.writeRAW(blkBuf, curLba)) return -1;
      srcPos    += chunk;
      remaining -= chunk;
      curOff     = 0;
      curLba++;
    }
  }

  g_usbReader.hostMounted    = true;
  g_usbReader.hostEjected    = false;
  g_usbReader.bytesWritten  += bufsize;
  g_usbReader.lastActivityMs = millis();
  return (int32_t)bufsize;
}

static bool usbMscOnStartStop(uint8_t power_condition, bool start, bool load_eject) {
  (void)power_condition;
  Serial.printf("[USB-MSC] StartStop: start=%d load_eject=%d\n", (int)start, (int)load_eject);
  if (load_eject && !start) {
    g_usbReader.hostMounted = false;
    g_usbReader.hostEjected = true;
    strncpy(g_usbReader.statusMsg, "SAFELY EJECTED BY PC", sizeof(g_usbReader.statusMsg));
  } else if (start) {
    g_usbReader.hostMounted = true;
    g_usbReader.hostEjected = false;
    strncpy(g_usbReader.statusMsg, "PC MOUNTED DRIVE!", sizeof(g_usbReader.statusMsg));
  }
  return true;
}

#endif // CHRONOS3_USB_OTG_MSC_AVAILABLE

inline bool enterUsbSdReaderMode() {
  g_usbReader.bytesRead    = 0;
  g_usbReader.bytesWritten = 0;
  g_usbReader.hostMounted  = false;
  g_usbReader.hostEjected  = false;

  if (!g_gallery.mounted) {
    initSDCardGallery();
  }

  if (!g_gallery.mounted || SD_MMC.cardType() == CARD_NONE) {
    g_usbReader.active = false;
    strncpy(g_usbReader.statusMsg, "NO MICROSD INSERTED!", sizeof(g_usbReader.statusMsg));
    Serial.println("[USB-MSC] Cannot start: MicroSD card not mounted");
    return false;
  }

  g_usbReader.sectorSize = (uint32_t)SD_MMC.sectorSize();
  g_usbReader.numSectors = (uint32_t)SD_MMC.numSectors();
  g_usbReader.cardSizeMB = (uint32_t)(SD_MMC.cardSize() / (1024ULL * 1024ULL));

  if (g_usbReader.sectorSize == 0 || g_usbReader.numSectors == 0) {
    g_usbReader.active = false;
    strncpy(g_usbReader.statusMsg, "SD SECTOR READ ERROR", sizeof(g_usbReader.statusMsg));
    return false;
  }

#if CHRONOS3_USB_OTG_MSC_AVAILABLE
  g_usbReader.active = true;

  if (!g_usbReader.usbInitialized) {
    g_usbMsc.vendorID("CHRONO");
    g_usbMsc.productID("S3_SD_READER");
    g_usbMsc.productRevision("1.0");
    g_usbMsc.onRead(usbMscOnRead);
    g_usbMsc.onWrite(usbMscOnWrite);
    g_usbMsc.onStartStop(usbMscOnStartStop);
    g_usbMsc.mediaPresent(true);
    g_usbMsc.begin(g_usbReader.numSectors, g_usbReader.sectorSize);
    USB.begin();
    g_usbReader.usbInitialized = true;
    Serial.printf("[USB-MSC] TinyUSB Mass Storage started: %lu sectors x %luB (%lu MB)\n",
                  (unsigned long)g_usbReader.numSectors,
                  (unsigned long)g_usbReader.sectorSize,
                  (unsigned long)g_usbReader.cardSizeMB);
  } else {
    // Re-present SD media to host PC on subsequent entries
    g_usbMsc.mediaPresent(true);
    Serial.println("[USB-MSC] Re-mounted SD media on USB-OTG port");
  }

  strncpy(g_usbReader.statusMsg, "PLUG CABLE TO OTG PORT", sizeof(g_usbReader.statusMsg));
  return true;
#else
  g_usbReader.active = false;
  strncpy(g_usbReader.statusMsg, "SET USB MODE: TINYUSB", sizeof(g_usbReader.statusMsg));
  Serial.println("[USB-MSC] Disabled: In Arduino IDE set Tools -> USB Mode -> USB-OTG (TinyUSB)");
  return false;
#endif
}

inline void exitUsbSdReaderMode() {
#if CHRONOS3_USB_OTG_MSC_AVAILABLE
  if (g_usbReader.usbInitialized) {
    g_usbMsc.mediaPresent(false);
  }
#endif
  g_usbReader.active      = false;
  g_usbReader.hostMounted = false;
  strncpy(g_usbReader.statusMsg, "EJECTED - RESCANNING", sizeof(g_usbReader.statusMsg));

  // Cleanly re-mount SD_MMC FatFS so any files added/deleted via PC immediately refresh!
  SD_MMC.end();
  delay(40);
  g_gallery.mounted     = false;
  g_gallery.loadedIndex = -1;
  initSDCardGallery();
  Serial.println("[USB-MSC] Exited USB Reader mode and refreshed /DCIM gallery");
}

#endif // USB_SD_READER_H
