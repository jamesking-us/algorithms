// The arena: runs topics' TypeScript in the reader's browser on inputs made to order, for races and
// for growth plots. The groups of topics that take the same input, the shapes of input and the ways
// of counting are those of the complexity lab (`catalog/lab.json`), which `arena.json` brings here.

import { Prng } from '../../../../impl/typescript/algoviz/index.ts';
import type { CountResult } from '../../../player/src/ts-record';
import { runTypeScript } from '../../../player/src/typescript';
import type { Bundle } from '../../../player/src/trace';

export interface Named { id: string; title: string }

export interface Measure extends Named {
  /** What each trace operation weighs. Operations left out weigh nothing. */
  ops: Record<string, number>;
}

/** One experiment of `catalog/lab.json`. */
export interface GroupSpec {
  id: string;
  title: string;
  about: string;
  generator: string;
  sizes: number[];
  trials: number;
  shapes: Named[];
  measures: Measure[];
  topics: string[];
  shown: string[];
  /** Fixed fields added to one topic's inputs. */
  extra?: Record<string, Record<string, unknown>>;
  /** Other letters in the topics' complexities that grow in step with n here, each with what it stands for. */
  with_n?: Record<string, string>;
  /** What a topic's stated complexity is the cost of one of, when a run does n of them. */
  repeated?: string;
}

export interface Contestant extends Named {
  complexity: Record<string, string>;
  source: string;
}

/** A group with everything needed to run its topics. */
export interface Group extends Omit<GroupSpec, 'topics'> {
  topics: Contestant[];
}

// -- inputs ---------------------------------------------------------------------------
//
// These are the generators of tools/lab.py, and must make the same input from the same size, shape
// and seed: web/site/test/arena.test.ts compares the counts. Change both together.

type Generator = (n: number, shape: string, prng: Prng) => Record<string, unknown>;

const GENERATORS: Record<string, Generator> = {
  values(n, shape, prng) {
    if (shape === 'few-distinct') return { values: Array.from({ length: n }, () => 10 * (1 + prng.nextInt(4))) };
    let data = Array.from({ length: n }, () => prng.nextInt(4 * n));
    const sort = (values: number[]) => values.sort((a, b) => a - b);
    if (shape === 'sorted') sort(data);
    else if (shape === 'reversed') sort(data).reverse();
    else if (shape === 'nearly-sorted') {
      sort(data);
      for (let k = Math.max(1, Math.floor(n / 8)); k > 0; k--) {
        const i = prng.nextInt(n - 1);
        [data[i], data[i + 1]] = [data[i + 1], data[i]];
      }
    } else if (shape === 'smallest-last') {
      sort(data);
      data.push(data.shift()!);
    } else if (shape === 'four-runs') {
      const run = Math.ceil(n / 4);
      data = [0, 1, 2, 3].flatMap((k) => sort(data.slice(k * run, (k + 1) * run)));
    } else if (shape === 'organ-pipe') {
      sort(data);
      data = [...data.filter((_, i) => i % 2 === 0), ...data.filter((_, i) => i % 2 === 1).reverse()];
    }
    return { values: data };
  },

  search(n, shape, prng) {
    const keys = Array.from({ length: n }, (_, i) => (shape.startsWith('bunched') ? 2 * i * i + 1 : 4 * i + 1 + 2 * prng.nextInt(2)));
    const target = keys[prng.nextInt(n)] + (shape.endsWith('absent') ? 1 : 0);
    return { values: keys, target };
  },

  inserts(n, shape, prng) {
    const keys = Array.from({ length: n }, (_, i) => i + 1);
    if (shape === 'random') prng.shuffle(keys);
    return { seed: 1 + prng.nextInt(1000), operations: keys.map((key) => ['insert', key]) };
  },

  match(n, shape, prng) {
    const m = Math.max(2, Math.floor(n / 4));
    if (shape === 'last-differs') return { text: 'A'.repeat(n), pattern: `${'A'.repeat(m - 1)}B` };
    if (shape === 'first-differs') return { text: 'A'.repeat(n), pattern: `B${'A'.repeat(m - 1)}` };
    if (shape === 'all-same') return { text: 'A'.repeat(n), pattern: 'A'.repeat(m) };
    const letters = (count: number, from: string) => Array.from({ length: count }, () => from[prng.nextInt(from.length)]).join('');
    const text = letters(n, 'ACGT');
    if (shape === 'strangers') return { text, pattern: letters(m, 'WXYZ') };
    const start = prng.nextInt(n - m + 1);
    return { text, pattern: text.slice(start, start + m) };
  },
};

/** The input of size n and a given shape that a seed makes for one topic of a group. */
export function inputFor(group: Pick<GroupSpec, 'generator' | 'extra'>, topic: string, n: number, shape: string, seed: number): Record<string, unknown> {
  return { ...GENERATORS[group.generator](n, shape, new Prng(seed)), ...group.extra?.[topic] };
}

/** The inputs the lab measures a size on: the same for every topic of the group. */
export function trialsFor(group: Pick<GroupSpec, 'generator' | 'extra' | 'trials'>, topic: string, n: number, shape: string): Record<string, unknown>[] {
  return Array.from({ length: group.trials }, (_, trial) => inputFor(group, topic, n, shape, 1000 * n + trial));
}

