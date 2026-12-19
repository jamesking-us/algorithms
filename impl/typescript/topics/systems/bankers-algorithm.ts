// Banker's algorithm: grant a request for resources only if the state afterwards is safe, that
// is, if there is still an order in which every process can be given the rest of its maximum claim,
// finish, and hand back everything it holds. The safety check searches for that order.
import type { TracedGrid, TracedQueue, Tracer } from '#algoviz';

const AVAILABLE = 0; // rows of the "available" table
const WORK = 1;

class Banker {
  private readonly t: Tracer;
  private readonly allocation: TracedGrid;
  private readonly processes: string[];
  private readonly n: number;
  readonly m: number;
  private readonly need: TracedGrid;
  private readonly available: TracedGrid;
  private readonly sequence: TracedQueue<number>;
  private readonly marked: boolean[][] = []; // need cells that carry a mark

  constructor(t: Tracer, allocation: TracedGrid, maximum: TracedGrid, available: number[], processes: string[], resources: string[]) {
    this.t = t;
    this.allocation = allocation;
    this.processes = processes;
    this.n = allocation.rows();
    this.m = allocation.cols();
    this.need = t.table('need', processes, resources);
    this.available = t.table('available', ['available', 'work'], resources);
    this.sequence = t.queue('safe sequence');
    for (let i = 0; i < this.n; i++) {
      this.marked.push(new Array<boolean>(this.m).fill(false));
    }
    for (let i = 0; i < this.n; i++) {
      for (let r = 0; r < this.m; r++) {
        const most = maximum.get(i, r);
        const held = allocation.get(i, r);
        this.need.set(i, r, most - held); // what process i may still ask for
      }
    }
    for (let r = 0; r < this.m; r++) {
      this.available.set(AVAILABLE, r, available[r]);
    }
  }

  /** Look for an order in which every process can finish. Work starts as what is available;
   * a process whose need fits in it can finish, and then its allocation joins the work. */
  isSafe(): boolean {
    this.clearMarks();
    while (!this.sequence.empty()) {
      this.sequence.pop();
    }
    for (let r = 0; r < this.m; r++) {
      this.available.set(WORK, r, this.available.value(AVAILABLE, r));
    }
    const finished = new Array<boolean>(this.n).fill(false);
    let count = 0;
    let progress = true;
    while (progress) {
      progress = false;
      for (let i = 0; i < this.n; i++) {
        if (finished[i] || !this.fits(i)) {
          continue;
        }
        for (let r = 0; r < this.m; r++) {
          const work = this.available.value(WORK, r);
          const held = this.allocation.get(i, r);
          this.available.set(WORK, r, work + held); // P_i finishes and releases everything
          this.mark(i, r, 'done');
        }
        finished[i] = true;
        this.sequence.push(i);
        count += 1;
        progress = true;
      }
    }
    return count === this.n;
  }

  /** Does process i's remaining need fit in the work vector? */
  fits(i: number): boolean {
    for (let r = 0; r < this.m; r++) {
      const need = this.need.get(i, r);
      const work = this.available.value(WORK, r);
      if (need > work) {
        this.mark(i, r, 'frontier'); // short of this resource, for now
        return false;
      }
    }
    return true;
  }

  /** Process i asks for `amounts`. Grant it only if it stays within i's claim, is available
   * now, and leaves the system in a safe state. */
  request(i: number, amounts: number[]): boolean {
    for (let r = 0; r < this.m; r++) {
      if (amounts[r] > this.need.value(i, r)) {
        this.t.note(`${this.processes[i]} asks for more than its maximum claim: an error, refused`);
        return false;
      }
    }
    for (let r = 0; r < this.m; r++) {
      if (amounts[r] > this.available.value(AVAILABLE, r)) {
        this.t.note(`Not enough is available now: ${this.processes[i]} must wait`);
        return false;
      }
    }
    this.move(i, amounts, 1); // pretend to grant it
    if (this.isSafe()) {
      this.t.note(`Still safe: ${this.processes[i]}'s request is granted`);
      return true;
    }
    this.t.note(`No safe order would remain: ${this.processes[i]} must wait, and the request is rolled back`);
    this.move(i, amounts, -1);
    return false;
  }

  /** Hand `amounts` to process i (sign 1) or take them back (sign -1). */
  move(i: number, amounts: number[], sign: number): void {
    for (let r = 0; r < this.m; r++) {
      const delta = sign * amounts[r];
      if (delta === 0) {
        continue;
      }
      this.available.set(AVAILABLE, r, this.available.value(AVAILABLE, r) - delta);
      this.allocation.set(i, r, this.allocation.value(i, r) + delta);
      this.need.set(i, r, this.need.value(i, r) - delta);
    }
  }

  mark(i: number, r: number, state: string): void {
    this.need.mark(i, r, state);
    this.marked[i][r] = true;
  }

  clearMarks(): void {
    for (let i = 0; i < this.n; i++) {
      for (let r = 0; r < this.m; r++) {
        if (this.marked[i][r]) {
          this.need.mark(i, r, 'idle');
          this.marked[i][r] = false;
        }
      }
    }
  }
}

interface Table {
  values: number[][];
  row_labels: string[];
  col_labels: string[];
}

interface Input {
  allocation: Table;
  max: Table;
  available: number[];
  requests: [number, number[]][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Can finish');
  t.legend('frontier', 'Short');
  t.legend('target', 'Granted');
  t.legend('rejected', 'Refused');
  const allocation = t.grid('allocation', input.allocation);
  const maximum = t.grid('max', input.max);
  const processes = input.allocation.row_labels;
  const resources = input.allocation.col_labels;
  const banker = new Banker(t, allocation, maximum, input.available, processes, resources);
  const requests = input.requests;
  const table = t.table(
    'requests',
    requests.map(([process]) => processes[process]),
    resources,
  );
  for (const [k, [, amounts]] of requests.entries()) {
    for (let r = 0; r < banker.m; r++) {
      table.set(k, r, amounts[r]);
    }
  }

  if (banker.isSafe()) {
    t.note('The starting state is safe');
  } else {
    t.note('The starting state is not safe: no order lets every process finish');
  }
  for (const [k, [process, amounts]] of requests.entries()) {
    for (let r = 0; r < banker.m; r++) {
      table.mark(k, r, 'active');
    }
    const granted = banker.request(process, amounts);
    for (let r = 0; r < banker.m; r++) {
      table.mark(k, r, granted ? 'target' : 'rejected');
    }
  }
}
