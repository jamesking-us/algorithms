// Page replacement: when a page is needed and every frame is full, FIFO evicts the page loaded
// longest ago, LRU the page used longest ago, and the optimal policy the page not needed for the
// longest time to come.
import type { TracedQueue, Tracer } from '#algoviz';

const POLICIES = ['FIFO', 'LRU', 'optimal'];

/** The next position after `now` at which `page` is referenced, or references.length if never. */
function nextUse(references: number[], now: number, page: number): number {
  for (let i = now + 1; i < references.length; i++) {
    if (references[i] === page) {
      return i;
    }
  }
  return references.length;
}

/** Serve every reference under one policy. Column i of the table shows the frames after
 * reference i, with a fault or a hit marked. Return the number of faults. */
function simulate(policy: string, references: number[], frameCount: number, t: Tracer): number {
  const frameLabels: string[] = [];
  for (let f = 0; f < frameCount; f++) {
    frameLabels.push(`frame ${f}`);
  }
  const table = t.table(
    policy,
    frameLabels,
    references.map((page) => String(page)),
  );
  const order = policy === 'FIFO' ? t.queue('FIFO queue') : null; // pages in the order they were loaded
  const pages = new Array<number>(frameCount).fill(-1); // the page in each frame, or -1 for an empty frame
  const lastUsed = new Array<number>(frameCount).fill(0); // for LRU: when each frame's page was last referenced
  let faults = 0;
  for (let now = 0; now < references.length; now++) {
    const page = references[now];
    let frame = -1;
    for (let f = 0; f < frameCount; f++) {
      if (pages[f] === page) {
        frame = f;
        break;
      }
    }
    const hit = frame >= 0;
    if (!hit) {
      faults += 1;
      t.set(`${policy} faults`, faults);
      for (let f = 0; f < frameCount; f++) {
        if (pages[f] < 0) {
          frame = f; // an empty frame needs no eviction
          break;
        }
      }
      if (frame < 0) {
        frame = victim(policy, references, now, pages, lastUsed, order, t);
      }
      pages[frame] = page;
      if (order !== null) {
        order.push(page);
      }
    }
    lastUsed[frame] = now;

    for (let f = 0; f < frameCount; f++) { // draw this step's column
      if (pages[f] >= 0) {
        table.set(f, now, pages[f]);
      }
    }
    table.mark(frame, now, hit ? 'target' : 'frontier'); // a hit finds its page; a fault brings one in
  }
  return faults;
}

/** The frame whose page is evicted. Every frame is full. */
function victim(
  policy: string,
  references: number[],
  now: number,
  pages: number[],
  lastUsed: number[],
  order: TracedQueue<number> | null,
  t: Tracer,
): number {
  const frameCount = pages.length;
  if (policy === 'FIFO') {
    const oldest = order!.pop();
    return pages.indexOf(oldest);
  }
  if (policy === 'LRU') {
    let frame = 0;
    for (let f = 1; f < frameCount; f++) {
      if (lastUsed[f] < lastUsed[frame]) {
        frame = f;
      }
    }
    t.note(`Evict page ${pages[frame]}: its last use, at reference ${lastUsed[frame]}, is the oldest`);
    return frame;
  }
  let frame = 0;
  let farthest = nextUse(references, now, pages[0]);
  for (let f = 1; f < frameCount; f++) {
    const upcoming = nextUse(references, now, pages[f]);
    if (upcoming > farthest) {
      frame = f;
      farthest = upcoming;
    }
  }
  if (farthest === references.length) {
    t.note(`Evict page ${pages[frame]}: it is never needed again`);
  } else {
    t.note(`Evict page ${pages[frame]}: it is next needed at reference ${farthest}, the furthest ahead`);
  }
  return frame;
}

interface Input {
  references: number[];
  frames: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Fault');
  t.legend('target', 'Hit');
  for (const policy of POLICIES) {
    simulate(policy, input.references, input.frames, t);
  }
}
