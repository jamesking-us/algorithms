// File leases with heartbeats: before editing a file an agent claims a lease on it. A lease has an owner
// and an expiry time; the owner pushes the expiry back with a heartbeat, and anyone else who wants the
// file waits. A lease that is not renewed expires and passes to the next in line, so a crashed owner
// cannot block the file for ever. Every grant also raises the file's fencing number, and a write must
// carry the number of the grant it was made under: a write from an owner whose lease has since been given
// to another carries an old number and is rejected. The agents are a script of timed actions.
import type { TracedGrid, Tracer } from '#algoviz';

const OWNER = 0; // the columns of the files table
const EXPIRES = 1;
const FENCING = 2;
const CONTENT = 3;

/** The lease service and the file store behind it. */
class Leases {
  readonly files: TracedGrid;
  readonly timeline: TracedGrid;
  readonly t: Tracer;
  readonly agents: string[];
  readonly names: string[];
  readonly rows: number[][]; // rows[agent][file] is that pair's row of the timeline
  readonly ttl: number; // how long a lease lasts without a heartbeat
  readonly fencing: boolean; // whether the store checks the fencing number of a write
  readonly owner: number[];
  readonly expires: number[];
  readonly grants: number[]; // the file's fencing number: how many times it has been granted
  readonly content: number[];
  readonly waiting: number[][];
  // What each agent believes about each file: that it holds the lease, under which grant, and
  // what the file contained when it last read or wrote it.
  readonly believes: boolean[][];
  readonly token: number[][];
  readonly copy: number[][];
  lostUpdates = 0;

  constructor(
    files: TracedGrid,
    timeline: TracedGrid,
    t: Tracer,
    agents: string[],
    names: string[],
    content: number[],
    rows: number[][],
    ttl: number,
    fencing: boolean,
  ) {
    this.files = files;
    this.timeline = timeline;
    this.t = t;
    this.agents = agents;
    this.names = names;
    this.rows = rows;
    this.ttl = ttl;
    this.fencing = fencing;
    const count = names.length;
    this.owner = new Array<number>(count).fill(-1);
    this.expires = new Array<number>(count).fill(0);
    this.grants = new Array<number>(count).fill(0);
    this.content = [...content];
    this.waiting = Array.from({ length: count }, () => []);
    this.believes = agents.map(() => new Array<boolean>(count).fill(false));
    this.token = agents.map(() => new Array<number>(count).fill(0));
    this.copy = agents.map(() => new Array<number>(count).fill(0));
  }

  show(agent: number, file: number, time: number, text: string, state: string): void {
    this.timeline.setText(this.rows[agent][file], time, text);
    if (state !== '') {
      this.timeline.mark(this.rows[agent][file], time, state);
    }
  }

  grant(agent: number, file: number, now: number): void {
    this.owner[file] = agent;
    this.expires[file] = now + this.ttl;
    this.grants[file] += 1;
    this.files.setText(file, OWNER, this.agents[agent]);
    this.files.set(file, EXPIRES, this.expires[file]);
    this.files.set(file, FENCING, this.grants[file]);
    this.believes[agent][file] = true;
    this.token[agent][file] = this.grants[file];
    this.copy[agent][file] = this.content[file]; // the new owner reads the file
    this.show(agent, file, now, 'get', 'done');
  }

  /** The file is free: the first agent waiting for it, if any, gets the lease. */
  passOn(file: number, now: number): void {
    this.owner[file] = -1;
    if (this.waiting[file].length > 0) {
      this.grant(this.waiting[file].shift()!, file, now);
    } else {
      this.files.setText(file, OWNER, '-');
      this.files.clear(file, EXPIRES);
    }
  }

  /** Take back every lease whose time ran out at or before `now`, and pass each on at that time. */
  expire(now: number): void {
    for (let file = 0; file < this.names.length; file++) {
      while (this.owner[file] >= 0 && this.expires[file] <= now) {
        const at = this.expires[file];
        const late = this.owner[file];
        this.t.set('time', at);
        this.show(late, file, at, 'exp', 'visited');
        this.passOn(file, at);
        const heir =
          this.owner[file] >= 0 ? `it passes to ${this.agents[this.owner[file]]}, who was waiting` : 'the file is free';
        this.t.note(
          `No heartbeat from ${this.agents[late]}: its lease on ${this.names[file]} runs out at time ` + `${at} and ${heir}`,
        );
      }
    }
  }

