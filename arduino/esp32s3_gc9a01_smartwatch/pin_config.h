/**
 * ============================================================================
 * FILE: /arduino/esp32s3_gc9a01_smartwatch/pin_config.h
 * PROJECT: ChronoS3 — ESP32-S3-CAM + ST7789 (240x240 Square Display) Smart Watch
 * ============================================================================
 * Target MCU: ESP32-S3-WROOM-1 / Seeed Studio XIAO ESP32S3 Sense (8MB OPI PSRAM)
 * Display:    ST7789 1.3" / 1.54" 240x240 Square IPS RGB565 SPI TFT (SPI2_HOST, Mode 3, 20MHz)
 * Camera:     OV2640 / M2145 DVP 8-Bit Parallel Camera (240x240 Viewfinder)
 * Storage:    MicroSD Card via SD_MMC 1-Bit High-Speed Bus (/sdcard/DCIM)
 * Input:      2x2 Button Matrix Keypad (Row 1=GPIO 2, Row 2=GPIO 14, Col 1=GPIO 41, Col 2=GPIO 42)
 */

#ifndef PIN_CONFIG_H
#define PIN_CONFIG_H

// ----------------------------------------------------------------------------
// 1. ST7789 240x240 SQUARE SPI DISPLAY PINS & PARAMETERS
// ----------------------------------------------------------------------------
// Parameter       Setting
// Driver          ST7789
// Resolution      240 x 240
// SPI Host        SPI2_HOST (FSPI)
// SPI Mode        3
// SPI Frequency   20 MHz (20000000)
// SCK             GPIO 47
// MOSI            GPIO 21
// DC              GPIO 1
// RST             GPIO 48
// CS              -1 (Tied to GND / 3-wire SPI)
// MISO            -1 (3-wire SPI Enabled)
// DMA             SPI_DMA_CH_AUTO
// Invert          true
// RGB Order       false (RGB)
// Rotation        3
#define TFT_DRIVER_ST7789  1
#define TFT_WIDTH          240
#define TFT_HEIGHT         240
#define TFT_RADIUS         120
#define TFT_CENTER_X       120
#define TFT_CENTER_Y       120

#define TFT_SPI_HOST       SPI2_HOST
#define TFT_SPI_MODE       3
#define TFT_SPI_FREQ_HZ    20000000UL  // 20 MHz
#define TFT_SPI_3WIRE      1
#define TFT_SPI_DMA        SPI_DMA_CH_AUTO
#define TFT_INVERT         true   // Standard ST7789 IPS panels require invert ON (INVON 0x21). Change to false if colors are inverted.
#define TFT_RGB_ORDER      false       // false = RGB order (ST7789 default)

// TFT_ROTATION valid values (0..3):
//   0 =   0 deg (Portrait,  FPC cable at bottom)  -> uses (col_offset1=0,  row_offset1=0)
//   1 =  90 deg (Landscape, FPC cable at right)   -> uses (row_offset1=0,  col_offset2=0)
//   2 = 180 deg (Portrait,  FPC cable at top)     -> uses (col_offset2=0,  row_offset2=80)
//   3 = 270 deg (Landscape, FPC cable at left)    -> uses (row_offset2=80, col_offset1=0)
#define TFT_ROTATION       3

// Camera orientation automatically follows TFT_ROTATION (0=0°, 1=90° CW, 2=180°, 3=270° CW).
// Set CAM_HMIRROR = 0 to fix flipped/mirrored camera feed (set 1 only for selfie mirror).
#define CAM_ROTATION       TFT_ROTATION
#define CAM_HMIRROR        0   // 0 = normal (un-flipped), 1 = horizontal mirror
#define CAM_VFLIP          0   // 0 = normal upright,      1 = vertical flip

// CRITICAL FOR 240x240 ST7789 PANELS:
// ST7789 controller IC GRAM is 240x320, leaving 80 hidden rows (320 - 240 = 80).
// Setting TFT_ROW_OFFSET2 = 80 prevents the 80-pixel LEFT shift at Rotation 3
// and the 80-pixel UP shift at Rotation 2!
#define TFT_COL_OFFSET1    0
#define TFT_ROW_OFFSET1    0
#define TFT_COL_OFFSET2    0
#define TFT_ROW_OFFSET2    80

#define TFT_SCLK_PIN       47   // SPI Clock (SCK) -> GPIO 47
#define TFT_MOSI_PIN       21   // SPI Data Out (MOSI / SDA) -> GPIO 21
#define TFT_MISO_PIN       -1   // MISO unused (3-wire SPI) -> -1
#define TFT_CS_PIN         -1   // Chip Select (CS) -> -1
#define TFT_DC_PIN          1   // Data/Command (DC) -> GPIO 1
#define TFT_RST_PIN        48   // Hardware Reset (RST) -> GPIO 48
#define TFT_BL_PIN         -1   // Backlight tied to 3V3 -> -1

