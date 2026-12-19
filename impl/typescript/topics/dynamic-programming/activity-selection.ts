// Activity selection: fit the most activities into one room by always taking the one that finishes first.
import type { Tracer } from '#algoviz';

const START = 0; // the columns of the table
const FINISH = 1;

/** Activities are named A, B, C, ... in input order. */
function name(k: number): string {
  return String.fromCharCode('A'.charCodeAt(0) + k);
}

/**
 * Return the indices of a largest set of activities of which no two overlap.
 *
 * Every activity finishes after it starts. One may start at the moment another finishes.
 */
export function selectActivities(starts: number[], finishes: number[], t: Tracer): number[] {
  const n = starts.length;
  const order = [...starts.keys()].sort((x, y) => finishes[x] - finishes[y]); // earliest finish first; ties stay in input order
  const table = t.table('activities', order.map(name), ['from', 'to']);
  for (let row = 0; row < n; row++) {
    table.set(row, START, starts[order[row]]);
    table.set(row, FINISH, finishes[order[row]]);
  }

  const chosen: number[] = [];
  let freeFrom = 0; // when the last chosen activity finishes
  for (let row = 0; row < n; row++) {
    const start = table.get(row, START);
    if (chosen.length === 0 || start >= freeFrom) {
      chosen.push(order[row]);
      freeFrom = table.get(row, FINISH);
      t.set('free from', freeFrom);
      table.mark(row, START, 'path');
      table.mark(row, FINISH, 'path');
    } else {
      table.mark(row, START, 'rejected'); // it starts before the room is free
      table.mark(row, FINISH, 'rejected');
    }
  }
  t.set('chosen', chosen.length);
  return chosen;
}

export function run(input: { starts: number[]; finishes: number[] }, t: Tracer): void {
  selectActivities(input.starts, input.finishes, t);
}
