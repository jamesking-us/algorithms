// A sparse set: a set of small integers kept in two arrays that need no initialising, with
// constant-time insert, remove, membership test and clear.
import { Prng, type TracedArray, type Tracer } from '#algoviz';

/**
 * A set of integers from 0 to universe - 1.
 *
 * `dense[0..n-1]` lists the members in no particular order, and `sparse[x]` says where x
 * is in `dense`. Neither array is ever cleared: x is a member exactly when the two agree,
 * sparse[x] < n and dense[sparse[x]] == x, whatever else the arrays hold.
 */
export class SparseSet {
  private readonly t: Tracer;
  private readonly dense: TracedArray;
  private readonly sparse: TracedArray;
  private n = 0;

  constructor(t: Tracer, universe: number, prng: Prng) {
    this.t = t;
    // Fresh memory holds whatever was there before: stand-in garbage from the generator.
    const dense: number[] = [];
    for (let k = 0; k < universe; k++) {
      dense.push(prng.nextInt(universe));
    }
    const sparse: number[] = [];
    for (let k = 0; k < universe; k++) {
      sparse.push(prng.nextInt(universe));
    }
    this.dense = t.array('dense', dense);
    this.sparse = t.array('sparse', sparse);
    this.dense.extent(this.n, universe);
    t.set('n', this.n);
  }

  /** Where x is in dense, or -1. The cross-check that makes garbage harmless. */
  private find(x: number): number {
    this.sparse.pointer('x', x);
    const i = this.sparse.get(x);
    if (i >= this.n) {
      this.t.set('check', `sparse[${x}] = ${i}, not below n = ${this.n}: not a member`);
      return -1;
    }
    this.dense.pointer('i', i);
    const member = this.dense.get(i);
    if (member !== x) {
      this.t.set('check', `sparse[${x}] = ${i} < ${this.n}, but dense[${i}] = ${member}, not ${x}: not a member`);
      return -1;
    }
    this.t.set('check', `sparse[${x}] = ${i} < ${this.n} and dense[${i}] = ${x}: a member`);
    return i;
  }

  private done(): void {
    this.sparse.pointer('x', -1);
    this.dense.pointer('i', -1);
  }

  contains(x: number): boolean {
    const found = this.find(x);
    this.done();
    return found !== -1;
  }

  /** Add x at the end of dense. Returns false if it was already a member. */
  insert(x: number): boolean {
    if (this.find(x) !== -1) {
      this.done();
      return false;
    }
    this.dense.set(this.n, x);
    this.sparse.set(x, this.n);
    this.n += 1;
    this.dense.extent(this.n, this.dense.size());
    this.t.set('n', this.n);
    this.done();
    return true;
  }

  /** Move the last member into x's place in dense. Returns false if x was not a member. */
  remove(x: number): boolean {
    const i = this.find(x);
    if (i === -1) {
      this.done();
      return false;
    }
    const last = this.dense.get(this.n - 1);
    this.dense.set(i, last);
    this.sparse.set(last, i);
    this.n -= 1;
    this.dense.extent(this.n, this.dense.size());
    this.t.set('n', this.n);
    this.done();
    return true;
  }

  /** Empty the set in one step: nothing is erased, n just goes back to 0. */
  clear(): void {
    this.n = 0;
    this.dense.extent(this.n, this.dense.size());
    this.t.set('n', this.n);
    this.t.set('check', null);
  }

  /** The members in the order dense holds them: a walk over n entries, not the universe. */
  members(): number[] {
    const found: number[] = [];
    for (let i = 0; i < this.n; i++) {
      found.push(this.dense.get(i));
      this.t.set('members', found.map((x) => String(x)).join(' '));
    }
    return found;
  }

  /** The members, untraced. */
  toArray(): number[] {
    const members: number[] = [];
    for (let i = 0; i < this.n; i++) {
      members.push(this.dense.peek(i));
    }
    return members;
  }
}

interface Input {
  universe: number;
  seed: number;
  operations: [string, ...number[]][];
}

export function run(input: Input, t: Tracer): void {
  const items = new SparseSet(t, input.universe, new Prng(input.seed));
  for (const operation of input.operations) {
    const name = operation[0];
    if (name === 'insert') {
      items.insert(operation[1]);
    } else if (name === 'remove') {
      items.remove(operation[1]);
    } else if (name === 'contains') {
      items.contains(operation[1]);
    } else if (name === 'clear') {
      items.clear();
    } else if (name === 'members') {
      items.members();
    }
  }
}
