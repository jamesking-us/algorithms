// Multiversion concurrency control under snapshot isolation: a write never overwrites a value but adds
// a new version, stamped with the commit time from which it is valid; the version it replaces is
// stamped as ending then. A transaction reads the database as of the moment it began, its snapshot, by
// picking for each key the version whose lifetime contains that moment, so readers never wait for
// writers. Of two concurrent transactions that write the same key, the first to commit wins and the
// other aborts. Versions no running transaction can see are garbage, and vacuum frees their slots.
import type { TracedGrid, Tracer } from '#algoviz';

const KEY = 0; // the columns of the versions table; an empty end means "still current"
const VALUE = 1;
const BEGIN = 2;
const END = 3;
const SNAPSHOT = 0; // the columns of the transactions table; WRITES + k - 1 holds key k
const COMMIT = 1;
const WRITES = 2;
const WAITING = 0; // what a transaction is doing
const ACTIVE = 1;
const COMMITTED = 2;
const ABORTED = 3;

class Database {
  private readonly t: Tracer;
  private readonly keys: number; // keys are numbered from 1
  private readonly versions: TracedGrid;
  private readonly txns: TracedGrid;
  private readonly used: boolean[];
  private readonly status: number[];
  private readonly snapshot: number[];
  private readonly writes: boolean[][]; // which keys each has written
  private clock = 0; // the time of the last commit

  constructor(t: Tracer, initial: number[], slots: number, transactions: number) {
    this.t = t;
    this.keys = initial.length;
    this.versions = t.table(
      'versions',
      Array.from({ length: slots }, (_, s) => `slot ${s + 1}`),
      ['key', 'value', 'begin', 'end'],
    );
    this.txns = t.table(
      'transactions',
      Array.from({ length: transactions }, (_, n) => `T${n + 1}`),
      ['snapshot', 'commit', ...Array.from({ length: this.keys }, (_, k) => `key ${k + 1}`)],
    );
    this.used = new Array<boolean>(slots).fill(false);
    this.status = new Array<number>(transactions).fill(WAITING);
    this.snapshot = new Array<number>(transactions).fill(0);
    this.writes = Array.from({ length: transactions }, () => new Array<boolean>(this.keys).fill(false));
    t.set('clock', this.clock);
    for (let k = 0; k < this.keys; k++) {
      // the initial data was committed at time 0
      this.addVersion(k + 1, initial[k], 0);
    }
  }

  /** Put a new version in the first free slot. It has no end: it is current. */
  private addVersion(key: number, value: number, begin: number): void {
    const slot = this.used.indexOf(false);
    if (slot < 0) {
      throw new Error('no free slot');
    }
    this.used[slot] = true;
    this.versions.set(slot, KEY, key);
    this.versions.set(slot, VALUE, value);
    this.versions.set(slot, BEGIN, begin);
  }

  /** The snapshot is the time of the last commit: the transaction sees everything committed by then. */
  begin(txn: number): void {
    this.status[txn] = ACTIVE;
    this.snapshot[txn] = this.clock;
    this.txns.set(txn, SNAPSHOT, this.clock);
    this.txns.mark(txn, SNAPSHOT, 'frontier');
  }

  /** The value of key as of the transaction's snapshot, or of its own write if it has made one. */
  read(txn: number, key: number): number {
    const name = `T${txn + 1}`;
    if (this.writes[txn][key - 1]) {
      const value = this.txns.get(txn, WRITES + key - 1);
      this.t.note(`${name} reads key ${key} = ${value}: its own write, which no one else can see yet`);
      return value;
    }
    const snap = this.snapshot[txn];
    for (let slot = 0; slot < this.used.length; slot++) {
      if (!this.used[slot] || this.versions.get(slot, KEY) !== key) {
        continue;
      }
      const begin = this.versions.get(slot, BEGIN);
      const end = this.versions.get(slot, END); // 0 if empty: no end yet
      if (begin <= snap && (end === 0 || snap < end)) {
        const value = this.versions.get(slot, VALUE);
        this.versions.mark(slot, VALUE, 'target');
        const lifetime = end > 0 ? `[${begin}, ${end})` : `from ${begin} on`;
        this.t.note(
          `${name} reads key ${key} = ${value}: the version in slot ${slot + 1}, valid ${lifetime}, ` +
            `contains its snapshot time ${snap}`,
        );
        this.versions.mark(slot, VALUE, 'idle');
        return value;
      }
    }
    throw new Error('every key has a version visible to every snapshot');
  }

  /** Keep the write with the transaction until it commits; no one else can see it. */
  write(txn: number, key: number, value: number): void {
    this.writes[txn][key - 1] = true;
    this.txns.set(txn, WRITES + key - 1, value);
  }

  /** The slot of the key's newest committed version, the one with no end. */
  private current(key: number): number {
    for (let slot = 0; slot < this.used.length; slot++) {
      if (!this.used[slot] || this.versions.get(slot, KEY) !== key) {
        continue;
      }
      if (this.versions.get(slot, END) === 0) {
        return slot;
      }
    }
    throw new Error('every key has a current version');
  }

