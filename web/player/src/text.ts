// State for strings: a row of characters with marks, ranges and pointers, optionally
// drawn under another string so that a pattern can slide along a text.

import type { TraceEvent } from './trace';

export interface TextState {
  kind: 'text';
  id: string;
  chars: string[];
  marks: (string | null)[];
  ranges: Record<string, { lo: number; hi: number }>;
  pointers: Record<string, number>;
  /** The text this one is drawn under, once it has been aligned. */
  under: string | null;
  /** The position of the other text that this one's first character sits below. */
  offset: number;
  /** The most ranges, the most pointers at one position and the most characters, shown at once so far. */
  extent: { ranges: number; pointers: number; length: number };
}

export function emptyText(id: string, text: string): TextState {
  const chars = [...text];
  return {
    kind: 'text', id, chars, marks: chars.map(() => null), ranges: {}, pointers: {}, under: null, offset: 0,
    extent: { ranges: 0, pointers: 0, length: chars.length },
  };
}

/** Apply one `text.*` event (other than `text.new`) in place. Returns a counter to bump, if any. */
export function applyText(s: TextState, e: TraceEvent): string | null {
  switch (e.op) {
    case 'text.get':
      return 'reads';
    case 'text.compare':
      return 'comparisons';
    case 'text.align':
      s.under = e.under;
      s.offset = e.offset;
      return 'shifts';
    case 'text.append': {
      const added = [...(e.text as string)];
      s.chars = [...s.chars, ...added];
      s.marks = [...s.marks, ...added.map(() => null)];
      s.extent.length = Math.max(s.extent.length, s.chars.length);
      return null;
    }
    case 'text.splice': {
      // New characters come in unmarked; the marks of the ones taken out go with them.
      const added = [...(e.text as string)];
      s.chars = [...s.chars.slice(0, e.i), ...added, ...s.chars.slice(e.i + e.count)];
      s.marks = [...s.marks.slice(0, e.i), ...added.map(() => null), ...s.marks.slice(e.i + e.count)];
      s.extent.length = Math.max(s.extent.length, s.chars.length);
      return 'writes';
    }
    case 'text.mark':
      s.marks[e.i] = e.state === 'idle' ? null : e.state;
      return null;
    case 'text.range':
      if (e.lo > e.hi) delete s.ranges[e.name];
      else s.ranges[e.name] = { lo: e.lo, hi: e.hi };
      s.extent.ranges = Math.max(s.extent.ranges, Object.keys(s.ranges).length);
      return null;
    case 'text.pointer': {
      if (e.i < 0) delete s.pointers[e.name];
      else s.pointers[e.name] = e.i;
      const here = Object.values(s.pointers).filter((i) => i === e.i).length;
      s.extent.pointers = Math.max(s.extent.pointers, here);
      return null;
    }
    default:
      return null;
  }
}

/** A character as captions show it. */
export function quote(char: string | undefined): string {
  if (char === undefined) return '?';
  return char === ' ' ? 'a space' : `'${char}'`;
}

/** How a long text is cut into bands: `bands` rows of tiles, each `width` characters wide. */
export interface Wrap {
  width: number;
  bands: number;
}

/** Texts longer than this wrap onto several bands of equal width. */
export const WRAP_AFTER = 32;

/** Bands for a picture `columns` characters wide: one if it fits, else as few equal ones as do. */
export function wrapWidth(columns: number, most = WRAP_AFTER): Wrap {
  const bands = Math.max(1, Math.ceil(columns / most));
  return { bands, width: Math.max(1, Math.ceil(columns / bands)) };
}

/**
 * The band and the column in it of position `slot` of the top text (fractional while a text
 * slides). A text aligned under another is placed by the other's positions, so each of its
 * characters stays under the character it lines up with, in whichever band that is.
 */
export function bandOf(slot: number, wrap: Wrap): { band: number; column: number } {
  if (wrap.bands <= 1) return { band: 0, column: slot };
  const band = Math.min(wrap.bands - 1, Math.max(0, Math.floor((slot + 0.5) / wrap.width)));
  return { band, column: slot - band * wrap.width };
}
