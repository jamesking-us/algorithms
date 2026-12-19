// Vector clocks: every process keeps one counter per process. It ticks its own entry at each of its
// events, stamps the whole vector on every message, and on receiving a message takes the larger of
// each pair of entries before ticking. Comparing two events' vectors entry by entry then tells
// exactly whether one happened before the other or the two are concurrent.
import type { TracedGrid, TracedPlane, Tracer } from '#algoviz';

/** ["local", p], ["send", p, q] or ["receive", q, m]. */
type Event = [string, ...number[]];

/** Events are named a, b, c, ... in the order they happen. */
function name(k: number): string {
  return String.fromCharCode(97 + k);
}

/** Run the events in order and return the table of each event's vector. An event is
 * ["local", p], ["send", p, q] (a message from p to q) or ["receive", q, m] (q receives message m,
 * numbered from 0 in the order the messages were sent). Time runs to the right on the timeline;
 * each process is a line, the first at the top. */
function vectorClocks(processes: string[], events: Event[], timeline: TracedPlane, t: Tracer): TracedGrid {
  const p = processes.length;
  const n = events.length;
  const sends = events.filter((event) => event[0] === 'send');
  const clocks = t.table('clocks', processes, processes); // row q is process q's vector
  const messages = t.table(
    'messages',
    sends.map((s, m) => `m${m + 1} ${processes[s[1]]} to ${processes[s[2]]}`),
    processes,
  );
  const vectors = t.table(
    'vectors',
    events.map((event, k) => `${name(k)} at ${processes[event[1]]}`),
    processes,
  );
  for (let q = 0; q < p; q++) {
    for (let r = 0; r < p; r++) {
      clocks.set(q, r, 0);
    }
    timeline.add(0, p - q, processes[q], 'diamond');
    timeline.extend(processes[q], 0, p - q);
  }

  const sentBy: number[] = []; // the event that sent each message
  for (let k = 0; k < n; k++) {
    const kind = events[k][0];
    const q = events[k][1];
    if (kind === 'receive') {
      const m = events[k][2];
      for (let r = 0; r < p; r++) {
        const stamp = messages.get(m, r);
        const own = clocks.get(q, r);
        if (stamp > own) {
          clocks.set(q, r, stamp); // learn what the sender knew
        }
      }
      for (let r = 0; r < p; r++) {
        messages.mark(m, r, 'done');
      }
    }
    const own = clocks.get(q, q);
    clocks.set(q, q, own + 1); // every event ticks the process's own entry
    for (let r = 0; r < p; r++) {
      vectors.set(k, r, clocks.value(q, r));
    }
    timeline.extend(processes[q], k + 1, p - q);
    timeline.add(k + 1, p - q, name(k));
    if (kind === 'send') {
      const m = sentBy.length;
      sentBy.push(k);
      for (let r = 0; r < p; r++) {
        messages.set(m, r, clocks.value(q, r)); // the message carries the whole vector
      }
      for (let r = 0; r < p; r++) {
        messages.mark(m, r, 'frontier');
      }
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
    }
  }
  for (let q = 0; q < p; q++) {
    timeline.extend(processes[q], n + 1, p - q);
  }
  return vectors;
}

/** Compare the vectors of events a and b entry by entry. Return -1 if a happened before b, 1 if
 * b happened before a, and 0 if they are concurrent (or the same event). */
function compare(vectors: TracedGrid, timeline: TracedPlane, p: number, a: number, b: number, t: Tracer): number {
  timeline.markAll([p + a, p + b], 'active');
  let smaller = 0; // entries where a's vector is smaller
  let larger = 0; // entries where a's vector is larger
  for (let r = 0; r < p; r++) {
    const va = vectors.get(a, r);
    const vb = vectors.get(b, r);
    vectors.mark(b, r, 'active');
    if (va < vb) {
      smaller += 1;
      vectors.mark(a, r, 'target');
    } else if (va > vb) {
      larger += 1;
      vectors.mark(a, r, 'rejected');
    } else {
      vectors.mark(a, r, 'pivot');
    }
  }
  let result: number;
  if (smaller > 0 && larger === 0) {
    t.note(`No entry of ${name(a)} is larger and at least one is smaller: ${name(a)} happened before ${name(b)}`);
    result = -1;
  } else if (larger > 0 && smaller === 0) {
    t.note(`No entry of ${name(a)} is smaller and at least one is larger: ${name(b)} happened before ${name(a)}`);
    result = 1;
  } else {
    t.note(`${name(a)} is smaller in one entry and larger in another: ${name(a)} and ${name(b)} are concurrent`);
    result = 0;
  }
  for (let r = 0; r < p; r++) {
    vectors.mark(a, r, 'idle');
    vectors.mark(b, r, 'idle');
  }
  timeline.markAll([p + a, p + b], 'idle');
  return result;
}

export function run(
  input: { processes: string[]; events: Event[]; queries: [number, number][] },
  t: Tracer,
): void {
  t.legend('frontier', 'In flight');
  t.legend('done', 'Delivered');
  t.legend('path', 'Message');
  t.legend('active', 'Compared');
  t.legend('target', 'Smaller');
  t.legend('rejected', 'Larger');
  t.legend('pivot', 'Equal');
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
  const vectors = vectorClocks(processes, events, timeline, t);
  for (const [a, b] of input.queries) {
    compare(vectors, timeline, p, a, b, t);
  }
}
