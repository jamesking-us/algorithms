// Spinlocks and read-copy-update, with threads interleaved one shared-memory step at a time by a
// scripted schedule.
//
// - Test-and-set: a thread atomically sets a flag and looks at the old value; 0 means it got the lock.
//   Whoever happens to try first after a release wins, so a thread can starve.
// - Ticket lock: a thread takes the next number and waits until "now serving" reaches it: first come,
//   first served.
// - MCS lock: a thread appends its own node to a queue with one atomic swap of the tail and spins on a
//   flag in its own node; the holder hands the lock on by clearing its successor's flag.
// - Read-copy-update: readers take no lock at all. A writer copies the data, changes the copy, publishes
//   it with one pointer store, and frees the old version only after every reader that might still be
//   using it has finished (the grace period).
import type { TracedGrid, TracedNode, TracedNodes, TracedPlot, Tracer } from '#algoviz';

const DOING = 0; // columns of the threads table
const ACQUIRED = 1;
const SPINS = 2;
const EXTRA = 3;
const MAX_STEPS = 600; // the scheduler stops here whatever happens

interface Input {
  mechanism: string;
  threads: number;
  rounds: number;
  critical: number;
  schedule: string;
  grace?: boolean;
}

class Thread {
  phase = 'start';
  done = 0; // acquisitions (or reads, or updates) finished
  spins = 0;
  left = 0; // steps left in the critical section, or in the read
  ticket = 0;
  node: TracedNode | null = null; // its MCS queue node, or the version a reader holds
  predecessor: TracedNode | null = null;
  shown = '';
}

/** What every mechanism shares: the threads, their table, and the scheduler. */
abstract class Machine {
  protected readonly t: Tracer;
  private readonly rounds: number;
  protected readonly critical: number;
  readonly names: string[];
  readonly threads: Thread[];
  protected readonly table: TracedGrid;
  now = 0; // steps taken
  chart: TracedPlot | null = null;

  constructor(input: Input, names: string[], columns: string[], t: Tracer) {
    this.t = t;
    this.rounds = input.rounds;
    this.critical = input.critical;
    this.names = names;
    this.threads = names.map(() => new Thread());
    this.table = t.table('threads', names, columns);
    for (let i = 0; i < names.length; i++) {
      this.table.set(i, ACQUIRED, 0);
      this.table.set(i, SPINS, 0);
    }
  }

  /** Say what thread i is doing, if that has changed. */
  protected show(i: number, text: string, state: string): void {
    const thread = this.threads[i];
    if (thread.shown !== text) {
      thread.shown = text;
      this.table.setText(i, DOING, text);
      this.table.mark(i, DOING, state);
    }
  }

  protected spin(i: number): void {
    const thread = this.threads[i];
    thread.spins += 1;
    this.table.set(i, SPINS, thread.spins);
  }

  /** Thread i is in its critical section. */
  protected enter(i: number): void {
    const thread = this.threads[i];
    thread.phase = 'critical';
    thread.left = this.critical;
    this.show(i, 'holding', 'path');
  }

  protected finishRound(i: number): void {
    const thread = this.threads[i];
    thread.done += 1;
    this.table.set(i, ACQUIRED, thread.done);
    if (this.chart !== null) {
      this.chart.add(this.names[i], this.now, thread.done);
    }
    if (thread.done === this.rounds) {
      thread.phase = 'finished';
      this.show(i, 'done', 'done');
    } else {
      thread.phase = 'start';
      this.show(i, 'outside', 'idle');
    }
  }

  private finished(): boolean {
    return this.threads.every((thread) => thread.phase === 'finished');
  }

  protected abstract step(i: number): void;

  /** Run the scripted steps, then let the threads take turns until all are finished. */
  simulate(schedule: string): void {
    let turn = 0;
    while (this.now < MAX_STEPS && !this.finished()) {
      let i: number;
      if (this.now < schedule.length) {
        i = Number(schedule[this.now]);
      } else {
        i = turn % this.threads.length;
        turn += 1;
      }
      this.now += 1;
      if (i < this.threads.length && this.threads[i].phase !== 'finished') {
        this.step(i);
      }
    }
  }
}

/** A spinlock of one of three kinds, each thread taking it `rounds` times. */
class Lock extends Machine {
  private readonly kind: string;
  private flag = 0; // test-and-set: 1 while the lock is held
  private nextTicket = 0;
  private serving = 0;
  private tail: TracedNode | null = null; // MCS: the last node in the queue
  private readonly queue: TracedNodes | null = null;

  constructor(input: Input, t: Tracer) {
    const names = Array.from({ length: input.threads }, (_, i) => `T${i}`);
    const kind = input.mechanism;
    const columns = ['doing', 'acquired', 'spins', ...(kind === 'ticket' ? ['ticket'] : [])];
    super(input, names, columns, t);
    this.kind = kind;
    this.chart = t.plot('times acquired', names, 'step', 'acquisitions', { steps: names });
    for (const name of names) {
      this.chart.add(name, 0, 0);
    }
    if (this.kind === 'tas') {
      t.set('lock', 0);
    } else if (this.kind === 'ticket') {
      t.set('next ticket', 0);
      t.set('now serving', 0);
    } else {
      this.queue = t.nodes('queue', 'list');
    }
  }

