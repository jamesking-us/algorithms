// Space-filling curves on a 2^k by 2^k grid. The Z-order (Morton) curve numbers a cell by interleaving the bits
// of x and y; the Hilbert curve does the same with a rotation of the quadrant at every level, so that consecutive
// cells always touch. A rectangle of cells becomes a set of index ranges along the curve: fewer ranges, fewer
// separate reads from a sorted index.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

// Columns of the encoding table.
const X_BIT = 0;
const Y_BIT = 1;
const Z_DIGIT = 2;
const H_X = 3;
const H_Y = 4;
const H_DIGIT = 5;

/** Interleave the bits: x's bits go to the even positions, y's to the odd ones. */
function zIndex(x: number, y: number, order: number): number {
  let z = 0;
  for (let b = 0; b < order; b++) {
    z |= ((x >> b) & 1) << (2 * b);
    z |= ((y >> b) & 1) << (2 * b + 1);
  }
  return z;
}

/** The cell with Z index z: de-interleave the bits. */
function zCell(z: number, order: number): [number, number] {
  let x = 0;
  let y = 0;
  for (let b = 0; b < order; b++) {
    x |= ((z >> (2 * b)) & 1) << b;
    y |= ((z >> (2 * b + 1)) & 1) << b;
  }
  return [x, y];
}

/** Turn a quadrant of side s so that the curve inside it starts and ends where the order above needs it. */
function rotate(s: number, x: number, y: number, rx: number, ry: number): [number, number] {
  if (ry === 0) {
    if (rx === 1) {
      x = s - 1 - x;
      y = s - 1 - y;
    }
    [x, y] = [y, x];
  }
  return [x, y];
}

/**
 * Pick the quadrant from the top bits, add the cells of the quadrants before it, rotate, and repeat.
 * With a table, each level's bits and digit are shown in its row.
 */
function hilbertIndex(x: number, y: number, order: number, table: TracedGrid | null): number {
  const n = 1 << order;
  let d = 0;
  let s = Math.floor(n / 2);
  let level = 0;
  while (s > 0) {
    const rx = (x & s) !== 0 ? 1 : 0;
    const ry = (y & s) !== 0 ? 1 : 0;
    const digit = (3 * rx) ^ ry; // which quarter of the curve, 0 to 3, the cell is in at this level
    if (table !== null) {
      table.set(level, H_X, rx);
      table.set(level, H_Y, ry);
      table.set(level, H_DIGIT, digit);
    }
    d += s * s * digit;
    [x, y] = rotate(n, x, y, rx, ry);
    s = Math.floor(s / 2);
    level += 1;
  }
  return d;
}

/** The cell with Hilbert index d, built up from the lowest level. */
function hilbertCell(d: number, order: number): [number, number] {
  const n = 1 << order;
  let x = 0;
  let y = 0;
  let t = d;
  let s = 1;
  while (s < n) {
    const rx = 1 & Math.floor(t / 2);
    const ry = 1 & (t ^ rx);
    [x, y] = rotate(s, x, y, rx, ry);
    x += s * rx;
    y += s * ry;
    t = Math.floor(t / 4);
    s *= 2;
  }
  return [x, y];
}

/** Draw the curve four cells at a time. Returns how many of its steps jump to a cell that does not touch. */
function draw(plane: TracedPlane, order: number, hilbert: boolean): number {
  const n = 1 << order;
  const cells: [number, number][] = [];
  let jumps = 0;
  for (let d = 0; d < n * n; d++) {
    const cell = hilbert ? hilbertCell(d, order) : zCell(d, order);
    if (cells.length > 0) {
      const last = cells[cells.length - 1];
      if (Math.abs(cell[0] - last[0]) + Math.abs(cell[1] - last[1]) > 1) {
        jumps += 1;
      }
    }
    cells.push(cell);
    if (d % 4 === 3 || d === n * n - 1) {
      plane.path('curve', cells, false, 'visited');
    }
  }
  return jumps;
}

/** Sorted indexes grouped into runs of consecutive numbers. */
function ranges(indexes: number[]): [number, number][] {
  const runs: [number, number][] = [];
  for (const d of indexes) {
    if (runs.length > 0 && runs[runs.length - 1][1] === d - 1) {
      runs[runs.length - 1] = [runs[runs.length - 1][0], d];
    } else {
      runs.push([d, d]);
    }
  }
  return runs;
}

