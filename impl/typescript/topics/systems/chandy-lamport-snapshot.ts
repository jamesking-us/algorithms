// Chandy-Lamport snapshot: record a consistent global state of processes that keep passing messages
// over FIFO channels, without stopping them. The initiator records its own state and sends a marker on
// every outgoing channel. A process that receives its first marker records its state, sends markers on
// all its outgoing channels, and starts recording what arrives on its other incoming channels; each
// channel's recording stops when the marker comes down it. What a channel recorded is what was in
// flight across the cut.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const MARKER = -1; // a message is a number of tokens, or the marker
const RECORDED = 0; // the column of the snapshot table

class Snapshot {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly n: number;
  readonly tokens: number[];
  private readonly channels: [number, number][]; // channel c runs from process u to process v
  private readonly queue: number[][]; // oldest message first
  readonly stateRecorded: boolean[];
  private readonly recording: boolean[];
  readonly snapshot: TracedGrid;

  constructor(g: TracedGraph, t: Tracer, tokens: number[]) {
    this.g = g;
    this.t = t;
    this.n = g.size();
    this.tokens = [...tokens];
    this.channels = g.edges().map(({ u, v }) => [u, v]);
    this.queue = this.channels.map(() => []);
    this.stateRecorded = new Array<boolean>(this.n).fill(false);
    this.recording = new Array<boolean>(this.channels.length).fill(false);
    this.snapshot = t.table(
      'snapshot',
      [
        ...Array.from({ length: this.n }, (_, p) => g.label(p)),
        ...this.channels.map(([u, v]) => `${g.label(u)} to ${g.label(v)}`),
      ],
      ['recorded'],
    );
    for (let p = 0; p < this.n; p++) {
      g.setValue(p, this.tokens[p]);
    }
    t.set(
      'tokens',
      this.tokens.reduce((a, b) => a + b, 0),
    );
  }

  channel(u: number, v: number): number {
    return this.channels.findIndex(([a, b]) => a === u && b === v);
  }

  /** Label a channel with what is in it, the next message to arrive first; M is a marker. */
  private show(c: number): void {
    const [u, v] = this.channels[c];
    if (this.queue[c].length > 0) {
      this.g.labelEdge(u, v, this.queue[c].map((m) => (m === MARKER ? 'M' : String(m))).join(' '));
    } else {
      this.g.labelEdge(u, v, null);
    }
  }

  private send(u: number, v: number, message: number): void {
    const c = this.channel(u, v);
    this.queue[c].push(message);
    this.show(c);
  }

  /** Process p sends some of its tokens to q. */
  transfer(p: number, q: number, amount: number): void {
    this.tokens[p] -= amount;
    this.g.setValue(p, this.tokens[p]);
    this.send(p, q, amount);
  }

  /** Process p records its own state, sends a marker on every outgoing channel and starts recording
   * every incoming channel except `via`, the one its first marker came down (-1 for the initiator). */
  recordState(p: number, via: number): void {
    this.stateRecorded[p] = true;
    this.snapshot.set(p, RECORDED, this.tokens[p]);
    this.g.markNode(p, 'done');
    for (const [u, v] of this.channels) {
      if (u === p) {
        this.send(p, v, MARKER);
      }
    }
    this.channels.forEach(([u, v], c) => {
      if (v === p && c !== via) {
        this.recording[c] = true;
        this.snapshot.set(this.n + c, RECORDED, 0);
        this.g.markEdge(u, v, 'frontier');
      }
    });
  }

  /** The oldest message on channel c arrives. */
  receive(c: number): void {
    const [u, v] = this.channels[c];
    const message = this.queue[c].shift()!;
    this.g.inspect(u, v);
    this.show(c);
    if (message === MARKER) {
      if (!this.stateRecorded[v]) {
        this.t.note(
          `${this.g.label(v)} gets its first marker, from ${this.g.label(u)}: it records its ` +
            `${this.tokens[v]} tokens, and the channel from ${this.g.label(u)} as empty`,
        );
        this.snapshot.set(this.n + c, RECORDED, 0);
        this.finishChannel(c);
        this.recordState(v, c);
      } else {
        this.recording[c] = false;
        this.finishChannel(c);
      }
      return;
    }
    this.tokens[v] += message;
    this.g.setValue(v, this.tokens[v]);
    if (this.recording[c]) {
      // sent before u recorded its state, received after v recorded its own
      const recorded = this.snapshot.get(this.n + c, RECORDED);
      this.snapshot.set(this.n + c, RECORDED, recorded + message);
      this.t.note(
        `This message of ${message} was in flight across the cut: it goes into the record of the ` +
          `channel from ${this.g.label(u)} to ${this.g.label(v)}`,
      );
    }
  }

  private finishChannel(c: number): void {
    const [u, v] = this.channels[c];
    this.g.markEdge(u, v, 'done');
    this.snapshot.mark(this.n + c, RECORDED, 'done');
  }

  /** Deliver everything still in the channels, a message from each in turn, so every marker arrives. */
  drain(): void {
    while (this.queue.some((q) => q.length > 0)) {
      for (let c = 0; c < this.channels.length; c++) {
        if (this.queue[c].length > 0) {
          this.receive(c);
        }
      }
    }
  }
}

type Event = ['send', number, number, number] | ['receive', number, number] | ['snapshot', number];

/** Play the events, then drain the channels, and return the snapshot. An event is ["send", p, q, k]
 * (p sends k tokens to q), ["receive", p, q] (the oldest message from p to q arrives) or ["snapshot", p]
 * (p starts a snapshot). */
function chandyLamport(g: TracedGraph, t: Tracer, tokens: number[], events: Event[]): Snapshot {
  const s = new Snapshot(g, t, tokens);
  for (const event of events) {
    if (event[0] === 'send') {
      s.transfer(event[1], event[2], event[3]);
    } else if (event[0] === 'receive') {
      s.receive(s.channel(event[1], event[2]));
    } else if (!s.stateRecorded[event[1]]) {
      t.note(
        `${g.label(event[1])} starts a snapshot: it records its ${s.tokens[event[1]]} tokens and sends ` +
          'a marker on each of its outgoing channels',
      );
      s.recordState(event[1], -1);
    }
  }
  s.drain();
  let total = 0;
  for (let row = 0; row < s.snapshot.rows(); row++) {
    total += s.snapshot.get(row, RECORDED);
  }
  t.set('tokens in snapshot', total);
  t.note(
    `The snapshot holds ${total} tokens, as many as the system has always had: no token is counted ` +
      'twice and none is missed',
  );
  return s;
}

export function run(input: { graph: GraphSpec; tokens: number[]; events: Event[] }, t: Tracer): void {
  t.legend('frontier', 'Recording');
  t.legend('done', 'Recorded');
  const g = t.graph('processes', input.graph);
  chandyLamport(g, t, input.tokens, input.events);
}
