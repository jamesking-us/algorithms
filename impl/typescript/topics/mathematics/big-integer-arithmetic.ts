// Big integer arithmetic: add and multiply numbers of any length, one decimal digit at a time, carrying as on paper.
import type { TracedGrid, Tracer } from '#algoviz';

// The rows of the addition table.
const CARRY = 0;
const ADDEND_X = 1;
const ADDEND_Y = 2;
const SUM = 3;
// The rows of the multiplication table.
const FACTOR_X = 0;
const FACTOR_Y = 1;
const PRODUCT = 2;

/**
 * A table with a column for each decimal place, the units on the right. The column headed k is worth 10^k.
 *
 * numbers[r] fills row r, written from the right; the other rows start blank.
 */
function digitTable(rows: string[], numbers: string[], width: number, t: Tracer): TracedGrid {
  const values: (number | null)[][] = [];
  for (let r = 0; r < rows.length; r++) {
    const number = r < numbers.length ? numbers[r] : '';
    const row: (number | null)[] = new Array<number | null>(width - number.length).fill(null);
    for (const c of number) {
      row.push(Number(c));
    }
    values.push(row);
  }
  const places: string[] = [];
  for (let k = width - 1; k >= 0; k--) {
    places.push(String(k));
  }
  return t.grid('digits', { values, row_labels: rows, col_labels: places });
}

/** Return x + y. Both are strings of decimal digits. */
function add(x: string, y: string, t: Tracer): string {
  const width = Math.max(x.length, y.length) + 1; // one more place for a final carry
  const digits = digitTable(['carry', 'x', 'y', 'x + y'], ['', x, y], width, t);
  let carry = 0;
  for (let k = 0; k < width - 1; k++) { // place k, from the units up; its column is width - 1 - k
    const column = width - 1 - k;
    let total = carry;
    if (k < x.length) {
      total += digits.get(ADDEND_X, column);
    }
    if (k < y.length) {
      total += digits.get(ADDEND_Y, column);
    }
    digits.set(SUM, column, total % 10);
    carry = Math.floor(total / 10); // at most 9 + 9 + 1 = 19, so the carry is 0 or 1
    if (carry > 0) {
      digits.set(CARRY, column - 1, carry); // written above the next place, as on paper
    }
  }
  if (carry > 0) {
    digits.set(SUM, 0, carry);
  }
  return readRow(digits, SUM);
}

/** Return x × y by long multiplication: each digit of y times all of x, added into the product at its place. */
function multiply(x: string, y: string, t: Tracer): string {
  const m = x.length;
  const n = y.length;
  const width = m + n; // a product of an m-digit and an n-digit number has at most m + n digits
  const digits = digitTable(['x', 'y', 'x × y'], [x, y], width, t);
  for (let j = 0; j < n; j++) { // digit j of y, from the units up
    digits.mark(FACTOR_Y, width - 1 - j, 'active');
    const multiplier = digits.get(FACTOR_Y, width - 1 - j);
    let carry = 0;
    for (let i = 0; i < m; i++) { // digit i of x times digit j of y belongs at place i + j
      const column = width - 1 - (i + j);
      const digit = digits.get(FACTOR_X, width - 1 - i);
      const current = digits.get(PRODUCT, column);
      const total = current + digit * multiplier + carry; // at most 9 + 81 + 9 = 99
      digits.set(PRODUCT, column, total % 10);
      carry = Math.floor(total / 10);
      t.set('carry', carry);
    }
    digits.set(PRODUCT, width - 1 - (j + m), carry); // place j + m has not been written yet: no addition needed
    digits.mark(FACTOR_Y, width - 1 - j, 'idle');
  }
  t.set('carry', null);
  return readRow(digits, PRODUCT);
}

/** The number in a row of the table, without leading zeros or blanks. */
function readRow(digits: TracedGrid, row: number): string {
  let text = '';
  for (let c = 0; c < digits.cols(); c++) {
    text += String(digits.value(row, c));
  }
  text = text.replace(/^0+/, '');
  return text !== '' ? text : '0';
}

interface Input {
  x: string;
  y: string;
  operation: string;
}

export function run(input: Input, t: Tracer): void {
  const x = input.x;
  const y = input.y;
  if (input.operation === 'add') {
    const result = add(x, y, t);
    t.note(`${x} + ${y} = ${result}`);
  } else {
    const result = multiply(x, y, t);
    t.note(`${x} × ${y} = ${result}`);
  }
}
