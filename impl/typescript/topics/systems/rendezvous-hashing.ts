// Rendezvous hashing (highest random weight): a key scores every server with a hash of the pair
// and belongs to the server with the highest score. When a server leaves, only its own keys move,
// each to its runner-up; when one joins, it takes only the keys on which it now scores highest.
import type { TracedBuckets, TracedGrid, Tracer } from '#algoviz';

/** A 32-bit number computed from every letter of the text, then scrambled so that texts
 * differing in one letter get unrelated numbers. */
function hashOf(text: string): number {
  let h = 0;
  for (let i = 0; i < text.length; i++) {
    h = (h * 37 + text.charCodeAt(i)) >>> 0; // keep 32 bits: the same in every language
  }
  h = (h ^ (h >>> 16)) >>> 0;
  h = Math.imul(h, 0x85ebca6b) >>> 0;
  h = (h ^ (h >>> 13)) >>> 0;
  h = Math.imul(h, 0xc2b2ae35) >>> 0;
  h = (h ^ (h >>> 16)) >>> 0;
  return h;
}

/** The weight of a key on a server: a hash of the two names together, from 0 to 999. */
function score(key: string, server: string): number {
  return hashOf(`${key}@${server}`) % 1000;
}

class Rendezvous {
  private readonly t: Tracer;
  private readonly servers: string[]; // every server that may ever be up: its number is its place here
  readonly keys: string[];
  private readonly scores: TracedGrid;
  private readonly holders: TracedBuckets;
  readonly up: boolean[];
  private readonly left: boolean[]; // has left at some time, so its column is struck out
  private readonly owner: number[];

  constructor(t: Tracer, servers: string[], keys: string[]) {
    this.t = t;
    this.servers = servers;
    this.keys = keys;
    this.scores = t.table('scores', keys, servers);
    this.holders = t.buckets('servers', servers.length, servers);
    this.up = new Array<boolean>(servers.length).fill(false);
    this.left = new Array<boolean>(servers.length).fill(false);
    this.owner = new Array<number>(keys.length).fill(-1);
  }

  /** Score key k on every server that is up and give it to the highest. Ties go to the earlier server. */
  place(k: number): number {
    let best = -1;
    let bestScore = -1;
    for (let s = 0; s < this.servers.length; s++) {
      if (this.up[s]) {
        const value = score(this.keys[k], this.servers[s]);
        this.scores.set(k, s, value);
        if (value > bestScore) {
          best = s;
          bestScore = value;
        }
      }
    }
    this.assign(k, best);
    return best;
  }

  /** Move key k to server s: out of its old server's list, into the new one's. */
  private assign(k: number, s: number): void {
    const old = this.owner[k];
    if (old >= 0) {
      if (this.up[old]) {
        this.scores.mark(k, old, 'idle'); // a server that has gone keeps its column struck out
      }
      for (let i = 0; i < this.holders.size(old); i++) {
        if (this.holders.peekKey(old, i) === k) {
          this.holders.remove(old, i);
          break;
        }
      }
    }
    this.owner[k] = s;
    this.scores.mark(k, s, 'done');
    this.holders.put(s, k, null, this.keys[k]);
  }

  /** Take a server away. Each of its keys goes to the best of the servers still up, read from
   * the scores already known; no other key moves. Return how many keys moved. */
  leave(s: number): number {
    this.up[s] = false;
    this.left[s] = true;
    for (let k = 0; k < this.keys.length; k++) {
      this.scores.mark(k, s, 'rejected');
    }
    let moved = 0;
    for (let k = 0; k < this.keys.length; k++) {
      if (this.owner[k] !== s) {
        continue;
      }
      let best = -1;
      let bestScore = -1;
      for (let other = 0; other < this.servers.length; other++) {
        if (this.up[other]) {
          const value = this.scores.get(k, other);
          if (value > bestScore) {
            best = other;
            bestScore = value;
          }
        }
      }
      this.assign(k, best);
      moved += 1;
    }
    return moved;
  }

  /** Bring a server up. It scores every key, and takes a key only where it beats the key's
   * present owner. Return how many keys moved. */
  join(s: number): number {
    this.up[s] = true;
    let moved = 0;
    for (let k = 0; k < this.keys.length; k++) {
      if (this.left[s]) {
        this.scores.mark(k, s, 'idle');
      }
      const value = score(this.keys[k], this.servers[s]);
      this.scores.set(k, s, value);
      const current = this.scores.get(k, this.owner[k]);
      if (value > current || (value === current && s < this.owner[k])) {
        this.assign(k, s);
        moved += 1;
      }
    }
    this.left[s] = false;
    return moved;
  }

  /** Find a key's server as a client would: the highest score among the servers that are up. */
  lookup(k: number): number {
    let best = -1;
    let bestScore = -1;
    for (let s = 0; s < this.servers.length; s++) {
      if (this.up[s]) {
        const value = this.scores.get(k, s);
        if (value > bestScore) {
          best = s;
          bestScore = value;
        }
      }
    }
    this.t.note(
      `${this.keys[k]} scores ${bestScore} on ${this.servers[best]}, higher than on any other server that is up`,
    );
    return best;
  }

  countUp(): number {
    return this.up.filter((u) => u).length;
  }

  /** How many keys would change server under `hash mod servers` when the number of servers changes. */
  movedByModulo(before: number, after: number): number {
    return this.keys.filter((key) => hashOf(key) % before !== hashOf(key) % after).length;
  }

  /** The server each key is on, untraced. */
  owners(): string[] {
    return this.owner.map((s) => this.servers[s]);
  }
}

export function run(
  input: { servers: string[]; keys: string[]; up: string[]; operations: [string, string][] },
  t: Tracer,
): void {
  t.legend('done', 'Highest score: owner');
  t.legend('rejected', 'Server gone');
  const servers = input.servers;
  const hrw = new Rendezvous(t, servers, input.keys);
  for (const name of input.up) {
    hrw.up[servers.indexOf(name)] = true;
  }
  for (let k = 0; k < hrw.keys.length; k++) {
    hrw.place(k);
  }
  for (const [op, what] of input.operations) {
    const before = hrw.countUp();
    if (op === 'leave' && hrw.up[servers.indexOf(what)] && before > 1) {
      const moved = hrw.leave(servers.indexOf(what));
      const modulo = hrw.movedByModulo(before, before - 1);
      t.note(
        `${moved} of ${hrw.keys.length} keys moved off ${what}. Under hash mod servers, going from ${before} to ${before - 1} would move ${modulo}`,
      );
    } else if (op === 'join' && !hrw.up[servers.indexOf(what)]) {
      const moved = hrw.join(servers.indexOf(what));
      const modulo = hrw.movedByModulo(before, before + 1);
      t.note(
        `${moved} of ${hrw.keys.length} keys moved to ${what}. Under hash mod servers, going from ${before} to ${before + 1} would move ${modulo}`,
      );
    } else if (op === 'lookup') {
      hrw.lookup(hrw.keys.indexOf(what));
    }
  }
}
