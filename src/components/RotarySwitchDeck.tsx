import React, { useState } from 'react';
import { RotaryEvent, WatchState } from '../watch/watchStateMachine';
import {
  ChevronUp,
  ChevronDown,
  Check,
  Menu,
} from 'lucide-react';

interface RotarySwitchDeckProps {
  state: WatchState;
  onRotaryEvent: (event: RotaryEvent) => void;
  lastEventLabel: string;
}

type MatrixKeyMeta = {
  id: 'UP' | 'DOWN' | 'OK' | 'MENU';
  label: string;
  sublabel: string;
  event: RotaryEvent;
  row: 1 | 2;
  col: 1 | 2;
  rowPin: number;
  colPin: number;
};

const MATRIX_KEYS: MatrixKeyMeta[] = [
  {
    id: 'UP',
    label: 'UP',
    sublabel: 'Prev / Scroll Up',
    event: 'CCW',
    row: 1,
    col: 1,
    rowPin: 2,
    colPin: 41,
  },
  {
    id: 'DOWN',
    label: 'DOWN',
    sublabel: 'Next / Scroll Down',
    event: 'CW',
    row: 1,
    col: 2,
    rowPin: 2,
    colPin: 42,
  },
  {
    id: 'OK',
    label: 'OK / SELECT',
    sublabel: 'Confirm / Action',
    event: 'SINGLE_CLICK',
    row: 2,
    col: 1,
    rowPin: 14,
    colPin: 41,
  },
  {
    id: 'MENU',
    label: 'MENU / BACK',
    sublabel: 'Menu / Return',
    event: 'DOUBLE_CLICK',
    row: 2,
    col: 2,
    rowPin: 14,
    colPin: 42,
  },
];

