// Token bucket rate limiting: a bucket holds up to `capacity` tokens and gains `rate` tokens at
// every tick. A request takes a token and is let through; when the bucket is empty it is dropped.
// Quiet ticks save tokens up to the capacity, so the capacity is the largest burst let through.
import type { Tracer } from '#algoviz';

/** Serve requests[k] requests at tick k, starting with a full bucket. Return how many were
 * accepted at each tick. */
function limit(capacity: number, rate: number, requests: number[], t: Tracer): number[] {
  const bucket = t.array('bucket', new Array<number>(capacity).fill(1)); // one slot per token the bucket can hold
  const ticks = t.table(
    'ticks',
    ['requests', 'accepted', 'dropped', 'tokens'],
    requests.map((_, k) => String(k)),
  );
  const chart = t.plot('over time', ['tokens', 'requests', 'accepted'], 'tick', 'count');
  let tokens = capacity;
  const acceptedAt: number[] = [];
  let warned = false; // the first drop gets a note
  for (let now = 0; now < requests.length; now++) {
    // Refill: `rate` tokens a tick, but never more than the bucket holds.
    let added = 0;
    while (added < rate && tokens < capacity) {
      bucket.set(tokens, 1);
      tokens += 1;
      added += 1;
    }

    const arriving = requests[now];
    ticks.set(0, now, arriving);
    let accepted = 0;
    for (let r = 0; r < arriving; r++) {
      if (tokens > 0) {
        tokens -= 1; // the request spends a token and goes through
        bucket.extent(tokens, capacity);
        accepted += 1;
      }
    }
    const dropped = arriving - accepted;
    if (dropped > 0 && !warned) {
      t.note(`The bucket ran dry at tick ${now}: ${dropped} of ${arriving} requests are dropped`);
      warned = true;
    }
    ticks.set(1, now, accepted);
    ticks.set(2, now, dropped);
    ticks.set(3, now, tokens);
    if (accepted > 0) {
      ticks.mark(1, now, 'target');
    }
    if (dropped > 0) {
      ticks.mark(2, now, 'rejected');
    }
    chart.add('tokens', now, tokens);
    chart.add('requests', now, arriving);
    chart.add('accepted', now, accepted);
    acceptedAt.push(accepted);
  }
  const sum = (xs: number[]): number => xs.reduce((a, b) => a + b, 0);
  t.set('accepted', sum(acceptedAt));
  t.set('dropped', sum(requests) - sum(acceptedAt));
  return acceptedAt;
}

export function run(input: { capacity: number; rate: number; requests: number[] }, t: Tracer): void {
  t.legend('target', 'Accepted');
  t.legend('rejected', 'Dropped');
  limit(input.capacity, input.rate, input.requests, t);
}
