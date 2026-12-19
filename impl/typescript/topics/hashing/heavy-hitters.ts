// Heavy hitters: find the items that make up a large share of a stream with k counters, whatever
// the number of different items. Misra-Gries decrements every counter when a new item finds none
// free; Space-Saving instead hands the smallest counter to the newcomer. Misra-Gries keeps every item seen
// more than n / (k + 1) times, and Space-Saving every item seen more than n / k times. A Count-Min sketch
// of the same size is computed for comparison.
import type { TracedGrid, Tracer } from '#algoviz';

const ITEM = 0; // the columns of the counter tables
const COUNT = 1;
const OVER = 2;
const PRIME = 2147483647n; // 2^31 - 1, for the Count-Min comparison: the hashing of hashing/count-min-sketch
const A = [742938285n, 950706376n];
const B = [11n, 23n];

function slotLabels(k: number): string[] {
  const labels: string[] = [];
  for (let slot = 0; slot < k; slot++) {
    labels.push(String(slot + 1));
  }
  return labels;
}

/** k counters, each holding an item and a count that is never more than the item's true count. */
class MisraGries {
  private readonly t: Tracer;
  private readonly table: TracedGrid;
  private readonly items: string[];
  private readonly counts: number[];
  rounds = 0; // how often every counter was decremented: the most any count is too low

  constructor(k: number, t: Tracer) {
    this.t = t;
    this.table = t.table('Misra-Gries', slotLabels(k), ['item', 'count']);
    this.items = new Array<string>(k).fill(''); // "" is a free counter
    this.counts = new Array<number>(k).fill(0);
  }

  add(item: string): void {
    for (let slot = 0; slot < this.items.length; slot++) {
      if (this.items[slot] === item) {
        this.counts[slot] += 1;
        this.table.set(slot, COUNT, this.counts[slot]);
        return;
      }
    }
    for (let slot = 0; slot < this.items.length; slot++) {
      if (this.items[slot] === '') {
        this.items[slot] = item;
        this.counts[slot] = 1;
        this.table.setText(slot, ITEM, item);
        this.table.set(slot, COUNT, 1);
        return;
      }
    }
    // No counter for it and none free: the item and one occurrence of every counted item cancel out.
    this.rounds += 1;
    this.t.set('decrement rounds', this.rounds);
    for (let slot = 0; slot < this.items.length; slot++) {
      this.counts[slot] -= 1;
      if (this.counts[slot] === 0) {
        this.items[slot] = '';
        this.table.clear(slot, ITEM);
        this.table.clear(slot, COUNT);
      } else {
        this.table.set(slot, COUNT, this.counts[slot]);
      }
    }
  }

  estimate(item: string): number {
    for (let slot = 0; slot < this.items.length; slot++) {
      if (this.items[slot] === item) {
        return this.counts[slot];
      }
    }
    return 0;
  }
}

/** k counters that are never too low: a newcomer takes over the smallest counter and its count. */
class SpaceSaving {
  private readonly table: TracedGrid;
  private readonly items: string[];
  private readonly counts: number[];
  private readonly over: number[]; // how much of the count may belong to the items that held the counter before

  constructor(k: number, t: Tracer) {
    this.table = t.table('Space-Saving', slotLabels(k), ['item', 'count', 'over']);
    this.items = new Array<string>(k).fill('');
    this.counts = new Array<number>(k).fill(0);
    this.over = new Array<number>(k).fill(0);
  }

