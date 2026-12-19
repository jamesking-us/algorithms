// Paxos, single decree: proposers get a majority of acceptors to agree on one value, even when
// proposals compete and messages are slow. In phase 1 a proposer picks a proposal number and asks the
// acceptors to promise to ignore anything numbered lower; each promise reports the proposal the acceptor
// last accepted. With promises from a majority, in phase 2 the proposer asks them to accept its number
// with a value: the value of the highest-numbered proposal reported, or its own if none was. A value
// accepted by a majority is chosen, and every later proposal carries it.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const IDLE = 0; // what a proposer is doing
const PREPARING = 1;
const ACCEPTING = 2;
const BACKING_OFF = 3;
const LEARNED = 4;
const PREPARE = 0; // kinds of message
const PROMISE = 1;
const ACCEPT = 2;
const ACCEPTED = 3;
const REJECT = 4;
const NUMBER = 0; // the columns of the proposers table
const PROMISES = 1;
const ACCEPTS = 2;
const VALUE = 3;
const PROMISED = 0; // the columns of the acceptors table
const ACCEPTED_NUMBER = 1;
const ACCEPTED_VALUE = 2;

class Message {
  readonly kind: number;
  readonly proposer: number;
  readonly acceptor: number;
  readonly number: number; // the proposal it is about
  readonly value: number; // the value to accept, or in a promise the value already accepted
  readonly other: number; // in a promise, the number already accepted; in a rejection, the number promised
  readonly arrives: number;

  constructor(kind: number, proposer: number, acceptor: number, number: number, value: number, other: number, arrives: number) {
    this.kind = kind;
    this.proposer = proposer;
    this.acceptor = acceptor;
    this.number = number;
    this.value = value;
    this.other = other;
    this.arrives = arrives;
  }

  text(): string {
    if (this.kind === PREPARE) {
      return `prepare ${this.number}`;
    }
    if (this.kind === PROMISE) {
      return `promise ${this.number}` + (this.other > 0 ? ` [${this.other}: ${this.value}]` : '');
    }
    if (this.kind === ACCEPT) {
      return `accept ${this.number}: ${this.value}`;
    }
    if (this.kind === ACCEPTED) {
      return `accepted ${this.number}`;
    }
    return `reject ${this.number} < ${this.other}`;
  }
}

class Paxos {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly proposers: number; // nodes 0 .. proposers - 1 propose; the rest accept
  private readonly acceptors: number;
  private readonly majority: number;
  private readonly own: number[]; // the value each proposer would like chosen
  private readonly delays: number[][]; // delays[p][a]: ticks a message takes between proposer p and acceptor a
  private readonly retry: number[]; // ticks a rejected proposer waits before it tries a higher number
  private readonly down: number[]; // acceptors that have crashed: messages to them are lost
  private now = 0;
  private readonly phase: number[];
  private readonly number: number[];
  private readonly highestSeen: number[]; // the highest number it has heard of
  private readonly best: number[]; // the highest accepted number reported in promises this round
  private readonly retryAt: number[];
  private inFlight: Message[] = []; // in the order they were sent
  private chosen = 0; // the chosen value once a proposer has learned it; values are positive
  private readonly ptable: TracedGrid;
  private readonly atable: TracedGrid;

  constructor(g: TracedGraph, t: Tracer, values: number[], delays: number[][], retry: number[], down: number[]) {
    this.g = g;
    this.t = t;
    this.proposers = values.length;
    this.acceptors = g.size() - this.proposers;
    this.majority = Math.floor(this.acceptors / 2) + 1;
    this.own = values;
    this.delays = delays;
    this.retry = retry;
    this.down = down;
    this.phase = new Array<number>(this.proposers).fill(IDLE);
    this.number = new Array<number>(this.proposers).fill(0);
    this.highestSeen = new Array<number>(this.proposers).fill(0);
    this.best = new Array<number>(this.proposers).fill(0);
    this.retryAt = new Array<number>(this.proposers).fill(-1);
    this.ptable = t.table(
      'proposers',
      Array.from({ length: this.proposers }, (_, p) => g.label(p)),
      ['number', 'promises', 'accepts', 'value'],
    );
    // What each acceptor has promised and accepted; an empty cell reads as 0, nothing yet.
    this.atable = t.table(
      'acceptors',
      Array.from({ length: this.acceptors }, (_, a) => g.label(this.proposers + a)),
      ['promised', 'accepted', 'value'],
    );
    for (const a of down) {
      g.markNode(this.proposers + a, 'pivot');
    }
  }

