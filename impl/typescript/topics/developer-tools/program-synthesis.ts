// Program synthesis by example: find an expression that maps every example input to its wanted output
// by enumerating expressions from the smallest up. Each new expression is built from two already kept
// and is judged by its outputs on the examples; one that behaves like an expression already kept is
// dropped, so that only one representative of each behaviour is ever built upon.
import type { TracedGrid, Tracer } from '#algoviz';

function apply(op: string, a: number, b: number): number {
  if (op === '+') {
    return a + b;
  }
  if (op === '-') {
    return a - b;
  }
  if (op === '*') {
    return a * b;
  }
  if (op === 'max') {
    return a > b ? a : b;
  }
  throw new Error(`unknown operator: ${op}`);
}

function sameValues(a: number[], b: number[]): boolean {
  return a.length === b.length && a.every((x, i) => x === b[i]);
}

/** An input, a constant, or an operator applied to two smaller expressions of the bank. */
class Expression {
  text: string;
  size: number; // the number of inputs, constants and operators in it
  values: number[]; // its output on each example: its behaviour
  op: string;
  left: number; // positions in the bank
  right: number;
  argument: number; // which input it is, if it is one
  constant: number;
  row = -1; // its row in the table, if it is shown

  constructor(text: string, size: number, values: number[], op: string = '', left: number = -1, right: number = -1,
    argument: number = -1, constant: number = 0) {
    this.text = text;
    this.size = size;
    this.values = values;
    this.op = op;
    this.left = left;
    this.right = right;
    this.argument = argument;
    this.constant = constant;
  }
}

interface Example {
  args: number[];
  want: number;
}

interface Input {
  inputs: string[];
  constants: number[];
  operators: string[];
  examples: Example[];
  prune: boolean;
  detail_size: number;
  max_candidates: number;
  held_out: Example[];
  max_size: number;
}

class Synthesiser {
  t: Tracer;
  names: string[];
  constants: number[];
  operators: string[];
  examples: Example[];
  wanted: number[];
  prune: boolean;
  detailSize: number;
  maxCandidates: number;
  capped = false;
  bank: Expression[] = [];
  sized: number[][] = []; // sized[s] lists the bank positions of the expressions of size s
  tried = 0;
  table: TracedGrid;
  sizes: TracedGrid;

  constructor(input: Input, t: Tracer) {
    this.t = t;
    this.names = input.inputs;
    this.constants = input.constants;
    this.operators = input.operators;
    this.examples = input.examples;
    this.wanted = this.examples.map((example) => example.want);
    this.prune = input.prune;
    this.detailSize = input.detail_size;
    this.maxCandidates = input.max_candidates;
    const labels = this.examples.map((example) => this.label(example.args));
    this.table = t.table('bank', [], labels);
    this.sizes = t.table('sizes', [], ['tried', 'kept']);
    const row = this.table.addRow('wanted');
    for (const [k, value] of this.wanted.entries()) {
      this.table.set(row, k, value);
      this.table.mark(row, k, 'target');
    }
  }

  label(args: number[]): string {
    return this.names.map((name, k) => `${name}=${args[k]}`).join(', ');
  }

  bracketed(e: Expression): string {
    return e.size === 1 || e.op === 'max' ? e.text : `(${e.text})`;
  }

  combine(op: string, left: number, right: number): Expression {
    const a = this.bank[left];
    const b = this.bank[right];
    const values = this.examples.map((_, k) => apply(op, a.values[k], b.values[k]));
    let text: string;
    if (op === 'max') {
      text = `max(${a.text}, ${b.text})`;
    } else {
      text = `${this.bracketed(a)} ${op} ${this.bracketed(b)}`;
    }
    return new Expression(text, a.size + b.size + 1, values, op, left, right);
  }

  /** The position of a kept expression with exactly these outputs, or -1. */
  twin(values: number[]): number {
    for (const [position, kept] of this.bank.entries()) {
      if (sameValues(kept.values, values)) {
        return position;
      }
    }
    return -1;
  }

  /** Give an expression a row in the table: its output on each example. */
  show(e: Expression): void {
    e.row = this.table.addRow(e.text);
    for (const [k, value] of e.values.entries()) {
      this.table.set(e.row, k, value);
      if (value === this.wanted[k]) {
        this.table.mark(e.row, k, 'done');
      }
    }
  }

  /** Judge one candidate by its behaviour: drop it if a kept expression already behaves the same,
   * otherwise keep it. Returns whether it is the program wanted. */
  consider(e: Expression, detailed: boolean): boolean {
    this.tried += 1;
    const same = this.prune ? this.twin(e.values) : -1;
    if (same !== -1) {
      if (detailed) {
        this.t.set('candidate', `${e.text} behaves like ${this.bank[same].text}: dropped`);
        if (this.bank[same].row !== -1) {
          this.table.get(this.bank[same].row, 0);
        }
      }
      return false;
    }
    this.bank.push(e);
    this.sized[e.size].push(this.bank.length - 1);
    if (detailed) {
      this.t.set('candidate', `${e.text}: kept`);
      this.show(e);
    }
    return sameValues(e.values, this.wanted);
  }

