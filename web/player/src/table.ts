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
  if (!Number.isFinite(value) || Number.isInteger(value)) return String(value);
  const places = decimals ?? decimalsFor(Math.abs(value));
  const text = value.toFixed(places);
  if (/^-?0(\.0*)?$/.test(text)) return '0';
  return text.replace(/^(-?)0\./, '$1.');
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
