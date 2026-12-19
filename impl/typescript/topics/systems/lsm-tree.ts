// Log-structured merge tree: writes go to a small table in memory (the memtable). When it is full
// it is written out, sorted, as a new run (an SSTable) in level 0. When a level has too much in it,
// its runs are merged into the level below, keeping only the newest version of each key. A lookup
// searches the memtable, then the runs from newest to oldest, and stops at the first match.
import type { TracedBuckets, Tracer } from '#algoviz';

const FILES = 5; // slots for sorted runs: enough for two runs in level 0, the levels below, and a merge's output
const LEVELS = 3; // level 2 is the bottom

/** A key and its value; a value of null is a tombstone, which records that the key was deleted. */
type Entry = [number, number | null];

class LsmTree {
  private readonly t: Tracer;
  private readonly capacity: number; // entries the memtable holds before it is flushed
  private readonly l0Runs: number; // runs level 0 may hold before it is merged into level 1
  private readonly l1Size: number; // entries level 1 may hold before it is merged into level 2
  private readonly tables: TracedBuckets;
  // What each table holds, as [key, value] pairs in the order shown.
  private readonly entries: Entry[][] = Array.from({ length: 1 + FILES }, () => []);
  private readonly levels: number[][] = Array.from({ length: LEVELS }, () => []); // the tables of each level, newest first
  private unused: number[] = Array.from({ length: FILES }, (_, k) => k + 1);

  constructor(t: Tracer, capacity: number, l0Runs: number, l1Size: number) {
    this.t = t;
    this.capacity = capacity;
    this.l0Runs = l0Runs;
    this.l1Size = l1Size;
    this.tables = t.buckets('tables', 1 + FILES, [
      'mem',
      ...Array.from({ length: FILES }, (_, k) => `sst ${k + 1}`),
    ]);
  }

  /** Put a key, or with value null delete it, by writing to the memtable. */
  write(key: number, value: number | null): void {
    const memtable = this.entries[0];
    for (let i = 0; i < memtable.length; i++) {
      if (this.tables.key(0, i) === key) {
        if (value !== null && memtable[i][1] !== null) {
          this.tables.setValue(0, i, value);
          memtable[i][1] = value;
          return;
        }
        this.tables.remove(0, i); // a tombstone replaces a value, or a value a tombstone
        memtable.splice(i, 1);
        break;
      }
    }
    this.add(0, key, value);
    if (memtable.length === this.capacity) {
      this.flush();
    }
  }

  private add(table: number, key: number, value: number | null): void {
    if (value === null) {
      this.tables.put(table, key, null, `${key}: del`);
    } else {
      this.tables.put(table, key, value);
    }
    this.entries[table].push([key, value]);
  }

  private take(table: number, i: number): Entry {
    this.tables.remove(table, i);
    return this.entries[table].splice(i, 1)[0];
  }

  /** Write the full memtable out, in key order, as the newest run of level 0. */
  private flush(): void {
    this.t.note('The memtable is full: write it out in key order as a new run in level 0');
    if (this.levels[0].length === this.l0Runs) {
      this.t.note(`Level 0 already holds ${this.l0Runs} runs: first merge them into level 1`);
      this.compact(0);
    }
    const run = this.unused.shift()!;
    const memtable = this.entries[0];
    while (memtable.length > 0) {
      let smallest = 0;
      for (let i = 1; i < memtable.length; i++) {
        if (memtable[i][0] < memtable[smallest][0]) {
          smallest = i;
        }
      }
      const [key, value] = this.take(0, smallest);
      this.add(run, key, value);
    }
    this.levels[0].unshift(run);
    this.showLevels();
  }

  /** Merge every run of `level` with the run of the level below into one new run there. */
  private compact(level: number): void {
    const inputs = [...this.levels[level], ...this.levels[level + 1]]; // newest first
    let bottom = true;
    for (let deeper = level + 2; deeper < LEVELS; deeper++) {
      if (this.levels[deeper].length > 0) {
        bottom = false;
      }
    }
    const out = this.unused.shift()!;
    this.t.enter('compact', { level });
    this.merge(inputs, out, bottom);
    this.t.exit();
    this.unused = [...this.unused, ...inputs].sort((a, b) => a - b);
    this.levels[level] = [];
    this.levels[level + 1] = [out];
    this.showLevels();
    if (level + 1 === 1 && this.entries[out].length > this.l1Size) {
      this.t.note(
        `Level 1 holds ${this.entries[out].length} entries, more than ${this.l1Size}: merge it into level 2`,
      );
      this.compact(1);
    }
  }

