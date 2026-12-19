// Retry with exponential backoff and jitter: clients call a service that accepts only `capacity` calls
// per time step and rejects the rest. A rejected client tries again later, and how much later is the whole
// question: at once, after a fixed delay, after a delay that doubles with every rejection, or after a random
// part of that doubling delay (jitter), which is what stops clients that failed together from returning
// together.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

/** How many steps a client waits after its `rejections`-th rejection in a row. */
function waitSteps(strategy: string, rejections: number, base: number, limit: number, prng: Prng): number {
  if (strategy === 'immediate') {
    return 1;
  }
  if (strategy === 'fixed') {
    return base;
  }
  let window = base; // base, 2 * base, 4 * base, ... but never more than `limit`
  for (let r = 0; r < rejections - 1; r++) {
    if (window >= limit) {
      break;
    }
    window *= 2;
  }
  window = Math.min(window, limit);
  if (strategy === 'exponential') {
    return window;
  }
  return 1 + prng.nextInt(window); // full jitter: anywhere in the window, chosen at random
}

/** Run `steps` time steps. Client c makes its first call at step arrivals[c]; in each step the service
 * serves the first `capacity` callers, lowest client number first. Return the step at which each client
 * was served (-1 if it never was) and the number of rejected calls. */
function simulate(
  arrivals: number[],
  capacity: number,
  steps: number,
  strategy: string,
  base: number,
  limit: number,
  prng: Prng,
  timeline: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
): [number[], number] {
  const clients = arrivals.length;
  const nextCall = [...arrivals];
  const rejections = new Array<number>(clients).fill(0);
  const servedAt = new Array<number>(clients).fill(-1);
  let wasted = 0;
  for (let step = 0; step < steps; step++) {
    let calls = 0;
    for (let client = 0; client < clients; client++) {
      if (servedAt[client] >= 0 || nextCall[client] !== step) {
        continue;
      }
      calls += 1;
      timeline.set(client, step, rejections[client] + 1); // which attempt this is
      if (calls <= capacity) {
        servedAt[client] = step;
        timeline.mark(client, step, 'done');
      } else {
        wasted += 1;
        rejections[client] += 1;
        nextCall[client] = step + waitSteps(strategy, rejections[client], base, limit, prng);
        timeline.mark(client, step, 'rejected');
      }
    }
    chart.add('calls', step, calls);
    if (calls > capacity) {
      t.set('rejected calls', wasted);
    }
  }
  return [servedAt, wasted];
}

interface Input {
  arrivals: number[];
  steps: number;
  capacity: number;
  strategy: string;
  base: number;
  limit: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Served');
  t.legend('rejected', 'Rejected');
  const arrivals = input.arrivals;
  const steps = input.steps;
  const capacity = input.capacity;
  const timeline = t.table(
    'calls',
    arrivals.map((_, c) => `client ${c + 1}`),
    Array.from({ length: steps }, (_, s) => String(s)),
  );
  const chart = t.plot('load', ['calls', 'capacity'], 'step', 'calls in the step');
  chart.add('capacity', 0, capacity); // a level line to compare the load against
  chart.add('capacity', steps - 1, capacity);
  t.set('rejected calls', 0);
  const [servedAt, wasted] = simulate(
    arrivals,
    capacity,
    steps,
    input.strategy,
    input.base,
    input.limit,
    new Prng(input.seed),
    timeline,
    chart,
    t,
  );
  let served = 0;
  let last = 0;
  for (const step of servedAt) {
    if (step >= 0) {
      served += 1;
      last = Math.max(last, step);
    }
  }
  if (served === arrivals.length) {
    t.note(`All ${served} clients were served by step ${last}, at the price of ${wasted} rejected calls`);
  } else {
    t.note(
      `After ${steps} steps ${served} of ${arrivals.length} clients have been served, ` +
        `at the price of ${wasted} rejected calls`,
    );
  }
}
