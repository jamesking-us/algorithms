// Job sequencing with deadlines: earn the most by doing the best jobs, each in the latest free slot it allows.
import type { Tracer } from '#algoviz';

const DEADLINE = 0; // the columns of the jobs table
const PROFIT = 1;
const SLOT = 2;

/** Jobs are named A, B, C, ... in input order. */
function name(k: number): string {
  return String.fromCharCode('A'.charCodeAt(0) + k);
}

/**
 * Each job takes one unit of time and earns its profit if it is done by its deadline.
 * Return the job done in each time slot 1, 2, ... (by input index), or -1 for an idle slot.
 *
 * There is at least one job, every deadline is at least 1, and every profit is positive.
 */
export function sequence(deadlines: number[], profits: number[], t: Tracer): number[] {
  const n = deadlines.length;
  const order = [...deadlines.keys()].sort((x, y) => profits[y] - profits[x]); // most profitable first; ties stay in input order
  const jobs = t.table('jobs', order.map(name), ['deadline', 'profit', 'slot']);
  for (let row = 0; row < n; row++) {
    jobs.set(row, DEADLINE, deadlines[order[row]]);
    jobs.set(row, PROFIT, profits[order[row]]);
  }
  const last = Math.max(...deadlines);
  const slotLabels: string[] = [];
  for (let s = 1; s <= last; s++) {
    slotLabels.push(String(s));
  }
  const slots = t.table('slots', ['profit'], slotLabels); // an empty slot reads 0

  const doneIn = new Array<number>(last).fill(-1);
  let total = 0;
  for (let row = 0; row < n; row++) {
    const deadline = jobs.get(row, DEADLINE);
    const profit = jobs.get(row, PROFIT);
    // The latest free slot by the deadline, which leaves the earlier slots for jobs due sooner.
    let slot = deadline;
    while (slot >= 1 && slots.get(0, slot - 1) !== 0) {
      slot--;
    }
    if (slot >= 1) {
      slots.set(0, slot - 1, profit);
      jobs.set(row, SLOT, slot);
      jobs.mark(row, PROFIT, 'path');
      doneIn[slot - 1] = order[row];
      total += profit;
      t.set('profit', total);
    } else {
      jobs.mark(row, PROFIT, 'rejected'); // every slot up to its deadline is taken
    }
  }
  return doneIn;
}

export function run(input: { deadlines: number[]; profits: number[] }, t: Tracer): void {
  sequence(input.deadlines, input.profits, t);
}