// ----------------------------------------------------------------------------
// 2. 2x2 BUTTON MATRIX KEYPAD PINS (UP, DOWN, OK/SELECT, MENU/BACK)
// ----------------------------------------------------------------------------
// Function    GPIO
// Row 1       GPIO 2
// Row 2       GPIO 14
// Column 1    GPIO 41
// Column 2    GPIO 42
//
// Matrix Key Layout:
//   [Row 1 (GPIO 2),  Col 1 (GPIO 41)] -> KEY_UP     (Scroll Up / Previous / CCW)
//   [Row 1 (GPIO 2),  Col 2 (GPIO 42)] -> KEY_DOWN   (Scroll Down / Next / CW)
//   [Row 2 (GPIO 14), Col 1 (GPIO 41)] -> KEY_OK     (OK / Select / Single-Click)
//   [Row 2 (GPIO 14), Col 2 (GPIO 42)] -> KEY_MENU   (Menu / Back / Double-Click; Hold=Home)
#define MATRIX_ROW1_PIN     2   // Row 1 Drive/Scan -> GPIO 2
#define MATRIX_ROW2_PIN    14   // Row 2 Drive/Scan -> GPIO 14
#define MATRIX_COL1_PIN    41   // Column 1 Sense (INPUT_PULLUP) -> GPIO 41
#define MATRIX_COL2_PIN    42   // Column 2 Sense (INPUT_PULLUP) -> GPIO 42

// Dedicated Camera Quick-Open / Shutter Button (wired between GPIO 0 and GND, Active-LOW)
// Press from any screen -> Opens Camera immediately; Press inside Camera -> Takes Photo!
#define CAM_BUTTON_PIN      0

// Legacy aliases kept for compatibility
#define ENC_CLK_PIN        MATRIX_COL1_PIN
#define ENC_DT_PIN         MATRIX_COL2_PIN
#define ENC_SW_PIN         MATRIX_ROW1_PIN

// Matrix & GPIO 0 button debounce / repeat timing constants
#define KEY_DEBOUNCE_MS        18
#define KEY_REPEAT_DELAY_MS   320
#define KEY_REPEAT_RATE_MS    110
#define KEY_LONG_PRESS_MS     500

// ----------------------------------------------------------------------------
// 3. M2145 / OV2640 CAMERA MODULE PINS (ESP32-S3-CAM Dedicated FPC Pins)
// ----------------------------------------------------------------------------
#define CAM_PIN_PWDN   -1
#define CAM_PIN_RESET  -1
#define CAM_PIN_XCLK   15
#define CAM_PIN_SIOD    4  // SCCB I2C SDA
#define CAM_PIN_SIOC    5  // SCCB I2C SCL

#define CAM_PIN_D7     16
#define CAM_PIN_D6     17
#define CAM_PIN_D5     18
#define CAM_PIN_D4     12
#define CAM_PIN_D3     10
#define CAM_PIN_D2      8
#define CAM_PIN_D1      9
#define CAM_PIN_D0     11
#define CAM_PIN_VSYNC   6
#define CAM_PIN_HREF    7
#define CAM_PIN_PCLK   13

// ----------------------------------------------------------------------------
// 4. MICRO SD CARD PINS (SD_MMC 1-BIT MODE)
// ----------------------------------------------------------------------------
#define SD_MMC_CLK_PIN 39
#define SD_MMC_CMD_PIN 38
#define SD_MMC_D0_PIN  40

// ----------------------------------------------------------------------------
// 5. I2S DAC SPEAKER AUDIO PINS (MAX98357A / PCM5102 Audio Amplifier)
// ----------------------------------------------------------------------------
// Routed to conflict-free GPIOs (GPIO 46, 45, 3) so GPIO 48 (TFT_RST) and
// GPIO 2 (MATRIX_ROW1) remain 100% dedicated to ST7789 and 2x2 Button Matrix.
#define I2S_SPEAKER_BCLK_PIN  46   // Bit Clock (BCLK / SCK)
#define I2S_SPEAKER_LRC_PIN   45   // Word Select Clock (LRC / WS / LRCK)
#define I2S_SPEAKER_DOUT_PIN   3   // Serial Data Out (DIN / SD on MAX98357A)

// ----------------------------------------------------------------------------
// 6. RGB565 COLOR PALETTE DEFINITIONS FOR 240x240 ST7789 SQUARE UI
// ----------------------------------------------------------------------------
// SOFTWARE COLOR INVERSION OVERRIDE (for stubborn display panels where hardware invertDisplay() has no effect)
#define SOFTWARE_INVERT_COLORS  1   // Set to 1 to invert all RGB565 colors in software (fixes stubborn negative film displays)
#if SOFTWARE_INVERT_COLORS
#define COLOR_FIX(c) ((uint16_t)(0xFFFF ^ (uint16_t)(c)))
#else
#define COLOR_FIX(c) (c)
#endif

#define COLOR_BG_OBSIDIAN  COLOR_FIX(0x0842)  // #060911
#define COLOR_PANEL_SLATE  COLOR_FIX(0x10E4)  // #111827
#define COLOR_CYAN_ACCENT  COLOR_FIX(0x06BF)  // #06B6D4
#define COLOR_EMERALD      COLOR_FIX(0x15D0)  // #10B981
#define COLOR_AMBER        COLOR_FIX(0xFCE0)  // #F59E0B
#define COLOR_VIOLET       COLOR_FIX(0x8ADF)  // #8B5CF6
#define COLOR_ROSE         COLOR_FIX(0xF20B)  // #F43F5E
#define COLOR_TEXT_WHITE   COLOR_FIX(0xFFFF)
#define COLOR_TEXT_MUTED   COLOR_FIX(0x94B2)

#endif // PIN_CONFIG_H