  protected step(i: number): void {
    const thread = this.threads[i];
    if (thread.phase === 'critical') {
      thread.left -= 1;
      if (thread.left === 0) {
        thread.phase = 'release';
      }
    } else if (thread.phase === 'release' || thread.phase === 'handing over') {
      this.release(i);
    } else if (this.kind === 'tas') {
      this.testAndSet(i);
    } else if (this.kind === 'ticket') {
      this.ticket(i);
    } else {
      this.mcs(i);
    }
  }

  /** One atomic test-and-set: write 1 into the flag and look at what was there. */
  private testAndSet(i: number): void {
    const old = this.flag;
    this.flag = 1;
    if (old === 0) {
      this.t.set('lock', 1);
      this.enter(i);
    } else {
      this.spin(i);
      this.show(i, 'waiting', 'frontier');
    }
  }

  private ticket(i: number): void {
    const thread = this.threads[i];
    if (thread.phase === 'start') {
      // one atomic fetch-and-add
      thread.ticket = this.nextTicket;
      this.nextTicket += 1;
      this.t.set('next ticket', this.nextTicket);
      this.table.set(i, EXTRA, thread.ticket);
      thread.phase = 'waiting';
      this.show(i, 'waiting', 'frontier');
    } else if (this.serving === thread.ticket) {
      this.enter(i);
    } else {
      this.spin(i);
    }
  }

  private mcs(i: number): void {
    const thread = this.threads[i];
    const queue = this.queue!;
    if (thread.phase === 'start') {
      // one atomic swap: the tail becomes this thread's node
      const node = queue.create(1, this.names[i]);
      thread.node = node;
      thread.predecessor = this.tail;
      this.tail = node;
      queue.pointer('tail', this.tail);
      if (thread.predecessor === null) {
        node.value = 0;
        node.mark('path');
        this.enter(i);
      } else {
        thread.phase = 'linking';
        this.show(i, 'linking', 'frontier');
      }
    } else if (thread.phase === 'linking') {
      thread.predecessor!.next = thread.node;
      thread.phase = 'waiting';
      this.show(i, 'waiting', 'frontier');
    } else if (thread.node!.value === 0) {
      // a read of its own node only
      thread.node!.mark('path');
      this.enter(i);
    } else {
      this.spin(i);
    }
  }

  private release(i: number): void {
    const thread = this.threads[i];
    if (this.kind === 'tas') {
      this.flag = 0;
      this.t.set('lock', 0);
    } else if (this.kind === 'ticket') {
      this.serving += 1;
      this.t.set('now serving', this.serving);
    } else {
      const queue = this.queue!;
      const node = thread.node!;
      const next = node.next;
      if (next === null) {
        if (this.tail === node) {
          // compare-and-swap the tail from this node to nil: nobody is waiting
          this.tail = null;
          queue.drop('tail');
          queue.free(node);
        } else if (thread.phase === 'release') {
          // someone has swapped the tail but not linked yet
          thread.phase = 'handing over';
          this.show(i, 'handoff', 'frontier');
          this.t.note(
            `${this.names[i]} finds no successor linked, but the tail is no longer its node: ` +
              `a thread is between its swap and its link. ${this.names[i]} must wait for it`,
          );
          return;
        } else {
          this.spin(i);
          return;
        }
      } else {
        next.value = 0; // hand the lock straight to the next thread in the queue
        queue.free(node);
      }
      thread.node = null;
    }
    this.finishRound(i);
  }
}

/** One writer (thread 0) and some readers sharing a pointer to the current version of the data. */
class Rcu extends Machine {
  private readonly grace: boolean;
  private readonly versions: TracedNodes;
  private made = 1;
  private current: TracedNode;
  private old: TracedNode | null = null;
  private copy: TracedNode | null = null;
  private readonly freed: number[] = []; // the versions freed, by node number
  private waitingFor: number[] = []; // readers that may still hold the old version
  private readonly reading: boolean[];
  private explained = false; // the grace period has been explained once

  constructor(input: Input, t: Tracer) {
    const names = ['writer', ...Array.from({ length: input.threads - 1 }, (_, k) => `reader ${k + 1}`)];
    super(input, names, ['doing', 'finished', 'spins', 'sees'], t);
    this.grace = input.grace!;
    this.versions = t.nodes('versions', 'list');
    this.current = this.versions.create(1, 'v1');
    this.versions.pointer('current', this.current);
    this.reading = new Array<boolean>(names.length).fill(false);
  }

  private label(node: TracedNode): string {
    return `v${node.id + 1}`;
  }