/** What a count of operations comes to in one measure. */
export function weigh(counted: Record<string, number>, measure: Pick<Measure, 'ops'>): number {
  return Object.entries(measure.ops).reduce((sum, [op, weight]) => sum + weight * (counted[op] ?? 0), 0);
}

// -- the clock of a race ----------------------------------------------------------------

/** The work a recording has done after each of its steps, from 0 before the first: annotations add nothing. */
export function workDone(events: readonly { op: string }[], measure: Pick<Measure, 'ops'>): number[] {
  const work = [0];
  for (const { op } of events) work.push(work[work.length - 1] + (measure.ops[op] ?? 0));
  return work;
}

/**
 * The step to show when `clock` operations have been done: the last step reached by then, so that
 * the annotations after an operation are shown with it. At the recording's own total that is its end.
 */
export function stepAt(work: readonly number[], clock: number): number {
  let [low, high] = [0, work.length - 1];
  while (low < high) {
    const middle = Math.ceil((low + high) / 2);
    if (work[middle] <= clock) low = middle;
    else high = middle - 1;
  }
  return low;
}

export interface Standing {
  /** The lane, by its place in the list given. */
  lane: number;
  /** 1 for the leader. Lanes level with one another share a place, and the next one is as far down as it would have been. */
  place: number;
  done: number;
  total: number;
  finished: boolean;
}

/**
 * The leaderboard at one moment, best first. `totals` holds the work in each lane's whole run. Every
 * lane has done the same work, so the one ahead is the one with the least left of its own run in
 * proportion, which is the one with the smallest total.
 */
export function standings(totals: readonly number[], clock: number): Standing[] {
  const rows = totals.map((total, lane) => ({ lane, total, done: Math.min(total, clock), finished: clock >= total }));
  // At the start nobody is ahead.
  const ahead = (row: { total: number; finished: boolean }) => (clock > 0 || row.finished ? row.total : Infinity);
  return rows
    .map((row) => ({ ...row, place: 1 + rows.filter((other) => ahead(other) < ahead(row)).length }))
    .sort((a, b) => a.place - b.place || a.lane - b.lane);
}

/** 1st, 2nd, 3rd, 4th. */
export function ordinal(place: number): string {
  const ending = place % 100 >= 11 && place % 100 <= 13 ? 'th' : ['th', 'st', 'nd', 'rd'][place % 10] ?? 'th';
  return `${place}${ending}`;
}

// -- running ------------------------------------------------------------------------------

let loading: Promise<Group[]> | null = null;

/** The groups and the source of every topic in them. `base` is the address of the site's root. */
export function loadGroups(base: string): Promise<Group[]> {
  loading ??= fetch(`${base}arena.json`)
    .then((response) => {
      if (!response.ok) throw new Error(`${response.status} ${response.statusText}`);
      return response.json() as Promise<Group[]>;
    })
    .catch((error) => {
      loading = null;
      throw error;
    });
  return loading;
}

/** Records one topic's run on an input, in a worker. Throws with a message for the reader. */
export async function record(topic: Contestant, data: unknown): Promise<Bundle> {
  const { bundle, error } = await runTypeScript('', { topic: topic.id, data, source: topic.source });
  if (error || !bundle) throw new Error(error ?? 'the run recorded nothing');
  return bundle;
}

/** A count that takes longer than this, in milliseconds, is taken to be one that never ends. */
const PATIENCE = 10000;

/** Counts what topics do on large inputs, in a worker of its own that can be stopped. */
export class Counter {
  private worker: Worker | null = null;
  private abandon: (() => void) | null = null;

  /** The operations of a topic's runs on several inputs, added up. */
  count(topic: Contestant, inputs: unknown[]): Promise<Required<Omit<CountResult, 'error'>>> {
    return new Promise((resolve, reject) => {
      const worker = (this.worker ??= new Worker(new URL('../../../player/src/count-worker.ts', import.meta.url), { type: 'module' }));
      const settle = () => {
        window.clearTimeout(timer);
        this.abandon = null;
      };
      const fail = (message: string) => {
        settle();
        worker.terminate();
        if (this.worker === worker) this.worker = null;
        reject(new Error(message));
      };
      const timer = window.setTimeout(() => fail('Stopped after ten seconds: the run is too long, or it never ends.'), PATIENCE);
      this.abandon = () => fail('Stopped.');
      worker.onerror = () => fail('TypeScript could not be started in this browser.');
      worker.onmessage = ({ data }: MessageEvent<CountResult>) => {
        if (!data.ops) return fail(data.error ?? 'The run failed.');
        settle();
        resolve({ ops: data.ops, events: data.events ?? 0 });
      };
      worker.postMessage({ inputs, source: topic.source });
    });
  }

  /** Give up what is being counted, if anything is. */
  stop(): void {
    this.abandon?.();
  }
}

/** The largest size measured in the browser, and the events in one size's runs past which the next is not tried. */
const LARGEST = 4096;
const PLENTY = 150_000;

/**
 * Whether to go on to size `n` after a size whose runs wrote `events` events. The lab's own sizes are
 * always measured. Counting events and not seconds gives every reader the same sizes.
 */
export function goesOn(group: Pick<GroupSpec, 'sizes'>, n: number, events: number): boolean {
  return n <= group.sizes[group.sizes.length - 1] || (n <= LARGEST && events < PLENTY);
}
