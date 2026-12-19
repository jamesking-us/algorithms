// Bully leader election: every process has a distinct id, and the live process with the highest id
// should be coordinator. A process that finds the coordinator gone sends an election message to every
// process with a higher id. Any of them that is alive answers, which tells the sender to stand aside,
// and holds an election of its own. A process that hears no answer before its timeout has the highest
// live id: it becomes coordinator and announces it to everyone below.
import { Prng, type GraphSpec, type TracedGraph, type Tracer } from '#algoviz';

const IDLE = 0;
const ELECTING = 1;
const WAITING = 2;
const COORDINATOR = 3;
const DOWN = 4;
const ELECTION = 0; // kinds of message
const ANSWER = 1;
const ANNOUNCE = 2;
const KIND_NAMES = ['election', 'answer', 'coordinator'];

interface Message {
  kind: number;
  sender: number;
  receiver: number;
  arrives: number;
}

type Crash = [number, number, number];
type Detection = [number, number];

class Bully {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly prng: Prng;
  private readonly delay: number; // a message takes 1 .. delay ticks
  private readonly timeout: number; // how long to wait for an answer: at least a round trip, 2 * delay
  private readonly n: number; // process p has id p + 1
  private now = 0;
  private readonly state: number[];
  private readonly coordinator: number[]; // whom each process takes to be coordinator
  private readonly deadline: number[];
  private inFlight: Message[] = []; // in the order they were sent

  constructor(g: TracedGraph, t: Tracer, prng: Prng, delay: number, timeout: number) {
    this.g = g;
    this.t = t;
    this.prng = prng;
    this.delay = delay;
    this.timeout = timeout;
    this.n = g.size();
    this.state = new Array<number>(this.n).fill(IDLE);
    this.coordinator = new Array<number>(this.n).fill(this.n - 1);
    this.deadline = new Array<number>(this.n).fill(-1);
    for (let p = 0; p < this.n; p++) {
      g.setValue(p, this.n); // everyone starts out following the highest id
    }
    this.state[this.n - 1] = COORDINATOR;
    g.markNode(this.n - 1, 'done');
  }

  private send(kind: number, sender: number, receiver: number): void {
    const arrives = this.now + 1 + this.prng.nextInt(this.delay);
    this.inFlight.push({ kind, sender, receiver, arrives });
    this.g.labelEdge(sender, receiver, KIND_NAMES[kind]);
  }

  /** Label the link between u and v with the oldest message still on it, if any. */
  private showLink(u: number, v: number): void {
    for (const m of this.inFlight) {
      if ((m.sender === u && m.receiver === v) || (m.sender === v && m.receiver === u)) {
        this.g.labelEdge(u, v, KIND_NAMES[m.kind]);
        return;
      }
    }
    this.g.labelEdge(u, v, null);
  }

  /** Challenge every process with a higher id, and wait for an answer. */
  private startElection(p: number): void {
    this.state[p] = ELECTING;
    this.g.markNode(p, 'frontier');
    this.deadline[p] = this.now + this.timeout;
    for (let q = p + 1; q < this.n; q++) {
      this.send(ELECTION, p, q);
    }
  }

  private becomeCoordinator(p: number): void {
    this.state[p] = COORDINATOR;
    this.deadline[p] = -1;
    this.coordinator[p] = p;
    this.g.markNode(p, 'done');
    this.g.setValue(p, p + 1);
    for (let q = 0; q < p; q++) {
      this.send(ANNOUNCE, p, q);
    }
  }

