import inoSource from '../../arduino/esp32s3_gc9a01_smartwatch/esp32s3_gc9a01_smartwatch.ino?raw';
import pinConfigHeader from '../../arduino/esp32s3_gc9a01_smartwatch/pin_config.h?raw';
import rotaryInputHeader from '../../arduino/esp32s3_gc9a01_smartwatch/rotary_input.h?raw';
import cameraHandycamHeader from '../../arduino/esp32s3_gc9a01_smartwatch/camera_handycam.h?raw';
import sdGalleryHeader from '../../arduino/esp32s3_gc9a01_smartwatch/sd_gallery.h?raw';
import usbSdReaderHeader from '../../arduino/esp32s3_gc9a01_smartwatch/usb_sd_reader.h?raw';
import uiRoundHeader from '../../arduino/esp32s3_gc9a01_smartwatch/ui_gc9a01_round.h?raw';
import aiVisionSpeakerHeader from '../../arduino/esp32s3_gc9a01_smartwatch/ai_vision_speaker.h?raw';
import musicPlayerHeader from '../../arduino/esp32s3_gc9a01_smartwatch/music_player.h?raw';
import wifiManagerHeader from '../../arduino/esp32s3_gc9a01_smartwatch/wifi_manager.h?raw';
import wifiRadioHeader from '../../arduino/esp32s3_gc9a01_smartwatch/wifi_radio.h?raw';
import watchSettingsHeader from '../../arduino/esp32s3_gc9a01_smartwatch/watch_settings.h?raw';
import platformioIni from '../../arduino/esp32s3_gc9a01_smartwatch/platformio.ini?raw';

export interface PinMappingRow {
  peripheral:
    | 'ST7789 Display'
    | '2x2 Button Matrix'
    | 'OV2640 Camera'
    | 'SD Card (SD_MMC)'
    | 'I2S Audio Speaker';
  signal: string;
  esp32Pin: string;
  protocol: string;
  description: string;
}

export interface ST7789ParamRow {
  parameter: string;
  setting: string;
  notes: string;
}

export interface TftRotationRow {
  value: 0 | 1 | 2 | 3;
  angle: string;
  orientation: string;
  xStart: number;
  yStart: number;
  cableSide: string;
}

export interface ArduinoProjectFile {
  filename: string;
  repoPath: string;
  role: string;
  content: string;
}

export const ST7789_DISPLAY_PARAMS: ST7789ParamRow[] = [
  { parameter: 'Driver', setting: 'ST7789', notes: 'Arduino_ST7789 (240x320 GRAM controller)' },
  { parameter: 'Resolution', setting: '240 × 240', notes: 'Square IPS panel (row_offset2 = 80 fixes Rot 2 & 3 shift)' },
  { parameter: 'SPI Host', setting: 'SPI2_HOST', notes: 'FSPI hardware peripheral on ESP32-S3' },
  { parameter: 'SPI Mode', setting: '3 (SPI_MODE3)', notes: 'CPOL=1, CPHA=1 (required for CS = -1 ST7789 panels)' },
  { parameter: 'SPI Frequency', setting: '20 MHz', notes: '20,000,000 Hz stable clock for 3-wire SPI' },
  { parameter: 'SCK', setting: 'GPIO 47', notes: 'SPI Clock line' },
  { parameter: 'MOSI', setting: 'GPIO 21', notes: 'SPI Data (SDA) line' },
  { parameter: 'DC', setting: 'GPIO 1', notes: 'Data / Command register select' },
  { parameter: 'RST', setting: 'GPIO 48', notes: 'Hardware reset pin' },
  { parameter: 'CS', setting: '-1', notes: 'Chip Select unused / tied LOW internally' },
  { parameter: 'MISO', setting: '-1', notes: 'MISO unused (SPI 3-wire Enabled)' },
  { parameter: 'SPI 3-wire', setting: 'Enabled', notes: 'Write-only SPI bus (MOSI + SCK + DC + RST)' },
  { parameter: 'DMA', setting: 'SPI_DMA_CH_AUTO', notes: 'Automatic ESP32-S3 GDMA channel allocation' },
  { parameter: 'Invert', setting: 'true', notes: 'IPS display inversion enabled (INVON 0x21) — toggle to false if negative film' },
  { parameter: 'RGB Order', setting: 'false', notes: 'Standard RGB pixel order (MADCTL bit 3 = 0)' },
  { parameter: 'Rotation', setting: '3', notes: '270° CW (90° CCW) — uses X offset = row_offset2 = 80' },
];

export const TFT_ROTATION_TABLE: TftRotationRow[] = [
  { value: 0, angle: '0°', orientation: 'Portrait (Default)', xStart: 0, yStart: 0, cableSide: 'Bottom' },
  { value: 1, angle: '90° CW', orientation: 'Landscape', xStart: 0, yStart: 0, cableSide: 'Right' },
  { value: 2, angle: '180°', orientation: 'Portrait (Inverted)', xStart: 0, yStart: 80, cableSide: 'Top' },
  { value: 3, angle: '270° CW', orientation: 'Landscape (Active)', xStart: 80, yStart: 0, cableSide: 'Left' },
];