  claim(agent: number, file: number, now: number): void {
    if (this.owner[file] < 0) {
      this.grant(agent, file, now);
    } else if (this.owner[file] === agent) {
      this.renew(agent, file, now);
    } else {
      this.believes[agent][file] = false; // it can see that someone else holds the lease
      if (!this.waiting[file].includes(agent)) {
        this.waiting[file].push(agent);
      }
      this.show(agent, file, now, 'wait', 'frontier');
    }
  }

  /** A heartbeat: the owner says it is still alive, and the expiry moves back. */
  renew(agent: number, file: number, now: number): void {
    if (this.owner[file] !== agent) {
      this.believes[agent][file] = false;
      this.show(agent, file, now, 'hb', 'rejected');
      return;
    }
    this.expires[file] = now + this.ttl;
    this.files.set(file, EXPIRES, this.expires[file]);
    this.show(agent, file, now, 'hb', '');
  }

  /** The agent adds `add` to its copy of the file and writes the result. Return whether the store
   * took the write. */
  write(agent: number, file: number, now: number, add: number): boolean {
    if (!this.believes[agent][file]) {
      // an agent that knows it has no lease does not write
      this.show(agent, file, now, 'skip', '');
      return false;
    }
    if (this.fencing && this.token[agent][file] < this.grants[file]) {
      this.believes[agent][file] = false;
      this.show(agent, file, now, 'wr', 'rejected');
      this.t.note(
        `${this.agents[agent]} writes under grant ${this.token[agent][file]}, but ${this.names[file]} ` +
          `is at grant ${this.grants[file]}: the store rejects the stale write`,
      );
      return false;
    }
    const value = this.copy[agent][file] + add;
    const overwritten = this.content[file] !== this.copy[agent][file]; // someone wrote since this agent read
    this.content[file] = value;
    this.copy[agent][file] = value;
    this.files.set(file, CONTENT, value);
    this.show(agent, file, now, 'wr', 'done');
    if (overwritten) {
      this.lostUpdates += 1;
      this.files.mark(file, CONTENT, 'target');
      this.t.note(
        `${this.agents[agent]} still believes it holds the lease and writes over a newer version ` +
          `of ${this.names[file]}: the other agent's update is lost`,
      );
    }
    return true;
  }

  release(agent: number, file: number, now: number): void {
    this.believes[agent][file] = false;
    this.show(agent, file, now, 'rel', '');
    if (this.owner[file] === agent) {
      this.passOn(file, now);
    }
  }
}

interface LeaseEvent {
  time: number;
  agent: number;
  file: number;
  action: string;
  add: number;
}

interface Input {
  agents: string[];
  files: string[];
  events: LeaseEvent[];
  until: number;
  content: number[];
  ttl: number;
  fencing: boolean;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Granted or accepted');
  t.legend('frontier', 'Waiting');
  t.legend('visited', 'Lease expired');
  t.legend('rejected', 'Rejected');
  t.legend('target', 'Lost update');
  const agents = input.agents;
  const names = input.files;
  const events = input.events;
  const until = input.until;
  // One row of the timeline for every agent and file that meet in the script, in order of appearance.
  const rows = agents.map(() => new Array<number>(names.length).fill(-1));
  const labels: string[] = [];
  for (const event of events) {
    if (rows[event.agent][event.file] < 0) {
      rows[event.agent][event.file] = labels.length;
      labels.push(`${agents[event.agent]}: ${names[event.file]}`);
    }
  }
  const files = t.table('files', names, ['owner', 'expires', 'fencing', 'content']);
  const timeline = t.table(
    'timeline',
    labels,
    Array.from({ length: until + 1 }, (_, time) => String(time)),
  );
  for (let file = 0; file < names.length; file++) {
    files.setText(file, OWNER, '-');
    files.set(file, FENCING, 0);
    files.set(file, CONTENT, input.content[file]);
  }
  const leases = new Leases(files, timeline, t, agents, names, input.content, rows, input.ttl, input.fencing);
  for (const event of events) {
    const now = event.time;
    leases.expire(now);
    t.set('time', now);
    const agent = event.agent;
    const file = event.file;
    if (event.action === 'claim') {
      leases.claim(agent, file, now);
    } else if (event.action === 'renew') {
      leases.renew(agent, file, now);
    } else if (event.action === 'write') {
      leases.write(agent, file, now, event.add);
    } else {
      leases.release(agent, file, now);
    }
  }
  leases.expire(until);
  t.set('time', until);
  if (leases.lostUpdates > 0) {
    t.note(
      `Without a fencing check ${leases.lostUpdates} ` +
        `${leases.lostUpdates === 1 ? 'update was' : 'updates were'} lost: an expired lease stopped nobody ` +
        'from writing',
    );
  } else {
    t.note('No update was lost: every write that was taken built on the newest version of its file');
  }
}
