// Dining philosophers: n philosophers sit at a round table with a fork between each pair, and a
// philosopher needs both neighbouring forks to eat. If each picks up the left fork and then waits
// for the right one, all of them can end up holding one fork and waiting for ever: a deadlock.
// Two fixes: take the lower-numbered fork first (resource ordering), or have a waiter who lets at
// most n - 1 philosophers sit down at once. A seeded scheduler runs one philosopher's step at a time.
import { Prng, type GraphSpec, type TracedGraph, type Tracer } from '#algoviz';

const THINKING = 0;
const HUNGRY = 1;
const HAS_FIRST = 2;
const EATING = 3;
const DONE = 4;
const MAX_STEPS = 300; // the scheduler stops here even if some philosopher has not finished

/** Philosopher i is node i of the graph and fork j is node n + j. Fork i lies on philosopher
 * i's left and fork i + 1 (mod n) on the right. */
class Table {
  private readonly g: TracedGraph;
  private readonly n: number;
  private readonly strategy: string;
  private readonly meals: number;
  private readonly prng: Prng;
  private readonly t: Tracer;
  private readonly at: number[];
  private readonly eaten: number[];
  private readonly holder: number[]; // who holds each fork, -1 if it is on the table
  private seated = 0; // for the waiter: how many philosophers are at the table

  constructor(g: TracedGraph, strategy: string, meals: number, seed: number, t: Tracer) {
    this.g = g;
    this.n = Math.floor(g.size() / 2);
    this.strategy = strategy;
    this.meals = meals;
    this.prng = new Prng(seed);
    this.t = t;
    this.at = new Array<number>(this.n).fill(THINKING);
    this.eaten = new Array<number>(this.n).fill(0);
    this.holder = new Array<number>(this.n).fill(-1);
    for (let i = 0; i < this.n; i++) {
      g.setValue(i, 0);
    }
  }

  /** The fork philosopher i picks up first, and the one second. */
  private forks(i: number): [number, number] {
    const left = i;
    const right = (i + 1) % this.n;
    if (this.strategy === 'ordered' && right < left) {
      return [right, left]; // always the lower-numbered fork first
    }
    return [left, right];
  }

  /** The fork philosopher i is waiting for, or -1. */
  private wanted(i: number): number {
    const [first, second] = this.forks(i);
    if (this.at[i] === HUNGRY) {
      return first;
    }
    if (this.at[i] === HAS_FIRST) {
      return second;
    }
    return -1;
  }

  private canMove(i: number): boolean {
    if (this.at[i] === DONE) {
      return false;
    }
    if (this.at[i] === THINKING) {
      return this.strategy !== 'waiter' || this.seated < this.n - 1;
    }
    const fork = this.wanted(i);
    return fork < 0 || this.holder[fork] < 0;
  }

  /** Philosopher i takes one step of: sit down hungry, pick up a fork, pick up the other,
   * finish eating and put both down. */
  private step(i: number): void {
    const g = this.g;
    const n = this.n;
    const [first, second] = this.forks(i);
    if (this.at[i] === THINKING) {
      if (this.strategy === 'waiter') {
        this.seated += 1;
        this.t.set('seated', this.seated);
      }
      this.at[i] = HUNGRY;
      g.markNode(i, 'frontier');
      g.markEdge(i, n + first, 'active');
    } else if (this.at[i] === HUNGRY) {
      this.holder[first] = i;
      g.markEdge(i, n + first, 'path');
      this.at[i] = HAS_FIRST;
      g.markEdge(i, n + second, 'active');
    } else if (this.at[i] === HAS_FIRST) {
      this.holder[second] = i;
      g.markEdge(i, n + second, 'path');
      this.at[i] = EATING;
      g.markNode(i, 'done');
    } else {
      // EATING: finish, and put both forks down
      this.holder[first] = -1;
      this.holder[second] = -1;
      g.markEdge(i, n + first, 'idle');
      g.markEdge(i, n + second, 'idle');
      this.eaten[i] += 1;
      g.setValue(i, this.eaten[i]);
      if (this.strategy === 'waiter') {
        this.seated -= 1;
        this.t.set('seated', this.seated);
      }
      this.at[i] = this.eaten[i] === this.meals ? DONE : THINKING;
      g.markNode(i, this.at[i] === DONE ? 'visited' : 'idle');
    }
  }

  /** Run until everyone has eaten their meals. Return false if they deadlock. */
  dine(): boolean {
    for (let s = 0; s < MAX_STEPS; s++) {
      const hungry: number[] = [];
      for (let i = 0; i < this.n; i++) {
        if (this.at[i] !== DONE) {
          hungry.push(i);
        }
      }
      if (hungry.length === 0) {
        this.t.note(`Every philosopher has eaten ${this.meals} times`);
        return true;
      }
      const ready = hungry.filter((i) => this.canMove(i));
      if (ready.length === 0) {
        this.deadlock(hungry);
        return false;
      }
      this.step(ready[this.prng.nextInt(ready.length)]);
    }
    return true;
  }

  /** Nobody can move: mark the forks everyone is waiting for. */
  private deadlock(hungry: number[]): void {
    for (const i of hungry) {
      const fork = this.wanted(i);
      if (fork >= 0) {
        this.g.markEdge(i, this.n + fork, 'pivot');
      }
    }
    this.t.note('Deadlock: every philosopher holds one fork and waits for a fork another one holds');
  }
}

export function run(input: { table: GraphSpec; strategy: string; meals: number; seed: number }, t: Tracer): void {
  t.legend('frontier', 'Hungry');
  t.legend('done', 'Eating');
  t.legend('visited', 'Finished');
  t.legend('active', 'Reaching for');
  t.legend('path', 'Holding');
  t.legend('pivot', 'Waiting for ever');
  const table = new Table(t.graph('table', input.table), input.strategy, input.meals, input.seed, t);
  table.dine();
}