export const ARDUINO_PROJECT_FILES: ArduinoProjectFile[] = [
  {
    filename: 'esp32s3_gc9a01_smartwatch.ino',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/esp32s3_gc9a01_smartwatch.ino',
    role: 'Main Sketch — ST7789 240x240 (SPI2 Mode 3, 20MHz, Rot 3, Offset 80) + 2x2 Matrix Dispatcher',
    content: inoSource,
  },
  {
    filename: 'pin_config.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/pin_config.h',
    role: 'ST7789 (47/21/1/48, CS -1, Rot 3, row_offset2=80) + 2x2 Matrix (R1=2, R2=14, C1=41, C2=42)',
    content: pinConfigHeader,
  },
  {
    filename: 'rotary_input.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/rotary_input.h',
    role: '2x2 Button Matrix Scanner (UP, DOWN, OK/SELECT, MENU/BACK + 18ms Debounce & Hold-Home)',
    content: rotaryInputHeader,
  },
  {
    filename: 'camera_handycam.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/camera_handycam.h',
    role: 'OV2640 VGA 640x480 2x2-Supersampled Live Stream + ISP Calibration & 2MP HW JPEG',
    content: cameraHandycamHeader,
  },
  {
    filename: 'sd_gallery.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/sd_gallery.h',
    role: 'Native 240x240 True-Color HD /DCIM Gallery (ESP32 3.x LE Fix + 3x3 Sharpen) & 2MP Capture',
    content: sdGalleryHeader,
  },
  {
    filename: 'usb_sd_reader.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/usb_sd_reader.h',
    role: 'Native ESP32-S3 USB-OTG Mass Storage (USBMSC) MicroSD Card Reader for PC/Mac Photo Transfer',
    content: usbSdReaderHeader,
  },
  {
    filename: 'wifi_manager.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/wifi_manager.h',
    role: '2.4GHz WiFi Scanner, Password Keyboard, NVS Auto-Reconnect on Reboot & NTP Date/Time Sync',
    content: wifiManagerHeader,
  },
  {
    filename: 'wifi_radio.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/wifi_radio.h',
    role: 'Radio Garden API Explorer & WiFi MP3 Internet Radio (Core-0 minimp3 + ICY Live StreamTitle)',
    content: wifiRadioHeader,
  },
  {
    filename: 'watch_settings.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/watch_settings.h',
    role: 'NVS Settings Manager (Audio, Boot Anim, Menu, Watch Face, NTP Timezone AUTO/UTC/Local, OV2640)',
    content: watchSettingsHeader,
  },
  {
    filename: 'ui_gc9a01_round.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/ui_gc9a01_round.h',
    role: '240x240 Square ST7789 Canvas Renderer (Square 3x2 Grid/List Menu, Settings, Boot Anim, WiFi, Gallery)',
    content: uiRoundHeader,
  },
  {
    filename: 'ai_vision_speaker.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/ai_vision_speaker.h',
    role: '100% Offline Vision + Real Human Voice G.711 u-Law PROGMEM Audio Engine',
    content: aiVisionSpeakerHeader,
  },
  {
    filename: 'music_player.h',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/music_player.h',
    role: 'Core-0 FreeRTOS I2S Audio Player (Glitch-Free SD_MMC .MP3/.WAV Streaming)',
    content: musicPlayerHeader,
  },
  {
    filename: 'platformio.ini',
    repoPath: '/arduino/esp32s3_gc9a01_smartwatch/platformio.ini',
    role: 'PlatformIO & Arduino IDE Board Config (Huge APP + 8MB OPI PSRAM)',
    content: platformioIni,
  },
];

export const ESP32S3_ARDUINO_FIRMWARE = inoSource;