  private send(kind: number, p: number, a: number, number: number, value: number, other: number): void {
    const m = new Message(kind, p, a, number, value, other, this.now + this.delays[p][a]);
    this.inFlight.push(m);
    this.g.labelEdge(p, this.proposers + a, m.text());
  }

  /** Label the link between p and a with the oldest message still on it, if any. */
  private showLink(p: number, a: number): void {
    for (const m of this.inFlight) {
      if (m.proposer === p && m.acceptor === a) {
        this.g.labelEdge(p, this.proposers + a, m.text());
        return;
      }
    }
    this.g.labelEdge(p, this.proposers + a, null);
  }

  /** Phase 1: take a number higher than any seen, and ask every acceptor for a promise. */
  private prepare(p: number): void {
    let n = p + 1;
    while (n <= this.highestSeen[p]) {
      n += this.proposers; // proposer p owns the numbers p + 1, p + 1 + proposers, ...
    }
    this.number[p] = n;
    this.highestSeen[p] = n;
    this.phase[p] = PREPARING;
    this.best[p] = 0;
    this.ptable.set(p, NUMBER, n);
    this.ptable.set(p, PROMISES, 0);
    this.ptable.clear(p, ACCEPTS);
    this.ptable.clear(p, VALUE);
    this.g.markNode(p, 'frontier');
    this.t.note(
      `${this.g.label(p)} starts proposal ${n}: it asks the acceptors to promise to ignore any ` +
        `proposal numbered below ${n}`,
    );
    for (let a = 0; a < this.acceptors; a++) {
      this.send(PREPARE, p, a, n, 0, 0);
    }
  }

  private onPrepare(m: Message): void {
    const a = m.acceptor;
    const promised = this.atable.get(a, PROMISED);
    if (m.number > promised) {
      this.atable.set(a, PROMISED, m.number);
      const accepted = this.atable.get(a, ACCEPTED_NUMBER);
      const value = this.atable.get(a, ACCEPTED_VALUE);
      if (accepted === 0) {
        this.g.markNode(this.proposers + a, 'visited');
      }
      this.send(PROMISE, m.proposer, a, m.number, value, accepted);
    } else {
      this.send(REJECT, m.proposer, a, m.number, 0, promised);
    }
  }

  private onPromise(m: Message): void {
    const p = m.proposer;
    if (this.phase[p] !== PREPARING || m.number !== this.number[p]) {
      return; // a late reply to a round it has left
    }
    const promises = this.ptable.get(p, PROMISES) + 1;
    this.ptable.set(p, PROMISES, promises);
    if (m.other > this.best[p]) {
      // the acceptor had accepted something: remember the highest such
      this.best[p] = m.other;
      this.ptable.set(p, VALUE, m.value);
    }
    if (promises < this.majority) {
      return;
    }
    // Phase 2: propose the value of the highest-numbered proposal reported, or our own.
    const name = this.g.label(p);
    if (this.best[p] === 0) {
      this.ptable.set(p, VALUE, this.own[p]);
      this.t.note(
        `${name} has promises from a majority, and none of them has accepted anything: it may ` +
          `propose its own value, ${this.own[p]}`,
      );
    } else {
      const value = this.ptable.value(p, VALUE);
      this.t.note(
        `${name} has promises from a majority. The highest proposal they report as accepted ` +
          `is ${this.best[p]} with value ${value}, so ${name} must propose ${value}, not a value ` +
          'of its own',
      );
    }
    const value = this.ptable.get(p, VALUE);
    this.phase[p] = ACCEPTING;
    this.ptable.set(p, ACCEPTS, 0);
    this.g.markNode(p, 'active');
    for (let a = 0; a < this.acceptors; a++) {
      this.send(ACCEPT, p, a, this.number[p], value, 0);
    }
  }

  private onAccept(m: Message): void {
    const a = m.acceptor;
    const promised = this.atable.get(a, PROMISED);
    if (m.number >= promised) {
      this.atable.set(a, PROMISED, m.number);
      this.atable.set(a, ACCEPTED_NUMBER, m.number);
      this.atable.set(a, ACCEPTED_VALUE, m.value);
      this.g.markNode(this.proposers + a, 'path');
      this.send(ACCEPTED, m.proposer, a, m.number, m.value, 0);
    } else {
      this.send(REJECT, m.proposer, a, m.number, 0, promised);
    }
  }

