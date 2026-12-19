// Quorum replication: a key is kept on N replicas, a write is acknowledged once W of them have
// stored it, and a read answers once R of them have replied. Versions are numbered by the one client
// that writes, so the reader keeps the highest version it hears. When R + W > N every read quorum
// shares a replica with every write quorum, so a read sees the latest acknowledged write. After
// answering, the reader writes the newest copy back to any replica that replied with an older one (read
// repair). While a replica is down, the next node on the ring takes its copy with a hint saying whose it
// is, and hands it back when the replica returns (a sloppy quorum with hinted handoff).
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const VERSION = 0; // the columns of the replicas table
const VALUE = 1;
const HINT = 2;

/** The replica a target stands in for, or -1 if it is on the preference list itself. */
function ownerOf(targets: [number, number][], node: number): number {
  for (const [target, owner] of targets) {
    if (target === node) {
      return owner;
    }
  }
  return -1;
}

class Cluster {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly replicas: number; // nodes 0 .. replicas - 1 form the ring; the last node is the client
  private readonly client: number;
  private readonly n: number;
  private readonly r: number;
  private readonly w: number;
  private readonly version: number[]; // 0: the node holds no copy of the key
  private readonly value: number[];
  private readonly hint: number[]; // the replica a stand-in holds its copy for, or -1
  private readonly down: boolean[];
  private readonly shown: string[]; // the mark each node shows
  private labelled: number[] = []; // replicas whose link to the client carries a label
  private writes = 0; // the client numbers its writes: version 1 is the initial value
  private acknowledged = 0; // the version of the latest write that reached W replicas
  private readonly table: TracedGrid;

  constructor(g: TracedGraph, t: Tracer, n: number, r: number, w: number, initial: number) {
    this.g = g;
    this.t = t;
    this.replicas = g.size() - 1;
    this.client = this.replicas;
    this.n = n;
    this.r = r;
    this.w = w;
    this.version = new Array<number>(this.replicas).fill(0);
    this.value = new Array<number>(this.replicas).fill(0);
    this.hint = new Array<number>(this.replicas).fill(-1);
    this.down = new Array<boolean>(this.replicas).fill(false);
    this.shown = new Array<string>(this.replicas).fill('idle');
    this.table = t.table(
      'replicas',
      Array.from({ length: this.replicas }, (_, i) => g.label(i)),
      ['version', 'value', 'hint for'],
    );
    t.set('N', n);
    t.set('R', r);
    t.set('W', w);
    for (let i = 0; i < n; i++) {
      // the key's preference list: the first N nodes on the ring
      this.store(i, 1, initial);
    }
    this.acknowledged = 1;
    this.paint();
  }

  private store(node: number, version: number, value: number): void {
    this.version[node] = version;
    this.value[node] = value;
    this.table.set(node, VERSION, version);
    this.table.set(node, VALUE, value);
  }

  /** Store a version on a node unless it has a newer one; a stand-in also records whose copy it is. */
  private put(node: number, owner: number, version: number, value: number): void {
    if (version > this.version[node]) {
      this.store(node, version, value);
    }
    if (owner >= 0 && this.hint[node] !== owner) {
      this.hint[node] = owner;
      this.table.setText(node, HINT, this.g.label(owner));
    }
  }

  /** Mark every node: down, holding a hinted copy, up to date, stale, or holding nothing. */
  private paint(): void {
    const newest = Math.max(...this.version);
    for (let i = 0; i < this.replicas; i++) {
      let state: string;
      if (this.down[i]) {
        state = 'pivot';
      } else if (this.hint[i] >= 0) {
        state = 'frontier';
      } else if (this.version[i] === 0) {
        state = 'idle';
      } else if (this.version[i] === newest) {
        state = 'done';
      } else {
        state = 'rejected';
      }
      if (state !== this.shown[i]) {
        this.g.markNode(i, state);
        this.shown[i] = state;
      }
    }
  }

