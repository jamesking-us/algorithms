// Sparse matrix in compressed sparse row (CSR) form: only the nonzero entries are stored, row by
// row, in two arrays, with a third saying where each row starts. Built from (row, column, value)
// triples in any order with a counting pass, it gives a row's entries and a matrix-vector product
// in time proportional to the entries, not to the size of the matrix.
import type { TracedArray, TracedGrid, Tracer } from '#algoviz';

type Triple = [number, number, number];

/**
 * Row r's entries are values[rowStart[r] .. rowStart[r+1]-1], in the columns given by the same
 * slots of `columns`. rowStart has one slot more than there are rows; its last slot is the count.
 */
export class CsrMatrix {
  private readonly t: Tracer;
  private readonly rows: number;
  private readonly matrix: TracedGrid; // the dense picture of the matrix, for showing which entry is touched
  private readonly rowStart: TracedArray;
  private readonly columns: TracedArray;
  private readonly values: TracedArray;

  constructor(t: Tracer, rows: number, triples: Triple[], matrix: TracedGrid) {
    this.t = t;
    this.rows = rows;
    this.matrix = matrix;
    const count = triples.length;
    this.rowStart = t.array('row start', new Array<number>(rows + 1).fill(0));
    this.columns = t.array('columns', new Array<number>(count).fill(0));
    this.values = t.array('values', new Array<number>(count).fill(0));
    this.build(triples);
  }

  /** A counting sort of the triples by row. */
  private build(triples: Triple[]): void {
    // 1. Count the entries in each row, one slot to the right.
    this.t.note('Count the entries in each row');
    for (const [r] of triples) {
      const n = this.rowStart.get(r + 1);
      this.rowStart.set(r + 1, n + 1);
    }
    // 2. Running totals: now rowStart[r] is where row r begins.
    this.t.note('Add up the counts: each row starts where the rows above it end');
    for (let r = 1; r < this.rows + 1; r++) {
      const before = this.rowStart.get(r - 1);
      const here = this.rowStart.get(r);
      this.rowStart.set(r, before + here);
    }
    // 3. Drop each triple into the next free slot of its row, using rowStart[r] as the cursor.
    this.t.note('Place each entry in the next free slot of its row');
    for (const [r, c, v] of triples) {
      this.matrix.mark(r, c, 'active');
      const k = this.rowStart.get(r);
      this.columns.set(k, c);
      this.values.set(k, v);
      this.rowStart.set(r, k + 1);
      this.matrix.mark(r, c, 'done');
    }
    // 4. Each cursor has moved to where the next row starts: shift them back by one row.
    this.t.note('Each cursor now points where the next row starts: shift them back by one');
    for (let r = this.rows; r > 0; r--) {
      const start = this.rowStart.get(r - 1);
      this.rowStart.set(r, start);
    }
    this.rowStart.set(0, 0);
  }

  /** The [column, value] entries of row r, read straight from its slots. */
  row(r: number): [number, number][] {
    const start = this.rowStart.get(r);
    const end = this.rowStart.get(r + 1);
    this.columns.range('row', start, end - 1);
    this.values.range('row', start, end - 1);
    const entries: [number, number][] = [];
    for (let k = start; k < end; k++) {
      const c = this.columns.get(k);
      const v = this.values.get(k);
      this.matrix.mark(r, c, 'path');
      entries.push([c, v]);
    }
    return entries;
  }

  /** y = A x: each row's sum runs over that row's stored entries only. */
  multiply(x: TracedArray, y: TracedArray): void {
    for (let r = 0; r < this.rows; r++) {
      const start = this.rowStart.get(r);
      const end = this.rowStart.get(r + 1);
      this.columns.range('row', start, end - 1);
      this.values.range('row', start, end - 1);
      let total = 0;
      this.t.set('sum', total);
      for (let k = start; k < end; k++) {
        const c = this.columns.get(k);
        const v = this.values.get(k);
        const xc = x.get(c);
        this.matrix.mark(r, c, 'active');
        total += v * xc;
        this.t.set('sum', total);
        this.matrix.mark(r, c, 'done');
      }
      y.set(r, total);
    }
    this.columns.range('row', 0, -1);
    this.values.range('row', 0, -1);
  }
}

interface Input {
  rows: number;
  cols: number;
  triples: Triple[];
  vector: number[];
  operations: [string, ...number[]][];
}

export function run(input: Input, t: Tracer): void {
  const { rows, cols, triples } = input;
  const dense: (number | null)[][] = Array.from({ length: rows }, () => new Array<number | null>(cols).fill(null));
  for (const [r, c, v] of triples) {
    dense[r][c] = v;
  }
  const rowLabels = Array.from({ length: rows }, (_, r) => String(r));
  const colLabels = Array.from({ length: cols }, (_, c) => String(c));
  const matrix = t.grid('matrix', { values: dense, row_labels: rowLabels, col_labels: colLabels });
  t.set('entries', triples.length);
  const csr = new CsrMatrix(t, rows, triples, matrix);
  let x: TracedArray | null = null;
  let y: TracedArray | null = null;
  for (const operation of input.operations) {
    if (operation[0] === 'row') {
      const r = operation[1];
      const entries = csr.row(r);
      if (entries.length > 0) {
        t.note(`Row ${r}: ` + entries.map(([c, v]) => `${v} in column ${c}`).join(', '));
      } else {
        t.note(`Row ${r} is empty: it starts where it ends`);
      }
    } else {
      if (x === null || y === null) {
        x = t.array('x', input.vector);
        y = t.array('y', new Array<number>(rows).fill(0));
      }
      csr.multiply(x, y);
    }
  }
}