  protected step(i: number): void {
    if (i === 0) {
      this.write(i);
    } else {
      this.read(i);
    }
  }

  private read(i: number): void {
    const thread = this.threads[i];
    if (thread.phase === 'start') {
      // enter a read-side section and load the pointer: no lock, no write
      this.reading[i] = true;
      thread.node = this.current;
      this.versions.pointer(this.names[i], thread.node);
      this.table.setText(i, EXTRA, this.label(thread.node));
      thread.phase = 'reading';
      thread.left = this.critical;
      this.show(i, 'reading', 'path');
    } else if (thread.phase === 'reading') {
      const node = thread.node!;
      if (this.freed.includes(node.id)) {
        if (thread.shown !== 'unsafe') {
          this.t.note(
            `The writer has freed ${this.label(node)}, which ${this.names[i]} still holds: ` +
              'it reads memory that may already hold something else',
          );
        }
        this.show(i, 'unsafe', 'rejected');
      } else {
        void node.value; // a read of the version it holds
      }
      thread.left -= 1;
      if (thread.left === 0) {
        thread.phase = 'leaving';
      }
    } else {
      // leave the read-side section
      this.reading[i] = false;
      if (this.waitingFor.includes(i)) {
        this.waitingFor.splice(this.waitingFor.indexOf(i), 1);
        this.t.set('grace period', this.waited());
      }
      this.versions.drop(this.names[i]);
      this.table.clear(i, EXTRA);
      this.finishRound(i);
    }
  }

  private waited(): string {
    if (this.waitingFor.length === 0) {
      return 'over';
    }
    return 'waiting for ' + this.waitingFor.map((i) => this.names[i]).join(', ');
  }

  private write(i: number): void {
    const thread = this.threads[i];
    if (thread.phase === 'start') {
      // copy the current version into new memory
      this.made += 1;
      const value = this.current.value;
      this.copy = this.versions.create(value, `v${this.made}`);
      this.show(i, 'copying', 'frontier');
      thread.phase = 'update';
    } else if (thread.phase === 'update') {
      // change the private copy: no reader can see it yet
      this.copy!.value = this.copy!.peek() + 1;
      this.show(i, 'editing', 'frontier');
      thread.phase = 'publish';
    } else if (thread.phase === 'publish') {
      // one pointer store makes the copy current
      this.old = this.current;
      this.current = this.copy!;
      this.versions.pointer('current', this.current);
      this.waitingFor = [];
      for (let k = 1; k < this.threads.length; k++) {
        if (this.reading[k]) {
          this.waitingFor.push(k);
        }
      }
      if (this.grace) {
        if (this.waitingFor.length > 0 && !this.explained) {
          this.t.note(
            `${this.label(this.current)} is published: readers from now on see it. Readers already ` +
              `inside may hold ${this.label(this.old)}, so it must stay until each of them has left`,
          );
        }
        this.t.set('grace period', this.waited());
        thread.phase = 'waiting';
        this.show(i, 'waiting', 'frontier');
      } else {
        thread.phase = 'free';
        this.show(i, 'freeing', 'rejected');
      }
    } else if (thread.phase === 'waiting') {
      if (this.waitingFor.length > 0) {
        this.spin(i);
      } else {
        if (!this.explained) {
          this.explained = true;
          this.t.note(
            `Every reader that could have seen ${this.label(this.old!)} has left: the grace period ` +
              `is over and nobody can reach ${this.label(this.old!)} any more`,
          );
        }
        thread.phase = 'free';
        this.show(i, 'freeing', 'frontier');
      }
    } else {
      // free the old version
      const old = this.old!;
      if (this.waitingFor.length > 0) {
        this.t.note(
          `The writer frees ${this.label(old)} while ` +
            `${this.waitingFor.map((k) => this.names[k]).join(', ')} may still be reading it`,
        );
      }
      this.freed.push(old.id);
      this.versions.free(old);
      this.old = null;
      this.t.set('grace period', null);
      this.finishRound(i);
    }
  }
}

export function run(input: Input, t: Tracer): void {
  let machine: Machine;
  if (input.mechanism === 'rcu') {
    t.legend('path', 'Reading');
    t.legend('frontier', 'Writing');
    t.legend('rejected', 'Unsafe');
    t.legend('done', 'Finished');
    machine = new Rcu(input, t);
  } else {
    t.legend('path', 'Holds the lock');
    t.legend('frontier', 'Waiting');
    t.legend('done', 'Finished');
    machine = new Lock(input, t);
  }
  machine.simulate(input.schedule);
  if (machine.chart !== null) {
    const chart = machine.chart;
    machine.names.forEach((name, i) => {
      chart.add(name, machine.now, machine.threads[i].done);
    });
  }
  const spins = machine.threads.map((thread, i) => `${machine.names[i]} ${thread.spins}`).join(', ');
  t.note(`Finished after ${machine.now} steps. Steps spent spinning: ${spins}`);
}
