// Lamport clocks: every process keeps a counter. It ticks the counter at each of its events, stamps
// the counter on every message it sends, and on receiving a message sets the counter past both its
// own value and the stamp. If one event happened before another, its clock is smaller; the converse
// does not hold, and the queries at the end show why.
import type { TracedPlane, Tracer } from '#algoviz';

const CLOCK = 0; // the column of the clocks table
const STAMP = 0; // the column of the messages table

/** ["local", p], ["send", p, q] or ["receive", q, m]. */
type Event = [string, ...number[]];

/** Events are named a, b, c, ... in the order they happen. */
function name(k: number): string {
  return String.fromCharCode(97 + k);
}

/** Run the events in order and return the clock value of each. An event is ["local", p],
 * ["send", p, q] (a message from p to q) or ["receive", q, m] (q receives message m, numbered
 * from 0 in the order the messages were sent). Time runs to the right on the timeline; each
 * process is a line, the first at the top. Point q is the name of process q, and point p + k
 * is event k. */
function lamport(processes: string[], events: Event[], timeline: TracedPlane, t: Tracer): number[] {
  const p = processes.length;
  const n = events.length;
  const sends = events.filter((event) => event[0] === 'send');
  const clocks = t.table('clocks', processes, ['clock']);
  const messages = t.table(
    'messages',
    sends.map((s, m) => `m${m + 1} ${processes[s[1]]} to ${processes[s[2]]}`),
    ['stamp'],
  );
  for (let q = 0; q < p; q++) {
    clocks.set(q, CLOCK, 0);
    timeline.add(0, p - q, processes[q], 'diamond');
    timeline.extend(processes[q], 0, p - q);
  }

  const clockOf: number[] = new Array<number>(n).fill(0);
  const sentBy: number[] = []; // the event that sent each message
  for (let k = 0; k < n; k++) {
    const kind = events[k][0];
    const q = events[k][1];
    let clock: number;
    if (kind === 'receive') {
      const m = events[k][2];
      const stamp = messages.get(m, STAMP);
      const local = clocks.get(q, CLOCK);
      clock = Math.max(local, stamp) + 1; // jump past everything the sender had seen
    } else {
      clock = clocks.get(q, CLOCK) + 1; // a local event or a send: just tick
    }
    clocks.set(q, CLOCK, clock);
    clockOf[k] = clock;
    timeline.extend(processes[q], k + 1, p - q);
    timeline.add(k + 1, p - q, `${name(k)}:${clock}`);
    if (kind === 'send') {
      const m = sentBy.length;
      sentBy.push(k);
      messages.set(m, STAMP, clock); // the message carries the sender's clock
      messages.mark(m, STAMP, 'frontier');
    } else if (kind === 'receive') {
      const m = events[k][2];
      const sender = events[sentBy[m]][1];
      timeline.path(
        `m${m + 1}`,
        [
          [sentBy[m] + 1, p - sender],
          [k + 1, p - q],
        ],
        false,
        'path',
      );
      messages.mark(m, STAMP, 'done');
    }
  }
  for (let q = 0; q < p; q++) {
    timeline.extend(processes[q], n + 1, p - q);
  }
  return clockOf;
}

/** The events that happened before event k, in order: those reached by walking back along
 * each process's line and from every receive to its send. */
function happenedBefore(p: number, events: Event[], k: number): number[] {
  const sentBy: number[] = [];
  const previous: number[] = new Array<number>(events.length).fill(-1); // the event before on the same process
  const last: number[] = new Array<number>(p).fill(-1);
  for (let e = 0; e < events.length; e++) {
    if (events[e][0] === 'send') {
      sentBy.push(e);
    }
    previous[e] = last[events[e][1]];
    last[events[e][1]] = e;
  }
  const seen: boolean[] = new Array<boolean>(events.length).fill(false);
  const stack = [k];
  while (stack.length > 0) {
    const e = stack.pop()!;
    const before = [previous[e]];
    if (events[e][0] === 'receive') {
      before.push(sentBy[events[e][2]]);
    }
    for (const b of before) {
      if (b >= 0 && !seen[b]) {
        seen[b] = true;
        stack.push(b);
      }
    }
  }
  const past: number[] = [];
  for (let e = 0; e < events.length; e++) {
    if (seen[e]) {
      past.push(e);
    }
  }
  return past;
}

/** Show everything that happened before event b, then say whether event a (earlier in the
 * run) is among it. Return whether a happened before b. */
function compare(
  timeline: TracedPlane,
  p: number,
  events: Event[],
  clockOf: number[],
  a: number,
  b: number,
  t: Tracer,
): boolean {
  const past = happenedBefore(p, events, b);
  if (past.length > 0) {
    timeline.markAll(
      past.map((e) => p + e),
      'visited',
    );
  }
  timeline.mark(p + b, 'target');
  timeline.mark(p + a, 'pivot');
  const before = past.includes(a);
  const ca = clockOf[a];
  const cb = clockOf[b];
  if (before) {
    t.note(`${name(a)} happened before ${name(b)}, so its clock is smaller: ${ca} < ${cb}`);
  } else if (ca < cb) {
    t.note(
      `${name(a)} and ${name(b)} are concurrent: no chain of messages joins them, yet ${ca} < ${cb}. ` +
        'A smaller clock does not mean happened before',
    );
  } else {
    t.note(
      `${name(a)} and ${name(b)} are concurrent, and ${ca} >= ${cb} alone proves that ` +
        `${name(a)} did not happen before ${name(b)}`,
    );
  }
  const shown = before ? [...past, b] : [...past, a, b];
  timeline.markAll(
    shown.sort((x, y) => x - y).map((e) => p + e),
    'idle',
  );
  return before;
}

export function run(
  input: { processes: string[]; events: Event[]; queries: [number, number][] },
  t: Tracer,
): void {
  t.legend('frontier', 'In flight');
  t.legend('done', 'Delivered');
  t.legend('path', 'Message');
  t.legend('visited', 'Happened before');
  t.legend('pivot', 'First event');
  t.legend('target', 'Second event');
  const processes = input.processes;
  const events = input.events;
  const p = processes.length;
  const timeline = t.plane('timeline', {
    x_min: 0,
    x_max: events.length + 1,
    y_min: 0,
    y_max: p + 1,
    x_label: 'time',
  });
  const clockOf = lamport(processes, events, timeline, t);
  for (const [a, b] of input.queries) {
    compare(timeline, p, events, clockOf, a, b, t);
  }
}
