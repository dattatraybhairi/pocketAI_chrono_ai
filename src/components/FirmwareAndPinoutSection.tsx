import React, { useState } from 'react';
import {
  ESP32S3_PIN_MAP,
  ST7789_DISPLAY_PARAMS,
  TFT_ROTATION_TABLE,
  ARDUINO_PROJECT_FILES,
  PinMappingRow,
} from '../watch/esp32FirmwareData';
import {
  Cpu,
  Copy,
  Check,
  Download,
  Code2,
  FolderGit2,
  FileCode,
  Monitor,
  Grid2x2,
} from 'lucide-react';

interface FirmwareAndPinoutSectionProps {
  activeTab: 'PINOUT' | 'FIRMWARE';
}

export const FirmwareAndPinoutSection: React.FC<
  FirmwareAndPinoutSectionProps
> = ({ activeTab }) => {
  const [peripheralFilter, setPeripheralFilter] = useState<
    'ALL' | PinMappingRow['peripheral']
  >('ALL');
  const [selectedFileIndex, setSelectedFileIndex] = useState(0);
  const [copied, setCopied] = useState(false);

  const activeFile =
    ARDUINO_PROJECT_FILES[selectedFileIndex] ?? ARDUINO_PROJECT_FILES[0];

  const filteredPins =
    peripheralFilter === 'ALL'
      ? ESP32S3_PIN_MAP
      : ESP32S3_PIN_MAP.filter((row) => row.peripheral === peripheralFilter);

  const handleCopyActiveFile = async () => {
    try {
      await navigator.clipboard.writeText(activeFile.content);
      setCopied(true);
      setTimeout(() => setCopied(false), 2000);
    } catch {
      setCopied(true);
      setTimeout(() => setCopied(false), 2000);
    }
  };

  const handleDownloadFile = (filename: string, content: string) => {
    const blob = new Blob([content], {
      type: 'text/plain;charset=utf-8',
    });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = filename;
    a.click();
    URL.revokeObjectURL(url);
  };

  const handleDownloadAllFiles = () => {
    ARDUINO_PROJECT_FILES.forEach((file, idx) => {
      setTimeout(() => {
        handleDownloadFile(file.filename, file.content);
      }, idx * 180);
    });
  };

  if (activeTab === 'PINOUT') {
    return (
      <div className="flex flex-col gap-5">
        {/* Top Two-Column Spec Cards: ST7789 Parameters & TFT_ROTATION + 2x2 Matrix */}
        <div className="grid grid-cols-1 lg:grid-cols-12 gap-5 items-start">
          {/* ST7789 Driver Parameter Table */}
          <div className="lg:col-span-7 bg-[#111827] border border-slate-800 rounded-xl p-5 flex flex-col gap-4">
            <div className="flex items-center gap-2.5 border-b border-slate-800 pb-3">
              <Monitor className="w-5 h-5 text-cyan-400 shrink-0" />
              <div>
                <h2 className="text-sm font-semibold text-white">
                  ST7789 240×240 Square Display Configuration
                </h2>
                <p className="text-xs text-slate-400">
                  SPI2_HOST · SPI Mode 3 · 20 MHz · 3-Wire SPI · DMA Auto · Invert True · Rotation 3
                </p>
              </div>
            </div>

            <div className="grid grid-cols-2 sm:grid-cols-4 gap-2 text-xs font-mono">
              {ST7789_DISPLAY_PARAMS.map((item) => (
                <div
                  key={item.parameter}
                  className="bg-[#07090E] border border-slate-800 rounded-lg p-2.5 flex flex-col gap-0.5"
                >
                  <span className="text-[11px] text-slate-400">{item.parameter}</span>
                  <span className="text-cyan-300 font-semibold tabular-nums">
                    {item.setting}
                  </span>
                </div>
              ))}
            </div>
          </div>

          {/* Right Column: TFT_ROTATION Values (0..3) + 2x2 Matrix Table */}
          <div className="lg:col-span-5 flex flex-col gap-5">
            {/* TFT_ROTATION & 80px Offset Fix Table */}
            <div className="bg-[#111827] border border-slate-800 rounded-xl p-5 flex flex-col gap-3">
              <div className="border-b border-slate-800 pb-2.5">
                <h2 className="text-sm font-semibold text-white">
                  TFT_ROTATION Values & 80px Shift Fix
                </h2>
                <p className="text-xs text-slate-400">
                  ST7789 GRAM is 240×320. Set <code className="text-cyan-300">row_offset2 = 80</code> so Rotation 2 & 3 stay centered.
                </p>
              </div>
              <table className="w-full text-left border-collapse text-xs font-mono">
                <thead>
                  <tr className="border-b border-slate-800 text-slate-400">
                    <th className="py-1.5 pr-2">Value</th>
                    <th className="py-1.5 px-2">Angle</th>
                    <th className="py-1.5 px-2">X / Y Offset</th>
                    <th className="py-1.5 pl-2">FPC Cable</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-slate-800/70 tabular-nums">
                  {TFT_ROTATION_TABLE.map((row) => (
                    <tr
                      key={row.value}
                      className={
                        row.value === 3 ? 'bg-cyan-500/10 text-white' : 'text-slate-300'
                      }
                    >
                      <td className="py-1.5 pr-2 font-bold text-cyan-300">
                        {row.value}
                      </td>
                      <td className="py-1.5 px-2">{row.angle}</td>
                      <td className="py-1.5 px-2 text-emerald-400">
                        ({row.xStart}, {row.yStart})
                      </td>
                      <td className="py-1.5 pl-2 text-slate-400">
                        {row.cableSide}
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>

            {/* 2x2 Button Matrix GPIO Table */}
            <div className="bg-[#111827] border border-slate-800 rounded-xl p-5 flex flex-col gap-3">
              <div className="flex items-center gap-2 border-b border-slate-800 pb-2.5">
                <Grid2x2 className="w-4 h-4 text-cyan-400 shrink-0" />
                <h2 className="text-sm font-semibold text-white">
                  2×2 Button Matrix Mapping
                </h2>
              </div>
              <div className="grid grid-cols-2 gap-2 text-xs font-mono">
                <div className="bg-[#07090E] border border-slate-800 rounded-lg p-2.5">
                  <div className="text-slate-400 text-[11px]">Row 1 · Col 1</div>
                  <div className="text-cyan-300 font-semibold">UP (GPIO 2 + 41)</div>
                </div>
                <div className="bg-[#07090E] border border-slate-800 rounded-lg p-2.5">
                  <div className="text-slate-400 text-[11px]">Row 1 · Col 2</div>
                  <div className="text-cyan-300 font-semibold">DOWN (GPIO 2 + 42)</div>
                </div>
                <div className="bg-[#07090E] border border-slate-800 rounded-lg p-2.5">
                  <div className="text-slate-400 text-[11px]">Row 2 · Col 1</div>
                  <div className="text-emerald-400 font-semibold">OK (GPIO 14 + 41)</div>
                </div>
                <div className="bg-[#07090E] border border-slate-800 rounded-lg p-2.5">
                  <div className="text-slate-400 text-[11px]">Row 2 · Col 2</div>
                  <div className="text-amber-300 font-semibold">MENU (GPIO 14 + 42)</div>
                </div>
              </div>
            </div>
          </div>
        </div>

        {/* Full GPIO Wiring Matrix Table */}
        <div className="bg-[#111827] border border-slate-800 rounded-xl p-6 flex flex-col gap-5">
          <div className="flex flex-col sm:flex-row sm:items-center justify-between gap-4 border-b border-slate-800 pb-4">
            <div className="flex items-center gap-3">
              <Cpu className="w-5 h-5 text-cyan-400 shrink-0" />
              <div>
                <h2 className="text-base font-semibold text-white">
                  ESP32-S3-CAM + ST7789 (240×240) + 2×2 Matrix Wiring Matrix
                </h2>
                <p className="text-xs text-slate-400">
                  SPI2 20MHz Mode 3 for ST7789 Square IPS · 2×2 Matrix on GPIO 2/14/41/42 · DVP Camera + SD_MMC
                </p>
              </div>
            </div>

            {/* Interactive Filter Segmented Control */}
            <div className="flex flex-wrap items-center gap-1 p-1 bg-slate-900 border border-slate-800 rounded-lg">
              {(
                [
                  'ALL',
                  'ST7789 Display',
                  '2x2 Button Matrix',
                  'OV2640 Camera',
                  'SD Card (SD_MMC)',
                  'I2S Audio Speaker',
                ] as const
              ).map((filterItem) => (
                <button
                  key={filterItem}
                  type="button"
                  onClick={() => setPeripheralFilter(filterItem)}
                  className={`px-2.5 py-1 rounded text-xs font-medium transition-colors cursor-pointer whitespace-nowrap shrink-0 ${
                    peripheralFilter === filterItem
                      ? 'bg-cyan-500 text-slate-950 font-semibold'
                      : 'text-slate-400 hover:text-white'
                  }`}
                >
                  {filterItem}
                </button>
              ))}
            </div>
          </div>

          {/* High-Density Pin Table */}
          <div className="overflow-x-auto">
            <table className="w-full text-left border-collapse">
              <thead>
                <tr className="border-b border-slate-800 text-xs font-mono text-slate-400">
                  <th className="py-2.5 px-3">Peripheral</th>
                  <th className="py-2.5 px-3">Signal Name</th>
                  <th className="py-2.5 px-3">ESP32-S3 GPIO</th>
                  <th className="py-2.5 px-3">Bus / Protocol</th>
                  <th className="py-2.5 px-3">Hardware Notes</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-800/70 text-xs">
                {filteredPins.map((row) => (
                  <tr
                    key={`${row.peripheral}-${row.signal}`}
                    className="hover:bg-slate-900/60 transition-colors"
                  >
                    <td className="py-2.5 px-3 font-medium text-slate-200 whitespace-nowrap">
                      {row.peripheral}
                    </td>
                    <td className="py-2.5 px-3 font-mono text-cyan-300 whitespace-nowrap">
                      {row.signal}
                    </td>
                    <td className="py-2.5 px-3 font-mono font-semibold text-emerald-400 whitespace-nowrap tabular-nums">
                      {row.esp32Pin}
                    </td>
                    <td className="py-2.5 px-3 font-mono text-slate-300 whitespace-nowrap">
                      {row.protocol}
                    </td>
                    <td className="py-2.5 px-3 text-slate-400">
                      {row.description}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </div>
      </div>
    );
  }

  return (
    <div className="bg-[#111827] border border-slate-800 rounded-xl p-6 flex flex-col gap-5">
      {/* Header with Repository Path & Download Controls */}
      <div className="flex flex-col lg:flex-row lg:items-center justify-between gap-4 border-b border-slate-800 pb-4">
        <div className="flex items-start gap-3">
          <Code2 className="w-5 h-5 text-cyan-400 shrink-0 mt-0.5" />
          <div>
            <h2 className="text-base font-semibold text-white">
              Arduino Project Files — /arduino/esp32s3_gc9a01_smartwatch/
            </h2>
            <p className="text-xs text-slate-400 mt-0.5">
              Updated for ST7789 240×240 (SPI2 Mode 3, 20MHz, Rotation 3, row_offset2=80) and 2×2 Button Matrix (Row 2/14, Col 41/42).
            </p>
          </div>
        </div>

        <div className="flex flex-wrap items-center gap-2 shrink-0">
          <button
            type="button"
            onClick={handleCopyActiveFile}
            className="flex items-center gap-1.5 px-3.5 py-2 rounded-lg bg-slate-900 hover:bg-slate-800 border border-slate-700 text-xs font-medium text-slate-200 transition-colors cursor-pointer whitespace-nowrap shrink-0"
          >
            {copied ? (
              <>
                <Check className="w-3.5 h-3.5 text-emerald-400" />
                <span>Copied {activeFile.filename}</span>
              </>
            ) : (
              <>
                <Copy className="w-3.5 h-3.5 text-cyan-400" />
                <span>Copy {activeFile.filename}</span>
              </>
            )}
          </button>

          <button
            type="button"
            onClick={() =>
              handleDownloadFile(activeFile.filename, activeFile.content)
            }
            className="flex items-center gap-1.5 px-3.5 py-2 rounded-lg bg-slate-800 hover:bg-slate-700 border border-slate-600 text-xs font-medium text-white transition-colors cursor-pointer whitespace-nowrap shrink-0"
          >
            <Download className="w-3.5 h-3.5 text-cyan-400" />
            <span>Download {activeFile.filename}</span>
          </button>

          <button
            type="button"
            onClick={handleDownloadAllFiles}
            className="flex items-center gap-1.5 px-3.5 py-2 rounded-lg bg-cyan-500 hover:bg-cyan-400 text-slate-950 text-xs font-semibold transition-colors cursor-pointer whitespace-nowrap shrink-0"
          >
            <FolderGit2 className="w-3.5 h-3.5" />
            <span>Download All {ARDUINO_PROJECT_FILES.length} Files</span>
          </button>
        </div>
      </div>

      {/* ST7789 Left-Shift Fix + 2x2 Matrix Summary Banner */}
      <div className="bg-emerald-950/30 border border-emerald-500/40 rounded-xl p-4 flex flex-col gap-2">
        <div className="flex flex-wrap items-center justify-between gap-2">
          <span className="text-xs font-mono font-bold text-emerald-300">
            Fixed: ST7789 240×240 Left-Shift at Rotation 3 (row_offset2 = 80) + 2×2 Matrix Driver
          </span>
          <span className="text-[11px] font-mono text-cyan-300">
            Arduino IDE: Board ESP32S3 Dev Module · PSRAM: OPI PSRAM · CPU: 240MHz
          </span>
        </div>
        <div className="grid grid-cols-1 md:grid-cols-3 gap-2 text-[11px] font-mono text-slate-300 mt-1">
          <div className="bg-slate-900/80 p-2.5 rounded border border-slate-800">
            <span className="text-emerald-400 font-bold">1. 80px GRAM Offset Fix:</span>{' '}
            ST7789 has 240×320 internal RAM. Passing <code className="text-cyan-300">0, 0, 0, 80</code> to <code className="text-cyan-300">Arduino_ST7789</code> eliminates the 80px left shift at <code className="text-amber-300">TFT_ROTATION = 3</code>.
          </div>
          <div className="bg-slate-900/80 p-2.5 rounded border border-slate-800">
            <span className="text-emerald-400 font-bold">2. SPI2 Mode 3 @ 20 MHz:</span>{' '}
            Configured on <code className="text-cyan-300">FSPI</code> (SCK=47, MOSI=21, DC=1, RST=48, CS=-1, MISO=-1) with <code className="text-cyan-300">invertDisplay(true)</code> (toggle to false if negative film) and single-arg <code className="text-cyan-300">canvas-&gt;begin(20000000)</code>.
          </div>
          <div className="bg-slate-900/80 p-2.5 rounded border border-slate-800">
            <span className="text-emerald-400 font-bold">3. 2×2 Matrix Keypad:</span>{' '}
            <code className="text-cyan-300">rotary_input.h</code> scans Row 1 (GPIO 2) &amp; Row 2 (GPIO 14) against Col 1 (GPIO 41) &amp; Col 2 (GPIO 42) for UP, DOWN, OK, and MENU.
          </div>
        </div>
      </div>

      {/* Two-Column Arduino File Tree + Source Code Viewer */}
      <div className="grid grid-cols-1 lg:grid-cols-12 gap-5 items-start">
        {/* Left: Project File Explorer */}
        <div className="lg:col-span-4 bg-[#07090E] border border-slate-800 rounded-xl p-3 flex flex-col gap-1.5">
          <div className="px-2 py-1.5 text-xs font-mono text-slate-400 border-b border-slate-800/80 flex items-center justify-between">
            <span>/arduino/esp32s3_gc9a01_smartwatch/</span>
            <span className="text-cyan-400">
              {ARDUINO_PROJECT_FILES.length} files
            </span>
          </div>

          {ARDUINO_PROJECT_FILES.map((file, idx) => {
            const isSelected = idx === selectedFileIndex;
            return (
              <button
                key={file.filename}
                type="button"
                onClick={() => setSelectedFileIndex(idx)}
                className={`w-full text-left px-3 py-2.5 rounded-lg border transition-colors cursor-pointer flex items-start gap-2.5 ${
                  isSelected
                    ? 'bg-cyan-500/15 border-cyan-400 text-white'
                    : 'bg-slate-900/50 border-slate-800/70 text-slate-300 hover:border-slate-700 hover:text-white'
                }`}
              >
                <FileCode
                  className={`w-4 h-4 shrink-0 mt-0.5 ${
                    isSelected ? 'text-cyan-400' : 'text-slate-400'
                  }`}
                />
                <div className="min-w-0 flex-1">
                  <div className="text-xs font-mono font-semibold truncate">
                    {file.filename}
                  </div>
                  <div className="text-[11px] text-slate-400 leading-snug mt-0.5">
                    {file.role}
                  </div>
                </div>
              </button>
            );
          })}
        </div>

        {/* Right: Active File Source Viewer */}
        <div className="lg:col-span-8 flex flex-col gap-2">
          <div className="bg-[#07090E] border border-slate-800 rounded-t-xl px-4 py-2.5 flex items-center justify-between text-xs font-mono">
            <span className="text-cyan-300 font-semibold">
              {activeFile.repoPath}
            </span>
            <span className="text-slate-400">{activeFile.role}</span>
          </div>
          <pre className="bg-[#07090E] border-x border-b border-slate-800 rounded-b-xl p-4 font-mono text-xs text-slate-200 overflow-x-auto max-h-[540px] leading-relaxed">
            <code>{activeFile.content}</code>
          </pre>
        </div>
      </div>
    </div>
  );
};
