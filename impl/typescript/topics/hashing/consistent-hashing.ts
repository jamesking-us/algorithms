// Consistent hashing: servers and keys are hashed onto the same ring, and a key belongs to
// the first server at or after it. When a server joins or leaves, only the keys next to it move.
import { fmath, type TracedArray, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

const RING = 64; // positions on the ring, numbered clockwise from the top
const RADIUS = 0.8; // of the ring as it is drawn

/**
 * A 32-bit number computed from every letter of the name, then scrambled.
 *
 * Without the scrambling, names that differ in one letter would land side by side.
 * `>>> 0` reads a result as an unsigned 32-bit number, and `Math.imul` multiplies modulo 2^32.
 */
export function hashOf(name: string): number {
  let h = 0;
  for (const letter of name) {
    h = (h * 37 + letter.codePointAt(0)!) >>> 0; // keep 32 bits: the same in every language
  }
  h = (h ^ (h >>> 16)) >>> 0;
  h = Math.imul(h, 0x85ebca6b) >>> 0;
  h = (h ^ (h >>> 13)) >>> 0;
  h = Math.imul(h, 0xc2b2ae35) >>> 0;
  h = (h ^ (h >>> 16)) >>> 0;
  return h;
}

/** Where a name falls on the ring. */
function positionOf(name: string): number {
  return hashOf(name) % RING;
}

/**
 * Servers on a ring, each at `replicas` points, and the keys each one holds.
 *
 * `points` holds the ring positions of the server points in increasing order, and
 * `owner[i]` is the number of the server whose point is at `points[i]`.
 */
export class HashRing {
  private readonly t: Tracer;
  private readonly names: string[]; // every server that may ever join: its number is its place in this list
  private readonly replicas: number;
  private readonly circle: TracedPlane;
  private readonly points: TracedArray;
  private readonly load: TracedGrid;
  private size = 0; // server points on the ring
  private readonly owner: number[] = [];
  private readonly dot: number[] = []; // dot[i] is the mark on the circle for points[i]
  private readonly taken: boolean[]; // ring positions that hold a server point
  private readonly joined: boolean[];
  servers = 0;
  readonly keys: string[] = []; // every key stored, in order of arrival
  private readonly keyPosition: number[] = [];
  private readonly keyDot: number[] = [];
  private readonly held: number[][]; // held[s]: the keys server s holds, as numbers into `keys`

  constructor(t: Tracer, names: string[], replicas: number) {
    this.t = t;
    this.names = names;
    this.replicas = replicas;
    this.circle = t.plane('circle', { x_min: -1, x_max: 1, y_min: -1, y_max: 1 });
    this.points = t.array('points', new Array<number>(replicas * names.length).fill(0));
    this.load = t.table('load', ['keys'], names);
    const ring: [number, number][] = [];
    for (let position = 0; position < RING; position++) {
      ring.push(this.at(position));
    }
    this.circle.path('ring', ring, true);
    this.points.extent(0, this.points.size());
    this.taken = new Array<boolean>(RING).fill(false);
    this.joined = new Array<boolean>(names.length).fill(false);
    this.held = names.map((): number[] => []);
  }

  /** The place on the circle of a ring position: 0 at the top, going clockwise. */
  private at(position: number): [number, number] {
    const angle = (2.0 * fmath.PI * position) / RING;
    return [RADIUS * fmath.sin(angle), RADIUS * fmath.cos(angle)];
  }

  /** Binary search for the first server point at or after a position, wrapping round to the first of all. */
  private successor(position: number): number {
    let lo = 0;
    let hi = this.size;
    while (lo < hi) {
      const mid = Math.floor((lo + hi) / 2);
      if (this.points.get(mid) < position) {
        lo = mid + 1;
      } else {
        hi = mid;
      }
    }
    if (lo === this.size) {
      lo = 0; // past the last point: carry on round to the first
    }
    this.points.pointer('found', lo);
    return lo;
  }

  /** The number of the server a key belongs to. There must be a server on the ring. */
  locate(key: string): number {
    const position = positionOf(key);
    this.t.set('hash', `${key} -> ${position}`);
    return this.owner[this.successor(position)];
  }

  /** Store a key on the server it belongs to, and return that server's number. */
  put(key: string): number {
    if (this.keys.includes(key)) {
      return this.locate(key); // stored already: it is where a lookup finds it
    }
    const position = positionOf(key);
    this.t.set('hash', `${key} -> ${position}`);
    const [x, y] = this.at(position);
    const dot = this.circle.add(x, y, key);
    const i = this.successor(position);
    const server = this.owner[i];
    this.circle.pair(dot, this.dot[i]);
    this.circle.group(dot, server);
    this.keys.push(key);
    this.keyPosition.push(position);
    this.keyDot.push(dot);
    this.held[server].push(this.keys.length - 1);
    this.load.set(0, server, this.held[server].length);
    return server;
  }

  /** Find the server a key belongs to, as a client would. */
  lookup(key: string): number {
    const server = this.locate(key);
    this.t.note(`${key} is at ${positionOf(key)}: the first server point at or after it belongs to ${this.names[server]}`);
    return server;
  }

  /** Put a server on the ring. Returns how many keys moved to it. */
  join(server: number): number {
    if (this.joined[server]) {
      return 0;
    }
    this.joined[server] = true;
    this.servers += 1;
    this.load.set(0, server, 0);
    let moved = 0;
    for (let replica = 1; replica < this.replicas + 1; replica++) {
      const point = `${this.names[server]}_${replica}`;
      let position = positionOf(point);
      while (this.taken[position]) {
        position = (position + 1) % RING; // that position has a server point already: take the next
      }
      this.taken[position] = true;
      this.t.set('hash', `${point} -> ${position}`);
      const i = this.insert(position, server);
      moved += this.takeOver(i);
    }
    return moved;
  }

  /** Add a server point, keeping the points in order. Returns where it went. */
  private insert(position: number, server: number): number {
    let i = this.size;
    while (i > 0 && this.points.peek(i - 1) > position) {
      this.points.set(i, this.points.peek(i - 1)); // shift the later points up to make room
      i -= 1;
    }
    this.points.set(i, position);
    this.size += 1;
    const [x, y] = this.at(position);
    const dot = this.circle.add(x, y, this.names[server], 'diamond');
    this.circle.group(dot, server);
    this.owner.splice(i, 0, server);
    this.dot.splice(i, 0, dot);
    return i;
  }

  /** Move to the new point at `points[i]` the keys between the point before it and itself. */
  private takeOver(i: number): number {
    if (this.size === 1) {
      return 0;
    }
    const server = this.owner[i];
    const after = this.owner[(i + 1) % this.size]; // until now these keys went on to the next point
    if (after === server) {
      return 0;
    }
    const before = this.points.peek((i + this.size - 1) % this.size);
    const position = this.points.peek(i);
    const moving = this.held[after].filter((k) => inArc(this.keyPosition[k], before, position));
    if (moving.length === 0) {
      return 0;
    }
    this.circle.path('arc', this.arc(before, position), false, 'active');
    const listed = moving.map((k) => this.keys[k]).join(', ');
    this.t.note(`${this.names[server]} takes the keys after ${before} up to ${position} from ${this.names[after]}: ${listed}`);
    for (const k of moving) {
      this.circle.group(this.keyDot[k], server);
      this.held[server].push(k);
    }
    this.held[after] = this.held[after].filter((k) => !moving.includes(k));
    this.load.set(0, after, this.held[after].length);
    this.load.set(0, server, this.held[server].length);
    this.circle.path('arc', []);
    return moving.length;
  }

  /** The stretch of the ring from one position clockwise to another. */
  private arc(before: number, position: number): [number, number][] {
    const arc = [this.at(before)];
    while (before !== position) {
      before = (before + 1) % RING;
      arc.push(this.at(before));
    }
    return arc;
  }

  /** Take a server off the ring. Its keys go to whichever server now follows them. Returns how many. */
  leave(server: number): number {
    if (!this.joined[server] || this.servers === 1) {
      return 0;
    }
    this.joined[server] = false;
    this.servers -= 1;
    let i = 0;
    while (i < this.size) {
      if (this.owner[i] === server) {
        this.remove(i);
      } else {
        i += 1;
      }
    }
    const orphans = this.held[server];
    this.held[server] = [];
    this.load.set(0, server, 0);
    if (orphans.length > 0) {
      this.t.note(`${this.names[server]} has left: each of its keys goes on round the ring to the next server point`);
    }
    for (const k of orphans) {
      const j = this.successor(this.keyPosition[k]);
      const heir = this.owner[j];
      this.circle.pair(this.keyDot[k], this.dot[j]);
      this.circle.group(this.keyDot[k], heir);
      this.held[heir].push(k);
      this.load.set(0, heir, this.held[heir].length);
    }
    return orphans.length;
  }

  /** Take the server point at `points[i]` off the ring and close the gap. */
  private remove(i: number): void {
    this.taken[this.points.peek(i)] = false;
    this.circle.remove(this.dot[i]);
    for (let j = i; j < this.size - 1; j++) {
      this.points.set(j, this.points.peek(j + 1));
    }
    this.size -= 1;
    this.points.extent(this.size, this.points.size());
    this.owner.splice(i, 1);
    this.dot.splice(i, 1);
  }

  /** How many of the keys would change server under `hash mod servers` when the number of servers changes. */
  movedByModulo(before: number, after: number): number {
    return this.keys.filter((key) => hashOf(key) % before !== hashOf(key) % after).length;
  }

  /** The keys each server holds, in the order they came to it, untraced. */
  holdings(): string[][] {
    return this.held.map((held) => held.map((k) => this.keys[k]));
  }

  /** Every server point as [position, server number], in ring order, untraced. */
  ringPoints(): [number, number][] {
    const points: [number, number][] = [];
    for (let i = 0; i < this.size; i++) {
      points.push([this.points.peek(i), this.owner[i]]);
    }
    return points;
  }
}

/** Whether a ring position lies after `before` and at or before `upto`, going clockwise. */
function inArc(position: number, before: number, upto: number): boolean {
  if (before < upto) {
    return before < position && position <= upto;
  }
  return position > before || position <= upto; // the arc passes the top of the ring
}

interface Input {
  servers: string[];
  replicas: number;
  operations: [string, string][];
}

export function run(input: Input, t: Tracer): void {
  const names = input.servers;
  const ring = new HashRing(t, names, input.replicas);
  for (const [name, what] of input.operations) {
    if (name === 'join') {
      const servers = ring.servers;
      const moved = ring.join(names.indexOf(what));
      if (servers > 0 && ring.servers > servers && ring.keys.length > 0) {
        const modulo = ring.movedByModulo(servers, servers + 1);
        t.note(
          `${moved} of ${ring.keys.length} keys moved to ${what}. ` +
            `Under hash mod servers, going from ${servers} to ${servers + 1} would move ${modulo} of them`,
        );
      }
    } else if (name === 'leave') {
      const servers = ring.servers;
      const moved = ring.leave(names.indexOf(what));
      if (ring.servers < servers && ring.keys.length > 0) {
        const modulo = ring.movedByModulo(servers, servers - 1);
        t.note(
          `${moved} of ${ring.keys.length} keys moved off ${what}. ` +
            `Under hash mod servers, going from ${servers} to ${servers - 1} would move ${modulo} of them`,
        );
      }
    } else if (name === 'put' && ring.servers > 0) {
      ring.put(what);
    } else if (name === 'lookup' && ring.servers > 0) {
      ring.lookup(what);
    }
  }
}