  /** A k-way merge of sorted runs, newest first. For a key in several runs only the newest
   * version is kept. At the bottom level nothing older remains, so tombstones go too. */
  private merge(inputs: number[], out: number, bottom: boolean): void {
    while (inputs.some((run) => this.entries[run].length > 0)) {
      const heads: (number | null)[] = [];
      let best = -1;
      inputs.forEach((run, j) => {
        if (this.entries[run].length === 0) {
          heads.push(null);
          return;
        }
        const key = this.tables.key(run, 0);
        heads.push(key);
        if (best < 0 || key < heads[best]!) {
          best = j; // on a tie the earlier, newer run wins
        }
      });
      const [key, value] = this.take(inputs[best], 0);
      for (let j = best + 1; j < inputs.length; j++) {
        if (heads[j] === key) {
          this.take(inputs[j], 0); // an older version of the same key: superseded
        }
      }
      if (value !== null || !bottom) {
        this.add(out, key, value);
      } else {
        this.t.note(`The tombstone for ${key} has nothing older below it left to hide: drop it`);
      }
    }
  }

  /** The newest value of a key, or null if it was deleted or never written. */
  get(key: number): number | null {
    this.t.set('looking up', key);
    this.t.set('runs searched', 0);
    const memtable = this.entries[0];
    for (let i = 0; i < memtable.length; i++) {
      if (this.tables.key(0, i) === key) {
        return this.answer(key, memtable[i][1], 'memtable');
      }
    }
    let searched = 0;
    for (let level = 0; level < LEVELS; level++) {
      for (const run of this.levels[level]) {
        this.tables.probe(run);
        searched += 1;
        this.t.set('runs searched', searched);
        let lo = 0;
        let hi = this.entries[run].length - 1;
        while (lo <= hi) {
          const mid = Math.floor((lo + hi) / 2);
          const found = this.tables.key(run, mid);
          if (found === key) {
            return this.answer(key, this.entries[run][mid][1], `sst ${run}`);
          }
          if (found < key) {
            lo = mid + 1;
          } else {
            hi = mid - 1;
          }
        }
      }
    }
    this.t.set('result', 'not found');
    return null;
  }

  /** The first match is the newest version: report it and search no further. */
  private answer(key: number, value: number | null, where: string): number | null {
    if (value === null) {
      this.t.set('result', `deleted, in ${where}`);
      this.t.note(`A tombstone for ${key} in ${where}: the key is deleted, whatever older runs hold`);
    } else {
      this.t.set('result', `${value}, in ${where}`);
    }
    return value;
  }

  /** Which tables make up each level, newest first: what a lookup reads to know where to search. */
  showLevels(): void {
    const shown: string[] = [];
    for (let level = 0; level < LEVELS; level++) {
      shown.push(`L${level}: ` + (this.levels[level].map((run) => `sst ${run}`).join(', ') || '-'));
    }
    this.t.set('levels', shown.join('  '));
  }

  /** Every live key and its newest value, as a lookup would see them. Untraced. */
  contents(): Map<number, number> {
    const seen = new Map<number, number | null>();
    for (const table of [0, ...this.levels.flat()]) {
      for (const [key, value] of this.entries[table]) {
        if (!seen.has(key)) {
          seen.set(key, value);
        }
      }
    }
    const live = new Map<number, number>();
    for (const [key, value] of [...seen.entries()].sort((a, b) => a[0] - b[0])) {
      if (value !== null) {
        live.set(key, value);
      }
    }
    return live;
  }
}

type Operation = ['put', number, number] | ['delete', number] | ['get', number];

export function run(
  input: { memtable: number; level0_runs: number; level1_size: number; operations: Operation[] },
  t: Tracer,
): void {
  const tree = new LsmTree(t, input.memtable, input.level0_runs, input.level1_size);
  tree.showLevels();
  for (const step of input.operations) {
    if (step[0] === 'put') {
      tree.write(step[1], step[2]);
    } else if (step[0] === 'delete') {
      tree.write(step[1], null);
    } else if (step[0] === 'get') {
      tree.get(step[1]);
    }
  }
}
