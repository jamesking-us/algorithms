// Bead sort (gravity sort): each value is a row of beads on vertical rods; let the beads fall and read the rows.
import type { TracedArray, TracedGrid, Tracer } from '#algoviz';

const BEAD = '●';

/** Sort a, whose values are non-negative and at most the number of rods (beads.cols()). */
export function beadSort(a: TracedArray, beads: TracedGrid, t: Tracer): void {
  const n = a.size();
  const rods = beads.cols();
  // Thread the beads: row i holds a[i] beads, pushed against the left.
  t.note('Thread a[i] beads onto row i, one on each of the first a[i] rods');
  const held: boolean[][] = []; // held[r][c]: is there a bead at row r on rod c?
  for (let i = 0; i < n; i++) {
    held.push(new Array<boolean>(rods).fill(false));
  }
  for (let i = 0; i < n; i++) {
    const value = a.get(i);
    for (let c = 0; c < value; c++) {
      beads.setText(i, c, BEAD);
      held[i][c] = true;
    }
  }
  // Let the beads fall: on every rod they slide down and pile up at the bottom.
  t.note('Let the beads fall: on each rod they slide down and pile up from the bottom row');
  for (let c = 0; c < rods; c++) {
    t.set('rod', c + 1);
    let count = 0;
    for (let r = 0; r < n; r++) {
      if (held[r][c]) {
        count++;
      }
    }
    t.set('beads on the rod', count);
    for (let r = 0; r < n; r++) {
      const below = r >= n - count; // after the fall the bottom `count` rows of the rod hold a bead
      if (held[r][c] && !below) {
        beads.clear(r, c);
      } else if (below && !held[r][c]) {
        beads.setText(r, c, BEAD);
      }
      held[r][c] = below;
    }
  }
  t.set('rod', null);
  t.set('beads on the rod', null);
  // Read the rows from the top: each row now holds the next smallest value.
  t.note('Read the rows from the top: count the beads in each');
  for (let r = 0; r < n; r++) {
    let count = 0;
    while (count < rods && held[r][count]) {
      count++;
    }
    a.set(r, count);
    a.mark(r, 'done');
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  const values = input.values;
  const rods = values.length > 0 ? Math.max(...values) : 0;
  const a = t.array('a', values);
  const beads = t.table('beads', values.map((_, i) => String(i)), Array.from({ length: rods }, (_, c) => String(c + 1)));
  beadSort(a, beads, t);
}