  private send(node: number, text: string): void {
    this.g.labelEdge(this.client, node, text);
    if (!this.labelled.includes(node)) {
      this.labelled.push(node);
    }
  }

  private clearLinks(): void {
    for (const node of this.labelled) {
      this.g.labelEdge(this.client, node, null);
    }
    this.labelled = [];
  }

  /** The first N nodes that are up, walking the ring from the key's home. A node beyond the
   * preference list stands in for the first replica of the list that is down: [node, for whom]. */
  private targets(): [number, number][] {
    const missing: number[] = [];
    for (let i = 0; i < this.n; i++) {
      if (this.down[i]) {
        missing.push(i);
      }
    }
    const chosen: [number, number][] = [];
    for (let i = 0; i < this.replicas; i++) {
      if (chosen.length === this.n) {
        break;
      }
      if (this.down[i]) {
        continue;
      }
      if (i < this.n) {
        chosen.push([i, -1]);
      } else {
        chosen.push([i, missing.shift()!]);
      }
    }
    return chosen;
  }

  /** Send the new version to every target; the ones in `replies` store it and acknowledge, in
   * that order. Return whether W acknowledgements came back. */
  write(value: number, replies: number[]): boolean {
    this.clearLinks();
    this.writes += 1;
    const version = this.writes + 1;
    this.t.set('operation', `write ${value} as version ${version}`);
    const targets = this.targets();
    for (const [node, owner] of targets) {
      this.send(node, `put #${version}`);
      if (owner >= 0) {
        this.t.note(
          `${this.g.label(owner)} is down: ${this.g.label(node)} takes its copy, with a hint ` +
            `that it belongs to ${this.g.label(owner)}`,
        );
      }
    }
    let acks = 0;
    for (const node of replies) {
      const owner = ownerOf(targets, node);
      this.g.inspect(this.client, node);
      this.put(node, owner, version, value);
      this.send(node, 'ack');
      acks += 1;
      if (acks === this.w) {
        this.acknowledged = version;
        this.t.set('acknowledged', version);
        this.t.note(`W = ${this.w} acknowledged: the client is told the write succeeded`);
      }
    }
    this.paint();
    const lost = targets.filter(([node]) => !replies.includes(node)).map(([node]) => this.g.label(node));
    if (lost.length > 0) {
      if (lost.length === 1) {
        this.t.note(`The put to ${lost[0]} is lost: it keeps the older version`);
      } else {
        this.t.note(`The puts to ${lost.join(', ')} are lost: they keep the older version`);
      }
    }
    if (acks === 0) {
      this.t.note(`No acknowledgements of W = ${this.w}: the write failed`);
    } else if (acks < this.w) {
      const kept = replies.map((node) => this.g.label(node)).join(', ');
      this.t.note(
        `Only ${acks} of W = ${this.w} acknowledged: the client is told the write failed, yet ` +
          `version ${version} stays on ${kept} and nothing removes it`,
      );
    }
    return acks >= this.w;
  }

  /** Ask every target; answer with the newest of the first R replies, then repair every replica
   * that replied with an older version. Return the value read, or -1 if fewer than R replied. */
  read(replies: number[]): number {
    this.clearLinks();
    this.t.set('operation', 'read');
    const targets = this.targets();
    for (const [node] of targets) {
      this.send(node, 'get');
    }
    let answer = -1;
    let best = -1;
    replies.forEach((node, k) => {
      this.g.inspect(node, this.client);
      const version = this.table.get(node, VERSION);
      const value = this.table.get(node, VALUE);
      this.send(node, version > 0 ? `#${version} = ${value}` : 'no copy');
      if (k < this.r && version > best) {
        best = version;
        answer = value;
      }
      if (k === this.r - 1) {
        this.t.set('read', answer);
        if (best < this.acknowledged) {
          this.t.note(
            `Replies from R = ${this.r}: the newest is version ${best}, so the read returns ` +
              `${answer}, a stale value, though version ${this.acknowledged} was acknowledged`,
          );
        } else {
          this.t.note(`Replies from R = ${this.r}: the newest is version ${best}, so the read returns ${answer}`);
        }
      }
    });
    if (replies.length < this.r) {
      this.t.note(`Only ${replies.length} of R = ${this.r} replied: the read fails`);
      return -1;
    }
    const newest = Math.max(...replies.map((node) => this.version[node]));
    const source = replies.find((node) => this.version[node] === newest)!;
    for (const node of replies) {
      if (this.version[node] < newest) {
        const owner = ownerOf(targets, node);
        this.put(node, owner, newest, this.value[source]);
        this.send(node, `repair #${newest}`);
        this.t.note(
          `Read repair: ${this.g.label(node)} answered with an older version, so it is sent version ${newest}`,
        );
      }
    }
    this.paint();
    return answer;
  }

