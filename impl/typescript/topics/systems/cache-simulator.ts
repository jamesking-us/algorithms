// A CPU cache: memory is read in blocks of a few words, and the cache keeps a few blocks close to the
// processor. An address splits into a tag, a set index and an offset: the block may only go into the lines of
// its set, and when they are all taken the line least recently used is replaced. The same addresses run
// through a direct-mapped cache (one line per set), set-associative caches and a fully associative one, and
// every miss is classified: compulsory (the block was never read before), capacity (even the fully
// associative cache had evicted it) or conflict (only the set it maps to was too small).
import type { Tracer } from '#algoviz';

const HITS = 0; // columns of the misses table
const COMPULSORY = 1;
const CAPACITY = 2;
const CONFLICT = 3;
const STATES = ['done', 'frontier', 'target', 'rejected']; // how each outcome is marked
const TAG = 0; // columns of the cache table
const WORDS = 1;
const USED = 2;

/** `lines` lines of `block` words, grouped into sets of `ways` lines. A block may only go into the set
 * numbered (block number mod sets); within the set a miss replaces the line least recently used. */
class Cache {
  private readonly ways: number;
  private readonly sets: number;
  private readonly block: number;
  private readonly tag: number[]; // line w of set s is line s * ways + w; -1 while it holds nothing
  private readonly used: number[]; // when each line was last used

  constructor(lines: number, ways: number, block: number) {
    this.ways = ways;
    this.sets = Math.floor(lines / ways);
    this.block = block;
    this.tag = new Array<number>(lines).fill(-1);
    this.used = new Array<number>(lines).fill(-1);
  }

  /** The address as [tag, set index, offset within the block]. */
  split(address: number): [number, number, number] {
    const number = Math.floor(address / this.block);
    return [Math.floor(number / this.sets), number % this.sets, address % this.block];
  }

  /** Read the word at `address` at time `now`. Returns whether it hit, the line that holds its block
   * now, and the tag that line held before (-1 if it was empty or the access hit). */
  access(address: number, now: number): [boolean, number, number] {
    const [tag, index] = this.split(address);
    const first = index * this.ways;
    let victim = first;
    for (let line = first; line < first + this.ways; line++) {
      if (this.tag[line] === tag) {
        this.used[line] = now;
        return [true, line, -1];
      }
      if (this.used[line] < this.used[victim]) {
        victim = line; // an empty line has never been used, so it goes first
      }
    }
    const evicted = this.tag[victim];
    this.tag[victim] = tag;
    this.used[victim] = now;
    return [false, victim, evicted];
  }
}

function lineNames(lines: number, ways: number): string[] {
  const sets = Math.floor(lines / ways);
  if (ways === 1) {
    return Array.from({ length: sets }, (_, s) => `set ${s}`);
  }
  if (sets === 1) {
    return Array.from({ length: ways }, (_, w) => `way ${w}`);
  }
  const names: string[] = [];
  for (let s = 0; s < sets; s++) {
    for (let w = 0; w < ways; w++) {
      names.push(`set ${s} way ${w}`);
    }
  }
  return names;
}

export function run(input: { block: number; lines: number; ways: number; addresses: number[] }, t: Tracer): void {
  t.legend('done', 'Hit');
  t.legend('frontier', 'Compulsory miss');
  t.legend('target', 'Capacity miss');
  t.legend('rejected', 'Conflict miss');
  const block = input.block;
  const lines = input.lines;
  const addresses = input.addresses;
  const associativity = [1];
  while (associativity[associativity.length - 1] < lines) {
    associativity.push(associativity[associativity.length - 1] * 2);
  }
  const names = associativity.map((ways) => (ways === 1 ? 'direct-mapped' : `${ways}-way`));
  const caches = associativity.map((ways) => new Cache(lines, ways, block));
  const shown = associativity.indexOf(input.ways); // the cache drawn line by line
  // the blocks the program touches
  const blocks = [...new Set(addresses.map((address) => Math.floor(address / block)))].sort((a, b) => a - b);
  const memory = t.table(
    'memory',
    blocks.map((b) => `block ${b}`),
    Array.from({ length: block }, (_, k) => `+${k}`),
  );
  blocks.forEach((number, row) => {
    for (let k = 0; k < block; k++) {
      memory.set(row, k, number * block + k);
    }
  });
  const table = t.table('cache', lineNames(lines, input.ways), ['tag', 'words', 'last use']);
  const counts = t.table('misses', names, ['hits', 'compulsory', 'capacity', 'conflict']);
  const tally = caches.map(() => [0, 0, 0, 0]);
  for (let row = 0; row < caches.length; row++) {
    for (let column = 0; column < 4; column++) {
      counts.set(row, column, 0);
    }
  }
  const seen = new Set<number>(); // blocks read at least once
  const explained = [false, false, false, false];
  addresses.forEach((address, now) => {
    const [tag, index, offset] = caches[shown].split(address);
    t.set('address', `${address} = tag ${tag}, set ${index}, offset ${offset}`);
    const number = Math.floor(address / block);
    const firstTime = !seen.has(number);
    seen.add(number);
    const results = caches.map((cache) => cache.access(address, now));
    const held = results[results.length - 1][0]; // did the fully associative cache, the last, still hold the block?
    const kinds: number[] = [];
    results.forEach(([hit], row) => {
      let kind: number;
      if (hit) {
        kind = HITS;
      } else if (firstTime) {
        kind = COMPULSORY;
      } else if (!held) {
        kind = CAPACITY;
      } else {
        kind = CONFLICT;
      }
      kinds.push(kind);
      tally[row][kind] += 1;
      counts.set(row, kind, tally[row][kind]);
    });
    const [hit, line, evicted] = results[shown];
    const kind = kinds[shown];
    if (!hit) {
      table.set(line, TAG, tag);
      table.setText(line, WORDS, `${number * block}-${number * block + block - 1}`);
    }
    table.set(line, USED, now);
    table.mark(line, TAG, STATES[kind]);
    memory.mark(blocks.indexOf(number), offset, STATES[kind]);
    if (kind !== HITS && !explained[kind]) {
      explained[kind] = true;
      if (kind === COMPULSORY) {
        t.note(
          `Block ${number} has never been read: a compulsory miss brings in all ${block} words, ` +
            `${number * block} to ${number * block + block - 1}`,
        );
      } else if (kind === CAPACITY) {
        t.note(
          `Block ${number} was read before and evicted: even a fully associative cache of ${lines} ` +
            'lines would have lost it. A capacity miss',
        );
      } else {
        t.note(
          `Block ${number} was pushed out of set ${index} by other blocks that map to it, though a fully ` +
            `associative cache of the same size still holds it: a conflict miss. It replaces tag ${evicted}`,
        );
      }
    }
  });
  const summary = names.map((name, row) => `${name} ${tally[row][HITS]}`).join(', ');
  t.note(`Hits out of ${addresses.length}: ${summary}`);
}