  private onAccepted(m: Message): void {
    const p = m.proposer;
    if (this.phase[p] !== ACCEPTING || m.number !== this.number[p]) {
      return;
    }
    const accepts = this.ptable.get(p, ACCEPTS) + 1;
    this.ptable.set(p, ACCEPTS, accepts);
    if (accepts === this.majority) {
      this.phase[p] = LEARNED;
      this.g.markNode(p, 'done');
      if (this.chosen === 0) {
        this.chosen = m.value;
        this.t.set('chosen', m.value);
        this.t.note(
          `A majority has accepted proposal ${m.number}: the value ${m.value} is chosen, and every ` +
            'later proposal will carry it',
        );
      } else {
        this.t.note(
          `A majority has accepted proposal ${m.number} too, with the same value ${m.value}: ` +
            `${this.g.label(p)} learns it`,
        );
      }
    }
  }

  private onReject(m: Message): void {
    const p = m.proposer;
    this.highestSeen[p] = Math.max(this.highestSeen[p], m.other);
    if ((this.phase[p] !== PREPARING && this.phase[p] !== ACCEPTING) || m.number !== this.number[p]) {
      return;
    }
    this.phase[p] = BACKING_OFF;
    this.retryAt[p] = this.now + this.retry[p];
    this.g.markNode(p, 'rejected');
    this.t.note(
      `${this.g.label(this.proposers + m.acceptor)} has promised ${m.other}, so it rejects proposal ` +
        `${m.number}: ${this.g.label(p)} gives up this round and tries again in ${this.retry[p]} ticks`,
    );
  }

  private deliver(m: Message): void {
    this.showLink(m.proposer, m.acceptor);
    const toAcceptor = m.kind === PREPARE || m.kind === ACCEPT;
    if (toAcceptor && this.down.includes(m.acceptor)) {
      return; // lost: the acceptor has crashed
    }
    if (toAcceptor) {
      this.g.inspect(m.proposer, this.proposers + m.acceptor);
    } else {
      this.g.inspect(this.proposers + m.acceptor, m.proposer);
    }
    if (m.kind === PREPARE) {
      this.onPrepare(m);
    } else if (m.kind === PROMISE) {
      this.onPromise(m);
    } else if (m.kind === ACCEPT) {
      this.onAccept(m);
    } else if (m.kind === ACCEPTED) {
      this.onAccepted(m);
    } else {
      this.onReject(m);
    }
  }

  /** Is there anything to see at this tick: a proposer starting, a message arriving? */
  private busy(starts: number[]): boolean {
    for (let p = 0; p < this.proposers; p++) {
      if (starts[p] === this.now || this.retryAt[p] === this.now) {
        return true;
      }
    }
    for (const m of this.inFlight) {
      if (m.arrives === this.now) {
        return true;
      }
    }
    return false;
  }

  /** One unit of time: proposers that start or retry, then messages that arrive. */
  tick(starts: number[]): void {
    this.now += 1;
    if (this.busy(starts)) {
      this.t.set('time', this.now);
    }
    for (let p = 0; p < this.proposers; p++) {
      if (starts[p] === this.now || (this.retryAt[p] === this.now && this.phase[p] === BACKING_OFF)) {
        this.prepare(p);
      }
    }
    const arriving = this.inFlight.filter((m) => m.arrives === this.now);
    this.inFlight = this.inFlight.filter((m) => m.arrives !== this.now);
    for (const m of arriving) {
      this.deliver(m);
    }
  }
}

/** Run for the given number of ticks and return the state. Proposer p starts at tick starts[p]
 * (never if -1) and would like values[p] chosen. */
function paxos(
  g: TracedGraph,
  t: Tracer,
  values: number[],
  starts: number[],
  delays: number[][],
  retry: number[],
  down: number[],
  ticks: number,
): Paxos {
  const px = new Paxos(g, t, values, delays, retry, down);
  for (let k = 0; k < ticks; k++) {
    px.tick(starts);
  }
  return px;
}

interface Input {
  graph: GraphSpec;
  values: number[];
  starts: number[];
  delays: number[][];
  retry: number[];
  down: number[];
  ticks: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Preparing');
  t.legend('active', 'Accepting');
  t.legend('done', 'Learned');
  t.legend('rejected', 'Backing off');
  t.legend('visited', 'Promised');
  t.legend('path', 'Accepted');
  t.legend('pivot', 'Down');
  const g = t.graph('cluster', input.graph);
  paxos(g, t, input.values, input.starts, input.delays, input.retry, input.down, input.ticks);
}