  private deliver(m: Message): void {
    this.showLink(m.sender, m.receiver);
    const r = m.receiver;
    if (this.state[r] === DOWN) {
      return; // lost: nobody is listening
    }
    this.g.inspect(m.sender, r);
    if (m.kind === ELECTION) {
      this.send(ANSWER, r, m.sender); // "I am alive and outrank you"
      if (this.state[r] === IDLE || this.state[r] === COORDINATOR) {
        this.startElection(r);
      }
    } else if (m.kind === ANSWER) {
      if (this.state[r] === ELECTING) {
        this.state[r] = WAITING; // someone higher is alive: wait for its announcement
        this.g.markNode(r, 'visited');
        this.deadline[r] = this.now + 2 * this.timeout; // the winner's own timeout and a round trip
      }
    } else {
      if (m.sender < r) {
        if (this.state[r] === IDLE || this.state[r] === COORDINATOR) {
          this.t.note(
            `${this.g.label(m.sender)} claims to be coordinator, but ${this.g.label(r)} has a ` +
              'higher id and challenges it',
          );
          this.startElection(r);
        }
        return;
      }
      this.state[r] = IDLE;
      this.deadline[r] = -1;
      this.coordinator[r] = m.sender;
      this.g.markNode(r, 'idle');
      this.g.setValue(r, m.sender + 1);
    }
  }

  /** Is there anything to see at this tick: a message arriving, a timer firing, a crash? */
  private busy(crashes: Crash[], detections: Detection[]): boolean {
    for (const m of this.inFlight) {
      if (m.arrives === this.now) {
        return true;
      }
    }
    for (let p = 0; p < this.n; p++) {
      if (this.deadline[p] === this.now) {
        return true;
      }
    }
    for (const [, down, up] of crashes) {
      if (down === this.now || up === this.now) {
        return true;
      }
    }
    for (const [, at] of detections) {
      if (at === this.now) {
        return true;
      }
    }
    return false;
  }

  /** One unit of time: crashes and restarts, then processes that notice the coordinator is gone,
   * then messages that arrive, then timers that run out. */
  tick(crashes: Crash[], detections: Detection[]): void {
    this.now += 1;
    if (this.busy(crashes, detections)) {
      this.t.set('time', this.now);
    }
    for (const [process, down, up] of crashes) {
      if (down === this.now) {
        this.state[process] = DOWN;
        this.deadline[process] = -1;
        this.g.markNode(process, 'rejected');
        this.t.note(`${this.g.label(process)} crashes`);
      } else if (up === this.now) {
        this.t.note(`${this.g.label(process)} restarts and holds an election at once`);
        this.startElection(process);
      }
    }
    for (const [process, at] of detections) {
      if (at === this.now && this.state[process] === IDLE) {
        this.t.note(
          `${this.g.label(process)} gets no reply from coordinator ` +
            `${this.g.label(this.coordinator[process])} and starts an election`,
        );
        this.startElection(process);
      }
    }
    const arriving = this.inFlight.filter((m) => m.arrives === this.now);
    this.inFlight = this.inFlight.filter((m) => m.arrives !== this.now);
    for (const m of arriving) {
      this.deliver(m);
    }
    for (let p = 0; p < this.n; p++) {
      if (this.deadline[p] !== this.now) {
        continue;
      }
      if (this.state[p] === ELECTING) {
        this.t.note(
          `No answer reached ${this.g.label(p)} within ${this.timeout} ticks: no live process outranks ` +
            'it, so it is coordinator',
        );
        this.becomeCoordinator(p);
      } else if (this.state[p] === WAITING) {
        this.t.note(
          `${this.g.label(p)} was answered but never told who won: the process above it must have ` +
            'failed, so it starts again',
        );
        this.startElection(p);
      }
    }
  }
}

/** Run the processes for the given number of ticks and return them. crashes lists [process, tick it
 * goes down, tick it comes back or -1]; detections lists [process, tick it finds the coordinator gone]. */
function elect(
  g: TracedGraph,
  t: Tracer,
  seed: number,
  delay: number,
  timeout: number,
  ticks: number,
  crashes: Crash[],
  detections: Detection[],
): Bully {
  const bully = new Bully(g, t, new Prng(seed), delay, timeout);
  for (let k = 0; k < ticks; k++) {
    bully.tick(crashes, detections);
  }
  return bully;
}

interface Input {
  graph: GraphSpec;
  seed: number;
  delay: number;
  timeout: number;
  ticks: number;
  crashes: Crash[];
  detections: Detection[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Electing');
  t.legend('visited', 'Outranked');
  t.legend('done', 'Coordinator');
  t.legend('rejected', 'Down');
  const g = t.graph('processes', input.graph);
  elect(g, t, input.seed, input.delay, input.timeout, input.ticks, input.crashes, input.detections);
}