  add(item: string): void {
    for (let slot = 0; slot < this.items.length; slot++) {
      if (this.items[slot] === item) {
        this.counts[slot] += 1;
        this.table.set(slot, COUNT, this.counts[slot]);
        return;
      }
    }
    for (let slot = 0; slot < this.items.length; slot++) {
      if (this.items[slot] === '') {
        this.items[slot] = item;
        this.counts[slot] = 1;
        this.table.setText(slot, ITEM, item);
        this.table.set(slot, COUNT, 1);
        this.table.set(slot, OVER, 0);
        return;
      }
    }
    let smallest = 0;
    for (let slot = 1; slot < this.items.length; slot++) {
      if (this.counts[slot] < this.counts[smallest]) {
        smallest = slot;
      }
    }
    // The newcomer may have been seen before, up to that many times, while it held no counter.
    this.items[smallest] = item;
    this.over[smallest] = this.counts[smallest];
    this.counts[smallest] += 1;
    this.table.setText(smallest, ITEM, item);
    this.table.set(smallest, COUNT, this.counts[smallest]);
    this.table.set(smallest, OVER, this.over[smallest]);
  }

  /** The item's count, or -1 if it holds no counter (it was seen at most the smallest count times). */
  estimate(item: string): number {
    for (let slot = 0; slot < this.items.length; slot++) {
      if (this.items[slot] === item) {
        return this.counts[slot];
      }
    }
    return -1;
  }
}

function codeOf(word: string): number {
  let h = 0;
  for (let i = 0; i < word.length; i++) {
    h = (h * 31 + word.charCodeAt(i)) % 2147483648;
  }
  return h;
}

/** One row's column: A * code is up to 2^61, so it is computed in bigint. */
function column(row: number, code: number, width: number): number {
  return Number(((A[row] * BigInt(code) + B[row]) % PRIME) % BigInt(width));
}

/** A Count-Min sketch of two rows of `width` counters, as much memory as the k items and counts. */
function countMin(stream: readonly string[], width: number, item: string): number {
  let best = stream.length;
  for (let row = 0; row < 2; row++) {
    const target = column(row, codeOf(item), width);
    let counter = 0;
    for (const seen of stream) {
      if (column(row, codeOf(seen), width) === target) {
        counter += 1;
      }
    }
    best = Math.min(best, counter);
  }
  return best;
}

interface Input {
  counters: number;
  stream: string[];
}

export function run(input: Input, t: Tracer): void {
  const k = input.counters;
  const items = input.stream;
  t.legend('target', 'Heavy');
  const stream = t.symbolQueue('stream');
  for (const item of items) {
    stream.push(item);
  }
  const misraGries = new MisraGries(k, t);
  const spaceSaving = new SpaceSaving(k, t);
  const n = items.length;
  t.set('threshold', `more than ${n}/${k + 1}`);
  while (!stream.empty()) {
    const item = stream.pop();
    misraGries.add(item);
    spaceSaving.add(item);
  }

  // Compare with the exact counts, which take a counter for every different item.
  const distinct: string[] = [];
  for (const item of items) {
    if (!distinct.includes(item)) {
      distinct.push(item);
    }
  }
  const compare = t.table('counts', distinct, ['exact', 'Misra-Gries', 'Space-Saving', 'Count-Min']);
  const heavy: string[] = [];
  for (let row = 0; row < distinct.length; row++) {
    const item = distinct[row];
    const exact = items.filter((x) => x === item).length;
    compare.set(row, 0, exact);
    compare.set(row, 1, misraGries.estimate(item));
    const saved = spaceSaving.estimate(item);
    if (saved >= 0) {
      compare.set(row, 2, saved);
    } else {
      compare.setText(row, 2, '-');
    }
    compare.set(row, 3, countMin(items, k, item));
    if (exact * (k + 1) > n) {
      compare.mark(row, 0, 'target');
      heavy.push(`${item} (${exact})`);
    }
  }
  if (heavy.length > 0) {
    t.note(`Seen more than ${n}/${k + 1} times, so certain to hold a Misra-Gries counter: ${heavy.join(', ')}`);
  } else {
    t.note(`No item is seen more than ${n}/${k + 1} times: the counters promise nothing`);
  }
  t.note(`Misra-Gries counts are at most ${misraGries.rounds} too low; Space-Saving counts at most 'over' too high`);
}