export const ESP32S3_PIN_MAP: PinMappingRow[] = [
  // ST7789 240x240 Square IPS Display (SPI2_HOST, Mode 3, 20 MHz, Rotation 3)
  {
    peripheral: 'ST7789 Display',
    signal: 'SCK (SCLK)',
    esp32Pin: 'GPIO 47',
    protocol: 'SPI2_HOST · Mode 3 (20MHz)',
    description: 'SPI2 clock at 20 MHz with SPI_DMA_CH_AUTO for 240x240 RGB565 frames',
  },
  {
    peripheral: 'ST7789 Display',
    signal: 'MOSI (SDA)',
    esp32Pin: 'GPIO 21',
    protocol: 'SPI 3-Wire MOSI',
    description: 'Master Out Slave In pixel data (3-wire SPI enabled, Invert=true, RGB=false)',
  },
  {
    peripheral: 'ST7789 Display',
    signal: 'DC (RS)',
    esp32Pin: 'GPIO 1',
    protocol: 'Data / Command',
    description: 'High for RGB565 pixel stream, Low for ST7789 command registers',
  },
  {
    peripheral: 'ST7789 Display',
    signal: 'RST (RES)',
    esp32Pin: 'GPIO 48',
    protocol: 'Hardware Reset',
    description: 'Active-LOW hardware reset pulse on boot; Rotation=3 with row_offset2=80',
  },
  {
    peripheral: 'ST7789 Display',
    signal: 'CS / MISO',
    esp32Pin: '-1 / -1',
    protocol: '3-Wire SPI (No CS)',
    description: 'CS=-1 and MISO=-1 (SPI Mode 3 required when CS is omitted)',
  },

  // 2x2 Button Matrix Board (UP, DOWN, OK/SELECT, MENU/BACK)
  {
    peripheral: '2x2 Button Matrix',
    signal: 'Row 1 (UP / DOWN)',
    esp32Pin: 'GPIO 2',
    protocol: 'Matrix Row Output',
    description: 'Drives Row 1 LOW during scan: [R1,C1]=UP (Prev) · [R1,C2]=DOWN (Next)',
  },
  {
    peripheral: '2x2 Button Matrix',
    signal: 'Row 2 (OK / MENU)',
    esp32Pin: 'GPIO 14',
    protocol: 'Matrix Row Output',
    description: 'Drives Row 2 LOW during scan: [R2,C1]=OK/SELECT · [R2,C2]=MENU/BACK (Hold=Home)',
  },
  {
    peripheral: '2x2 Button Matrix',
    signal: 'Column 1 (UP / OK)',
    esp32Pin: 'GPIO 41',
    protocol: 'Input Pull-Up',
    description: 'Reads LOW when UP (Row 1) or OK/SELECT (Row 2) tactile switch closes',
  },
  {
    peripheral: '2x2 Button Matrix',
    signal: 'Column 2 (DOWN / MENU)',
    esp32Pin: 'GPIO 42',
    protocol: 'Input Pull-Up',
    description: 'Reads LOW when DOWN (Row 1) or MENU/BACK (Row 2) tactile switch closes',
  },
  {
    peripheral: '2x2 Button Matrix',
    signal: 'Camera Shutter Button',
    esp32Pin: 'GPIO 0 (to GND)',
    protocol: 'Input Pull-Up (Active-LOW)',
    description: 'Press from any screen to open Camera immediately; press inside Camera to snap photo',
  },

  // M2145 (GC2145) / OV2640 Camera Module (DVP Bus + SCCB)
  {
    peripheral: 'OV2640 Camera',
    signal: 'SIOD / SIOC (M2145)',
    esp32Pin: 'GPIO 4 / 5',
    protocol: 'SCCB (I2C)',
    description: 'M2145 / OV2640 sensor register bus (conflict-free with SD_MMC)',
  },
  {
    peripheral: 'OV2640 Camera',
    signal: 'XCLK / PCLK',
    esp32Pin: 'GPIO 15 / 13',
    protocol: '20MHz Cam Clock',
    description: 'Master clock output & pixel clock input via LCD_CAM DMA',
  },
  {
    peripheral: 'OV2640 Camera',
    signal: 'VSYNC / HREF',
    esp32Pin: 'GPIO 6 / 7',
    protocol: 'Frame Sync',
    description: 'Onboard FPC camera sync lines',
  },
  {
    peripheral: 'OV2640 Camera',
    signal: 'D7..D0 (Y9..Y2)',
    esp32Pin: 'GPIO 16,17,18,12,10,8,9,11',
    protocol: '8-Bit Parallel DVP',
    description: 'Native PIXFORMAT_RGB565 parallel pixel bus',
  },

  // MicroSD Card (SD_MMC 1-Bit Mode)
  {
    peripheral: 'SD Card (SD_MMC)',
    signal: 'SD_CLK / CMD / D0',
    esp32Pin: 'GPIO 39 / 38 / 40',
    protocol: 'SD_MMC 1-Bit',
    description: 'Reads & writes /sdcard/DCIM/IMG_XXXX.JPG & /sdcard/MUSIC at 40MHz',
  },

  // MAX98357A / I2S DAC Audio Speaker (Re-routed away from GPIO 48 RST & GPIO 2 Row 1)
  {
    peripheral: 'I2S Audio Speaker',
    signal: 'I2S_BCLK',
    esp32Pin: 'GPIO 46',
    protocol: 'I2S Clock',
    description: 'Re-routed off GPIO 48 (now ST7789 RST) for conflict-free 16kHz PCM',
  },
  {
    peripheral: 'I2S Audio Speaker',
    signal: 'I2S_LRC / WS',
    esp32Pin: 'GPIO 45',
    protocol: 'Word Select',
    description: 'Left / Right Channel Word Select Frame Sync',
  },
  {
    peripheral: 'I2S Audio Speaker',
    signal: 'I2S_DOUT / DIN',
    esp32Pin: 'GPIO 3',
    protocol: 'I2S Serial Data',
    description: 'Re-routed off GPIO 2 (now Matrix Row 1) driving MAX98357A 3W amp',
  },
];
