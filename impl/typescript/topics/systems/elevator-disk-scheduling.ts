// Disk scheduling: the head of a disk serves a queue of cylinder requests. FCFS takes them in the
// order they came, SSTF always the nearest, SCAN sweeps to the end of the disk and back like an
// elevator, and C-SCAN sweeps one way only, jumping back to the start for the next sweep.
import type { TracedArray, TracedPlot, Tracer } from '#algoviz';

const POLICIES = ['FCFS', 'SSTF', 'SCAN', 'C-SCAN'];
const UP = 1;
const DOWN = -1;
const EITHER = 0;

/** The waiting request closest to the head, looking only up, only down or either way.
 * Ties go to the request that came first. -1 if there is none. */
function nearest(queue: TracedArray, served: boolean[], head: number, direction: number): number {
  let best = -1;
  let bestDistance = 0;
  for (let i = 0; i < queue.size(); i++) {
    if (served[i]) {
      continue;
    }
    const cylinder = queue.get(i);
    if ((direction === UP && cylinder < head) || (direction === DOWN && cylinder > head)) {
      continue;
    }
    const distance = Math.abs(cylinder - head);
    if (best < 0 || distance < bestDistance) {
      best = i;
      bestDistance = distance;
    }
  }
  return best;
}

/** Serve every request under one policy, plotting the head's cylinder against the distance it
 * has travelled. Return the total seek distance. */
function serve(
  policy: string,
  queue: TracedArray,
  cylinders: number,
  start: number,
  direction: number,
  chart: TracedPlot,
  t: Tracer,
): number {
  const n = queue.size();
  const served: boolean[] = new Array<boolean>(n).fill(false);
  let head = start;
  let moved = 0;
  chart.add(policy, moved, head);
  let left = n;
  let fcfsNext = 0;
  while (left > 0) {
    let k: number;
    if (policy === 'FCFS') {
      k = fcfsNext;
      queue.get(k);
      fcfsNext += 1;
    } else if (policy === 'SSTF') {
      k = nearest(queue, served, head, EITHER);
    } else {
      k = nearest(queue, served, head, direction);
    }
    if (k < 0) {
      // Nothing is left ahead: run on to the edge of the disk.
      const edge = direction === UP ? cylinders - 1 : 0;
      moved += Math.abs(edge - head);
      head = edge;
      chart.add(policy, moved, head);
      if (policy === 'SCAN') {
        t.note(`SCAN: no request left ahead, so the head runs on to cylinder ${edge} and turns round`);
        direction = -direction;
      } else {
        const other = direction === UP ? 0 : cylinders - 1;
        t.note(`C-SCAN: the head runs on to cylinder ${edge} and returns to cylinder ${other} without serving`);
        moved += Math.abs(other - head);
        head = other;
        chart.add(policy, moved, head);
      }
      continue;
    }
    const cylinder = queue.peek(k);
    moved += Math.abs(cylinder - head);
    head = cylinder;
    served[k] = true;
    left -= 1;
    queue.mark(k, 'done');
    chart.add(policy, moved, head);
  }
  t.set(`${policy} seek`, moved);
  return moved;
}

/** Run the four policies on the same queue. Return each one's total seek distance. */
function compare(requests: number[], cylinders: number, start: number, direction: number, t: Tracer): number[] {
  const queue = t.array('requests', requests);
  const chart = t.plot('head', POLICIES, 'distance travelled', 'cylinder');
  const explanations = [
    'First come, first served: the requests in the order they came',
    'Shortest seek time first: always the nearest request, in either direction',
    'SCAN: keep moving one way, serving what is passed, to the end of the disk; then turn',
    'C-SCAN: serve in one direction only; from the end, return to the other end without serving',
  ];
  const seeks: number[] = [];
  for (let p = 0; p < POLICIES.length; p++) {
    if (p > 0) {
      for (let i = 0; i < queue.size(); i++) {
        queue.mark(i, 'idle'); // every request waits again
      }
    }
    t.note(explanations[p]);
    seeks.push(serve(POLICIES[p], queue, cylinders, start, direction, chart, t));
  }
  return seeks;
}

export function run(
  input: { requests: number[]; cylinders: number; head: number; direction: string },
  t: Tracer,
): void {
  t.legend('done', 'Served');
  const direction = input.direction === 'up' ? UP : DOWN;
  compare(input.requests, input.cylinders, input.head, direction, t);
}