export const RotarySwitchDeck: React.FC<RotarySwitchDeckProps> = ({
  state,
  onRotaryEvent,
  lastEventLabel,
}) => {
  const [activeKey, setActiveKey] = useState<MatrixKeyMeta | null>(null);

  const handlePress = (key: MatrixKeyMeta) => {
    setActiveKey(key);
    onRotaryEvent(key.event);
    window.setTimeout(() => {
      setActiveKey((cur) => (cur?.id === key.id ? null : cur));
    }, 180);
  };

  const renderIcon = (id: MatrixKeyMeta['id']) => {
    switch (id) {
      case 'UP':
        return <ChevronUp className="w-4 h-4 shrink-0" />;
      case 'DOWN':
        return <ChevronDown className="w-4 h-4 shrink-0" />;
      case 'OK':
        return <Check className="w-4 h-4 shrink-0" />;
      case 'MENU':
        return <Menu className="w-4 h-4 shrink-0" />;
    }
  };

  const r1Low = activeKey?.row === 1;
  const r2Low = activeKey?.row === 2;
  const c1Low = activeKey?.col === 1;
  const c2Low = activeKey?.col === 2;

  return (
    <div className="bg-[#111827] border border-slate-800 rounded-xl p-5 flex flex-col gap-4">
      <div className="flex items-center justify-between gap-3 border-b border-slate-800 pb-3">
        <div>
          <h2 className="text-sm font-semibold text-white">
            2×2 Button Matrix Keypad
          </h2>
          <p className="text-xs text-slate-400 font-mono">
            Row 1: GPIO 2 · Row 2: GPIO 14 · Col 1: GPIO 41 · Col 2: GPIO 42
          </p>
        </div>
        <div className="text-right font-mono text-xs shrink-0">
          <div className="text-cyan-400 tabular-nums">
            KEY: {activeKey ? activeKey.id : lastEventLabel}
          </div>
          <div className="text-[11px] text-slate-400 tabular-nums">
            SCREEN: {state.screen}
          </div>
        </div>
      </div>

      {/* Physical 2x2 Matrix Board with Row / Column GPIO Bus Labels */}
      <div className="bg-[#07090E] border border-slate-800 rounded-xl p-3.5">
        {/* Column Pin Header */}
        <div className="grid grid-cols-[74px_1fr_1fr] gap-2.5 mb-2 text-[11px] font-mono text-center">
          <div className="text-slate-500 text-left pl-1">MATRIX</div>
          <div
            className={`py-1 rounded border transition-colors ${
              c1Low
                ? 'bg-cyan-500/20 border-cyan-400 text-cyan-300 font-semibold'
                : 'bg-slate-900/70 border-slate-800 text-slate-400'
            }`}
          >
            COL 1 · GPIO 41 {c1Low ? '(LOW)' : '(HI)'}
          </div>
          <div
            className={`py-1 rounded border transition-colors ${
              c2Low
                ? 'bg-cyan-500/20 border-cyan-400 text-cyan-300 font-semibold'
                : 'bg-slate-900/70 border-slate-800 text-slate-400'
            }`}
          >
            COL 2 · GPIO 42 {c2Low ? '(LOW)' : '(HI)'}
          </div>
        </div>

        {/* Row 1: UP & DOWN */}
        <div className="grid grid-cols-[74px_1fr_1fr] gap-2.5 items-stretch mb-2.5">
          <div
            className={`flex flex-col justify-center px-2 rounded-lg border font-mono text-[10px] transition-colors ${
              r1Low
                ? 'bg-cyan-500/20 border-cyan-400 text-cyan-300 font-semibold'
                : 'bg-slate-900/70 border-slate-800 text-slate-400'
            }`}
          >
            <span>ROW 1</span>
            <span className="text-slate-300">GPIO 2</span>
          </div>

          {MATRIX_KEYS.slice(0, 2).map((key) => {
            const isPressed = activeKey?.id === key.id;
            return (
              <button
                key={key.id}
                type="button"
                onClick={() => handlePress(key)}
                className={`flex flex-col items-center justify-center gap-0.5 px-3 py-3 rounded-lg border text-xs font-medium transition-all cursor-pointer select-none whitespace-nowrap ${
                  isPressed
                    ? 'bg-cyan-500/25 border-cyan-400 text-white scale-[0.98]'
                    : 'bg-slate-900 hover:bg-slate-800 active:bg-slate-950 border-slate-700 text-slate-100'
                }`}
              >
                <span className="flex items-center gap-1.5 font-semibold text-cyan-300">
                  {renderIcon(key.id)}
                  <span>{key.label}</span>
                </span>
                <span className="text-[10px] font-mono text-slate-400">
                  {key.sublabel}
                </span>
              </button>
            );
          })}
        </div>

        {/* Row 2: OK / SELECT & MENU / BACK */}
        <div className="grid grid-cols-[74px_1fr_1fr] gap-2.5 items-stretch">
          <div
            className={`flex flex-col justify-center px-2 rounded-lg border font-mono text-[10px] transition-colors ${
              r2Low
                ? 'bg-cyan-500/20 border-cyan-400 text-cyan-300 font-semibold'
                : 'bg-slate-900/70 border-slate-800 text-slate-400'
            }`}
          >
            <span>ROW 2</span>
            <span className="text-slate-300">GPIO 14</span>
          </div>

          {MATRIX_KEYS.slice(2, 4).map((key) => {
            const isOk = key.id === 'OK';
            const isPressed = activeKey?.id === key.id;
            return (
              <button
                key={key.id}
                type="button"
                onClick={() => handlePress(key)}
                className={`flex flex-col items-center justify-center gap-0.5 px-3 py-3 rounded-lg border text-xs transition-all cursor-pointer select-none whitespace-nowrap ${
                  isOk
                    ? isPressed
                      ? 'bg-cyan-400 border-white text-slate-950 font-bold scale-[0.98]'
                      : 'bg-cyan-500 hover:bg-cyan-400 active:bg-cyan-600 border-cyan-400 text-slate-950 font-semibold'
                    : isPressed
                    ? 'bg-amber-500/35 border-amber-300 text-amber-100 font-bold scale-[0.98]'
                    : 'bg-amber-500/15 hover:bg-amber-500/25 active:bg-amber-500/35 border-amber-500/50 text-amber-200 font-semibold'
                }`}
              >
                <span className="flex items-center gap-1.5">
                  {renderIcon(key.id)}
                  <span>{key.label}</span>
                </span>
                <span
                  className={`text-[10px] font-mono ${
                    isOk ? 'text-slate-900/80' : 'text-amber-300/80'
                  }`}
                >
                  {key.sublabel}
                </span>
              </button>
            );
          })}
        </div>
      </div>

      {/* Keyboard & Hardware Timing Reference */}
      <div className="pt-2 border-t border-slate-800/80 flex flex-wrap items-center justify-between gap-2 text-xs text-slate-400 font-mono">
        <span>Keys: ↑/← UP · ↓/→ DOWN · Enter OK · Esc/Bksp MENU</span>
        <span>Debounce: 18ms · Hold MENU (500ms): Home</span>
      </div>
    </div>
  );
};
