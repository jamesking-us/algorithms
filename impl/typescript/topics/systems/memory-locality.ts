// The same values added up twice: once from an array, once from a linked list. Both walks visit every value
// once, so both are O(n). Memory is read through a small cache that fetches a whole line of neighbouring words at
// a time and gives up the line least recently used. The array's values are neighbours, so one fetch serves
// several of them. A list node can be anywhere, and it also holds the address of the next node, so the list may
// need a fetch for every node. How many depends on where the nodes are, which the input decides.
import type { TracedGrid, TracedPlot, Tracer } from '#algoviz';

const VALUE = 0; // the first two words of a node; any others are never read here
const NEXT = 1;
const END = -1; // the next address of the last node
const WORDS = 0; // columns of the cache table
const USED = 1;

/** A word as a number, and how to show it. */
type Word = [number, string];

/** The words the walks can read, and a fully associative cache of `capacity` lines of `line` words in front. */
class Memory {
  reads = 0;
  hits = 0;
  misses = 0;
  private readonly t: Tracer;
  private readonly contents: Map<number, Word>; // address -> the word
  private readonly line: number;
  private readonly numbers: number[]; // the lines that hold anything
  private readonly grid: TracedGrid;
  private readonly table: TracedGrid;
  private readonly touched = new Set<number>(); // addresses that already have a mark
  private readonly explained = new Set<string>();
  private readonly held: number[]; // the line in each slot, -1 while it is empty
  private readonly used: number[]; // the read that last used each slot

  constructor(contents: Map<number, Word>, line: number, capacity: number, t: Tracer) {
    this.t = t;
    this.contents = contents;
    this.line = line;
    const addresses = [...contents.keys()].sort((a, b) => a - b);
    this.numbers = [...new Set(addresses.map((address) => Math.floor(address / line)))];
    this.grid = t.table(
      'memory',
      this.numbers.map((n) => this.span(n)),
      Array.from({ length: line }, (_, k) => `+${k}`),
    );
    for (const address of addresses) {
      this.grid.setText(this.numbers.indexOf(Math.floor(address / line)), address % line, contents.get(address)![1]);
    }
    this.table = t.table('cache', Array.from({ length: capacity }, (_, s) => `slot ${s}`), ['words', 'last use']);
    this.held = new Array<number>(capacity).fill(-1);
    this.used = new Array<number>(capacity).fill(-1);
  }

  private span(number: number): string {
    return `${number * this.line}-${number * this.line + this.line - 1}`;
  }

  /** Begin a walk with an empty cache and the counters at zero. */
  start(): void {
    for (let slot = 0; slot < this.held.length; slot++) {
      if (this.held[slot] !== -1) {
        this.held[slot] = -1;
        this.used[slot] = -1;
        this.table.clear(slot, WORDS);
        this.table.clear(slot, USED);
        this.table.mark(slot, WORDS, 'idle');
      }
    }
    this.reads = 0;
    this.hits = 0;
    this.misses = 0;
    this.t.set('reads', 0);
    this.t.set('hits', 0);
    this.t.set('misses', 0);
  }

  /** Say something the first time it happens. */
  private explain(topic: string, text: string): void {
    if (!this.explained.has(topic)) {
      this.explained.add(topic);
      this.t.note(text);
    }
  }

  /** Read one word, through the cache. */
  read(address: number): number {
    const number = Math.floor(address / this.line);
    const row = this.numbers.indexOf(number);
    this.grid.get(row, address % this.line);
    this.reads += 1;
    this.t.set('reads', this.reads);
    this.touched.add(address);
    let slot = this.held.indexOf(number);
    let state: string;
    if (slot >= 0) {
      state = 'done';
      this.hits += 1;
      this.t.set('hits', this.hits);
      this.grid.mark(row, address % this.line, state);
      this.explain('hit', `Word ${address} is already in the cache: a hit, with no trip to memory`);
    } else {
      state = 'frontier';
      this.misses += 1;
      this.t.set('misses', this.misses);
      this.grid.mark(row, address % this.line, state);
      this.explain(
        'miss',
        `Word ${address} is not in the cache: a miss. Memory answers with the whole line, words ${this.span(number)}`,
      );
      slot = this.fetch(number, row);
    }
    this.used[slot] = this.reads;
    this.table.set(slot, USED, this.reads);
    this.table.mark(slot, WORDS, state);
    return this.contents.get(address)![0];
  }

