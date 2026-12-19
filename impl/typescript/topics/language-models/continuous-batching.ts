// Continuous batching: an inference server runs a fixed number of requests side by side, one token
// for each of them per step. Static batching fills the slots once and admits nobody until the whole
// batch has finished, so a slot whose request ended early sits idle. Continuous batching gives a slot
// to the next waiting request in the step it becomes free.
//
// Nothing is generated here: a request is an arrival time and a number of output tokens, both made up.
import { Tracer, type TracedGrid, type TracedQueue } from '#algoviz';

const ARRIVES = 0; // the rows of the requests table
const TOKENS = 1;
const STATIC = 2;
const CONTINUOUS = 3;
const ROWS = ['arrives', 'tokens', 'static latency', 'continuous latency'];
const FREE = -1;

/** total / count to one decimal place, written the same way in every language. */
function tenths(total: number, count: number): string {
  const scaled = Math.floor((total * 10 + Math.floor(count / 2)) / count);
  return String(Math.floor(scaled / 10)) + '.' + String(scaled % 10);
}

/** Run every request to its end. requests[i] is [arrival step, output tokens]. Returns each one's finishing step. */
function serve(
  requests: number[][],
  slots: number,
  continuous: boolean,
  timeline: TracedGrid,
  waiting: TracedQueue<number>,
  summary: TracedGrid,
  t: Tracer,
): number[] {
  const n = requests.length;
  const running = new Array<number>(slots).fill(FREE); // the request in each slot
  const left = requests.map((request) => request[1]); // tokens each request still has to write
  const finished = new Array<number>(n).fill(0);
  let arrived = 0;
  let done = 0;
  let step = 0;
  while (done < n) {
    t.set('step', step);
    while (arrived < n && requests[arrived][0] <= step) {
      waiting.push(arrived + 1);
      arrived++;
    }

    // Admission. Static batching waits until every slot is free; continuous batching fills any free slot.
    const batchOver = running.every((request) => request === FREE);
    for (let s = 0; s < slots; s++) {
      if (running[s] === FREE && (continuous || batchOver) && !waiting.empty()) {
        running[s] = waiting.pop() - 1;
      }
    }

    // One step of the model: every running request writes one token.
    for (let s = 0; s < slots; s++) {
      const request = running[s];
      if (request !== FREE) {
        timeline.set(s, step, request + 1);
        left[request]--;
        if (left[request] === 0) {
          timeline.mark(s, step, 'done');
          finished[request] = step + 1;
          done++;
          summary.set(continuous ? CONTINUOUS : STATIC, request, finished[request] - requests[request][0]);
        }
      } else if (!waiting.empty()) {
        timeline.mark(s, step, 'rejected'); // a free slot while somebody waits
      }
    }
    for (let s = 0; s < slots; s++) {
      if (running[s] !== FREE && left[running[s]] === 0) {
        running[s] = FREE;
      }
    }
    step++;
  }
  return finished;
}

interface Input {
  slots: number;
  requests: number[][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Last token of a request');
  t.legend('rejected', 'Idle slot while a request waits');
  const requests = input.requests;
  const slots = input.slots;
  const n = requests.length;
  const numbers = Array.from({ length: n }, (_, i) => String(i + 1));
  const summary = t.table('requests', ROWS, numbers);
  for (let i = 0; i < n; i++) {
    summary.set(ARRIVES, i, requests[i][0]);
    summary.set(TOKENS, i, requests[i][1]);
  }
  // A first run of each policy without drawing tells how many steps the timelines need.
  const quiet = Tracer.none();
  const slotNames = Array.from({ length: slots }, (_, s) => `slot ${s + 1}`);
  let length = requests[n - 1][0];
  for (const request of requests) {
    length += request[1];
  }
  const longest = new Array<string>(length).fill('');
  let horizon = 0;
  for (const continuous of [false, true]) {
    const finished = serve(
      requests,
      slots,
      continuous,
      quiet.table('timeline', slotNames, longest),
      quiet.queue('waiting'),
      quiet.table('requests', ROWS, numbers),
      quiet,
    );
    horizon = Math.max(horizon, Math.max(...finished));
  }
  const steps = Array.from({ length: horizon }, (_, c) => String(c));
  const waiting = t.queue('waiting');

  t.note('Static batching: nobody is admitted until every request of the batch has finished');
  const staticTimeline = t.table('static', slotNames, steps);
  const staticFinished = serve(requests, slots, false, staticTimeline, waiting, summary, t);
  let staticTotal = 0;
  for (let i = 0; i < n; i++) {
    staticTotal += staticFinished[i] - requests[i][0];
  }
  t.set('static: all finished at', Math.max(...staticFinished));
  t.set('static: mean latency', tenths(staticTotal, n));

  t.note('Continuous batching: a free slot is filled in the same step');
  const continuousTimeline = t.table('continuous', slotNames, steps);
  const continuousFinished = serve(requests, slots, true, continuousTimeline, waiting, summary, t);
  let continuousTotal = 0;
  for (let i = 0; i < n; i++) {
    continuousTotal += continuousFinished[i] - requests[i][0];
  }
  t.set('continuous: all finished at', Math.max(...continuousFinished));
  t.set('continuous: mean latency', tenths(continuousTotal, n));
}