  /** First committer wins: if another transaction has committed a newer version of a key this one
   * wrote since its snapshot, abort. Otherwise end each old version and add the new one, all
   * stamped with a new commit time. Return whether it committed. */
  commit(txn: number): boolean {
    const name = `T${txn + 1}`;
    const snap = this.snapshot[txn];
    for (let k = 0; k < this.keys; k++) {
      if (!this.writes[txn][k]) {
        continue;
      }
      const newest = this.current(k + 1);
      const begin = this.versions.get(newest, BEGIN);
      if (begin > snap) {
        this.t.note(
          `Key ${k + 1} has a version committed at ${begin}, after ${name}'s snapshot at ${snap}: ` +
            `a concurrent transaction wrote it first, so ${name} aborts`,
        );
        this.finish(txn, ABORTED);
        return false;
      }
    }
    if (this.writes[txn].some((w) => w)) {
      this.clock += 1;
      this.t.set('clock', this.clock);
      this.txns.set(txn, COMMIT, this.clock);
      this.t.note(
        `${name} commits at time ${this.clock}: each key it wrote gets a new version from ${this.clock} ` +
          `on, and the version it replaces ends at ${this.clock}`,
      );
      for (let k = 0; k < this.keys; k++) {
        if (this.writes[txn][k]) {
          const value = this.txns.get(txn, WRITES + k);
          const old = this.current(k + 1);
          this.versions.set(old, END, this.clock);
          this.addVersion(k + 1, value, this.clock);
        }
      }
    }
    this.finish(txn, COMMITTED);
    return true;
  }

  private finish(txn: number, status: number): void {
    this.status[txn] = status;
    for (let k = 0; k < this.keys; k++) {
      if (this.writes[txn][k]) {
        this.txns.clear(txn, WRITES + k);
      }
    }
    this.txns.mark(txn, SNAPSHOT, status === COMMITTED ? 'done' : 'rejected');
  }

  /** Free every old version that no running transaction can see. Later transactions see only
   * current versions, so an ended version is garbage unless a running snapshot falls in its lifetime.
   * Return the slots freed. */
  vacuum(): number[] {
    const running: number[] = [];
    for (let n = 0; n < this.status.length; n++) {
      if (this.status[n] === ACTIVE) {
        running.push(n);
      }
    }
    const freed: number[] = [];
    for (let slot = 0; slot < this.used.length; slot++) {
      if (!this.used[slot]) {
        continue;
      }
      const end = this.versions.get(slot, END);
      if (end === 0) {
        continue; // current
      }
      const begin = this.versions.get(slot, BEGIN);
      if (running.some((n) => begin <= this.snapshot[n] && this.snapshot[n] < end)) {
        continue; // someone may still read it
      }
      for (const column of [KEY, VALUE, BEGIN, END]) {
        this.versions.clear(slot, column);
      }
      this.used[slot] = false;
      freed.push(slot);
    }
    const snapshots = running.map((n) => String(this.snapshot[n])).join(', ');
    const plural = running.length > 1 ? 's' : '';
    const seen = running.length > 0 ? `snapshot${plural} ${snapshots} in use` : 'no transaction running';
    if (freed.length === 1) {
      this.t.note(`Vacuum, with ${seen}: slot ${freed[0] + 1} held a version no one can see, and is free again`);
    } else if (freed.length > 0) {
      this.t.note(
        `Vacuum, with ${seen}: slots ${freed.map((s) => String(s + 1)).join(', ')} held versions ` +
          'no one can see, and are free again',
      );
    } else {
      this.t.note(`Vacuum, with ${seen}: every old version may still be read, so nothing is freed`);
    }
    return freed;
  }
}

type Step =
  | ['begin', number]
  | ['read', number, number]
  | ['write', number, number, number]
  | ['commit', number]
  | ['vacuum'];

/** Run the schedule and return the database and the value of every read, in order. A step is
 * ["begin", T], ["read", T, key], ["write", T, key, value], ["commit", T] or ["vacuum"]; transactions
 * and keys are numbered from 1. */
function mvcc(t: Tracer, initial: number[], slots: number, transactions: number, schedule: Step[]): [Database, number[]] {
  const db = new Database(t, initial, slots, transactions);
  const reads: number[] = [];
  for (const step of schedule) {
    if (step[0] === 'begin') {
      db.begin(step[1] - 1);
    } else if (step[0] === 'read') {
      reads.push(db.read(step[1] - 1, step[2]));
    } else if (step[0] === 'write') {
      db.write(step[1] - 1, step[2], step[3]);
    } else if (step[0] === 'commit') {
      db.commit(step[1] - 1);
    } else {
      db.vacuum();
    }
  }
  return [db, reads];
}

export function run(
  input: { initial: number[]; slots: number; transactions: number; schedule: Step[] },
  t: Tracer,
): void {
  t.legend('frontier', 'Running');
  t.legend('done', 'Committed');
  t.legend('rejected', 'Aborted');
  t.legend('target', 'Read');
  mvcc(t, input.initial, input.slots, input.transactions, input.schedule);
}