  /** Bring a line into the slot least recently used. Returns the slot. */
  private fetch(number: number, row: number): number {
    const slot = this.used.indexOf(Math.min(...this.used)); // an empty slot has never been used, so it goes first
    if (this.held[slot] !== -1) {
      this.explain(
        'full',
        `The cache is full: words ${this.span(this.held[slot])}, the least recently used, ` +
          `make room for ${this.span(number)}`,
      );
    }
    this.held[slot] = number;
    this.table.setText(slot, WORDS, this.span(number));
    for (let k = 0; k < this.line; k++) {
      const neighbour = number * this.line + k;
      if (!this.touched.has(neighbour)) {
        this.touched.add(neighbour);
        this.grid.mark(row, k, 'visited');
      }
    }
    return slot;
  }
}

/** Element i is at start + i, so the address needs no reading. */
function sumArray(memory: Memory, start: number, size: number, chart: TracedPlot, t: Tracer): number {
  let total = 0;
  t.set('sum', total);
  for (let i = 0; i < size; i++) {
    t.set('address', start + i);
    total += memory.read(start + i);
    t.set('sum', total);
    chart.add('array', i + 1, memory.misses);
  }
  return total;
}

/** Each node must be read to learn where the next one is. */
function sumList(memory: Memory, head: number, chart: TracedPlot, t: Tracer): number {
  let total = 0;
  t.set('sum', total);
  let visited = 0;
  let node = head;
  while (node !== END) {
    t.set('address', node);
    total += memory.read(node + VALUE);
    t.set('sum', total);
    node = memory.read(node + NEXT);
    visited += 1;
    chart.add('linked list', visited, memory.misses);
  }
  return total;
}

/** The array from address 0, and node k of the list at address nodes[k]. */
function layOut(values: number[], nodes: number[], nodeWords: number): Map<number, Word> {
  const contents = new Map<number, Word>();
  values.forEach((value, k) => {
    const after = k + 1 < nodes.length ? nodes[k + 1] : END;
    contents.set(k, [value, `${value}`]);
    contents.set(nodes[k] + VALUE, [value, `${value}`]);
    contents.set(nodes[k] + NEXT, [after, after === END ? 'end' : `→${after}`]);
    for (let extra = 2; extra < nodeWords; extra++) {
      contents.set(nodes[k] + extra, [0, 'other']);
    }
  });
  return contents;
}

export function run(
  input: { values: number[]; line: number; lines: number; node_words: number; nodes: number[] },
  t: Tracer,
): void {
  t.legend('done', 'Hit');
  t.legend('frontier', 'Miss');
  t.legend('visited', 'Came with the line');
  const { values, nodes, line } = input;
  const nodeWords = input.node_words;
  const size = values.length;
  const memory = new Memory(layOut(values, nodes, nodeWords), line, input.lines, t);
  const chart = t.plot('misses so far', ['array', 'linked list'], 'elements visited', 'misses');
  chart.add('array', 0, 0);
  chart.add('linked list', 0, 0);
  memory.start();
  t.note(
    `Each row of memory is one line: ${line} words that are fetched together, named by their addresses. ` +
      `First the array: ${size} values side by side from address 0`,
  );
  const arraySum = sumArray(memory, 0, size, chart, t);
  const arrayReads = memory.reads;
  const arrayMisses = memory.misses;
  memory.start();
  const unread = nodeWords > 2 ? ', and the walk does not need the rest' : '';
  t.note(
    `Now the linked list, with the cache empty again: the same ${size} values in nodes of ${nodeWords} words. ` +
      `The first word is the value, the second is the address of the next node${unread}. ` +
      `The first node is at ${nodes[0]}`,
  );
  const listSum = sumList(memory, nodes[0], chart, t);
  t.note(
    `Array: sum ${arraySum}, reads ${arrayReads}, misses ${arrayMisses}. ` +
      `Linked list: sum ${listSum}, reads ${memory.reads}, misses ${memory.misses}`,
  );
}