/** Turn the rectangle of cells into ranges along the curve, and draw each range. Returns the number of ranges. */
function query(plane: TracedPlane, box: number[], order: number, hilbert: boolean, t: Tracer): number {
  const [x1, y1, x2, y2] = box;
  plane.path('query', [[x1 - 0.5, y1 - 0.5], [x2 + 0.5, y1 - 0.5], [x2 + 0.5, y2 + 0.5], [x1 - 0.5, y2 + 0.5]],
    true, 'frontier');
  const indexes: number[] = [];
  for (let y = y1; y <= y2; y++) {
    for (let x = x1; x <= x2; x++) {
      indexes.push(hilbert ? hilbertIndex(x, y, order, null) : zIndex(x, y, order));
    }
  }
  indexes.sort((a, b) => a - b);
  const found = t.symbolList(hilbert ? 'Hilbert ranges' : 'Z ranges');
  const runs = ranges(indexes);
  runs.forEach(([lo, hi], k) => {
    let points: [number, number][] = [];
    for (let d = lo; d <= hi; d++) {
      points.push(hilbert ? hilbertCell(d, order) : zCell(d, order));
    }
    if (points.length === 1) {
      const [x, y] = points[0];
      points = [[x - 0.25, y], [x + 0.25, y]]; // a range of one cell is drawn as a short stroke
    }
    plane.path(`range ${k + 1}`, points, false, 'target');
    found.append(hi > lo ? `${lo}-${hi}` : String(lo));
  });
  return runs.length;
}

interface Input {
  order: number;
  point: [number, number];
  query: number[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Curve');
  t.legend('frontier', 'Query');
  t.legend('target', 'Range read');
  const order = input.order;
  const n = 1 << order;
  const [px, py] = input.point;
  const spec: PlaneSpec = { x_min: -0.5, x_max: n - 0.5, y_min: -0.5, y_max: n - 0.5, x_label: 'x', y_label: 'y' };
  const zPlane = t.plane('Z-order', spec);
  const hPlane = t.plane('Hilbert', spec);
  t.note(`The grid is ${n} by ${n}. The Z-order curve visits the cells in the order of their interleaved bits`);
  const zJumps = draw(zPlane, order, false);
  t.set('Z jumps', zJumps);
  t.note('The Hilbert curve visits the same cells, turning each quadrant so that every step is to a neighbour');
  const hJumps = draw(hPlane, order, true);
  t.set('Hilbert jumps', hJumps);
  zPlane.add(px, py, 'P', 'diamond');
  hPlane.add(px, py, 'P', 'diamond');
  const bitLabels: string[] = [];
  for (let b = order - 1; b >= 0; b--) {
    bitLabels.push(`bit ${b}`);
  }
  const table = t.table('encoding', bitLabels, ['x', 'y', 'Z digit', 'Hilbert x', 'Hilbert y', 'Hilbert digit']);
  for (let level = 0; level < order; level++) {
    const b = order - 1 - level;
    const xb = (px >> b) & 1;
    const yb = (py >> b) & 1;
    table.set(level, X_BIT, xb);
    table.set(level, Y_BIT, yb);
    table.set(level, Z_DIGIT, 2 * yb + xb);
  }
  const z = zIndex(px, py, order);
  t.set('Z index', z);
  t.note(`P = (${px}, ${py}). Its Z index is its digits read top to bottom, two bits each: ${z}. The Hilbert digits `
    + 'come from the same bits after each level\'s rotation');
  const h = hilbertIndex(px, py, order, table);
  t.set('Hilbert index', h);
  const zRanges = query(zPlane, input.query, order, false, t);
  t.set('Z ranges', zRanges);
  const hRanges = query(hPlane, input.query, order, true, t);
  t.set('Hilbert ranges', hRanges);
  const [x1, y1, x2, y2] = input.query;
  const unit = zRanges === 1 ? 'range' : 'ranges';
  t.note(`The query covers ${(x2 - x1 + 1) * (y2 - y1 + 1)} cells. Read from an index sorted along the curve, it `
    + `takes ${zRanges} ${unit} on the Z curve and ${hRanges} on the Hilbert curve`);
}
