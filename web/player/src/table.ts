// Numbers in the tiles of a table. Pure functions, so they can be tested.
//
// A tile has room for three or four characters at full size. Reals are written with one number
// of decimals for the whole table, or for a whole column (or row), chosen from the largest value
// there, so a column of probabilities reads .38 .05 .12 rather than a mixture of precisions and
// exponents, and its text keeps one size.

/** The most decimals a tile shows. */
const MOST = 3;

/** Decimals that give a value about two significant figures: 1 for 2.5, 2 for .38, 3 for .038, 0 from 10 up. */
export function decimalsFor(size: number): number {
  if (!(size > 0) || !Number.isFinite(size)) return 0;
  return Math.max(0, Math.min(MOST, 1 - Math.floor(Math.log10(size))));
}

const isReal = (value: unknown): value is number =>
  typeof value === 'number' && Number.isFinite(value) && !Number.isInteger(value) && value !== 0;

/**
 * Decimals for a group of values (a column, a row or a whole table): those its largest real
 * needs, when every real in it keeps at least a significant figure with them; else null. A
 * group of values of very different sizes (a row of x, f(x) and an error) has no one number.
 */
function groupDecimals(values: readonly (number | string | null)[]): number | null {
  let most = -1;
  let least = -1;
  for (const value of values) {
    if (!isReal(value)) continue;
    const own = decimalsFor(Math.abs(value));
    most = Math.max(most, own);
    least = least < 0 ? own : Math.min(least, own);
  }
  return least < 0 || most - least > 1 ? null : least;
}

/**
 * Decimals for every tile of a table of `rows` × `cols` (row-major `values`), or null to give a
 * tile's value its own. One number for the whole table when its reals are of a size; else one
 * for each column whose reals are, as a column usually holds one quantity; else one for each row
 * whose reals are; else each value its own.
 */
export function tableDecimals(values: (number | string | null)[], rows: number, cols: number): (number | null)[] {
  const whole = groupDecimals(values);
  if (whole !== null) return Array.from({ length: rows * cols }, () => whole);
  const byColumn: (number | null)[] = [];
  for (let c = 0; c < cols; c++) {
    const column: (number | string | null)[] = [];
    for (let r = 0; r < rows; r++) column.push(values[r * cols + c] ?? null);
    byColumn.push(groupDecimals(column));
  }
  const byRow: (number | null)[] = [];
  for (let r = 0; r < rows; r++) byRow.push(groupDecimals(values.slice(r * cols, (r + 1) * cols)));
  return Array.from({ length: rows * cols }, (_, k) => byColumn[k % cols] ?? byRow[Math.floor(k / cols)] ?? null);
}

/**
 * A number as a tile shows it: integers exactly, reals with `decimals` decimals (two significant
 * figures when none were chosen), without the leading zero below 1 (.38), and 0 for a value that
 * is zero at that precision. Never in exponent notation.
 */
export function tileNumber(value: number, decimals: number | null = null): string {
  if (!Number.isFinite(value) || Number.isInteger(value)) return wholeNumber(value);
  const places = decimals ?? decimalsFor(Math.abs(value));
  const text = value.toFixed(places);
  if (/^-?0(\.0*)?$/.test(text)) return '0';
  return text.replace(/^(-?)0\./, '$1.');
}

/** An integer in full, never in exponent notation, however large (String gives 1e+21 from 10^21 up). */
export function wholeNumber(value: number): string {
  return Number.isInteger(value) && Math.abs(value) >= 1e21 ? value.toLocaleString('en-US', { useGrouping: false }) : String(value);
}

/**
 * The values to choose a table's decimals from: for each tile, the largest real ever written to
 * it in the trace, or else its value at the end. Deciding once from the whole trace keeps the
 * decimals, and so the size of the text, from changing while the trace plays.
 */
export function sampleValues(
  final: { id: string; cols: number; values: (number | string | null)[] },
  events: readonly { op: string; id?: unknown; r?: unknown; c?: unknown; value?: unknown; values?: unknown }[],
): (number | string | null)[] {
  const sample = [...final.values];
  const isReal = (v: unknown): v is number => typeof v === 'number' && Number.isFinite(v) && !Number.isInteger(v);
  const offer = (k: number, value: unknown) => {
    if (k < 0 || k >= sample.length || !isReal(value)) return;
    const held = sample[k];
    if (!isReal(held) || Math.abs(value) > Math.abs(held)) sample[k] = value;
  };
  for (const e of events) {
    if (e.id !== final.id) continue;
    if (e.op === 'grid.set' && typeof e.r === 'number' && typeof e.c === 'number') offer(e.r * final.cols + e.c, e.value);
    else if (e.op === 'grid.new' && Array.isArray(e.values)) (e.values as unknown[][]).flat().forEach((value, k) => offer(k, value));
  }
  return sample;
}

/** About how wide one character of a tile's text is at full size, in world units (a tile is 1 wide). */
export const CELL_CHAR = 0.26;
/** Room a tile leaves beside its text, in world units. */
const CELL_PAD = 0.2;
/** The widest a column grows for its text, in world units: about eleven characters. */
export const WIDEST_COLUMN = 3;

/** The width of a column whose longest text has `chars` characters: a tile's width up to three, more for longer text, within limits. */
export function columnWidth(chars: number): number {
  return Math.min(WIDEST_COLUMN, Math.max(1, CELL_CHAR * chars + CELL_PAD));
}

/** The size, from 0 to 1, at which a text of `chars` characters fits a tile of this width. */
export function cellFit(chars: number, width = 1): number {
  return chars > 0 ? Math.min(1, (width - CELL_PAD) / (CELL_CHAR * chars)) : 1;
}

/** The tallest text a tile has room for, as a share of its height. */
const TALLEST = 0.66;
/** About how wide one character is, as a share of the size of its text. */
const CHAR_SHAPE = 0.61;

/**
 * The largest size, in world units, at which `chars` characters still fit in `width`. Text is
 * normally smaller than this, with room around it; a table drawn small gives that room up first.
 */
export function mostSize(chars: number, width = 1): number {
  return Math.min(TALLEST, (width - 0.12) / (CHAR_SHAPE * Math.max(1, chars)));
}

/**
 * The length of the longest text each column of a table shows at any time in the trace: names as
 * written, numbers as a tile writes them with the table's `decimals` (see `tableDecimals`).
 */
export function widestTexts(
  final: { id: string; cols: number; values: (number | string | null)[] },
  events: readonly { op: string; id?: unknown; r?: unknown; c?: unknown; value?: unknown; values?: unknown; text?: unknown }[],
  decimals: readonly (number | null)[] = [],
): number[] {
  const cols = final.cols;
  const widest = new Array<number>(cols).fill(0);
  const offer = (k: number, value: unknown) => {
    if (k < 0 || cols === 0) return;
    let text: string;
    if (typeof value === 'string') text = value;
    else if (typeof value === 'number') text = tileNumber(value, decimals[k] ?? null);
    else return;
    const c = k % cols;
    widest[c] = Math.max(widest[c], text.length);
  };
  final.values.forEach((value, k) => offer(k, value));
  for (const e of events) {
    if (e.id !== final.id) continue;
    if ((e.op === 'grid.set' || e.op === 'grid.text') && typeof e.r === 'number' && typeof e.c === 'number') {
      offer(e.r * cols + e.c, e.op === 'grid.text' ? String(e.text) : e.value);
    } else if (e.op === 'grid.new' && Array.isArray(e.values)) {
      (e.values as unknown[][]).flat().forEach((value, k) => offer(k, value));
    }
  }
  return widest;
}