  /** Build and judge every candidate of one size, in a fixed order, stopping at the program wanted
   * (returns true) or at the limit on candidates (sets `capped`). */
  grow(size: number, detailed: boolean): boolean {
    if (size === 1) {
      for (const [k, name] of this.names.entries()) {
        const values = this.examples.map((example) => example.args[k]);
        if (this.consider(new Expression(name, 1, values, '', -1, -1, k), detailed)) {
          return true;
        }
      }
      for (const constant of this.constants) {
        const values = new Array<number>(this.examples.length).fill(constant);
        if (this.consider(new Expression(String(constant), 1, values, '', -1, -1, -1, constant), detailed)) {
          return true;
        }
      }
      return false;
    }
    for (let leftSize = 1; leftSize < size - 1; leftSize += 2) { // the sizes of the two parts add up to one less
      for (const left of this.sized[leftSize]) {
        for (const right of this.sized[size - 1 - leftSize]) {
          for (const op of this.operators) {
            if (this.tried === this.maxCandidates) {
              this.capped = true;
              return false;
            }
            if (this.consider(this.combine(op, left, right), detailed)) {
              return true;
            }
          }
        }
      }
    }
    return false;
  }

  /** Grow expressions by size until one produces every wanted output. Returns its position in the
   * bank, or -1 if the size limit or the limit on candidates is reached first. */
  search(maxSize: number): number {
    const t = this.t;
    this.sized = [];
    for (let s = 0; s < maxSize + 1; s++) {
      this.sized.push([]);
    }
    for (let size = 1; size < maxSize + 1; size += 2) { // a binary operator joins two odd sizes into an odd size
      const row = this.sizes.addRow(`size ${size}`);
      const triedBefore = this.tried;
      const keptBefore = this.bank.length;
      const found = this.grow(size, size <= this.detailSize);
      this.sizes.set(row, 0, this.tried - triedBefore);
      this.sizes.set(row, 1, this.bank.length - keptBefore);
      t.set('tried', this.tried);
      t.set('kept', this.bank.length);
      if (found) {
        return this.bank.length - 1;
      }
      if (this.capped) {
        t.note(`Stopped at the limit of ${this.tried} candidates, part of the way through size ${size}`);
        return -1;
      }
      if (size === this.detailSize && size < maxSize) {
        t.note('Larger sizes are built the same way: from here on only their counts are shown');
      }
    }
    t.note(`No expression of size ${maxSize} or less fits the examples`);
    return -1;
  }

  /** Run a kept expression on inputs it was not built from. */
  value(position: number, args: number[]): number {
    const e = this.bank[position];
    if (e.argument !== -1) {
      return args[e.argument];
    }
    if (e.op === '') {
      return e.constant;
    }
    return apply(e.op, this.value(e.left, args), this.value(e.right, args));
  }
}

/** Search for a program, then run it on the held-out examples. Returns the search and the bank
 * position of the program found, or -1. */
function synthesise(input: Input, t: Tracer): [Synthesiser, number] {
  t.legend('target', 'Wanted');
  t.legend('done', 'Matches');
  t.legend('path', 'Found');
  t.legend('frontier', 'Wrong');
  const search = new Synthesiser(input, t);
  const heldOut = input.held_out;
  const labels = search.examples.map((example) => search.label(example.args));
  labels.push(...heldOut.map((example) => `held out: ${search.label(example.args)}`));
  const check = t.table('examples', labels, ['want', 'got']);
  const all = [...search.examples, ...heldOut];
  for (const [k, example] of all.entries()) {
    check.set(k, 0, example.want);
  }
  const found = search.search(input.max_size);
  t.set('candidate', null);
  if (found === -1) {
    return [search, found];
  }
  const program = search.bank[found];
  if (program.row === -1) {
    search.show(program);
  }
  for (let k = 0; k < search.examples.length; k++) {
    search.table.mark(program.row, k, 'path');
  }
  t.note(`${program.text} gives the wanted output on every example, and nothing smaller does`);
  let wrong = 0;
  for (const [k, example] of all.entries()) {
    const got = search.value(found, example.args);
    check.set(k, 1, got);
    check.mark(k, 1, got === example.want ? 'done' : 'frontier');
    if (got !== example.want) {
      wrong += 1;
    }
  }
  if (wrong > 0) {
    t.note(`But it is wrong on ${wrong} of the ${heldOut.length} held-out examples: `
      + 'it fits what it was shown, and that was not enough to pin the intended program down');
  } else if (heldOut.length > 0) {
    t.note(`It is right on the ${heldOut.length} held-out examples as well`);
  }
  return [search, found];
}

export function run(input: Input, t: Tracer): void {
  synthesise(input, t);
}
