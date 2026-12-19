// A readers-writers lock: any number of readers may hold it together, but a writer holds it
// alone. With reader preference a reader is let in whenever no writer is writing, so a stream of
// overlapping readers can keep a writer out for ever. With writer preference no new reader is let in
// while a writer is waiting, so a stream of writers can starve the readers instead. The threads
// follow a script: each arrives at a given tick and holds the lock for a given number of ticks.
import type { TracedGrid, Tracer } from '#algoviz';

const READING = 0; // rows of the lock table
const WRITING = 1;
const READERS_WAITING = 2;
const WRITERS_WAITING = 3;
const ARRIVING = 0;
const WAITING = 1;
const HOLDING = 2;
const FINISHED = 3;

/** [name, "read" or "write", arrival tick, ticks held] */
type Thread = [string, string, number, number];

class Lock {
  private readonly policy: string;
  private readonly names: string[];
  private readonly writes: boolean[];
  private readonly arrive: number[];
  private readonly hold: number[];
  private readonly t: Tracer;
  private readonly lock: TracedGrid;
  private readonly timeline: TracedGrid;
  private readonly ticks: number;
  private readonly state: number[];
  private readonly until: number[]; // the tick at which a holder lets go
  private readonly readers: number[] = []; // waiting readers, first come first
  private readonly writers: number[] = []; // waiting writers, first come first
  private readonly counts = [0, 0, 0, 0]; // what the lock table shows

  constructor(policy: string, threads: Thread[], ticks: number, t: Tracer) {
    this.policy = policy;
    this.names = threads.map((thread) => thread[0]);
    this.writes = threads.map((thread) => thread[1] === 'write');
    this.arrive = threads.map((thread) => thread[2]);
    this.hold = threads.map((thread) => thread[3]);
    this.t = t;
    this.lock = t.table('lock', ['reading', 'writing', 'readers waiting', 'writers waiting'], ['count']);
    this.timeline = t.table(
      'timeline',
      this.names,
      Array.from({ length: ticks }, (_, tick) => String(tick)),
    );
    this.ticks = ticks;
    this.state = new Array<number>(threads.length).fill(ARRIVING);
    this.until = new Array<number>(threads.length).fill(0);
    for (let row = 0; row < 4; row++) {
      this.lock.set(row, 0, 0);
    }
  }

  /** Show a new value in the lock table if it changed. */
  private count(row: number, value: number): void {
    if (this.counts[row] !== value) {
      this.counts[row] = value;
      this.lock.set(row, 0, value);
    }
  }

  private grant(i: number, now: number): void {
    this.state[i] = HOLDING;
    this.until[i] = now + this.hold[i];
    if (this.writes[i]) {
      this.count(WRITING, 1);
    } else {
      this.count(READING, this.counts[READING] + 1);
    }
  }

  /** Let in whoever the policy allows. */
  private admit(now: number): void {
    if (this.policy === 'writers' && this.writers.length > 0) {
      // A waiting writer goes next, and no new reader may pass it.
      if (this.lock.get(WRITING, 0) === 0 && this.lock.get(READING, 0) === 0) {
        this.grant(this.writers.shift()!, now);
      }
      return;
    }
    if (this.readers.length > 0 && this.lock.get(WRITING, 0) === 0) {
      while (this.readers.length > 0) {
        // readers share: all of them go in together
        this.grant(this.readers.shift()!, now);
      }
    }
    if (this.writers.length > 0 && this.lock.get(WRITING, 0) === 0 && this.lock.get(READING, 0) === 0) {
      this.grant(this.writers.shift()!, now);
    }
  }

  /** Run the script. Return, for each thread, the tick it got the lock, or -1 if it never did. */
  simulate(): number[] {
    const got: number[] = new Array<number>(this.names.length).fill(-1);
    for (let now = 0; now < this.ticks; now++) {
      if (this.state.every((state) => state === FINISHED)) {
        break;
      }
      this.t.set('tick', now);
      for (let i = 0; i < this.names.length; i++) {
        // holders whose time is up let go
        if (this.state[i] === HOLDING && this.until[i] === now) {
          this.state[i] = FINISHED;
          if (this.writes[i]) {
            this.count(WRITING, 0);
          } else {
            this.count(READING, this.counts[READING] - 1);
          }
        }
      }
      for (let i = 0; i < this.names.length; i++) {
        // new arrivals queue up
        if (this.state[i] === ARRIVING && this.arrive[i] === now) {
          this.state[i] = WAITING;
          (this.writes[i] ? this.writers : this.readers).push(i);
        }
      }
      this.count(READERS_WAITING, this.readers.length);
      this.count(WRITERS_WAITING, this.writers.length);
      this.admit(now);
      this.count(READERS_WAITING, this.readers.length);
      this.count(WRITERS_WAITING, this.writers.length);
      for (let i = 0; i < this.names.length; i++) {
        // this tick's column of the timeline
        if (this.state[i] === HOLDING) {
          if (got[i] < 0) {
            got[i] = now;
          }
          this.timeline.mark(i, now, this.writes[i] ? 'target' : 'done');
        } else if (this.state[i] === WAITING) {
          this.timeline.mark(i, now, 'frontier');
        }
      }
    }
    for (let i = 0; i < this.names.length; i++) {
      if (got[i] < 0 && this.state[i] === WAITING) {
        this.t.note(
          `${this.names[i]} has waited since tick ${this.arrive[i]} and never got the lock: it is starved`,
        );
      }
    }
    return got;
  }
}

export function run(input: { policy: string; threads: Thread[]; ticks: number }, t: Tracer): void {
  t.legend('done', 'Reading');
  t.legend('target', 'Writing');
  t.legend('frontier', 'Waiting');
  new Lock(input.policy, input.threads, input.ticks, t).simulate();
}