  fail(node: number): void {
    this.clearLinks();
    this.down[node] = true;
    this.t.set('operation', `${this.g.label(node)} goes down`);
    this.paint();
  }

  /** The node comes back; every stand-in holding a copy for it hands the copy over and drops it. */
  recover(node: number): void {
    this.clearLinks();
    this.down[node] = false;
    this.t.set('operation', `${this.g.label(node)} comes back`);
    for (let holder = 0; holder < this.replicas; holder++) {
      if (this.hint[holder] !== node) {
        continue;
      }
      const linked = this.g
        .edges()
        .some(({ u, v }) => (u === holder && v === node) || (u === node && v === holder));
      if (!linked) {
        this.g.addEdge(holder, node);
      }
      this.g.labelEdge(holder, node, `handoff #${this.version[holder]}`);
      if (this.version[holder] > this.version[node]) {
        this.store(node, this.version[holder], this.value[holder]);
      }
      this.t.note(
        `Hinted handoff: ${this.g.label(holder)} gives ${this.g.label(node)} the copy it kept for it, ` +
          'then deletes its own',
      );
      this.hint[holder] = -1;
      this.version[holder] = 0;
      this.value[holder] = 0;
      this.table.clear(holder, VERSION);
      this.table.clear(holder, VALUE);
      this.table.clear(holder, HINT);
      if (linked) {
        this.g.labelEdge(holder, node, null);
      } else {
        this.g.removeEdge(holder, node);
      }
    }
    this.paint();
  }
}

/** An operation with its replies and node named by number. */
interface Operation {
  op: string;
  value?: number;
  replies?: number[];
  node?: number;
}

/** Apply the operations in order and return the cluster. Replies name nodes by number. */
function replicate(
  g: TracedGraph,
  t: Tracer,
  n: number,
  r: number,
  w: number,
  initial: number,
  ops: Operation[],
): Cluster {
  const cluster = new Cluster(g, t, n, r, w, initial);
  for (const op of ops) {
    if (op.op === 'write') {
      cluster.write(op.value!, op.replies!);
    } else if (op.op === 'read') {
      cluster.read(op.replies!);
    } else if (op.op === 'down') {
      cluster.fail(op.node!);
    } else {
      cluster.recover(op.node!);
    }
  }
  return cluster;
}

interface Input {
  graph: GraphSpec;
  n: number;
  r: number;
  w: number;
  initial: number;
  ops: { op: string; value?: number; replies?: string[]; node?: string }[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Up to date');
  t.legend('rejected', 'Stale');
  t.legend('frontier', 'Holds a hint');
  t.legend('pivot', 'Down');
  const g = t.graph('ring', input.graph);
  const labels = Array.from({ length: g.size() }, (_, i) => g.label(i));
  const ops: Operation[] = [];
  for (const op of input.ops) {
    if (op.op === 'write' || op.op === 'read') {
      const replies = op.replies!.map((name) => labels.indexOf(name));
      ops.push({ op: op.op, value: op.value ?? 0, replies });
    } else {
      ops.push({ op: op.op, node: labels.indexOf(op.node!) });
    }
  }
  replicate(g, t, input.n, input.r, input.w, input.initial, ops);
}
